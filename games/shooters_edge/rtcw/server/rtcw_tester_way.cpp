// The campaign's level handed to the shared way search, and what is asked of it
// (rtcw_tester_way.hpp).
//
// ge:summary The campaign's sweeps, doors, traps and moving brushes for the shared way search
// ge:keywords rtcw tester way-finding way_level sweep zone thing door trap lava
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_way.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {
namespace {

using sb::WayPose;
using sb::WayZoneKind;

constexpr float kUseNear = 16;     // an unseen use area this near a door is on it
constexpr int32_t kRealHarm = 50;  // a place that takes this at a touch is a wall while it does
constexpr int32_t kBySteps = 8;    // a button's spawnflag: it is pressed by who touches it
constexpr int32_t kSlick = 0x2;    // the top of a banister: he slides off
constexpr float kDoorSeconds = 1, kBreakSeconds = 1;
constexpr float kPlateSeconds = 4;  // a step on what it sets off, that nobody asked for
constexpr float kPlateWide = 6, kPlateHigh = 16;  // about it, where his foot may touch
constexpr float kHalfWide = 18;                   // his body, from its middle to its side
constexpr float kPlaceApart = 8.5f;  // from a place of the search's to the nearest, at the most
constexpr float kUpToAir = 480;      // water he rises through
constexpr float kSprints = gc::kRtcwSprintSpeedScale / gc::kRtcwRunSpeedScale;
constexpr float kAfloat = 14;              // his origin under the water's top, afloat
constexpr int32_t kFieldThings = 1 << 16;  // a field's number among what may change

// What coming down from a height takes of his health, with a little to spare before the first of
// it: he may go off the edge with a hop.
struct Fall {
  float from, takes;
};
constexpr std::array<Fall, 5> kFalls = {{{481, 1000}, {419, 50}, {362, 25}, {300, 15}, {230, 10}}};
float fall_harm(float height) {
  for (const Fall& f : kFalls)
    if (height >= f.from) return f.takes;
  return 0;
}

// The level as the search's callbacks see it.
struct Asked {
  const RtcwGameRules* r = nullptr;
  const RtcwWays::Known* known = nullptr;
  int32_t slot = 0;
  int32_t trigger = -1, handled = -1;  // what he must touch at the way's end, and see
  // The lines a shot or a look goes: to this point of the entity, or from these eyes.
  int32_t marked = -1;
  sh::Vec3f mark{};
  float room = 0;  // clear over and under such a line
  std::span<const sh::Vec3f> eyes{};
};

// Out of sight with this much to spare to either side: he never stands quite where he was sent.
constexpr float kOutOfSight = 20;

// A line somebody looks along, over the level as it stands: nothing is left out of it.
bool looks(const Asked& a, sh::Vec3f from, sh::Vec3f to, sb::WayTouch& out) {
  const bool aims = a.marked >= 0 && to == a.mark;
  if (!aims && std::ranges::find(a.eyes, from) == a.eyes.end()) return false;
  const auto line = [&](sh::Vec3f start, sh::Vec3f end) {
    return ge::gen3::space_trace(a.r->space, a.r->game.ents.data(), start, {}, {}, end, a.slot,
                                 aims ? gc::rtcw_mask_shot(true) : gc::kRtcwSolid);
  };
  RtcwTrace met = line(from, to);
  // Not one that only just grazes past something: his fire strays.
  for (const float off : {-a.room, a.room})
    if (aims && a.room > 0 && met.entity == a.marked) {
      const sh::Vec3f over{0, 0, off};
      met = line(from + over, to + over);
    }
  if (!aims) {
    sh::Vec3f past{from.y - to.y, to.x - from.x, 0};
    sh::normalize(past);
    for (const float off : {-kOutOfSight, kOutOfSight})
      if (met.fraction < 1) met = line(from, to + past * off);
  }
  out.share = aims && met.entity == a.marked ? 1 : met.fraction;
  out.at = met.end;
  return true;
}

sb::WayTouch sweep(const void* ctx, sh::Vec3f from, sh::Vec3f to, WayPose pose, bool barred_open) {
  const Asked& a = *static_cast<const Asked*>(ctx);
  sb::WayTouch out;
  if (pose == WayPose::point && looks(a, from, to, out)) return out;
  const sb::WayWalker& body = rtcw_way_body();
  const RtcwEnt* ents = (barred_open ? a.known->unbarred : a.known->ents).data();
  sh::Vec3f top = body.maxs;
  if (pose == WayPose::low) top.z = body.low_top;
  const RtcwTrace met = pose == WayPose::point
                            ? ge::gen3::space_trace(a.r->space, ents, from, {}, {}, to, a.slot,
                                                    gc::kRtcwMaskPlayerSolid)
                            : ge::gen3::space_trace_capsule(a.r->space, ents, from, body.mins, top,
                                                            to, a.slot, gc::kRtcwMaskPlayerSolid);
  out.inside = met.start_solid || met.all_solid;
  out.share = out.inside ? 0 : met.fraction;
  out.at = out.inside ? from : met.end;
  if (met.fraction == 1) return out;
  out.normal = met.normal;
  out.rungs = (met.surface_flags & gc::kRtcwSurfLadder) != 0;
  out.slick = (met.surface_flags & kSlick) != 0;
  return out;
}

sb::WayLiquid liquid(const void* ctx, sh::Vec3f p) {
  const Asked& a = *static_cast<const Asked*>(ctx);
  const int32_t in = ge::gen3::space_point_contents(a.r->space, a.known->ents.data(), p, a.slot);
  if ((in & (gc::kRtcwLava | gc::kRtcwSlime)) != 0) return sb::WayLiquid::burning;
  return (in & gc::kRtcwWater) != 0 ? sb::WayLiquid::water : sb::WayLiquid::none;
}

// Whether a body at the way's end touches the trigger's own shape and sees the switch.
bool comes_by(const void* ctx, sh::Vec3f at, WayPose pose) {
  const Asked& a = *static_cast<const Asked*>(ctx);
  const sb::WayWalker& body = rtcw_way_body();
  sh::Vec3f top = body.maxs;
  if (pose == WayPose::low) top.z = body.low_top;
  if (a.trigger >= 0 && !ge::gen3::space_contact_capsule(a.r->space, at + body.mins, at + top,
                                                         a.r->game.ents[size_t(a.trigger)]))
    return false;
  if (a.handled < 0) return true;
  const RtcwShared& box = a.r->game.ents[size_t(a.handled)].r;
  const RtcwTrace line =
      ge::gen3::space_trace(a.r->space, a.r->game.ents.data(), at + sh::Vec3f{0, 0, body.eyes}, {},
                            {}, (box.absmin + box.absmax) * 0.5f, a.slot, gc::rtcw_mask_shot(true));
  return line.fraction == 1 || line.entity == a.handled;
}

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

// Something else about a brush than its box that changes what it stops.
int32_t state_of(const RtcwShared& box, WayZoneKind kind, bool zoned) {
  int32_t state = zoned ? int32_t(kind) + 1 : 0;
  for (int i = 0; i < 3; ++i) state = state * 1009 + int32_t(std::lround(box.angles[i] * 8));
  return state;
}

// Whether it swings over a place that hurts now and then: he waits for it and goes by, and no way
// leads round it.
bool swings(const RtcwGameRules& r, const RtcwShared& box) {
  if (sh::length({box.angles[0], box.angles[1], box.angles[2]}) == 0) return false;
  return std::ranges::any_of(r.switches.all, [&](const RtcwSwitch& s) {
    if (r.game.sp[size_t(s.entity)].spawn != kRtcwSpawnTriggerHurt) return false;
    const RtcwShared& hurt = r.game.ents[size_t(s.entity)].r;
    for (const int k : {0, 1, 2})
      if (hurt.absmin[k] > box.absmax[k] || hurt.absmax[k] < box.absmin[k]) return false;
    return true;
  });
}

// The level's brushes, each as what it is to him: a wall, what gives way, or what is shut.
void read_brushes(const RtcwGameRules& r, RtcwWays::Known& k) {
  k.ents = r.game.ents;
  const auto gone = [](std::vector<RtcwEnt>& all, size_t i) { all[i].r.contents = 0; };
  for (size_t i = 0; i < size_t(kRtcwGameClients); ++i) gone(k.ents, i);
  k.unbarred = k.ents;
  for (size_t i = size_t(kRtcwGameClients); i < k.ents.size(); ++i) {
    const RtcwShared& box = r.game.ents[i].r;
    if (!box.linked || (box.contents & gc::kRtcwMaskPlayerSolid) == 0) continue;
    const auto n = int32_t(i);
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, n);
    if (door == nullptr && swings(r, box)) {
      gone(k.ents, i);
      gone(k.unbarred, i);
      continue;
    }
    const bool breakable = r.game.sp[i].class_name == "func_explosive";
    const bool open = door != nullptr && rtcw_stands_open(r, *door);
    const bool gives =
        door != nullptr ? rtcw_way_leaf(r, *door) != nullptr : breakable && rtcw_way_breaks(r, n);
    const bool zoned = gives || breakable || (door != nullptr && !open);
    const WayZoneKind kind = gives ? WayZoneKind::open : WayZoneKind::bar;
    if (gives) gone(k.ents, i);
    if (zoned) gone(k.unbarred, i);
    if (zoned)
      k.zones.push_back(
          {box.absmin, box.absmax, door != nullptr ? kDoorSeconds : kBreakSeconds, n, kind});
    k.things.push_back({n, box.absmin, box.absmax, state_of(box, kind, zoned)});
  }
}

// What a step on it sets off, and what hurts.
void read_risks(const RtcwGameRules& r, RtcwWays::Known& k) {
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.spawn != kRtcwSpawnFuncButton || (e.spawnflags & kBySteps) == 0) continue;
    const RtcwShared& box = r.game.ents[size_t(e.number)].r;
    const sh::Vec3f wide{kPlateWide, kPlateWide, kPlateHigh};
    k.zones.push_back(
        {box.absmin - wide, box.absmax + wide, kPlateSeconds, e.number, WayZoneKind::risk});
  }
  for (const RtcwSwitch& s : r.switches.all) {
    const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
    const RtcwShared& box = r.game.ents[size_t(s.entity)].r;
    if (e.spawn != kRtcwSpawnTriggerHurt || e.damage < kRealHarm || !box.linked) continue;
    if (s.on)
      k.zones.push_back({box.absmin, box.absmax, sb::kWayNever, s.entity, WayZoneKind::risk});
    k.things.push_back({kFieldThings + s.entity, box.absmin, box.absmax, s.on ? 1 : 0});
  }
}

// The level as it stands now.
sb::WayLevel level_of(const Asked& a, RtcwWays::Known& k) {
  k.zones.clear();
  k.things.clear();
  read_brushes(*a.r, k);
  read_risks(*a.r, k);
  sb::WayLevel level;
  level.ctx = &a;
  level.sweep = sweep;
  level.liquid = liquid;
  level.zones = k.zones;
  level.things = k.things;
  return level;
}

sb::Way ask(const Asked& a, RtcwWays& ways, sb::WayGoal goal) {
  RtcwWays::Known& k = *ways.known;
  const gc::RtcwPlayerState& ps = a.r->game.clients[size_t(a.slot)];
  goal.most_s /= kSprints;
  sb::Way way = k.search.find(level_of(a, k), {ps.origin[0], ps.origin[1], ps.origin[2]}, goal,
                              float(ps.stats[gc::kRtcwStatHealth]));
  way.seconds *= kSprints;
  return way;
}

}  // namespace

const sb::WayWalker& rtcw_way_body() {
  static const sb::WayWalker body = [] {
    sb::WayWalker b;
    b.mins = {-18, -18, -24};
    b.maxs = {18, 18, 48};
    b.low_top = 24;
    b.eyes = 40;
    b.sure_floor = 0.8f;
    b.jump_onto = 56;
    // He leaps at a sprint and does all else at a run: every speed is told as much higher, so that
    // one way weighs against another as it takes him, and a way's seconds are put right after.
    b.run = kRtcwRun * kSprints;
    b.low = 80 * kSprints;
    b.climb = 230 * kSprints;
    b.swim = 128 * kSprints;
    b.run_up = 64;
    b.waist = 8;
    b.air_s = 1000;  // no way is too long a dive: he rises for a breath on the way (rtcw_way_air)
    b.afloat = kAfloat;
    b.fall_harm = fall_harm;
    return b;
  }();
  return body;
}

bool rtcw_way_breaks(const RtcwGameRules& r, int32_t entity) {
  for (const RtcwBreakable& b : r.breaks.all)
    if (b.entity == entity && b.state == RtcwBreakState::kWhole)
      return b.gives_way || (!b.tough && b.by == RtcwBreakBy::kAnything);
  return false;
}

bool rtcw_way_swims(const RtcwGameRules& r, sh::Vec3f at) {
  at.z += rtcw_way_body().waist;
  return (ge::gen3::space_point_contents(r.space, r.game.ents.data(), at, -1) &
          gc::kRtcwMaskWater) != 0;
}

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
  const sh::Vec3f wide{within, within, within};
  ways.known->memory.forget(at - wide, at + wide);
}

bool rtcw_way_air(const RtcwGameRules& r, int32_t slot, sh::Vec3f at) {
  const sb::WayWalker& body = rtcw_way_body();
  const auto up = [&](sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs) {
    return ge::gen3::space_trace(r.space, r.game.ents.data(), from, mins, maxs,
                                 from + sh::Vec3f{0, 0, kUpToAir}, slot, gc::kRtcwMaskPlayerSolid)
        .end;
  };
  const sh::Vec3f roof = up(at, {}, {});
  const RtcwTrace top = ge::gen3::space_trace(r.space, r.game.ents.data(), roof, {}, {}, at, slot,
                                              gc::kRtcwMaskWater);
  return !top.start_solid && up(at, body.mins, body.maxs).z >= top.end.z - kAfloat;
}

sb::Way rtcw_way_find(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f lo,
                      sh::Vec3f hi, int32_t trigger, int32_t handled) {
  Asked a{&r, ways.known.get(), slot, trigger, handled};
  // A place he is to stand right on: the search's places lie so far apart that he may come to one
  // beside it, and goes the last of it straight.
  for (const int i : {0, 1})
    if (hi[i] - lo[i] < (kPlaceApart - kHalfWide) * 2) {
      const float middle = (lo[i] + hi[i]) * 0.5f;
      lo[i] = middle + kHalfWide - kPlaceApart;
      hi[i] = middle - kHalfWide + kPlaceApart;
    }
  sb::WayGoal goal = sb::way_to_box(lo, hi);
  goal.shape = comes_by;
  goal.ctx = &a;
  sb::Way way = ask(a, ways, goal);
  if (way.found || handled < 0) return way;
  a.handled = -1;  // from where he does not see it, then
  return ask(a, ways, goal);
}

std::vector<int32_t> rtcw_way_bars(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                   sh::Vec3f lo, sh::Vec3f hi) {
  const Asked a{&r, ways.known.get(), slot};
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  return sb::way_barred(level_of(a, *ways.known), rtcw_way_body(),
                        {ps.origin[0], ps.origin[1], ps.origin[2]}, sb::way_to_box(lo, hi))
      .things;
}

sb::Way rtcw_way_sight(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f mark,
                       int32_t entity, float clear, float most, float room) {
  Asked a{&r, ways.known.get(), slot};
  a.marked = entity;
  a.mark = mark;
  a.room = room;
  sb::WayGoal goal;
  goal.aim = sb::WayAim::sight;
  goal.mark = mark;
  goal.nearest = clear;
  goal.furthest = most;
  return ask(a, ways, goal);
}

sb::Way rtcw_way_cover(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                       std::span<const sh::Vec3f> eyes, float most) {
  Asked a{&r, ways.known.get(), slot};
  a.eyes = eyes;
  sb::WayGoal goal;
  goal.aim = sb::WayAim::hidden;
  goal.eyes = eyes;
  goal.most_s = most;
  return ask(a, ways, goal);
}

}  // namespace shooters_edge::server
