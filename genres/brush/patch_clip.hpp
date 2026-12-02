// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A MOVE AGAINST A CURVED PATCH'S SOLID (patch_solid.hpp), for the brush trace's two sets of rules
// (trace.hpp): a line crossing a facet's front, a box clipped to a facet as to a thin brush, and
// a box standing in one. The trace's own parts, included by its two halves only.
//
// What a set of rules decides here (`FacetRules`):
//
// - **The stop**: how far short of the plane hit the move ends (1/32 or 1/8).
// - **Centred**: the box was moved to its middle, so a border's plane is pushed out by the same
//   reach whichever way it faces; the entering fraction is held at 0 and the leaving at 1; a
//   plane the move ends the stop or more in front of is passed by; and a box's hit reports the
//   plane pushed out by the box. Not centred: a border is pushed by the corner its outward face
//   meets first, a plane is passed by only when the move comes no nearer, and the hit reports the
//   plane as the patch holds it, facing out of the facet.
//
// Every dot product is three float products summed left to right; a division and a sum with the
// stop are made in double and rounded to float.
//
// ge:summary The brush trace's patch half: a line or a box against a patch's facets, by the rules
// ge:keywords patch facet clip line box border back plane rules stop centred trace inside
// ge:skill brush
// ge:test tests/brush_trace_q3_test.cpp
#pragma once

#include <cmath>
#include <cstdint>

#include "brush/patch_solid.hpp"

namespace ge::brush::patch_clip {

struct FacetRules {
  double stop;   // the distance a move ends short of the plane it hits
  bool centred;  // the box is swept about its middle (above)
};

// The move as the rules sweep it: the start and end (moved by the box's middle when centred),
// and the box's corner that reaches a plane first, by the plane's sign bits.
struct Move {
  const float* start;
  const float* end;
  const float (*offsets)[3];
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

// A line through a patch: the facet whose plane it crosses from the front inside every border.
// `front` and `cross` are scratch over the patch's planes; `fraction` the trace's so far.
inline Hit line(const PatchSolid& pc, const Move& mv, const FacetRules& rules, float fraction,
                uint8_t* front, float* cross) {
  Hit h{fraction, {0, 0, 0, 0}, false};
  for (size_t i = 0; i < pc.planes.size(); ++i) {
    const PatchPlane& p = pc.planes[i];
    const float offset = dot3(mv.offsets[p.signbits], p.n);
    const float d1 = dot3(mv.start, p.n) - p.d + offset;
    const float d2 = dot3(mv.end, p.n) - p.d + offset;
    front[i] = d1 > 0;
    if (d1 == d2) {
      cross[i] = kNeverCrossed;
    } else {
      cross[i] = d1 / (d1 - d2);
      if (cross[i] <= 0) cross[i] = kNeverCrossed;
    }
  }
  for (const PatchFacet& f : pc.facets) {
    if (!front[f.plane]) continue;
    const float at = cross[f.plane];
    if (at < 0 || at > h.fraction) continue;
    int j = 0;
    for (; j < f.borders; ++j) {
      const int32_t k = f.border[j];
      if ((front[k] != 0) != f.inward[j]) {
        if (cross[k] > at) break;
      } else {
        if (cross[k] < at) break;
      }
    }
    if (j != f.borders) continue;
    const PatchPlane& p = pc.planes[size_t(f.plane)];
    const float offset = dot3(mv.offsets[p.signbits], p.n);
    const float d1 = dot3(mv.start, p.n) - p.d + offset;
    const float d2 = dot3(mv.end, p.n) - p.d + offset;
    h.fraction = float((double(d1) - rules.stop) / double(d1 - d2));
    if (h.fraction < 0) h.fraction = 0;
    for (int a = 0; a < 3; ++a) h.plane[a] = p.n[a];
    h.plane[3] = p.d;
    h.hit = true;
  }
  return h;
}

// One plane of a facet against the move. False: the move stays in front of it, so it misses the
// facet. `*lead`: this plane is now the latest the move enters through.
inline bool facet_plane(const float plane[4], const Move& mv, const FacetRules& rules, float* enter,
                        float* leave, bool* lead) {
  *lead = false;
  const float d1 = dot3(mv.start, plane) - plane[3];
  const float d2 = dot3(mv.end, plane) - plane[3];
  if (d1 > 0 && ((rules.centred && double(d2) >= rules.stop) || d2 >= d1)) return false;
  if (d1 <= 0 && d2 <= 0) return true;
  if (d1 > d2) {
    auto f = float((double(d1) - rules.stop) / double(d1 - d2));
    if (rules.centred && f < 0) f = 0;
    if (f > *enter) {
      *enter = f;
      *lead = true;
    }
  } else {
    auto f = float((double(d1) + rules.stop) / double(d1 - d2));
    if (rules.centred && f > 1) f = 1;
    if (f < *leave) *leave = f;
  }
  return true;
}

inline int sign_bits(const float n[3]) {
  return (n[0] < 0 ? 1 : 0) | (n[1] < 0 ? 2 : 0) | (n[2] < 0 ? 4 : 0);
}

// A facet's own plane: as held in `stored`, pushed out by the box in `pushed`.
inline void surface_plane(const PatchSolid& pc, const PatchFacet& f, const Move& mv,
                          float stored[4], float pushed[4]) {
  const PatchPlane& sp = pc.planes[size_t(f.plane)];
  for (int a = 0; a < 3; ++a) stored[a] = pushed[a] = sp.n[a];
  stored[3] = sp.d;
  pushed[3] = sp.d - dot3(mv.offsets[sp.signbits], pushed);
}

// A border's plane facing out of the facet: as held in `stored`, pushed out by the box in `pushed`.
inline void border_plane(const PatchSolid& pc, const PatchFacet& f, int j, const Move& mv,
                         const FacetRules& rules, float stored[4], float pushed[4]) {
  const PatchPlane& p = pc.planes[size_t(f.border[j])];
  if (f.inward[j]) {
    for (int a = 0; a < 3; ++a) stored[a] = -p.n[a];
    stored[3] = -p.d;
  } else {
    for (int a = 0; a < 3; ++a) stored[a] = p.n[a];
    stored[3] = p.d;
  }
  for (int a = 0; a < 3; ++a) pushed[a] = stored[a];
  if (rules.centred) {
    // The corner's reach is the same whichever way the plane faces.
    const float offset = dot3(mv.offsets[p.signbits], stored);
    pushed[3] = float(double(stored[3]) + std::fabs(double(offset)));
  } else {
    pushed[3] = stored[3] - dot3(mv.offsets[sign_bits(stored)], stored);
  }
}

// A box against a patch: each facet a thin brush of its plane, its borders and, last of them, its
// back, which never stops a move.
inline Hit box(const PatchSolid& pc, const Move& mv, const FacetRules& rules, float fraction) {
  Hit h{fraction, {0, 0, 0, 0}, false};
  for (const PatchFacet& f : pc.facets) {
    float enter = -1, leave = 1;
    int lead_border = -1;
    bool lead = false;
    float stored[4], pushed[4], best[4] = {0, 0, 0, 0};
    surface_plane(pc, f, mv, stored, pushed);
    if (!facet_plane(pushed, mv, rules, &enter, &leave, &lead)) continue;
    if (lead) {
      for (int a = 0; a < 4; ++a) best[a] = rules.centred ? pushed[a] : stored[a];
    }
    int j = 0;
    for (; j < f.borders; ++j) {
      border_plane(pc, f, j, mv, rules, stored, pushed);
      if (!facet_plane(pushed, mv, rules, &enter, &leave, &lead)) break;
      if (lead) {
        lead_border = j;
        for (int a = 0; a < 4; ++a) best[a] = rules.centred ? pushed[a] : stored[a];
      }
    }
    if (j < f.borders) continue;
    if (lead_border == f.borders - 1) continue;
    const bool entered = rules.centred ? enter >= 0 : enter > -1;
    if (enter < leave && entered && enter < h.fraction) {
      h.fraction = enter < 0 ? 0 : enter;
      for (int a = 0; a < 4; ++a) h.plane[a] = best[a];
      h.hit = true;
    }
  }
  return h;
}

// Whether the box (never a point) at the move's start stands behind or on a facet's plane and all
// its borders.
inline bool inside(const PatchSolid& pc, const Move& mv, const FacetRules& rules) {
  for (const PatchFacet& f : pc.facets) {
    float stored[4], pushed[4];
    surface_plane(pc, f, mv, stored, pushed);
    if (dot3(pushed, mv.start) - pushed[3] > 0.0f) continue;
    int j = 0;
    for (; j < f.borders; ++j) {
      border_plane(pc, f, j, mv, rules, stored, pushed);
      if (dot3(pushed, mv.start) - pushed[3] > 0.0f) break;
    }
    if (j == f.borders) return true;
  }
  return false;
}

}  // namespace ge::brush::patch_clip
