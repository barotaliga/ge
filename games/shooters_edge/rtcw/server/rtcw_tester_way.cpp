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
bool rtcw_way_swims(const RtcwGameRules& r, sh::Vec3f at) {
  return (ge::gen3::space_point_contents(r.space, r.game.ents.data(), at, -1) &
          gc::kRtcwMaskWater) != 0;
}

namespace {

constexpr float kSkim = 1;  // under a beam there is no room for a step
constexpr float kCell = 12, kStep = 18, kHop = 49, kDrop = 360, kTall = 48, kLow = 24;
constexpr float kLadderRise = 16;
constexpr int32_t kLadderRungs = 64;
constexpr float kFlat = 0.7f;                   // the least a floor's normal points up
constexpr float kHurts = 230, kHurtCost = 300;  // a fall deeper than this costs health
constexpr int32_t kWeak = 60;                   // of his health: he takes no such fall
constexpr float kSheer = 0.3f;                  // and a slope's he slides down
constexpr float kSwimCost = 4;                  // times as dear as on dry ground
constexpr float kDeepest = 480;                 // water he rises through
constexpr float kHopCost = 60, kCrouchCost = 3, kFallCost = 40, kClimbCost = 2, kEdgeCost = 6,
                kBrinkCost = 24, kNearBrinkCost = 12;
constexpr int32_t kSlick = 0x2;
constexpr float kDeep = 64;  // a fall he had better not take unawares
constexpr int32_t kDoubtMs = 1000;
constexpr float kLeap = 136, kLeapCost = 150, kRunUp = 60,
                kSpring = 48;   // over a gap, and the run before it
constexpr float kUseNear = 16;  // an unseen use area this near a door is on it
constexpr float kHeadUp = 36;   // his head over his origin
constexpr std::array<float, 2> kSides = {-20, 20};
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
  int32_t stand(sh::Vec3f at, bool sheer = false) {
    const auto cell = [](float v, float size) { return int64_t(std::lround(v / size)) & 0xfffff; };
    const int64_t key = cell(at.x, kCell) << 40 | cell(at.y, kCell) << 20 | cell(at.z, kStep / 2);
    const auto [found, fresh] = w.by_cell.try_emplace(key, int32_t(w.stands.size()));
    if (fresh) w.stands.push_back({.at = at, .felt = false, .steep = sheer, .out = {}});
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
    if (floor.fraction == 1 || at.z - floor.end.z > kDeep) brink = true;
    if (floor.fraction == 1 || floor.start_solid || floor.normal.z < kSheer) return false;
    if ((floor.surface_flags & kSlick) != 0) return false;  // the top of a banister: he slides off
    if (harmed(up.end, across.end) || harmed(across.end, floor.end)) return false;
    down = floor.end;
    steep = floor.normal.z < kFlat;
    brink |= steep && down.z < at.z - kStep / 2;  // he would slide off
    return down.z - at.z <= (steep || slides ? -kSkim : rise);
  }
  void climb(sh::Vec3f at, sh::Vec3f dir, RtcwStand& from) {
    const RtcwTrace face = sweep(at, at + dir * kCell, kTall);
    if (face.fraction == 1 || (face.surface_flags & gc::kRtcwSurfLadder) == 0) return;
    for (int32_t rung = 1; rung < kLadderRungs; ++rung) {
      const float up = float(rung) * kLadderRise;
      const RtcwTrace rise = sweep(face.end, face.end + sh::Vec3f{0, 0, up}, kTall);
      if (rise.fraction < 1) return;
      const RtcwTrace on = sweep(rise.end, rise.end + dir * (kCell * 2), kTall);
      if (on.fraction < 1) continue;
      const RtcwTrace floor = sweep(on.end, on.end - sh::Vec3f{0, 0, kLadderRise + kStep}, kTall);
      if (floor.fraction == 1 || at.z - floor.end.z > kDeep) brink = true;
      if (floor.fraction == 1 || floor.start_solid) continue;
      from.out.push_back({stand(floor.end), up * kClimbCost, RtcwGait::kClimb});
      return;
    }
  }
  // Up through deep water beside a wall to the first way on over it, such as a sluice.
  void swim_up(sh::Vec3f at, sh::Vec3f step, RtcwStand& from) {
    for (float up = kCell; up < kDeepest; up += kCell) {
      const sh::Vec3f high = at + sh::Vec3f{0, 0, up};
      if (!rtcw_way_swims(r, high) || sweep(at, high, kTall).fraction < 1) return;
      const RtcwTrace on = sweep(high, high + step, kTall);
      if (on.start_solid || on.fraction < 1) continue;
      const RtcwTrace floor = sweep(on.end, on.end - sh::Vec3f{0, 0, kCell * 2}, kTall);
      if (floor.fraction == 1 || floor.start_solid || harmed(at, on.end)) continue;
      from.out.push_back({stand(floor.end), up, RtcwGait::kSwim});
      return;
    }
  }
  // Over a gap that begins at `at`, `cell` the step from one place to the next that way: a running
  // jump to the first floor about as high on its other side.
  void leap(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    const float each = sh::length(cell);
    sh::Vec3f down;
    if (slides || !over(at, at - cell * (kRunUp / each), kStep, kTall, down) || steep ||
        at.z - down.z > kStep)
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
      on = stand(floor.end);
      if (firm) break;
    }
    if (on >= 0 && !harmed(at, w.stands[size_t(on)].at))
      from.out.push_back({on, reach + kLeapCost, RtcwGait::kLeap});
  }
  // Up onto something a little way off, such as the next of a stack of crates: a jump over the gap
  // between, for what lies higher than the jump over a gap comes down on.
  void spring(sh::Vec3f at, sh::Vec3f snapped, sh::Vec3f cell, RtcwStand& from) {
    if (slides) return;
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
      from.out.push_back({stand(floor.end), float(cells) * each + kHopCost, RtcwGait::kJump});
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
  void feel(int32_t index) {
    doubt = brink = false;
    RtcwStand from;
    from.at = w.stands[size_t(index)].at;
    slides = from.steep = w.stands[size_t(index)].steep;
    const bool swims = rtcw_way_swims(r, from.at);
    const sh::Vec3f snapped{std::round(from.at.x / kCell) * kCell,
                            std::round(from.at.y / kCell) * kCell, from.at.z};
    for (int32_t way = 0; way < 9; ++way) {
      const int32_t column = way % 3 - 1, row = way / 3 - 1;
      const auto dx = float(column), dy = float(row);
      const sh::Vec3f to = snapped + sh::Vec3f{dx * kCell, dy * kCell, 0};
      const float far = sh::length({to.x - from.at.x, to.y - from.at.y, 0});
      if (far == 0) continue;
      const bool own = way == 4;  // the middle of his own cell: no way to jump to
      sh::Vec3f down;
      if (over(from.at, to, kStep, kTall, down)) {
        const bool falls = from.at.z - down.z > kStep || steep;
        const float fell = from.at.z - down.z;
        const float costs = kFallCost + fell + (fell > kHurts ? kHurtCost : 0);
        from.out.push_back({stand(down, steep), far + (falls ? costs : 0),
                            falls ? RtcwGait::kFall : RtcwGait::kWalk});
        if (fell > kStep && !own) spring(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
        if (fell > kHop && !own) leap(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
      } else if (over(from.at, to, kSkim, kLow, down) || over(from.at, to, kStep, kLow, down)) {
        from.out.push_back({stand(down, steep), far * kCrouchCost, RtcwGait::kCrouch});
      } else if (over(from.at, to, kHop, kTall, down) || over(from.at, to, kHop, kLow, down)) {
        from.out.push_back({stand(down, steep), far + kHopCost, RtcwGait::kJump});
      } else if (!own) {
        if (dx == 0 || dy == 0) climb(from.at, {dx, dy, 0}, from);
        if ((dx == 0 || dy == 0) && swims) swim_up(from.at, {dx * kCell, dy * kCell, 0}, from);
        leap(from.at, snapped, {dx * kCell, dy * kCell, 0}, from);
      }
    }
    // Beside a wall or a brink he goes only when there is no room to keep clear of it.
    const auto walks = std::ranges::count(from.out, RtcwGait::kWalk, &RtcwWayOut::gait);
    if (walks < 8)
      for (RtcwWayOut& out : from.out) out.cost += brink ? kBrinkCost : kEdgeCost;
    if (swims)
      for (RtcwWayOut& out : from.out) out.cost *= kSwimCost;
    if (!brink && nears(from.at)) {
      for (RtcwWayOut& out : from.out) out.cost += kNearBrinkCost;
      brink = true;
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
bool opens(const RtcwGameRules& r, const RtcwDoorPart& door) {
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

// Whether a gun or a touch breaks it; what only a charge brings down is a wall to him.
bool frail(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwBreakable& b : r.breaks.all)
    if (b.entity == entity) return b.gives_way || (!b.tough && b.by == RtcwBreakBy::kAnything);
  return false;
}

// The level's entities with what opens, breaks or moves out of the way left out.
void leave_out(const RtcwGameRules& r, std::vector<RtcwEnt>& ents) {
  ents = r.game.ents;
  for (size_t i = 0; i < ents.size(); ++i) {
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, int32_t(i));
    if (i < size_t(kRtcwGameClients) || (door != nullptr && opens(r, *door)) ||
        (r.game.sp[i].class_name == "func_explosive" && frail(r, int32_t(i))))
      ents[i].r.contents = 0;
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
// to go, no dearer than `most`.
template <class Done, class Left>
std::vector<RtcwWayPoint> search(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, float most,
                                 const Done& done, const Left& left) {
  leave_out(r, ways.ents);
  if (r.game.level_time - ways.doubted_at > kDoubtMs) {
    for (const int32_t i : std::exchange(ways.doubted, {}))
      if (size_t(i) < ways.stands.size()) ways.stands[size_t(i)].felt = false;
    ways.doubted_at = r.game.level_time;
  }
  Feeler feeler{r, ways, slot};
  const bool weak = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] < kWeak;
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  RtcwStand start;
  start.at = {o[0], o[1], o[2]};
  if (r.game.clients[size_t(slot)].ground_entity == gc::kRtcwEntityNone)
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
  };
  std::unordered_map<int32_t, Reached> reached;
  using Next = std::pair<float, int32_t>;
  std::priority_queue<Next, std::vector<Next>, std::greater<>> next;
  reached[first] = {0, -1, RtcwGait::kWalk, start.at, start.at.z};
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
      if (weak && fall > kHurts) continue;
      const sh::Vec3f from = ways.stands[size_t(here)].at, to = ways.stands[size_t(out.to)].at;
      const bool rises = out.gait == RtcwGait::kClimb || out.gait == RtcwGait::kSwim;
      there = {so_far + out.cost, here, out.gait, rises ? from : to,
               out.gait == RtcwGait::kFall ? from.z : to.z};
      next.emplace(there.cost + left(ways.stands[size_t(out.to)].at), out.to);
    }
  }
  std::vector<RtcwWayPoint> way;
  for (; at >= 0; at = reached[at].from) {
    const RtcwStand& s = ways.stands[size_t(at)];
    way.push_back({s.at, reached[at].gait, s.brink});
  }
  std::reverse(way.begin(), way.end());
  // His own place goes unless the cells found it a use: nothing leads to it but this asking.
  if (ways.stands.size() == size_t(first) + 1) ways.stands.pop_back();
  return way;
}

}  // namespace

bool rtcw_stands_open(const RtcwGameRules& r, const RtcwDoorPart& door) {
  if (door.state == RtcwDoorState::kOpen) return true;
  const gc::RtcwTrajectory& turn = r.game.ents[size_t(door.entity)].s.apos;
  return door.stays_open && door.state == RtcwDoorState::kOpening &&
         r.game.level_time >= turn.time + turn.duration;
}

void rtcw_way_forget(RtcwWays& ways, sh::Vec3f at, float within) {
  for (RtcwStand& s : ways.stands)
    if (s.felt && sh::length(s.at - at) < within) s.felt = false;
}

std::vector<RtcwWayPoint> rtcw_way_find(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                        sh::Vec3f lo, sh::Vec3f hi) {
  const sh::Vec3f middle = (lo + hi) * 0.5f;
  return search(
      r, ways, slot, std::numeric_limits<float>::max(),
      [&](sh::Vec3f at, sh::Vec3f foot, float top) {
        return meets(at, at.z, lo, hi) || meets(foot, top, lo, hi);
      },
      [&](sh::Vec3f at) { return sh::length(middle - at); });
}

std::vector<RtcwWayPoint> rtcw_way_sight(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                         sh::Vec3f mark, int32_t entity, float clear) {
  const auto sees = [&](sh::Vec3f at, sh::Vec3f, float) {
    const sh::Vec3f eye = at + sh::Vec3f{0, 0, kHeadUp};
    if (sh::length(mark - eye) < clear) return false;
    const RtcwTrace line = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, mark,
                                                 slot, gc::rtcw_mask_shot(true));
    return line.fraction == 1 || line.entity == entity;
  };
  return search(r, ways, slot, std::numeric_limits<float>::max(), sees,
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
  return search(r, ways, slot, most, hidden, [](sh::Vec3f) { return 0.0f; });
}

}  // namespace shooters_edge::server
