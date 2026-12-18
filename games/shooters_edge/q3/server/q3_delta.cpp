// The field tables and the delta codec over them: one writer and one reader of "the fields that
// changed" serve the entity's state and the player's, which differ only in the bit an entity
// spends on a zero.
//
// The tables' order and bit counts are the protocol's, as Quake III Arena's source release sets
// them: Copyright (C) 1999-2005 Id Software, Inc., GPL-2.0-or-later.
//
// ge:summary Quake III Arena's delta codec: the two field tables, changed fields written and read
// ge:keywords q3 delta field-table entity-fields player-fields changed-fields small-float keyed
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_delta_test.cpp
#include "shooters_edge/q3/server/q3_delta.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstring>

namespace shooters_edge::net {

namespace {

constexpr int kSmallFloatBits = 13;
constexpr int kSmallFloatBias = 1 << (kSmallFloatBits - 1);

#define Q3_ENTITY(field, bits) \
  Q3Field { #field, uint16_t(offsetof(Q3EntityState, field) / 4), bits }
constexpr Q3Field kEntityFields[] = {
    Q3_ENTITY(pos.time, 32),
    Q3_ENTITY(pos.base[0], 0),
    Q3_ENTITY(pos.base[1], 0),
    Q3_ENTITY(pos.delta[0], 0),
    Q3_ENTITY(pos.delta[1], 0),
    Q3_ENTITY(pos.base[2], 0),
    Q3_ENTITY(apos.base[1], 0),
    Q3_ENTITY(pos.delta[2], 0),
    Q3_ENTITY(apos.base[0], 0),
    Q3_ENTITY(event, 10),
    Q3_ENTITY(angles2[1], 0),
    Q3_ENTITY(type, 8),
    Q3_ENTITY(torso_anim, 8),
    Q3_ENTITY(event_parm, 8),
    Q3_ENTITY(legs_anim, 8),
    Q3_ENTITY(ground_entity, kQ3EntityBits),
    Q3_ENTITY(pos.kind, 8),
    Q3_ENTITY(flags, 19),
    Q3_ENTITY(other_entity, kQ3EntityBits),
    Q3_ENTITY(weapon, 8),
    Q3_ENTITY(client, 8),
    Q3_ENTITY(angles[1], 0),
    Q3_ENTITY(pos.duration, 32),
    Q3_ENTITY(apos.kind, 8),
    Q3_ENTITY(origin[0], 0),
    Q3_ENTITY(origin[1], 0),
    Q3_ENTITY(origin[2], 0),
    Q3_ENTITY(solid, 24),
    Q3_ENTITY(powerups, 16),
    Q3_ENTITY(model, 8),
    Q3_ENTITY(other_entity2, kQ3EntityBits),
    Q3_ENTITY(loop_sound, 8),
    Q3_ENTITY(generic1, 8),
    Q3_ENTITY(origin2[2], 0),
    Q3_ENTITY(origin2[0], 0),
    Q3_ENTITY(origin2[1], 0),
    Q3_ENTITY(model2, 8),
    Q3_ENTITY(angles[0], 0),
    Q3_ENTITY(time, 32),
    Q3_ENTITY(apos.time, 32),
    Q3_ENTITY(apos.duration, 32),
    Q3_ENTITY(apos.base[2], 0),
    Q3_ENTITY(apos.delta[0], 0),
    Q3_ENTITY(apos.delta[1], 0),
    Q3_ENTITY(apos.delta[2], 0),
    Q3_ENTITY(time2, 32),
    Q3_ENTITY(angles[2], 0),
    Q3_ENTITY(angles2[0], 0),
    Q3_ENTITY(angles2[2], 0),
    Q3_ENTITY(constant_light, 32),
    Q3_ENTITY(frame, 16),
};
#undef Q3_ENTITY
// Every word of the record but its number is a field.
static_assert(std::size(kEntityFields) + 1 == sizeof(Q3EntityState) / 4);

#define Q3_PLAYER(field, bits) \
  Q3Field { #field, uint16_t(offsetof(Q3PlayerState, field) / 4), bits }
constexpr Q3Field kPlayerFields[] = {
    Q3_PLAYER(command_time, 32),
    Q3_PLAYER(origin[0], 0),
    Q3_PLAYER(origin[1], 0),
    Q3_PLAYER(bob_cycle, 8),
    Q3_PLAYER(velocity[0], 0),
    Q3_PLAYER(velocity[1], 0),
    Q3_PLAYER(view_angles[1], 0),
    Q3_PLAYER(view_angles[0], 0),
    Q3_PLAYER(weapon_time, -16),
    Q3_PLAYER(origin[2], 0),
    Q3_PLAYER(velocity[2], 0),
    Q3_PLAYER(legs_timer, 8),
    Q3_PLAYER(move_time, -16),
    Q3_PLAYER(event_sequence, 16),
    Q3_PLAYER(torso_anim, 8),
    Q3_PLAYER(movement_dir, 4),
    Q3_PLAYER(events[0], 8),
    Q3_PLAYER(legs_anim, 8),
    Q3_PLAYER(events[1], 8),
    Q3_PLAYER(move_flags, 16),
    Q3_PLAYER(ground_entity, kQ3EntityBits),
    Q3_PLAYER(weapon_state, 4),
    Q3_PLAYER(entity_flags, 16),
    Q3_PLAYER(external_event, 10),
    Q3_PLAYER(gravity, 16),
    Q3_PLAYER(speed, 16),
    Q3_PLAYER(delta_angles[1], 16),
    Q3_PLAYER(external_event_parm, 8),
    Q3_PLAYER(view_height, -8),
    Q3_PLAYER(damage_event, 8),
    Q3_PLAYER(damage_yaw, 8),
    Q3_PLAYER(damage_pitch, 8),
    Q3_PLAYER(damage_count, 8),
    Q3_PLAYER(generic1, 8),
    Q3_PLAYER(move_type, 8),
    Q3_PLAYER(delta_angles[0], 16),
    Q3_PLAYER(delta_angles[2], 16),
    Q3_PLAYER(torso_timer, 12),
    Q3_PLAYER(event_parms[0], 8),
    Q3_PLAYER(event_parms[1], 8),
    Q3_PLAYER(client, 8),
    Q3_PLAYER(weapon, 5),
    Q3_PLAYER(view_angles[2], 0),
    Q3_PLAYER(grapple_point[0], 0),
    Q3_PLAYER(grapple_point[1], 0),
    Q3_PLAYER(grapple_point[2], 0),
    Q3_PLAYER(jumppad_entity, 10),
    Q3_PLAYER(loop_sound, 16),
};
#undef Q3_PLAYER

// A record as its 32-bit words.
template <class Record>
const int32_t* words(const Record& r) {
  return reinterpret_cast<const int32_t*>(&r);
}
template <class Record>
int32_t* words(Record& r) {
  return reinterpret_cast<int32_t*>(&r);
}

// How many of the table's leading fields a delta must cover: one past the last that differs.
int covered(std::span<const Q3Field> fields, const int32_t* from, const int32_t* to) {
  int count = 0;
  for (size_t i = 0; i < fields.size(); i++)
    if (from[fields[i].word] != to[fields[i].word]) count = int(i) + 1;
  return count;
}

// Whether a float goes as a small whole number, and that number.
bool small_float(float f, int& whole) {
  if (!(f >= float(-kSmallFloatBias) && f < float(kSmallFloatBias))) return false;
  whole = int(f);
  return float(whole) == f;
}

// The first `count` fields of `to` against `from`, each behind its changed bit; `zero_bit`: a
// changed field first says whether it is zero (an entity's).
void write_fields(ge::gen3::BitWriter& w, std::span<const Q3Field> fields, int count,
                  const int32_t* from, const int32_t* to, bool zero_bit) {
  for (int i = 0; i < count; i++) {
    const Q3Field& f = fields[size_t(i)];
    const int32_t value = to[f.word];
    if (value == from[f.word]) {
      w.write_bits(0, 1);
      continue;
    }
    w.write_bits(1, 1);
    if (f.bits == 0) {
      const float real = std::bit_cast<float>(value);
      if (zero_bit) {
        w.write_bits(real == 0.0f ? 0 : 1, 1);
        if (real == 0.0f) continue;
      }
      int whole = 0;
      if (small_float(real, whole)) {
        w.write_bits(0, 1);
        w.write_bits(whole + kSmallFloatBias, kSmallFloatBits);
      } else {
        w.write_bits(1, 1);
        w.write_bits(value, 32);
      }
    } else {
      if (zero_bit) {
        w.write_bits(value == 0 ? 0 : 1, 1);
        if (value == 0) continue;
      }
      w.write_bits(value, f.bits);
    }
  }
}

// The reverse: the first `count` fields read into `to`, the rest of the table copied from `from`.
void read_fields(ge::gen3::BitReader& r, std::span<const Q3Field> fields, int count,
                 const int32_t* from, int32_t* to, bool zero_bit) {
  for (size_t i = 0; i < fields.size(); i++) {
    const Q3Field& f = fields[i];
    const int32_t was = from[f.word];
    if (int(i) >= count || !r.read_bits(1)) {
      to[f.word] = was;
      continue;
    }
    if (zero_bit && !r.read_bits(1)) {
      to[f.word] = 0;  // an integer's zero and a float's are the same bits
    } else if (f.bits != 0) {
      to[f.word] = r.read_bits(f.bits);
    } else if (!r.read_bits(1)) {
      to[f.word] = std::bit_cast<int32_t>(float(r.read_bits(kSmallFloatBits) - kSmallFloatBias));
    } else {
      to[f.word] = r.read_bits(32);
    }
    if (to[f.word] == was) r.unchanged_sends++;
  }
}

// One of the player's four lists against the old one: a bit, then a mask and the changed entries.
void write_list(ge::gen3::BitWriter& w, const int32_t* from, const int32_t* to, int entry_bits) {
  int mask = 0;
  for (int i = 0; i < 16; i++)
    if (to[i] != from[i]) mask |= 1 << i;
  w.write_bits(mask ? 1 : 0, 1);
  if (!mask) return;
  w.write_bits(mask, 16);
  for (int i = 0; i < 16; i++)
    if (mask & (1 << i)) w.write_bits(to[i], entry_bits);
}

void read_list(ge::gen3::BitReader& r, int32_t* to, bool wide) {
  if (!r.read_bits(1)) return;
  const int mask = r.read_short();
  for (int i = 0; i < 16; i++) {
    if (!(mask & (1 << i))) continue;
    const int32_t was = to[i];
    to[i] = wide ? r.read_long() : r.read_short();
    if (to[i] == was) r.unchanged_sends++;
  }
}

bool lists_differ(const Q3PlayerState& a, const Q3PlayerState& b) {
  return std::memcmp(a.stats, b.stats, sizeof(a.stats)) != 0 ||
         std::memcmp(a.persistant, b.persistant, sizeof(a.persistant)) != 0 ||
         std::memcmp(a.ammo, b.ammo, sizeof(a.ammo)) != 0 ||
         std::memcmp(a.powerups, b.powerups, sizeof(a.powerups)) != 0;
}

// A command's time, and whether anything else of it changed.
void write_command_time(ge::gen3::BitWriter& w, const Q3Command& from, const Q3Command& to) {
  // The difference is taken as a wrapping 32-bit one, as the times are.
  const int32_t ahead = int32_t(uint32_t(to.server_time) - uint32_t(from.server_time));
  if (ahead < 256) {
    w.write_bits(1, 1);
    w.write_bits(ahead, 8);
  } else {
    w.write_bits(0, 1);
    w.write_bits(to.server_time, 32);
  }
}

void read_command_time(ge::gen3::BitReader& r, const Q3Command& from, Q3Command& to) {
  if (r.read_bits(1))
    to.server_time = int32_t(uint32_t(from.server_time) + uint32_t(r.read_bits(8)));
  else
    to.server_time = r.read_bits(32);
}

// One value of a command behind its changed bit, XORed with `key` (0: plain).
void write_keyed(ge::gen3::BitWriter& w, uint32_t key, int32_t from, int32_t to, int bits) {
  if (from == to) {
    w.write_bits(0, 1);
    return;
  }
  w.write_bits(1, 1);
  w.write_bits(int32_t(uint32_t(to) ^ key), bits);
}

int32_t read_keyed(ge::gen3::BitReader& r, uint32_t key, int32_t from, int bits) {
  if (!r.read_bits(1)) return from;
  return int32_t((uint32_t(r.read_bits(bits)) ^ key) & ((1u << bits) - 1));
}

// A command's values after its time, in wire order: how to take each from a command, how to put
// it back, and how many bits it travels in. Writing and reading walk the one table.
struct CommandValue {
  int32_t (*get)(const Q3Command&);
  void (*set)(Q3Command&, int32_t);
  int bits;
};

constexpr CommandValue kCommandValues[] = {
    {[](const Q3Command& c) { return c.angles[0]; },
     [](Q3Command& c, int32_t v) { c.angles[0] = v; }, 16},
    {[](const Q3Command& c) { return c.angles[1]; },
     [](Q3Command& c, int32_t v) { c.angles[1] = v; }, 16},
    {[](const Q3Command& c) { return c.angles[2]; },
     [](Q3Command& c, int32_t v) { c.angles[2] = v; }, 16},
    {[](const Q3Command& c) { return int32_t(c.forward_move); },
     [](Q3Command& c, int32_t v) { c.forward_move = int8_t(v); }, 8},
    {[](const Q3Command& c) { return int32_t(c.right_move); },
     [](Q3Command& c, int32_t v) { c.right_move = int8_t(v); }, 8},
    {[](const Q3Command& c) { return int32_t(c.up_move); },
     [](Q3Command& c, int32_t v) { c.up_move = int8_t(v); }, 8},
    {[](const Q3Command& c) { return c.buttons; }, [](Q3Command& c, int32_t v) { c.buttons = v; },
     16},
    {[](const Q3Command& c) { return int32_t(c.weapon); },
     [](Q3Command& c, int32_t v) { c.weapon = uint8_t(v); }, 8},
};

bool same_but_time(const Q3Command& a, const Q3Command& b) {
  return std::ranges::all_of(
      kCommandValues, [&](const CommandValue& value) { return value.get(a) == value.get(b); });
}

void write_command_body(ge::gen3::BitWriter& w, uint32_t key, const Q3Command& from,
                        const Q3Command& to) {
  for (const CommandValue& value : kCommandValues)
    write_keyed(w, key, value.get(from), value.get(to), value.bits);
}

// A value that did not change is taken as it is; one read is its sent bits.
void read_command_body(ge::gen3::BitReader& r, uint32_t key, const Q3Command& from, Q3Command& to) {
  for (const CommandValue& value : kCommandValues)
    value.set(to, read_keyed(r, key, value.get(from), value.bits));
}

}  // namespace

std::span<const Q3Field> q3_entity_fields() { return kEntityFields; }
std::span<const Q3Field> q3_player_fields() { return kPlayerFields; }

void q3_write_entity(ge::gen3::BitWriter& w, const Q3EntityState& from, const Q3EntityState* to,
                     bool force) {
  if (!to) {
    w.write_bits(from.number, kQ3EntityBits);
    w.write_bits(1, 1);
    return;
  }
  const int count = covered(kEntityFields, words(from), words(*to));
  if (count == 0 && !force) return;
  w.write_bits(to->number, kQ3EntityBits);
  w.write_bits(0, 1);
  w.write_bits(count ? 1 : 0, 1);
  if (count == 0) return;
  w.write_byte(count);
  write_fields(w, kEntityFields, count, words(from), words(*to), true);
}

bool q3_read_entity(ge::gen3::BitReader& r, const Q3EntityState& from, Q3EntityState& to,
                    int number) {
  if (r.read_bits(1)) {
    to = {};
    to.number = kQ3EntityNone;
    return false;
  }
  if (!r.read_bits(1)) {
    to = from;
    to.number = number;
    return true;
  }
  const int count = r.read_byte();
  if (count < 0 || count > int(std::size(kEntityFields))) {
    r.damaged = true;
    to = from;
    to.number = number;
    return true;
  }
  // `to` may be `from` itself: every field is read from `from` before it is written to `to`.
  read_fields(r, kEntityFields, count, words(from), words(to), true);
  to.number = number;
  return true;
}

void q3_write_player(ge::gen3::BitWriter& w, const Q3PlayerState* from, const Q3PlayerState& to) {
  static const Q3PlayerState kZero = {};
  const Q3PlayerState& old = from ? *from : kZero;
  const int count = covered(kPlayerFields, words(old), words(to));
  w.write_byte(count);
  write_fields(w, kPlayerFields, count, words(old), words(to), false);
  if (!lists_differ(old, to)) {
    w.write_bits(0, 1);
    return;
  }
  w.write_bits(1, 1);
  write_list(w, old.stats, to.stats, 16);
  write_list(w, old.persistant, to.persistant, 16);
  write_list(w, old.ammo, to.ammo, 16);
  write_list(w, old.powerups, to.powerups, 32);
}

void q3_read_player(ge::gen3::BitReader& r, const Q3PlayerState* from, Q3PlayerState& to) {
  static const Q3PlayerState kZero = {};
  const Q3PlayerState old = from ? *from : kZero;
  to = old;
  const int count = r.read_byte();
  if (count < 0 || count > int(std::size(kPlayerFields))) {
    r.damaged = true;
    return;
  }
  read_fields(r, kPlayerFields, count, words(old), words(to), false);
  if (!r.read_bits(1)) return;
  read_list(r, to.stats, false);
  read_list(r, to.persistant, false);
  read_list(r, to.ammo, false);
  read_list(r, to.powerups, true);
}

void q3_write_command(ge::gen3::BitWriter& w, const Q3Command& from, const Q3Command& to) {
  write_command_time(w, from, to);
  write_command_body(w, 0, from, to);
}

void q3_read_command(ge::gen3::BitReader& r, const Q3Command& from, Q3Command& to) {
  read_command_time(r, from, to);
  read_command_body(r, 0, from, to);
}

void q3_write_command_keyed(ge::gen3::BitWriter& w, uint32_t key, const Q3Command& from,
                            const Q3Command& to) {
  write_command_time(w, from, to);
  if (same_but_time(from, to)) {
    w.write_bits(0, 1);
    return;
  }
  w.write_bits(1, 1);
  write_command_body(w, key ^ uint32_t(to.server_time), from, to);
}

void q3_read_command_keyed(ge::gen3::BitReader& r, uint32_t key, const Q3Command& from,
                           Q3Command& to) {
  const Q3Command old = from;
  read_command_time(r, old, to);
  if (r.read_bits(1)) {
    read_command_body(r, key ^ uint32_t(to.server_time), old, to);
  } else {
    const int32_t time = to.server_time;
    to = old;
    to.server_time = time;
  }
}

}  // namespace shooters_edge::net
