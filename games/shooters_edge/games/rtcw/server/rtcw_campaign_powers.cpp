// The monsters' attacks from afar (rtcw_campaign_powers.hpp).
//
// ge:summary Return to Castle Wolfenstein's zombies' flame and spirits, the loper's leap and shock
// ge:keywords rtcw cast monster zombie-flame spirit helga loper leap lightning shock own-move
// ge:skill shooter
// ge:test tests/rtcw_campaign_powers_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_powers.hpp"

#include <algorithm>

#include "gen3/space.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

using Move = gc::RtcwCastAttack;

RtcwOwnMove& own(const RtcwThinker& t) { return t.c.own_moves[t.at()]; }
gc::RtcwEntityState& shown(const RtcwThinker& t) { return t.game.ents[t.at()].s; }
int32_t& used_at(const RtcwThinker& t) {
  return t.arms().fired_at[static_cast<size_t>(t.arms().weapon)];
}
int32_t under_way(const RtcwThinker& t) { return t.now() - t.think().changed_at; }

const RtcwWatchBody& enemy_of(const RtcwThinker& t) {
  return t.ear.bodies[static_cast<size_t>(t.mood().enemy)];
}

// Its body let go of the clip, or held `ms` more; then it fights on.
void ends(const RtcwThinker& t, int32_t legs_ms, int32_t torso_ms) {
  t.ps().legs_timer = legs_ms;
  t.ps().torso_timer = torso_ms;
  rtcw_campaign_fight_or_idle(t);
}

void plays(const RtcwThinker& t, std::string_view clip, int8_t part) {
  int32_t ms = 0;
  rtcw_anims_clip(t.game.anims, t.ps(), clip, part, ms);
}

void keeps_facing(const RtcwThinker& t) { t.drive().ideal.y = t.drive().view.y; }

// THE FLAME

constexpr int32_t kFlameMs = 4000;

void flame_begins(const RtcwThinker& t) {
  gc::RtcwEntityState& s = shown(t);
  s.other_entity2 = t.mood().enemy;
  s.effect_times[2] = s.fire_start = t.now();
  s.fire_end = t.now() + kFlameMs;
  keeps_facing(t);
  plays(t, "both_attack1", gc::kRtcwPartBoth);
  t.ps().legs_timer = t.ps().torso_timer = kFlameMs;
}

void flames(const RtcwThinker& t) {
  constexpr int32_t kDiesDownMs = 1500, kBurnsOnMs = 2000;
  constexpr float kReach = 375, kHandsUp = 20;
  int32_t& out_at = shown(t).fire_end;
  const int32_t enemy = t.mood().enemy;
  if (enemy < 0 || sh::length(t.origin() - t.seen(enemy).seen_pos) > kReach) {
    out_at = t.now() + kDiesDownMs;
    return ends(t, 0, 0);
  }
  out_at = t.now() + kBurnsOnMs;
  used_at(t) = t.now();
  if (under_way(t) > kFlameMs) return ends(t, 0, 0);
  t.ps().entity_flags |= kRtcwFlagPowerThree;
  rtcw_campaign_aim(t);
  t.drive().ideal.x += kHandsUp;  // its clip holds the hands high
}

// SPIRITS

struct Spirits {
  int32_t called_ms;  // how long they come
  bool acted;         // by a clip of its own, held as long as they do
};
constexpr int32_t kLastSpiritMs = 1000;
constexpr Spirits kZombies{6000, false}, kHelgas{8000, true};

bool spirits_begin(const RtcwThinker& t, const Spirits& of) {
  constexpr int32_t kTurnMs = 1000;
  if (!of.acted) {
    if (t.c.spirits_at > t.now() - kTurnMs) return false;
    t.c.spirits_at = t.now();
  }
  shown(t).other_entity2 = t.mood().enemy;
  shown(t).effect_times[0] = t.now();
  keeps_facing(t);
  if (of.acted) rtcw_campaign_attack_clip(t);
  return true;
}

void spirits_come(const RtcwThinker& t, const Spirits& of) {
  constexpr int32_t kHeldMs = 1000;
  gc::RtcwPlayerState& ps = t.ps();
  // another clip took over: that one plays on
  if (of.acted && rtcw_anims_clip_past(t.game.anims, ps, "attack1") != 0)
    return rtcw_campaign_fight_or_idle(t);
  const int32_t enemy = t.mood().enemy;
  const bool sees = enemy >= 0 && t.seen(enemy).direct_at == t.seen(enemy).direct_checked_at;
  if (!sees || under_way(t) > of.called_ms + kLastSpiritMs)
    return of.acted ? ends(t, 0, 0) : rtcw_campaign_fight_or_idle(t);
  if (!of.acted) t.c.spirits_at = t.now();
  used_at(t) = t.now();
  if (under_way(t) > of.called_ms) return;
  if (of.acted) ps.legs_timer = ps.torso_timer = kHeldMs;
  ps.entity_flags |= kRtcwFlagPower;
  const gc::RtcwPlayerState& at = t.game.clients[static_cast<size_t>(enemy)];
  std::copy_n(at.origin, 3, shown(t).origin2);
  shown(t).origin2[2] += static_cast<float>(at.view_height);
}

// THE LEAP

constexpr int32_t kOffTheGroundMs = 100, kInTheAirMs = 500;

bool leap_begins(const RtcwThinker& t) {
  constexpr float kFacing = 0.9F, kSpeed = 750, kUp = 300;
  rtcw_campaign_aim(t);
  sh::Vec3f way = enemy_of(t).body.origin - t.origin();
  sh::normalize(way);
  if (sh::dot(way, sh::angle_vectors(t.drive().view).forward) < kFacing) return false;
  plays(t, "legs_extra3", gc::kRtcwPartLegs);
  t.ps().legs_timer = kInTheAirMs;
  const sh::Vec3f thrown{way.x * kSpeed, way.y * kSpeed, kUp};
  std::copy_n(&thrown.x, 3, t.ps().velocity);
  return true;
}

void leaps(const RtcwThinker& t) {
  constexpr int32_t kBoltMs = 50, kBolt = 10, kLandsInMs = 200, kUpAgainMs = 800;
  constexpr float kReach = 200, kSlide = 250, kLandMs = 1386;
  gc::RtcwPlayerState& ps = t.ps();
  const int32_t enemy = t.mood().enemy;
  const bool flown = under_way(t) > kOffTheGroundMs;
  bool lands = ps.ground_entity != gc::kRtcwEntityNone;
  if (!lands && flown && enemy >= 0 && used_at(t) < t.now() - kBoltMs &&
      sh::length(enemy_of(t).body.origin - t.origin()) < kReach) {
    ps.entity_flags |= kRtcwFlagPower;
    RtcwStrike s;
    s.slot = t.slot;
    s.target = enemy;
    s.damage = kBolt;
    s.at = t.origin();
    s.cause = gc::kRtcwDeathLoperLeap;
    t.c.strikes.push_back(s);
    t.game.anims.sounds.push_back({t.slot, "loperZap"});
    used_at(t) = t.now();
  }
  if (!lands)
    lands = rtcw_campaign_carry_on(t.game, t.c, t.slot, kLandsInMs, enemy).ground !=
            gc::kRtcwEntityNone;
  if (!flown || (!lands && !own(t).landed)) {
    ps.legs_timer = kInTheAirMs;
    return;
  }
  if (!own(t).landed) plays(t, "legs_extra4", gc::kRtcwPartLegs);
  own(t).landed = true;
  if (ps.legs_timer < kUpAgainMs) return ends(t, 0, ps.torso_timer);
  if (t.bots().lib != nullptr)
    ge::gen3::bot_move(t.bots().lib->hands[t.at()], sh::angle_vectors(t.drive().view).forward,
                       static_cast<float>(ps.legs_timer) / kLandMs * kSlide);
}

// THE SHOCK

constexpr float kShockReach = 200;

// How far `at` is from the nearest side of a body's box.
float off_box(const RtcwWatchBody& b, sh::Vec3f at) {
  const auto past = [](float p, float lo, float hi) { return std::max({lo - p, p - hi, 0.0F}); };
  const sh::Vec3f low = b.body.origin + b.body.mins, high = b.body.origin + b.body.maxs;
  return sh::length(
      {past(at.x, low.x, high.x), past(at.y, low.y, high.y), past(at.z, low.z, high.z)});
}

bool shocks_enemy(const RtcwThinker& t) {
  if (t.mood().enemy < 0 || t.game.space == nullptr) return false;
  const RtcwWatchBody& e = enemy_of(t);
  if (e.health <= 0 || off_box(e, t.origin()) >= kShockReach) return false;
  const RtcwTrace clear = ge::gen3::space_trace(*t.game.space, t.game.ents.data(), t.origin(), {},
                                                {}, e.body.origin, t.slot, gc::kRtcwMaskSolid);
  return clear.fraction == 1 || clear.entity == t.mood().enemy;
}

void digs_in(const RtcwThinker& t) {
  rtcw_campaign_aim(t);
  plays(t, "legs_extra5", gc::kRtcwPartLegs);
}

void shocks(const RtcwThinker& t) {
  constexpr int32_t kChargedMs = 900, kEveryMs = 100, kSureMs = 1000, kShock = 20;
  constexpr int32_t kDownMs = 600, kCutShortMs = 400;
  const auto stays_down = [&](int32_t ms) {
    t.mood().pause_until = t.now() + ms;
    ends(t, ms, t.ps().torso_timer);
  };
  if (t.ps().legs_timer == 0) return stays_down(kDownMs);
  if (under_way(t) <= kChargedMs) return;
  t.ps().entity_flags |= kRtcwFlagPowerThree;
  if (used_at(t) >= t.now() - kEveryMs) return;
  used_at(t) = t.now();
  const bool reaches = shocks_enemy(t);
  RtcwStrike s;
  s.slot = t.slot;
  s.target = -1;
  s.damage = kShock;
  s.reach = kShockReach;
  s.at = t.origin();
  s.cause = gc::kRtcwDeathLoperGround;
  t.c.strikes.push_back(s);
  if (!reaches && t.ps().legs_timer > kCutShortMs && under_way(t) > kSureMs)
    stays_down(kCutShortMs);
}

}  // namespace

void rtcw_campaign_powers_begin(const RtcwThinker& t) {
  using C = gc::RtcwCastCharacter;
  constexpr int32_t kAfterSwingMs = 6000, kAfterSpiritsMs = 12000;
  t.ps().entity_flags &= ~(kRtcwFlagPower | kRtcwFlagPowerThree);
  if (t.c.guests[t.at()].guest != 0) return;  // its frame is the guest's
  const auto lately = [&](int32_t weapon, int32_t ms) {
    const int32_t at = t.arms().fired_at[static_cast<size_t>(weapon)];
    return at > 0 && at > t.now() - ms;
  };
  bool charges = false;
  if (t.cast.setup.character == C::kZombie) {
    charges = rtcw_cast_holds(t.ps(), gc::kRtcwWeaponMonsterAttack1);
    shown(t).frame = charges ? 1 : 0;
    if (!charges) return;
  } else if (t.cast.setup.character == C::kHelga) {
    charges = lately(gc::kRtcwWeaponMonsterAttack2, kAfterSpiritsMs) ||
              lately(gc::kRtcwWeaponMonsterAttack1, kAfterSwingMs);
  } else {
    return;
  }
  rtcw_anims_tell(t.game.anims, t.slot, gc::kRtcwCondCharging, charges ? 1 : 0);
}

bool rtcw_campaign_is_power(Move move) {
  return move == Move::kZombieFlame || move == Move::kZombieSpirit || move == Move::kHelgaSpirit ||
         move == Move::kLoperLeap || move == Move::kLoperZap;
}

bool rtcw_campaign_power_start(const RtcwThinker& t, Move move) {
  if (t.mood().enemy < 0) return false;
  switch (move) {
    case Move::kZombieFlame:
      flame_begins(t);
      break;
    case Move::kZombieSpirit:
    case Move::kHelgaSpirit:
      if (!spirits_begin(t, move == Move::kHelgaSpirit ? kHelgas : kZombies)) return false;
      break;
    case Move::kLoperLeap:
      if (!leap_begins(t)) return false;
      break;
    default:
      digs_in(t);
      break;
  }
  own(t) = {};
  own(t).move = move;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kOwnMove);
  return true;
}

void rtcw_campaign_power(const RtcwThinker& t) {
  switch (own(t).move) {
    case Move::kZombieFlame:
      return flames(t);
    case Move::kZombieSpirit:
      return spirits_come(t, kZombies);
    case Move::kHelgaSpirit:
      return spirits_come(t, kHelgas);
    case Move::kLoperLeap:
      return leaps(t);
    default:
      return shocks(t);
  }
}

}  // namespace shooters_edge::server
