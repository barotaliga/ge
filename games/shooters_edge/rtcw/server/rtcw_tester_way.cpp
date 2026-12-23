// The tester's ways felt out with the player's box, and the cheapest one looked for over them
// (rtcw_tester_way.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester's ways: feeling out places, and the search
// ge:keywords rtcw tester pathfinding a-star grid ladder crouch jump fall feeler
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_way.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {
bool rtcw_way_breaks(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwBreakable& b : r.breaks.all)
    if (b.entity == entity && b.state == RtcwBreakState::kWhole)
      return b.gives_way || (!b.tough && b.by == RtcwBreakBy::kAnything);
  return false;
}

bool rtcw_way_swims(const RtcwGameRules& r, sh::Vec3f at) {
  return (ge::gen3::space_point_contents(r.space, r.game.ents.data(), at, -1) &
          gc::kRtcwMaskWater) != 0;
}

namespace {

constexpr float kSkim = 1;  // under a beam there is no room for a step
constexpr float kCell = 12, kStep = 18, kHop = 56, kDrop = 360, kTall = 48, kLow = 24;
constexpr float kLadderRise = 16;
constexpr int32_t kLadderRungs = 64, kCellHalf = 6;
constexpr float kOffRungs = 48;                // from a rung to a floor beside the ladder
constexpr int32_t kOuts = 8;                   // places tried to hang at, from the edge outward:
constexpr float kLeastOut = 15, kOutStep = 3;  // this far out, and this much further each
constexpr float kUnderEdge = 60;               // his box hangs clear of the ledge this far under it
constexpr float kFlat = 0.7f;                  // the least a floor's normal points up
// On a slope just short of that one step aside sets him sliding: a road round it is worth its time.
constexpr float kNearlySteep = 0.8f, kSteepCost = 12;
constexpr float kHurts = 230, kHurtCost = 300;  // a fall deeper than this costs health
constexpr int32_t kWeak = 60;     // of his health: he takes no such fall if he can help it
constexpr float kReach = 48;      // from a stand to what it is felt out against
constexpr float kTurned = 0.05f;  // degrees
constexpr float kSheer = 0.3f;    // and a slope's he slides down
constexpr float kDiveCost = 4;    // times as dear as on dry ground
constexpr float kDeepest = 480;   // water he dives and rises through
constexpr float kHopCost = 60, kCrouchCost = 3, kFallCost = 40, kClimbCost = 2, kDownCost = 1,
                kEdgeCost = 6, kBrinkCost = 24, kNearBrinkCost = 12;
constexpr float kPerchCost = 150;
constexpr size_t kShutIn = 120;  // the stands of a small place
constexpr int32_t kSlips = 8;    // cells, through a gap
constexpr std::array<float, 6> kASide = {2, -2, 4, -4, 6, -6};
constexpr sh::Vec3f kSole{8, 8, 0};
constexpr float kPlateCost = 600;   // a step on what it sets off, that nobody asked for
constexpr float kByPlateCost = 20;  // and one beside it
constexpr int32_t kBySteps = 8;     // a button's spawnflag: it is pressed by who touches it
constexpr int32_t kSlick = 0x2;
constexpr float kAfloat = 14;                   // his origin under the water's top, afloat
constexpr float kWades = 26;                    // and as he stands in as much as he can wade
constexpr float kPlunge = 1024, kSwimCost = 2;  // the deepest he drops into it
constexpr float kDeep = 64;                     // a fall he had better not take unawares
constexpr int32_t kDoubtMs = 1000;
constexpr float kLeap = 176, kLeapCost = 150, kRunUp = 60,
                kSpring = 48;                    // over a gap, and the run before it
constexpr float kStride = 72, kStrideDown = 80;  // off a perch, over a gap to a floor below him
constexpr float kUseNear = 16;                   // an unseen use area this near a door is on it
constexpr float kHeadUp = 36;                    // his head over his origin
constexpr std::array<float, 2> kSides = {-20, 20};
constexpr float kPlateNear = 22;  // from his middle to where his foot may touch
constexpr sh::Vec3f kMins{-18, -18, -24}, kMaxs{18, 18, 48};
constexpr int32_t kRealHarm = 50;  // a place that takes this at a touch is a wall while it does

// A place that does harm, on or off.
struct Harm {
  sh::Vec3f lo, hi;
  bool on = false;
};
std::vector<Harm> harms_of(const RtcwGameRules& r) {
  std::vector<Harm> all;
  for (const RtcwSwitch& s : r.switches.all) {
    const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
    if (e.spawn != kRtcwSpawnTriggerHurt || e.damage < kRealHarm) continue;
    const RtcwShared& box = r.game.ents[size_t(s.entity)].r;
    if (box.linked) all.push_back({box.absmin, box.absmax, s.on});
  }
  return all;
}

struct Feeler {
  const RtcwGameRules& r;
  RtcwWays& w;
  int32_t slot;
  bool slides = false;  // he is on a steep floor
  bool steep = false;   // the floor `over` came down on is one
  bool nearly = false;  // or all but one
  bool wet = false;     // it is no floor, but the top of deep water
  bool brink = false;   // somewhere beside the place felt out it goes deep down
  bool doubt = false;   // a sweep since this was last cleared met something that may change
  std::vector<Harm> harms = harms_of(r);

  // Whether his box moved from `a` to `b` meets what does him real harm.
  bool harmed(sh::Vec3f a, sh::Vec3f b) {
    const auto [lo, hi] =
        std::pair{sh::Vec3f{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)} + kMins,
                  sh::Vec3f{std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)} + kMaxs};
    for (const Harm& h : harms) {
      if (h.lo.x > hi.x || h.hi.x < lo.x || h.lo.y > hi.y || h.hi.y < lo.y || h.lo.z > hi.z ||
          h.hi.z < lo.z)
        continue;
      doubt = true;
      if (h.on) return true;
    }
    return false;
  }

  RtcwTrace sweep(sh::Vec3f from, sh::Vec3f to, float top) {
    const RtcwTrace met = ge::gen3::space_trace_capsule(
        r.space, w.ents.data(), from, kMins, {18, 18, top}, to, slot, gc::kRtcwMaskPlayerSolid);
    if ((met.fraction < 1 || met.start_solid) && met.entity < gc::kRtcwEntityWorld) doubt = true;
    return met;
  }
  // The top of the water `at` is in; its own height under a roof.
  float surface_over(sh::Vec3f at) const {
    const auto line = [&](sh::Vec3f a, sh::Vec3f b, int32_t mask) {
      return ge::gen3::space_trace(r.space, w.ents.data(), a, {}, {}, b, slot, mask);
    };
    const sh::Vec3f up = line(at, at + sh::Vec3f{0, 0, kDeepest}, gc::kRtcwMaskPlayerSolid).end;
    const RtcwTrace down = line(up, at, gc::kRtcwWater);
    return down.start_solid ? at.z : down.end.z;
  }
  // Whether he treads on something there that sets a thing off.
  bool on_plate(sh::Vec3f at, float near = kPlateNear) const {
    return std::ranges::any_of(w.plates, [at, near](const auto& box) {
      return at.x + near > box.first.x && at.x - near < box.second.x && at.y + near > box.first.y &&
             at.y - near < box.second.y && std::fabs(at.z + kMins.z - box.second.z) < kStep;
    });
  }
  // The top of the water he comes into on his way straight down from `from`, or is in up to no
  // more than he rises by; false for none, and where he walks the water's floor.
  bool pool(sh::Vec3f from, float deep, float& top) const {
    const RtcwTrace met = ge::gen3::space_trace(r.space, w.ents.data(), from, {}, {},
                                                from - sh::Vec3f{0, 0, deep}, slot, gc::kRtcwWater);
    if (met.fraction == 1 && !met.start_solid) return false;
    top = met.start_solid ? surface_over(from) : met.end.z;
    return !met.start_solid || (top > from.z && top - kAfloat <= from.z + kSkim);
  }
  int32_t stand(sh::Vec3f at, bool sheer = false) {
    const auto cell = [](float v, float size) { return int64_t(std::lround(v / size)) & 0xfffff; };
    const int64_t key = cell(at.x, kCell) << 40 | cell(at.y, kCell) << 20 | cell(at.z, kStep / 2);
    const auto [found, fresh] = w.by_cell.try_emplace(key, int32_t(w.stands.size()));
    if (fresh) w.stands.push_back({.at = at, .felt = false, .steep = sheer, .wet = wet, .out = {}});
    RtcwStand& there = w.stands[size_t(found->second)];
    if (std::exchange(there.shaky, false)) {
      there.at = at;
      there.steep = sheer;
      there.wet = wet;
    }
    return found->second;
  }
  // The box moved from `at` to the cell at `to` (its height ignored) with `rise` to spare over it,
  // set down on the floor there. False when it does not fit or there is no floor.
  // A floor too steep to stand on is somewhere to slide down over, never up.
  bool over(sh::Vec3f at, sh::Vec3f to, float rise, float top, sh::Vec3f& down) {
    const RtcwTrace up = sweep(at, at + sh::Vec3f{0, 0, rise}, top);
    if (up.start_solid) return false;
    const RtcwTrace across = sweep(up.end, {to.x, to.y, up.end.z}, top);
    if (across.fraction < 1) {
      if (across.entity < gc::kRtcwEntityWorld) w.stops[across.entity] = across.end;
      return false;
    }
    const RtcwTrace floor = sweep(across.end, across.end - sh::Vec3f{0, 0, rise + kDrop}, top);
    wet = steep = nearly = false;
    float surface = 0;
    if (pool(across.end, floor.fraction == 1 ? kPlunge : across.end.z - floor.end.z, surface)) {
      down = across.end;
      down.z = std::min(down.z, surface - kAfloat);
      wet = floor.fraction == 1 ? sweep(across.end, down, top).fraction == 1
                                : floor.end.z < surface - kWades;
      if (wet)
        return down.z - at.z <= rise && !harmed(up.end, across.end) && !harmed(across.end, down);
    }
    if (floor.fraction == 1 || at.z - floor.end.z > kDeep) brink = true;
    if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kSheer) return false;
    if ((floor.surface_flags & kSlick) != 0) return false;  // the top of a banister: he slides off
    if (harmed(up.end, across.end) || harmed(across.end, floor.end)) return false;
    down = floor.end;
    steep = floor.normal.z < kFlat;
    nearly = !steep && floor.normal.z < kNearlySteep;
    brink |= steep && down.z < at.z - kStep / 2;  // he would slide off
    return down.z - at.z <= (steep || slides ? -kSkim : rise);
  }
  // Up the ladder before him to the floors beside it: over its top, or off to one side.
  void climb(sh::Vec3f at, sh::Vec3f dir, RtcwStand& from) {
    const RtcwTrace face = sweep(at, at + dir * kCell, kTall);
    if (face.fraction == 1 || (face.surface_flags & gc::kRtcwSurfLadder) == 0) return;
    const sh::Vec3f side{dir.y * kOffRungs, dir.x * kOffRungs, 0};
    float last = at.z;
    bool under_roof = false;  // the last he tries is as high as he gets
    for (int32_t rung = 1; rung < kLadderRungs && !under_roof; ++rung) {
      const float up = float(rung) * kLadderRise;
      const RtcwTrace rise = sweep(face.end, face.end + sh::Vec3f{0, 0, up}, kTall);
      under_roof = rise.fraction < 1;
      for (int32_t to = 0; to < 3; ++to) {
        const sh::Vec3f off = to == 0 ? dir * (kCell * 2) : side * (to == 1 ? 1.0f : -1.0f);
        const RtcwTrace on = sweep(rise.end, rise.end + off, kTall);
        if (on.fraction < 1) continue;
        const RtcwTrace floor = sweep(on.end, on.end - sh::Vec3f{0, 0, kLadderRise + kStep}, kTall);
        if (floor.fraction == 1 || at.z - floor.end.z > kDeep) brink = true;
        if (floor.fraction == 1 || floor.start_solid || floor.end.z - last < kStep) continue;
        from.out.push_back({stand(floor.end), up * kClimbCost, RtcwGait::kClimb, dir});
        if (to == 0) return;
        last = floor.end.z;
      }
    }
  }
  // Over a gap that begins at `at`, `cell` the step from one place to the next that way: a running
  // jump to the first floor about as high on its other side.
  void leap(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    const float each = sh::length(cell);
    sh::Vec3f down;
    if (slides || from.wet || !over(at, at - cell * (kRunUp / each), kStep, kTall, down) || steep ||
        wet || at.z - down.z > kStep)
      return;
    const RtcwTrace up = sweep(at, at + sh::Vec3f{0, 0, kHop}, kTall);
    if (up.fraction < 1 || up.start_solid) return;
    const RtcwTrace across = sweep(up.end, up.end + cell * (kLeap / each), kTall);
    const float reach = across.fraction * kLeap;
    int32_t on = -1;
    for (int32_t cells = 2; float(cells) * each <= reach; ++cells) {
      sh::Vec3f to = snapped + cell * float(cells);
      to.z = up.end.z;
      const RtcwTrace floor = sweep(to, to - sh::Vec3f{0, 0, kHop + kStep}, kTall);
      const bool lands = floor.fraction < 1 && !floor.start_solid && floor.normal.z >= kFlat &&
                         floor.end.z - at.z <= kStep;
      if (!lands && on >= 0) break;
      if (!lands) continue;
      const bool firm = on >= 0;  // a second place behind the edge
      wet = false;
      on = stand(floor.end);
      if (firm) break;
    }
    if (on >= 0 && !harmed(at, w.stands[size_t(on)].at))
      from.out.push_back({on, reach + kLeapCost, RtcwGait::kLeap, {}});
  }
  // What it costs him more to come down at `at` with no floor under the middle of him: from no
  // more than a corner of it he slides off before he goes on.
  float perched(sh::Vec3f at) const {
    const sh::Vec3f under = at + sh::Vec3f{0, 0, kMins.z};
    const RtcwTrace floor = ge::gen3::space_trace(
        r.space, w.ents.data(), under + sh::Vec3f{0, 0, 1}, kSole * -1.0f, kSole,
        under - sh::Vec3f{0, 0, kStep / 2}, slot, gc::kRtcwMaskPlayerSolid);
    return floor.fraction == 1 ? kPerchCost : 0;
  }
  // Up onto something a little way off, such as the next of a stack of crates: a jump over the gap
  // between, for what lies higher than the jump over a gap comes down on.
  void spring(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    if (slides || from.wet) return;
    const RtcwTrace up = sweep(at, at + sh::Vec3f{0, 0, kHop}, kTall);
    if (up.fraction < 1 || up.start_solid) return;
    const float each = sh::length(cell);
    for (int32_t cells = 2; float(cells) * each <= kSpring; ++cells) {
      sh::Vec3f to = snapped + cell * float(cells);
      to.z = up.end.z;
      if (sweep(up.end, to, kTall).fraction < 1) return;
      const RtcwTrace floor = sweep(to, to - sh::Vec3f{0, 0, kHop}, kTall);
      if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kFlat) continue;
      if (harmed(up.end, to)) return;
      wet = false;
      const float costs = float(cells) * each + kHopCost + perched(floor.end);
      from.out.push_back({stand(floor.end), costs, RtcwGait::kJump, {}});
      return;
    }
  }
  // Off a perch too narrow for a run, such as a railing, over a gap to a floor lower than it.
  void stride(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    if (slides || from.wet) return;
    const float each = sh::length(cell);
    for (int32_t cells = 2; float(cells) * each <= kStride; ++cells) {
      const sh::Vec3f to = snapped + cell * float(cells);
      if (sweep(at, to, kTall).fraction < 1) return;
      const RtcwTrace floor = sweep(to, to - sh::Vec3f{0, 0, kStrideDown}, kTall);
      if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kFlat) continue;
      if (at.z - floor.end.z < float(cells) * each / 2) return;  // too far for so short a drop
      if (harmed(at, floor.end)) return;
      const float costs = float(cells) * each + kFallCost + at.z - floor.end.z;
      wet = false;
      from.out.push_back({stand(floor.end), costs, RtcwGait::kStride, {}});
      return;
    }
  }
  // Up from `at` in deep water to its top, `at` then where he floats; false under a roof.
  bool rise(sh::Vec3f& at) {
    const sh::Vec3f up = sweep(at, at + sh::Vec3f{0, 0, kDeepest}, kTall).end;
    const float top = surface_over(at);
    if (top == at.z || up.z < top - kAfloat) return false;
    at.z = top - kAfloat;
    return true;
  }
  // From the top of the water straight down to its floor.
  void dive(RtcwStand& from) {
    const RtcwTrace floor = sweep(from.at, from.at - sh::Vec3f{0, 0, kDeepest}, kTall);
    if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kFlat) return;
    if (!rtcw_way_swims(r, floor.end) || harmed(from.at, floor.end)) return;
    wet = false;
    from.out.push_back(
        {stand(floor.end), (from.at.z - floor.end.z) * kDiveCost, RtcwGait::kSwim, {}});
  }
  // Up through deep water beside a wall to the first way on over it, such as a sluice.
  void swim_up(sh::Vec3f at, sh::Vec3f step, RtcwStand& from) {
    for (int32_t cells = 1; float(cells) * kCell < kDeepest; ++cells) {
      const float up = float(cells) * kCell;
      const sh::Vec3f high = at + sh::Vec3f{0, 0, up};
      if (!rtcw_way_swims(r, high) || sweep(at, high, kTall).fraction < 1) return;
      const RtcwTrace on = sweep(high, high + step, kTall);
      if (on.start_solid || on.fraction < 1) continue;
      const RtcwTrace floor = sweep(on.end, on.end - sh::Vec3f{0, 0, kCell * 2}, kTall);
      if (floor.fraction == 1 || floor.start_solid || harmed(at, on.end)) continue;
      from.out.push_back({stand(floor.end), up, RtcwGait::kSwim, {}});
      return;
    }
  }
  // Off a deep edge with a jump from where he stands, to a floor far below that begins further
  // out than where he would drop.
  void jump_off(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    constexpr float kOff = 190, kFlies = 160, kGravity = 800, kRises = 45, kRiseSeconds = 0.34f;
    const sh::Vec3f top = sweep(at, at + sh::Vec3f{0, 0, kRises}, kTall).end;
    if (slides || top.z < at.z + kRises - 1) return;
    const float each = sh::length(cell);
    float before = top.z;  // the floor a cell nearer: he needs room for more than one foot
    for (int32_t cells = 2; float(cells) * each <= kOff; ++cells) {
      const float falls = std::max(float(cells) * each / kFlies - kRiseSeconds, 0.0f);
      sh::Vec3f to = snapped + cell * float(cells);
      to.z = top.z - kGravity * 0.5f * falls * falls;
      if (at.z - to.z < kDeep) continue;
      if (sweep(top, to, kTall).fraction < 1) return;
      const RtcwTrace floor = sweep(to, {to.x, to.y, at.z - kHurts}, kTall);
      if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kNearlySteep) continue;
      if (std::fabs(std::exchange(before, floor.end.z) - floor.end.z) > kStep / 2) continue;
      if (harmed(top, to) || harmed(to, floor.end)) return;
      wet = false;
      from.out.push_back({stand(floor.end), kLeapCost + at.z - floor.end.z, RtcwGait::kLeap, {}});
      return;
    }
  }
  // Whether it goes deep down, or steeply, a few steps off: at a run he goes further than he means.
  bool nears(sh::Vec3f at) {
    sh::Vec3f down;
    brink = false;
    for (const sh::Vec3f way : {sh::Vec3f{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}})
      if (over(at, at + way * (kCell * 3), kStep, kTall, down) || brink)
        if (brink || (steep && down.z < at.z)) return true;
    return false;
  }
  // Where his box, let go of over the edge at `at` towards `dir`, comes down a ladder: true with
  // its foot, when there is a ladder under the edge all the way and nothing in between.
  bool rungs(sh::Vec3f at, sh::Vec3f dir, sh::Vec3f& foot) {
    bool room = true;
    for (int32_t i = 0; i < kOuts && room; ++i)
      if (rungs_out(at, dir, kLeastOut + float(i) * kOutStep, foot, room)) return true;
    return false;
  }
  // The same, let go of `out` from `at`: a shaft may be only a few units deeper than he is. `room`
  // is whether he gets that far out, for where he does not he gets no farther either.
  bool rungs_out(sh::Vec3f at, sh::Vec3f dir, float out, sh::Vec3f& foot, bool& room) {
    const RtcwTrace over = sweep(at, at + dir * out, kTall);
    room = over.fraction == 1;
    if (!room) return false;
    const sh::Vec3f off = over.end;
    const auto rung = [&](sh::Vec3f hangs) {
      const RtcwTrace face = sweep(hangs, hangs - dir * (kCell * 3), kTall);
      return !face.start_solid && face.fraction < 1 &&
             (face.surface_flags & gc::kRtcwSurfLadder) != 0;
    };
    if (!rung(off - sh::Vec3f{0, 0, kUnderEdge})) return false;
    const RtcwTrace down =
        sweep(off, off - sh::Vec3f{0, 0, kLadderRise * float(kLadderRungs)}, kTall);
    foot = down.end;
    return down.fraction < 1 && !down.start_solid && down.normal.z >= kFlat &&
           off.z - foot.z > kUnderEdge && rung(foot + sh::Vec3f{0, 0, kUnderEdge});
  }
  // Over the edge towards `dir` and down the ladder under it. A shaft may be no wider than he is,
  // so the spot on the edge to let himself down from is found to the unit, in the middle of those
  // that serve, and is a place of its own.
  void descend(sh::Vec3f at, sh::Vec3f dir, RtcwStand& from) {
    const sh::Vec3f side{dir.y, dir.x, 0};
    sh::Vec3f foot;
    int32_t least = kCellHalf + 1, most = -least;
    for (int32_t aside = -kCellHalf; aside <= kCellHalf; ++aside)
      if (rungs(at + side * float(aside), dir, foot)) {
        least = std::min(least, aside);
        most = aside;
      }
    if (most < least) return;
    RtcwStand lip;
    lip.at = at + side * (float(least + most) * 0.5f);
    if (!rungs(lip.at, dir, foot)) return;
    lip.felt = true;
    lip.out.push_back({stand(foot), (at.z - foot.z) * kDownCost, RtcwGait::kDescend, {}});
    from.out.push_back({int32_t(w.stands.size()), kCell, RtcwGait::kWalk, {}});
    w.stands.push_back(std::move(lip));
  }
  // A gap no wider than he is, that no cell's middle lies in: he goes on along it, straight, from
  // where he is.
  void squeeze(RtcwStand& from) {
    for (int32_t way = 0; way < 4; ++way) {
      const float ahead = way % 2 == 0 ? kCell : -kCell;
      const sh::Vec3f to = from.at + (way < 2 ? sh::Vec3f{ahead, 0, 0} : sh::Vec3f{0, ahead, 0});
      sh::Vec3f down;
      if (over(from.at, to, kStep, kTall, down) && !steep && from.at.z - down.z <= kStep)
        from.out.push_back({stand(down), kCell, wet ? RtcwGait::kSwim : RtcwGait::kWalk, {}});
    }
  }
  // From a stand he found no way on from: a pace or less to the side, then straight on through a
  // gap so narrow that it lies between two rows of cells. Whether there is one.
  bool slip(int32_t index) {
    const sh::Vec3f at = w.stands[size_t(index)].at;
    for (int32_t way = 0; way < 4; ++way) {
      const float ahead = way % 2 == 0 ? kCell : -kCell;
      const sh::Vec3f on = way < 2 ? sh::Vec3f{ahead, 0, 0} : sh::Vec3f{0, ahead, 0};
      const sh::Vec3f across = way < 2 ? sh::Vec3f{0, 1, 0} : sh::Vec3f{1, 0, 0};
      for (const float side : kASide) {
        sh::Vec3f beside, there;
        if (!over(at, at + across * side, kStep, kTall, beside) || steep) continue;
        there = beside;
        for (int32_t cells = 1; cells <= kSlips; ++cells) {
          const sh::Vec3f from = there;
          if (!over(from, beside + on * float(cells), kStep, kTall, there) || steep || wet) break;
          sh::Vec3f back;
          // Through it once he has room to step back into the row he came from.
          if (over(at, at + on * float(cells), kStep, kTall, back) ||
              !over(there, there - across * side, kStep, kTall, back) || cells == 1)
            continue;
          const auto begins = int32_t(w.stands.size());
          w.stands.push_back({.at = beside, .felt = true, .narrow = true, .out = {}});
          w.stands.push_back({.at = there, .narrow = true, .out = {}});
          const float far = float(cells) * kCell * kCrouchCost;
          w.stands[size_t(begins)].out.push_back({begins + 1, far, RtcwGait::kWalk, {}});
          w.stands[size_t(index)].out.push_back({begins, std::fabs(side), RtcwGait::kWalk, {}});
          return true;
        }
      }
    }
    return false;
  }
  void feel(int32_t index) {
    doubt = brink = false;
    RtcwStand from;
    from.at = w.stands[size_t(index)].at;
    slides = from.steep = w.stands[size_t(index)].steep;
    from.wet = w.stands[size_t(index)].wet;
    const bool swims = rtcw_way_swims(r, from.at);
    const sh::Vec3f snapped{std::round(from.at.x / kCell) * kCell,
                            std::round(from.at.y / kCell) * kCell, from.at.z};
    for (int32_t way = 0; way < 9; ++way) {
      const int32_t column = way % 3 - 1, row = way / 3 - 1;
      const auto dx = float(column), dy = float(row);
      const sh::Vec3f to = snapped + sh::Vec3f{dx * kCell, dy * kCell, 0};
      const float far = sh::length({to.x - from.at.x, to.y - from.at.y, 0});
      if (far == 0) continue;
      const bool aside = way != 4;  // the middle of his own cell is not a way to leap
      sh::Vec3f down;
      const size_t known = from.out.size();
      if (over(from.at, to, kStep, kTall, down)) {
        const bool falls = from.at.z - down.z > kStep || steep;
        const float fell = from.at.z - down.z;
        if (fell > kDeep && aside) jump_off(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
        if (nearly && fell > kDeep) continue;  // it would throw him to the side
        const float costs = kFallCost + fell + (fell > kHurts && !wet ? kHurtCost : 0);
        const float walked = far * (nearly ? kSteepCost : wet ? kSwimCost : 1.0f);
        const RtcwGait level = wet ? RtcwGait::kSwim : RtcwGait::kWalk;
        const bool sheer = steep;
        from.out.push_back({stand(down, steep),
                            walked + (falls ? costs : 0),
                            falls ? RtcwGait::kFall : level,
                            {}});
        if (aside && fell > kStep) spring(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
        if (aside && fell > kStrideDown)
          stride(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
        if (aside && (fell > kStep || sheer))
          leap(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
      } else if (over(from.at, to, kSkim, kLow, down) || over(from.at, to, kStep, kLow, down)) {
        from.out.push_back({stand(down, steep), far * kCrouchCost, RtcwGait::kCrouch, {}});
      } else if (over(from.at, to, kHop, kTall, down) || over(from.at, to, kHop, kLow, down)) {
        from.out.push_back(
            {stand(down, steep), far + kHopCost + perched(down), RtcwGait::kJump, {}});
      } else if (aside) {
        wet = false;
        if (dx == 0 || dy == 0) climb(from.at, {dx, dy, 0}, from);
        if ((dx == 0 || dy == 0) && swims) swim_up(from.at, {dx * kCell, dy * kCell, 0}, from);
        leap(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
      }
      // A ladder under the edge, whatever else the edge may be got over by.
      const auto level = [](const RtcwWayOut& o) {
        return o.gait == RtcwGait::kWalk || o.gait == RtcwGait::kSwim;
      };
      wet = false;
      const bool flat = from.out.size() > known && level(from.out[known]);
      if (!flat && (dx == 0 || dy == 0)) descend(from.at, {dx, dy, 0}, from);
    }
    if (from.out.empty()) squeeze(from);
    // Beside a wall or a brink he goes only when there is no room to keep clear of it.
    const auto walks = std::ranges::count(from.out, RtcwGait::kWalk, &RtcwWayOut::gait);
    if (walks < 8 && !from.wet)
      for (RtcwWayOut& out : from.out) out.cost += brink ? kBrinkCost : kEdgeCost;
    if (swims && !from.wet)
      for (RtcwWayOut& out : from.out) out.cost *= kDiveCost;
    if (from.wet) dive(from);
    if (sh::Vec3f top = from.at; swims && !from.wet && rise(top) && top.z - from.at.z > kStep) {
      wet = true;  // to the air, wherever there is some over him
      from.out.push_back({stand(top), top.z - from.at.z, RtcwGait::kSwim, {}});
    }
    if (!brink && nears(from.at)) {
      for (RtcwWayOut& out : from.out) out.cost += kNearBrinkCost;
      brink = true;
    }
    for (RtcwWayOut& out : from.out) {
      const sh::Vec3f there = w.stands[size_t(out.to)].at;
      if (!on_plate(there, kPlateNear * 2)) continue;
      const bool treads = on_plate(there) || on_plate((from.at + there) * 0.5f);  // or its corner
      out.cost += treads ? kPlateCost : kByPlateCost;
    }
    from.felt = true;
    from.brink = brink;
    ++w.felt;
    if (doubt) w.doubted.push_back(index);
    w.stands[size_t(index)] = std::move(from);
  }
};

// Whether the player can have `door` opened from where it stands: it is locked to nobody, or to
// what names it and an unseen use area that does lies against it. One that stands open is a wall
// where it stands.
bool leaf_opens(const RtcwGameRules& r, const RtcwDoorPart& door) {
  if (rtcw_stands_open(r, door)) return false;
  if (door.key != kRtcwDoorKeyNamed) return door.key != kRtcwDoorKeyLocked;
  const RtcwShared& box = r.game.ents[size_t(door.entity)].r;
  const sh::Vec3f wide{kUseNear, kUseNear, kUseNear};
  const sh::Vec3f lo = box.absmin - wide, hi = box.absmax + wide;
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.class_name != "func_invisible_user" || e.target != door.name) continue;
    const RtcwShared& area = r.game.ents[size_t(e.number)].r;
    if (area.absmax.x >= lo.x && area.absmin.x <= hi.x && area.absmax.y >= lo.y &&
        area.absmin.y <= hi.y && area.absmax.z >= lo.z && area.absmin.z <= hi.z)
      return true;
  }
  return false;
}

// The level's entities with what opens, breaks or moves out of the way left out.
void leave_out(const RtcwGameRules& r, std::vector<RtcwEnt>& ents) {
  ents = r.game.ents;
  for (size_t i = 0; i < ents.size(); ++i) {
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, int32_t(i));
    if (i < size_t(kRtcwGameClients) || (door != nullptr && rtcw_way_leaf(r, *door) != nullptr) ||
        (r.game.sp[i].class_name == "func_explosive" && rtcw_way_breaks(r, int32_t(i))))
      ents[i].r.contents = 0;
  }
}

// Its ways out are felt out anew, from where he then stands.
void doubt_of(RtcwStand& s) {
  s.felt = false;
  s.shaky = true;
}

// What a thing's going from one place to another was ground at, or was a wall, is felt out anew.
void follow_movers(const RtcwGameRules& r, RtcwWays& ways) {
  const bool first = ways.stood.empty();
  ways.stood.resize(r.game.ents.size());
  for (size_t i = size_t(kRtcwGameClients); i < r.game.ents.size(); ++i) {
    const RtcwShared& box = r.game.ents[i].r;
    if (!box.linked || (box.contents & gc::kRtcwSolid) == 0) continue;
    auto& [foot, angles] = ways.stood[i];
    const sh::Vec3f gone = foot - box.absmin;
    if (!first && sh::length(gone) < 1 && sh::length(angles - box.angles) < kTurned) continue;
    foot = box.absmin;
    angles = box.angles;
    if (first || rtcw_door_of(r.door_parts, int32_t(i)) != nullptr) continue;
    const auto within = [&](sh::Vec3f at) {
      return at.x > box.absmin.x - kReach && at.x < box.absmax.x + kReach &&
             at.y > box.absmin.y - kReach && at.y < box.absmax.y + kReach &&
             at.z > box.absmin.z - kReach && at.z < box.absmax.z + kReach;
    };
    for (RtcwStand& s : ways.stands)
      if (s.felt && (within(s.at) || within(s.at - gone))) doubt_of(s);
  }
}

// Whether his box at `at`, or anywhere over it up to `top` (a fall's or a climb's height), meets
// the goal's.
bool meets(sh::Vec3f at, float top, sh::Vec3f lo, sh::Vec3f hi) {
  return at.x + 18 >= lo.x && at.x - 18 <= hi.x && at.y + 18 >= lo.y && at.y - 18 <= hi.y &&
         top + kTall >= lo.z && at.z - 24 <= hi.z;
}

// The cheapest way from where the player is to a place `done` takes (given the foot and the top of
// the straight way up or down he comes there by), looked for first where `left` says least is left
// to go, no dearer than `most`. One who is `weak` takes no fall that hurts.
// With none, and no more than a small place he can get about in, `shut_in` gets the stands of it.
template <class Done, class Left>
std::vector<RtcwWayPoint> search_once(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                      float most, bool weak, const Done& done, const Left& left,
                                      std::vector<int32_t>& shut_in) {
  leave_out(r, ways.ents);
  if (ways.plates.empty())
    for (const RtcwSpEntity& e : r.game.sp)
      if (e.spawn == kRtcwSpawnFuncButton && (e.spawnflags & kBySteps) != 0)
        ways.plates.emplace_back(r.game.ents[size_t(e.number)].r.absmin,
                                 r.game.ents[size_t(e.number)].r.absmax);
  follow_movers(r, ways);
  if (r.game.level_time - ways.doubted_at > kDoubtMs) {
    for (const int32_t i : std::exchange(ways.doubted, {}))
      if (size_t(i) < ways.stands.size()) doubt_of(ways.stands[size_t(i)]);
    ways.doubted_at = r.game.level_time;
  }
  Feeler feeler{r, ways, slot};
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  RtcwStand start;
  start.at = {o[0], o[1], o[2]};
  if (rtcw_way_swims(r, start.at))
    start.wet = feeler.rise(start.at);
  else if (r.game.clients[size_t(slot)].ground_entity == gc::kRtcwEntityNone)
    start.at = feeler.sweep(start.at, start.at - sh::Vec3f{0, 0, kDrop}, kTall).end;
  // He starts between the cells: a place of his own, felt out anew each time.
  const auto first = int32_t(ways.stands.size());
  ways.stands.push_back(start);

  struct Reached {
    float cost = std::numeric_limits<float>::max();
    int32_t from = -1;
    RtcwGait gait = RtcwGait::kWalk;
    sh::Vec3f foot = {};
    float top = 0;
    sh::Vec3f in = {};
  };
  std::unordered_map<int32_t, Reached> reached;
  using Next = std::pair<float, int32_t>;
  std::priority_queue<Next, std::vector<Next>, std::greater<>> next;
  reached[first] = {0, -1, RtcwGait::kWalk, start.at, start.at.z, {}};
  next.emplace(left(start.at), first);
  int32_t at = -1;
  for (int32_t looked = 0; !next.empty() && looked < ways.most; ++looked) {
    const auto [guess, here] = next.top();
    next.pop();
    const float so_far = reached[here].cost;
    if (guess > so_far + left(ways.stands[size_t(here)].at) + 0.01f) continue;
    if (done(ways.stands[size_t(here)].at, reached[here].foot, reached[here].top)) {
      at = here;
      break;
    }
    if (!ways.stands[size_t(here)].felt) feeler.feel(here);
    for (const RtcwWayOut& out : ways.stands[size_t(here)].out) {
      Reached& there = reached[out.to];
      if (so_far + out.cost >= there.cost || so_far + out.cost > most) continue;
      const float fall = ways.stands[size_t(here)].at.z - ways.stands[size_t(out.to)].at.z;
      if (weak && fall > kHurts && out.gait != RtcwGait::kDescend &&
          !ways.stands[size_t(out.to)].wet)
        continue;
      const sh::Vec3f from = ways.stands[size_t(here)].at, to = ways.stands[size_t(out.to)].at;
      const bool rises = out.gait == RtcwGait::kClimb || out.gait == RtcwGait::kSwim;
      there = {so_far + out.cost,
               here,
               out.gait,
               rises ? from : to,
               out.gait == RtcwGait::kFall ? from.z : to.z,
               out.in};
      next.emplace(there.cost + left(ways.stands[size_t(out.to)].at), out.to);
    }
  }
  std::vector<RtcwWayPoint> way;
  for (; at >= 0; at = reached[at].from) {
    const RtcwStand& s = ways.stands[size_t(at)];
    way.push_back({s.at, reached[at].gait, s.brink, feeler.on_plate(s.at, kPlateNear * 2),
                   reached[at].in, s.narrow});
  }
  if (way.empty() && next.empty() && reached.size() < kShutIn)
    for (const auto& [stand, how] : reached)
      if (stand != first) shut_in.push_back(stand);
  std::ranges::sort(shut_in);
  std::reverse(way.begin(), way.end());
  // His own place goes unless the cells found it a use: nothing leads to it but this asking.
  if (ways.stands.size() == size_t(first) + 1) ways.stands.pop_back();
  return way;
}

// The same, and when he is shut in a small place, through a gap out of it he only just fits.
template <class Done, class Left>
std::vector<RtcwWayPoint> search(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, float most,
                                 bool weak, const Done& done, const Left& left) {
  std::vector<int32_t> shut_in;
  auto way = search_once(r, ways, slot, most, weak, done, left, shut_in);
  bool slips = false;
  for (const int32_t stand : shut_in) slips |= Feeler{r, ways, slot}.slip(stand);
  return slips ? search_once(r, ways, slot, most, weak, done, left, shut_in) : way;
}

}  // namespace

bool rtcw_stands_open(const RtcwGameRules& r, const RtcwDoorPart& door) {
  if (door.state == RtcwDoorState::kOpen) return true;
  const gc::RtcwTrajectory& turn = r.game.ents[size_t(door.entity)].s.apos;
  return door.stays_open && door.state == RtcwDoorState::kOpening &&
         r.game.level_time >= turn.time + turn.duration;
}

const RtcwDoorPart* rtcw_way_leaf(const RtcwGameRules& r, const RtcwDoorPart& door) {
  if (leaf_opens(r, door)) return &door;
  for (const RtcwDoorPart& leaf : r.door_parts.parts)
    if (leaf.entity != door.entity && leaf.lead == door.lead && leaf_opens(r, leaf)) return &leaf;
  return nullptr;
}

void rtcw_way_forget(RtcwWays& ways, sh::Vec3f at, float within) {
  for (RtcwStand& s : ways.stands)
    if (s.felt && sh::length(s.at - at) < within) doubt_of(s);
}

bool rtcw_way_air(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f at) {
  return Feeler{r, ways, slot}.rise(at);
}

std::vector<RtcwWayPoint> rtcw_way_find(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                        sh::Vec3f lo, sh::Vec3f hi, int32_t trigger,
                                        int32_t handled) {
  constexpr float kApart = 24;
  const sh::Vec3f middle = (lo + hi) * 0.5f;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f under{ps.mins[0], ps.mins[1], ps.mins[2]},
      over{ps.maxs[0], ps.maxs[1], ps.maxs[2]};
  // Somewhere on his fall to `at`, or on his way up to it, counts too.
  const auto touches = [&](sh::Vec3f at, float top) {
    const int steps = int(std::max(top - at.z, 0.0f) / kApart);
    for (int i = 0; i <= steps; ++i) {
      const sh::Vec3f there = at + sh::Vec3f{0, 0, float(i) * kApart};
      if (ge::gen3::space_contact_capsule(r.space, there + under, there + over,
                                          r.game.ents[size_t(trigger)]))
        return true;
    }
    return false;
  };
  const auto sees = [&](sh::Vec3f at) {
    const RtcwTrace line =
        ge::gen3::space_trace(r.space, r.game.ents.data(), at + sh::Vec3f{0, 0, kHeadUp}, {}, {},
                              middle, slot, gc::rtcw_mask_shot(true));
    return line.fraction == 1 || line.entity == handled;
  };
  const auto comes_by = [&](sh::Vec3f at, float top) {
    return meets(at, top, lo, hi) && (trigger < 0 || touches(at, top)) && (handled < 0 || sees(at));
  };
  const auto there = [&](sh::Vec3f at, sh::Vec3f foot, float top) {
    return comes_by(at, at.z) || comes_by(foot, top);
  };
  const auto left = [&](sh::Vec3f at) { return sh::length(middle - at); };
  constexpr float kAny = std::numeric_limits<float>::max();
  if (ps.stats[gc::kRtcwStatHealth] < kWeak)
    if (auto way = search(r, ways, slot, kAny, true, there, left); !way.empty()) return way;
  auto way = search(r, ways, slot, kAny, false, there, left);  // when no other leads there he falls
  if (way.empty() && handled >= 0) return rtcw_way_find(r, ways, slot, lo, hi, trigger);
  return way;
}

std::vector<RtcwWayPoint> rtcw_way_sight(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                         sh::Vec3f mark, int32_t entity, float clear, float most) {
  const auto sees = [&](sh::Vec3f at, sh::Vec3f, float) {
    const sh::Vec3f eye = at + sh::Vec3f{0, 0, kHeadUp};
    const float off = sh::length(mark - eye);
    if (off < clear || off > most) return false;
    const RtcwTrace line = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, mark,
                                                 slot, gc::rtcw_mask_shot(true));
    return line.fraction == 1 || line.entity == entity;
  };
  return search(r, ways, slot, std::numeric_limits<float>::max(), false, sees,
                [](sh::Vec3f) { return 0.0f; });
}

std::vector<RtcwWayPoint> rtcw_way_cover(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                         std::span<const sh::Vec3f> eyes, float most) {
  const auto hidden = [&](sh::Vec3f at, sh::Vec3f, float) {
    for (const sh::Vec3f eye : eyes)
      for (const float side : kSides) {
        // Seen past either shoulder, not only over the middle of him.
        sh::Vec3f along = at - eye;
        along.z = 0;
        sh::normalize(along);
        const sh::Vec3f to = at + sh::Vec3f{along.y * side, -along.x * side, kHeadUp};
        if (ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, to, slot,
                                  gc::kRtcwSolid)
                .fraction == 1)
          return false;
      }
    return true;
  };
  const bool weak = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] < kWeak;
  return search(r, ways, slot, most, weak, hidden, [](sh::Vec3f) { return 0.0f; });
}

}  // namespace shooters_edge::server
