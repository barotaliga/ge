// Return to Castle Wolfenstein's breakable brushes (rtcw_game_breaks.hpp).
//
// ge:summary Return to Castle Wolfenstein's breakables: spawn, blows, breaking, things named
// ge:keywords rtcw breakable func_explosive break debris target target_effect
// ge:skill shooter
// ge:test tests/rtcw_game_breaks_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

#include "gen3/oob.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_swaps.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kFlagOwnShader = 0x100;  // its pieces wear the brush's own picture
constexpr int32_t kLingerMs = 100, kFadeMs = 3000;

// What a thing is made of, by the number its pieces are told as, and the sound it breaks with.
struct Stuff {
  std::string_view word, sound;
};
constexpr std::array<Stuff, 7> kStuff = {{{"wood", "sound/world/boardbreak.wav"},
                                          {"glass", "sound/world/glassbreak.wav"},
                                          {"metal", "sound/world/metalbreak.wav"},
                                          {"gibs", "sound/player/gibsplit1.wav"},
                                          {"brick", "sound/world/brickfall.wav"},
                                          {"rock", "sound/world/stonefall.wav"},
                                          {"fabric", {}}}};

int32_t stuff_of(const RtcwSpEntity& e, int32_t otherwise) {
  const std::string_view word = rtcw_sp_spawn_value(e.pairs, "type");
  for (size_t i = 0; i < kStuff.size(); ++i)
    if (g3::same_word(word, kStuff[i].word)) return int32_t(i);
  return word.empty() ? otherwise : e.key;
}

int32_t number_of(const RtcwSpEntity& e, std::string_view key, int32_t otherwise) {
  const std::string_view text = rtcw_sp_spawn_value(e.pairs, key);
  return text.empty() ? otherwise : std::atoi(std::string(text).c_str());
}

RtcwBreakable* find(RtcwBreaks& breaks, int32_t entity) {
  for (RtcwBreakable& b : breaks.all)
    if (b.entity == entity && b.state != RtcwBreakState::kGone) return &b;
  return nullptr;
}

bool hurt_by(RtcwBreakBy by, int32_t cause) {
  switch (cause) {
    case gc::kRtcwDeathDynamite:
    case gc::kRtcwDeathDynamiteSplash:
      return true;
    case gc::kRtcwDeathGrenade:
    case gc::kRtcwDeathGrenadeSplash:
    case gc::kRtcwDeathGrenadePineapple:
    case gc::kRtcwDeathRocket:
    case gc::kRtcwDeathRocketSplash:
    case gc::kRtcwDeathMortar:
    case gc::kRtcwDeathMortarSplash:
    case gc::kRtcwDeathAirstrike:
    case gc::kRtcwDeathExplosive:
      return by != RtcwBreakBy::kDynamite;
    default:
      return by == RtcwBreakBy::kAnything;
  }
}

// The way its pieces fly: at the marker it names, else along its angle, else up.
sh::Vec3f pieces_way(const RtcwGameRules& r, const RtcwBreakable& b, sh::Vec3f middle) {
  if (!b.target.empty())
    for (const RtcwSpEntity& other : r.game.sp) {
      if (other.spawn != kRtcwSpawnInfoNotnull || !g3::same_word(other.target_name, b.target))
        continue;
      sh::Vec3f to = sh::Vec3f{other.origin[0], other.origin[1], other.origin[2]} - middle;
      sh::normalize(to);
      return to;
    }
  constexpr float kUp = -1, kDown = -2;
  const RtcwEnt& e = r.game.ents[size_t(b.entity)];
  const float angle = e.s.angles[1];
  if (e.s.model2 != 0 || angle == 0 || angle == kUp) return {0, 0, 1};
  if (angle == kDown) return {0, 0, -1};
  return sh::angle_vectors({0, angle, 0}).forward;
}

void go_to_pieces(RtcwGameRules& r, RtcwBreakable& b, int32_t user) {
  constexpr int32_t kFurther = 40;
  RtcwEnt& e = r.game.ents[size_t(b.entity)];
  b.state = RtcwBreakState::kBroken;
  ++r.breaks.broken;
  if (b.wait >= 0) {
    const int32_t left = int32_t(b.wait * 1000.0f) + kLingerMs;
    b.goes_ms = r.game.level_time + left;
    // Fading over its last three seconds; one gone sooner says how long it has, not when.
    e.s.time = left < kFadeMs ? left : b.goes_ms - kFadeMs;
    e.s.time2 = b.goes_ms;
  }
  const sh::Vec3f middle = e.r.absmin + (e.r.absmax - e.r.absmin) * 0.5f;
  for (int i = 0; i < 3; ++i) e.s.origin2[i] = middle[i];
  e.s.frame = 1;
  e.s.density = b.mass;
  e.s.weapon = b.light ? 1 : 0;
  e.s.effect_times[2] = b.stuff;
  const sh::Vec3f way = pieces_way(r, b, middle);
  const float to[3] = {way.x, way.y, way.z};
  rtcw_tell_on(r, e, kRtcwSpEventBreak, gc::protocol::direction_index(to));

  // Either may break others: `b` stays where it is, since nothing joins the list after the start.
  if (!b.target.empty()) rtcw_use_named(r, b.target, b.entity, user);
  if (b.blast > 0)
    rtcw_blast(r, {.at = middle,
                   .shooter = b.entity,
                   .damage = b.blast,
                   .reach = float(b.blast + kFurther),
                   .cause = gc::kRtcwDeathExplosive,
                   .spared = b.entity});
}

void use(RtcwGameRules& r, RtcwBreakable& b, int32_t user) {
  if (b.state == RtcwBreakState::kWhole) {
    // A match's objective goes this way, and its script says who won by it. The campaign's scripts
    // hear only of one broken by harm.
    if (!r.game.single()) r.campaign.things.push_back({b.entity, RtcwEntityEvent::kDeath, {}});
    go_to_pieces(r, b, user);
  }
  if (b.state != RtcwBreakState::kUnseen) return;
  b.state = RtcwBreakState::kWhole;
  g3::space_link(r.space, r.game.ents[size_t(b.entity)]);
}

// A map's effect: smoke, rubble or a flash told at its place, and its blast.
void effect(RtcwGameRules& r, const RtcwSpEntity& by, int32_t user) {
  constexpr int32_t kLight = 32, kHurts = 128, kMass = 15, kRock = 5;
  const sh::Vec3f at{by.origin[0], by.origin[1], by.origin[2]};
  RtcwEnt& e = rtcw_tell(r, at, kRtcwSpEventEffect);
  for (int i = 0; i < 3; ++i) e.s.origin[i] = e.s.origin2[i] = by.origin[i];
  e.s.light_intensity = (by.spawnflags & kLight) != 0 ? 1 : 0;
  e.s.frame = e.s.effect_times[2] = stuff_of(by, kRock);
  e.s.event_parm = by.spawnflags;
  e.s.density = number_of(by, "mass", kMass);
  e.s.team = (by.spawnflags & kHurts) != 0 ? 1 : 0;
  if (by.damage > 0)
    rtcw_blast(r, {.at = at,
                   .shooter = by.number,
                   .damage = by.damage,
                   .reach = float(by.damage),
                   .cause = gc::kRtcwDeathExplosive,
                   .spared = by.number});
  rtcw_use_named(r, by.target, by.number, user);
}

}  // namespace

bool rtcw_break_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kUnseen = 1, kTouch = 2, kShader = 4, kLight = 8, kExplo = 32, kDyno = 64;
  constexpr int32_t kHealth = 100, kMass = 75;
  if (e.spawn != kRtcwSpawnFuncExplosive) return false;
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  RtcwBreakable b;
  b.entity = e.number;
  b.by = (e.spawnflags & kDyno) != 0    ? RtcwBreakBy::kDynamite
         : (e.spawnflags & kExplo) != 0 ? RtcwBreakBy::kExplosives
                                        : RtcwBreakBy::kAnything;
  b.gives_way = (e.spawnflags & kTouch) != 0;
  b.light = (e.spawnflags & kLight) != 0;
  b.health = number_of(e, "health", kHealth);
  b.tough = b.health == 0;
  b.blast = number_of(e, "dmg", 0);
  b.mass = number_of(e, "mass", kMass);
  b.stuff = stuff_of(e, 0);
  b.wait = e.wait;
  b.target = e.target;

  ent.s.type = rtcw_type_of(r, kRtcwTypeBreakable);
  if ((e.spawnflags & kShader) != 0) ent.s.flags |= kFlagOwnShader;
  if (!e.model2.empty()) {
    ent.s.model2 = rtcw_file_number(r, kRtcwSpTextModels, e.model2);
    ent.s.effect_times[2] = number_of(e, "numLivingFrames", 0);
    ent.s.density = number_of(e, "numDeadFrames", 0);
  }
  const std::string_view noise = rtcw_sp_spawn_value(e.pairs, "noise");
  const auto stuff = size_t(b.stuff);
  const std::string_view sound = !noise.empty()          ? noise
                                 : stuff < kStuff.size() ? kStuff[stuff].sound
                                                         : std::string_view{};
  if (!sound.empty() && !g3::same_word(sound, "nosound"))
    ent.s.light_intensity = rtcw_file_number(r, kRtcwSpTextSounds, sound);
  if ((e.spawnflags & kUnseen) != 0) {
    b.state = RtcwBreakState::kUnseen;
    g3::space_unlink(r.space, ent);
  }
  r.breaks.all.push_back(std::move(b));
  return true;
}

bool rtcw_is_broken(const RtcwGameRules& r, int32_t entity) {
  return std::any_of(r.breaks.all.begin(), r.breaks.all.end(), [&](const RtcwBreakable& b) {
    return b.entity == entity && b.state == RtcwBreakState::kBroken;
  });
}

bool rtcw_break_nearly(const RtcwGameRules& r, int32_t entity, int32_t damage) {
  return std::ranges::any_of(r.breaks.all, [&](const RtcwBreakable& b) {
    const bool broken = b.state == RtcwBreakState::kBroken;
    return b.entity == entity && (broken || (!b.tough && b.health <= damage));
  });
}

bool rtcw_break_frail(const RtcwGameRules& r, int32_t entity) {
  const bool breakable =
      std::any_of(r.breaks.all.begin(), r.breaks.all.end(), [&](const RtcwBreakable& b) {
        return b.entity == entity && b.state == RtcwBreakState::kWhole && !b.tough;
      });
  return breakable || rtcw_is_target(r, entity) || rtcw_fitting_frail(r, entity) ||
         rtcw_furniture_frail(r, entity) || rtcw_dressing_frail(r, entity) ||
         rtcw_mounted_part(r, entity);
}

bool rtcw_break_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage,
                     int32_t cause, int32_t with) {
  RtcwBreakable* b = find(r.breaks, entity);
  // What eases an explosive for the campaign's player eases it for the furniture; a match has none.
  const int32_t eased =
      std::max(r.game.single() ? gc::rtcw_sp_eased(damage, cause, r.game.skill) : damage, 1);
  if (!b)
    return rtcw_mounted_harm(r, entity, eased) ||
           rtcw_furniture_harm(r, entity, with >= 0 ? with : attacker, eased) ||
           rtcw_dressing_harm(r, entity, with >= 0 ? with : attacker, eased) ||
           rtcw_target_harm(r, entity, attacker, eased, cause) ||
           rtcw_fitting_harm(r, entity, attacker, eased);
  if (b->state != RtcwBreakState::kWhole || b->tough || !hurt_by(b->by, cause)) return true;
  b->health -= eased;
  if (b->health > 0) return true;
  go_to_pieces(r, *b, attacker);
  r.campaign.things.push_back({entity, RtcwEntityEvent::kDeath, {}});
  return true;
}

void rtcw_break_struck(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t strength,
                       int32_t cause) {
  const RtcwBreakable* b = find(r.breaks, entity);
  if (b && strength >= b->health) rtcw_break_harm(r, entity, attacker, strength, cause);
}

void rtcw_break_touch(RtcwGameRules& r, int32_t entity, int32_t body) {
  RtcwBreakable* b = find(r.breaks, entity);
  if (b && b->gives_way && b->state == RtcwBreakState::kWhole) go_to_pieces(r, *b, body);
  if (!b) rtcw_dressing_touch(r, entity, body);
}

void rtcw_use_named(RtcwGameRules& r, std::string_view name, int32_t by, int32_t user) {
  rtcw_swap_surfaces(r, by);
  if (name.empty()) return;
  // By number, by a name of its own: what is used may take entities away, the asker among them.
  const std::string named(name);
  for (size_t n = 0; n < r.game.sp.size(); ++n) {
    const RtcwSpEntity& e = r.game.sp[n];
    if (e.number >= 0 && e.number != by && g3::same_word(e.target_name, named))
      rtcw_use_entity(r, e.number, user, by);
    if (by >= 0 && r.game.sp[size_t(by)].number < 0) return;
  }
}

void rtcw_use_entity(RtcwGameRules& r, int32_t entity, int32_t user, int32_t by) {
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  if (RtcwBreakable* b = find(r.breaks, entity)) {
    use(r, *b, user);
  } else if (rtcw_door_of(r.door_parts, entity)) {
    r.breaks.doors.push_back({entity, user, r.breaks.manner, by});
  } else if (e.spawn == kRtcwSpawnTargetEffect) {
    effect(r, e, user);
  } else if (rtcw_item_use(r, entity) || rtcw_mounted_use(r, entity) ||
             rtcw_switch_use(r, entity, user) || rtcw_fitting_use(r, entity, user) ||
             rtcw_furniture_use(r, entity) || rtcw_dressing_use(r, entity) ||
             rtcw_device_use(r, entity) || rtcw_swarm_use(r, entity) ||
             rtcw_foreign_use(r, entity)) {
    return;
  } else if (e.spawn == kRtcwSpawnScriptMover) {
    // One that waited is there from now on.
    g3::space_link(r.space, r.game.ents[size_t(entity)]);
  } else if (e.spawn != kRtcwSpawnInfoNotnull && e.spawn != kRtcwSpawnPathCorner) {
    ++r.breaks.unanswered;
  }
}

void rtcw_breaks_frame(RtcwGameRules& r) {
  for (RtcwBreakable& b : r.breaks.all) {
    if (b.state != RtcwBreakState::kBroken) continue;
    RtcwEnt& e = r.game.ents[size_t(b.entity)];
    rtcw_hush(r, e);
    if (b.goes_ms < 0 || r.game.level_time < b.goes_ms) continue;
    b.state = RtcwBreakState::kGone;
    g3::space_unlink(r.space, e);
    r.game.sp[size_t(b.entity)] = {};
  }
}

}  // namespace shooters_edge::server
