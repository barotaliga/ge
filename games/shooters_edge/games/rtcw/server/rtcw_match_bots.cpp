// A multiplayer bot of Return to Castle Wolfenstein at each frame (rtcw_match_bots.hpp): whom it
// sees, where it goes, what it holds, and the command that comes of it.
//
// ge:summary Return to Castle Wolfenstein's bots each frame: seats, sight, aim, tools, the command
// ge:keywords rtcw match bots rtcw_match_bots_think bot-aim pliers dynamite held-up command
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "core/math.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/angles.hpp"
#include "gen3/bot_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bot_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;
namespace sb = ge::shooterbots;

// What a bot's skill (0 to 4) gives it.
struct Skill {
  int32_t react_ms;
  float turn;  // degrees a second
  float off;   // degrees its aim errs by, at most
};
constexpr std::array<Skill, 5> kSkills{
    {{700, 160, 7}, {500, 220, 5}, {350, 300, 3.2f}, {220, 400, 1.8f}, {130, 540, 0.9f}}};

const Skill& skill_of(const RtcwBot& b) { return kSkills[size_t(std::clamp(b.skill, 0, 4))]; }

using Turn = RtcwBotTurn;

constexpr float kLevel = 60;  // further up or down than this, a place is on another storey

// The shared parts count in seconds.
float seconds(int32_t ms) { return float(ms) / 1000; }

// On its way, or free to go, from here and now: what it was held up by no longer counts.
void sets_out(Turn& t) {
  t.bot.under_way.let_go();
  t.bot.under_way.see(seconds(t.now), 0, t.origin, -1);
  t.bot.gained_ms = t.now;
}

// The gun it fights with: the first it holds that has a round left, or the knife.
int32_t best_gun(const gc::RtcwPlayerState& ps) {
  static constexpr int32_t kBest[] = {gc::kRtcwMpWeaponVenom,    gc::kRtcwMpWeaponMp40,
                                      gc::kRtcwMpWeaponThompson, gc::kRtcwMpWeaponSten,
                                      gc::kRtcwMpWeaponMauser,   gc::kRtcwMpWeaponLuger,
                                      gc::kRtcwMpWeaponColt};
  for (const int32_t w : kBest)
    if (rtcw_bot_carries(ps, w) && rtcw_bot_loaded(ps, w)) return w;
  return gc::kRtcwMpWeaponKnife;
}

// The same with another game's weapons worn, for a body `away` units off.
constexpr float kNobodyNear = 500;
int32_t gun_for(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, float away = kNobodyNear) {
  const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
  const int32_t gun =
      worn == nullptr ? 0 : gc::rtcw_worn_best(*worn, gc::RtcwRelease::kMulti, ps, away);
  return gun != 0 ? gun : best_gun(ps);
}

// Whether it has few shots left for it.
bool runs_short(const RtcwGameRules& r, const gc::RtcwPlayerState& ps) {
  constexpr int32_t kShort = 60, kFewShots = 15;
  const int32_t gun = gun_for(r, ps);
  const int32_t rounds = gc::rtcw_worn_rounds(ps, gun, gc::RtcwRelease::kMulti);
  const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(gc::rtcw_worn(r.set.wear, r.set.release), gun);
  return arm != nullptr ? rounds < kFewShots * arm->cost : rounds < kShort;
}

// The nearest enemy it sees, and the one it already fights before any other.
void look_about(Turn& t) {
  constexpr float kFar = 2600, kClose = 220, kHalfView = 0.34f;  // the cosine of 70 degrees
  constexpr int32_t kRemembersMs = 1200;
  const sh::Vec3f ahead = sh::angle_vectors(t.bot.view).forward;
  int32_t best = -1;
  float nearest = kFar;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n) {
    if (n == t.slot || t.r.seats[size_t(n)].team == t.team || !rtcw_bot_stands(t.r, n)) continue;
    sh::Vec3f way = t.r.game.ents[size_t(n)].r.origin - t.eye;
    float away = sh::normalize(way);
    if (away > kClose && n != t.bot.enemy && sh::dot(way, ahead) < kHalfView) continue;
    if (n == t.bot.enemy) away *= 0.5f;
    if (away >= nearest || !rtcw_open_between(t.r, t.eye, n)) continue;
    nearest = away;
    best = n;
  }
  if (best >= 0) {
    if (best != t.bot.enemy) t.bot.enemy_since = t.now;
    t.bot.enemy = best;
    t.bot.enemy_seen = t.now;
  } else if (t.bot.enemy >= 0 &&
             (t.now - t.bot.enemy_seen > kRemembersMs || !rtcw_bot_stands(t.r, t.bot.enemy))) {
    t.bot.enemy = -1;
  }
}

bool fight(Turn& t) {
  if (t.bot.enemy < 0) return false;
  constexpr float kChest = 12, kKnife = 56;
  constexpr int32_t kWandersMs = 350;
  const RtcwEnt& foe = t.r.game.ents[size_t(t.bot.enemy)];
  t.weapon = gun_for(t.r, t.ps, sh::length(foe.r.origin - t.eye));
  t.looks_at = foe.r.origin + sh::Vec3f{0, 0, kChest};
  if (t.now >= t.bot.errs_ms) {
    const float off = skill_of(t.bot).off;
    const auto some = [&] {
      return float(ge::core::range(t.bots.dice, double(-off), double(off)));
    };
    t.bot.error.x = some() * 0.5f;
    t.bot.error.y = some();
    t.bot.errs_ms = t.now + kWandersMs;
  }
  const float away = sh::length(*t.looks_at - t.eye);
  const bool in_sight = t.bot.enemy_seen == t.now;
  bool in_reach = t.weapon != gc::kRtcwMpWeaponKnife || away < kKnife;
  const gc::RtcwWorn* worn = gc::rtcw_worn(t.r.set.wear, t.r.set.release);
  if (const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, t.weapon); arm != nullptr) {
    in_reach = gc::rtcw_worn_reaches(*arm, away);
    const gc::RtcwPlayerState& his = t.r.game.clients[size_t(t.bot.enemy)];
    t.looks_at = gc::rtcw_worn_aim(*arm, t.eye, *t.looks_at, rtcw_vec(his.velocity));
  }
  t.fires = in_sight && in_reach && t.now - t.bot.enemy_since >= skill_of(t.bot).react_ms;
  return true;
}

// Whether dynamite at `at` lies in the ground its goal is.
bool in_goal(const Turn& t, sh::Vec3f at) {
  constexpr sh::Vec3f kMins{-12, -12, 0}, kMaxs{12, 12, 20};
  return std::ranges::any_of(rtcw_grounds_in(t.r, at + kMins, at + kMaxs), [&](size_t i) {
    return t.r.match.grounds[i].entity == t.bot.goal.entity;
  });
}

// The dynamite of its side that lies unarmed near it, in the ground it is there for.
const RtcwMissileInAir* unarmed_near(const Turn& t) {
  constexpr float kNear = 160;
  for (const RtcwMissileInAir& m : t.r.missiles) {
    if (!m.charge->laid || !m.unarmed || m.burst_at >= 0) continue;
    const RtcwEnt& e = t.r.game.ents[size_t(m.entity)];
    if (e.s.team - kRtcwUnarmedTeam == t.team && sh::length(e.r.origin - t.origin) < kNear &&
        in_goal(t, e.r.origin))
      return &m;
  }
  return nullptr;
}

// A tool put to `at`, once near enough: true while it works there.
bool work_at(Turn& t, int32_t weapon, sh::Vec3f at, float reach) {
  if (sh::length(at - t.eye) > reach) return false;
  t.weapon = weapon;
  t.looks_at = at;
  t.exactly = true;
  t.fires = t.ps.weapon == weapon && t.ps.grenade_time_left == 0;  // one in the hand is let go
  return true;
}

// Whether the pliers reach dynamite at `lies` from where it stands, its eyes `high` above its
// middle.
bool pliers_reach(const Turn& t, sh::Vec3f lies, float high) {
  constexpr float kReach = 72;
  return sh::length(lies - t.origin - sh::Vec3f{0, 0, high}) <= kReach;
}

// The pliers put to it, from a stoop where they don't reach from a stand. It is judged by where its
// eyes would be, not where they are: a bot that stooped would else stand up again at once.
bool ply(Turn& t, sh::Vec3f lies) {
  const bool stands = pliers_reach(t, lies, t.ps.stand_view_height);
  if (!stands && !pliers_reach(t, lies, t.ps.crouch_view_height)) return false;
  constexpr float kEither = 120;  // of its eyes, on their way down
  t.ducks = !stands;
  return work_at(t, gc::kRtcwMpWeaponPliers, lies, kEither);
}

// Whether dynamite let go of with the eyes along `view` comes to lie in the ground it is there for,
// where the pliers reach it.
bool lays_well(const Turn& t, sh::Vec3f view) {
  constexpr int32_t kFallsMs = 2000;
  const gc::RtcwCharge& charge = *gc::rtcw_mp_charge(gc::kRtcwMpWeaponDynamite);
  const RtcwMissileEnd end =
      rtcw_missile_foresee(t.r.game, rtcw_match_throw(t.r, t.slot, charge, view), t.now,
                           t.now + kFallsMs, RtcwForesee::kBurst);
  return end.bursts && in_goal(t, end.at) && pliers_reach(t, end.at, t.ps.crouch_view_height);
}

// The lever it came to: looked at and used, and then left alone by all for a while.
bool pull(Turn& t) {
  constexpr float kReach = 84;
  constexpr int32_t kLooksMs = 300, kRestMs = 20000;
  const RtcwBotGoal& g = t.bot.goal;
  if (sh::length(g.middle - t.eye) > kReach) {
    t.bot.stays_ms = 0;
    return false;
  }
  t.looks_at = g.middle;
  t.exactly = true;
  if (t.bot.stays_ms == 0) t.bot.stays_ms = t.now + kLooksMs;
  if (t.now < t.bot.stays_ms) return true;
  t.uses = true;
  ++t.bot.pulled;
  std::erase_if(t.bots.pulled, [&](const RtcwBotRest& s) { return s.until_ms <= t.now; });
  t.bots.pulled.push_back({g.entity, t.now + kRestMs});
  rtcw_bot_lets_go(t.bot);
  t.bot.weighs_ms = t.now;
  return true;
}

// Its deed can't be done from the place it came to: nobody goes there for it again, or, when it is
// the only one, it leaves it for a while.
void unlearn(Turn& t) {
  const RtcwBotGoal was = t.bot.goal;
  const auto known = std::ranges::find(t.bots.known, was.entity, &RtcwBotSpots::entity);
  if (known == t.bots.known.end() || known->spots.size() < 2) {
    rtcw_bot_gives_up(t);
    return;
  }
  std::erase_if(known->spots, [&](const g3::BotPlace& s) { return s.area == was.area; });
  rtcw_bot_lets_go(t.bot);
  t.bot.weighs_ms = t.now;
}

// True once it is where its goal is.
bool there(const Turn& t) {
  constexpr float kNear = 28, kPost = 80;  // a post need not be stood on: others do
  const sh::Vec3f off = t.bot.goal.at - t.origin;
  const float near = t.bot.goal.deed == RtcwBotDeed::kGuard ? kPost : kNear;
  return ge::core::hypot(off.x, off.y) < near && std::abs(off.z) < kLevel;
}

// An engineer at the enemy's ground: dynamite laid in it, and armed.
bool blow_up(Turn& t) {
  constexpr float kAtGround = 56;
  const RtcwBotGoal& g = t.bot.goal;
  if (const RtcwMissileInAir* m = unarmed_near(t)) {
    const sh::Vec3f lies = t.r.game.ents[size_t(m->entity)].r.origin;
    if (ply(t, lies)) return true;
    constexpr float kOver = 24;
    if (ge::core::hypot(lies.x - t.origin.x, lies.y - t.origin.y) > kOver) {
      t.bot.goal.at = lies;  // a step nearer
      return false;
    }
    unlearn(t);  // it fell to where no hand reaches, through what only a body stands on
    return true;
  }
  const sh::Vec3f off = g.at - t.origin;
  if (ge::core::hypot(off.x, off.y) > kAtGround || std::abs(off.z) >= kLevel) return false;
  // At its own feet: what is laid must lie in the ground, however far off the middle of that is.
  constexpr float kFeet = 40;
  sh::Vec3f in = g.middle - t.origin;
  in = in * std::min(0.2f, kFeet / std::max(sh::length(in), 1.0f));
  if (!lays_well(t, ge::gen3::to_angles(t.origin + in - t.eye))) {
    if (!there(t)) return false;  // nearer yet
    unlearn(t);
    return true;
  }
  if (!rtcw_bot_charged(t, t.r.set.engineer_charge_ms)) return true;
  work_at(t, gc::kRtcwMpWeaponDynamite, t.origin + in, 96);
  t.fires = t.fires && lays_well(t, t.bot.view);  // not before it has turned to it
  return true;
}

// What its goal asks of its hands. True: it stands still for it.
bool use_tools(Turn& t) {
  constexpr float kSyringeReach = 64;
  const RtcwBotGoal& g = t.bot.goal;
  if (g.deed == RtcwBotDeed::kDefuse)
    return rtcw_missile_at(t.r, g.entity) != nullptr &&
           ply(t, t.r.game.ents[size_t(g.entity)].r.origin);
  if (g.deed == RtcwBotDeed::kRevive)
    return work_at(t, gc::kRtcwMpWeaponMedicSyringe,
                   t.r.game.ents[size_t(g.entity)].r.origin - sh::Vec3f{0, 0, 16}, kSyringeReach);
  if (g.deed == RtcwBotDeed::kOpen) return pull(t);
  return g.deed == RtcwBotDeed::kBlow && blow_up(t);
}

// A pack for a teammate at hand who needs it, when nothing else is on.
void hand_out(Turn& t) {
  constexpr float kNear = 160;
  constexpr int32_t kHurt = 60;
  const int32_t play_as = t.r.match.players[size_t(t.slot)].play_as;
  const bool medic = play_as == gc::kRtcwMpMedic;
  if (!medic && play_as != gc::kRtcwMpLieutenant) return;
  if (!rtcw_bot_charged(t, medic ? t.r.set.medic_charge_ms : t.r.set.lieutenant_charge_ms)) return;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n) {
    if (n == t.slot || t.r.seats[size_t(n)].team != t.team || !rtcw_bot_stands(t.r, n)) continue;
    const gc::RtcwPlayerState& mate = t.r.game.clients[size_t(n)];
    const bool needs = medic ? mate.stats[gc::kRtcwStatHealth] < kHurt : runs_short(t.r, mate);
    const sh::Vec3f at = t.r.game.ents[size_t(n)].r.origin;
    if (needs && work_at(t, medic ? gc::kRtcwMpWeaponMedkit : gc::kRtcwMpWeaponAmmo, at, kNear))
      return;
  }
}

// Something a bullet breaks stands right in front of it, a pane or a board: shot at.
void break_through(Turn& t) {
  constexpr float kAhead = 72;
  const sh::Vec3f ahead = sh::angle_vectors({0, t.bot.view.y, 0}).forward * kAhead;
  for (const sh::Vec3f from : {t.eye, t.origin}) {
    const RtcwTrace met = ge::gen3::space_trace(t.r.space, t.r.game.ents.data(), from, {}, {},
                                                from + ahead, t.slot, gc::kRtcwMaskSolid);
    const auto thing = std::ranges::find(t.r.breaks.all, met.fraction < 1 ? met.entity : -1,
                                         &RtcwBreakable::entity);
    if (thing == t.r.breaks.all.end() || thing->state != RtcwBreakState::kWhole || thing->tough ||
        thing->by != RtcwBreakBy::kAnything)
      continue;
    t.looks_at = met.end;
    t.exactly = true;
    t.fires = true;
    t.uses = false;
    return;
  }
}

// The way of the bot map it takes from here, and how long it is to its goal; none: nothing.
struct NextWay {
  int32_t area = 0, time = 0, way = 0;
};
std::optional<NextWay> next_way(const Turn& t) {
  NextWay n{.area = rtcw_cast_point_area(*t.bots.aas, t.origin)};
  const int32_t to = t.bot.goal.area;
  if (n.area == 0 || n.area == to) return {};
  if (!ge::gen3::aas_route(t.bots.lib->routes, n.area, &t.origin, to, rtcw_match_ways(t.r), n.time,
                           n.way) ||
      n.way == 0)
    return {};
  return n;
}

// Where a bot did not get to the second time all go round for a while. False: no way round.
bool go_round(const Turn& t, int32_t next) {
  if (next == t.bot.goal.area) return false;
  if (!t.bots.bad_ways.note(next, seconds(t.now))) return true;
  g3::bot_hold_area(t.bots.shut, t.bots.lib->routes, next, 1);
  if (next_way(t)) return true;
  g3::bot_hold_area(t.bots.shut, t.bots.lib->routes, next, -1);
  t.bots.bad_ways.spare(next);
  return false;
}

// The leap it just fell short of, 0: none. Such a one is a bad way like any other: it would climb
// up and leap again for ever.
int32_t missed_leap(const Turn& t) {
  sb::LeapSeen seen{.on_feet = t.ps.ground_entity != gc::kRtcwEntityNone,
                    .goal = t.bot.goal.entity};
  if (!seen.on_feet) return 0;
  if (const std::optional<NextWay> n = next_way(t)) {
    const g3::AasWay& way = t.bots.aas->ways[size_t(n->way)];
    const bool leaps = (way.kind & g3::kTravelKindMask) == int32_t(g3::Travel::jump);
    seen.place = n->area;
    seen.leap_to = leaps ? way.area : 0;
    seen.left = float(n->time) / 100;
  }
  return t.bot.leap.see(seen);
}

// Another game's map has holes for a smaller body than this one: a bot that gives up on one goal
// after the other in the same place is in such a hole, and starts again from its side's ground.
void mind_a_trap(Turn& t) {
  constexpr float kSamePlace = 64;
  constexpr int32_t kTimes = 3;
  RtcwBot& b = t.bot;
  if (!t.r.set.foreign) return;
  if (sh::length(b.trapped_at - t.origin) > kSamePlace) b.trapped = 0;
  b.trapped_at = t.origin;
  if (++b.trapped < kTimes) return;
  b.trapped = 0;
  b.despairs = true;
}

// It wants to be elsewhere: is it getting there?
void mind_the_way(Turn& t) {
  constexpr int32_t kUseMs = 400, kAsideMs = 1400, kAsideForMs = 500, kNoWayMs = 120000,
                    kDuckMs = 800;
  RtcwBot& b = t.bot;
  if (const int32_t missed = missed_leap(t); missed != 0) {
    const bool round = go_round(t, missed);
    // Nobody climbs to a gun round by a way that failed twice.
    const bool gun = b.goal.deed == RtcwBotDeed::kMan;
    if (!round || (gun && t.bots.bad_ways.barred(missed))) {
      if (gun) t.bots.vain.push_back(b.goal.entity);
      rtcw_bot_gives_up(t, kNoWayMs);
      return;
    }
  }
  const sb::HeldStep step = b.under_way.see(seconds(t.now), 0, t.origin, -1);
  if (step.what == sb::HeldDo::another_goal) {
    const auto n = step.bar_way ? next_way(t) : std::nullopt;
    if (n) go_round(t, t.bots.aas->ways[size_t(n->way)].area);
    rtcw_bot_gives_up(t, int32_t(kRtcwBotHeld.leave) * 1000);
    mind_a_trap(t);
    return;
  }
  const auto held = int32_t(std::lround(step.stood * 1000));
  b.gained_ms = t.now - held;
  if (held >= kUseMs) {
    t.uses = held / kUseMs % 2 == 1;
    if (!t.looks_at && !t.looks_along) break_through(t);
  }
  // What the older games' men walk under, these have to duck for; and nobody climbs a step with the
  // water to his waist: he swims up it.
  if (t.r.set.foreign && held >= kUseMs) {
    const int32_t in = g3::space_point_contents(t.r.space, t.r.game.ents.data(), t.origin, t.slot);
    if ((in & gc::kRtcwMaskWater) != 0)
      t.jumps = true;
    else
      t.ducks = held / kDuckMs % 2 == 1;
  }
  if (held >= kAsideMs && t.now >= b.aside_until + kAsideForMs) {
    if (const auto way = rtcw_bot_gap(t.r, t.bots, t.slot, t.origin)) {
      constexpr int32_t kSqueezesMs = 5000;
      b.gap = {.way = *way};
      b.squeezes_until = t.now + kSqueezesMs;
      return;
    }
    b.aside_until = t.now + kAsideForMs;
    b.aside = ge::core::next(t.bots.dice) < 0.5 ? -1.0f : 1.0f;
    t.jumps = true;
  }
}

// Straight to the gap it found and through it: no way of the bot map leads there.
void squeeze(Turn& t) {
  constexpr float kNear = 12;
  RtcwBot& b = t.bot;
  for (int leg = 0; leg < 2; ++leg) {
    sh::Vec3f to = (b.gap.through ? b.gap.way.far : b.gap.way.near) - t.origin;
    to.z = 0;
    if (sh::length(to) >= kNear) {
      sh::normalize(to);
      ge::gen3::bot_move(t.bots.lib->hands[size_t(t.slot)], to, ge::gen3::kBotMostSpeed);
      return;
    }
    if (b.gap.through) b.squeezes_until = 0;
    b.gap.through = true;
  }
}

void choose(Turn& t, ge::ai::Why* why) {
  constexpr int32_t kEachMs = 1000, kSpreadMs = 50;
  RtcwBot& b = t.bot;
  // In the air it stands nowhere on the bot map: what it was after will do until it lands.
  const bool in_air = t.ps.ground_entity == gc::kRtcwEntityNone;
  if (t.now < b.weighs_ms || (in_air && b.goal.deed != RtcwBotDeed::kNone)) return;
  b.weighs_ms = t.now + kEachMs + t.slot % 8 * kSpreadMs;
  const RtcwBotGoal was = b.goal;
  b.goal = rtcw_bot_wish(t.r, t.bots, t.slot, why);
  if (b.goal.deed != was.deed || b.goal.entity != was.entity) {
    sets_out(t);
    b.stays_ms = 0;
  }
}

RtcwMoveBody body_of(const Turn& t) {
  constexpr int32_t kCrouched = 30;
  RtcwMoveBody body;
  body.slot = t.slot;
  body.origin = t.origin;
  body.velocity = rtcw_vec(t.ps.velocity);
  body.view = t.bot.view;
  body.view_height = float(t.ps.view_height);
  body.think_s = float(t.now - t.bots.last_ms) / 1000;
  body.running_speed = ge::gen3::kBotMostSpeed;
  body.on_ground = t.ps.ground_entity != gc::kRtcwEntityNone;
  body.ducked = t.ps.view_height < kCrouched && float(t.ps.view_height) < t.ps.stand_view_height;
  body.fired = t.looks_at || t.looks_along;
  return body;
}

// Guarding, it stays a while where it came to; any other place is touched, and that is that.
bool arrived(Turn& t) {
  constexpr int32_t kLeastMs = 4000, kMostMs = 11000;
  RtcwBot& b = t.bot;
  sets_out(t);
  if (b.goal.deed == RtcwBotDeed::kClear) {
    rtcw_bot_clears(t);
    return true;
  }
  if (b.goal.deed == RtcwBotDeed::kLeave) return true;
  if (b.goal.deed == RtcwBotDeed::kRoam) {  // on to the next, without a stop
    ++b.reached;
    rtcw_bot_lets_go(b);
    b.weighs_ms = t.now;
    return false;
  }
  if (b.goal.deed != RtcwBotDeed::kGuard) return false;
  if (b.stays_ms == 0) {
    b.stays_ms = t.now + ge::core::int_in(t.bots.dice, kLeastMs, kMostMs);
    ++b.reached;
  } else if (t.now >= b.stays_ms) {
    b.stays_ms = 0;
    rtcw_bot_lets_go(b);
    b.weighs_ms = t.now;
  }
  return true;
}

gc::RtcwCommand command_of(Turn& t, sh::Vec3f ideal) {
  ge::gen3::BotHands& hands = t.bots.lib->hands[size_t(t.slot)];
  RtcwBot& b = t.bot;
  RtcwTurnOf turn{.yaw_speed = skill_of(b).turn, .combat = true};
  turn.think_s = float(t.now - t.bots.last_ms) / 1000;
  rtcw_cast_turn_view(b.view, ideal, turn);
  if (b.aside_until > t.now) {
    const sh::Vec3f aside = sh::angle_vectors({0, b.view.y - b.aside * 90, 0}).forward;
    ge::gen3::bot_move(hands, aside, ge::gen3::kBotMostSpeed);
  }
  if (t.jumps) ge::gen3::bot_act(hands, ge::gen3::botact::kJump);
  if (t.ducks) ge::gen3::bot_act(hands, ge::gen3::botact::kCrouch);
  if (t.fires) hands.actions |= ge::gen3::botact::kAttack;
  hands.view = b.view;
  hands.weapon = t.weapon != 0 ? t.weapon : gun_for(t.r, t.ps);
  RtcwHandsOf of;
  of.now = t.now;
  of.view = b.view;
  of.ideal = ideal;
  std::ranges::copy(t.ps.delta_angles, std::begin(of.delta_angles));
  of.state = gc::RtcwCastState::kCombat;
  of.can_crouch = true;
  of.on_ground = t.ps.ground_entity != gc::kRtcwEntityNone;
  of.has_enemy = t.looks_at || t.looks_along;
  of.zooming = t.zooms;
  of.trigger_free_at = t.now - 1;
  of.reload = t.reloads;
  gc::RtcwCommand cmd = rtcw_cast_command(hands, of);
  if (t.uses) cmd.buttons |= gc::kRtcwButtonActivate;
  ge::gen3::bot_hands_reset(hands);
  return cmd;
}

// The fallen: up to wait for a wave once nobody has come to help.
gc::RtcwCommand lie(const Turn& t) {
  constexpr int32_t kHopesMs = 6000;
  gc::RtcwCommand cmd;
  cmd.server_time = t.now;
  const int32_t fell = t.r.match.players[size_t(t.slot)].fell_at;
  if (t.now - fell > kHopesMs) cmd.up_move = 127;
  return cmd;
}

// With nowhere to go it tries its feet: it may stand on what the bot map has no ways from, a rim or
// a crate. The way it faces.
float wander(Turn& t) {
  constexpr int32_t kWaitMs = 1500, kEachMs = 900, kWalksMs = 600;
  RtcwBot& b = t.bot;
  if (t.now - b.gained_ms < kWaitMs || t.now < b.aside_until + kEachMs - kWalksMs) return b.view.y;
  b.aside_until = t.now + kWalksMs;
  b.aside = ge::core::next(t.bots.dice) < 0.5 ? -1.0f : 1.0f;
  t.jumps = true;
  return float(ge::core::int_in(t.bots.dice, 0, 359));
}

gc::RtcwCommand think(Turn& t, ge::ai::Why* why) {
  constexpr int32_t kLowClip = 8;
  RtcwBot& b = t.bot;
  look_about(t);
  choose(t, why);
  rtcw_bot_minds_blasts(t);
  // One of these at a time has its hands: a strike called, a gun held, a tool, a throw, a fight.
  const bool working = rtcw_bot_calls(t) || rtcw_bot_mans(t) || use_tools(t);
  if (!working && !rtcw_bot_throws(t) && !fight(t)) {
    hand_out(t);
    const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(best_gun(t.ps));
    t.reloads = gc::rtcw_worn(t.r.set.wear, t.r.set.release) == nullptr && row.clip_most > 0 &&
                t.ps.ammo_clip[row.clip_of] < kLowClip && t.ps.ammo[row.ammo_of] > 0;
  }
  sh::Vec3f ideal = b.view;
  const bool stays = working || b.goal.deed == RtcwBotDeed::kNone || (there(t) && arrived(t));
  if (working) sets_out(t);
  if (!working && b.goal.deed == RtcwBotDeed::kNone) {
    ideal.y = wander(t);
  } else if (!stays && b.squeezes_until > t.now) {
    squeeze(t);
  } else if (!stays) {
    rtcw_cast_think_begins(b.think);
    const RtcwMoveOut out =
        rtcw_cast_move_to(*t.bots.lib, b.think, b.move, body_of(t),
                          {.at = b.goal.at, .area = b.goal.area, .ways = rtcw_match_ways(t.r)});
    if (out.view_set) ideal = out.ideal;
    mind_the_way(t);
  } else if (!working && b.goal.deed == RtcwBotDeed::kGuard) {
    // It looks about it, a new way each second and a half.
    constexpr int32_t kLooksMs = 1500;
    ideal = {0, float((t.now / kLooksMs * 137 + t.slot * 59) % 360), 0};
  }
  if (t.looks_along) {
    ideal = *t.looks_along;
  } else if (t.looks_at) {
    ideal = ge::gen3::to_angles(*t.looks_at - t.eye);
    if (!t.exactly) ideal = ideal + b.error;
  }
  return command_of(t, ideal);
}

}  // namespace

bool rtcw_bot_carries(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ((uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32)) & 1U) != 0;
}

bool rtcw_bot_loaded(const gc::RtcwPlayerState& ps, int32_t weapon) {
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(weapon);
  return ps.ammo_clip[row.clip_of] > 0 || ps.ammo[row.ammo_of] > 0;
}

bool rtcw_bot_stands(const RtcwGameRules& r, int32_t slot) {
  return rtcw_is_body(r, slot) && r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0 &&
         !rtcw_match_in_limbo(r, slot);
}

bool rtcw_bot_charged(const Turn& t, int32_t takes_ms) {
  return t.now - t.ps.class_weapon_time >= takes_ms;
}

void rtcw_bot_lets_go(RtcwBot& b) {
  b.goal = {};
  b.goals.let_go();
}

void rtcw_bot_gives_up(Turn& t, int32_t for_ms) {
  RtcwBot& b = t.bot;
  b.goals.leave_goal(b.goal.entity, seconds(t.now + for_ms));
  ++b.gave_up;
  rtcw_bot_lets_go(b);
  b.weighs_ms = t.now;
  sets_out(t);
}

int32_t rtcw_bot_reacts_ms(const RtcwBot& b) { return skill_of(b).react_ms; }

void rtcw_match_bots_level(RtcwMatchBots& bots, std::unique_ptr<ge::gen3::Aas> aas) {
  if (bots.lib) rtcw_bot_shut_end(bots);
  bots.lib.reset();
  bots.shut = {};
  bots.aas = std::move(aas);
  if (bots.aas) {
    bots.lib =
        std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*bots.aas, rtcw_bot_settings()));
    rtcw_bot_shut_begin(bots);
  }
  rtcw_match_bots_again(bots);
}

void rtcw_match_bots_again(RtcwMatchBots& bots) {
  bots.known.clear();
  if (bots.lib) rtcw_bot_shut_end(bots);
  bots.targets.clear();
  bots.pulled.clear();
  bots.vain.clear();
  bots.walls_found = false;
  bots.walls_ms = 0;
  bots.last_ms = 0;
  bots.held.clear();
  for (RtcwBot& b : bots.all) {
    RtcwBot fresh;
    fresh.in = b.in;
    fresh.side = b.side;
    fresh.play_as = b.play_as;
    fresh.gun = b.gun;
    fresh.skill = b.skill;
    b = std::move(fresh);
  }
}

bool rtcw_match_bot_joins(RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          const RtcwBotJoin& how) {
  if (slot < 0 || size_t(slot) >= r.seats.size() ||
      r.seats[size_t(slot)].state != RtcwSeatState::kEmpty)
    return false;
  if (!rtcw_rules_connect(r, slot, "\\name\\" + how.name + "\\cg_autoactivate\\1\\bot\\1", true)
           .empty())
    return false;
  RtcwBot& b = bots.all[size_t(slot)];
  b = {};
  b.in = true;
  b.side = how.side;
  b.play_as = how.play_as;
  b.gun = how.gun;
  b.skill = how.skill;
  r.match.players[size_t(slot)].at_home = true;
  rtcw_rules_begin(r, slot);
  const std::string play_as = std::to_string(b.play_as), gun = std::to_string(b.gun);
  rtcw_rules_typed(r, slot,
                   {"team", b.side.empty() ? "auto" : b.side, play_as, gun, "0", "0", "0"});
  return true;
}

void rtcw_match_bots_rejoin(RtcwGameRules& r, RtcwMatchBots& bots) {
  rtcw_match_bots_again(bots);
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    if (!bots.all[size_t(slot)].in) continue;
    bots.all[size_t(slot)].in =
        rtcw_rules_connect(r, slot, r.seats[size_t(slot)].info, false).empty();
    if (bots.all[size_t(slot)].in) rtcw_rules_begin(r, slot);
  }
}

void rtcw_match_bots_think(RtcwGameRules& r, RtcwMatchBots& bots, std::vector<RtcwBotCommand>& out,
                           ge::ai::Why* why) {
  const int32_t now = r.game.level_time;
  if (now > bots.last_ms && now - bots.last_ms < bots.think_ms && !bots.held.empty()) {
    for (RtcwBotCommand& c : bots.held) {
      if (!bots.all[size_t(c.slot)].in) continue;
      c.command.server_time = now;
      out.push_back(c);
    }
    return;
  }
  bots.held.clear();
  if (bots.lib) {
    ge::gen3::bot_start_frame(*bots.lib, float(now) / 1000);
    if (!std::exchange(bots.walls_found, true)) rtcw_bot_walls_find(r, bots);
    if (now >= bots.walls_ms) {
      constexpr int32_t kEachMs = 500;
      rtcw_bot_walls_mind(r, bots);
      for (const int32_t area : bots.bad_ways.due(seconds(now)))
        g3::bot_hold_area(bots.shut, bots.lib->routes, area, -1);
      bots.walls_ms = now + kEachMs;
    }
    g3::bot_held_again(bots.shut, bots.lib->routes);
  }
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    if (!bots.all[size_t(slot)].in || r.seats[size_t(slot)].state != RtcwSeatState::kPlaying)
      continue;
    Turn t{r, bots, slot};
    gc::RtcwCommand cmd;
    if (t.ps.move_type == gc::kRtcwMoveDead) {
      cmd = lie(t);
      t.bot.enemy = -1;
      rtcw_bot_lets_go(t.bot);
      t.bot.weighs_ms = 0;
    } else if (!bots.lib || !rtcw_bot_stands(r, slot) || t.ps.move_type != gc::kRtcwMoveNormal) {
      cmd.server_time = now;
      t.bot.view = rtcw_vec(t.ps.view_angles);
      t.bot.weighs_ms = 0;
    } else {
      cmd = think(t, why ? why->follow(slot, now / 50) : nullptr);
    }
    out.push_back({slot, cmd});
    if (bots.think_ms > 0) bots.held.push_back(out.back());
    if (std::exchange(t.bot.despairs, false)) rtcw_rules_typed(r, slot, {"kill"});
  }
  bots.last_ms = now;
}

}  // namespace shooters_edge::server
