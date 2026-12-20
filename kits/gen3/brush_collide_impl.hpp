// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The entity space over a brush tracer, worked (brush_collide.hpp): the bounds, sweep and
// contents calls over the tracer. A game includes this in one file and instantiates it.
//
// ge:summary The entity space over a brush tracer: the bounds, sweep and contents calls
// ge:keywords collide brush-tracer brush-model turned-model collide-seam instantiate
// ge:skill gen3 brush
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include "brush/trace.hpp"
#include "gen3/brush_collide.hpp"
#include "gen3/space_impl.hpp"
#include "shooter/brush_contents.hpp"

namespace ge::gen3 {

namespace brush_collide_detail {

namespace br = ge::brush;

inline void bounds(void* ctx, int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs) {
  const br::Map& map = static_cast<br::BrushTracer*>(ctx)->map();
  if (model < 0 || static_cast<size_t>(model) >= map.models.size()) {
    mins = maxs = {};
    return;
  }
  const br::Model& m = map.models[static_cast<size_t>(model)];
  mins = {m.mins[0], m.mins[1], m.mins[2]};
  maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
}

// The box (or, `capsule`, the capsule it stands for) through a brush model in its own frame. A
// turned model turns a capsule's up with it: its frame's forward and up keep their parts along the
// world's up, its left part has the sign turned.
template <class Trace>
Trace sweep_shape(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                  int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask, bool capsule) {
  auto& tracer = *static_cast<br::BrushTracer*>(ctx);
  const bool turned = model != 0 && sh::turned(angles);
  sh::Vec3f s = start - origin, e = end - origin;
  if (turned) {
    s = sh::to_model(s, angles);
    e = sh::to_model(e, angles);
  }
  const float sa[3] = {s.x, s.y, s.z}, ea[3] = {e.x, e.y, e.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  br::Trace t;
  if (!capsule) {
    t = tracer.trace(sa, ea, lo, hi, mask, static_cast<uint32_t>(model));
  } else {
    sh::Vec3f up{0, 0, 1};
    if (turned) {
      up = sh::to_model(up, angles);
      up.y = -up.y;
    }
    const float axis[3] = {up.x, up.y, up.z};
    t = tracer.trace_capsule(sa, ea, lo, hi, mask, static_cast<uint32_t>(model), axis);
  }
  Trace out;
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

template <class Trace>
Trace sweep(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
            int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) {
  return sweep_shape<Trace>(ctx, start, end, mins, maxs, model, origin, angles, mask, false);
}

template <class Trace>
Trace sweep_capsule(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                    int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) {
  return sweep_shape<Trace>(ctx, start, end, mins, maxs, model, origin, angles, mask, true);
}

inline int32_t contents(void* ctx, sh::Vec3f point, int32_t model, sh::Vec3f origin,
                        sh::Vec3f angles) {
  auto& tracer = *static_cast<br::BrushTracer*>(ctx);
  sh::Vec3f p = point - origin;
  if (model != 0 && sh::turned(angles)) p = sh::to_model(p, angles);
  const float at[3] = {p.x, p.y, p.z};
  return tracer.contents(at, static_cast<uint32_t>(model));
}

}  // namespace brush_collide_detail

template <class G>
Collide<typename G::Trace> brush_collide(ge::brush::BrushTracer& tracer) {
  namespace d = brush_collide_detail;
  Collide<typename G::Trace> c{&tracer,      d::bounds,   d::sweep<typename G::Trace>,
                               sweep_box<G>, d::contents, box_contents<G>};
  // A ladder is a brush bit of the version 38 family alone.
  if (tracer.map().family == ge::brush::Family::v38) c.ladder = sh::kSqLadder;
  c.sweep_capsule = d::sweep_capsule<typename G::Trace>;
  return c;
}

}  // namespace ge::gen3
