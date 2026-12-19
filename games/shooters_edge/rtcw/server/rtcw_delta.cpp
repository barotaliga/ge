// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the single player common change vectors: data the protocol fixes)
//
// The game's tables and the order its deltas go in (rtcw_delta.hpp); the codec is the kit's.
//
// ge:summary Return to Castle Wolfenstein's delta tables and record order, both releases
// ge:keywords rtcw delta field-table change-vector common-vectors entity player command keyed
// ge:skill net shooter
// ge:test tests/rtcw_delta_test.cpp
#include "shooters_edge/rtcw/server/rtcw_delta.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <utility>

namespace shooters_edge::net {

namespace {

using ge::gen3::Field;
using ge::gen3::record_words;
constexpr int kAnimBits = ge::classic::kRtcwAnimBits;

#define RTCW_ENTITY(field, bits) \
  Field { #field, uint16_t(offsetof(RtcwEntityState, field) / 4), int8_t(bits) }
// The entity's fields; a release differs only in the flags' width and the move animation's.
constexpr std::array<Field, 71> entity_fields(int flags_bits, int anim_move_bits) {
  return {{
      RTCW_ENTITY(type, 8),
      RTCW_ENTITY(flags, flags_bits),
      RTCW_ENTITY(pos.kind, 8),
      RTCW_ENTITY(pos.time, 32),
      RTCW_ENTITY(pos.duration, 32),
      RTCW_ENTITY(pos.base[0], 0),
      RTCW_ENTITY(pos.base[1], 0),
      RTCW_ENTITY(pos.base[2], 0),
      RTCW_ENTITY(pos.delta[0], 0),
      RTCW_ENTITY(pos.delta[1], 0),
      RTCW_ENTITY(pos.delta[2], 0),
      RTCW_ENTITY(apos.kind, 8),
      RTCW_ENTITY(apos.time, 32),
      RTCW_ENTITY(apos.duration, 32),
      RTCW_ENTITY(apos.base[0], 0),
      RTCW_ENTITY(apos.base[1], 0),
      RTCW_ENTITY(apos.base[2], 0),
      RTCW_ENTITY(apos.delta[0], 0),
      RTCW_ENTITY(apos.delta[1], 0),
      RTCW_ENTITY(apos.delta[2], 0),
      RTCW_ENTITY(time, 32),
      RTCW_ENTITY(time2, 32),
      RTCW_ENTITY(origin[0], 0),
      RTCW_ENTITY(origin[1], 0),
      RTCW_ENTITY(origin[2], 0),
      RTCW_ENTITY(origin2[0], 0),
      RTCW_ENTITY(origin2[1], 0),
      RTCW_ENTITY(origin2[2], 0),
      RTCW_ENTITY(angles[0], 0),
      RTCW_ENTITY(angles[1], 0),
      RTCW_ENTITY(angles[2], 0),
      RTCW_ENTITY(angles2[0], 0),
      RTCW_ENTITY(angles2[1], 0),
      RTCW_ENTITY(angles2[2], 0),
      RTCW_ENTITY(other_entity, kRtcwEntityBits),
      RTCW_ENTITY(other_entity2, kRtcwEntityBits),
      RTCW_ENTITY(ground_entity, kRtcwEntityBits),
      RTCW_ENTITY(loop_sound, 8),
      RTCW_ENTITY(constant_light, 32),
      RTCW_ENTITY(light_intensity, 32),
      RTCW_ENTITY(model, 9),
      RTCW_ENTITY(model2, 9),
      RTCW_ENTITY(frame, 16),
      RTCW_ENTITY(client, 8),
      RTCW_ENTITY(solid, 24),
      RTCW_ENTITY(event, 10),
      RTCW_ENTITY(event_parm, 8),
      RTCW_ENTITY(event_sequence, 8),
      RTCW_ENTITY(events[0], 8),
      RTCW_ENTITY(events[1], 8),
      RTCW_ENTITY(events[2], 8),
      RTCW_ENTITY(events[3], 8),
      RTCW_ENTITY(event_parms[0], 8),
      RTCW_ENTITY(event_parms[1], 8),
      RTCW_ENTITY(event_parms[2], 8),
      RTCW_ENTITY(event_parms[3], 8),
      RTCW_ENTITY(powerups, 16),
      RTCW_ENTITY(weapon, 8),
      RTCW_ENTITY(legs_anim, kAnimBits),
      RTCW_ENTITY(torso_anim, kAnimBits),
      RTCW_ENTITY(density, 10),
      RTCW_ENTITY(damage_flags, 32),
      RTCW_ENTITY(fire_start, 32),
      RTCW_ENTITY(fire_end, 32),
      RTCW_ENTITY(ai_character, 8),
      RTCW_ENTITY(team, 8),
      RTCW_ENTITY(effect_times[0], 32),
      RTCW_ENTITY(effect_times[1], 32),
      RTCW_ENTITY(effect_times[2], 32),
      RTCW_ENTITY(ai_state, 2),
      RTCW_ENTITY(anim_move, anim_move_bits),
  }};
}
#undef RTCW_ENTITY

constexpr auto kSingleEntityFields = entity_fields(32, 6);
constexpr auto kMultiEntityFields = entity_fields(24, 4);
// Every word of the record but its number is a field.
static_assert(kSingleEntityFields.size() + 1 == sizeof(RtcwEntityState) / 4);

#define RTCW_PLAYER(field, bits) \
  Field { #field, uint16_t(offsetof(RtcwPlayerState, field) / 4), int8_t(bits) }
// The fields both releases send first, in order; then each release's own tail.
#define RTCW_PLAYER_HEAD(flags_bits)                                                           \
  RTCW_PLAYER(command_time, 32), RTCW_PLAYER(move_type, 8), RTCW_PLAYER(bob_cycle, 8),         \
      RTCW_PLAYER(move_flags, 16), RTCW_PLAYER(move_time, -16), RTCW_PLAYER(origin[0], 0),     \
      RTCW_PLAYER(origin[1], 0), RTCW_PLAYER(origin[2], 0), RTCW_PLAYER(velocity[0], 0),       \
      RTCW_PLAYER(velocity[1], 0), RTCW_PLAYER(velocity[2], 0), RTCW_PLAYER(weapon_time, -16), \
      RTCW_PLAYER(weapon_delay, -16), RTCW_PLAYER(grenade_time_left, -16),                     \
      RTCW_PLAYER(gravity, 16), RTCW_PLAYER(lean, 0), RTCW_PLAYER(speed, 16),                  \
      RTCW_PLAYER(delta_angles[0], 16), RTCW_PLAYER(delta_angles[1], 16),                      \
      RTCW_PLAYER(delta_angles[2], 16), RTCW_PLAYER(ground_entity, kRtcwEntityBits),           \
      RTCW_PLAYER(legs_timer, 16), RTCW_PLAYER(torso_timer, 16),                               \
      RTCW_PLAYER(legs_anim, kAnimBits), RTCW_PLAYER(torso_anim, kAnimBits),                   \
      RTCW_PLAYER(movement_dir, 8), RTCW_PLAYER(entity_flags, flags_bits),                     \
      RTCW_PLAYER(event_sequence, 8), RTCW_PLAYER(events[0], 8), RTCW_PLAYER(events[1], 8),    \
      RTCW_PLAYER(events[2], 8), RTCW_PLAYER(events[3], 8), RTCW_PLAYER(event_parms[0], 8),    \
      RTCW_PLAYER(event_parms[1], 8), RTCW_PLAYER(event_parms[2], 8),                          \
      RTCW_PLAYER(event_parms[3], 8), RTCW_PLAYER(client, 8), RTCW_PLAYER(weapons[0], 32),     \
      RTCW_PLAYER(weapons[1], 32), RTCW_PLAYER(weapon, 7), RTCW_PLAYER(weapon_state, 4)
// The fields after the weapon (multiplayer has its weapon's animation between).
#define RTCW_PLAYER_VIEW                                                                          \
  RTCW_PLAYER(view_angles[0], 0), RTCW_PLAYER(view_angles[1], 0), RTCW_PLAYER(view_angles[2], 0), \
      RTCW_PLAYER(view_height, -8), RTCW_PLAYER(damage_event, 8), RTCW_PLAYER(damage_yaw, 8),     \
      RTCW_PLAYER(damage_pitch, 8), RTCW_PLAYER(damage_count, 8), RTCW_PLAYER(mins[0], 0),        \
      RTCW_PLAYER(mins[1], 0), RTCW_PLAYER(mins[2], 0), RTCW_PLAYER(maxs[0], 0),                  \
      RTCW_PLAYER(maxs[1], 0), RTCW_PLAYER(maxs[2], 0), RTCW_PLAYER(crouch_max_z, 0),             \
      RTCW_PLAYER(crouch_view_height, 0), RTCW_PLAYER(stand_view_height, 0),                      \
      RTCW_PLAYER(dead_view_height, 0), RTCW_PLAYER(run_speed_scale, 0),                          \
      RTCW_PLAYER(sprint_speed_scale, 0), RTCW_PLAYER(crouch_speed_scale, 0),                     \
      RTCW_PLAYER(friction, 0), RTCW_PLAYER(view_locked, 8), RTCW_PLAYER(view_locked_entity, 16), \
      RTCW_PLAYER(ai_character, 8), RTCW_PLAYER(team, 8), RTCW_PLAYER(gun_fx, 8),                 \
      RTCW_PLAYER(fire_start, 32), RTCW_PLAYER(weapon_heat, 8), RTCW_PLAYER(sprint_time, 16),     \
      RTCW_PLAYER(aim_spread, 8), RTCW_PLAYER(ai_state, 2), RTCW_PLAYER(cursor_hint, 8),          \
      RTCW_PLAYER(cursor_hint_value, 8)

constexpr Field kSinglePlayerFields[] = {
    RTCW_PLAYER_HEAD(16),
    RTCW_PLAYER_VIEW,
    RTCW_PLAYER(footstep_count, 0),
};
constexpr Field kMultiPlayerFields[] = {
    RTCW_PLAYER_HEAD(24),
    RTCW_PLAYER(weapon_anim, kAnimBits),
    RTCW_PLAYER_VIEW,
    RTCW_PLAYER(class_weapon_time, 32),
};
#undef RTCW_PLAYER_VIEW
#undef RTCW_PLAYER_HEAD
#undef RTCW_PLAYER
static_assert(std::size(kSinglePlayerFields) == 76 && std::size(kMultiPlayerFields) == 77);

// Single player's common change vectors: bit i of a row (lowest bit of the first byte first)
// names entity field i. The protocol fixes the table and its order.
constexpr uint8_t kCommonVectors[32][10] = {
    {0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0x01, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0x01, 0x20, 0x40, 0x00, 0x00, 0x00, 0x00},
    {0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00, 0x00, 0x80, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0x03, 0x00, 0x00, 0x00, 0x80, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0xe3, 0x00, 0xf0, 0x8f, 0x03, 0x00, 0x00, 0x10, 0x00, 0x00},
    {0xe1, 0x00, 0xf0, 0x89, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0x21, 0x00, 0x11, 0x00, 0x20, 0x00, 0x00},
    {0x03, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0xe9, 0x30, 0xc0, 0x01, 0x00, 0x11, 0x00, 0x20, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0x21, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0x01, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00},
    {0xe3, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0x01, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00},
    {0xe0, 0x00, 0xc0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0xa1, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00},
    {0x11, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00},
    {0xe0, 0x00, 0xc0, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x28, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00},
    {0xe3, 0x00, 0xc0, 0xc1, 0x03, 0x04, 0x00, 0x10, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0x21, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00},
    {0x19, 0x10, 0x00, 0x00, 0x00, 0x11, 0x00, 0x20, 0x00, 0x00},
    {0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0xc1, 0x03, 0x04, 0x00, 0x10, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0x21, 0x10, 0x05, 0x00, 0x00, 0x00, 0x00},
    {0xe1, 0x00, 0xc0, 0x01, 0x20, 0x40, 0x00, 0x10, 0x00, 0x00},
    {0xe1, 0x80, 0xc0, 0x21, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00},
    {0x28, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x00, 0x00, 0x00, 0x00},
};

bool single(RtcwRelease release) { return release == RtcwRelease::kSingle; }

// The four lists after the fields, in wire order, and their entries' widths.
const int32_t* list_of(const RtcwPlayerState& p, size_t which) {
  switch (which) {
    case 0:
      return p.stats;
    case 1:
      return p.persistant;
    case 2:
      return p.holdable;
    default:
      return p.powerups;
  }
}
int32_t* list_of(RtcwPlayerState& p, size_t which) {
  return const_cast<int32_t*>(list_of(std::as_const(p), which));
}
constexpr int kListBits[4] = {16, 16, 16, 32};  // the powerups are times: 32 bits

bool lists_differ(const RtcwPlayerState& a, const RtcwPlayerState& b) {
  return std::memcmp(a.stats, b.stats, sizeof(a.stats)) != 0 ||
         std::memcmp(a.persistant, b.persistant, sizeof(a.persistant)) != 0 ||
         std::memcmp(a.holdable, b.holdable, sizeof(a.holdable)) != 0 ||
         std::memcmp(a.powerups, b.powerups, sizeof(a.powerups)) != 0;
}

constexpr int kGroups = ge::classic::kRtcwMaxWeapons / ge::gen3::kListEntries;
// Group `g` of 16 weapons of a 64-weapon list.
const int32_t* group(const int32_t* list, int g) {
  return list + ptrdiff_t(g) * ge::gen3::kListEntries;
}
int32_t* group(int32_t* list, int g) { return list + ptrdiff_t(g) * ge::gen3::kListEntries; }

// A command's values after its time, in wire order: how to take each from a command, how to put
// it back, its bits, and which release sends it. Writing and reading walk the one table.
struct CommandValue {
  int32_t (*get)(const RtcwCommand&);
  void (*set)(RtcwCommand&, int32_t);
  int bits;
  int8_t only;  // -1: both releases; else the RtcwRelease that sends it
};
constexpr int8_t kBoth = -1, kSingleOnly = int8_t(RtcwRelease::kSingle),
                 kMultiOnly = int8_t(RtcwRelease::kMulti);

constexpr CommandValue kCommandValues[] = {
    {[](const RtcwCommand& c) { return c.angles[0]; },
     [](RtcwCommand& c, int32_t v) { c.angles[0] = v; }, 16, kBoth},
    {[](const RtcwCommand& c) { return c.angles[1]; },
     [](RtcwCommand& c, int32_t v) { c.angles[1] = v; }, 16, kBoth},
    {[](const RtcwCommand& c) { return c.angles[2]; },
     [](RtcwCommand& c, int32_t v) { c.angles[2] = v; }, 16, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.forward_move); },
     [](RtcwCommand& c, int32_t v) { c.forward_move = int8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.right_move); },
     [](RtcwCommand& c, int32_t v) { c.right_move = int8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.up_move); },
     [](RtcwCommand& c, int32_t v) { c.up_move = int8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.buttons); },
     [](RtcwCommand& c, int32_t v) { c.buttons = uint8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.weapon_buttons); },
     [](RtcwCommand& c, int32_t v) { c.weapon_buttons = uint8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.weapon); },
     [](RtcwCommand& c, int32_t v) { c.weapon = uint8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.holdable); },
     [](RtcwCommand& c, int32_t v) { c.holdable = uint8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.kick); },
     [](RtcwCommand& c, int32_t v) { c.kick = int8_t(v); }, 8, kBoth},
    {[](const RtcwCommand& c) { return int32_t(c.client_damage); },
     [](RtcwCommand& c, int32_t v) { c.client_damage = uint16_t(v); }, 16, kSingleOnly},
    {[](const RtcwCommand& c) { return int32_t(c.class_setup); },
     [](RtcwCommand& c, int32_t v) { c.class_setup = int8_t(v); }, 8, kMultiOnly},
    {[](const RtcwCommand& c) { return int32_t(c.identify_client); },
     [](RtcwCommand& c, int32_t v) { c.identify_client = int8_t(v); }, 8, kMultiOnly},
};

bool sends(const CommandValue& value, RtcwRelease release) {
  return value.only == kBoth || value.only == int8_t(release);
}

}  // namespace

std::span<const Field> rtcw_entity_fields(RtcwRelease release) {
  return single(release) ? std::span<const Field>(kSingleEntityFields)
                         : std::span<const Field>(kMultiEntityFields);
}

std::span<const Field> rtcw_player_fields(RtcwRelease release) {
  return single(release) ? std::span<const Field>(kSinglePlayerFields)
                         : std::span<const Field>(kMultiPlayerFields);
}

ge::gen3::ChangeVectors rtcw_common_vectors() {
  return {std::span<const uint8_t>(&kCommonVectors[0][0], sizeof(kCommonVectors)), 10, 5, 31};
}

void rtcw_write_entity(RtcwRelease release, ge::gen3::BitWriter& w, const RtcwEntityState& from,
                       const RtcwEntityState* to, bool force) {
  if (!to) {
    w.write_bits(from.number, kRtcwEntityBits);
    w.write_bits(1, 1);
    return;
  }
  const std::span<const Field> fields = rtcw_entity_fields(release);
  const int count = ge::gen3::covered_fields(fields, record_words(from), record_words(*to));
  if (count == 0 && !force) return;
  w.write_bits(to->number, kRtcwEntityBits);
  w.write_bits(0, 1);
  w.write_bits(count ? 1 : 0, 1);
  if (count == 0) return;
  if (single(release)) {
    ge::gen3::write_vector_fields(w, fields, rtcw_common_vectors(), record_words(from),
                                  record_words(*to), true);
    return;
  }
  w.write_byte(count);
  ge::gen3::write_fields(w, fields, count, record_words(from), record_words(*to), true);
}

bool rtcw_read_entity(RtcwRelease release, ge::gen3::BitReader& r, const RtcwEntityState& from,
                      RtcwEntityState& to, int number) {
  if (r.read_bits(1)) {
    to = {};
    to.number = kRtcwEntityNone;
    return false;
  }
  if (!r.read_bits(1)) {
    to = from;
    to.number = number;
    return true;
  }
  const std::span<const Field> fields = rtcw_entity_fields(release);
  // `to` may be `from` itself: every field is read from `from` before it is written to `to`.
  if (single(release)) {
    ge::gen3::read_vector_fields(r, fields, rtcw_common_vectors(), record_words(from),
                                 record_words(to), true);
  } else {
    const int count = r.read_byte();
    if (count < 0 || count > int(fields.size())) {
      r.damaged = true;
      to = from;
      to.number = number;
      return true;
    }
    ge::gen3::read_fields(r, fields, count, record_words(from), record_words(to), true);
  }
  to.number = number;
  return true;
}

void rtcw_write_player(RtcwRelease release, ge::gen3::BitWriter& w, const RtcwPlayerState* from,
                       const RtcwPlayerState& to) {
  static const RtcwPlayerState kZero = {};
  const RtcwPlayerState& old = from ? *from : kZero;
  const std::span<const Field> fields = rtcw_player_fields(release);
  int count = int(fields.size());
  if (!single(release)) {
    count = ge::gen3::covered_fields(fields, record_words(old), record_words(to));
    w.write_byte(count);
  }
  ge::gen3::write_fields(w, fields, count, record_words(old), record_words(to), false);

  w.write_bits(lists_differ(old, to) ? 1 : 0, 1);
  if (lists_differ(old, to))
    for (size_t i = 0; i < 4; i++)
      ge::gen3::write_list(w, list_of(old, i), list_of(to, i), kListBits[i]);

  const bool ammo_changed = std::memcmp(old.ammo, to.ammo, sizeof(to.ammo)) != 0;
  w.write_bits(ammo_changed ? 1 : 0, 1);
  if (ammo_changed)
    for (int g = 0; g < kGroups; g++)
      ge::gen3::write_list(w, group(old.ammo, g), group(to.ammo, g), 16);
  for (int g = 0; g < kGroups; g++)
    ge::gen3::write_list(w, group(old.ammo_clip, g), group(to.ammo_clip, g), 16);
}

void rtcw_read_player(RtcwRelease release, ge::gen3::BitReader& r, const RtcwPlayerState* from,
                      RtcwPlayerState& to) {
  static const RtcwPlayerState kZero = {};
  const RtcwPlayerState old = from ? *from : kZero;  // a copy: `to` may be `*from`
  const std::span<const Field> fields = rtcw_player_fields(release);
  int count = int(fields.size());
  if (!single(release)) {
    count = r.read_byte();
    if (count < 0 || count > int(fields.size())) {
      r.damaged = true;
      to = old;
      return;
    }
  }
  // Everything the table does not read (the lists, the other release's fields) stays the old.
  to = old;
  ge::gen3::read_fields(r, fields, count, record_words(old), record_words(to), false);
  if (r.read_bits(1))
    for (size_t i = 0; i < 4; i++) ge::gen3::read_list(r, list_of(to, i), kListBits[i] == 32);
  if (r.read_bits(1))
    for (int g = 0; g < kGroups; g++) ge::gen3::read_list(r, group(to.ammo, g), false);
  for (int g = 0; g < kGroups; g++) ge::gen3::read_list(r, group(to.ammo_clip, g), false);
}

void rtcw_write_command(RtcwRelease release, ge::gen3::BitWriter& w, uint32_t key,
                        const RtcwCommand& from, const RtcwCommand& to) {
  ge::gen3::write_time(w, from.server_time, to.server_time);
  bool same = true;
  for (const CommandValue& value : kCommandValues)
    if (sends(value, release) && value.get(from) != value.get(to)) same = false;
  w.write_bits(same ? 0 : 1, 1);
  if (same) return;
  key ^= uint32_t(to.server_time);
  for (const CommandValue& value : kCommandValues)
    if (sends(value, release))
      ge::gen3::write_changed(w, key, value.get(from), value.get(to), value.bits);
}

void rtcw_read_command(RtcwRelease release, ge::gen3::BitReader& r, uint32_t key,
                       const RtcwCommand& from, RtcwCommand& to) {
  const RtcwCommand old = from;  // `to` may be `from`
  to = old;
  to.server_time = ge::gen3::read_time(r, old.server_time);
  if (!r.read_bits(1)) return;
  key ^= uint32_t(to.server_time);
  for (const CommandValue& value : kCommandValues)
    if (sends(value, release))
      value.set(to, ge::gen3::read_changed(r, key, value.get(old), value.bits));
}

}  // namespace shooters_edge::net
