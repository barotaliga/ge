// Return to Castle Wolfenstein's lights and other fittings (rtcw_game_lights.hpp).
//
// The levels a map's numbered light styles run through are the game's data:
// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company.
//
// ge:summary Return to Castle Wolfenstein's fittings: spawn, use, blows, and what is due each frame
// ge:keywords rtcw corona dlight alarm_box shooter_tesla spotlight snow dust skyportal light-style
// ge:skill shooter
// ge:test tests/rtcw_game_lights_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_lights.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kSettleMs = 100, kFeedMs = 50, kLevelMs = 100, kLookMs = 100;

constexpr std::array<std::string_view, 19> kLevels = {
    "mmnmmommommnonmmonqnmmo",
    "abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba",
    "mmmmmaaaaammmmmaaaaaabcdefgabcdefg",
    "ma",
    "jklmnopqrstuvwxyzyxwvutsrqponmlkj",
    "nmonqnmomnmomomono",
    "mmmaaaabcdefgmmmmaaaammmaamm",
    "aaaaaaaazzzzzzzz",
    "mmamammmmammamamaaamammma",
    "abcdefghijklmnopqrrqponmlkjihgfedcba",
    "mmnommomhkmmomnonmmonqnmmo",
    "kmamaamakmmmaakmamakmakmmmma",
    "kmmmakakmmaaamammamkmamakmmmma",
    "mmnnoonnmmmmmmmmmnmmmmnonmmmmmmm",
    "mmmmnonmmmmnmmmmmnonmmmmmnmmmmmmm",
    "zzzzzzzzaaaaaaaa",
    "zzzzzzzzaaaaaaaaaaaaaaaa",
    "aaaaaaaazzzzzzzzaaaaaaaa",
    "aaaaaaaaaaaaaaaazzzzzzzz"};

std::string_view text_of(const RtcwSpEntity& e, std::string_view key) {
  return rtcw_sp_spawn_value(e.pairs, key);
}
float number_of(const RtcwSpEntity& e, std::string_view key, float otherwise) {
  const std::string_view text = text_of(e, key);
  return text.empty() ? otherwise : float(std::atof(std::string(text).c_str()));
}
int32_t whole_of(const RtcwSpEntity& e, std::string_view key, int32_t otherwise) {
  const std::string_view text = text_of(e, key);
  return text.empty() ? otherwise : std::atoi(std::string(text).c_str());
}

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

const RtcwFitting* find(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwFitting& f : r.fittings.all)
    if (f.entity == entity) return &f;
  return nullptr;
}
RtcwFitting* find(RtcwGameRules& r, int32_t entity) {
  return const_cast<RtcwFitting*>(find(std::as_const(r), entity));
}

RtcwSpawnClass class_of(const RtcwGameRules& r, int32_t entity) {
  return r.game.sp[size_t(entity)].spawn;
}

// The colour in one number, a byte each, `otherwise` where the map gives none or black.
int32_t packed(const RtcwSpEntity& e, sh::Vec3f otherwise) {
  const bool none = e.color[0] <= 0 && e.color[1] <= 0 && e.color[2] <= 0;
  const sh::Vec3f c = none ? otherwise : sh::Vec3f{e.color[0], e.color[1], e.color[2]};
  return int32_t(c.x * 255) | int32_t(c.y * 255) << 8 | int32_t(c.z * 255) << 16;
}

void come_or_go(RtcwGameRules& r, RtcwEnt& e) {
  if (e.r.linked)
    g3::space_unlink(r.space, e);
  else
    g3::space_link(r.space, e);
}

// One of the entities named `name`, by the dice; -1 when there is none.
int32_t pick(RtcwGameRules& r, std::string_view name) {
  constexpr size_t kMost = 32;
  std::vector<int32_t> named;
  if (!name.empty())
    for (const RtcwSpEntity& e : r.game.sp)
      if (named.size() < kMost && e.number >= 0 && g3::same_word(e.target_name, name))
        named.push_back(e.number);
  return named.empty() ? -1 : named[ge::core::pick_index(r.dice, named.size())];
}

// The far end of what `e` draws put at a spot it names; false when it names none.
bool aim_end(RtcwGameRules& r, const RtcwSpEntity& e) {
  const int32_t at = pick(r, e.target);
  if (at < 0) return false;
  std::copy_n(ent_of(r, at).s.origin, 3, ent_of(r, e.number).s.origin2);
  return true;
}

// Where the first thing `e` names stands from it (`to` untouched, false, when there is none).
bool way_to(const RtcwGameRules& r, const RtcwSpEntity& e, sh::Vec3f& to) {
  if (e.target.empty()) return false;
  for (const RtcwSpEntity& other : r.game.sp) {
    if (other.number < 0 || !g3::same_word(other.target_name, e.target)) continue;
    const float(&a)[3] = r.game.ents[size_t(other.number)].s.origin;
    const float(&b)[3] = r.game.ents[size_t(e.number)].s.origin;
    to = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return true;
  }
  return false;
}

// --- lights -------------------------------------------------------------------------------------

void set_up_light(RtcwGameRules& r, RtcwFitting& f, const RtcwSpEntity& e) {
  constexpr int32_t kUnlit = 2;
  constexpr float kPerLevel = 1000.0f / 24.0f;
  const int32_t style = whole_of(e, "style", 0);
  if (!e.light_style.empty())
    f.levels = e.light_style;
  else if (style != 0)
    f.levels = kLevels[size_t(std::clamp(style, 1, int32_t(kLevels.size())) - 1)];
  else
    f.levels = "mmmaaa";
  const std::string_view sound = text_of(e, "sound");
  if (!sound.empty()) f.sound = rtcw_file_number(r, kRtcwSpTextSounds, sound);
  f.offset = whole_of(e, "offset", 0) % int32_t(f.levels.size());
  f.due_ms = r.game.level_time + kSettleMs;
  const int letter = f.levels[size_t(std::max(f.offset, 0))] - 'a';
  const auto level = int32_t(float(letter) * kPerLevel);
  RtcwEnt& ent = ent_of(r, e.number);
  ent.s.constant_light = int32_t(uint32_t(packed(e, {1, 1, 1})) | uint32_t(level / 4) << 24);
  if ((e.spawnflags & kUnlit) == 0) g3::space_link(r.space, ent);
}

// The light's levels told to every client in one text, by its number.
void tell_light(RtcwGameRules& r, const RtcwFitting& f) {
  constexpr int32_t kMost = 128;
  const int32_t fades = whole_of(r.game.sp[size_t(f.entity)], "atten", 0);
  const std::string text = std::to_string(f.entity) + ' ' + f.levels + ' ' +
                           std::to_string(f.offset) + ' ' + std::to_string(f.sound) + ' ' +
                           std::to_string(fades);
  rtcw_file_number(r, kRtcwSpTextLights, text, kMost);
}

void use_light(RtcwGameRules& r, RtcwFitting& f, int32_t flags) {
  constexpr int32_t kOnce = 4;
  RtcwEnt& ent = ent_of(r, f.entity);
  come_or_go(r, ent);
  if (ent.r.linked && (flags & kOnce) != 0)
    f.due_ms = r.game.level_time + (int32_t(f.levels.size()) - 1) * kLevelMs;
}

// --- alarms -------------------------------------------------------------------------------------

// The lights the box names made to run or stop with it. `first`: the box is the one that was used,
// and tells the scripts it names, unless it is wrecked.
void light_up(RtcwGameRules& r, const RtcwFitting& box, bool first) {
  const RtcwSpEntity& e = r.game.sp[size_t(box.entity)];
  if (e.target.empty()) return;
  const bool wails = ent_of(r, box.entity).s.frame == 1;
  for (size_t n = 0; n < r.game.sp.size(); ++n) {
    const RtcwSpEntity& other = r.game.sp[n];
    if (other.number < 0 || other.number == box.entity ||
        !g3::same_word(other.target_name, e.target))
      continue;
    if (other.spawn == kRtcwSpawnDlight) {
      RtcwFitting* light = find(r, other.number);
      if (!light) continue;
      RtcwEnt& lamp = ent_of(r, other.number);
      light->sound = box.sound;
      lamp.r.sv_flags |= kRtcwSvBroadcast;
      if (lamp.r.linked != wails) use_light(r, *light, other.spawnflags);
    } else if (other.spawn == kRtcwSpawnTargetScriptTrigger && box.on && first) {
      rtcw_use_entity(r, other.number, -1);
    }
  }
}

// Every box still working in the box's team brought in step with it, then its own lights.
void ring(RtcwGameRules& r, const RtcwFitting& box) {
  const std::string& team = r.game.sp[size_t(box.entity)].team;
  if (!team.empty())
    for (const RtcwFitting& mate : r.fittings.all) {
      if (mate.entity == box.entity || !mate.on || class_of(r, mate.entity) != kRtcwSpawnAlarmBox ||
          !g3::same_word(r.game.sp[size_t(mate.entity)].team, team))
        continue;
      ent_of(r, mate.entity).s.frame = box.on ? ent_of(r, box.entity).s.frame : 0;
      light_up(r, mate, false);
    }
  light_up(r, box, true);
}

void press_alarm(RtcwGameRules& r, const RtcwFitting& box, int32_t user) {
  if (!box.on) return;
  RtcwEnt& e = ent_of(r, box.entity);
  e.s.frame = e.s.frame != 0 ? 0 : 1;
  ring(r, box);
  if (rtcw_is_body(r, user))
    rtcw_tell_on(r, e, kRtcwSpEventSound,
                 rtcw_file_number(r, kRtcwSpTextSounds, "sound/world/alarmswitch.wav"));
}

void wreck_alarm(RtcwGameRules& r, RtcwFitting& box, int32_t attacker) {
  constexpr int32_t kWreck = 2;
  const RtcwSpEntity& e = r.game.sp[size_t(box.entity)];
  RtcwEnt& ent = ent_of(r, box.entity);
  rtcw_tell_on(r, ent, kRtcwSpEventSound,
               rtcw_file_number(r, kRtcwSpTextSounds, "sound/world/alarmdeath.wav"));
  rtcw_tell_on(r, ent, kRtcwSpEventWrecked, ent.s.type);
  if (e.damage > 0)
    rtcw_blast(r, {.at = {ent.s.origin[0], ent.s.origin[1], ent.s.origin[2]},
                   .shooter = box.entity,
                   .damage = e.damage,
                   .reach = float(e.damage),
                   .cause = gc::kRtcwDeathExplosive,
                   .spared = box.entity});
  ent.s.frame = kWreck;
  box.on = false;
  ring(r, box);
  rtcw_use_named(r, e.target_death, box.entity, attacker);
}

// --- flame, dust, snow --------------------------------------------------------------------------

// The flame's next flare, a while from now by the dice.
int32_t next_flare(RtcwGameRules& r, float spread) {
  const auto most = int32_t(spread * 1000.0f);
  return r.game.level_time + (most > 0 ? ge::core::int_in(r.dice, 0, most - 1) : 0);
}

void aim_jet(RtcwGameRules& r, const RtcwSpEntity& e) {
  sh::Vec3f to, angles{0, 0, 1};
  if (way_to(r, e, to)) {
    sh::normalize(to);
    angles = g3::to_angles(to);
  }
  const float a[3] = {angles.x, angles.y, angles.z};
  std::copy_n(a, 3, ent_of(r, e.number).s.apos.base);
}

float burn_ms(const RtcwSpEntity& e) { return e.duration != 0 ? e.duration * 1000 : 1000; }

void use_jet(RtcwGameRules& r, RtcwFitting& f, const RtcwSpEntity& e) {
  // One the map wants silent starts as if burning: its first use only stops it.
  f.on = !f.on;
  if (!f.on) {
    ent_of(r, f.entity).s.flags &= ~kRtcwFlagFiring;
    f.due_ms = -1;
    return;
  }
  f.since_ms = next_flare(r, e.random);
  f.due_ms = r.game.level_time + kFeedMs;
}

// Lit, a jet feeds itself for good, unless it is to burn no longer than it takes to look again.
void feed_jet(RtcwGameRules& r, RtcwFitting& f, const RtcwSpEntity& e) {
  constexpr int32_t kFollows = 1;
  if ((e.spawnflags & kFollows) != 0) aim_jet(r, e);
  RtcwEnt& ent = ent_of(r, f.entity);
  if (float(f.since_ms) + burn_ms(e) <= float(r.game.level_time)) {
    ent.s.flags &= ~kRtcwFlagFiring;
    return;
  }
  ent.s.flags |= kRtcwFlagFiring;
  f.since_ms = next_flare(r, e.random);
  f.due_ms = f.since_ms + kFeedMs;
}

void puff(RtcwGameRules& r, const RtcwSpEntity& e) {
  RtcwEnt& told = rtcw_tell(r, {e.origin[0], e.origin[1], e.origin[2]}, kRtcwSpEventDust);
  sh::Vec3f way = sh::Vec3f{e.angles[0], e.angles[1], e.angles[2]};
  if (e.target.empty())
    way = sh::angle_vectors(way).forward;
  else if (sh::Vec3f to; way_to(r, e, to))
    way = to * -1.0f;
  const float a[3] = {way.x, way.y, way.z};
  std::copy_n(e.origin, 3, told.s.origin);
  std::copy_n(a, 3, told.s.angles);
  if ((e.spawnflags & 1) != 0) told.s.density = 1;
}

// Snow from the widest column to the narrowest, then bubbles the other way: the place in the row
// is the kind a client is told.
constexpr std::array kColumns = {kRtcwSpawnMiscSnow256,   kRtcwSpawnMiscSnow128,
                                 kRtcwSpawnMiscSnow64,    kRtcwSpawnMiscSnow32,
                                 kRtcwSpawnMiscBubbles8,  kRtcwSpawnMiscBubbles16,
                                 kRtcwSpawnMiscBubbles32, kRtcwSpawnMiscBubbles64};

bool is_column(RtcwSpawnClass spawn) {
  return std::ranges::find(kColumns, spawn) != kColumns.end();
}

// The column told to every client: from its top (snow) or its foot (bubbles) as far as is clear.
void tell_column(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr float kFar = 8192;
  constexpr int32_t kMost = 128, kRises = 2, kBubbles = 4, kDrops = 32;
  const auto kind = int32_t(std::ranges::find(kColumns, e.spawn) - kColumns.begin());
  const sh::Vec3f from{e.origin[0], e.origin[1], e.origin[2]};
  const bool up = kind >= kBubbles || (e.spawnflags & kRises) != 0;
  const RtcwTrace way = g3::space_trace(r.space, r.game.ents.data(), from, {}, {},
                                        from + sh::Vec3f{0, 0, up ? kFar : -kFar}, e.number,
                                        gc::kRtcwSolid | gc::kRtcwBody | gc::kRtcwCorpse);
  char text[160];
  std::snprintf(text, sizeof text, "%i %.2f %.2f %.2f %.2f %.2f %.2f %i %i %i", kind,
                double(from.x), double(from.y), double(from.z), double(way.end.x),
                double(way.end.y), double(way.end.z), e.health != 0 ? e.health : kDrops,
                e.spawnflags & 1, e.number);
  rtcw_file_number(r, kRtcwSpTextParticles, text, kMost);
}

// The column turned on or off at the player's client as it comes into sight and out of it.
void watch_column(RtcwGameRules& r, RtcwFitting& f) {
  f.due_ms = r.game.level_time + kLookMs;
  if (!rtcw_is_body(r, 0)) return;
  const sh::Vec3f& eye = ent_of(r, 0).r.origin;
  const bool sees = rtcw_sees(r.game.sight, eye, ent_of(r, f.entity).r.origin);
  if (sees == f.on) return;
  f.on = sees;
  rtcw_tell(r, eye, sees ? kRtcwSpEventSnowOn : kRtcwSpEventSnowOff).s.frame = f.entity;
}

void tell_sky_scene(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr float kFov = 90;
  constexpr int32_t kFar = 300;
  float fog[3] = {};
  const std::string color(text_of(e, "fogcolor"));
  std::sscanf(color.c_str(), "%f %f %f", &fog[0], &fog[1], &fog[2]);
  int32_t given = 0;
  for (const std::string_view key : {"fogcolor", "fognear", "fogfar"})
    given += text_of(e, key).empty() ? 0 : 1;
  char text[160];
  std::snprintf(text, sizeof text, "%.2f %.2f %.2f %.1f %i %.2f %.2f %.2f %i %i",
                double(e.origin[0]), double(e.origin[1]), double(e.origin[2]),
                double(number_of(e, "fov", kFov)), given, double(fog[0]), double(fog[1]),
                double(fog[2]), whole_of(e, "fognear", 0), whole_of(e, "fogfar", kFar));
  rtcw_say_text(r, kRtcwSpTextSkyScene, text);
}

void set_up_coil(const RtcwGameRules& r, const RtcwSpEntity& e, RtcwEnt& ent) {
  constexpr int32_t kBolts = 2, kWide = 20, kSticksMs = 500, kShines = 2, kGlow = 500, kWaver = 4;
  constexpr sh::Vec3f kBlue{0.2f, 0.6f, 1.0f};
  ent.s.type = rtcw_type_of(r, kRtcwTypeCoil);
  ent.s.density = e.count != 0 ? e.count : kBolts;
  ent.s.frame = whole_of(e, "width", kWide);
  ent.s.time2 = int32_t(number_of(e, "sticktime", float(kSticksMs) / 1000) * 1000.0f);
  ent.s.angles2[0] = e.random;
  if ((e.spawnflags & kShines) == 0) return;
  // The light's waver is told where the bolts' stay was.
  ent.s.time = whole_of(e, "dlightsize", kGlow);
  ent.s.time2 = e.random != 0 ? int32_t(e.random) : kWaver;
  ent.s.light_intensity = packed(e, kBlue);
}

// What a fitting does once everything of the map has spawned.
void settle(RtcwGameRules& r, RtcwFitting& f) {
  constexpr int32_t kStartsOn = 1;
  const RtcwSpEntity& e = r.game.sp[size_t(f.entity)];
  RtcwEnt& ent = ent_of(r, f.entity);
  switch (e.spawn) {
    case kRtcwSpawnDlight:
      tell_light(r, f);
      break;
    case kRtcwSpawnAlarmBox:
      ring(r, f);
      break;
    case kRtcwSpawnShooterTesla:
      if (aim_end(r, e) && (e.spawnflags & kStartsOn) != 0) g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnMiscSpotlight:
      ent.r.contents = gc::kRtcwSolid;
      ent.r.mins = {-10, -10, -10};
      ent.r.maxs = {10, 10, 10};
      f.health = std::max(e.health, 1);
      if ((e.spawnflags & kStartsOn) != 0) g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnPropsFlamethrower:
      aim_jet(r, e);
      if (!e.target.empty()) std::copy_n(ent.s.apos.base, 3, ent.s.angles);
      g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnMiscVisDummy:
      for (const RtcwSpEntity& other : r.game.sp)
        if (other.number >= 0 && g3::same_word(other.target_name, e.target)) {
          ent.s.other_entity = other.number;
          break;
        }
      break;
    default:
      tell_column(r, e);
      f.due_ms = r.game.level_time + kLookMs;
      break;
  }
}

}  // namespace

bool rtcw_fitting_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  RtcwFitting f;
  f.entity = e.number;
  RtcwEnt& ent = ent_of(r, e.number);
  switch (e.spawn) {
    case kRtcwSpawnCorona:
      ent.s.type = rtcw_type_of(r, kRtcwTypeGlow);
      ent.s.light_intensity = packed(e, {1, 1, 1});
      ent.s.density = int32_t(number_of(e, "scale", 1) * 255);
      if ((e.spawnflags & 1) == 0) g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnDlight:
      set_up_light(r, f, e);
      break;
    case kRtcwSpawnAlarmBox: {
      constexpr int32_t kFrail = 10;
      const std::string_view siren = text_of(e, "noise");
      ent.s.type = rtcw_type_of(r, kRtcwTypeAlarm);
      ent.s.model2 =
          rtcw_file_number(r, kRtcwSpTextModels, "models/mapobjects/electronics/alarmbox.md3");
      if (!siren.empty()) f.sound = rtcw_file_number(r, kRtcwSpTextSounds, siren);
      f.health = e.health != 0 ? e.health : kFrail;
      ent.s.frame = e.spawnflags & 1;
      f.due_ms = r.game.level_time + kSettleMs;
      g3::space_link(r.space, ent);
      break;
    }
    case kRtcwSpawnShooterTesla:
      set_up_coil(r, e, ent);
      f.due_ms = r.game.level_time + kSettleMs;
      break;
    case kRtcwSpawnMiscSpotlight: {
      constexpr int32_t kMost = 64;
      ent.s.type = rtcw_type_of(r, kRtcwTypeSearchlight);
      if (!e.target.empty())
        ent.s.density = rtcw_file_number(r, kRtcwSpTextSplines, e.target, kMost);
      f.due_ms = r.game.level_time + kSettleMs;
      break;
    }
    case kRtcwSpawnPropsFlamethrower: {
      constexpr int32_t kSilent = 2;
      ent.s.type = rtcw_type_of(r, kRtcwTypeFlameJet);
      ent.r.sv_flags |= kRtcwSvBroadcast;
      f.on = (e.spawnflags & kSilent) != 0;
      ent.s.density = f.on ? 1 : 0;
      f.due_ms = r.game.level_time + kFeedMs;
      break;
    }
    case kRtcwSpawnPropsDust:
    case kRtcwSpawnPropsSparks:
      g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnPropsSkyportal:
      tell_sky_scene(r, e);
      break;
    case kRtcwSpawnMiscVisDummy: {
      constexpr int32_t kLookUpMs = 1000;
      ent.r.sv_flags |= kRtcwSvVisDummy;
      f.due_ms = r.game.level_time + kLookUpMs;
      g3::space_link(r.space, ent);
      break;
    }
    case kRtcwSpawnMiscVisDummyMultiple:
      ent.r.sv_flags |= kRtcwSvVisDummyMultiple;
      g3::space_link(r.space, ent);
      break;
    default:
      if (!is_column(e.spawn)) return false;
      ent.r.sv_flags = kRtcwSvUseCurrentOrigin;
      f.due_ms = r.game.level_time + kSettleMs;
      g3::space_link(r.space, ent);
      break;
  }
  r.fittings.all.push_back(std::move(f));
  return true;
}

bool rtcw_fitting_use(RtcwGameRules& r, int32_t entity, int32_t user) {
  RtcwFitting* f = find(r, entity);
  if (!f) return false;
  ++r.fittings.used;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  RtcwEnt& ent = ent_of(r, entity);
  switch (e.spawn) {
    case kRtcwSpawnCorona:
      come_or_go(r, ent);
      break;
    case kRtcwSpawnDlight:
      use_light(r, *f, e.spawnflags);
      break;
    case kRtcwSpawnAlarmBox:
      press_alarm(r, *f, user);
      break;
    case kRtcwSpawnShooterTesla:
    case kRtcwSpawnMiscSpotlight:
      if (!ent.r.linked) aim_end(r, e);
      come_or_go(r, ent);
      break;
    case kRtcwSpawnPropsFlamethrower:
      use_jet(r, *f, e);
      break;
    case kRtcwSpawnPropsDust:
      puff(r, e);
      break;
    default:
      break;
  }
  return true;
}

bool rtcw_fitting_ahead(RtcwGameRules& r, int32_t entity, int32_t slot) {
  const RtcwFitting* f = find(r, entity);
  if (!f || class_of(r, entity) != kRtcwSpawnAlarmBox) return false;
  press_alarm(r, *f, slot);
  return true;
}

bool rtcw_fitting_frail(const RtcwGameRules& r, int32_t entity) {
  const RtcwFitting* f = find(r, entity);
  return f && f->health > 0;
}

bool rtcw_fitting_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage) {
  constexpr float kHeard = 1024;
  RtcwFitting* f = find(r, entity);
  if (!f || f->health <= 0) return false;
  f->health = std::max(f->health - damage, 0);
  if (f->health > 0) return true;
  if (class_of(r, entity) == kRtcwSpawnAlarmBox) {
    wreck_alarm(r, *f, attacker);
    return true;
  }
  RtcwEnt& e = ent_of(r, entity);
  e.s.time2 = r.game.level_time;
  e.s.frame = 1;
  rtcw_campaign_noise(r.game, r.campaign, {.from = attacker, .at = e.r.origin, .range = kHeard});
  return true;
}

void rtcw_fittings_frame(RtcwGameRules& r) {
  // Nothing joins the list after the start.
  for (RtcwFitting& f : r.fittings.all) {
    const RtcwSpawnClass spawn = class_of(r, f.entity);
    if (spawn == kRtcwSpawnAlarmBox) rtcw_hush(r, ent_of(r, f.entity));
    if (f.due_ms < 0 || r.game.level_time < f.due_ms) continue;
    f.due_ms = -1;
    if (!f.settled) {
      f.settled = true;
      settle(r, f);
    } else if (spawn == kRtcwSpawnDlight) {
      if (ent_of(r, f.entity).r.linked) g3::space_unlink(r.space, ent_of(r, f.entity));
    } else if (spawn == kRtcwSpawnPropsFlamethrower) {
      feed_jet(r, f, r.game.sp[size_t(f.entity)]);
    } else {
      watch_column(r, f);
    }
  }
}

}  // namespace shooters_edge::server
