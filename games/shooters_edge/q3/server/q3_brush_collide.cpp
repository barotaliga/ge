// The map's half of Quake III Arena's entity space over a brush tracer (q3_brush_collide.hpp).
//
// ge:summary Quake III Arena's entity space over a brush tracer: the sweep and contents calls
// ge:keywords q3 q3-collide brush-tracer brush-model turned-model collide-seam
// ge:skill shooter classic brush
// ge:test tests/shooters_edge_q3_space_test.cpp
#include "shooters_edge/q3/server/q3_brush_collide.hpp"

#include "brush/trace.hpp"
#include "shooter/brush_contents.hpp"

namespace shooters_edge::server {

namespace {

namespace br = ge::brush;

void bounds(void* ctx, int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs) {
  const br::Map& map = static_cast<br::BrushTracer*>(ctx)->map();
  if (model < 0 || static_cast<size_t>(model) >= map.models.size()) {
    mins = maxs = {};
    return;
  }
  const br::Model& m = map.models[static_cast<size_t>(model)];
  mins = {m.mins[0], m.mins[1], m.mins[2]};
  maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
}

gc::Q3Trace sweep(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                  int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) {
  auto& tracer = *static_cast<br::BrushTracer*>(ctx);
  const bool turned = model != 0 && sh::turned(angles);
  sh::Vec3f s = start - origin, e = end - origin;
  if (turned) {
    s = sh::to_model(s, angles);
    e = sh::to_model(e, angles);
  }
  const float sa[3] = {s.x, s.y, s.z}, ea[3] = {e.x, e.y, e.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const br::Trace t = tracer.trace(sa, ea, lo, hi, mask, static_cast<uint32_t>(model));
  gc::Q3Trace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  if (turned && t.fraction != 1) out.normal = sh::to_world(out.normal, angles);
  out.surface_flags = t.flags;
  out.contents = t.contents;
  out.end = t.fraction == 1 ? end : sh::mad(start, t.fraction, end - start);
  return out;
}

int32_t contents(void* ctx, sh::Vec3f point, int32_t model, sh::Vec3f origin, sh::Vec3f angles) {
  auto& tracer = *static_cast<br::BrushTracer*>(ctx);
  sh::Vec3f p = point - origin;
  if (model != 0 && sh::turned(angles)) p = sh::to_model(p, angles);
  const float at[3] = {p.x, p.y, p.z};
  return tracer.contents(at, static_cast<uint32_t>(model));
}

}  // namespace

Q3Collide q3_brush_collide(br::BrushTracer& tracer) {
  Q3Collide c{&tracer, bounds, sweep, q3_sweep_box, contents, q3_box_contents};
  // A ladder is a brush bit of the version 38 family alone.
  if (tracer.map().family == br::Family::v38) c.ladder = sh::kSqLadder;
  return c;
}

}  // namespace shooters_edge::server
