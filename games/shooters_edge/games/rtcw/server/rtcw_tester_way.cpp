// The campaign's level handed to the shared way search (rtcw_tester_way.hpp).
//
// ge:summary The campaign's sweeps, doors, traps and moving brushes for the shared way search
// ge:keywords rtcw tester way-finding way_level sweep zone thing door trap lava
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_tester_way.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {
namespace {

using sb::WayPose;
using sb::WayZoneKind;

constexpr float kHatchSpare = 4;   // what a hatch and what is laid against it overlap by
constexpr float kUseNear = 16;     // an unseen use area this near a door is on it
constexpr int32_t kRealHarm = 50;  // a place that takes this at a touch is a wall while it does
constexpr int32_t kBySteps = 8;    // a button's spawnflag: it is pressed by who touches it
constexpr int32_t kSlick = 0x2;    // the top of a banister: he slides off
constexpr float kDoorSeconds = 1, kBreakSeconds = 1;
constexpr float kPlateSeconds = 4;  // a step on what it sets off, that nobody asked for
constexpr float kPlateWide = 6, kPlateHigh = 16;  // about it, where his foot may touch
constexpr float kUpToAir = 480;                   // water he rises through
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

// A line somebody looks or shoots along, over the level as it stands but for what gives way: what
// only stops bodies does not stop it. A short one feels for a wall or a floor.
constexpr float kLooks = 100;

// A way out below him has him before the ground does, however deep the shaft under it.
void caught(const RtcwWayLevel& k, sh::Vec3f from, sb::WayTouch& out) {
  const sb::WayWalker& body = rtcw_way_body();
  if (out.inside || from.x != out.at.x || from.y != out.at.y || out.at.z >= from.z) return;
  for (const RtcwShared& box : k.outs) {
    if (from.x + body.maxs.x <= box.absmin.x || from.x + body.mins.x >= box.absmax.x ||
        from.y + body.maxs.y <= box.absmin.y || from.y + body.mins.y >= box.absmax.y)
      continue;
    const float rests = (box.absmin.z + box.absmax.z) * 0.5f - body.mins.z;
    if (from.z + body.mins.z < box.absmax.z || rests <= out.at.z) continue;
    out.share *= (from.z - rests) / (from.z - out.at.z);
    out.at.z = rests;
    out.normal = {0, 0, 1};
    out.rungs = out.slick = false;
  }
}

sb::WayTouch sweep(const void* ctx, sh::Vec3f from, sh::Vec3f to, WayPose pose, bool barred_open) {
  const RtcwWayLevel& k = *static_cast<const RtcwWayLevel*>(ctx);
  sb::WayTouch out;
  const sb::WayWalker& body = rtcw_way_body();
  const RtcwEnt* ents = (barred_open ? k.unbarred : k.ents).data();
  sh::Vec3f top = body.maxs;
  if (pose == WayPose::low) top.z = body.low_top;
  const bool looks = pose == WayPose::point && sh::length(to - from) > kLooks;
  const RtcwTrace met =
      pose == WayPose::point
          ? ge::gen3::space_trace(k.rules->space, ents, from, {}, {}, to, k.slot,
                                  looks ? gc::rtcw_mask_shot(true) : gc::kRtcwMaskPlayerSolid)
          : ge::gen3::space_trace_capsule(k.rules->space, ents, from, body.mins, top, to, k.slot,
                                          gc::kRtcwMaskPlayerSolid);
  out.inside = met.start_solid || met.all_solid;
  out.share = out.inside ? 0 : met.fraction;
  out.at = out.inside ? from : met.end;
  if (met.fraction < 1) {
    out.normal = met.normal;
    out.rungs = (met.surface_flags & gc::kRtcwSurfLadder) != 0;
    out.slick = (met.surface_flags & kSlick) != 0;
  }
  // A look at a thing itself is a clear one, though the thing stops it before its middle.
  if (looks && met.fraction < 1 && met.entity >= kRtcwGameClients &&
      met.entity < gc::kRtcwEntityWorld && !out.inside) {
    const RtcwShared& box = k.rules->game.ents[size_t(met.entity)].r;
    const auto in = [](float a, float lo, float hi) { return a >= lo && a <= hi; };
    if (in(to.x, box.absmin.x, box.absmax.x) && in(to.y, box.absmin.y, box.absmax.y) &&
        in(to.z, box.absmin.z, box.absmax.z)) {
      out.share = 1;
      out.at = to;
    }
  }
  if (!looks) caught(k, from, out);
  return out;
}

sb::WayLiquid liquid(const void* ctx, sh::Vec3f p) {
  const RtcwWayLevel& k = *static_cast<const RtcwWayLevel*>(ctx);
  const int32_t in = ge::gen3::space_point_contents(k.rules->space, k.ents.data(), p, k.slot);
  if ((in & (gc::kRtcwLava | gc::kRtcwSlime)) != 0) return sb::WayLiquid::burning;
  return (in & gc::kRtcwWater) != 0 ? sb::WayLiquid::water : sb::WayLiquid::none;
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
  // A hatch he is over: the area under it is out of his reach.
  const float feet = r.game.clients[0].origin[2] + rtcw_way_body().mins.z;
  const bool over = feet > (box.absmin.z + box.absmax.z) * 0.5f - 1;
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.class_name != "func_invisible_user" || e.target != door.name) continue;
    const RtcwShared& area = r.game.ents[size_t(e.number)].r;
    if (over && area.absmax.z <= box.absmin.z + kHatchSpare) continue;
    if (area.absmax.x >= lo.x && area.absmin.x <= hi.x && area.absmax.y >= lo.y &&
        area.absmin.y <= hi.y && area.absmax.z >= lo.z && area.absmin.z <= hi.z)
      return true;
  }
  return false;
}

// Something else about a brush than its box that changes what it stops.
int32_t state_of(const RtcwShared& box, WayZoneKind kind, bool zoned) {
  uint32_t state = zoned ? uint32_t(kind) + 1 : 0;  // wraps
  for (int i = 0; i < 3; ++i) state = state * 1009 + uint32_t(std::lround(box.angles[i] * 8));
  return int32_t(state);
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
void read_brushes(const RtcwGameRules& r, RtcwWayLevel& k) {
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
void read_risks(const RtcwGameRules& r, RtcwWayLevel& k) {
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

// The ways out that are there to be come to.
void read_outs(const RtcwGameRules& r, RtcwWayLevel& k) {
  for (const RtcwSpEntity& e : r.game.sp) {
    const RtcwShared& box = r.game.ents[size_t(&e - r.game.sp.data())].r;
    if (e.number < 0 || !rtcw_way_out(r, e) || !box.linked) continue;
    k.outs.push_back(box);
    k.things.push_back({kFieldThings + e.number, box.absmin, box.absmax, 1});
  }
}

}  // namespace

bool rtcw_way_out(const RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr std::array<std::string_view, 3> kNames = {"endmap", "endmapb", "realend"};
  if (e.class_name != "ai_trigger" || e.ai_name != "player" ||
      std::ranges::find(kNames, e.target) == kNames.end())
    return false;
  // A script may leave the event empty: the level then ends elsewhere.
  for (const RtcwCampaignScript& s : r.campaign.scripts) {
    if (!s.script.player) continue;
    const int at = rtcw_script_answer(s.script, uint8_t(RtcwCastEvent::kTrigger), e.target);
    return at >= 0 && !s.script.events[size_t(at)].actions.empty();
  }
  return true;
}

const sb::WayWalker& rtcw_way_body() {
  static const sb::WayWalker body = [] {
    sb::WayWalker b;
    b.mins = {-18, -18, -24};
    b.maxs = {18, 18, 48};
    b.low_top = 24;
    b.eyes = 40;
    b.sure_floor = 0.8f;
    b.jump_onto = 56;
    b.run = kRtcwRun;
    b.leap = kRtcwRun * kSprints;
    b.low = 80;
    b.climb = 230;
    b.swim = 128;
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

sb::WayLevel RtcwWayLevel::read(const RtcwGameRules& r, int32_t of) {
  rules = &r;
  slot = of;
  zones.clear();
  things.clear();
  outs.clear();
  read_brushes(r, *this);
  read_risks(r, *this);
  read_outs(r, *this);
  sb::WayLevel level;
  level.ctx = this;
  level.sweep = sweep;
  level.liquid = liquid;
  level.zones = zones;
  level.things = things;
  return level;
}

}  // namespace shooters_edge::server
