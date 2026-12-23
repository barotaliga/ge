// The shooter kit's solids asked as the way search asks (way_world.hpp).
//
// ge:summary Sweeps of a body and of a line over a move's solids for the way search
// ge:keywords way sweep line move-world clip-hull brushes ladder liquid body
// ge:skill shooterbots shooter
// ge:test tests/shooterbots_way_test.cpp
#include "shooterbots/way_world.hpp"

#include <algorithm>

#include "shooter/body_boxes.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/ladder.hpp"

namespace ge::shooterbots {

namespace {

// A bare line through clip hulls and boxes (a box sweep there is always the player's box).
HullTrace hull_line(const MoveWorld& w, Vec3f a, Vec3f b) {
  HullTrace best;
  best.allsolid = false;
  best.endpos = b;
  for (int i = 0; i < w.count; i++) {
    const Solid& s = w.solids[i];
    HullTrace t;
    if (s.kind == SolidKind::box) {
      const BoxHull box = make_box_hull(s.mins, s.maxs);
      t = trace_hull(box.hull(), a - s.origin, b - s.origin);
    } else {
      t = trace_hull(s.point_hull, a - s.origin, b - s.origin);
    }
    if (t.allsolid || t.startsolid) t.fraction = 0;
    if (t.fraction >= best.fraction) continue;
    t.endpos = t.endpos + s.origin;
    best = t;
  }
  return best;
}

WayTouch sweep(const void* ctx, Vec3f from, Vec3f to, WayPose pose, bool barred_open) {
  const WayWorld& w = *static_cast<const WayWorld*>(ctx);
  const MoveWorld& solids = barred_open && w.unbarred != nullptr ? *w.unbarred : *w.world;
  HullTrace t;
  if (pose == WayPose::point) {
    const bool hulls = solids.count > 0 && solids.solids[0].kind != SolidKind::brushes;
    t = hulls ? hull_line(solids, from, to) : player_trace(solids, from, to, {}, {});
  } else {
    Vec3f top = w.body.maxs;
    if (pose == WayPose::low) top.z = w.body.low_top;
    t = player_trace(solids, from, to, w.body.mins, top);
  }
  WayTouch out;
  out.share = t.fraction;
  out.at = t.fraction >= 1 ? to : t.endpos;
  out.normal = t.plane.normal;
  out.inside = t.startsolid || t.allsolid;
  const int32_t rungs =
      w.ladder_surface != 0 ? t.surface_flags & w.ladder_surface : t.brush_bits & kSqLadder;
  out.rungs = t.fraction < 1 && rungs != 0;
  if (out.inside) {
    out.share = 0;
    out.at = from;
  }
  return out;
}

WayLiquid liquid(const void* ctx, Vec3f p) {
  const int c = water_contents(*static_cast<const WayWorld*>(ctx)->world, p);
  if (c == kContentsSlime || c == kContentsLava) return WayLiquid::burning;
  return c == kContentsWater || (c <= kContentsCurrent0 && c >= kContentsCurrentDown)
             ? WayLiquid::water
             : WayLiquid::none;
}

}  // namespace

WayLevel WayWorld::level() const {
  WayLevel l;
  l.ctx = this;
  l.sweep = sweep;
  l.liquid = liquid;
  return l;
}

WayWalker way_walker(const MoveSettings& set) {
  WayWalker b;
  b.gravity = set.gravity;
  b.run = set.maxspeed;
  b.swim = set.maxspeed * static_cast<float>(set.swimscale);
  if (set.air_wish_cap > 0) b.air_gain = set.air_wish_cap;
  b.climb = kLadderSpeed;
  b.waist = set.water_waist;
  b.eyes = set.water_eyes;
  // At rest as high as he still swims.
  b.afloat = set.water_waist + 2;
  // The kick out of the water asks for an opening so far over his origin: a lip just under that.
  b.bank_up = set.waterjump_open - b.mins.z;
  b.bank_lip = set.waterjump_lip;
  const float rise = b.jump * b.jump / (2 * b.gravity);
  b.jump_onto = rise - 2;
  if (set.body != nullptr) {
    b.mins = {-set.body->half, -set.body->half, set.body->bottom};
    b.maxs = {set.body->half, set.body->half, set.body->stand_top};
    b.low_top = set.body->crouches ? set.body->crouch_top : b.maxs.z;
    b.low_in_air = set.body->crouch_in_air;
    b.low = set.body->crouch_speed > 0   ? set.body->crouch_speed
            : set.body->crouch_share > 0 ? set.body->crouch_share * b.run
                                         : b.run;
  } else {
    b.low_top = b.maxs.z;
  }
  return b;
}

}  // namespace ge::shooterbots
