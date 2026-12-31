// How a single player character fights (rtcw_cast_fight.hpp).
//
// ge:summary Return to Castle Wolfenstein's character fight: boldness, aim, muzzle, hits, trigger
// ge:keywords rtcw cast fight aggression cover retreat accuracy aim can-hit trigger weapon-sway
// ge:skill shooter
// ge:test tests/rtcw_cast_fight_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_fight.hpp"

#include <algorithm>
#include <array>

#include "core/libm/libm.hpp"
#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
using A = gc::RtcwCastAttribute;
using C = gc::RtcwCastCharacter;
using sh::Vec3f;

Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }

float attribute(const RtcwFighter& f, A a) { return (*f.attributes)[static_cast<size_t>(a)]; }

float ratio(int32_t part, int32_t whole) {
  return static_cast<float>(part) / static_cast<float>(whole);
}

float enemy_apart(const RtcwFighter& f) {
  return sh::length(f.enemy->body.origin - to_vec(f.ps->origin));
}

// A fright `at` some moment, all of it at once and none after `span` ms: how much is left, 0..1.
float left_of(int32_t at, int32_t span, int32_t now) {
  const int32_t left = at + span - now;
  return left > 0 ? ratio(left, span) : 0;
}

constexpr float kLowHealth = 50;
constexpr float kPainWeight = 3, kRollWeight = 2;
constexpr int32_t kPainSpanMs = 15000, kRollSpanMs = 10000;
constexpr float kBoldSpanMs = 10000;  // what whole aggression takes off either
constexpr float kLevelDistance = 800, kDistanceSpan = 8000;

// The wave a side's characters feel bolder in, in turn.
float wave(const RtcwFighter& f) {
  constexpr int32_t kWaveStepMs = 2000, kWaveMs = 4000, kWaveSideMs = 500;
  constexpr int32_t kWaveMemoryMs = 10000;
  constexpr float kWaveMost = 0.3f;
  const int32_t side = f.ps->team;
  const int32_t at = (f.now + kWaveStepMs * side) % (kWaveMs + kWaveSideMs * side);
  if (at <= kWaveMs || f.own_seen_at <= f.now - kWaveMemoryMs) return 0;
  return kWaveMost * ratio(f.now - f.own_seen_at, kWaveMemoryMs);
}

constexpr float kChasesOver = 0.6f, kHidesUnder = 0.4f;
constexpr float kAttackingNerve = 1.2f, kRestingNerve = 0.8f, kAimedAtNerve = 0.6f,
                kInCompanyNerve = 3;
constexpr float kInAim = 0.97f;  // the cosine of an aim that is on it

// The short weapons whose holder goes on after its enemy: past `most` units, or while the enemy
// was not hurt lately. `only` names the characters that do so (none: all).
struct Pressing {
  int32_t weapon;
  float most;
  std::array<C, 2> only;
};
constexpr float kNoMost = 1e9f;
constexpr int32_t kHurtMs = 3000;
constexpr std::array<Pressing, 4> kPressing{{
    {gc::kRtcwWeaponVenom, 300, {C::kNone, C::kNone}},
    {gc::kRtcwWeaponTesla, 128, {C::kNone, C::kNone}},
    {gc::kRtcwWeaponPanzerfaust, 300, {C::kProtosoldier, C::kSuperSoldier}},
    {gc::kRtcwWeaponFlamethrower, kNoMost, {C::kVenom, C::kVenom}},
}};

// An accuracy's change with how long the enemy stayed in view.
constexpr float kAccuracySwing = 0.4f;
constexpr float kSteadyMs = 500, kSteadyBySkillMs = 3500;

float slow_sine(int32_t now, float period) {
  return static_cast<float>(ge::core::libm::sin(static_cast<double>(now) / period));
}

// Where the enemy's feet are thought to be.
Vec3f thought_place(const RtcwFighter& f) {
  const RtcwSeen& s = *f.seen;
  if (s.seen_at >= s.checked_at) return f.enemy->body.origin;
  return s.direct_at == s.checked_at ? s.direct_pos : s.seen_pos;
}

// Where a weapon's shot starts beside and above the eye.
struct Muzzle {
  float right, up;
};
constexpr Muzzle muzzle_of(int32_t weapon) {
  switch (weapon) {
    case gc::kRtcwWeaponPanzerfaust:
      return {10, -10};
    case gc::kRtcwWeaponDynamite:
    case gc::kRtcwWeaponGrenadePineapple:
    case gc::kRtcwWeaponGrenadeLauncher:
      return {20, 0};
    case gc::kRtcwWeaponAkimbo:
      return {0, -8};
    default:
      return {6, -4};
  }
}

float whole(float x) {
  return static_cast<float>(static_cast<int32_t>(x + (x < 0 ? -0.5f : 0.5f)));
}

// The box a try sweeps, as its half sizes.
Vec3f swept_half(int32_t weapon) {
  constexpr Vec3f kShot{6, 6, 6}, kFlame{30, 30, 24};
  if (weapon == gc::kRtcwWeaponGauntlet) return {};
  return weapon == gc::kRtcwWeaponFlamethrower ? kFlame : kShot;
}

bool flies_a_missile(int32_t weapon) {
  return weapon == gc::kRtcwWeaponPanzerfaust || weapon == gc::kRtcwWeaponDynamite ||
         rtcw_cast_grenade(weapon);
}

// The tries after the one along the aim: to a side of the enemy's box, at a height of it.
struct Try {
  float side, height;
};
constexpr float kInset = 0.9f;
constexpr std::array<Try, 6> kTries{{{1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {1, 1}, {-1, 1}}};

bool may_shoot(const RtcwFighter& f, bool mounted) {
  const gc::RtcwPlayerState& ps = *f.ps;
  const bool airborne = ps.ground_entity == gc::kRtcwEntityNone && !f.in_water &&
                        ps.powerups[gc::kRtcwPowerFlight] == 0;
  return f.weapon != 0 && (mounted || !airborne) && ps.stats[gc::kRtcwStatHealth] > 0 &&
         rtcw_cast_arms_loaded(ps, f.weapon);
}

}  // namespace

bool rtcw_cast_in_aim(const RtcwFighter& f) {
  if (f.enemy == nullptr || !f.enemy_armed || attribute(f, A::kTactical) <= 0.5f ||
      (f.flags & gc::kRtcwCastRolls) == 0 || sh::length(to_vec(f.ps->velocity)) >= 1)
    return false;
  Vec3f from_enemy = to_vec(f.ps->origin) - f.enemy->body.origin;
  sh::normalize(from_enemy);
  return dot(sh::angle_vectors(f.enemy->view).forward, from_enemy) > kInAim;
}

bool rtcw_cast_has_rounds(const RtcwFighter& f) {
  return f.ps->team == static_cast<int32_t>(gc::RtcwCastTeam::kMonster) ||
         rtcw_cast_arms_loaded(*f.ps, f.weapon);
}

float rtcw_cast_boldness(const RtcwFighter& f) {
  if (!rtcw_cast_has_rounds(f)) return 0;
  const float a = attribute(f, A::kAggression);
  const auto shorter = static_cast<int32_t>(kBoldSpanMs * a * a);
  const auto health = static_cast<float>(f.ps->stats[gc::kRtcwStatHealth]);
  float fear = kPainWeight * left_of(f.fight->pain_at, kPainSpanMs - shorter, f.now) +
               kRollWeight * left_of(f.fight->rolled_at, kRollSpanMs - shorter, f.now);
  if (health < kLowHealth) fear += 1 - health / kLowHealth;
  float bold = 1 - fear * (1 - a);
  if (f.enemy != nullptr) bold += (enemy_apart(f) - kLevelDistance) / kDistanceSpan;
  if (f.ps->weapon_time > 0) bold -= ratio(f.ps->weapon_time, 1000);
  return std::max(bold * a + wave(f), 0.0f);
}

bool rtcw_cast_chases(const RtcwFighter& f) {
  return rtcw_cast_has_rounds(f) &&
         (attribute(f, A::kAggression) == 1 || rtcw_cast_boldness(f) > kChasesOver);
}

bool rtcw_cast_hides(const RtcwFighter& f, bool attacking) {
  const bool monster = f.ps->team == static_cast<int32_t>(gc::RtcwCastTeam::kMonster);
  if (!monster && (f.weapon == 0 || !rtcw_cast_has_rounds(f))) return true;
  if (attribute(f, A::kAggression) == 1) return false;
  float nerve = attacking ? kAttackingNerve : kRestingNerve;
  if (f.led) nerve *= kInCompanyNerve;
  if (attacking && rtcw_cast_in_aim(f)) nerve *= kAimedAtNerve;
  return rtcw_cast_boldness(f) * nerve < kHidesUnder;
}

bool rtcw_cast_retreats(const RtcwFighter& f, ge::core::Rng& rng) {
  constexpr float kReckless = 0.2f, kTacticalLeast = 0.11f, kTacticalSpread = 0.5f;
  constexpr int32_t kBusyMs = 500, kCoverLateMs = 100;
  const bool monster = f.ps->team == static_cast<int32_t>(gc::RtcwCastTeam::kMonster);
  if (!monster && (f.weapon == 0 || !rtcw_cast_has_rounds(f))) return true;
  const float tactical = attribute(f, A::kTactical);
  if (f.led || f.large || (attribute(f, A::kAggression) >= 1 && tactical <= kReckless))
    return false;
  const auto drawn = static_cast<float>(ge::core::next(rng));
  if (tactical <= kTacticalLeast + drawn * kTacticalSpread) return false;
  if (f.ps->weapon_time > kBusyMs) return true;
  return f.fight->cover_at < f.now - kCoverLateMs && rtcw_cast_hides(f, true);
}

bool rtcw_cast_stands(const RtcwFighter& f) {
  if (f.enemy == nullptr) return true;
  for (const Pressing& row : kPressing) {
    const bool his =
        row.only[0] == C::kNone || row.only[0] == f.character || row.only[1] == f.character;
    if (row.weapon == f.weapon && his)
      return enemy_apart(f) <= row.most && f.enemy_pain_at >= f.now - kHurtMs;
  }
  return true;
}

float rtcw_cast_accuracy(const RtcwFighter& f) {
  const float own = attribute(f, A::kAimAccuracy);
  if (f.enemy == nullptr) return own;
  const float steady = kSteadyMs + kSteadyBySkillMs * (1 - f.skill);
  const auto in_view = static_cast<float>(f.now - f.seen->direct_missed_at);
  const float held = std::min(in_view / steady, 1.0f);
  return std::clamp(own + kAccuracySwing * (held - 0.5f), 0.0f, 1.0f);
}

Vec3f rtcw_cast_aim(const RtcwFighter& f) {
  constexpr float kRocketSpeed = 900, kRocketNear = 512, kRocketFallSpeed = 500,
                  kRocketFallSpan = 2048;
  constexpr float kWaverPast = 256, kWaverLeast = 0.3f, kWaverSeconds = 0.4f;
  constexpr float kWaverMs = 500, kWaverSlotMs = 100;
  constexpr float kLeadsOver = 0.2f, kLeadSeconds = 0.2f;
  const bool rocket = f.weapon == gc::kRtcwWeaponPanzerfaust;
  const bool gunner = rocket && f.character == C::kStimRocket;
  const float skill = gunner ? 1 : attribute(f, A::kAimSkill);
  const float accuracy = gunner ? 1 : rtcw_cast_accuracy(f);
  const Vec3f going = f.enemy->velocity;
  const Vec3f eye = to_vec(f.ps->origin) + Vec3f{0, 0, static_cast<float>(f.ps->view_height)};
  Vec3f at = thought_place(f);
  at.z += f.enemy->body.view_height;
  const float away = sh::length(at - eye);
  if (rocket) {
    at = at + going * (skill * skill * away / kRocketSpeed);
    const float feet = f.enemy->body.origin.z + f.enemy->body.mins.z;
    if (away < kRocketNear)
      at.z -= sh::length(going) / kRocketFallSpeed * (1 - away / kRocketFallSpan) * (at.z - feet);
  }
  float lead = skill > kLeadsOver ? skill * kLeadSeconds : 0;
  if (away > kWaverPast) {
    const float period = kWaverMs + kWaverSlotMs * static_cast<float>((f.slot + 3) % 4);
    const float width = kWaverLeast + (1 - kWaverLeast) * (1 - accuracy);
    lead += width * kWaverSeconds * slow_sine(f.now, period);
  }
  return ge::gen3::to_angles(at + going * lead - eye);
}

bool rtcw_cast_can_hit(const RtcwFighter& f, const RtcwHitFrom& from, const RtcwHitWorld& world) {
  const bool mounted = from.stands_on >= 0;
  if (f.enemy == nullptr || !may_shoot(f, mounted)) return false;
  // a warrior's battle cry needs no aim
  if (f.character == C::kWarriorZombie && f.weapon == gc::kRtcwWeaponMonsterAttack2) return true;
  if (!from.through && f.seen->direct_at != f.seen->direct_checked_at) return false;

  const RtcwSightBody& foe = f.enemy->body;
  const Vec3f eye = from.origin + Vec3f{0, 0, from.view_height};
  const sh::ViewAxes ax =
      sh::angle_vectors(ge::gen3::to_angles(foe.origin + Vec3f{0, 0, foe.view_height} - eye));
  constexpr float kGunAhead = 16;
  const Muzzle m = mounted ? Muzzle{.right = 0, .up = kGunAhead} : muzzle_of(f.weapon);
  Vec3f start = eye + ax.right * m.right + ax.up * m.up;
  if (mounted) start = start + ax.forward * kGunAhead;
  start = {whole(start.x), whole(start.y), whole(start.z)};
  const float away = sh::length(foe.origin - start);
  if (from.range <= away && from.range < away - foe.maxs.x) return false;

  const Vec3f along = start + ax.forward * std::min(from.range, away);
  const float half = (foe.maxs.z - foe.mins.z) / 2;
  const Vec3f reach = mounted ? Vec3f{} : swept_half(f.weapon);
  const int32_t mask = !mounted && flies_a_missile(f.weapon) ? gc::rtcw_mask_missile_shot(true)
                                                             : gc::rtcw_mask_shot(true);
  bool own_side = false;  // one of its side stands before the enemy
  const auto lands = [&](Vec3f end) {
    const RtcwTrace t = world.box(world.ctx, start, Vec3f{} - reach, reach, end,
                                  mounted ? from.stands_on : f.slot, mask);
    if (t.fraction == 1) return !t.start_solid;
    if (t.entity == foe.number || world.live_prop(world.ctx, t.entity)) return true;
    if (!from.through || t.start_solid) return false;
    own_side = world.own_side(world.ctx, t.entity);
    return !own_side;
  };
  if (!world.joined(world.ctx, start, along)) return false;
  if (lands(along)) return true;
  for (const Try& t : kTries) {
    Vec3f end = along + ax.right * (foe.maxs.x * kInset * t.side);
    end.z = foe.origin.z + foe.mins.z + half;
    end = end + ax.up * (half * kInset * t.height);
    if (!world.joined(world.ctx, start, end)) return false;
    if (own_side) return false;
    if (lands(end)) return true;
  }
  return false;
}

bool rtcw_cast_fired_still(int32_t weapon) {
  constexpr std::array<int32_t, 5> kStill{gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand,
                                          gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponSnooperscope,
                                          gc::kRtcwWeaponPanzerfaust};
  return std::find(kStill.begin(), kStill.end(), weapon) != kStill.end();
}

bool rtcw_cast_trigger(RtcwFight& fight, const RtcwFighter& f, ge::core::Rng& rng) {
  constexpr std::array<int32_t, 4> kSpraying{gc::kRtcwWeaponMp40, gc::kRtcwWeaponVenom,
                                             gc::kRtcwWeaponFg42, gc::kRtcwWeaponFg42scope};
  constexpr std::array<C, 4> kSteady{C::kBlackGuard, C::kStimDual, C::kStimRocket, C::kStimTesla};
  constexpr int32_t kApartMs = 500, kOneIn = 5, kLeastMs = 100, kSpreadMs = 99;
  const auto in = [](const auto& list, auto x) {
    return std::find(list.begin(), list.end(), x) != list.end();
  };
  if (in(kSpraying, f.weapon) && !in(kSteady, f.character) &&
      fight.released_until < f.now - kApartMs && ge::core::int_in(rng, 1, kOneIn) == 1)
    fight.released_until = f.now + kLeastMs + ge::core::int_in(rng, 0, kSpreadMs);
  return fight.released_until <= f.now;
}

Vec3f rtcw_cast_sway(C character, int32_t weapon, int32_t now) {
  const auto sine = [&](float period) { return slow_sine(now, period); };
  const bool flames = weapon == gc::kRtcwWeaponFlamethrower ||
                      (weapon == gc::kRtcwWeaponMonsterAttack1 && character == C::kZombie);
  if (flames) return {(3 + 4 * sine(320)) * sine(500), (6 + 8 * sine(250)) * sine(400), 0};
  if (weapon != gc::kRtcwWeaponVenom) return {};
  // a spinning barrel jerks: its waves go in whole steps
  constexpr int32_t kPitchMs = 200, kYawMs = 150, kYawFastMs = 100;
  const auto step = [&](int32_t ms) {
    const int32_t steps = now / ms;
    return static_cast<double>(steps);
  };
  return {2 * static_cast<float>(ge::core::libm::cos(step(kPitchMs))),
          10 * static_cast<float>(ge::core::libm::sin(step(kYawMs)) *
                                  ge::core::libm::sin(step(kYawFastMs))),
          0};
}

float rtcw_cast_shot_noise(int32_t weapon) {
  struct Loud {
    float range;
    std::array<int32_t, 4> weapons;
  };
  constexpr std::array<Loud, 6> kLoud{{
      {64,
       {gc::kRtcwWeaponKnife, gc::kRtcwWeaponGauntlet, gc::kRtcwWeaponSten,
        gc::kRtcwWeaponSilencer}},
      {128, {gc::kRtcwWeaponGarand, gc::kRtcwWeaponSnooperscope}},
      {700, {gc::kRtcwWeaponLuger, gc::kRtcwWeaponColt, gc::kRtcwWeaponAkimbo}},
      {1500,
       {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadePineapple, gc::kRtcwWeaponFg42,
        gc::kRtcwWeaponFg42scope}},
      {2000, {gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponMauser}},
      {3000, {gc::kRtcwWeaponDynamite}},
  }};
  constexpr float kOther = 1000;
  if (weapon == 0) return 0;
  for (const Loud& l : kLoud)
    if (std::find(l.weapons.begin(), l.weapons.end(), weapon) != l.weapons.end()) return l.range;
  return kOther;
}

}  // namespace shooters_edge::server
