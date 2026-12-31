// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each swing's blows, their moments and harm: numbers the game fixes)
//
// The monsters' close attacks (rtcw_campaign_blows.hpp).
//
// ge:summary Return to Castle Wolfenstein's monsters' swings, the black guard's kick, attack cries
// ge:keywords rtcw cast monster melee swing kick strike attack-cry own-move
// ge:skill shooter
// ge:test tests/rtcw_campaign_blows_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

#include "gen3/angles.hpp"
#include "gen3/space.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guard.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_powers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

namespace act = ge::gen3::botact;
using Move = gc::RtcwCastAttack;
using Sound = gc::RtcwCastSound;

constexpr int32_t kNoMarks = 0x10;  // a surface nothing strikes

// When a swing's clip lets the legs go after the enemy.
enum class Legs : uint8_t { kFree, kOnceStruck, kRooted };

struct Swing {
  int32_t damage = 0;
  std::array<int32_t, 3> after_ms{};  // each blow's time from the one before; 0: no more
  Legs legs = Legs::kFree;
};

constexpr std::array<Swing, 5> kZombieSwings{{{16, {550}, Legs::kOnceStruck},
                                              {16, {450}, Legs::kOnceStruck},
                                              {16, {450}, Legs::kOnceStruck},
                                              {12, {400, 400}, Legs::kOnceStruck},
                                              {20, {400, 350, 450}, Legs::kOnceStruck}}};
constexpr std::array<Swing, 5> kWarriorSwings{{{16, {500}},
                                               {16, {750}},
                                               {16, {900}},
                                               {12, {750}, Legs::kRooted},
                                               {20, {700}, Legs::kRooted}}};
constexpr std::array<Swing, 3> kHelgaSwings{{{20, {800}}, {14, {550, 400}}, {12, {500, 350, 450}}}};

// One monster's swings, by its figure's clips from `clip` on.
struct Swings {
  std::string_view clip;
  std::span<const Swing> swings;
  float past = 0;       // how much farther than its weapon's range a blow reaches
  float near = 0;       // it steps closer to be this near
  int32_t look_ms = 0;  // its enemy's place is looked ahead to in two steps of this
};
constexpr Swings kZombie{"attack1", kZombieSwings, 4, 16, 500};
constexpr Swings kWarrior{"attack1", kWarriorSwings, -36, 16, 500};  // 44 of its 80
constexpr Swings kHelga{"attack3", kHelgaSwings, 10, 8, 300};

RtcwOwnMove& own(const RtcwThinker& t) { return t.c.own_moves[t.at()]; }

const RtcwWatchBody& enemy_of(const RtcwThinker& t) {
  return t.ear.bodies[static_cast<size_t>(t.mood().enemy)];
}

float own_range(const RtcwThinker& t) {
  RtcwArmsNow now;
  now.now = t.now();
  now.character = t.cast.setup.character;
  return rtcw_cast_arms_range(t.arms(), t.ps(), now, t.arms().weapon);
}

void sounds(const RtcwThinker& t, int32_t from, Sound sound) {
  rtcw_campaign_voice(t.game, t.c, t.slot, sound, from);
}

// A line from `a` to `b` that ends on its enemy: what it met.
bool meets(const RtcwThinker& t, sh::Vec3f a, sh::Vec3f b, RtcwStrike& s) {
  if (t.game.space == nullptr) return false;
  const RtcwTrace met = ge::gen3::space_trace(*t.game.space, t.game.ents.data(), a, {}, {}, b,
                                              t.slot, gc::rtcw_mask_shot(true));
  if (met.fraction >= 1 || (met.surface_flags & kNoMarks) != 0 || met.entity != t.mood().enemy)
    return false;
  s.slot = t.slot;
  s.target = met.entity;
  s.at = met.end;
  s.normal = met.normal;
  return true;
}

// The gap between its box and its enemy's, were the enemy at `at`.
float gap_to(const RtcwThinker& t, sh::Vec3f at) {
  return sh::length(at - t.origin()) - enemy_of(t).body.maxs.x - t.ps().maxs[0];
}

bool is_helga(const RtcwThinker& t) { return own(t).move == Move::kHelgaMelee; }

void blow_falls(const RtcwThinker& t, const Swings& of, const Swing& swing) {
  RtcwStrike s;
  const float reach = own_range(t) + of.past;
  const sh::Vec3f at = enemy_of(t).body.origin;
  const bool lands = is_helga(t) ? gap_to(t, at) < reach && meets(t, t.origin(), at, s)
                                 : rtcw_campaign_blow_meets(t, reach, s);
  if (lands) {
    s.damage = swing.damage;
    t.c.strikes.push_back(s);
    sounds(t, is_helga(t) ? s.target : t.slot, Sound::kStay);
  } else if (!is_helga(t)) {
    sounds(t, t.slot, Sound::kFollow);
  }
  t.arms().fired_at[static_cast<size_t>(t.arms().weapon)] = t.now();
  ++own(t).struck;
}

// Its legs taken off the clip, and still while they come out of it.
void free_legs(const RtcwThinker& t) {
  constexpr int32_t kComesOutMs = 200;
  if (t.ps().legs_timer == 0) return;
  t.ps().legs_timer = 0;
  int32_t& still = t.c.holds[t.at()].still_until;
  still = std::max(still, t.now() + kComesOutMs);
}

void steps_closer(const RtcwThinker& t, const Swings& of) {
  constexpr int32_t kSteps = 2;
  sh::Vec3f to = rtcw_campaign_carry_on(t.game, t.c, t.mood().enemy, of.look_ms, -1, kSteps).end;
  if (is_helga(t)) to.z = t.origin().z;
  if (gap_to(t, to) <= of.near) return;
  if (!is_helga(t)) free_legs(t);
  if (t.bots().lib != nullptr) ge::gen3::bot_act(t.bots().lib->hands[t.at()], act::kForward);
}

// Which of its swings its torso plays, null for none.
const Swing* swing_of(const RtcwThinker& t, const Swings& of) {
  const int32_t n = rtcw_anims_clip_past(t.game.anims, t.ps(), of.clip);
  return n >= 0 && n < static_cast<int32_t>(of.swings.size()) ? &of.swings[static_cast<size_t>(n)]
                                                              : nullptr;
}

void face_enemy(const RtcwThinker& t) {
  if (!is_helga(t)) {
    rtcw_campaign_aim(t);
    return;
  }
  const sh::Vec3f eye = t.origin() + sh::Vec3f{0, 0, static_cast<float>(t.ps().view_height)};
  t.drive().ideal = ge::gen3::to_angles(enemy_of(t).body.origin - eye);
}

void swings(const RtcwThinker& t, const Swings& of) {
  gc::RtcwPlayerState& ps = t.ps();
  const bool over = ps.torso_timer == 0 || (is_helga(t) && ps.legs_timer == 0);
  if (over) return rtcw_campaign_fight_or_idle(t);
  if (t.mood().enemy < 0) {
    if (!is_helga(t)) return;  // the clip plays out
    ps.legs_timer = ps.torso_timer = 0;
    return rtcw_campaign_fight_or_idle(t);
  }
  const Swing* swing = swing_of(t, of);
  if (swing == nullptr) return rtcw_campaign_fight_or_idle(t);
  const auto due = [&] {
    const auto n = static_cast<size_t>(own(t).struck);
    return n < swing->after_ms.size() ? swing->after_ms[n] : 0;
  };
  const int32_t since = t.now() - t.arms().fired_at[static_cast<size_t>(t.arms().weapon)];
  const bool more = due() != 0;
  if (more && since > due()) blow_falls(t, of, *swing);
  if (more || !is_helga(t)) face_enemy(t);
  if (swing->legs == Legs::kFree ||
      (swing->legs == Legs::kOnceStruck && (ps.legs_timer == 0 || due() == 0)))
    steps_closer(t, of);
}

void kicks(const RtcwThinker& t) {
  constexpr int32_t kFootOutMs = 300, kDamage = 25;
  constexpr float kPast = 16, kThrown = 300, kLift = 0.5F;
  if (t.ps().legs_timer == 0) return rtcw_campaign_fight_or_idle(t);
  if (t.mood().enemy < 0 || own(t).struck != 0) return;
  rtcw_campaign_aim(t);
  if (t.think().changed_at >= t.now() - kFootOutMs) return;
  own(t).struck = 1;
  RtcwStrike s;
  if (!rtcw_campaign_blow_meets(t, own_range(t) + kPast, s)) return;
  s.damage = kDamage;
  s.way = sh::angle_vectors(t.drive().view).forward;
  s.thrown = sh::Vec3f{s.way.x, s.way.y, kLift} * kThrown;
  t.c.strikes.push_back(s);
}

}  // namespace

bool rtcw_campaign_blow_meets(const RtcwThinker& t, float reach, RtcwStrike& s) {
  constexpr float kAside = 6, kBelow = 4;
  const gc::RtcwPlayerState& ps = t.ps();
  const sh::ViewAxes view =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  const sh::Vec3f at = t.origin() + sh::Vec3f{0, 0, static_cast<float>(ps.view_height)} +
                       view.right * kAside - view.up * kBelow;
  const sh::Vec3f hand{std::nearbyint(at.x), std::nearbyint(at.y), std::nearbyint(at.z)};
  return meets(t, hand, hand + view.forward * reach, s);
}

void rtcw_campaign_cries(const RtcwThinker& t) {
  constexpr int32_t kRestMs = 5000, kQuietThrows = 4;
  RtcwCry& cry = t.c.cries[t.at()];
  cry.due = false;
  const RtcwMood& m = t.mood();
  if (cry.next_at > t.now() || std::max(m.hold_fire_until, m.script_hold_fire_until) >= t.now())
    return;
  const int32_t weapon = t.arms().weapon;
  if (weapon == gc::kRtcwWeaponGrenadeLauncher && ge::core::int_in(t.c.rng, 0, kQuietThrows) != 0)
    return;
  cry.next_at = t.now() + kRestMs;
  if (t.ear.event(t.ear.ctx, t.slot, RtcwCastEvent::kAttackSound, t.cast.name).denied) return;
  sounds(t, t.slot, weapon == gc::kRtcwWeaponLuger ? Sound::kOrders : Sound::kAttack);
}

void rtcw_campaign_attack_clip(const RtcwThinker& t) {
  RtcwBodyAnims& anims = t.game.anims;
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondWeapons, t.arms().weapon);
  rtcw_anims_event(anims, t.ps(), gc::kRtcwEventFireWeapon, false, true);
}

bool rtcw_campaign_own_move_start(const RtcwThinker& t, Move move) {
  switch (move) {
    case Move::kWarriorDefense:
      if (!rtcw_campaign_guard_start(t)) return false;
      break;
    case Move::kZombieMelee:
    case Move::kWarriorMelee:
    case Move::kHelgaMelee:
    case Move::kBlackGuardKick:
      break;
    default:
      if (rtcw_campaign_is_power(move)) return rtcw_campaign_power_start(t, move);
      if (rtcw_campaign_is_heinrichs(move)) return rtcw_campaign_heinrich_start(t, move);
      ++t.c.waiting;  // its step is not in yet
      return false;
  }
  t.arms().fired_at[static_cast<size_t>(t.arms().weapon)] = t.now();
  own(t).move = move;
  own(t).struck = 0;
  if (!rtcw_campaign_aim(t)) t.drive().ideal.y = t.drive().view.y;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kOwnMove);
  if (move == Move::kWarriorDefense) return true;
  if (move == Move::kHelgaMelee)
    sounds(t, t.slot, Sound::kAttack);
  else
    rtcw_campaign_cries(t);
  if (move == Move::kBlackGuardKick) {
    int32_t ms = 0;
    rtcw_anims_clip(t.game.anims, t.ps(), "kick", gc::kRtcwPartBoth, ms);
    return true;
  }
  rtcw_campaign_attack_clip(t);
  if (move == Move::kWarriorMelee) rtcw_anims_tell(t.game.anims, t.slot, gc::kRtcwCondCharging, 0);
  if (move == Move::kHelgaMelee) rtcw_campaign_own_move(t);
  return true;
}

void rtcw_campaign_own_move(const RtcwThinker& t) {
  if (rtcw_campaign_guest(t.c, t.slot) != nullptr) return rtcw_campaign_guest_goes_on(t);
  switch (own(t).move) {
    case Move::kZombieMelee:
      return swings(t, kZombie);
    case Move::kWarriorMelee:
      return swings(t, kWarrior);
    case Move::kHelgaMelee:
      return swings(t, kHelga);
    case Move::kBlackGuardKick:
      return kicks(t);
    case Move::kWarriorDefense:
      return rtcw_campaign_guard(t);
    default:
      if (rtcw_campaign_is_power(own(t).move)) return rtcw_campaign_power(t);
      if (rtcw_campaign_is_heinrichs(own(t).move)) return rtcw_campaign_heinrich(t);
      return rtcw_campaign_fight_or_idle(t);
  }
}

bool rtcw_campaign_own_move_holds(const RtcwCampaign& c, int32_t slot) {
  const auto at = static_cast<size_t>(slot);
  const Move move = c.own_moves[at].move;
  return c.thinks[at].func == RtcwCastFunc::kOwnMove &&
         (move == Move::kHelgaMelee || move == Move::kHelgaSpirit ||
          rtcw_campaign_is_heinrichs(move));
}

}  // namespace shooters_edge::server
