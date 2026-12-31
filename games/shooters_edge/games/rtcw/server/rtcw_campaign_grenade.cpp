// Single player characters and grenades (rtcw_campaign_grenade.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters and grenades: flush out, judge, kick back
// ge:keywords rtcw cast grenade-flush grenade-kick throw-back lob throw campaign-frame
// ge:skill shooter
// ge:test tests/rtcw_campaign_grenade_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_grenade.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "gen3/angles.hpp"
#include "gen3/space.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_danger.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;
constexpr std::array<int32_t, 2> kGrenades{gc::kRtcwWeaponGrenadeLauncher,
                                           gc::kRtcwWeaponGrenadePineapple};

RtcwToss& toss_of(const RtcwThinker& t) { return t.c.tosses[t.at()]; }
RtcwHold& hold_of(const RtcwThinker& t) { return t.c.holds[t.at()]; }
const RtcwWatchBody& body_of(const RtcwThinker& t, int32_t slot) {
  return t.ear.bodies[static_cast<size_t>(slot)];
}
float away(const RtcwThinker& t, sh::Vec3f at) { return sh::length(at - t.origin()); }
sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// Someone living of its side, or it itself, too near where the blast would be.
bool harms(const RtcwThinker& t, sh::Vec3f at, float blast) {
  constexpr float kOwnRoom = 1.5F;
  if (away(t, at) < blast * kOwnRoom) return true;
  const int32_t side = body_of(t, t.slot).team;
  return std::ranges::any_of(t.ear.bodies, [&](const RtcwWatchBody& b) {
    const int32_t n = b.body.number;
    return b.in_use && b.health > 0 && n != t.slot &&
           rtcw_cast_same_side(side, b.team, (t.seen(n).marks & kRtcwSeenEnemy) != 0) &&
           sh::length(b.body.origin - at) < blast;
  });
}

// The grenade in its bag, 0 for none. `rested_ms` since it last threw one of its kind (-1: any).
int32_t grenade_in_bag(const RtcwThinker& t, int32_t rested_ms) {
  for (const int32_t w : kGrenades) {
    if (rtcw_cast_holds(t.ps(), w) && rtcw_cast_arms_loaded(t.ps(), w) &&
        (rested_ms < 0 || t.arms().fired_at[static_cast<size_t>(w)] < t.now() - rested_ms))
      return w;
  }
  return 0;
}

bool in_script(const RtcwThinker& t) {
  return t.cast.script >= 0 &&
         t.c.scripts[static_cast<size_t>(t.cast.script)].script.status.run.event >= 0;
}

// Stands as it is, its view kept, `ms` more.
void stand_still(const RtcwThinker& t, int32_t ms) {
  t.think().view_locked = true;
  t.think().lock = t.drive().view;
  hold_of(t).still_until = std::max(hold_of(t).still_until, t.now() + ms);
}

// The grenade is in its hand: held on to until it stands, then thrown.
void throw_it(const RtcwThinker& t) {
  constexpr int32_t kStandMs = 1200, kRestMs = 2000;
  RtcwToss& toss = toss_of(t);
  if (sh::length(vec(t.ps().velocity)) != 0) return stand_still(t, kStandMs);
  if (t.arms().fired_at[static_cast<size_t>(toss.throws)] >= t.think().changed_at) {
    toss.throws = 0;
    toss.flushed_at = t.now() + kRestMs + ge::core::int_in(t.c.rng, 0, kRestMs - 1);
    return rtcw_campaign_fight_or_idle(t);
  }
  const bool good =
      t.arms().weapon == toss.throws &&
      rtcw_campaign_judge_throw(t, toss.throws, t.seen(t.mood().enemy).seen_pos).end ==
          RtcwThrowEnd::kHits;
  if (!good) {
    toss.throws = 0;
    hold_of(t).still_until = 0;
    rtcw_campaign_choose(t, false);
    return rtcw_campaign_fight_or_idle(t);
  }
  t.think().view_locked = true;
  t.think().lock = t.drive().view;
  t.fight().attacks = true;
}

// What ends it before a throw: true when it does something else now.
bool gives_up(const RtcwThinker& t) {
  constexpr int32_t kMostMs = 4000;
  constexpr float kThere = 16;
  RtcwMood& m = t.mood();
  const bool late = toss_of(t).flushed_at < t.now() - kMostMs;
  if (late) toss_of(t).flushed_at = t.now();
  if (late || m.enemy < 0 || t.arms().by_script || in_script(t)) {
    rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);
    return true;
  }
  if (rtcw_campaign_can_hit(t, m.enemy) && t.c.blocks[t.at()].aside_until < t.now()) {
    rtcw_campaign_battle_start(t);
    return true;
  }
  const RtcwSeen& seen = t.seen(m.enemy);
  if (seen.seen_at == 0 || away(t, seen.direct_pos) < kThere) {
    t.drive().ideal = ge::gen3::to_angles(body_of(t, m.enemy).body.origin - seen.seen_pos);
    rtcw_campaign_fight_or_idle(t);
    return true;
  }
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out == RtcwLookOut::kQuery) return true;
  if (look.out == RtcwLookOut::kInspect) return rtcw_campaign_look_into(t, look);
  if (look.out != RtcwLookOut::kEnemies) return false;
  const int32_t other = rtcw_campaign_better_enemy(t, look);
  if (other < 0) return false;
  m.enemy = other;
  rtcw_campaign_battle_start(t);
  return true;
}

// Towards where its enemy was: false when there is no way.
bool closes_in(const RtcwThinker& t) {
  constexpr float kNear = 128;
  const int32_t enemy = t.mood().enemy;
  const RtcwSeen& seen = t.seen(enemy);
  if (seen.missed_at <= seen.direct_at && away(t, seen.seen_pos) <= kNear) return true;
  RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr) return true;
  return (!rtcw_campaign_led(t) &&
          rtcw_campaign_run_at(t.game, t.c, t.slot,
                               rtcw_campaign_hands_of(t.game, t.c, t.cast, t.slot), enemy,
                               w.lib->hands[t.at()])) ||
         rtcw_campaign_move_to(t, seen.seen_pos, enemy);
}

// Its eyes on its way, its pitch on the throw.
void look_to_throw(const RtcwThinker& t) {
  const float yaw = t.drive().ideal.y;
  rtcw_campaign_aim(t);
  if (!rtcw_campaign_aware(t, t.mood().enemy, true)) t.drive().ideal.y = yaw;
}

float some_of(const RtcwThinker& t, float most) {
  return most * static_cast<float>(ge::core::next(t.c.rng));
}

// --- a grenade kicked back ---

struct Lying {
  int32_t entity = -1;
  const RtcwEnt* e = nullptr;
  int32_t bursts = 0;  // ms

  sh::Vec3f at() const { return e->r.origin; }
  sh::Vec3f speed() const { return vec(e->s.pos.delta); }
};
// What it runs from when that is a grenade in the level.
Lying grenade_feared(const RtcwThinker& t) {
  const RtcwDanger& d = t.c.dangers[t.at()];
  if (d.entity < kRtcwWatchSlots) return {};
  const RtcwEnt& e = t.game.ents[static_cast<size_t>(d.entity)];
  if (!e.r.linked || !rtcw_cast_grenade(e.s.weapon)) return {};
  return {d.entity, &e, d.until};
}

sh::Vec3f body_mins(const RtcwThinker& t) { return vec(t.ps().mins); }
sh::Vec3f body_maxs(const RtcwThinker& t) { return vec(t.ps().maxs); }

RtcwTrace body_to(const RtcwThinker& t, sh::Vec3f from, sh::Vec3f to) {
  return ge::gen3::space_trace(*t.game.space, t.game.ents.data(), from, body_mins(t), body_maxs(t),
                               to, t.slot, gc::kRtcwMaskSolid);
}

enum class Landing : uint8_t { kFound, kNoRoom, kNeverLands };
struct Lands {
  Landing how = Landing::kNeverLands;
  sh::Vec3f at;           // where it stands to meet it
  bool on_floor = false;  // there is one under it
};
// Where the grenade first lands, its body stood there: `lift` above it, let down `drop`.
Lands landing_of(const RtcwThinker& t, const Lying& g, float lift, float drop) {
  const RtcwMissileEnd end = rtcw_missile_foresee(t.game, rtcw_missile_flight(*g.e), t.now(),
                                                  g.bursts, RtcwForesee::kFirstHit);
  if (!end.bursts) return {};
  const sh::Vec3f top = end.at + sh::Vec3f{0, 0, lift - body_mins(t).z};
  const RtcwTrace down = body_to(t, top, top - sh::Vec3f{0, 0, drop});
  if (down.start_solid) return {Landing::kNoRoom, top, false};
  return {Landing::kFound, down.end, down.fraction < 1};
}

// It can be where the grenade lands in time, with nothing in between.
bool gets_there(const RtcwThinker& t, const Lying& g) {
  constexpr float kLift = 12, kDrop = 90, kPerMs = 0.0004F, kThere = 8;
  constexpr int32_t kSpareMs = 2000;
  const Lands l = landing_of(t, g, kLift, kDrop);
  if (l.how != Landing::kFound || !l.on_floor) return false;
  const float reach =
      t.attribute(A::kRunningSpeed) * kPerMs * static_cast<float>(g.bursts - t.now() - kSpareMs);
  if (away(t, l.at) >= reach || sh::length(body_to(t, t.origin(), l.at).end - l.at) >= kThere)
    return false;
  rtcw_campaign_take_place(t, l.at);
  return true;
}

bool friends_with(const RtcwThinker& t, int32_t owner) {
  if (owner < 0 || owner >= kRtcwWatchSlots) return false;
  return owner == t.slot || rtcw_cast_same_side(body_of(t, t.slot).team, body_of(t, owner).team,
                                                (t.seen(owner).marks & kRtcwSeenEnemy) != 0);
}

// It lies near, on the way it goes anyway.
bool on_its_way(const RtcwThinker& t, const Lying& g) {
  constexpr float kNear = 128, kSlow = 10;
  return sh::length(g.speed()) < kSlow && away(t, g.at()) < kNear &&
         sh::dot(g.at() - t.origin(), vec(t.ps().velocity)) > 0;
}

// Off it with its hands empty: nobody tries again for a while.
void leave_it(const RtcwThinker& t) {
  t.c.kicked_at = t.now();
  rtcw_campaign_fight_or_idle(t);
}

bool in_reach(const RtcwThinker& t, const Lying& g) {
  constexpr float kReach = 48, kSlow = 50, kRise = 20;
  return g.speed().z < kRise && away(t, g.at()) < kReach && g.at().z < t.origin().z &&
         sh::length(g.speed()) < kSlow;
}

// The kick itself, a frame after it has drawn its foot back.
void kick_away(const RtcwThinker& t, const Lying& g) {
  constexpr float kUp = 0.4F, kSpeed = 400, kPerUnit = 1.5F, kMostSpeed = 650;
  constexpr int32_t kAgoMs = 50, kFootBackMs = 800;
  RtcwToss& toss = toss_of(t);
  RtcwEnt& e = t.game.ents[static_cast<size_t>(g.entity)];
  if (!toss.foot_back) {
    toss.foot_back = true;
    rtcw_campaign_aim(t);
    rtcw_anims_event(t.game.anims, t.ps(), gc::kRtcwEventKickGrenade, false, true);
    e.s.pos.delta[0] = e.s.pos.delta[1] = 0;
    e.s.pos.delta[2] = std::min(e.s.pos.delta[2], 0.0F);
    return;
  }
  if (t.ps().legs_timer >= kFootBackMs) return;
  toss.kicked = true;
  sh::Vec3f way = sh::angle_vectors(t.drive().view).forward;
  way.z = kUp;
  float speed = kSpeed;
  if (const int32_t enemy = t.mood().enemy; enemy >= 0)
    speed = std::min(kPerUnit * sh::length(body_of(t, enemy).body.origin - g.at()), kMostSpeed);
  way = way * (speed / sh::length(way));
  const float base[3]{g.at().x, g.at().y, g.at().z}, goes[3]{way.x, way.y, way.z};
  e.r.owner = t.slot;  // it passes through whoever kicked it
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = t.now() - kAgoMs;
  for (size_t i = 0; i < 3; ++i) {
    e.s.pos.base[i] = base[i];
    e.s.pos.delta[i] = static_cast<float>(static_cast<int32_t>(goes[i]));
  }
}

// Whether it shoots on its way; `ends`: its think is over.
struct Shoots {
  bool now = false, ends = false;
};
Shoots shoots_on_its_way(const RtcwThinker& t) {
  if (!rtcw_cast_arms_loaded(t.ps(), t.arms().weapon)) return {};
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out == RtcwLookOut::kQuery) return {.ends = true};
  if (look.out == RtcwLookOut::kInspect) return {.ends = rtcw_campaign_look_into(t, look)};
  return {.now = rtcw_campaign_takes_shot(t, look)};
}

// It runs into the enemy it shoots at.
bool runs_into_enemy(const RtcwThinker& t) {
  constexpr float kNear = 64, kMoves = 20;
  const sh::Vec3f to = body_of(t, t.mood().enemy).body.origin - t.origin();
  const sh::Vec3f v = vec(t.ps().velocity);
  return sh::length(to) < kNear && sh::length(v) > kMoves && sh::dot(to, v) > 0;
}

}  // namespace

RtcwThrowJudged rtcw_campaign_judge_throw(const RtcwThinker& t, int32_t weapon, sh::Vec3f target) {
  const RtcwThrower who{t.origin(), vec(t.ps().view_angles), static_cast<float>(t.ps().view_height),
                        t.slot};
  const int32_t fuse = weapon == gc::kRtcwWeaponDynamite ? kRtcwDynamiteFuseMs : kRtcwGrenadeFuseMs;
  const RtcwMissileEnd end =
      rtcw_missile_foresee(t.game, rtcw_grenade_throw(t.game, who, weapon, t.now()), t.now(),
                           t.now() + fuse, RtcwForesee::kBurst);
  if (!end.bursts) return {RtcwThrowEnd::kShort, target};
  const float blast = rtcw_grenade_blast(weapon);
  RtcwThrowJudged out{RtcwThrowEnd::kShort, end.at};
  if (sh::length(end.at - target) < blast &&
      rtcw_campaign_sees_from(t, {gc::kRtcwEntityNone, end.at}, {t.mood().enemy, target}))
    out.end = harms(t, end.at, blast) ? RtcwThrowEnd::kHarms : RtcwThrowEnd::kHits;
  else if (away(t, end.at) > away(t, target))
    out.end = RtcwThrowEnd::kPastIt;
  return out;
}

bool rtcw_campaign_throw_safe(const RtcwThinker& t, int32_t weapon, int32_t enemy) {
  const RtcwThrowEnd end = rtcw_campaign_judge_throw(t, weapon, body_of(t, enemy).body.origin).end;
  return end == RtcwThrowEnd::kHits || end == RtcwThrowEnd::kShort;
}

bool rtcw_campaign_flushes(const RtcwThinker& t, RtcwFlushFrom from) {
  struct When {
    int32_t level_rest_ms;       // since anyone's
    int32_t own_rest_ms;         // since its own flush
    int32_t least_ms, skill_ms;  // since its last throw, longer with the game's skill
    float farthest;
  };
  static constexpr std::array<When, 3> kWhen{
      {{5000, 3000, 1000, 1000, 1400}, {7000, 0, 0, 3000, 1200}, {7000, 3000, 0, 3000, 2000}}};
  constexpr float kNearest = 100, kHardest = 3;
  constexpr int32_t kCoverMs = 500;
  const When& w = kWhen[static_cast<size_t>(from)];
  RtcwToss& toss = toss_of(t);
  if (t.mind().state < gc::RtcwCastState::kCombat || in_script(t) || t.arms().by_script)
    return false;
  if (const int32_t last = t.c.flushed_at; last <= t.now() && last >= t.now() - w.level_rest_ms)
    return false;
  if (w.own_rest_ms > 0 && toss.flushed_at >= t.now() - w.own_rest_ms) return false;
  const float skill = static_cast<float>(t.game.skill) / kHardest;
  const auto rest = w.least_ms + static_cast<int32_t>(skill * static_cast<float>(w.skill_ms));
  if (grenade_in_bag(t, rest) == 0) return false;
  const RtcwSeen& seen = t.seen(t.mood().enemy);
  const float far = away(t, from == RtcwFlushFrom::kChase ? seen.seen_pos : seen.direct_pos);
  if (far <= kNearest || far >= w.farthest) return false;
  if (from == RtcwFlushFrom::kLosing && !rtcw_campaign_chases(t)) return false;

  t.c.flushed_at = toss.flushed_at = t.now();
  toss.throws = 0;
  if (int32_t& cover = t.fight().cover_at; cover > t.now() + 2 * kCoverMs)
    cover = t.now() + kCoverMs + ge::core::int_in(t.c.rng, 0, kCoverMs - 1);
  rtcw_campaign_turn_to(t, RtcwCastFunc::kFlush);
  return true;
}

bool rtcw_campaign_throwing(const RtcwThinker& t) {
  return t.think().func == RtcwCastFunc::kFlush && toss_of(t).throws != 0;
}

void rtcw_campaign_flush(const RtcwThinker& t) {
  constexpr int32_t kAimsMs = 200, kStandMs = 1200, kAgainMs = 3000;
  constexpr float kNearer = 100, kLower = 15, kHigher = 10;
  const int32_t grenade = grenade_in_bag(t, -1);
  if (grenade == 0) {
    toss_of(t).throws = 0;
    return rtcw_campaign_fight_or_idle(t);
  }
  if (toss_of(t).throws != 0) return throw_it(t);
  if (gives_up(t)) return;
  if (!closes_in(t)) return rtcw_campaign_go_idle(t.game, t.c, t.cast, t.slot, true);

  const int32_t enemy = t.mood().enemy;
  const auto [end, at] = rtcw_campaign_judge_throw(t, grenade, t.seen(enemy).seen_pos);
  look_to_throw(t);
  if (end == RtcwThrowEnd::kHarms) {
    toss_of(t).flushed_at = t.now() + kAgainMs;
    return rtcw_campaign_fight_or_idle(t);
  }
  const bool near = away(t, at) > kNearer + sh::length(at - body_of(t, enemy).body.origin);
  if ((end == RtcwThrowEnd::kHits || (end == RtcwThrowEnd::kShort && near)) &&
      t.think().changed_at < t.now() - kAimsMs) {
    toss_of(t).throws = t.arms().weapon = grenade;
    return stand_still(t, kStandMs);
  }
  if (end == RtcwThrowEnd::kPastIt) t.drive().ideal.x += some_of(t, kLower);
  if (end == RtcwThrowEnd::kShort) t.drive().ideal.x -= some_of(t, kHigher);
}

bool rtcw_campaign_catches(const RtcwThinker& t) {
  constexpr int32_t kLeastMs = 1500, kRestMs = 3000;
  const Lying g = grenade_feared(t);
  if (g.e == nullptr || t.game.space == nullptr || g.bursts - t.now() <= kLeastMs ||
      (t.c.kicked_at != 0 && t.c.kicked_at >= t.now() - kRestMs) ||
      !t.marked(gc::kRtcwCastCatchesGrenades) || t.game.ents[t.at()].s.fire_end >= t.now())
    return false;
  for (const RtcwToss& other : t.c.tosses) {
    if (other.grenade == g.entity && other.bursts >= t.now()) return false;
  }
  if ((friends_with(t, g.e->r.owner) || !gets_there(t, g)) && !on_its_way(t, g)) return false;
  RtcwToss& toss = toss_of(t);
  toss.grenade = g.entity;
  toss.bursts = g.bursts;
  toss.foot_back = toss.kicked = false;
  t.c.kicked_at = t.now();
  rtcw_campaign_turn_to(t, RtcwCastFunc::kKick);
  return true;
}

void rtcw_campaign_kick(const RtcwThinker& t) {
  constexpr float kMsPerUnit = 2, kLift = 8, kDrop = 80, kOffFloor = 16, kThere = 12;
  constexpr int32_t kAfterMs = 1000;
  RtcwToss& toss = toss_of(t);
  if (toss.kicked) {
    if (t.ps().legs_timer == 0) rtcw_campaign_fight_or_idle(t);
    return;
  }
  const Lying g = grenade_feared(t);
  if (g.e == nullptr || g.entity != toss.grenade || g.bursts < t.now())
    return rtcw_campaign_fight_or_idle(t);
  if (t.now() > g.bursts - static_cast<int32_t>(kMsPerUnit * away(t, g.at()))) {
    t.c.kicked_at = t.now();
    rtcw_campaign_find_cover(t, g.entity, t.c.dangers[t.at()].at);
    t.fight().cover_at = g.bursts + kAfterMs;
    t.fight().crouch_until = 0;
    return rtcw_campaign_turn_to(t, RtcwCastFunc::kAvoidDanger);
  }
  t.fight().crouch_until = 0;
  if (in_reach(t, g)) return kick_away(t, g);
  toss.foot_back = false;

  const Lands l = landing_of(t, g, kLift, kDrop);
  if (l.how == Landing::kNoRoom) return leave_it(t);
  rtcw_campaign_take_place(t,
                           l.how == Landing::kFound ? l.at : g.at() + sh::Vec3f{0, 0, kOffFloor});
  const Shoots shoots = shoots_on_its_way(t);
  if (shoots.ends) return;
  if (const float left = away(t, t.cover().place); left > kThere) {
    if (!rtcw_campaign_move_to(t, t.cover().place, -1)) {
      ge::gen3::bot_reset_avoid_ways(t.c.moves[t.at()].ms);
      return leave_it(t);
    }
    if (t.c.moves[t.at()].blocked) return leave_it(t);
    rtcw_campaign_slow_for(t, left, 0);
  }
  if (shoots.now) {
    rtcw_campaign_attack(t);
    if (runs_into_enemy(t)) leave_it(t);
    return;
  }
  sh::Vec3f to = g.at() - t.origin();
  to.z = 0;
  t.drive().ideal = ge::gen3::to_angles(to);
}

}  // namespace shooters_edge::server
