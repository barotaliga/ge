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
#include <cstddef>
#include <cstring>

namespace shooters_edge::net {

namespace {

using ge::gen3::Field;
using ge::gen3::record_words;

#define Q3_ENTITY(field, bits) \
  Field { #field, uint16_t(offsetof(Q3EntityState, field) / 4), bits }
constexpr Field kEntityFields[] = {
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
  Field { #field, uint16_t(offsetof(Q3PlayerState, field) / 4), bits }
constexpr Field kPlayerFields[] = {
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

bool lists_differ(const Q3PlayerState& a, const Q3PlayerState& b) {
  return std::memcmp(a.stats, b.stats, sizeof(a.stats)) != 0 ||
         std::memcmp(a.persistant, b.persistant, sizeof(a.persistant)) != 0 ||
         std::memcmp(a.ammo, b.ammo, sizeof(a.ammo)) != 0 ||
         std::memcmp(a.powerups, b.powerups, sizeof(a.powerups)) != 0;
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
    ge::gen3::write_changed(w, key, value.get(from), value.get(to), value.bits);
}

// A value that did not change is taken as it is; one read is its sent bits.
void read_command_body(ge::gen3::BitReader& r, uint32_t key, const Q3Command& from, Q3Command& to) {
  for (const CommandValue& value : kCommandValues)
    value.set(to, ge::gen3::read_changed(r, key, value.get(from), value.bits));
}

}  // namespace

std::span<const Field> q3_entity_fields() { return kEntityFields; }
std::span<const Field> q3_player_fields() { return kPlayerFields; }

void q3_write_entity(ge::gen3::BitWriter& w, const Q3EntityState& from, const Q3EntityState* to,
                     bool force) {
  if (!to) {
    w.write_bits(from.number, kQ3EntityBits);
    w.write_bits(1, 1);
    return;
  }
  const int count = ge::gen3::covered_fields(kEntityFields, record_words(from), record_words(*to));
  if (count == 0 && !force) return;
  w.write_bits(to->number, kQ3EntityBits);
  w.write_bits(0, 1);
  w.write_bits(count ? 1 : 0, 1);
  if (count == 0) return;
  w.write_byte(count);
  ge::gen3::write_fields(w, kEntityFields, count, record_words(from), record_words(*to), true);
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
  ge::gen3::read_fields(r, kEntityFields, count, record_words(from), record_words(to), true);
  to.number = number;
  return true;
}

void q3_write_player(ge::gen3::BitWriter& w, const Q3PlayerState* from, const Q3PlayerState& to) {
  static const Q3PlayerState kZero = {};
  const Q3PlayerState& old = from ? *from : kZero;
  const int count = ge::gen3::covered_fields(kPlayerFields, record_words(old), record_words(to));
  w.write_byte(count);
  ge::gen3::write_fields(w, kPlayerFields, count, record_words(old), record_words(to), false);
  if (!lists_differ(old, to)) {
    w.write_bits(0, 1);
    return;
  }
  w.write_bits(1, 1);
  ge::gen3::write_list(w, old.stats, to.stats, 16);
  ge::gen3::write_list(w, old.persistant, to.persistant, 16);
  ge::gen3::write_list(w, old.ammo, to.ammo, 16);
  ge::gen3::write_list(w, old.powerups, to.powerups, 32);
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
  ge::gen3::read_fields(r, kPlayerFields, count, record_words(old), record_words(to), false);
  if (!r.read_bits(1)) return;
  ge::gen3::read_list(r, to.stats, false);
  ge::gen3::read_list(r, to.persistant, false);
  ge::gen3::read_list(r, to.ammo, false);
  ge::gen3::read_list(r, to.powerups, true);
}

void q3_write_command(ge::gen3::BitWriter& w, const Q3Command& from, const Q3Command& to) {
  ge::gen3::write_time(w, from.server_time, to.server_time);
  write_command_body(w, 0, from, to);
}

void q3_read_command(ge::gen3::BitReader& r, const Q3Command& from, Q3Command& to) {
  to.server_time = ge::gen3::read_time(r, from.server_time);
  read_command_body(r, 0, from, to);
}

void q3_write_command_keyed(ge::gen3::BitWriter& w, uint32_t key, const Q3Command& from,
                            const Q3Command& to) {
  ge::gen3::write_time(w, from.server_time, to.server_time);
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
  to.server_time = ge::gen3::read_time(r, old.server_time);
  if (r.read_bits(1)) {
    read_command_body(r, key ^ uint32_t(to.server_time), old, to);
  } else {
    const int32_t time = to.server_time;
    to = old;
    to.server_time = time;
  }
}

}  // namespace shooters_edge::net
