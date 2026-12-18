// The server messages' reader into a client's stream and their writers.
//
// ge:summary Quake III Arena's server messages read into a client's stream, and written
// ge:keywords q3 server-message gamestate snapshot packet-entities ring valid-delta reader writer
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_server_message_test.cpp
#include "shooters_edge/q3/server/q3_server_message.hpp"

#include <cstring>

#include "gen3/oob.hpp"

namespace shooters_edge::net {

namespace {

constexpr int kNoMoreEntities = 99999;

bool fail(std::string& error, std::string what) {
  error = std::move(what);
  return false;
}

bool read_game_state(Q3ServerStream& s, ge::gen3::BitReader& r, std::string& error) {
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
    if (op == kQ3SvcEnd) break;
    if (op == kQ3SvcConfigString) {
      const int index = r.read_short();
      if (index < 0 || index >= kQ3ConfigStrings)
        return fail(error, "a game state's config string has index " + std::to_string(index) +
                               ", past the " + std::to_string(kQ3ConfigStrings) + " there are");
      std::string text = r.read_big_string();
      chars += text.size() + 1;
      if (chars > kQ3GameStateChars)
        return fail(error, "a game state's config strings pass their room of " +
                               std::to_string(kQ3GameStateChars) + " characters");
      s.game.strings[size_t(index)] = std::move(text);
    } else if (op == kQ3SvcBaseline) {
      const int number = r.read_bits(kQ3EntityBits);
      static const Q3EntityState kZero = {};
      q3_read_entity(r, kZero, s.game.baselines[size_t(number)], number);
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

void read_command(Q3ServerStream& s, ge::gen3::BitReader& r, Q3MessageNews& news) {
  const int32_t sequence = r.read_long();
  std::string text = r.read_string();
  if (news.last_sent < news.first_sent) news.first_sent = sequence;
  news.last_sent = sequence;
  if (s.command_sequence >= sequence) return;  // a repeat
  s.command_sequence = sequence;
  s.commands[size_t(sequence & (kQ3ReliableCommands - 1))] = std::move(text);
  if (news.last_command < news.first_command) news.first_command = sequence;
  news.last_command = sequence;
}

// The next entity of `old` from index `at` (its number, or kNoMoreEntities at the list's end).
struct OldWalk {
  const Q3ServerStream& s;
  const Q3Snapshot* old;
  int at = 0;
  int number() const {
    return old && at < old->entity_count ? s.entity(*old, at).number : kNoMoreEntities;
  }
  const Q3EntityState& state() const {
    static const Q3EntityState none{};
    return old ? s.entity(*old, at) : none;
  }
};

// One entity of the new snapshot put in the ring: `base` as it is (`unchanged`) or with the
// message's delta; a removal adds nothing.
void add_entity(Q3ServerStream& s, ge::gen3::BitReader& r, Q3Snapshot& snap, int number,
                const Q3EntityState& base, bool unchanged) {
  Q3EntityState& slot = s.entities[size_t(s.entities_read & (kQ3StreamEntities - 1))];
  if (unchanged) {
    slot = base;
  } else {
    // `base` may live in the ring too, but never in this slot: a base's entities are at least
    // one snapshot old, and a snapshot whose base the ring has overrun is not valid anyway.
    const Q3EntityState from = base;
    if (!q3_read_entity(r, from, slot, number)) return;
  }
  s.entities_read++;
  snap.entity_count++;
}

bool read_entities(Q3ServerStream& s, ge::gen3::BitReader& r, const Q3Snapshot* old,
                   Q3Snapshot& snap, std::string& error) {
  snap.first_entity = s.entities_read;
  snap.entity_count = 0;
  OldWalk walk{s, old};
  for (;;) {
    const int number = r.read_bits(kQ3EntityBits);
    if (number == kQ3EntityNone) break;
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
    if (snap.entity_count > kQ3MaxEntities)
      return fail(error, "a snapshot lists more entities than there are numbers");
  }
  for (; walk.number() != kNoMoreEntities; walk.at++)
    add_entity(s, r, snap, walk.number(), walk.state(), true);
  return true;
}

bool read_snapshot(Q3ServerStream& s, ge::gen3::BitReader& r, int32_t sequence, Q3MessageNews& news,
                   std::string& error) {
  Q3Snapshot snap;
  snap.command_sequence = s.command_sequence;
  snap.server_time = r.read_long();
  snap.message = sequence;
  const int back = r.read_byte();
  snap.delta_message = back > 0 ? sequence - back : -1;
  snap.flags = uint8_t(r.read_byte());

  const Q3Snapshot* old = nullptr;
  if (snap.delta_message <= 0) {
    snap.valid = true;
  } else {
    old = &s.snapshots[size_t(snap.delta_message & (kQ3SnapshotBackup - 1))];
    // Its base must still be the snapshot of that message, good itself, its entities not yet
    // overwritten in the ring.
    if (!old->valid)
      news.thrown_why = "it was built on a snapshot that was never good";
    else if (old->message != snap.delta_message)
      news.thrown_why = "the snapshot it was built on is too old";
    else if (s.entities_read - old->first_entity > kQ3StreamEntities - 128)
      news.thrown_why = "the things it was built on are too old";
    snap.valid = news.thrown_why.empty();
  }

  const int area_bytes = r.read_byte();
  if (area_bytes < 0 || area_bytes > kQ3AreaBytes)
    return fail(error, "a snapshot's area list is " + std::to_string(area_bytes) +
                           " bytes, past its " + std::to_string(kQ3AreaBytes));
  snap.area_bytes = uint8_t(area_bytes);
  r.read_data({snap.areas, size_t(area_bytes)});

  q3_read_player(r, old ? &old->player : nullptr, snap.player);
  if (r.damaged) return fail(error, "a snapshot's player state is damaged");
  if (!read_entities(s, r, old, snap, error)) return false;

  news.snapshot = true;
  if (!snap.valid) return true;
  // The snapshots of every message between the last good one and this were lost or not valid.
  int32_t lost = s.newest.message + 1;
  if (snap.message - lost >= kQ3SnapshotBackup) lost = snap.message - (kQ3SnapshotBackup - 1);
  for (; lost < snap.message; lost++)
    s.snapshots[size_t(lost & (kQ3SnapshotBackup - 1))].valid = false;
  s.newest = snap;
  s.snapshots[size_t(snap.message & (kQ3SnapshotBackup - 1))] = snap;
  news.snapshot_valid = true;
  return true;
}

bool read_download(ge::gen3::BitReader& r, Q3MessageNews& news, std::string& error) {
  Q3DownloadBlock d;
  d.block = r.read_short() & 0xFFFF;
  if (d.block == 0) {
    d.file_size = r.read_long();
    if (d.file_size < 0) {
      d.refusal = r.read_string();
      news.downloads.push_back(std::move(d));
      return true;
    }
  }
  const int size = r.read_short();
  if (size < 0 || size_t(size) > ge::gen3::kMaxMessage)
    return fail(error, "a download block's length is " + std::to_string(size));
  d.bytes.resize(size_t(size));
  r.read_data(d.bytes);
  news.downloads.push_back(std::move(d));
  return true;
}

}  // namespace

bool q3_read_server_message(Q3ServerStream& stream, int32_t sequence,
                            std::span<const uint8_t> message, Q3MessageNews& news,
                            std::string& error) {
  news = {};
  ge::gen3::BitReader r{message};
  stream.command_acknowledged = r.read_long();
  for (;;) {
    const int op = r.run_out() ? -1 : r.read_byte();
    if (op < 0) return fail(error, "a server message has no end: it was cut short");
    news.unchanged_sends = r.unchanged_sends;
    if (op == kQ3SvcEnd) return true;
    switch (op) {
      case kQ3SvcNop:
        break;
      case kQ3SvcServerCommand:
        read_command(stream, r, news);
        break;
      case kQ3SvcGameState:
        if (!read_game_state(stream, r, error)) return false;
        news.game_state = true;
        break;
      case kQ3SvcSnapshot:
        if (!read_snapshot(stream, r, sequence, news, error)) return false;
        break;
      case kQ3SvcDownload:
        if (!read_download(r, news, error)) return false;
        break;
      default:
        return fail(error, "a server message holds operation " + std::to_string(op) +
                               ", which this protocol does not have");
    }
    if (r.damaged) return fail(error, "a server message holds a code that is no byte value");
  }
}

void q3_write_game_state(ge::gen3::BitWriter& w, const Q3GameState& game) {
  w.write_byte(kQ3SvcGameState);
  w.write_long(game.command_sequence);
  for (int i = 0; i < kQ3ConfigStrings; i++) {
    if (game.strings[size_t(i)].empty()) continue;
    w.write_byte(kQ3SvcConfigString);
    w.write_short(i);
    w.write_string(game.strings[size_t(i)], ge::gen3::kBigString);
  }
  static const Q3EntityState kZero = {};
  for (const Q3EntityState& base : game.baselines) {
    if (base.number == 0) continue;
    w.write_byte(kQ3SvcBaseline);
    q3_write_entity(w, kZero, &base, true);
  }
  w.write_byte(kQ3SvcEnd);
  w.write_long(game.client);
  w.write_long(game.checksum_feed);
}

void q3_write_server_command(ge::gen3::BitWriter& w, int32_t sequence, std::string_view text) {
  w.write_byte(kQ3SvcServerCommand);
  w.write_long(sequence);
  w.write_string(text);
}

void q3_write_snapshot(ge::gen3::BitWriter& w, const Q3SnapshotOut& to, const Q3SnapshotOut* from,
                       int frames_back, std::span<const Q3EntityState> baselines) {
  w.write_byte(kQ3SvcSnapshot);
  w.write_long(to.server_time);
  w.write_byte(from ? frames_back : 0);
  w.write_byte(to.flags);
  w.write_byte(int(to.areas.size()));
  w.write_data(to.areas);
  q3_write_player(w, from ? from->player : nullptr, *to.player);

  const std::span<const Q3EntityState> old =
      from ? from->entities : std::span<const Q3EntityState>{};
  size_t o = 0, n = 0;
  while (n < to.entities.size() || o < old.size()) {
    const int new_number = n < to.entities.size() ? to.entities[n].number : kNoMoreEntities;
    const int old_number = o < old.size() ? old[o].number : kNoMoreEntities;
    if (new_number == old_number) {
      q3_write_entity(w, old[o], &to.entities[n], false);
      o++, n++;
    } else if (new_number < old_number) {
      q3_write_entity(w, baselines[size_t(new_number)], &to.entities[n], true);
      n++;
    } else {
      q3_write_entity(w, old[o], nullptr, true);
      o++;
    }
  }
  w.write_bits(kQ3EntityNone, kQ3EntityBits);
}

bool q3_rewrite_server_message(const Q3ServerStream& s, const Q3MessageNews& news,
                               ge::gen3::BitWriter& w) {
  if (!news.downloads.empty() || (news.snapshot && !news.snapshot_valid)) return false;
  if (news.game_state && news.snapshot) return false;
  w.write_long(s.command_acknowledged);
  for (int32_t c = news.first_sent; c <= news.last_sent; c++)
    q3_write_server_command(w, c, s.command(c));
  if (news.game_state) q3_write_game_state(w, s.game);
  if (news.snapshot) {
    const Q3Snapshot& snap = s.newest;
    const auto entities_of = [&s](const Q3Snapshot& of) {
      std::vector<Q3EntityState> list(size_t(of.entity_count));
      for (int i = 0; i < of.entity_count; i++) list[size_t(i)] = s.entity(of, i);
      return list;
    };
    const std::vector<Q3EntityState> now = entities_of(snap);
    const Q3SnapshotOut to{
        snap.server_time, snap.flags, {snap.areas, snap.area_bytes}, &snap.player, now};
    if (snap.delta_message <= 0) {
      q3_write_snapshot(w, to, nullptr, 0, s.game.baselines);
    } else {
      const Q3Snapshot& old = s.snapshots[size_t(snap.delta_message & (kQ3SnapshotBackup - 1))];
      if (!old.valid || old.message != snap.delta_message) return false;
      const std::vector<Q3EntityState> before = entities_of(old);
      const Q3SnapshotOut from{
          old.server_time, old.flags, {old.areas, old.area_bytes}, &old.player, before};
      q3_write_snapshot(w, to, &from, snap.message - snap.delta_message, s.game.baselines);
    }
  }
  w.write_byte(kQ3SvcEnd);
  return !w.overflowed;
}

int q3_take_string_command(Q3GameState& game, std::string& pieces, std::string& text) {
  std::vector<std::string> words;
  ge::gen3::line_words(text, words);
  const auto word = [&words](size_t i) { return i < words.size() ? words[i] : std::string(); };
  if (word(0) == "bcs0") {
    pieces = "cs " + word(1) + " \"" + word(2);
    return -1;
  }
  if (word(0) == "bcs1") {
    pieces += word(2);
    return -1;
  }
  if (word(0) == "bcs2") {
    text = pieces + word(2) + "\"";
    pieces.clear();
    words.clear();
    ge::gen3::line_words(text, words);
  }
  if (word(0) != "cs") return -1;
  const int index = ge::gen3::packet_number(word(1));
  if (index < 0 || index >= kQ3ConfigStrings) return -1;
  std::string value;
  for (size_t i = 2; i < words.size(); i++) {
    if (i > 2) value += ' ';
    value += words[i];
  }
  game.strings[size_t(index)] = std::move(value);
  return index;
}

}  // namespace shooters_edge::net
