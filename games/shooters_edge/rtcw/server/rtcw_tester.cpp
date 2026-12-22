// The tester's thinking: the plan's step, whom he fights, what he wants, his way and what bars it,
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
#include <utility>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr float kNear = 40, kAhead = 56, kDetour = 400;
constexpr float kTurn = 500;        // degrees a second
constexpr float kStillWithin = 24;  // about one place
constexpr float kPassed = 12, kPassedHigh = 30, kStrayed = 72, kElsewhere = 48;
constexpr float kEverywhere = 1e6f;
constexpr float kClearOfCharge = 220, kOnCharge = 0.999f;  // units from what will blow up
constexpr int32_t kAskAgainMs = 500, kMostLost = 5;
constexpr int32_t kStillMs = 2000, kStillJumpMs = 400, kStillSideMs = 900, kSideMs = 600;
constexpr size_t kUpAfter = 2, kSeesGap = 5;
constexpr size_t kFarRound = 80;  // points of a way
constexpr int32_t kWantsMs = 8000;
constexpr float kDoorNear = 160;
constexpr float kBrake = 0.25f, kCareful = 48, kStep = 18;
constexpr float kLookUp = -60, kRungAside = 8, kHangs = 4;  // up a ladder
constexpr float kLeapSpeed = 200, kLeapEdge = -6, kLeapFar = 120, kFellShort = 60;
constexpr float kLeapAside = 8, kLeapDrift = 40, kLeapBack = 56, kLeapThere = 12, kHalf = 0.5f;
constexpr int32_t kBackMs = 1500, kChargeMs = 20000;
constexpr float kStandoff = 700, kTooFar = 1100;  // past the first he shoots crouched and still
constexpr int32_t kHoldMs = 4000, kGoneMs = 3000;
constexpr int8_t kFull = 127;

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
float half_turn(float degrees) { return std::remainder(degrees, 360.0f); }
bool client(int32_t entity) { return entity >= 0 && entity < kRtcwGameClients; }

bool has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (ps.weapons[weapon / 32] & (1 << (weapon % 32))) != 0;
}

// The entity of the plan's name: a trigger by what it sets off, another by its own name.
int32_t named(const RtcwGameRules& r, const RtcwTesterStep& s) {
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.number < 0) continue;
    const bool found = s.goal == Goal::kTrigger ? e.class_name == "ai_trigger" && e.target == s.name
                                                : e.target_name == s.name;
    if (found) return e.number;
  }
  return -1;
}

bool touches(const gc::RtcwPlayerState& ps, const RtcwShared& box) {
  for (int i = 0; i < 3; ++i) {
    const sh::Vec3f lo = box.absmin, hi = box.absmax;
    const float at = ps.origin[i],
                a = i == 0   ? lo.x
                    : i == 1 ? lo.y
                             : lo.z,
                b = i == 0   ? hi.x
                    : i == 1 ? hi.y
                             : hi.z;
    if (at + ps.maxs[i] < a || at + ps.mins[i] > b) return false;
  }
  return true;
}

// Where he goes, as a box: a trigger's own, or a small one about a place.
struct Aim {
  sh::Vec3f lo, hi;
};
Aim about(sh::Vec3f at, float wide = 8) {
  return {at - sh::Vec3f{wide, wide, 8}, at + sh::Vec3f{wide, wide, 8}};
}

// Everything the plan names must be in the level as he begins it.
void check_plan(const RtcwGameRules& r, RtcwTester& t) {
  if (std::exchange(t.checked, true)) return;
  for (const RtcwTesterStep& s : t.plan)
    if (s.goal != Goal::kPlace && named(r, s) < 0) {
      t.fault = "the level has nothing of the name ";
      t.fault += s.name;
    }
}

// Where the step under way is. Steps done are left behind.
bool where(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps, Aim& to) {
  while (t.step < t.plan.size()) {
    const RtcwTesterStep& s = t.plan[t.step];
    const int32_t e = s.goal == Goal::kPlace ? -1 : named(r, s);
    bool done = false;
    to = about(s.at);
    if (s.goal == Goal::kPlace) {
      done = sh::length(vec(ps.origin) - s.at) < kNear;
    } else if (e < 0) {
      done = true;  // set off already on his way, and gone
    } else if (s.goal == Goal::kTrigger) {
      const RtcwShared& box = r.game.ents[size_t(e)].r;
      done = touches(ps, box);
      to = {box.absmin, box.absmax};
    } else {
      const RtcwDoorPart* part = rtcw_door_of(r.door_parts, e);
      done = part != nullptr && part->state != RtcwDoorState::kShut;
    }
    if (!done) return true;
    t.step_ms.push_back(r.game.level_time);
    t.step_since = r.game.level_time;
    ++t.step;
  }
  return false;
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

// Something lying near that he can use and has not given up on: its entity and where it is, or -1.
int32_t worth_having(const Eyes& eyes, const RtcwTester& t, const gc::RtcwPlayerState& ps,
                     sh::Vec3f& at) {
  float least = kDetour;
  int32_t best = -1;
  for (const RtcwItemOut& i : eyes.r.items.all) {
    if (!i.there || std::ranges::find(t.given_up, i.entity) != t.given_up.end()) continue;
    const gc::RtcwSpItem& row = gc::rtcw_sp_items()[size_t(i.item)];
    const bool hurt = ps.stats[gc::kRtcwStatHealth] < 80;
    const bool wants = (row.kind == gc::kRtcwItemHealth && hurt) ||
                       (row.kind == gc::kRtcwItemWeapon && !has(ps, row.tag)) ||
                       (row.kind == gc::kRtcwItemArmor && ps.stats[gc::kRtcwStatArmor] < 60);
    if (!wants) continue;
    const sh::Vec3f place = eyes.r.game.ents[size_t(i.entity)].r.origin;
    const float away = sh::length(place - eyes.eye);
    if (away >= least || eyes.to(place + sh::Vec3f{0, 0, 8}).fraction < 1) continue;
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

// The next point of his way to `aim`, the way found anew when he has none, strayed off it, or
// goes elsewhere. False when there is none.
bool follow(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps, int32_t slot,
            const Aim& aim, RtcwWayPoint& next) {
  const sh::Vec3f here = vec(ps.origin);
  const auto flat = [&](sh::Vec3f at) { return sh::length({at.x - here.x, at.y - here.y, 0}); };
  while (t.way_at < t.way.size() && flat(t.way[t.way_at].at) < kPassed &&
         std::fabs(t.way[t.way_at].at.z - here.z) < kPassedHigh)
    ++t.way_at;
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
  const bool leaps = t.way_at < t.way.size() && t.way[t.way_at].gait == RtcwGait::kLeap;
  const bool strayed =
      t.way_at < t.way.size() && (flat(t.way[t.way_at].at) > kStrayed + (leaps ? kLeapFar : 0) ||
                                  (leaps && t.way[t.way_at].at.z - here.z > kFellShort));
  if (elsewhere || strayed || t.way_at >= t.way.size()) {
    if (ps.ground_entity == gc::kRtcwEntityNone && !elsewhere && !t.way.empty()) {
      next = t.way.back();
      if (t.way_at < t.way.size()) next = t.way[t.way_at];
      return true;
    }
    if (t.way.empty() && !elsewhere && r.game.level_time < t.ask_again_at) return false;
    t.way = rtcw_way_find(r, t.ways, slot, aim.lo, aim.hi);
    t.way_at = t.way.size() > 1 ? 1 : 0;
    t.way_lo = aim.lo;
    t.way_hi = aim.hi;
    // Looking everywhere is long work: each time in a row he finds none, he waits twice as long.
    t.lost_running = t.way.empty() ? std::min(t.lost_running + 1, kMostLost) : 0;
    t.ask_again_at = r.game.level_time + (kAskAgainMs << t.lost_running);
    if (t.way.empty()) {
      ++t.lost;
      // What was felt while a door stood open or a thing moved may be a way again.
      rtcw_way_forget(t.ways, here, kEverywhere);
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
  const auto met = [&](sh::Vec3f to) {
    const RtcwTrace ahead =
        ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), from, vec(ps.mins) + lift,
                                      vec(ps.maxs), to, slot, gc::kRtcwMaskPlayerSolid);
    const bool none =
        ahead.fraction == 1 || ahead.entity >= gc::kRtcwEntityWorld || client(ahead.entity);
    return none ? -1 : ahead.entity;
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

// The way into the face of the ladder his way goes up next: straight along the plan's x or y.
sh::Vec3f ladder_way(const RtcwTester& t) {
  const sh::Vec3f foot = t.way[t.way_at > 0 ? t.way_at - 1 : 0].at, top = t.way[t.way_at].at;
  const float x = top.x - foot.x, y = top.y - foot.y;
  return std::fabs(x) > std::fabs(y) ? sh::Vec3f{x > 0 ? 1.0f : -1.0f, 0, 0}
                                     : sh::Vec3f{0, y > 0 ? 1.0f : -1.0f, 0};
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

// Whether his way goes low here: he gets up again only a little way past it.
bool stoops(const RtcwTester& t) {
  const size_t from = t.way_at > kUpAfter ? t.way_at - kUpAfter : 0;
  for (size_t i = from; i <= t.way_at && i < t.way.size(); ++i)
    if (t.way[i].gait == RtcwGait::kCrouch) return true;
  return false;
}

// Over the gap before him to `next`, `dir` the way he then moves: back for a run unless he already
// has one straight at it, then on in a line and off the edge. True when he jumps now.
bool leaps(RtcwTester& t, const gc::RtcwPlayerState& ps, const RtcwWayPoint& next, int32_t now,
           sh::Vec3f& dir) {
  if (ps.ground_entity == gc::kRtcwEntityNone) return false;
  const sh::Vec3f edge = t.way[t.way_at > 0 ? t.way_at - 1 : 0].at, moves = vec(ps.velocity);
  sh::Vec3f over = next.at - edge;
  over.z = 0;
  sh::normalize(over);
  const sh::Vec3f side{over.y, -over.x, 0}, off = vec(ps.origin) - edge;
  const float past = sh::dot(off, over), aside = sh::dot(off, side), drift = sh::dot(moves, side);
  const bool lined = std::fabs(aside) < kLeapAside && std::fabs(drift) < kLeapDrift;
  if (t.backs_since < 0) t.backs_since = now;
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
  return past > kLeapEdge;
}

// With no way on, something that blows a wall down may make one: he goes where he can shoot it
// from.
void seek_charge(const RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const int32_t now = r.game.level_time;
  if (t.charge >= 0) {
    sh::Vec3f at;
    if (rtcw_tester_charge(r, slot, at) == t.charge && now < t.charge_until) return;
    t.charge = -1;
    t.way.clear();
    t.ask_again_at = now;
    t.lost_running = 0;
    return;
  }
  if (t.lost_running == 0 || now < t.charge_until) return;
  t.charge = rtcw_tester_charge(r, slot, t.charge_at);
  if (t.charge < 0) return;
  t.charge_until = now + kChargeMs;
  t.way = rtcw_way_sight(r, t.ways, slot, t.charge_at, t.charge, kClearOfCharge);
  t.way_at = 0;
  if (t.way.empty()) {
    t.charge = -1;
    return;
  }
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
    if (sent.text.starts_with("startCam ")) rtcw_rules_typed(r, slot, {"startCamera"});
    if (sent.text == "stopCam") rtcw_rules_typed(r, slot, {"stopCamera"});
  }
  if (rtcw_watches(r) && !t.cut) rtcw_rules_typed(r, slot, {"cameraInterrupt"});
  t.cut = rtcw_watches(r);
}

gc::RtcwCommand rtcw_tester_think(RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  gc::RtcwCommand cmd;
  cmd.server_time = now;
  cmd.weapon = uint8_t(ps.weapon);
  if (r.campaign.gathering || rtcw_watches(r) || ps.stats[gc::kRtcwStatHealth] <= 0) {
    t.view = vec(ps.view_angles);
    t.stood_since = t.step_since = now;
    return cmd;
  }
  check_plan(r, t);
  const Eyes eyes{r, slot, vec(ps.origin) + sh::Vec3f{0, 0, float(ps.view_height)}};
  Aim to;
  if (!where(r, t, ps, to)) return cmd;
  const RtcwTesterFoe foe = rtcw_tester_foe(r, slot, t.enemy);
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
  t.enemy = foe.slot;
  // One far off, or that his fire does nothing to, does not hold him up.
  const bool goes_on = foe.away > kTooFar || now - t.hurt_him_at > kHoldMs;
  const int32_t gun =
      foe.slot < 0 && rtcw_tester_reloads(ps) ? ps.weapon : rtcw_tester_gun(ps, foe.away);
  const bool knife = gun == gc::kRtcwWeaponKnife;
  cmd.weapon = uint8_t(gun);
  const bool hides = rtcw_tester_hides(r, t, slot);
  sh::Vec3f thing;
  if (hides) {
    to = about(t.hide_at, 4);
    if (rtcw_tester_reloads(ps) && (foe.slot < 0 || rtcw_tester_empty(ps)))
      cmd.weapon_buttons |= gc::kRtcwWeaponReload;
    if (foe.slot < 0 && !rtcw_tester_reloads(ps)) t.hide_until = now;
  } else if (t.enemy >= 0 && knife)
    to = about(r.game.ents[size_t(t.enemy)].r.origin, 18);
  const int32_t wants = t.enemy >= 0 || hides ? -1 : worth_having(eyes, t, ps, thing);
  if (wants >= 0) to = about(thing);
  if (wants != t.wants) t.wants_since = now;
  t.wants = wants;

  seek_charge(r, t, slot);
  if (t.charge >= 0 && t.enemy < 0 && !hides) to = about(t.charge_from, 4);

  RtcwWayPoint next;
  const bool leads = follow(r, t, ps, slot, to, next);
  if (wants >= 0 && (!leads || t.way.size() > kFarRound || now - t.wants_since > kWantsMs)) {
    t.given_up.push_back(wants);  // no way there, or a long one
    t.way.clear();
  }
  sh::Vec3f dir = leads ? next.at - vec(ps.origin) : sh::Vec3f{};
  const bool climbs = leads && next.gait == RtcwGait::kClimb;
  // Off an edge he goes slowly, and in the air he holds himself over where he is to land.
  const bool in_air = ps.ground_entity == gc::kRtcwEntityNone;
  const bool leap = leads && next.gait == RtcwGait::kLeap;
  const bool drops = in_air && ps.origin[2] - next.at.z > kStep;
  const bool careful = leads && !climbs && (leap ? in_air : next.gait == RtcwGait::kFall || drops);
  if (careful) dir = dir - vec(ps.velocity) * kBrake;
  dir.z = 0;
  const float far = sh::normalize(dir);
  if (careful) dir = dir * std::min(1.0f, far / kCareful);
  sh::Vec3f want = leads ? ge::gen3::to_angles(dir) : t.view;
  if (climbs) {
    // Square to its face, however far to the side of it he came.
    const sh::Vec3f in = ladder_way(t);
    const sh::Vec3f off = next.at - vec(ps.origin);
    const float aside = off.x * in.y - off.y * in.x;
    want = ge::gen3::to_angles(in);
    want.x = kLookUp;
    dir = in + sh::Vec3f{in.y, -in.x, 0} * std::clamp(aside / kRungAside, -1.0f, 1.0f);
    if (std::fabs(aside) > kRungAside) dir = dir - in;
    sh::normalize(dir);
  }

  // Down one he lets go of it: a fall his way counts on.
  if (leads && !climbs && in_air && next.at.z < ps.origin[2] - kPassedHigh) {
    const sh::Vec3f held = ladder_held(r, ps, slot);
    if (sh::length(held) > 0) dir = held * -1.0f;
  }

  sh::Vec3f bar_at;
  t.barred = leads ? bar(r, ps, slot, dir, next, bar_at) : -1;
  const RtcwDoorPart* door = t.barred >= 0 ? rtcw_door_of(r.door_parts, t.barred) : nullptr;
  if (t.barred >= 0) want = ge::gen3::to_angles(bar_at - eyes.eye);
  if (t.enemy >= 0 && !(climbs && goes_on)) want = ge::gen3::to_angles(foe.aim - eyes.eye);
  const sh::Vec3f to_charge = t.charge_at - eyes.eye;
  const bool aims = t.charge >= 0 && foe.slot < 0 && t.barred < 0 &&
                    sh::length(to_charge) > kClearOfCharge - kNear &&
                    rtcw_tester_clear(r, slot, t.charge_at, t.charge);
  if (aims) {
    dir = {};
    want = ge::gen3::to_angles(to_charge);
  }
  turn(t.view, want, kTurn * float(now - r.game.previous_time) * 0.001f);

  bool fires = false;
  if (t.enemy >= 0) {
    fires = rtcw_tester_shoots(r, slot, foe, t.view);
    if (hides || knife || goes_on) {
      // On his way.
    } else if (foe.away > kStandoff || rtcw_tester_scoped(gun)) {
      dir = {};
      if (rtcw_tester_low_enough(r, slot, foe)) cmd.up_move = -kFull;
    } else {
      const float side = (now / kSideMs) % 2 == 0 ? 1.0f : -1.0f;
      dir = sh::angle_vectors({0, t.view.y, 0}).right * side;
    }
  } else if (door != nullptr) {
    const bool shut = door->state == RtcwDoorState::kShut;
    if (shut && !t.pressed && std::fabs(half_turn(want.y - t.view.y)) < 5)
      cmd.buttons |= gc::kRtcwButtonActivate;
    if (door->state == RtcwDoorState::kOpen && now >= t.feel_again_at) {
      rtcw_way_forget(t.ways, bar_at, kDoorNear);
      t.way.clear();
      t.feel_again_at = now + kAskAgainMs;
    }
    if (!shut) dir = dir * -0.3f;  // out of its swing
  } else if (t.barred >= 0) {
    fires = true;
  } else if (aims) {
    fires =
        sh::dot(sh::angle_vectors(t.view).forward, to_charge) > kOnCharge * sh::length(to_charge);
  }
  // In a quiet moment the clip is filled.
  if (foe.slot < 0 && rtcw_tester_reloads(ps) && rtcw_tester_low(ps))
    cmd.weapon_buttons |= gc::kRtcwWeaponReload;
  if (const sh::Vec3f away = rtcw_tester_dodges(r, slot); sh::length(away) > 0 && !climbs) {
    dir = away;
    cmd.up_move = 0;
  }
  t.pressed = (cmd.buttons & gc::kRtcwButtonActivate) != 0;
  if (fires) {
    cmd.buttons |= gc::kRtcwButtonAttack;
    ++t.shots;
  }
  if (leads && next.gait == RtcwGait::kJump && next.at.z - ps.origin[2] > 18) cmd.up_move = kFull;
  if (leads && stoops(t)) cmd.up_move = -kFull;
  if (!leap) {
    t.backs_since = -1;
    t.runs = false;
  } else if (leaps(t, ps, next, now, dir)) {
    cmd.up_move = kFull;
  }
  if (leap && t.runs) cmd.buttons |= gc::kRtcwButtonSprint;

  if (sh::length(vec(ps.origin) - t.stood) > kStillWithin || t.enemy >= 0) {
    t.stood = vec(ps.origin);
    t.stood_since = now;
  } else if (now - t.stood_since > kStillMs) {
    const int32_t still = now - t.stood_since - kStillMs;
    if (still < 100) cmd.up_move = kFull;
    if (still == kStillJumpMs) t.side = ge::core::chance(t.dice, 0.5) ? 1.0f : -1.0f;
    if (still > kStillJumpMs) dir = sh::angle_vectors({0, t.view.y, 0}).right * t.side;
    if (still > kStillSideMs) {
      t.stood_since = now;
      t.way.clear();  // he looks again
    }
  }
  move_keys(cmd, t.view, dir);
  for (int i = 0; i < 2; ++i)
    cmd.angles[i] = gc::rtcw_angle_to_short(i == 0 ? t.view.x : t.view.y) - ps.delta_angles[i];
  return cmd;
}

}  // namespace shooters_edge::server
