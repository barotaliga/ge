// The tester's thinking: whom he fights, what he wants, his way and what bars it,
// and the keys all that comes to (rtcw_tester.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester: his plan for a level, his fighting and his keys
// ge:keywords rtcw tester playthrough plan fight door breakable give-up command
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_hints.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_step.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr int32_t kWatchMs = 1000;   // of a scene before he cuts it
constexpr int32_t kSceneMs = 30000;  // a scene whose length is not known
constexpr float kAhead = 56, kDetour = 400;
constexpr float kFarDetour = 2400;  // for what heals
constexpr int32_t kHurt = 80, kBadlyHurt = 75, kDying = 40;
constexpr int32_t kGiveUpMs = 30'000;
constexpr float kFromElsewhere = 400;
constexpr float kTurn = 500;        // degrees a second
constexpr float kStillWithin = 24;  // about one place
constexpr float kPassed = 12, kPassedExact = 5, kPassedHigh = 30, kOnTop = 8, kStrayed = 72,
                kTooHigh = 44, kElsewhere = 48, kFellAside = 14;
constexpr float kClearOfCharge = 220, kSureOfCharge = 450,
                kOnCharge = 0.999f;  // units from what will blow up
constexpr int32_t kAskAgainMs = 500, kMostLost = 5;
constexpr int32_t kStillMs = 2000, kStillJumpMs = 400, kStillSideMs = 900, kSideMs = 600;
constexpr size_t kUpAfter = 2, kSeesGap = 5;
constexpr float kSidestep = 48;
constexpr float kBodyHalf = 18, kBodyTall = 48, kBodyLow = 24;
constexpr int32_t kStillsMs = 1200, kHoldsMs = 15'000;
constexpr size_t kSeesHurt = 8;                        // points of his way
constexpr size_t kFarRound = 80, kFarRoundHurt = 250;  // points of a way
constexpr int32_t kWantsMs = 8000, kWantsHurtMs = 20'000;
constexpr int32_t kHuntMs = 10'000, kSeeMs = 3000, kTryMs = 4000, kShutOffMs = 2000,
                  kKeepsMs = 2000, kSetGoingMs = 10'000;  // what a switch set going takes its time
constexpr float kDoorNear = 160, kHandReach = 80, kOnTheSpot = 12, kAimed = 4;
constexpr float kDash = 300;  // as far as he runs under fire
constexpr int32_t kUnbarredMs = 800;
constexpr int32_t kPeekMs = 1500;    // hit, he stays out of sight that long at the least
constexpr int32_t kBreathMs = 4000;  // under water, before he looks for air
constexpr float kSwimsOver = 40;     // a place so far below him in water he has come to
constexpr float kByBrink = 0.6f;     // of his speed, beside a deep fall
constexpr float kStepBack = -0.3f, kSwing = 80;
constexpr float kHopSpeed = 150, kTouching = 0.1f;
constexpr float kBrake = 0.25f, kSwerve = 0.3f, kCareful = 48, kStep = 18;
constexpr float kLookUp = -60, kRungAside = 8, kHangs = 4, kRises = 40,
                kOffHigh = 24;         // on a ladder
constexpr float kStepSeconds = 0.05f;  // from one command to the next
constexpr float kLeapSpeed = 200, kLeapEdge = -6, kLeapFar = 160;
constexpr float kLeapAside = 8, kLeapDrift = 40, kLeapBack = 56, kLeapThere = 12, kHalf = 0.5f,
                kLeapDeep = 64;
constexpr int32_t kPlaceMs = 150;  // from one place of a way to the next, with what holds him up
constexpr int32_t kBackMs = 1500, kChargeMs = 20'000, kDudMs = 120'000, kQuarryMs = 60'000;
constexpr float kStandoff = 700, kTooFar = 1100;  // past the first he shoots crouched and still
constexpr int32_t kHoldMs = 4000, kScopeMs = 9000, kGoneMs = 3000;
constexpr int32_t kInVainMs = 5000, kSparesMs = 60000;
constexpr int32_t kWatchesMs = 30'000;  // where he last saw the one he lies in wait for
constexpr int32_t kBrawlTimes = 3;      // as long at one that runs at him, before he lets it be
constexpr int32_t kCutAgainMs = 1000;
constexpr float kFirmly = 4;     // units from the middle of a place he jumps on from
constexpr float kRightOn = -12;  // a box so wide his own meets only with his middle at its own
constexpr float kPastRungs = 2;  // out from where he hangs on a ladder
constexpr float kOnLip = 1.5f, kHangsHigh = 120, kExact = 6, kExactBrake = 0.04f, kLetDown = 0.4f,
                kFaces = 5;  // down a ladder
constexpr float kInWait = 48, kShotAt = 2000;
constexpr int8_t kFull = 127;
constexpr int32_t kHands =
    gc::kRtcwSolid | gc::kRtcwBody | gc::kRtcwCorpse | gc::kRtcwTrigger;  // what the use key meets

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
float half_turn(float degrees) { return std::remainder(degrees, 360.0f); }
bool client(int32_t entity) { return entity >= 0 && entity < kRtcwGameClients; }

bool has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (ps.weapons[weapon / 32] & (1 << (weapon % 32))) != 0;
}

// Where the thing under `at` comes to him, though it lies on a shelf or behind a rail: his middle
// less than 40 units from it, to a side or in height.
RtcwTesterAim in_reach(sh::Vec3f at) {
  constexpr sh::Vec3f kLow{20, 18, 2}, kHigh{20, 18, -6};
  return {at - kLow, at + kHigh};
}

struct Eyes {
  RtcwGameRules& r;
  int32_t slot;
  sh::Vec3f eye;
  RtcwTrace to(sh::Vec3f at) const {
    return ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, at, slot,
                                 gc::kRtcwSolid | gc::kRtcwBody);
  }
};

// Whether the client in slot `i` is one of the enemy, up and about.
bool is_foe(const RtcwGameRules& r, int32_t i) {
  const int32_t cast = r.campaign.cast_in[size_t(i)];
  if (cast < 0 || !r.game.ents[size_t(i)].r.linked) return false;
  const int32_t team = r.campaign.casts[size_t(cast)].setup.team;
  return team != int32_t(gc::RtcwCastTeam::kAllies) &&
         team != int32_t(gc::RtcwCastTeam::kNeutral) &&
         r.game.clients[size_t(i)].stats[gc::kRtcwStatHealth] > 0;
}

bool gave_up(const RtcwTester& t, int32_t entity) {
  return std::ranges::find(t.given_up, entity, &RtcwTesterGivenUp::entity) != t.given_up.end();
}

// A place that unlocks a door for whoever comes to it.
bool is_unlocking(const RtcwGameRules& r, const RtcwSpEntity& e) {
  if (e.class_name != "trigger_once" || e.target.empty()) return false;
  const auto lock = [&](const RtcwSpEntity& o) {
    return o.number >= 0 && o.class_name == "target_lock" && o.target_name == e.target;
  };
  return std::ranges::any_of(r.game.sp, lock);
}

// The nearest switch he can press by hand and has not tried lately; -1 for none. A button with a
// name is what an unseen area before it presses.
int32_t untried(const Eyes& eyes, const RtcwTester& t) {
  int32_t best = -1;
  float least = std::numeric_limits<float>::max();
  for (const RtcwSpEntity& e : eyes.r.game.sp) {
    if (e.number < 0 || e.target.empty() || !e.target_name.empty()) continue;
    if (!rtcw_is_switch(e) && !is_unlocking(eyes.r, e)) continue;
    // One his plan has had him press may undo what it did.
    const auto gone_by = t.plan.first(std::min(t.step, t.plan.size()));
    if (std::ranges::any_of(gone_by, [&](const RtcwTesterStep& s) {
          return s.goal == Goal::kUse && rtcw_step_names(s, e);
        }))
      continue;
    const RtcwShared& box = eyes.r.game.ents[size_t(e.number)].r;
    const float away = sh::length((box.absmin + box.absmax) * 0.5f - eyes.eye);
    if (!box.linked || away >= least || gave_up(t, e.number)) continue;
    least = away;
    best = e.number;
  }
  return best;
}

// The nearest of the enemy he has not given up getting at, wherever they are; -1 for none.
// The one he set out after stays the one: two as near may lie opposite ways.
int32_t prey(const Eyes& eyes, const RtcwTester& t) {
  if (t.quarry >= 0 && is_foe(eyes.r, t.quarry) && !gave_up(t, t.quarry)) return t.quarry;
  int32_t best = -1;
  float least = std::numeric_limits<float>::max();
  for (int32_t i = 1; i < kRtcwGameClients; ++i) {
    const float away = sh::length(eyes.r.game.ents[size_t(i)].r.origin - eyes.eye);
    if (away >= least || !is_foe(eyes.r, i) || gave_up(t, i)) continue;
    least = away;
    best = i;
  }
  return best;
}

bool heals(const RtcwGameRules& r, int32_t entity) {
  const auto it = std::ranges::find(r.items.all, entity, &RtcwItemOut::entity);
  return it != r.items.all.end() &&
         gc::rtcw_sp_items()[size_t(it->item)].kind == gc::kRtcwItemHealth;
}

// Something lying about that he can use and has not given up on: its entity and where it is, or -1.
// What he sees near by comes first; badly hurt, he remembers what heals further off too.
int32_t worth_having(const Eyes& eyes, const RtcwTester& t, const gc::RtcwPlayerState& ps,
                     sh::Vec3f& at) {
  const int32_t health = ps.stats[gc::kRtcwStatHealth];
  const bool spent = rtcw_tester_spent(ps);
  float least = std::numeric_limits<float>::max();
  int32_t best = -1;
  for (const RtcwItemOut& i : eyes.r.items.all) {
    if (!i.there || gave_up(t, i.entity)) continue;
    const gc::RtcwSpItem& row = gc::rtcw_sp_items()[size_t(i.item)];
    const RtcwEnt& lies = eyes.r.game.ents[size_t(i.entity)];
    const bool mends = row.kind == gc::kRtcwItemHealth && health < kHurt &&
                       lies.s.density != gc::kRtcwItemSpent;  // no emptied plate
    const bool rounds = (row.kind == gc::kRtcwItemWeapon || row.kind == gc::kRtcwItemAmmo) &&
                        rtcw_tester_short_of(ps, row.tag);
    const bool wants = mends || rounds || (row.kind == gc::kRtcwItemWeapon && !has(ps, row.tag)) ||
                       (row.kind == gc::kRtcwItemArmor && ps.stats[gc::kRtcwStatArmor] < 60);
    if (!wants) continue;
    const sh::Vec3f place = lies.r.origin;
    const bool under_way = i.entity == t.wants;  // he does not waver between two
    const float away = under_way ? 0 : sh::length(place - eyes.eye);
    const bool near =
        under_way || (away < kDetour && eyes.to(place + sh::Vec3f{0, 0, 8}).fraction == 1);
    const bool far = ((mends && health < kBadlyHurt) || (rounds && spent)) && away < kFarDetour;
    if (away >= least || !(near || far)) continue;
    least = away;
    best = i.entity;
    at = place + sh::Vec3f{0, 0, 16};
  }
  return best;
}

// The view turned towards `want` by at most a frame's turn.
void turn(sh::Vec3f& view, sh::Vec3f want, float most) {
  view.x += std::clamp(half_turn(want.x - view.x), -most, most);
  view.y += std::clamp(half_turn(want.y - view.y), -most, most);
  view.x = std::clamp(half_turn(view.x), -85.0f, 85.0f);
  view.y = half_turn(view.y);
  view.z = 0;
}

// What of `v`, on the flat, does not go along `dir`.
sh::Vec3f across(sh::Vec3f v, sh::Vec3f dir) {
  v.z = dir.z = 0;
  if (sh::normalize(dir) == 0) return {};
  return v - dir * sh::dot(v, dir);
}

// Whether the point of his way he goes to is the edge he lets himself down a ladder from.
bool to_ladder_down(const RtcwTester& t) {
  return t.way_at + 1 < t.way.size() && t.way[t.way_at + 1].gait == RtcwGait::kDescend;
}

// Whether his way is up or down a ladder just now. In the air he then hangs on it, and sees it
// through whatever else he would rather do.
bool on_ladder(const RtcwTester& t) {
  if (t.way_at >= t.way.size()) return false;
  const RtcwGait gait = t.way[t.way_at].gait;
  return gait == RtcwGait::kClimb || gait == RtcwGait::kDescend;
}

// The next point of his way to `aim`, the way found anew when he has none, strayed off it, or
// goes elsewhere. False when there is none.
bool follow(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps, int32_t slot,
            const RtcwTesterAim& aim, RtcwWayPoint& next) {
  const sh::Vec3f here = vec(ps.origin);
  const auto flat = [&](sh::Vec3f at) { return sh::length({at.x - here.x, at.y - here.y, 0}); };
  // A point is behind him once he is on it, or nearer to the next than it is.
  // One who swims is a little over it.
  const bool swims = rtcw_way_swims(r, here);
  const auto passed = [&](size_t i) {
    const sh::Vec3f at = t.way[i].at;
    if (swims && at.z < here.z && here.z - at.z < kSwimsOver) return flat(at) < kPassed;
    const bool lip = to_ladder_down(t);  // pushed off it he may hang under it already
    const float high = t.way[i].gait == RtcwGait::kJump ? kOnTop : lip ? kHangsHigh : kPassedHigh;
    if (std::fabs(at.z - here.z) >= (lip ? kHangsHigh : kPassedHigh) || at.z - here.z > high)
      return false;
    // Onto something he has jumped when he stands on it.
    if (t.way[i].gait == RtcwGait::kJump && ps.ground_entity == gc::kRtcwEntityNone) return false;
    // From one jump to the next he stands well on it, not on its brink.
    if (i + 1 < t.way.size() && t.way[i].gait == RtcwGait::kJump &&
        t.way[i + 1].gait == RtcwGait::kJump)
      return flat(at) < kFirmly;
    // Carried on past where he came down he does not go back to it.
    if (i + 1 < t.way.size() && t.way[i].gait == RtcwGait::kJump) {
      const sh::Vec3f on = t.way[i + 1].at - at, off = here - at;
      const float along = sh::dot({off.x, off.y, 0}, {on.x, on.y, 0});
      const float wide = std::fabs(off.x * on.y - off.y * on.x);
      if (along > 0 && wide < kPassed * sh::length({on.x, on.y, 0})) return true;
    }
    if (flat(at) < (lip ? kOnLip : t.way[i].exact ? kPassedExact : kPassed)) return true;
    if (t.way[i].exact || i + 1 >= t.way.size() || t.way[i].gait != RtcwGait::kWalk ||
        t.way[i + 1].gait != RtcwGait::kWalk)
      return false;
    const sh::Vec3f on = t.way[i + 1].at;
    return flat(at) < kPassed * 2 && flat(on) < sh::length({on.x - at.x, on.y - at.y, 0});
  };
  while (t.way_at < t.way.size() && passed(t.way_at)) ++t.way_at;
  // Over a gap, however far past the place he aimed for.
  if (t.way_at > 0 && t.way_at < t.way.size() && t.way[t.way_at].gait == RtcwGait::kLeap &&
      ps.ground_entity != gc::kRtcwEntityNone) {
    const sh::Vec3f edge = t.way[t.way_at - 1].at, over = t.way[t.way_at].at - edge;
    const bool across = sh::dot(here - edge, over) > sh::dot(over, over) - kPassed * kPassed;
    if (across && std::fabs(here.z - t.way[t.way_at].at.z) < kPassedHigh) ++t.way_at;
  }
  // Before a gap he goes for the run he takes at it, not for the last places on this side.
  for (size_t i = t.way_at + 1; i < std::min(t.way.size(), t.way_at + kSeesGap); ++i)
    if (t.way[i].gait == RtcwGait::kLeap && std::fabs(t.way[i - 1].at.z - here.z) < kPassed)
      t.way_at = i;
  const bool elsewhere = sh::length((aim.lo + aim.hi - t.way_lo - t.way_hi) * 0.5f) > kElsewhere;
  bool strayed = false;
  if (t.way_at < t.way.size()) {
    const RtcwWayPoint& on = t.way[t.way_at];
    const bool below = on.gait != RtcwGait::kClimb && on.gait != RtcwGait::kSwim &&
                       on.at.z - here.z > kTooHigh && ps.ground_entity != gc::kRtcwEntityNone;
    const bool leaps = on.gait == RtcwGait::kLeap;
    // Down from a deep edge he goes on from where he landed.
    const bool landed = leaps && t.way_at > 0 && ps.ground_entity != gc::kRtcwEntityNone &&
                        t.way[t.way_at - 1].at.z - here.z > kLeapDeep;
    // Off a ladder and back at its foot, but to the side of it or past it.
    const bool fell = on.gait == RtcwGait::kClimb && t.way_at > 0 && on.at.z - here.z > kTooHigh &&
                      (ps.ground_entity != gc::kRtcwEntityNone || swims) &&
                      flat(t.way[t.way_at - 1].at) > kFellAside;
    // Past the rungs of one he let himself down by, onto some ledge on the way.
    const bool missed = on.gait == RtcwGait::kDescend && t.way_at > 0 &&
                        ps.ground_entity != gc::kRtcwEntityNone &&
                        t.way[t.way_at - 1].at.z - here.z > kTooHigh &&
                        here.z - on.at.z > kTooHigh;
    strayed = below || fell || landed || missed || flat(on.at) > kStrayed + (leaps ? kLeapFar : 0);
  }
  if (elsewhere || strayed || t.way_at >= t.way.size()) {
    if (ps.ground_entity == gc::kRtcwEntityNone && (!elsewhere || on_ladder(t)) && !t.way.empty()) {
      next = t.way.back();
      if (t.way_at < t.way.size()) next = t.way[t.way_at];
      return true;
    }
    if (t.way.empty() && !elsewhere && r.game.level_time < t.ask_again_at) return false;
    t.way = rtcw_way_find(r, t.ways, slot, aim.lo, aim.hi, aim.trigger, aim.handled);
    t.way_at = t.way.size() > 1 ? 1 : 0;
    t.way_lo = aim.lo;
    t.way_hi = aim.hi;
    // Looking everywhere is long work: each time in a row he finds none, he waits twice as long.
    t.lost_running = t.way.empty() ? std::min(t.lost_running + 1, kMostLost) : 0;
    t.ask_again_at = r.game.level_time + (kAskAgainMs << t.lost_running);
    if (t.way.empty()) {
      ++t.lost;
      return false;
    }
  }
  next = t.way[t.way_at];
  return true;
}

// What stands in his way to `next`, that is no body and no part of the map; -1 for nothing. A way
// up a ladder is barred by what is over it, and one that goes down by what he stands on, when
// nothing is before him.
int32_t bar(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot, sh::Vec3f dir,
            const RtcwWayPoint& next, sh::Vec3f& at) {
  const sh::Vec3f from = vec(ps.origin), lift{0, 0, 18};
  sh::Vec3f top = vec(ps.maxs);
  if ((ps.move_flags & gc::kRtcwFlagDucked) != 0) top.z = std::min(top.z, ps.crouch_max_z);
  const auto met = [&](sh::Vec3f to) {
    const RtcwTrace ahead =
        ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), from, vec(ps.mins) + lift, top,
                                      to, slot, gc::kRtcwMaskPlayerSolid);
    const bool none =
        ahead.fraction == 1 || ahead.entity >= gc::kRtcwEntityWorld || client(ahead.entity);
    if (none) return -1;
    // One that stands open is only in his way when he runs into it: the way leads round.
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, ahead.entity);
    const bool round = door != nullptr && rtcw_stands_open(r, *door) && ahead.fraction > kTouching;
    return round ? -1 : ahead.entity;
  };
  const bool up = next.gait == RtcwGait::kClimb, down = next.at.z < from.z - kPassedHigh;
  const bool under = down && sh::length({next.at.x - from.x, next.at.y - from.y, 0}) < kPassed;
  int32_t what = up || under ? -1 : met(from + dir * kAhead);
  const bool level = what >= 0;
  if (up) what = met(from + sh::Vec3f{0, 0, kAhead});
  if (down && what < 0) what = met(from - sh::Vec3f{0, 0, kAhead});
  if (what < 0) return -1;
  const RtcwShared& box = r.game.ents[size_t(what)].r;
  at = (box.absmin + box.absmax) * 0.5f;
  if (level) at.z = std::clamp(from.z + float(ps.view_height), box.absmin.z + 4, box.absmax.z - 4);
  return what;
}

// The way into the face of a ladder he hangs on; no way at all when there is none.
sh::Vec3f ladder_held(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot) {
  constexpr std::array<sh::Vec3f, 4> kWays = {{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}}};
  const sh::Vec3f here = vec(ps.origin);
  for (const sh::Vec3f way : kWays) {
    const RtcwTrace face =
        ge::gen3::space_trace(r.space, r.game.ents.data(), here, vec(ps.mins), vec(ps.maxs),
                              here + way * kHangs, slot, gc::kRtcwMaskPlayerSolid);
    if (face.fraction < 1 && (face.surface_flags & gc::kRtcwSurfLadder) != 0) return way;
  }
  return {};
}

// Whether a place on his way just before him hurts now or did a moment ago (a blade that swings
// through it, a press that comes down on it), and he is not in it yet: he waits till it is still.
bool holds_back(const RtcwGameRules& r, RtcwTester& t, sh::Vec3f here) {
  const int32_t now = r.game.level_time;
  for (const RtcwSwitch& s : r.switches.all) {
    if (!s.on || r.game.sp[size_t(s.entity)].spawn != kRtcwSpawnTriggerHurt) continue;
    const auto known = std::ranges::find(t.hurts, s.entity, &RtcwTesterHurts::entity);
    if (known == t.hurts.end())
      t.hurts.push_back({s.entity, now});
    else
      known->at = now;
  }
  const auto within = [&](sh::Vec3f at, int32_t entity) {
    const RtcwShared& box = r.game.ents[size_t(entity)].r;
    return at.x + kBodyHalf > box.absmin.x && at.x - kBodyHalf < box.absmax.x &&
           at.y + kBodyHalf > box.absmin.y && at.y - kBodyHalf < box.absmax.y &&
           at.z + kBodyTall > box.absmin.z && at.z - kBodyLow < box.absmax.z;
  };
  bool holds = false;
  for (const RtcwTesterHurts& h : t.hurts) {
    if (now - h.at > kStillsMs) continue;
    if (within(here, h.entity)) return false;
    for (size_t i = t.way_at; i < std::min(t.way_at + kSeesHurt, t.way.size()); ++i)
      holds |= within(t.way[i].at, h.entity);
  }
  if (!holds) t.held_since = -1;
  if (holds && t.held_since < 0) t.held_since = now;
  return holds && now - t.held_since < kHoldsMs;  // one that never stops he runs through
}

// Whether his way goes low here: he gets up again only a little way past it, and is down already in
// a hop onto a low place.
bool stoops(const RtcwTester& t, bool in_air) {
  const size_t from = t.way_at > kUpAfter ? t.way_at - kUpAfter : 0;
  const bool hops = in_air && t.way_at < t.way.size() && t.way[t.way_at].gait == RtcwGait::kJump;
  const size_t to = std::min(t.way_at + (hops ? 2 : 1), t.way.size());
  for (size_t i = from; i < to; ++i)
    if (t.way[i].gait == RtcwGait::kCrouch) return true;
  return false;
}

// Whether his next step still has the floor under it that he stands on, as he moves now. His foot
// is round, so the floor lets go of him before he is past its edge; off a low sill he flies as
// well.
bool footed(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot) {
  constexpr float kSill = 4;
  const auto floor = [&](sh::Vec3f at, float deep) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), at, vec(ps.mins),
                                         vec(ps.maxs), at - sh::Vec3f{0, 0, deep}, slot,
                                         gc::kRtcwMaskPlayerSolid);
  };
  const sh::Vec3f here = vec(ps.origin), step = vec(ps.velocity) * kStepSeconds;
  const RtcwTrace on = floor(here, kSill);
  if (on.fraction == 1 || on.normal.z <= 0) return false;
  const float falls = (on.normal.x * step.x + on.normal.y * step.y) / on.normal.z;
  return floor({here.x + step.x, here.y + step.y, here.z}, std::max(falls, 0.0f) + kSill).fraction <
         1;
}

// Up onto something, `dir` the way he then moves: he slows first, or he is carried past it, but
// what lies further off he goes at with a little speed. True when he jumps now; a key still held
// from the last jump gives no other.
bool springs(const RtcwGameRules& r, int32_t slot, sh::Vec3f to, sh::Vec3f& dir) {
  constexpr float kSlow = 60, kBesideIt = 20, kSpeedPerUnit = 6, kStepOn = 6, kSinks = 2;
  constexpr int32_t kAgainMs = 550;  // so long he stands before he can jump once more
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.ground_entity == gc::kRtcwEntityNone) return false;
  sh::Vec3f moves = vec(ps.velocity), on = to - vec(ps.origin);
  moves.z = on.z = 0;
  const float speed = std::max(sh::normalize(on) - kBesideIt, 0.0f) * kSpeedPerUnit;
  const float along = sh::dot(moves, on);
  if (sh::length(moves - on * std::min(along, speed)) > kSlow) {
    dir = moves * -1;
    sh::normalize(dir);
    return false;
  }
  if (r.game.level_time - r.seats[size_t(slot)].keep.jump_time < kAgainMs) {
    dir = moves * (-1 / kSlow);
    return false;
  }
  // Where the floor falls away before it he jumps from as high as he stands.
  const sh::Vec3f stepped = vec(ps.origin) + on * kStepOn;
  const float floor = ge::gen3::space_trace_capsule(
                          r.space, r.game.ents.data(), stepped, vec(ps.mins), vec(ps.maxs),
                          stepped - sh::Vec3f{0, 0, kStepOn}, slot, gc::kRtcwMaskPlayerSolid)
                          .end.z;
  const bool sinks = floor < ps.origin[2] - kSinks;
  if (along < speed && !sinks && footed(r, ps, slot)) {
    dir = on;
    return false;
  }
  return (ps.move_flags & gc::kRtcwFlagJumpHeld) == 0;
}

// Whether a step along `dir`, or on the way he already moves, takes him over a fall that hurts.
bool deep_ahead(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot, sh::Vec3f dir,
                const RtcwWayPoint* next) {
  constexpr float kStepOn = 30, kTooDeep = 230;
  if (ps.ground_entity == gc::kRtcwEntityNone || sh::length(dir) == 0) return false;
  sh::normalize(dir);
  const sh::Vec3f from = vec(ps.origin) + sh::Vec3f{0, 0, kStep}, mins{-6, -6, -24}, maxs{6, 6, 24};
  const auto sweep = [&](sh::Vec3f a, sh::Vec3f b) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), a, mins, maxs, b, slot,
                                         gc::kRtcwMaskPlayerSolid);
  };
  // On a narrow way no further than where it turns.
  sh::Vec3f to = next != nullptr ? next->at - vec(ps.origin) : sh::Vec3f{};
  to.z = 0;
  const float turns = sh::normalize(to);
  const float ahead = sh::dot(to, dir) > 0.9f ? std::min(turns, kStepOn) : kStepOn;
  const RtcwTrace on = sweep(from, from + dir * ahead);
  return on.fraction == 1 && sweep(on.end, on.end - sh::Vec3f{0, 0, kTooDeep}).fraction == 1;
}

// Over the gap before him to `next`, `dir` the way he then moves: back for a run unless he already
// has one straight at it, then on in a line and off the edge. True when he jumps now.
bool leaps(const RtcwGameRules& r, RtcwTester& t, int32_t slot, const RtcwWayPoint& next,
           sh::Vec3f& dir) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (ps.ground_entity == gc::kRtcwEntityNone) return false;
  const sh::Vec3f edge = t.way[t.way_at > 0 ? t.way_at - 1 : 0].at, moves = vec(ps.velocity);
  sh::Vec3f over = next.at - edge;
  over.z = 0;
  sh::normalize(over);
  const sh::Vec3f side{over.y, -over.x, 0}, off = vec(ps.origin) - edge;
  const float past = sh::dot(off, over), aside = sh::dot(off, side), drift = sh::dot(moves, side);
  const bool lined = std::fabs(aside) < kLeapAside && std::fabs(drift) < kLeapDrift;
  if (t.backs_since < 0) t.backs_since = now;
  // Far down he is in the air for long enough to get there without a run.
  if (edge.z - next.at.z > kLeapDeep) {
    // Carried aside he stops himself first: pushing on he would only slip off it.
    const bool there = sh::length({off.x, off.y, 0}) < kLeapThere;
    const bool steady = std::fabs(drift) < kLeapDrift;
    dir = there ? (steady ? over : moves * -1.0f) : off * -1.0f;
    dir.z = 0;
    sh::normalize(dir);
    return there && steady;
  }
  if (!t.runs) {
    dir = over * (-kLeapBack - past) - side * aside - moves * kBrake * kBrake;
    t.runs = lined && (past < kLeapThere - kLeapBack || sh::dot(moves, over) > kLeapSpeed);
    t.runs |= now - t.backs_since > kBackMs;
    dir.z = 0;
    sh::normalize(dir);
  }
  if (!t.runs) return false;
  dir = over - side * std::clamp((aside + drift * kBrake) / kLeapAside, -kHalf, kHalf);
  sh::normalize(dir);
  return past > kLeapEdge || (sh::dot(moves, over) > 0 && !footed(r, ps, slot));
}

// With no way on, something that blows a wall down may make one: he goes where he can shoot it
// from.
void seek_charge(const RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const int32_t now = r.game.level_time;
  if (t.charge >= 0) {
    sh::Vec3f at;
    if (rtcw_tester_charge(r, slot, at, -1, t.charge) == t.charge) {
      if (now < t.charge_until) return;
      // His fire does not bring it down, or he did not get to where he can shoot it from.
      if (t.shot_charge) t.dud = t.charge;
      if (t.shot_charge) t.dud_until = now + kDudMs;
      t.charge_until = now + kChargeMs;
    }
    t.charge = -1;
    t.way.clear();
    t.ask_again_at = now;
    t.lost_running = 0;
    return;
  }
  if (t.lost_running == 0 || now < t.charge_until) return;
  t.charge = rtcw_tester_charge(r, slot, t.charge_at, now < t.dud_until ? t.dud : -1);
  if (t.charge < 0) return;
  t.charge_until = now + kChargeMs;
  t.shot_charge = false;
  // From near by, where few of his rounds stray; from wherever he sees it when there is no nearer.
  for (const float most : {kSureOfCharge, std::numeric_limits<float>::max()}) {
    t.way = rtcw_way_sight(r, t.ways, slot, t.charge_at, t.charge, kClearOfCharge, most);
    if (!t.way.empty()) break;
  }
  t.way_at = 0;
  if (t.way.empty()) {
    t.charge = -1;
    return;
  }
  t.charge_until += int32_t(t.way.size()) * kPlaceMs;  // it may be a long way off
  t.charge_from = t.way.back().at;
  t.way_lo = t.way_hi = t.charge_from;
}

void move_keys(gc::RtcwCommand& cmd, sh::Vec3f view, sh::Vec3f dir) {
  const sh::ViewAxes axes = sh::angle_vectors({0, view.y, 0});
  cmd.forward_move = int8_t(std::lround(sh::dot(dir, axes.forward) * kFull));
  cmd.right_move = int8_t(std::lround(sh::dot(dir, axes.right) * kFull));
}

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan(std::string_view map) {
  for (const auto plan : {rtcw_tester_plan_1_3, rtcw_tester_plan_4_5, rtcw_tester_plan_6_7})
    if (const auto steps = plan(map); !steps.empty()) return steps;
  return {};
}

void rtcw_tester_hears(RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  for (const RtcwClientText& sent : std::exchange(r.out, {})) {
    if (sent.text.starts_with("startCam ")) {
      const std::string_view told = std::string_view(sent.text).substr(9);
      const std::string_view name = told.substr(0, told.find(' '));
      const int32_t ms = t.scene_ms ? t.scene_ms(name) : kSceneMs;
      t.scene_ends_at = r.game.level_time + ms;
      rtcw_rules_typed(r, slot, {"startCamera"});
    }
    if (sent.text == "stopCam") rtcw_rules_typed(r, slot, {"stopCamera"});
  }
  // Not at once: what a scene sets up in its first moments is done by the time a hand cuts it. He
  // keeps asking: a level may let a scene's start be seen before it lets go.
  if (!rtcw_watches(r)) t.watched_since = r.game.level_time;
  if (r.game.level_time - t.watched_since <= kWatchMs) {
    t.cut_again = 0;
  } else if (r.game.level_time >= t.cut_again) {
    rtcw_rules_typed(r, slot, {"cameraInterrupt"});
    t.cut_again = r.game.level_time + kCutAgainMs;
  }
  // One that no hand can cut runs to its end.
  if (rtcw_watches(r) && r.game.level_time >= t.scene_ends_at)
    rtcw_rules_typed(r, slot, {"stopCamera"});
}

gc::RtcwCommand rtcw_tester_think(RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  gc::RtcwCommand cmd;
  cmd.server_time = now;
  cmd.weapon = uint8_t(ps.weapon);
  if (r.campaign.gathering || rtcw_watches(r) || now < t.waits_until ||
      ps.stats[gc::kRtcwStatHealth] <= 0) {
    t.view = vec(ps.view_angles);
    t.stood_since = t.step_since = now;
    return cmd;
  }
  rtcw_check_plan(r, t);
  const Eyes eyes{r, slot, vec(ps.origin) + sh::Vec3f{0, 0, float(ps.view_height)}};
  RtcwTesterAim to;
  int32_t goal = -1;
  const bool through = !rtcw_step_under_way(r, t, ps, to, goal);
  if (t.plan.empty() || (through && goal < 0)) return cmd;
  // Through his plan, he goes on into what it ended with until the level lets him go.
  const RtcwTesterStep& step = t.plan[std::min(t.step, t.plan.size() - 1)];
  const bool rides = step.goal == Goal::kRide;
  const bool waits = step.goal == Goal::kSnipe && sh::length(vec(ps.origin) - step.at) < kInWait;
  const RtcwTesterManner manner = waits ? RtcwTesterManner::kWaits : t.manner;
  // On a ladder he has eyes and hands for nothing else.
  const bool hangs = ps.ground_entity == gc::kRtcwEntityNone && on_ladder(t);
  const int32_t heeds =
      rtcw_step_after_one(step) && (waits || step.goal == Goal::kKill) ? goal : -1;
  if (ps.stats[gc::kRtcwStatHealth] < t.health) t.hit_at = now;
  if (now > t.spares_until || t.hit_at == now) t.spares = -1;
  t.health = ps.stats[gc::kRtcwStatHealth];
  const RtcwTesterFoe foe =
      hangs ? RtcwTesterFoe{} : rtcw_tester_foe(r, slot, t.enemy, manner, heeds, t.spares);
  const int32_t left =
      foe.slot < 0 ? 0 : r.game.clients[size_t(foe.slot)].stats[gc::kRtcwStatHealth];
  // One who only slips out of sight for a moment is the one he fought before.
  if (foe.slot >= 0) {
    const bool anew = foe.slot != t.fought || now - t.seen_at > kGoneMs;
    if (anew || left < t.enemy_left) t.hurt_him_at = now;
    t.fought = foe.slot;
    t.seen_at = now;
    t.enemy_left = left;
  }
  // One his fire does nothing to, and who does nothing to him, he lets be for a while.
  if (foe.slot >= 0 && now - t.hurt_him_at > kInVainMs && !(waits && foe.slot == heeds)) {
    t.spares = foe.slot;
    t.spares_until = now + kSparesMs;
  }
  t.enemy = foe.slot;
  if (t.enemy >= 0) t.quiet_since = now;
  // One far off, or that his fire does nothing to, does not hold him up.
  // Through a scope he takes his time, and sees further; on his way it is of no use to him.
  const int32_t far_gun = rtcw_tester_gun(ps, foe.away, manner, foe.stands, true, foe.brawls);
  const bool scopes = rtcw_tester_scoped(far_gun);
  const int32_t holds_for = scopes ? kScopeMs : foe.brawls ? kHoldMs * kBrawlTimes : kHoldMs;
  const bool haste = manner == RtcwTesterManner::kInHaste;
  const bool goes_on =
      !waits && (haste || (!scopes && foe.away > kTooFar) || now - t.hurt_him_at > holds_for);
  // The gun in his hands stays there while he reloads, and while one he fought may show again.
  const bool keeps = rtcw_tester_reloads(ps) || now - t.quiet_since < kKeepsMs;
  const bool settles = !(goes_on && scopes);
  const int32_t gun = foe.slot < 0 && keeps
                          ? ps.weapon
                          : rtcw_tester_gun(ps, foe.away, manner, foe.stands, settles, foe.brawls);
  const bool knife = gun == gc::kRtcwWeaponKnife;
  cmd.weapon = uint8_t(gun);
  // From elsewhere the way to it may be short.
  std::erase_if(t.given_up, [&](const RtcwTesterGivenUp& g) {
    if (!g.tried && sh::length(vec(ps.origin) - g.from) > kFromElsewhere) return true;
    return now - g.at > kGiveUpMs;
  });
  // Near his end he runs for what heals him: under their eyes only when it is near.
  sh::Vec3f thing;
  const bool dying = ps.stats[gc::kRtcwStatHealth] < kDying && !hangs && !waits;
  const int32_t saves = dying ? worth_having(eyes, t, ps, thing) : -1;
  const bool runs = saves >= 0 && heals(r, saves) &&
                    (now - t.seen_at > kGoneMs || sh::length(thing - vec(ps.origin)) < kDash);
  const bool hides = !runs && !haste && rtcw_tester_hides(r, t, slot);
  const bool hurt = ps.stats[gc::kRtcwStatHealth] < kBadlyHurt;
  if (hides) {
    to = rtcw_aim_about(t.hide_at, kRightOn);
    if (rtcw_tester_reloads(ps) && (foe.slot < 0 || rtcw_tester_empty(ps)))
      cmd.weapon_buttons |= gc::kRtcwWeaponReload;
    if (foe.slot < 0 && !rtcw_tester_reloads(ps) && now - t.hit_at > kPeekMs) t.hide_until = now;
  } else if (t.enemy >= 0 && knife && !haste)
    to = rtcw_aim_about(r.game.ents[size_t(t.enemy)].r.origin, 18);
  const bool busy = t.enemy >= 0 || hides || hangs || step.goal == Goal::kDrop;
  int32_t wants = runs ? saves : busy ? -1 : worth_having(eyes, t, ps, thing);
  if (hangs && t.wants >= 0 && r.game.ents[size_t(t.wants)].r.linked) {
    wants = t.wants;  // what he is on the ladder for
    thing = r.game.ents[size_t(wants)].r.origin;
  }
  if (wants >= 0) to = in_reach(thing);
  // What a fight or a look elsewhere takes from it does not count, nor begin its time anew.
  if (wants >= 0 && wants != t.wanted) t.wants_for = 0;
  if (wants >= 0) t.wants_for += now - r.game.previous_time;
  if (wants >= 0) t.wanted = wants;
  t.wants = wants;
  // No way there: he tries what he can press. Asleep, or nothing to try: he hunts whoever is left.
  const bool asleep = step.goal == Goal::kHunt ||
                      (step.goal == Goal::kTrigger && !r.game.ents[size_t(goal)].r.linked);
  if (asleep) t.hunts_until = now + kHuntMs;
  const bool shut_off = now < t.hunts_until && wants < 0 && t.enemy < 0 && !rides && !waits &&
                        !hangs && t.manner == RtcwTesterManner::kLoud && t.charge < 0;
  if (!shut_off || asleep || (t.tries >= 0 && !r.game.ents[size_t(t.tries)].r.linked)) t.tries = -1;
  if (shut_off && !asleep && t.tries < 0 && now - t.tried_at > kSeeMs) t.tries = untried(eyes, t);
  t.hunted = shut_off && t.tries < 0 && now - t.tried_at > kSeeMs ? prey(eyes, t) : -1;
  // One he hunts that comes into sight and that he can do nothing to from here he goes on toward.
  if (t.enemy >= 0 && goes_on && !hides && !knife && now < t.hunts_until) t.hunted = t.enemy;
  if (t.hunted >= 0 && t.hunted != t.quarry) {
    t.quarry = t.hunted;
    t.quarry_since = now;
  } else if (t.hunted >= 0 && now - t.quarry_since > kQuarryMs) {
    t.given_up.push_back({t.hunted, now, vec(ps.origin)});
  }
  if (t.tries >= 0) {
    const RtcwShared& box = r.game.ents[size_t(t.tries)].r;
    // A switch he reaches from beside it; a place he comes into.
    const bool by_hand = rtcw_is_switch(r.game.sp[size_t(t.tries)]);
    const float by = by_hand ? kRtcwBeside : 0;
    const sh::Vec3f beside{by, by, by};
    to = {box.absmin - beside, box.absmax + beside, -1, by_hand ? t.tries : -1};
  }
  if (t.hunted >= 0) to = rtcw_aim_about(r.game.ents[size_t(t.hunted)].r.origin, 18);

  seek_charge(r, t, slot);
  if (t.charge >= 0 && t.enemy < 0 && !hides && !runs && !hangs)
    to = rtcw_aim_about(t.charge_from, 4);

  const bool pressed = t.step > 0 && t.plan[t.step - 1].goal == Goal::kUse;
  const int32_t patience = pressed && now - t.step_since < kSetGoingMs ? kSetGoingMs : kShutOffMs;
  const bool breaks = step.goal == Goal::kBreak && t.enemy < 0 && wants < 0 && !hangs &&
                      sh::length(vec(ps.origin) - step.at) < kRtcwThere;
  RtcwWayPoint next;
  const bool drops_in = step.goal == Goal::kDrop && t.enemy < 0 && !hides;
  if (drops_in) {
    t.way.clear();
    next.at = {step.at.x, step.at.y, ps.origin[2]};
    next.gait = RtcwGait::kFall;
  }
  const bool leads = drops_in || (!rides && !breaks && follow(r, t, ps, slot, to, next));
  const bool one_way = std::ranges::find(t.way, RtcwGait::kClimb, &RtcwWayPoint::gait) !=
                       t.way.end();  // up a ladder for a thing, he may not come down again
  const bool too_far =
      !leads || (one_way && !dying) || t.way.size() > (hurt ? kFarRoundHurt : kFarRound);
  const bool long_about = t.wants_for > (hurt ? kWantsHurtMs : kWantsMs);
  if (wants >= 0 && (too_far || long_about)) {
    t.wanted = -1;
    t.given_up.push_back({wants, now, vec(ps.origin), long_about});
    t.way.clear();
  } else if ((t.hunted >= 0 && !leads) ||
             (t.tries >= 0 && (!leads || now - t.tries_since > kTryMs))) {
    // No way to it, or something stands between it and his hand.
    t.given_up.push_back({std::max(t.hunted, t.tries), now, vec(ps.origin)});
    t.tries = -1;
  } else if (!leads && !rides && !breaks && !waits && t.enemy < 0 && now - t.led_at > patience) {
    t.hunts_until = now + kHuntMs;
  }
  if (leads || rides || breaks || waits || t.enemy >= 0) t.led_at = now;
  if (t.tries < 0 || t.way_at + 1 < t.way.size()) t.tries_since = now;
  sh::Vec3f dir = leads ? next.at - vec(ps.origin) : sh::Vec3f{};
  if (leads && step.goal == Goal::kUse && goal >= 0 && t.way_at + 1 >= t.way.size() && wants < 0 &&
      t.hunted < 0 && t.tries < 0 && t.enemy < 0) {
    // At the way's end the thing itself is what he turns to, unless he has a place to stand.
    const RtcwShared& box = r.game.ents[size_t(goal)].r;
    dir = (rtcw_step_anywhere(step) ? (box.absmin + box.absmax) * 0.5f : step.at) - vec(ps.origin);
    if (!rtcw_step_anywhere(step))
      dir = sh::length({dir.x, dir.y, 0}) < kOnTheSpot ? sh::Vec3f{}
                                                       : dir - vec(ps.velocity) * kBrake;
  }
  const bool climbs = leads && next.gait == RtcwGait::kClimb;
  // At a ladder's top a sidestep is a fall down it: he gets off it first.
  const bool tops_out = climbs && ps.origin[2] > next.at.z - kPassedHigh;
  // Off an edge he goes slowly, and in the air he holds himself over where he is to land.
  // The small hops of a hump or a stair do not count.
  const bool in_air =
      ps.ground_entity == gc::kRtcwEntityNone && std::fabs(ps.velocity[2]) > kHopSpeed;
  const bool leap = leads && next.gait == RtcwGait::kLeap;
  const bool strides = leads && next.gait == RtcwGait::kStride;  // at a run, or he falls short
  const bool drops = in_air && ps.origin[2] - next.at.z > kStep && !strides;
  const bool careful = leads && !climbs && (leap ? in_air : next.gait == RtcwGait::kFall || drops);
  const bool descends = leads && next.gait == RtcwGait::kDescend && t.way_at > 0;
  const bool lip = leads && to_ladder_down(t);
  if (careful) dir = dir - vec(ps.velocity) * kBrake;
  if (lip) dir = dir - vec(ps.velocity) * kExactBrake;
  if (descends) dir = next.at - t.way[t.way_at - 1].at;
  dir.z = 0;
  if (leads && !climbs && !careful && !lip) dir = dir - across(vec(ps.velocity), dir) * kSwerve;
  const float far = sh::normalize(dir);
  if (careful) dir = dir * std::min(1.0f, far / kCareful);
  if (lip) dir = dir * std::min(1.0f, far / kExact);
  // Up on it he goes no faster than elsewhere beside an edge.
  const bool up_on = next.gait == RtcwGait::kJump && next.at.z - ps.origin[2] < kStep &&
                     ps.ground_entity != gc::kRtcwEntityNone;
  const bool slows = next.exact || (next.brink && (next.gait != RtcwGait::kJump || up_on));
  if (leads && slows && !lip && !descends) dir = dir * kByBrink;
  sh::Vec3f want = leads ? ge::gen3::to_angles(dir) : t.view;
  if (climbs) {
    // Square to its face, however far to the side of it he came.
    const sh::Vec3f in = next.in;
    // A floor to one side of it lies across a gap: he goes as high as he gets before he lets go.
    const sh::Vec3f foot = t.way[t.way_at > 0 ? t.way_at - 1 : 0].at;
    const float to_side = (next.at.x - foot.x) * in.y - (next.at.y - foot.y) * in.x;
    const bool rises = std::fabs(to_side) > kRungAside && ps.velocity[2] > kRises &&
                       ps.origin[2] < next.at.z + kOffHigh &&
                       sh::length(ladder_held(r, ps, slot)) > 0;
    const bool off_it = ps.velocity[2] < 0 && ps.origin[2] > next.at.z - kStep;
    // The floor beside it is under him, or a step up from him as he comes over to it.
    const bool over = !rises && (off_it || ps.origin[2] > next.at.z - kRtcwLevel);
    const size_t on = over || t.way_at == 0 ? t.way_at : t.way_at - 1;
    const sh::Vec3f off = t.way[on].at - vec(ps.origin);
    const float aside = off.x * in.y - off.y * in.x;
    want = ge::gen3::to_angles(in);
    want.x = kLookUp;
    dir = in + sh::Vec3f{in.y, -in.x, 0} * std::clamp(aside / kRungAside, -1.0f, 1.0f);
    if (std::fabs(aside) > kRungAside) dir = dir - in;
    if (over) dir = {off.x, off.y, 0};
    sh::normalize(dir);
  }

  if (descends) {  // backwards over the edge and down, his face to the rungs
    want = {kLookUp, want.y + 180, 0};
    const bool faces = std::fabs(half_turn(want.y - t.view.y)) < kFaces;
    const bool off = ps.ground_entity == gc::kRtcwEntityNone;
    // Too far out to have hold of them he makes for them again.
    const bool past = off && sh::dot(vec(ps.origin) - next.at, dir) > kPastRungs &&
                      sh::length(ladder_held(r, ps, slot)) == 0;
    dir = dir * (past ? -1.0f : off ? 1.0f : faces ? kLetDown : 0.0f);
  }

  // Down one he lets go of it: a fall his way counts on.
  if (leads && !climbs && !descends && in_air && next.at.z < ps.origin[2] - kPassedHigh) {
    const sh::Vec3f held = ladder_held(r, ps, slot);
    if (sh::length(held) > 0) dir = held * -1.0f;
  }

  sh::Vec3f bar_at;
  int32_t bars = leads && !descends ? bar(r, ps, slot, dir, next, bar_at) : -1;
  // A grating he stands on goes before he does.
  if (descends && rtcw_way_breaks(r, ps.ground_entity)) {
    bars = ps.ground_entity;
    bar_at = vec(ps.origin) - sh::Vec3f{0, 0, kAhead};
    dir = {};
  }
  const RtcwDoorPart* door = bars >= 0 ? rtcw_door_of(r.door_parts, bars) : nullptr;
  // A door his hand does not open has its switch somewhere. Now one leaf bars him, now the other.
  if (door != nullptr && door->state == RtcwDoorState::kShut) t.barred_at = now;
  if (now - t.barred_at > kUnbarredMs) t.barred_since = now;
  if (now - t.barred_since > kTryMs) {
    t.barred_since = now;
    t.hunts_until = now + kHuntMs;
  }
  t.barred = bars;
  // Of two leaves only one may be unlocked, which he then takes hold of.
  const RtcwDoorPart* leaf = door != nullptr ? rtcw_way_leaf(r, *door) : nullptr;
  if (leaf != nullptr && leaf != door && door->state == RtcwDoorState::kShut) {
    const RtcwShared& box = r.game.ents[size_t(leaf->entity)].r;
    bar_at = {(box.absmin.x + box.absmax.x) * 0.5f, (box.absmin.y + box.absmax.y) * 0.5f, bar_at.z};
  }
  if (t.barred >= 0) want = ge::gen3::to_angles(bar_at - eyes.eye);
  if (breaks) {
    const RtcwShared& box = r.game.ents[size_t(goal)].r;
    want = ge::gen3::to_angles((box.absmin + box.absmax) * 0.5f - eyes.eye);
  }
  // The one he lies in wait for may only have gone behind something: his aim stays where it was.
  if (waits && foe.slot < 0 && t.fought == heeds && now - t.seen_at < kWatchesMs) want = t.view;
  // What he is to use is looked at within reach, and pressed.
  int32_t handles = -1;
  if (t.enemy < 0 && wants < 0 && t.hunted < 0 && step.goal == Goal::kUse &&
      rtcw_is_switch(r.game.sp[size_t(goal)]))
    handles = goal;
  if (t.tries >= 0 && rtcw_is_switch(r.game.sp[size_t(t.tries)])) handles = t.tries;
  // One on its way in would come out again at a second press.
  const RtcwDoorPart* moves = handles < 0 ? nullptr : rtcw_door_of(r.door_parts, handles);
  if (moves != nullptr && moves->state == RtcwDoorState::kOpening) handles = -1;
  if (handles >= 0) {
    const RtcwShared& box = r.game.ents[size_t(handles)].r;
    const sh::Vec3f hand = (box.absmin + box.absmax) * 0.5f - eyes.eye;
    if (sh::length(hand) > kHandReach) handles = -1;
    if (handles >= 0) want = ge::gen3::to_angles(hand);
  }
  // One he lets be does not keep his eyes and hands from a rung or from what bars his way.
  const bool fights = t.enemy >= 0 && !(goes_on && (climbs || t.barred >= 0));
  if (fights) want = ge::gen3::to_angles(foe.aim - eyes.eye) - rtcw_tester_sway(r, ps);
  const sh::Vec3f to_charge = t.charge_at - eyes.eye;
  const bool aims = t.charge >= 0 && foe.slot < 0 && t.barred < 0 && !breaks && !hangs &&
                    sh::length(to_charge) > kClearOfCharge - kRtcwThere &&
                    sh::length(to_charge) < sh::length(t.charge_at - t.charge_from) + kRtcwThere &&
                    rtcw_tester_clear(r, slot, t.charge_at, t.charge);
  if (aims) {
    dir = {};
    want = ge::gen3::to_angles(to_charge);
  }
  turn(t.view, want, kTurn * float(now - r.game.previous_time) * 0.001f);

  const bool on_mover = ps.ground_entity >= 0 && ps.ground_entity < gc::kRtcwEntityWorld;
  bool fires = false;
  if (fights) {
    fires = rtcw_tester_shoots(r, slot, foe, t.view);
    if (hides || runs || knife || goes_on || tops_out) {
      // On his way.
    } else if (foe.away > kStandoff || rtcw_tester_scoped(gun)) {
      dir = {};
      // Where he lies in wait he may see over something.
      if (!waits && rtcw_tester_low_enough(r, slot, foe)) cmd.up_move = -kFull;
    } else if (on_mover) {
      dir = {};
    } else if (const sh::Vec3f off = rtcw_tester_backs(r, slot, foe); sh::length(off) > 0) {
      dir = off;
    } else {
      // He sidesteps, never to where the enemy is out of his sight.
      const float side = (now / kSideMs) % 2 == 0 ? 1.0f : -1.0f;
      const sh::Vec3f step_to = sh::angle_vectors({0, t.view.y, 0}).right * side;
      dir = {};
      for (const float way : {1.0f, -1.0f}) {
        const Eyes there{r, slot, eyes.eye + step_to * (way * kSidestep)};
        if (there.to(foe.aim).entity != t.enemy || rtcw_tester_room(r, slot, step_to * way) <= 0)
          continue;
        dir = step_to * way;
        break;
      }
    }
  } else if (breaks) {
    fires = eyes.to(eyes.eye + sh::angle_vectors(t.view).forward * kShotAt).entity == goal;
  } else if (handles >= 0) {
    const bool aimed = std::fabs(half_turn(want.y - t.view.y)) < kAimed &&
                       std::fabs(half_turn(want.x - t.view.x)) < kAimed;
    // One that something else has yet to turn on he waits for.
    if (aimed && !t.pressed && rtcw_switch_works(r, handles)) {
      cmd.buttons |= gc::kRtcwButtonActivate;
      if (handles == goal) {
        t.goal_pressed_ms = now;
        // Once is enough: what it set going may take a while.
        t.given_up.push_back({goal, now, vec(ps.origin)});
      }
      t.used = rtcw_look_ahead(r, slot, kHandReach + 16, kHands).entity;
      if (t.used == t.tries) {
        t.given_up.push_back({t.tries, now, vec(ps.origin)});
        t.tries = -1;
        t.tried_at = now;
        t.hunts_until = 0;
      }
    }
  } else if (door != nullptr) {
    const bool shut = door->state == RtcwDoorState::kShut, open = rtcw_stands_open(r, *door);
    // An unseen area may stand between his hand and the door.
    if (shut && !t.pressed &&
        (std::fabs(half_turn(want.y - t.view.y)) < kAimed ||
         rtcw_look_ahead(r, slot, kHandReach, kHands).entity == t.barred))
      cmd.buttons |= gc::kRtcwButtonActivate;
    if (open && now >= t.feel_again_at) {
      rtcw_way_forget(t.ways, bar_at, kDoorNear);
      t.way.clear();
      t.feel_again_at = now + kAskAgainMs;
    }
    if (cmd.buttons & gc::kRtcwButtonActivate) t.opened = t.barred;
    // The way itself leads round one that stands open.
    if (!shut && !open) dir = dir * kStepBack;
  } else if (t.barred >= 0) {
    fires = true;
  } else if (aims) {
    fires =
        sh::dot(sh::angle_vectors(t.view).forward, to_charge) > kOnCharge * sh::length(to_charge);
    t.shot_charge |= fires;
  }
  if (now - t.seen_at < kKeepsMs && t.barred < 0 && rtcw_tester_spins(r, slot, t.fought))
    fires = true;
  if (const RtcwDoorPart* part = rtcw_door_of(r.door_parts, t.opened);
      t.opened >= 0 && part != nullptr && t.barred != t.opened && t.enemy < 0) {
    // Out of the swing of the one he opened.
    if (part->state != RtcwDoorState::kOpening || rtcw_stands_open(r, *part)) t.opened = -1;
    const RtcwShared& box = r.game.ents[size_t(part->entity)].r;
    const sh::Vec3f away = (box.absmin + box.absmax) * 0.5f - vec(ps.origin);
    if (t.opened >= 0)
      dir = sh::length({away.x, away.y, 0}) < kSwing ? dir * kStepBack : sh::Vec3f{};
  }
  if (const sh::Vec3f away = rtcw_tester_dodges(r, slot);
      sh::length(away) > 0 && !climbs && rtcw_tester_room(r, slot, away) > 0) {
    dir = away;
    cmd.up_move = 0;
  }
  t.pressed = (cmd.buttons & gc::kRtcwButtonActivate) != 0;
  // In a quiet moment the clip is filled.
  if (foe.slot < 0 && !fires && rtcw_tester_reloads(ps) && rtcw_tester_low(ps))
    cmd.weapon_buttons |= gc::kRtcwWeaponReload;
  if (fires) {
    cmd.buttons |= gc::kRtcwButtonAttack;
    ++t.shots;
  }
  if (leads && next.gait == RtcwGait::kJump && next.at.z - ps.origin[2] > 18 &&
      springs(r, slot, next.at, dir))
    cmd.up_move = kFull;
  // Afloat he keeps his head up, and in deep water he rises and dives to where he goes next.
  const bool swims = rtcw_way_swims(r, vec(ps.origin));
  if (swims) {
    if (!leads || next.at.z > ps.origin[2]) cmd.up_move = kFull;
    if (leads && ps.origin[2] - next.at.z > kSwimsOver) cmd.up_move = -kFull;
  }
  if (!swims || !rtcw_way_swims(r, eyes.eye)) {
    t.breathed_at = now;
  } else if (now - t.breathed_at > kBreathMs && rtcw_way_air(r, t.ways, slot, vec(ps.origin))) {
    dir = {};  // he takes a breath where he can
    cmd.up_move = kFull;
  }
  if (leads && !swims && stoops(t, ps.ground_entity == gc::kRtcwEntityNone)) cmd.up_move = -kFull;
  if (!leap) {
    t.backs_since = -1;
    t.runs = false;
  } else if (leaps(r, t, slot, next, dir)) {
    cmd.up_move = kFull;
  }
  if (leap && t.runs) cmd.buttons |= gc::kRtcwButtonSprint;

  const bool holds = leads && holds_back(r, t, vec(ps.origin));
  if (holds) dir = {};
  // Hopping on one spot is standing still; going up or down a ladder or through water is not.
  sh::Vec3f gone = vec(ps.origin) - t.stood;
  if (!climbs && !descends && !swims) gone.z = 0;
  if (sh::length(gone) > kStillWithin || (t.enemy >= 0 && !goes_on) || rides || holds || waits ||
      t.there_since >= 0) {
    t.stood = vec(ps.origin);
    t.stood_since = now;
  } else if (now - t.stood_since > kStillMs) {
    const int32_t still = now - t.stood_since - kStillMs;
    if (still < 100) cmd.up_move = kFull;
    if (still == kStillJumpMs) t.side = ge::core::chance(t.dice, 0.5) ? 1.0f : -1.0f;
    if (still > kStillJumpMs) dir = sh::angle_vectors({0, t.view.y, 0}).right * t.side;
    if (still > kStillSideMs) {
      t.stood_since = now;
      t.way.clear();  // he looks again, and feels out what he stands at
      rtcw_way_forget(t.ways, vec(ps.origin), kDoorNear);
    }
  }
  // Off a deep edge only where his way goes down: not in a sidestep, nor in a dodge.
  const bool goes_down = leads && next.gait != RtcwGait::kWalk && next.gait != RtcwGait::kCrouch;
  if (!goes_down && !rides && deep_ahead(r, ps, slot, dir, leads ? &next : nullptr)) dir = {};
  move_keys(cmd, t.view, dir);
  for (int i = 0; i < 2; ++i)
    cmd.angles[i] = gc::rtcw_angle_to_short(i == 0 ? t.view.x : t.view.y) - ps.delta_angles[i];
  return cmd;
}

}  // namespace shooters_edge::server
