// THE WALK OVER A RECORDING'S RECORDS, for MVDZ: every byte of a segment met in order, each number
// coded in the field and context its place in the recording gives it, with what the same player,
// entity, stat or slot said last as the guess. The walk is written once for the coder's three
// sides (mvdz_coder.hpp), so packing, unpacking and measuring a command cannot disagree on a
// layout.
//
//   record  := time u8, type u8, then by its kind (type & 7): 8 bytes (2), a player mask and a
//              payload (3), or a payload (1 4 5 6); a payload is its length and its commands
//   hidden  := kind 3 with an empty mask: the players' own commands, 29 bytes each
//
// A payload's commands are walked while their layouts are known; from the first unknown one the
// rest is a TAIL of plain bytes. The reader is told where it starts, so it needs no guess of its
// own.
//
// Everything a walk remembers is `Memory`, all zero at a segment's start.
//
// ge:summary MVDZ's walk over a multiview recording's records, players, entities and usercmds
// ge:keywords mvdz mvd walk record payload player entity packet-entities usercmd entity-updates
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_mvdz_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

#include "shooters_edge/games/q1/net/mvdz_coder.hpp"

namespace shooters_edge::net::mvdz {

// How a segment's numbers are laid out: a map's coordinates and angles by the protocol extension
// its server told of, and whether entities come as per-slot updates.
struct Shape {
  int coordinate = 2;
  int angle = 1;  // an entity's; a player's is always 2
  bool updates = false;
};
inline constexpr uint8_t kShapes = 6;
constexpr Shape shape_of(uint8_t mode) {
  return {
      .coordinate = mode % 3 == 0 ? 2 : 4, .angle = mode % 3 == 2 ? 2 : 1, .updates = mode >= 3};
}

// One number followed through a segment: what it was, how it last moved, how wrong the guess was.
struct Track {
  uint32_t last = 0;
  int32_t velocity = 0, residual = 0;
};

struct Memory {
  struct Player {
    std::array<uint8_t, 2> flags{};
    uint8_t frame = 0, age = 0;
    int32_t time = 0, interval = 0;
    std::array<Track, 6> tracks{};
  };
  struct Entity {
    uint8_t frame = 0;
    std::array<Track, 6> tracks{};
  };
  struct User {
    std::array<uint8_t, 10> fields{};
    std::array<Track, 3> angles{};
  };
  struct Update {
    std::array<uint8_t, 4> fields{};
    uint8_t frame = 0;
    std::array<uint8_t, 10> bytes{};
    std::array<Track, 6> tracks{};
    std::array<Track, 3> speeds{};
  };

  uint8_t time_byte = 0, type_byte = 0;
  int32_t time = 0;
  uint32_t history = 0;  // the last two plain bytes
  std::array<uint8_t, 8> first{};
  std::array<std::array<uint8_t, 256>, 32> stats{};
  uint8_t header = 0, player = 0;
  uint32_t user = 0;
  std::array<uint32_t, 3> point{};
  Track update_time{};
  std::array<uint8_t, 513> follower{};
  std::array<uint8_t, 256> bits{};
  std::array<uint8_t, 2049> update_follower{};
  std::array<Player, 256> players{};
  std::array<Entity, 512> entities{};
  std::array<User, 256> users{};
  std::array<Update, 2048> updates{};
};

inline constexpr uint8_t kTail = 255;      // the command symbol before plain bytes
inline constexpr size_t kUserRecord = 29;  // a hidden payload's record
inline constexpr std::array<uint8_t, 6> kUserHead{23, 0, 0, 0, 1, 0};

template <class Side>
class Walk {
 public:
  // `spare`: a packer's memory for the commands it measures; what it holds is never read back.
  Walk(Side& side, Memory& memory, Shape shape, Memory* spare = nullptr)
      : s_(side), m_(memory), shape_(shape), spare_(spare) {}

  void records() {
    while (!s_.done() && !s_.failed) record();
  }
  void body(uint8_t command, uint32_t target);
  void usercmd();

 private:
  static bool bit(uint32_t x, int i) { return ((x >> i) & 1) != 0; }
  static int ones(uint32_t x) { return std::popcount(x); }

  void record();
  void payload(int kind, uint32_t target);
  uint8_t command(int kind, uint32_t context);
  void tail();
  void plain(size_t n);
  uint32_t word(Field f, uint32_t context, int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; i++)
      v |= uint32_t{s_.byte(f, context + static_cast<uint32_t>(i))} << (8 * i);
    return v;
  }
  void step(uint8_t& kept, Field f, uint32_t context) { kept = s_.byte(f, context, kept); }
  uint32_t near(Field f, uint32_t context, uint32_t guess) {
    int64_t off = 0;
    return s_.number(f, context, shape_.coordinate, guess, off);
  }
  void track(Track& t, Field f, int axis, int size, bool sent, int64_t change);
  void player();
  void entities();
  void sound();
  void effect();
  void updates();
  void update(uint32_t number, Memory::Update& u);
  void foretold(Memory::Update& u);

  Side& s_;
  Memory& m_;
  Shape shape_;
  Memory* spare_;
};

template <class Side>
void Walk<Side>::plain(size_t n) {
  for (; n > 0 && !s_.failed; n--)
    m_.history = low_bits(16, (m_.history << 8) | s_.byte(Field::plain, m_.history));
}

template <class Side>
void Walk<Side>::track(Track& t, Field f, int axis, int size, bool sent, int64_t change) {
  if (!sent) {
    t.velocity = t.residual = 0;
    return;
  }
  const int context = (16 * axis + std::min(magnitude_bits(t.velocity), 15)) * 24 +
                      std::min(bucket(t.residual), 23);
  int64_t off = 0;
  const uint32_t v =
      s_.number(f, static_cast<uint32_t>(context), size, int64_t{t.last} + change, off);
  const int width = f == Field::user_angle ? 16 : 8 * size;
  t.velocity =
      static_cast<int32_t>(signed_bits(width, static_cast<uint64_t>(int64_t{v} - int64_t{t.last})));
  t.last = v;
  t.residual = static_cast<int32_t>(off);
}

// --- records and payloads ------------------------------------------------------------------------

template <class Side>
void Walk<Side>::record() {
  m_.time_byte = s_.byte(Field::time, m_.type_byte + 256u * (m_.time_byte & 15u));
  m_.type_byte = s_.byte(Field::type, m_.type_byte + (m_.time_byte != 0 ? 256u : 0u));
  m_.time += m_.time_byte;
  int kind = m_.type_byte & 7;
  if (kind == 0 || kind == 7) s_.failed = true;
  if (s_.failed) return;
  if (kind == 2) return plain(8);
  if (kind == 3 && word(Field::mask, 0, 4) == 0) kind = 7;
  const uint32_t target = m_.type_byte >> 3;
  if constexpr (Side::kReads) {
    const size_t length_at = s_.at();
    for (int i = 0; i < 4; i++) s_.put(0);
    payload(kind, target);
    if (!s_.failed) s_.patch(length_at, static_cast<uint32_t>(s_.at() - length_at - 4));
  } else {
    if (s_.left().size() < 4) {
      s_.failed = true;
      return;
    }
    const uint32_t length = s_.u32(0);
    for (int i = 0; i < 4; i++) s_.put(0);
    if (length > s_.left().size()) {
      s_.failed = true;
      return;
    }
    s_.end_at(s_.at() + length);
    payload(kind, target);
    s_.end_at(s_.whole());
  }
}

template <class Side>
void Walk<Side>::payload(int kind, uint32_t target) {
  uint8_t& first = m_.first[static_cast<size_t>(kind)];
  const uint32_t row = (static_cast<uint32_t>(kind) * 8 + first) * 64;
  uint8_t before = 0;
  while (!s_.failed) {
    const uint8_t c = command(kind, row + before);
    if (before == 0) first = c & 7;
    if (c == 0 || s_.failed) return;
    if (c == kTail) return tail();
    before = c;
    if (kind == 7) {
      if (c != 1) s_.failed = true;
      usercmd();
    } else {
      s_.put(c);
      body(c, target);
    }
  }
}

// The next command's symbol: read, or chosen by what the unread bytes turn out to be.
template <class Side>
uint8_t Walk<Side>::command(int kind, uint32_t context) {
  if constexpr (Side::kReads) {
    return s_.symbol(Field::command, context);
  } else {
    const auto rest = s_.left();
    uint8_t c = 0;
    if (!rest.empty() && kind == 7) {
      Prober probe(rest);
      const bool known = rest.size() >= kUserRecord &&
                         std::equal(kUserHead.begin(), kUserHead.end(), rest.begin());
      if (known) Walk<Prober>(probe, *spare_, shape_).usercmd();
      c = known && !probe.failed ? 1 : kTail;
    } else if (!rest.empty()) {
      Prober probe(rest.subspan(1));
      Walk<Prober>(probe, *spare_, shape_).body(rest[0], 0);
      c = probe.failed ? kTail : rest[0];
    }
    s_.symbol(Field::command, context, c);
    return c;
  }
}

template <class Side>
void Walk<Side>::tail() {
  uint32_t n = 0;
  if constexpr (Side::kReads) {
    for (uint32_t i = 0; i < 3; i++) n |= uint32_t{s_.symbol(Field::length, i)} << (8 * i);
    if (n == 0) s_.failed = true;
  } else {
    n = static_cast<uint32_t>(s_.left().size());
    for (uint32_t i = 0; i < 3; i++)
      s_.symbol(Field::length, i, static_cast<uint8_t>(n >> (8 * i)));
  }
  plain(n);
}

template <class Side>
void Walk<Side>::body(uint8_t command, uint32_t target) {
  switch (command) {
    case 1:
    case 27:
    case 28:
    case 34:
    case 35:
      return;
    case 3: {
      const uint8_t index = s_.byte(Field::stat_index, 0);
      return step(m_.stats[target][index], Field::stat_value, index);
    }
    case 6:
      return sound();
    case 14:
    case 36:
      return plain(3);
    case 19:
      return plain(2 + 3 * static_cast<size_t>(shape_.coordinate));
    case 23:
      return effect();
    case 24:
    case 32:
    case 44:
      return plain(1);
    case 37:
    case 38:
      return plain(5);
    case 39:
    case 53:
      return plain(2);
    case 42:
      return player();
    case 47:
      return entities();
    case 48:
      step(m_.header, Field::header, 0);
      return entities();
    case 86:
      if (shape_.updates) return updates();
      break;
    default:
      break;
  }
  s_.failed = true;
}

// --- what moves ----------------------------------------------------------------------------------

template <class Side>
void Walk<Side>::player() {
  m_.player = s_.byte(Field::player, m_.player);
  Memory::Player& p = m_.players[m_.player];
  for (uint32_t i = 0; i < 2; i++) p.flags[i] = s_.byte(Field::flags, 256 * i + p.flags[i]);
  const uint32_t flags = p.flags[0] | (uint32_t{p.flags[1]} << 8);
  const uint8_t frame = s_.byte(Field::frame, p.frame + 256u * p.age, p.frame);
  p.age = frame == p.frame ? static_cast<uint8_t>(std::min(7, p.age + 1)) : uint8_t{0};
  p.frame = frame;
  const int32_t interval = std::min(m_.time - p.time, 32767);
  for (int j = 0; j < 6; j++) {
    Track& t = p.tracks[static_cast<size_t>(j)];
    const int size = j < 3 ? shape_.coordinate : 2;
    int64_t change = t.velocity;
    if (size == 2 && p.interval != 0) change = change * interval / p.interval;
    track(t, j < 3 ? Field::player_origin : Field::player_angle, j % 3, size, bit(flags, j),
          change);
  }
  p.time = m_.time;
  p.interval = interval;
  plain(static_cast<size_t>(ones(flags & 0x0CC0)));  // model, skin, effects, weapon frame
}

template <class Side>
void Walk<Side>::entities() {
  constexpr std::array<int, 3> kTurned{0, 12, 1};
  uint32_t last = 512;
  while (!s_.failed) {
    uint8_t& gap = m_.follower[last];
    const uint8_t low = s_.byte(Field::gap, gap, static_cast<uint8_t>(last));
    gap = static_cast<uint8_t>(low - last);
    const uint8_t high = s_.byte(Field::bits, m_.bits[low]);
    const uint32_t head = low | (uint32_t{high} << 8);
    if (head == 0) return;
    last = head & 511;
    m_.bits[low] = high;
    uint32_t flags = head & 0xFE00;
    if (bit(flags, 15)) flags |= s_.byte(Field::more, high);
    uint32_t more = 0;
    if (bit(flags, 7)) {
      more = s_.byte(Field::more, 256);
      if (bit(more, 7)) more |= uint32_t{s_.byte(Field::more, 257)} << 8;
    }
    if (bit(flags, 2))
      plain(1);
    else if (bit(more, 3))
      plain(2);
    Memory::Entity& e = m_.entities[last];
    if (bit(flags, 13)) step(e.frame, Field::entity_frame, 0);
    plain(static_cast<size_t>(ones((flags >> 3) & 7)));
    for (size_t i = 0; i < 3; i++) {
      const int axis = static_cast<int>(i);
      Track& t = e.tracks[i];
      track(t, Field::entity_origin, axis, shape_.coordinate, bit(flags, 9 + axis), t.velocity);
      track(e.tracks[3 + i], Field::entity_angle, axis, shape_.angle, bit(flags, kTurned[i]), 0);
    }
    plain(static_cast<size_t>(ones(more & 7)) + (bit(more, 10) ? 3U : 0U));
  }
}

template <class Side>
void Walk<Side>::sound() {
  const uint32_t channel = word(Field::channel, 0, 2);
  plain(static_cast<size_t>(ones(channel >> 14)));
  const uint8_t sample = s_.byte(Field::sound, channel & 7);
  const uint32_t number = (channel >> 3) & 1023;
  const std::array<Track, 6>& from = number >= 1 && number <= 32 ? m_.players[number - 1].tracks
                                                                 : m_.entities[number & 511].tracks;
  for (size_t i = 0; i < 3; i++) near(Field::sound_origin, sample, from[i].last);
}

template <class Side>
void Walk<Side>::effect() {
  const uint8_t kind = s_.byte(Field::effect, 0);
  if (kind > 13) {
    s_.failed = true;
    return;
  }
  if (kind == 2 || kind == 12) plain(1);      // a count
  if (kind == 5 || kind == 6 || kind == 9) {  // a beam: its owner and where it starts
    const uint32_t number = word(Field::channel, 2, 2);
    const bool player = number >= 1 && number <= 32;
    for (size_t i = 0; i < 3; i++)
      m_.point[i] = near(Field::temp_origin, 0, player ? m_.players[number - 1].tracks[i].last : 0);
  }
  for (uint32_t& p : m_.point) p = near(Field::temp_origin, kind + 1u, p);
}

template <class Side>
void Walk<Side>::usercmd() {
  for (const uint8_t b : kUserHead) s_.put(b);
  const uint8_t number = s_.byte(Field::user, m_.user);
  m_.user = low_bits(10, (m_.user << 5) | (number & 31u));
  Memory::User& u = m_.users[number];
  for (uint32_t j = 0; j < u.fields.size(); j++) {
    if (j == 2)  // the view stands between the command's length and its moves
      for (size_t i = 0; i < 3; i++)
        track(u.angles[i], Field::user_angle, static_cast<int>(i), 4, true, u.angles[i].velocity);
    u.fields[j] = s_.byte(Field::user_byte, 256 * j + u.fields[j]);
  }
}

// --- entities by slot ----------------------------------------------------------------------------

template <class Side>
void Walk<Side>::updates() {
  track(m_.update_time, Field::update_time, 0, 4, true, m_.update_time.velocity);
  uint32_t last = 2048;
  uint8_t last_high = 0;
  while (!s_.failed) {
    uint8_t& gap = m_.update_follower[last];
    const uint8_t low = s_.byte(Field::gap, gap, static_cast<uint8_t>(last));
    gap = static_cast<uint8_t>(low - last);
    const uint32_t context = (low < low_bits(8, last) ? 1u : 0u) + (low == 0 ? 2u : 0u);
    const uint8_t high = s_.byte(Field::update_index, context, last_high);
    const uint32_t head = low | (uint32_t{high} << 8);
    if (head == 0) return;
    last_high = high & 63;
    uint32_t number = head & 16383;
    if (bit(head, 14)) number |= uint32_t{s_.byte(Field::update_extra, 0)} << 14;
    last = number & 2047;
    if (!bit(head, 15)) update(number, m_.updates[last]);
  }
}

template <class Side>
void Walk<Side>::update(uint32_t number, Memory::Update& u) {
  uint32_t fields = 0;
  for (uint32_t i = 0; i < 4; i++) {
    if (i > 0 && !bit(fields, static_cast<int>(8 * i) - 1)) break;
    u.fields[i] = s_.byte(Field::update_fields, 256 * i + u.fields[i]);
    fields |= uint32_t{u.fields[i]} << (8 * i);
  }
  const auto has = [fields](int i) { return bit(fields, i) ? size_t{1} : size_t{0}; };
  if (bit(fields, 18) || bit(fields, 30) || bit(fields, 31)) {
    s_.failed = true;
    return;
  }
  const size_t wide = has(9);
  if (bit(fields, 0)) {
    step(u.frame, Field::frame, u.frame);
    plain(wide);
  }
  const bool player = number >= 1 && number <= 32;
  for (int i = 0; i < 3; i++) {
    Track& t = u.tracks[static_cast<size_t>(i)];
    track(t, player ? Field::player_origin : Field::entity_origin, i, shape_.coordinate,
          bit(fields, i == 2 ? 2 : 1), t.velocity);
  }
  for (const int i : {0, 2, 1})
    track(u.tracks[3 + static_cast<size_t>(i)], player ? Field::player_angle : Field::entity_angle,
          i, bit(fields, 6) ? 2 : shape_.angle, bit(fields, i == 1 ? 4 : 3), 0);
  constexpr std::array<size_t, 4> kEffects{0, 1, 2, 4};
  plain(kEffects[has(5) + 2 * has(29)]);
  if (bit(fields, 6)) foretold(u);
  plain((1 + wide) * (has(10) + has(11)) + static_cast<size_t>(ones(fields & 0x35000)) +
        2 * has(13));
  if (bit(fields, 19) && (s_.byte(Field::update_extra, 1) & 7) >= 6) plain(1);
  if (bit(fields, 20)) {
    plain(1);
    plain(bit(s_.byte(Field::update_extra, 2), 7) ? 2 : 1);
  }
  plain(10 * has(21));
  if (bit(fields, 22)) {
    plain(1);
    plain(bit(s_.byte(Field::update_extra, 3), 7) ? 2 : 0);
  }
  plain(3 * has(24) + 5 * has(25) + has(26) + (1 + wide) * has(27) + 2 * has(28));
}

// What a player's own client needs to carry his move on: his command and his speed.
template <class Side>
void Walk<Side>::foretold(Memory::Update& u) {
  const auto kept = [&](uint32_t k) {
    return u.bytes[k] = s_.byte(Field::update_byte, 256 * k + u.bytes[k]);
  };
  const uint32_t flags = kept(6);
  for (uint32_t k = 0; k < 6; k++)
    if (bit(flags, static_cast<int>(k / 2))) kept(k);
  if (bit(flags, 3)) kept(7);
  for (int i = 0; i < 3; i++) {
    Track& t = u.speeds[static_cast<size_t>(i)];
    track(t, Field::speed, i, 2, bit(flags, i == 2 ? 5 : 4), t.velocity);
  }
  if (bit(flags, 6)) kept(8);
  if (bit(flags, 7)) plain(bit(kept(9), 7) ? 1 : 0);
}

}  // namespace shooters_edge::net::mvdz
