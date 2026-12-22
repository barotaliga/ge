// ge:summary v_ragdoll: the limp bodies' limb sweep against a point hull, brushes or a ground
// ge:keywords ragdoll sweep_limb sweep_map map_line start-solid
// ge:skill shooter
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include "shooters_edge/client/ragdoll_sweep.hpp"

#include <algorithm>

#include "brush/map.hpp"
#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
namespace sh = ge::shooter;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;

namespace {

constexpr double kLiftOutM = 0.3;  // how far under a surface a point is brought back up from

// World m to the map's units, z up (brush/map.hpp's `to_engine` the other way); and back.
sh::Vec3f to_map(const Vec3& e) {
  const double u = ge::brush::kUnitM;
  return {float(e.x / u), float(e.z / u), float(e.y / u)};
}
Vec3 to_world(const sh::Vec3f& q) {
  const double u = ge::brush::kUnitM;
  return {double(q.x) * u, double(q.z) * u, double(q.y) * u};
}

// A line through the map, in map units: where it stops, the plane it met (facing the start) and
// whether it began inside a solid. The point hull and the brushes answer alike.
struct MapLine {
  bool start_solid = true;
  float fraction = 1;
  sh::Vec3f end{};
  sh::Vec3f normal{};
};

MapLine map_line(const sh::Hull* hull, ge::brush::BrushTracer* brushes, uint32_t mask,
                 const sh::Vec3f& a, const sh::Vec3f& b) {
  MapLine m;
  if (hull != nullptr) {
    const sh::HullTrace tr = sh::trace_hull(*hull, a, b);
    m.start_solid = tr.startsolid || tr.allsolid;
    m.fraction = tr.fraction;
    m.end = tr.endpos;
    m.normal = tr.plane.normal;
  } else if (brushes != nullptr) {
    const float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z}, zero[3] = {0, 0, 0};
    const ge::brush::Trace tr = brushes->trace(from, to, zero, zero, int(mask));
    m.start_solid = tr.start_solid || tr.all_solid;
    m.fraction = tr.fraction;
    m.end = {tr.end[0], tr.end[1], tr.end[2]};
    m.normal = {tr.plane.n[0], tr.plane.n[1], tr.plane.n[2]};
  }
  return m;
}

}  // namespace

rg::Contact sweep_map(const LimbSweep& w, const Vec3& from, const Vec3& to, double radius) {
  rg::Contact c;
  const Vec3 d = sub(to, from);
  const double len = length(d);
  const Vec3 way = len > 1e-9 ? mul(d, 1 / len) : Vec3{0, -1, 0};
  const Vec3 end = add(to, mul(way, radius));
  MapLine tr = map_line(w.hull, w.brushes, w.mask, to_map(from), to_map(end));
  if (tr.start_solid) {
    // On or into a surface (a foot on the floor it stood on, a limb sunk into it): from above, so
    // it comes out on top.
    const Vec3 above = add(from, Vec3{0, radius + kLiftOutM, 0});
    tr = map_line(w.hull, w.brushes, w.mask, to_map(above), to_map(end));
  }
  if (tr.start_solid || tr.fraction >= 1) {
    // Nothing in its way, but a ball sliding along a floor moves across it, not into it: what lies
    // within its radius straight below is touched all the same (the floor that holds it and drags
    // on it).
    tr = map_line(w.hull, w.brushes, w.mask, to_map(to), to_map(add(to, Vec3{0, -radius, 0})));
    if (tr.start_solid || tr.fraction >= 1) return {};
  }
  const Vec3 n = ge::detail::normalized(to_world(tr.normal));
  c.hit = true;
  c.normal = n;
  // `to` put back out of the plane by the radius: straight out along its normal, so the surface
  // stops the ball's way into it and adds nothing along it.
  const double off = dot(n, sub(to, to_world(tr.end)));
  c.at = add(to, mul(n, std::max(0.0, radius - off)));
  return c;
}

rg::Contact sweep_limb(void* ctx, const Vec3& from, const Vec3& to, double radius) {
  const auto* w = static_cast<const LimbSweep*>(ctx);
  rg::Contact c = sweep_map(*w, from, to, radius);
  if (!w->ground) return c;
  const double floor = w->ground_y + radius;
  if (to.y >= floor || from.y < floor - radius) return c;  // above it, or already under it
  // Where the way down crosses the ground, unless the map stopped it first.
  const double share =
      from.y - to.y > 1e-9 ? std::clamp((from.y - floor) / (from.y - to.y), 0.0, 1.0) : 0.0;
  const Vec3 at = add(from, mul(sub(to, from), share));
  if (c.hit && length(sub(c.at, from)) <= length(sub(at, from))) return c;
  c.hit = true;
  c.normal = {0, 1, 0};
  c.at = {to.x, floor, to.z};
  return c;
}

}  // namespace shooters_edge::client
