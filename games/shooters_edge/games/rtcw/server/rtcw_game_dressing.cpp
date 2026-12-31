// Return to Castle Wolfenstein's decorations, statues, placed models and leaks
// (rtcw_game_dressing.hpp).
//
// ge:summary Return to Castle Wolfenstein's level dressing: spawn, frames, breaks, topples, leaks
// ge:keywords rtcw decoration statue misc_gamemodel func_leaky ai_effect topple shards leak
// ge:skill shooter
// ge:test tests/rtcw_game_dressing_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_dressing.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_movers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kTypeGeneral = 0, kTypeMover = 4;
constexpr int32_t kFrameMs = 50;

// The map's flags.
constexpr int32_t kUnseen = 1, kPieces = 2, kMoves = 4, kStaysSolid = 8, kByTouch = 16, kLoops = 32,
                  kMovesFromStart = 64;

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

const RtcwDressing* find(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwDressing& d : r.dressings.all)
    if (d.entity == entity && !d.gone) return &d;
  return nullptr;
}
RtcwDressing* find(RtcwGameRules& r, int32_t entity) {
  return const_cast<RtcwDressing*>(find(std::as_const(r), entity));
}

int32_t whole_of(const RtcwSpEntity& e, std::string_view key, int32_t otherwise) {
  const std::string_view text = rtcw_sp_spawn_value(e.pairs, key);
  return text.empty() ? otherwise : std::atoi(std::string(text).c_str());
}

float size_of(const RtcwSpEntity& e, std::string_view key) {
  constexpr float kUsual = 4;
  const double given = std::atof(std::string(rtcw_sp_spawn_value(e.pairs, key)).c_str());
  return given == 0 ? kUsual : float(given);
}

RtcwStuff stuff_of(const RtcwSpEntity& e) {
  constexpr std::array<std::string_view, 4> kWords = {"glass", "wood", "metal", "ceramic"};
  const std::string_view word = rtcw_sp_spawn_value(e.pairs, "type");
  for (size_t i = 0; i < kWords.size(); ++i)
    if (g3::same_word(word, kWords[i])) return RtcwStuff(i);
  return RtcwStuff::kWood;
}

void wake(RtcwGameRules& r, RtcwDressing& d) { d.due_ms = r.game.level_time + kFrameMs; }

void leave(RtcwGameRules& r, RtcwDressing& d) {
  d.gone = true;
  g3::space_unlink(r.space, ent_of(r, d.entity));
  r.game.sp[size_t(d.entity)] = {};
}

// Broken or toppled by `by`: out of the way, in pieces, and over with unless it has frames to play.
void give_way(RtcwGameRules& r, RtcwDressing& d, int32_t by) {
  RtcwEnt& e = ent_of(r, d.entity);
  ++r.dressings.broken;
  if ((d.flags & kStaysSolid) == 0) {
    e.r.contents = 0;
    e.s.type = kTypeGeneral;
    g3::space_link(r.space, e);
  }
  d.frail = false;
  const std::string names = r.game.sp[size_t(d.entity)].target;
  rtcw_use_named(r, names, d.entity, -1);
  if ((d.flags & kPieces) != 0) {
    RtcwFurniture pieces;
    pieces.entity = d.entity;
    pieces.shards = d.shards;
    pieces.stuff = d.stuff;
    rtcw_tell_shards(r, pieces, by);
  }
  if ((d.flags & kMoves) != 0)
    wake(r, d);
  else
    leave(r, d);
}

void topple(RtcwGameRules& r, RtcwDressing& d, int32_t by) {
  RtcwEnt& e = ent_of(r, d.entity);
  const RtcwSpEntity& from = r.game.sp[size_t(d.entity)];
  d.strikes_ms = r.game.level_time + int32_t(from.delay * 1000);
  const std::string_view noise = rtcw_sp_spawn_value(from.pairs, "noise");
  if (!noise.empty())
    rtcw_tell_on(r, e, kRtcwSpEventSound, rtcw_file_number(r, kRtcwSpTextSounds, noise));
  give_way(r, d, by);
}

void break_it(RtcwGameRules& r, RtcwDressing& d, int32_t by) {
  if (d.statue)
    topple(r, d, by);
  else
    give_way(r, d, by);
}

// What is in the way of a falling statue, as far ahead as it has come down.
void strike(RtcwGameRules& r, const RtcwDressing& d) {
  constexpr float kMiddle = 24, kHalfHigh = 23, kBeyond = 16, kPush = 128;
  constexpr int32_t kHeldMs = 200, kThrough = 9999, kSky = 0x10;
  const RtcwEnt& e = ent_of(r, d.entity);
  const sh::Vec3f ahead = sh::angle_vectors(e.r.angles).forward;
  const float down = (e.r.maxs.z + kBeyond) / float(d.last_frame) * float(e.s.frame);
  const sh::Vec3f from = e.r.origin + sh::Vec3f{0, 0, kMiddle};
  const RtcwTrace met = g3::space_trace(
      r.space, r.game.ents.data(), from, {e.r.mins.x, e.r.mins.y, -kHalfHigh},
      {e.r.maxs.x, e.r.maxs.y, kHalfHigh}, from + ahead * down, d.entity, gc::rtcw_mask_shot(true));
  if ((met.surface_flags & kSky) != 0) return;
  if (!rtcw_is_body(r, met.entity)) {
    rtcw_break_harm(r, met.entity, d.entity, kThrough, gc::kRtcwDeathCrush, d.entity);
    return;
  }
  rtcw_harm(r, {.target = met.entity,
                .attacker = d.entity,
                .at = met.end,
                .damage = d.damage,
                .cause = gc::kRtcwDeathCrush,
                .inflictor = d.entity});
  gc::RtcwPlayerState& ps = r.game.clients[size_t(met.entity)];
  for (int i = 0; i < 3; ++i) ps.velocity[i] += ahead[i] * kPush;
  if (ps.move_time != 0) return;
  ps.move_time = kHeldMs;
  ps.move_flags |= gc::kRtcwFlagTimeKnockback;
}

void fall_on(RtcwGameRules& r, RtcwDressing& d) {
  constexpr int32_t kEvery = 6;
  RtcwEnt& e = ent_of(r, d.entity);
  e.s.type = kTypeGeneral;
  e.s.frame = std::min(e.s.frame + 1, d.last_frame);
  if (e.s.frame < d.last_frame) wake(r, d);
  d.steps = r.game.level_time < d.strikes_ms ? 0 : d.steps + 1;
  if (d.steps < kEvery) return;
  d.steps = 0;
  strike(r, d);
}

void move_on(RtcwGameRules& r, RtcwDressing& d) {
  RtcwEnt& e = ent_of(r, d.entity);
  e.s.type = kTypeGeneral;
  if (++e.s.frame > d.last_frame) {
    const bool again = (d.flags & (kLoops | kMovesFromStart)) != 0;
    // One that moves from the start can be broken still.
    if ((d.flags & kMovesFromStart) == 0) d.frail = false;
    e.s.frame = again ? d.loop_from : d.last_frame;
    if (!again) return;
  }
  wake(r, d);
}

void place_model(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kFacesUs = 1, kTrunkHigh = 256;
  RtcwEnt& ent = ent_of(r, e.number);
  ent.s.type = rtcw_type_of(r, kRtcwTypePlacedModel);
  ent.s.model = rtcw_file_number(r, kRtcwSpTextModels, e.model);
  rtcw_spawn_size(e, ent.s.angles2);
  if (const int32_t trunk = whole_of(e, "trunk", 0); trunk != 0) {
    const float half = float(trunk) / 2;
    ent.r.contents = gc::kRtcwSolid;
    ent.r.sv_flags |= kRtcwSvCapsule;
    ent.r.mins = {-half, -half, 0};
    ent.r.maxs = {half, half, float(whole_of(e, "trunkhight", kTrunkHigh))};
  }
  // It never turns: how it would says whether its model is turned to who looks at it.
  if ((e.spawnflags & kFacesUs) != 0) ent.s.apos.kind = 1;
  g3::space_link(r.space, ent);
}

void set_leaking(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kWater = 2, kSteam = 3, kForce = 30, kSteamForce = 100, kSeconds = 10,
                    kHoles = 10;
  RtcwLeak leak;
  leak.entity = e.number;
  leak.stuff = whole_of(e, "type", 0);
  if (leak.stuff == 0) leak.stuff = whole_of(e, "leaktype", 0);
  if (leak.stuff == kWater) leak.stuff = kSteam;
  leak.force = leak.stuff == kSteam ? kSteamForce : whole_of(e, "leakpressure", kForce);
  leak.lasts_ms = whole_of(e, "leaktime", kSeconds) * 1000;
  leak.left = whole_of(e, "leakcount", kHoles);
  r.dressings.leaks.push_back(leak);
}

// The effect spots whose character has come in, told from now on whose they are.
void own_spots(RtcwGameRules& r) {
  std::vector<int32_t>& spots = r.dressings.spots;
  for (size_t i = 0; i < spots.size();) {
    const int32_t slot =
        rtcw_campaign_cast_named(r.game, r.campaign, r.game.sp[size_t(spots[i])].ai_name);
    if (slot < 0) {
      ++i;
      continue;
    }
    RtcwEnt& e = ent_of(r, spots[i]);
    e.s.type = rtcw_type_of(r, kRtcwTypeCastEffect);
    e.s.other_entity = slot;
    e.r.sv_flags |= kRtcwSvBroadcast;
    g3::space_link(r.space, e);
    spots.erase(spots.begin() + ptrdiff_t(i));
  }
}

// A marker characters are sent to stands on the floor under it, unless the map says it hangs: the
// bot map's floor lies a hair over the level's own, and a marker placed right on that is nowhere.
void stand_marker(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kHangs = 1;
  constexpr float kFar = 4096, kSide = 17, kFoot = 24, kHead = 48;
  if ((e.spawnflags & kHangs) != 0) return;
  RtcwEnt& ent = ent_of(r, e.number);
  sh::Vec3f at = ent.r.origin + sh::Vec3f{0, 0, 1};
  const RtcwTrace down = ge::gen3::space_trace(
      r.space, r.game.ents.data(), at, {-kSide, -kSide, -kFoot}, {kSide, kSide, kHead},
      at - sh::Vec3f{0, 0, kFar}, e.number, gc::kRtcwMaskPlayerSolid | gc::kRtcwMonsterClip);
  if (!down.start_solid) at = down.end;
  ent.r.origin = at;
  for (int i = 0; i < 3; ++i)
    ent.s.origin[i] = ent.s.pos.base[i] = r.game.sp[size_t(e.number)].origin[i] = at[i];
}

}  // namespace

bool rtcw_dressing_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  switch (e.spawn) {
    case kRtcwSpawnMiscGamemodel:
      place_model(r, e);
      return true;
    case kRtcwSpawnFuncLeaky:
      set_leaking(r, e);
      return true;
    case kRtcwSpawnAiMarker:
      stand_marker(r, e);
      return true;
    case kRtcwSpawnAiEffect:
      r.dressings.spots.push_back(e.number);
      return true;
    case kRtcwSpawnPropsDecoration:
    case kRtcwSpawnPropsDecorationScale:
    case kRtcwSpawnPropsStatue:
      break;
    default:
      return false;
  }
  RtcwDressing d;
  d.entity = e.number;
  d.flags = e.spawnflags;
  d.statue = e.spawn == kRtcwSpawnPropsStatue;
  d.health = e.health;
  d.frail = d.statue || e.health != 0;
  d.shards = e.count;
  d.stuff = stuff_of(e);
  d.damage = std::max(e.damage, 1);
  RtcwEnt& ent = ent_of(r, e.number);
  if (!e.model2.empty()) ent.s.model = rtcw_file_number(r, kRtcwSpTextModels, e.model2);
  if (d.frail) {
    const float half = size_of(e, "wide") / 2;
    ent.s.type = kTypeMover;
    ent.r.contents = gc::kRtcwSolid;
    ent.r.mins = {-half, -half, 0};
    ent.r.maxs = {half, half, size_of(e, "high")};
  }
  if (d.frail || (d.flags & kMoves) != 0) d.last_frame = whole_of(e, "frames", 0);
  if (!d.statue) {
    const std::string_view hum = rtcw_sp_spawn_value(e.pairs, "noise");
    if (!hum.empty()) ent.s.loop_sound = rtcw_file_number(r, kRtcwSpTextSounds, hum);
    ent.s.frame = whole_of(e, "startonframe", 0);
    if ((d.flags & kLoops) != 0) d.loop_from = whole_of(e, "loop", 0);
    if ((d.flags & kMovesFromStart) != 0) wake(r, d);
  }
  if (e.spawn == kRtcwSpawnPropsDecorationScale) {
    ent.s.type = rtcw_type_of(r, kRtcwTypePlacedModel);
    rtcw_spawn_size(e, ent.s.angles2);
  }
  if (d.statue || (d.flags & kUnseen) == 0) g3::space_link(r.space, ent);
  r.dressings.all.push_back(d);
  return true;
}

bool rtcw_dressing_frail(const RtcwGameRules& r, int32_t entity) {
  const RtcwDressing* d = find(r, entity);
  return d && d->frail;
}

bool rtcw_dressing_harm(RtcwGameRules& r, int32_t entity, int32_t by, int32_t damage) {
  RtcwDressing* d = find(r, entity);
  if (!d) return false;
  if (!d->frail) return true;
  d->health -= damage;
  if (d->health <= 0) break_it(r, *d, by);
  return true;
}

void rtcw_dressing_touch(RtcwGameRules& r, int32_t entity, int32_t body) {
  RtcwDressing* d = find(r, entity);
  if (d && d->frail && (d->statue || (d->flags & kByTouch) != 0)) break_it(r, *d, body);
}

bool rtcw_dressing_use(RtcwGameRules& r, int32_t entity) {
  RtcwDressing* d = find(r, entity);
  if (!d) return false;
  if (d->statue) return true;
  RtcwEnt& e = ent_of(r, entity);
  if ((d->flags & kUnseen) != 0) {
    d->flags &= ~kUnseen;
    g3::space_link(r.space, e);
  } else if ((d->flags & kMoves) != 0) {
    wake(r, *d);
  } else if (r.game.sp[size_t(entity)].health != 0) {
    d->flags |= kUnseen;
    g3::space_unlink(r.space, e);
  }
  return true;
}

void rtcw_dressing_shot(RtcwGameRules& r, const RtcwTrace& met) {
  for (RtcwLeak& leak : r.dressings.leaks) {
    if (leak.entity != met.entity || leak.left == 0) continue;
    --leak.left;
    RtcwEnt& told = rtcw_tell(r, met.end, kRtcwSpEventLeak);
    told.s.time = leak.lasts_ms;
    told.s.density = leak.force;
    told.s.team = leak.stuff;
    for (int i = 0; i < 3; ++i) {
      told.s.origin[i] = met.end[i];
      told.s.origin2[i] = met.normal[i];
    }
    return;
  }
}

void rtcw_dressings_frame(RtcwGameRules& r) {
  own_spots(r);
  // Nothing joins the list after the start, so what falls here may break others.
  for (RtcwDressing& d : r.dressings.all) {
    if (d.gone) continue;
    if (d.statue) rtcw_hush(r, ent_of(r, d.entity));
    if (d.due_ms < 0 || r.game.level_time < d.due_ms) continue;
    d.due_ms = -1;
    if (d.statue)
      fall_on(r, d);
    else
      move_on(r, d);
  }
}

}  // namespace shooters_edge::server
