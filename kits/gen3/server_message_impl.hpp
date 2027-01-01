// The server messages' templates over a game's records: the reader into a client's stream and
// the writers (server_message.hpp says what they do). A game includes this in ONE file and
// instantiates the templates for its records; every other file includes server_message.hpp.
//
// ge:summary Server messages' reader and writers over a game's records, for one file to
// ge:summary instantiate
// ge:keywords server-message gamestate snapshot packet-entities ring valid-delta reader writer
// ge:keywords instantiate records
// ge:skill gen3 net
// ge:test tests/gen3_server_message_test.cpp
#pragma once

#include "gen3/server_message.hpp"
#include "gen3/tail.hpp"

namespace ge::gen3 {

namespace server_message_detail {

constexpr int kNoMoreEntities = 99999;

template <class Records>
bool read_game_state(ServerStream<Records>& s, BitReader& r, std::string& error) {
  // Everything of the level before is gone: the snapshots, their entities, the commands' place.
  s.game = {};
  s.snapshots = {};
  s.newest = {};
  s.entities_read = 0;
  s.game.command_sequence = r.read_long();
  s.command_sequence = s.game.command_sequence;
  size_t chars = 1;
  for (;;) {
    const int op = r.read_byte();
    if (op == kSvcEnd) break;
    if (op == kSvcConfigString) {
      if (!read_config_string(s.game.strings, chars, r, error)) return false;
    } else if (op == kSvcBaseline) {
      const int number = r.read_bits(Records::kEntityBits);
      static const typename Records::Entity kZero = {};
      Records::read_entity(r, kZero, s.game.baselines[size_t(number)], number);
    } else {
      return fail(error, "a game state holds operation " + std::to_string(op) +
                             ", which is neither a config string nor a baseline" +
                             (r.run_out() ? " (the message ended inside it)" : ""));
    }
    if (r.damaged) return fail(error, "a game state's entry is damaged");
  }
  s.game.client = r.read_long();
  s.game.checksum_feed = r.read_long();
  s.has_game = true;
  return true;
}

// The next entity of `old` from index `at` (its number, or kNoMoreEntities at the list's end).
template <class Records>
struct OldWalk {
  const ServerStream<Records>& s;
  const Snapshot<Records>* old;
  int at = 0;
  int number() const {
    return old && at < old->entity_count ? s.entity(*old, at).number : kNoMoreEntities;
  }
  const typename Records::Entity& state() const {
    static const typename Records::Entity none{};
    return old ? s.entity(*old, at) : none;
  }
};

// One entity of the new snapshot put in the ring: `base` as it is (`unchanged`) or with the
// message's delta; a removal adds nothing.
template <class Records>
void add_entity(ServerStream<Records>& s, BitReader& r, Snapshot<Records>& snap, int number,
                const typename Records::Entity& base, bool unchanged) {
  auto& slot = s.entities[size_t(s.entities_read & (kStreamEntities - 1))];
  if (unchanged) {
    slot = base;
  } else {
    // `base` may live in the ring too, but never in this slot: a base's entities are at least
    // one snapshot old, and a snapshot whose base the ring has overrun is not valid anyway.
    const typename Records::Entity from = base;
    if (!Records::read_entity(r, from, slot, number)) return;
  }
  s.entities_read++;
  snap.entity_count++;
}

template <class Records>
bool read_entities(ServerStream<Records>& s, BitReader& r, const Snapshot<Records>* old,
                   Snapshot<Records>& snap, std::string& error) {
  snap.first_entity = s.entities_read;
  snap.entity_count = 0;
  OldWalk<Records> walk{s, old};
  for (;;) {
    const int number = r.read_bits(Records::kEntityBits);
    if (number == kEntityNoneOf<Records>) break;
    if (r.run_out()) return fail(error, "a snapshot's entities run past the message's end");
    while (walk.number() < number) {
      add_entity(s, r, snap, walk.number(), walk.state(), true);
      walk.at++;
    }
    if (walk.number() == number) {
      add_entity(s, r, snap, number, walk.state(), false);
      walk.at++;
    } else {
      add_entity(s, r, snap, number, s.game.baselines[size_t(number)], false);
    }
    if (r.damaged)
      return fail(error, "a snapshot's entity " + std::to_string(number) + " is damaged");
    if (snap.entity_count > kMaxEntitiesOf<Records>)
      return fail(error, "a snapshot lists more entities than there are numbers");
  }
  for (; walk.number() != kNoMoreEntities; walk.at++)
    add_entity(s, r, snap, walk.number(), walk.state(), true);
  return true;
}

template <class Records>
bool read_snapshot(ServerStream<Records>& s, BitReader& r, int32_t sequence, MessageNews& news,
                   std::string& error) {
  Snapshot<Records> snap;
  snap.command_sequence = s.command_sequence;
  snap.server_time = r.read_long();
  snap.message = sequence;
  const int back = r.read_byte();
  snap.delta_message = back > 0 ? sequence - back : -1;
  snap.flags = uint8_t(r.read_byte());

  const Snapshot<Records>* old = nullptr;
  if (snap.delta_message <= 0) {
    snap.valid = true;
  } else {
    old = &s.snapshots[size_t(snap.delta_message & (kSnapshotBackup - 1))];
    // Its base must still be the snapshot of that message, good itself, its entities not yet
    // overwritten in the ring.
    if (!old->valid)
      news.thrown_why = "it was built on a snapshot that was never good";
    else if (old->message != snap.delta_message)
      news.thrown_why = "the snapshot it was built on is too old";
    else if (s.entities_read - old->first_entity > kStreamEntities - 128)
      news.thrown_why = "the things it was built on are too old";
    snap.valid = news.thrown_why.empty();
  }

  const int area_bytes = r.read_byte();
  if (area_bytes < 0 || area_bytes > kAreaBytes)
    return fail(error, "a snapshot's area list is " + std::to_string(area_bytes) +
                           " bytes, past its " + std::to_string(kAreaBytes));
  snap.area_bytes = uint8_t(area_bytes);
  r.read_data({snap.areas, size_t(area_bytes)});

  Records::read_player(r, old ? &old->player : nullptr, snap.player);
  if (r.damaged) return fail(error, "a snapshot's player state is damaged");
  if (!read_entities(s, r, old, snap, error)) return false;

  news.snapshot = true;
  if (!snap.valid) return true;
  // The snapshots of every message between the last good one and this were lost or not valid.
  int32_t lost = s.newest.message + 1;
  if (snap.message - lost >= kSnapshotBackup) lost = snap.message - (kSnapshotBackup - 1);
  for (; lost < snap.message; lost++)
    s.snapshots[size_t(lost & (kSnapshotBackup - 1))].valid = false;
  s.newest = snap;
  s.snapshots[size_t(snap.message & (kSnapshotBackup - 1))] = snap;
  news.snapshot_valid = true;
  return true;
}

// What our server puts behind the end; anything else there is a stock message's padding, and `at`
// stays where it was.
inline void read_watched(BitReader& at, MessageNews& news) {
  BitReader r = at;
  if (r.run_out() || r.read_byte() != kSvcWatched) return;
  const int size = r.read_short();
  if (r.damaged || size <= 0 || size_t(size) > r.in.size()) return;
  news.watched.resize(size_t(size));
  r.read_data(news.watched);
  if (r.damaged || r.bit > r.in.size() * 8)
    news.watched.clear();
  else
    at = r;
}

// Our server's two behind an end read up to `r`: the watched player's commands in the packed
// code, then the tail.
inline void read_behind_end(std::span<const uint8_t> message, BitReader r, MessageNews& news) {
  std::span<const uint8_t> tail = tail_bytes(message, r.bit);
  if (tail.empty()) {
    read_watched(r, news);
    tail = tail_bytes(message, r.bit);
  }
  news.tail.assign(tail.begin(), tail.end());
}

}  // namespace server_message_detail

template <class Records>
bool read_server_message(ServerStream<Records>& stream, int32_t sequence,
                         std::span<const uint8_t> message, MessageNews& news, std::string& error) {
  using namespace server_message_detail;
  news = {};
  BitReader r{message};
  stream.command_acknowledged = r.read_long();
  for (;;) {
    const int op = r.run_out() ? -1 : r.read_byte();
    if (op < 0) return fail(error, "a server message has no end: it was cut short");
    news.unchanged_sends = r.unchanged_sends;
    if (op == kSvcEnd) {
      read_behind_end(message, r, news);
      return true;
    }
    switch (op) {
      case kSvcNop:
        break;
      case kSvcServerCommand:
        read_command(stream.command_sequence, stream.commands, r, news);
        break;
      case kSvcGameState:
        if (!read_game_state(stream, r, error)) return false;
        news.game_state = true;
        break;
      case kSvcSnapshot:
        if (!read_snapshot(stream, r, sequence, news, error)) return false;
        break;
      case kSvcDownload:
        if (!read_download(r, news, error)) return false;
        break;
      default:
        return fail(error, "a server message holds operation " + std::to_string(op) +
                               ", which this wire does not have");
    }
    if (r.damaged) return fail(error, "a server message holds a code that is no byte value");
  }
}

template <class Records>
void write_game_state(BitWriter& w, const GameState<Records>& game) {
  w.write_byte(kSvcGameState);
  w.write_long(game.command_sequence);
  for (int i = 0; i < int(game.strings.size()); i++) {
    if (game.strings[size_t(i)].empty()) continue;
    w.write_byte(kSvcConfigString);
    w.write_short(i);
    w.write_string(game.strings[size_t(i)], kBigString);
  }
  static const typename Records::Entity kZero = {};
  for (const auto& base : game.baselines) {
    if (base.number == 0) continue;
    w.write_byte(kSvcBaseline);
    Records::write_entity(w, kZero, &base, true);
  }
  w.write_byte(kSvcEnd);
  w.write_long(game.client);
  w.write_long(game.checksum_feed);
}

template <class Records>
void write_snapshot(BitWriter& w, const SnapshotOut<Records>& to, const SnapshotOut<Records>* from,
                    int frames_back, std::span<const typename Records::Entity> baselines) {
  using server_message_detail::kNoMoreEntities;
  w.write_byte(kSvcSnapshot);
  w.write_long(to.server_time);
  w.write_byte(from ? frames_back : 0);
  w.write_byte(to.flags);
  w.write_byte(int(to.areas.size()));
  w.write_data(to.areas);
  Records::write_player(w, from ? from->player : nullptr, *to.player);

  const std::span<const typename Records::Entity> old =
      from ? from->entities : std::span<const typename Records::Entity>{};
  size_t o = 0, n = 0;
  while (n < to.entities.size() || o < old.size()) {
    const int new_number = n < to.entities.size() ? to.entities[n].number : kNoMoreEntities;
    const int old_number = o < old.size() ? old[o].number : kNoMoreEntities;
    if (new_number == old_number) {
      Records::write_entity(w, old[o], &to.entities[n], false);
      o++, n++;
    } else if (new_number < old_number) {
      Records::write_entity(w, baselines[size_t(new_number)], &to.entities[n], true);
      n++;
    } else {
      Records::write_entity(w, old[o], nullptr, true);
      o++;
    }
  }
  w.write_bits(kEntityNoneOf<Records>, Records::kEntityBits);
}

template <class Records>
bool rewrite_server_message(const ServerStream<Records>& s, const MessageNews& news, BitWriter& w) {
  using Entity = typename Records::Entity;
  if (!news.downloads.empty() || (news.snapshot && !news.snapshot_valid)) return false;
  if (news.game_state && news.snapshot) return false;
  w.write_long(s.command_acknowledged);
  for (int32_t c = news.first_sent; c <= news.last_sent; c++)
    write_server_command(w, c, s.command(c));
  if (news.game_state) write_game_state(w, s.game);
  if (news.snapshot) {
    const Snapshot<Records>& snap = s.newest;
    const auto entities_of = [&s](const Snapshot<Records>& of) {
      std::vector<Entity> list(size_t(of.entity_count));
      for (int i = 0; i < of.entity_count; i++) list[size_t(i)] = s.entity(of, i);
      return list;
    };
    const std::vector<Entity> now = entities_of(snap);
    const SnapshotOut<Records> to{
        snap.server_time, snap.flags, {snap.areas, snap.area_bytes}, &snap.player, now};
    if (snap.delta_message <= 0) {
      write_snapshot<Records>(w, to, nullptr, 0, s.game.baselines);
    } else {
      const Snapshot<Records>& old =
          s.snapshots[size_t(snap.delta_message & (kSnapshotBackup - 1))];
      if (!old.valid || old.message != snap.delta_message) return false;
      const std::vector<Entity> before = entities_of(old);
      const SnapshotOut<Records> from{
          old.server_time, old.flags, {old.areas, old.area_bytes}, &old.player, before};
      write_snapshot<Records>(w, to, &from, snap.message - snap.delta_message, s.game.baselines);
    }
  }
  w.write_byte(kSvcEnd);
  return !w.overflowed;
}

}  // namespace ge::gen3
