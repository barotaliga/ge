// Return to Castle Wolfenstein's shootable moving parts (rtcw_game_targets.hpp).
//
// ge:summary Return to Castle Wolfenstein's shootable movers: listed at the start, used or hurt
// ge:keywords rtcw shootable script_mover func_button health
// ge:skill shooter
// ge:test tests/rtcw_game_targets_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_targets.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

bool is_blast(int32_t cause) {
  switch (cause) {
    case gc::kRtcwDeathGrenade:
    case gc::kRtcwDeathGrenadeSplash:
    case gc::kRtcwDeathRocket:
    case gc::kRtcwDeathRocketSplash:
      return true;
    default:
      return false;
  }
}

// Whether the mover stands where it began: only then does a hit use it.
bool at_rest(RtcwGameRules& r, int32_t entity) {
  const RtcwDoorPart* door = rtcw_door_of(r.door_parts, entity);
  return !door || door->state == RtcwDoorState::kShut;
}

void hurt(RtcwGameRules& r, RtcwTarget& t, int32_t damage) {
  const int32_t before = t.health, entity = t.entity;
  t.health -= damage;
  if (t.health > 0) {
    r.campaign.things.push_back(
        {entity, RtcwEntityEvent::kPain, std::to_string(t.health) + " " + std::to_string(before)});
    return;
  }
  r.campaign.things.push_back({entity, RtcwEntityEvent::kDeath, {}});
  std::erase_if(r.targets, [&](const RtcwTarget& gone) { return gone.entity == entity; });
  // Out of the world at once; its script still has its last words to say.
  RtcwEnt& e = r.game.ents[size_t(entity)];
  ge::gen3::space_unlink(r.space, e);
  e.r.contents = 0;
}

}  // namespace

void rtcw_target_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kWaits = 1, kBlastsOnly = 4;
  const int32_t health = std::atoi(std::string(rtcw_sp_spawn_value(e.pairs, "health")).c_str());
  if (health == 0) return;
  switch (e.spawn) {
    case kRtcwSpawnScriptMover:
      if ((e.spawnflags & kWaits) != 0) return;
      r.targets.push_back({.entity = e.number,
                           .health = health,
                           .scripted = true,
                           .blasts_only = (e.spawnflags & kBlastsOnly) != 0});
      return;
    case kRtcwSpawnFuncButton:
    case kRtcwSpawnFuncDoor:
    case kRtcwSpawnFuncDoorRotating:
    case kRtcwSpawnFuncStatic:
      r.targets.push_back({.entity = e.number});
      return;
    default:
      return;
  }
}

bool rtcw_is_target(const RtcwGameRules& r, int32_t entity) {
  return std::ranges::find(r.targets, entity, &RtcwTarget::entity) != r.targets.end();
}

bool rtcw_target_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage,
                      int32_t cause) {
  const auto t = std::ranges::find(r.targets, entity, &RtcwTarget::entity);
  if (t == r.targets.end()) return false;
  if (!t->scripted) {
    if (at_rest(r, entity)) rtcw_use_entity(r, entity, attacker);
  } else if (!t->blasts_only || is_blast(cause)) {
    hurt(r, *t, damage);
  }
  return true;
}

}  // namespace shooters_edge::server
