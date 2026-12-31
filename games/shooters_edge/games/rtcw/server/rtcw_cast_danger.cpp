// What a single player character runs from (rtcw_cast_danger.hpp).
//
// ge:summary Return to Castle Wolfenstein's dangers: weapons, missiles and who fears them
// ge:keywords rtcw cast avoiddanger danger fear flamethrower panzerfaust grenade missile on-fire
// ge:skill shooter
// ge:test tests/rtcw_cast_danger_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_danger.hpp"

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;
using Who = gc::RtcwCastCharacter;

// A weapon whose holder is feared: how far, by whom, and which way.
struct Feared {
  float range;
  float boldness;
  bool ahead;  // only along its aim
  bool flames;
  bool everyone;  // by its holder's side too, trigger held or not
};

// How far flames are feared.
constexpr float kFlames = 1400;

bool monster_attack(const RtcwCarried& held, Feared& f) {
  constexpr float kSpirits = 4000, kGroundBlast = 300, kBold = 0.8F;
  const bool zombie = held.character == Who::kZombie;
  if (zombie && held.weapon == gc::kRtcwWeaponMonsterAttack1)
    f = {kFlames, kBold, true, true, true};
  else if (zombie && held.weapon == gc::kRtcwWeaponMonsterAttack2 && held.effect)
    f = {kSpirits, kBold, false, false, true};
  else if (held.character == Who::kLoper && held.weapon == gc::kRtcwWeaponMonsterAttack3)
    f = {kGroundBlast, kBold, false, false, true};
  else
    return false;
  return true;
}

bool feared(const RtcwCarried& held, Feared& f) {
  constexpr int32_t kFuseLowMs = 3000;
  if (rtcw_cast_grenade(held.weapon)) {
    f = {1000, 0.9F, true, false, true};
    return held.fuse_ms != 0 && held.fuse_ms < kFuseLowMs;
  }
  if (rtcw_cast_monster_attack(held.weapon)) return monster_attack(held, f);
  switch (held.weapon) {
    case gc::kRtcwWeaponFlamethrower:
      f = {kFlames, 0.8F, true, true, false};
      return true;
    case gc::kRtcwWeaponPanzerfaust:
      f = {1000, 0.8F, true, false, false};
      return true;
    case gc::kRtcwWeaponVenom:
      f = {4000, 0.8F, true, false, false};
      return true;
    case gc::kRtcwWeaponTesla:
      f = {950, 0.6F, true, false, false};
      return true;
    default:
      return false;
  }
}

// Whether a point `off` from an aimed danger is near enough its line.
bool in_line(sh::Vec3f off, sh::Vec3f aim, float away) {
  constexpr float kCone = 0.95F, kCloseBy = 100;
  return sh::dot(off, aim) >= away * kCone - kCloseBy;
}

// Whether it knows of the danger at all.
bool notices(const RtcwThreat& threat, const RtcwWary& who, int32_t now) {
  constexpr int32_t kLatelyMs = 3000;
  if (who.of_client && (who.seen_at == 0 || who.seen_at < now - kLatelyMs)) return false;
  return who.state >= gc::RtcwCastState::kAlert ||
         rtcw_sight_in_view(who.view, who.fov, ge::gen3::to_angles(threat.place - who.origin));
}

}  // namespace

bool rtcw_cast_carried(const RtcwCarried& held, RtcwThreat& threat) {
  constexpr float kTactical = 0.5F;
  Feared f{};
  if (!feared(held, f)) return false;
  threat.range = f.range;
  threat.tactical = kTactical;
  threat.boldness = f.boldness;
  threat.aimed = f.ahead;
  threat.flames = f.flames;
  threat.hurts_friends = f.everyone || held.trigger;
  return true;
}

bool rtcw_cast_fears(const RtcwThreat& threat, const RtcwWary& who, const RtcwDanger& has,
                     int32_t now) {
  constexpr int32_t kNearlyOverMs = 50;
  if (has.until >= now + kNearlyOverMs) return false;
  if ((who.friends && !threat.hurts_friends) || (who.flame_proof && threat.flames)) return false;
  const bool fights = who.state >= gc::RtcwCastState::kCombat;
  if (who.tactical < threat.tactical || (fights && who.aggression > threat.boldness)) return false;
  const sh::Vec3f off = who.origin - threat.at;
  const float away = sh::length(off);
  if (away >= threat.range || (threat.aimed && !in_line(off, threat.aim, away))) return false;
  return notices(threat, who, now);
}

void rtcw_cast_danger_of(const RtcwThreat& threat, RtcwDanger& danger) {
  constexpr float kFurther = 1.5F;
  constexpr int32_t kAfterMs = 50;
  danger.entity = threat.entity;
  danger.at = threat.at;
  danger.until = threat.until + kAfterMs;
  danger.keep_away = threat.range * kFurther;
}

bool rtcw_cast_burning(RtcwDanger& danger, int32_t slot, sh::Vec3f at, int32_t now) {
  constexpr int32_t kNearlyOverMs = 2000, kRunsMs = 5000;
  constexpr float kAnywhere = 99999;
  if (slot != 0 && danger.until >= now + kNearlyOverMs) return false;
  danger.entity = slot;
  danger.at = at;
  danger.until = now + kRunsMs;
  danger.keep_away = kAnywhere;
  return true;
}

}  // namespace shooters_edge::server
