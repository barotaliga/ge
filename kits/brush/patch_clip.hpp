// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A MOVE AGAINST A CURVED PATCH'S SOLID (patch_solid.hpp), for the brush trace's two sets of rules
// (trace.hpp): a line crossing a facet's front, a box clipped to a facet as to a thin solid
// (crossing.hpp's slab), and a box standing in one. The trace's own parts, included by its two
// halves only.
//
// A facet is met through its planes one at a time (`facet_plane`): its own, then each border
// turned to face out of the facet, each as the patch holds it and as pushed out by the box.
//
// What a set of rules decides here beyond the crossing itself (`ClipRules`, crossing.hpp):
// centred, a border is pushed out by the same reach whichever way it faces and a box's hit
// reports the plane pushed out by the box; not centred, a border is pushed by the corner its
// outward face meets first and the hit reports the plane as the patch holds it, facing out of the
// facet.
//
// Every dot product is three float products summed left to right.
//
// ge:summary The brush trace's patch half: a line or a box against a patch's facets, by the rules
// ge:keywords patch facet clip line box border back plane rules stop centred trace inside
// ge:skill brush
// ge:test tests/brush_trace_q3_test.cpp
#pragma once

#include <cmath>
#include <cstdint>

#include "brush/crossing.hpp"
#include "brush/patch_solid.hpp"

namespace ge::brush::patch_clip {

// The move as the rules sweep it: the start and end (moved by the box's middle when centred),
// and the box's corner that reaches a plane first, by the plane's sign bits. A capsule
// (`offset` set) pushes a plane out by its radius instead, and meets it with the half sphere
// nearer it (trace.hpp's `trace_capsule`).
struct Move {
  const float* start;
  const float* end;
  const float (*corner)[3];
  const float* offset = nullptr;  // the half spheres' centres from the middle (null: a box)
  float radius = 0;
};

// What a patch did to a move: the new fraction and the plane hit.
struct Hit {
  float fraction;
  float plane[4];
  bool hit = false;
};

constexpr float kNeverCrossed = 99999;

inline float dot3(const float a[3], const float b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline int sign_bits(const float n[3]) {
  return (n[0] < 0 ? 1 : 0) | (n[1] < 0 ? 2 : 0) | (n[2] < 0 ? 4 : 0);
}

// How far in front of a patch's plane each end of a line is. A line has no corner to push the
// plane out by.
inline Ends line_ends(const PatchPlane& p, const Move& mv) {
  return {dot3(mv.start, p.n) - p.d, dot3(mv.end, p.n) - p.d};
}

// Whether a line that crosses a facet's plane at `at` does so inside every border: a border it
// starts in front of on the facet's side, or behind on the other, must be crossed by then; any
// other not before.
inline bool crosses_inside(const PatchFacet& f, float at, const uint8_t* front,
                           const float* cross) {
  for (int j = 0; j < f.borders; ++j) {
    const auto k = size_t(f.border[j]);
    const bool comes_in = (front[k] != 0) != f.inward[j];
    if (comes_in ? cross[k] > at : cross[k] < at) return false;
  }
  return true;
}

// A line through a patch: the facet whose plane it crosses from the front inside every border.
// `front` and `cross` are scratch over the patch's planes; `fraction` the trace's so far.
inline Hit line(const PatchSolid& pc, const Move& mv, const ClipRules& rules, float fraction,
                uint8_t* front, float* cross) {
  size_t i = 0;
  for (const PatchPlane& p : pc.planes) {
    const Ends e = line_ends(p, mv);
    front[i] = e.from > 0;
    float at = kNeverCrossed;
    if (e.from != e.to) {
      at = e.from / (e.from - e.to);
      if (at <= 0) at = kNeverCrossed;
    }
    cross[i++] = at;
  }
  Hit h{fraction, {0, 0, 0, 0}, false};
  for (const PatchFacet& f : pc.facets) {
    const auto own = size_t(f.plane);
    const float at = cross[own];
    if (!front[own] || at < 0 || at > h.fraction) continue;
    if (!crosses_inside(f, at, front, cross)) continue;
    const PatchPlane& p = pc.planes[own];
    const Ends e = line_ends(p, mv);
    const auto stopped = float((double(e.from) - rules.stop) / double(e.from - e.to));
    h = {stopped < 0 ? 0 : stopped, {p.n[0], p.n[1], p.n[2], p.d}, true};
  }
  return h;
}

// One of a facet's planes: as the patch holds it (a border turned to face out of the facet), and
// pushed out by the box.
struct FacetPlane {
  float held[4];
  float pushed[4];
  const float* offset = nullptr;  // a capsule's: the half sphere met is the middle less this...
  bool lower = false;             // ...when set, else the middle plus it
  float ahead(const float p[3]) const {
    if (!offset) return dot3(p, pushed) - pushed[3];
    float q[3];
    for (int a = 0; a < 3; ++a) q[a] = lower ? p[a] - offset[a] : p[a] + offset[a];
    return dot3(q, pushed) - pushed[3];
  }
};

// `j`: −1 the facet's own plane, else its border `j`.
inline FacetPlane facet_plane(const PatchSolid& pc, const PatchFacet& f, int j, const Move& mv,
                              const ClipRules& rules) {
  const bool own = j < 0;
  const PatchPlane& p = pc.planes[size_t(own ? f.plane : f.border[j])];
  const float turn = !own && f.inward[j] ? -1.0f : 1.0f;
  FacetPlane out;
  for (int a = 0; a < 3; ++a) out.held[a] = out.pushed[a] = turn * p.n[a];
  out.held[3] = turn * p.d;
  if (mv.offset) {
    out.pushed[3] = out.held[3] + mv.radius;
    out.offset = mv.offset;
    out.lower = dot3(out.held, mv.offset) > 0.0f;
  } else if (own) {
    out.pushed[3] = p.d - dot3(mv.corner[p.signbits], p.n);
  } else if (rules.centred) {
    // The corner's reach is the same whichever way the plane faces.
    const float reach = dot3(mv.corner[p.signbits], out.held);
    out.pushed[3] = float(double(out.held[3]) + std::fabs(double(reach)));
  } else {
    out.pushed[3] = out.held[3] - dot3(mv.corner[sign_bits(out.held)], out.held);
  }
  return out;
}

// A box against a patch: each facet a thin solid of its plane, its borders and, last of them, its
// back, which never stops a move.
inline Hit box(const PatchSolid& pc, const Move& mv, const ClipRules& rules, float fraction) {
  Hit h{fraction, {0, 0, 0, 0}, false};
  for (const PatchFacet& f : pc.facets) {
    // Plane 0 is the facet's own, plane j + 1 its border j.
    const SolidPass s = pass_solid(f.borders + 1, rules, [&](int i) {
      const FacetPlane fp = facet_plane(pc, f, i - 1, mv, rules);
      return Ends{fp.ahead(mv.start), fp.ahead(mv.end)};
    });
    // Entered through the back (or a facet with no borders at all): not a hit.
    if (s.clear || s.lead == f.borders || f.borders == 0) continue;
    if (!s.hits_before(h.fraction)) continue;
    const FacetPlane through = facet_plane(pc, f, s.lead - 1, mv, rules);
    const float* plane = rules.centred ? through.pushed : through.held;
    h = {s.slab.enter < 0 ? 0 : s.slab.enter, {plane[0], plane[1], plane[2], plane[3]}, true};
  }
  return h;
}

// Whether the box (never a point) at the move's start stands behind or on a facet's plane and all
// its borders.
inline bool inside(const PatchSolid& pc, const Move& mv, const ClipRules& rules) {
  for (const PatchFacet& f : pc.facets) {
    bool held = true;
    for (int j = -1; j < f.borders && held; ++j)
      held = !(facet_plane(pc, f, j, mv, rules).ahead(mv.start) > 0.0f);
    if (held) return true;
  }
  return false;
}

}  // namespace ge::brush::patch_clip
