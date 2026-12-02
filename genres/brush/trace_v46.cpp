// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The brush trace over a version 46 map: the symmetric box, the tree walk, a brush clipped, a
// patch's facets clipped by a box and crossed by a line, the position test and the contents at a
// point. trace.hpp states the rules; the comments here say where a double enters. Every dot
// product is three float products summed left to right.
//
// ge:summary The version 46 brush trace: symmetric box, tree walk, brush and patch facets, contents
// ge:keywords trace v46 sweep clip brush patch facet position-test point-contents epsilon offset
// ge:keywords symmetric-box signbits brush-model leaf-surfaces
// ge:skill brush
// ge:test tests/brush_trace_v46_test.cpp
#include <cmath>

#include "brush/trace.hpp"

namespace ge::brush {

namespace {

constexpr int kPositionLeaves = 1024;  // the leaves a position test reads
constexpr float kNeverCrossed = 99999;

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace

struct BrushTracer::Sweep46 {
  BrushTracer& t;
  const Map& m;
  float start[3], end[3];  // moved by the box's middle
  float size[2][3];        // the box about its middle: its low and high corners
  float offsets[8][3];     // the corner that reaches a plane first, by the plane's sign bits
  float extents[3];
  float lo[3], hi[3];  // the swept box's bounds
  bool point = false;
  int32_t mask = 0;
  Trace r;
  size_t budget = 0;

  // A plane pushed out by the box's corner.
  float pushed(const Plane& p, uint32_t plane) const {
    return p.d - dot(offsets[t.plane_bits_[plane]], p.n);
  }

  bool fresh_brush(uint32_t b) {
    if (t.stamp_[b] == t.pass_) return false;
    t.stamp_[b] = t.pass_;
    return (m.brushes[b].contents & mask) != 0;
  }
  bool fresh_patch(uint32_t p) {
    if (t.patch_stamp_[p] == t.pass_) return false;
    t.patch_stamp_[p] = t.pass_;
    return (m.textures[m.surfaces[m.patch_grids[p].surface].texture].contents & mask) != 0;
  }

  // The position test's brush: the box's bounds against the brush's, then its corner against
  // every side past the six axial ones.
  void test_brush(uint32_t bi) {
    const Brush& b = m.brushes[bi];
    if (b.sides == 0) return;
    const Bounds& bb = t.bounds_[bi];
    if (!bb.held) return;
    for (int k = 0; k < 3; ++k) {
      if (lo[k] > bb.hi[k] || hi[k] < bb.lo[k]) return;
    }
    for (uint32_t i = 6; i < b.sides; ++i) {
      const uint32_t pi = m.brush_sides[b.first_side + i].plane;
      const Plane& p = m.planes[pi];
      if (dot(start, p.n) - pushed(p, pi) > 0) return;
    }
    r.start_solid = r.all_solid = true;
    r.fraction = 0;
    r.contents = b.contents;
  }

  void clip_brush(uint32_t bi) {
    const Brush& b = m.brushes[bi];
    if (b.sides == 0) return;
    float enter = -1, leave = 1;
    bool gets_out = false, starts_out = false;
    const BrushSide* lead = nullptr;
    for (uint32_t i = 0; i < b.sides; ++i) {
      const BrushSide& side = m.brush_sides[b.first_side + i];
      const Plane& p = m.planes[side.plane];
      const float dist = pushed(p, side.plane);
      const float d1 = dot(start, p.n) - dist;
      const float d2 = dot(end, p.n) - dist;
      if (d2 > 0) gets_out = true;
      if (d1 > 0) starts_out = true;
      // In front of this side and staying clear of it, or not coming closer.
      if (d1 > 0 && (double(d2) >= kTraceEpsilon46 || d2 >= d1)) return;
      if (d1 <= 0 && d2 <= 0) continue;
      if (d1 > d2) {  // entering: the largest fraction, never below 0
        auto f = float((double(d1) - kTraceEpsilon46) / double(d1 - d2));
        if (f < 0) f = 0;
        if (f > enter) {
          enter = f;
          lead = &side;
        }
      } else {  // leaving: the smallest, never above 1
        auto f = float((double(d1) + kTraceEpsilon46) / double(d1 - d2));
        if (f > 1) f = 1;
        if (f < leave) leave = f;
      }
    }
    if (!starts_out) {
      r.start_solid = true;
      if (!gets_out) {
        r.all_solid = true;
        r.fraction = 0;
        r.contents = b.contents;
      }
      return;
    }
    if (enter < leave && enter > -1 && enter < r.fraction && lead) {
      r.fraction = enter < 0 ? 0 : enter;
      r.plane = m.planes[lead->plane];
      r.texture = lead->texture;
      r.flags = lead->flags;
      r.value = 0;
      r.contents = b.contents;
    }
  }

  // A line through a patch: the facet whose plane it crosses from the front inside every border.
  void line_patch(const PatchSolid& pc) {
    uint8_t* front = t.front_.data();
    float* cross = t.cross_.data();
    for (size_t i = 0; i < pc.planes.size(); ++i) {
      const PatchPlane& p = pc.planes[i];
      const float offset = dot(offsets[p.signbits], p.n);
      const float d1 = dot(start, p.n) - p.d + offset;
      const float d2 = dot(end, p.n) - p.d + offset;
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
      if (at < 0 || at > r.fraction) continue;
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
      const float offset = dot(offsets[p.signbits], p.n);
      const float d1 = dot(start, p.n) - p.d + offset;
      const float d2 = dot(end, p.n) - p.d + offset;
      r.fraction = float((double(d1) - kTraceEpsilon46) / double(d1 - d2));
      if (r.fraction < 0) r.fraction = 0;
      for (int a = 0; a < 3; ++a) r.plane.n[a] = p.n[a];
      r.plane.d = p.d;
    }
  }

  // One plane of a facet against the move. False: the move stays in front of it, so it misses
  // the facet. `*hit`: this plane is now the latest the move enters through.
  static bool facet_plane(const float plane[4], const float a[3], const float b[3], float* enter,
                          float* leave, bool* hit) {
    *hit = false;
    const float d1 = dot(a, plane) - plane[3];
    const float d2 = dot(b, plane) - plane[3];
    if (d1 > 0 && (double(d2) >= kTraceEpsilon46 || d2 >= d1)) return false;
    if (d1 <= 0 && d2 <= 0) return true;
    if (d1 > d2) {
      auto f = float((double(d1) - kTraceEpsilon46) / double(d1 - d2));
      if (f < 0) f = 0;
      if (f > *enter) {
        *enter = f;
        *hit = true;
      }
    } else {
      auto f = float((double(d1) + kTraceEpsilon46) / double(d1 - d2));
      if (f > 1) f = 1;
      if (f < *leave) *leave = f;
    }
    return true;
  }

  // A border's plane facing out of the facet, pushed out by the box.
  void border_plane(const PatchSolid& pc, const PatchFacet& f, int j, float plane[4]) const {
    const PatchPlane& p = pc.planes[size_t(f.border[j])];
    if (f.inward[j]) {
      for (int a = 0; a < 3; ++a) plane[a] = -p.n[a];
      plane[3] = -p.d;
    } else {
      for (int a = 0; a < 3; ++a) plane[a] = p.n[a];
      plane[3] = p.d;
    }
    // The box is centred, so the corner's reach is the same whichever way the plane faces.
    const float offset = dot(offsets[p.signbits], plane);
    plane[3] = float(double(plane[3]) + std::fabs(double(offset)));
  }

  void box_patch(const PatchSolid& pc) {
    if (point) {
      line_patch(pc);
      return;
    }
    for (const PatchFacet& f : pc.facets) {
      float enter = -1, leave = 1;
      int hit_border = -1;
      bool hit = false;
      float plane[4], best[4] = {0, 0, 0, 0};
      const PatchPlane& sp = pc.planes[size_t(f.plane)];
      for (int a = 0; a < 3; ++a) plane[a] = sp.n[a];
      plane[3] = sp.d - dot(offsets[sp.signbits], plane);
      if (!facet_plane(plane, start, end, &enter, &leave, &hit)) continue;
      if (hit) {
        for (int a = 0; a < 4; ++a) best[a] = plane[a];
      }
      int j = 0;
      for (; j < f.borders; ++j) {
        border_plane(pc, f, j, plane);
        if (!facet_plane(plane, start, end, &enter, &leave, &hit)) break;
        if (hit) {
          hit_border = j;
          for (int a = 0; a < 4; ++a) best[a] = plane[a];
        }
      }
      if (j < f.borders) continue;
      if (hit_border == f.borders - 1) continue;  // its back never stops a move
      if (enter < leave && enter >= 0 && enter < r.fraction) {
        r.fraction = enter;
        for (int a = 0; a < 3; ++a) r.plane.n[a] = best[a];
        r.plane.d = best[3];
      }
    }
  }

  // Whether the box (never a point) stands behind or on a facet's plane and all its borders.
  bool inside_patch(const PatchSolid& pc) const {
    for (const PatchFacet& f : pc.facets) {
      float plane[4];
      const PatchPlane& sp = pc.planes[size_t(f.plane)];
      for (int a = 0; a < 3; ++a) plane[a] = sp.n[a];
      plane[3] = sp.d - dot(offsets[sp.signbits], plane);
      if (dot(plane, start) - plane[3] > 0.0f) continue;
      int j = 0;
      for (; j < f.borders; ++j) {
        border_plane(pc, f, j, plane);
        if (dot(plane, start) - plane[3] > 0.0f) break;
      }
      if (j == f.borders) return true;
    }
    return false;
  }

  void clip_patch(uint32_t pi) {
    const float before = r.fraction;
    box_patch(m.patch_solids[pi]);
    if (r.fraction < before) {
      const uint32_t tex = m.surfaces[m.patch_grids[pi].surface].texture;
      r.texture = int32_t(tex);
      r.flags = int32_t(m.textures[tex].flags);
      r.value = 0;
      r.contents = m.textures[tex].contents;
    }
  }

  // A leaf's (or a brush model's) brushes and surfaces: `list` null reads the run itself.
  struct Run {
    const uint32_t* list;
    uint32_t first, count;
    uint32_t at(uint32_t k) const { return list ? list[first + k] : first + k; }
  };

  void test_runs(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count; ++k) {
      const uint32_t b = brushes.at(k);
      if (!fresh_brush(b)) continue;
      test_brush(b);
      if (r.all_solid) return;
    }
    for (uint32_t k = 0; k < surfaces.count; ++k) {
      const int32_t p = m.surfaces[surfaces.at(k)].patch;
      if (p < 0 || !fresh_patch(uint32_t(p))) continue;
      if (inside_patch(m.patch_solids[size_t(p)])) {
        r.start_solid = r.all_solid = true;
        r.fraction = 0;
        r.contents = m.textures[m.surfaces[surfaces.at(k)].texture].contents;
        return;
      }
    }
  }

  void sweep_runs(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count; ++k) {
      const uint32_t b = brushes.at(k);
      if (!fresh_brush(b)) continue;
      clip_brush(b);
      if (r.fraction == 0) return;
    }
    for (uint32_t k = 0; k < surfaces.count; ++k) {
      const int32_t p = m.surfaces[surfaces.at(k)].patch;
      if (p < 0 || !fresh_patch(uint32_t(p))) continue;
      clip_patch(uint32_t(p));
      if (r.fraction == 0) return;
    }
  }

  Run leaf_brushes(const Leaf& l) const { return {m.leaf_brushes.data(), l.first_brush, l.brushes}; }
  Run leaf_surfaces(const Leaf& l) const { return {m.marks.data(), l.first_mark, l.marks}; }

  void node_sweep(int32_t num, float p1f, float p2f, const float p1[3], const float p2[3]) {
    const BrushTracer::WalkNode* nodes = t.walk_.data();
    float a[3] = {p1[0], p1[1], p1[2]};
    for (;;) {
      if (r.fraction <= p1f || budget == 0) return;
      --budget;
      if (num < 0) {
        const Leaf& l = m.leaves[size_t(-(num + 1))];
        sweep_runs(leaf_brushes(l), leaf_surfaces(l));
        return;
      }
      const BrushTracer::WalkNode& p = nodes[size_t(num)];
      float t1, t2, offset;
      if (p.type < 3) {
        t1 = a[p.type] - p.d;
        t2 = p2[p.type] - p.d;
        offset = extents[p.type];
      } else {
        t1 = dot(p.n, a) - p.d;
        t2 = dot(p.n, p2) - p.d;
        offset = point ? 0.0f : 2048.0f;
      }
      if (t1 >= offset + 1 && t2 >= offset + 1) {
        num = p.child[0];
        continue;
      }
      if (t1 < -offset - 1 && t2 < -offset - 1) {
        num = p.child[1];
        continue;
      }
      // The piece is cut 1/8 to the near side of the plane and again 1/8 past it.
      int side;
      float near, far;
      if (t1 < t2) {
        const auto idist = float(1.0 / double(t1 - t2));
        side = 1;
        far = float((double(t1 + offset) + kTraceEpsilon46) * double(idist));
        near = float((double(t1 - offset) + kTraceEpsilon46) * double(idist));
      } else if (t1 > t2) {
        const auto idist = float(1.0 / double(t1 - t2));
        side = 0;
        far = float((double(t1 - offset) - kTraceEpsilon46) * double(idist));
        near = float((double(t1 + offset) + kTraceEpsilon46) * double(idist));
      } else {
        side = 0;
        near = 1;
        far = 0;
      }
      const auto hold = [](float f) { return f < 0 ? 0.0f : f > 1 ? 1.0f : f; };
      near = hold(near);
      far = hold(far);
      float mid[3];
      float midf = p1f + (p2f - p1f) * near;
      for (int k = 0; k < 3; ++k) mid[k] = a[k] + near * (p2[k] - a[k]);
      node_sweep(p.child[side], p1f, midf, a, mid);
      // The far piece: walked here, not by a call.
      midf = p1f + (p2f - p1f) * far;
      for (int k = 0; k < 3; ++k) mid[k] = a[k] + far * (p2[k] - a[k]);
      num = p.child[side ^ 1];
      p1f = midf;
      for (int k = 0; k < 3; ++k) a[k] = mid[k];
    }
  }

  // Which sides of a node's plane the box [blo, bhi] touches: 1 front, 2 back, 3 both.
  static int box_side(const BrushTracer::WalkNode& p, const float blo[3], const float bhi[3]) {
    if (p.type < 3) {
      if (p.d <= blo[p.type]) return 1;
      if (p.d >= bhi[p.type]) return 2;
      return 3;
    }
    float a[3], b[3];  // the corners farthest along the normal and against it
    for (int k = 0; k < 3; ++k) {
      a[k] = p.n[k] < 0 ? blo[k] : bhi[k];
      b[k] = p.n[k] < 0 ? bhi[k] : blo[k];
    }
    int s = 0;
    if (dot(p.n, a) >= p.d) s = 1;
    if (dot(p.n, b) < p.d) s |= 2;
    return s;
  }

  void position_test() {
    float blo[3], bhi[3];
    for (int k = 0; k < 3; ++k) {
      blo[k] = start[k] + size[0][k] - 1;
      bhi[k] = start[k] + size[1][k] + 1;
    }
    std::vector<int32_t>& stack = t.stack_;
    stack.clear();
    stack.push_back(0);
    int leaves = 0;
    int32_t found[kPositionLeaves];
    while (!stack.empty() && budget > 0) {
      --budget;
      const int32_t num = stack.back();
      stack.pop_back();
      if (num < 0) {
        if (leaves < kPositionLeaves) found[leaves++] = -(num + 1);
        continue;
      }
      const BrushTracer::WalkNode& node = t.walk_[size_t(num)];
      const int s = box_side(node, blo, bhi);
      // The front child is read first: pushed last.
      if (s != 1) stack.push_back(node.child[1]);
      if (s != 2) stack.push_back(node.child[0]);
    }
    for (int i = 0; i < leaves; ++i) {
      const Leaf& l = m.leaves[size_t(found[i])];
      test_runs(leaf_brushes(l), leaf_surfaces(l));
      if (r.all_solid) break;
    }
  }
};

void BrushTracer::init_v46() {
  const Map& m = *map_;
  plane_bits_.resize(m.planes.size());
  for (size_t i = 0; i < m.planes.size(); ++i) {
    const float* n = m.planes[i].n;
    plane_bits_[i] = uint8_t((n[0] < 0 ? 1 : 0) | (n[1] < 0 ? 2 : 0) | (n[2] < 0 ? 4 : 0));
  }
  bounds_.resize(m.brushes.size());
  for (size_t i = 0; i < m.brushes.size(); ++i) {
    const Brush& b = m.brushes[i];
    Bounds& bb = bounds_[i];
    bb = Bounds{};
    // The six sides from the brush's first, whatever it counts: −x, +x, −y, +y, −z, +z.
    if (size_t(b.first_side) + 6 > m.brush_sides.size()) continue;
    const BrushSide* s = &m.brush_sides[b.first_side];
    for (int k = 0; k < 3; ++k) {
      bb.lo[k] = -m.planes[s[2 * k].plane].d;
      bb.hi[k] = m.planes[s[2 * k + 1].plane].d;
    }
    bb.held = 1;
  }
  patch_stamp_.assign(m.patch_solids.size(), 0);
  size_t most = 0;
  for (const PatchSolid& p : m.patch_solids) most = p.planes.size() > most ? p.planes.size() : most;
  front_.assign(most, 0);
  cross_.assign(most, 0);
}

Trace BrushTracer::trace_v46(const float start[3], const float end[3], const float mins[3],
                             const float maxs[3], int32_t mask, uint32_t model) {
  const Map& m = *map_;
  Sweep46 s{*this, m, {}, {}, {}, {}, {}, {}, {}, false, mask, {}, m.nodes.size() + m.leaves.size()};
  for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
  if (model >= m.models.size() || m.nodes.empty()) return s.r;
  // The box about its middle.
  for (int k = 0; k < 3; ++k) {
    const float mid = (mins[k] + maxs[k]) * 0.5f;
    s.size[0][k] = mins[k] - mid;
    s.size[1][k] = maxs[k] - mid;
    s.start[k] = start[k] + mid;
    s.end[k] = end[k] + mid;
  }
  for (int bits = 0; bits < 8; ++bits) {
    for (int k = 0; k < 3; ++k) s.offsets[bits][k] = s.size[(bits >> k) & 1][k];
  }
  for (int k = 0; k < 3; ++k) {
    if (s.start[k] < s.end[k]) {
      s.lo[k] = s.start[k] + s.size[0][k];
      s.hi[k] = s.end[k] + s.size[1][k];
    } else {
      s.lo[k] = s.end[k] + s.size[0][k];
      s.hi[k] = s.start[k] + s.size[1][k];
    }
  }
  const Model& md = m.models[model];
  const Sweep46::Run own_brushes{nullptr, md.first_brush, md.brush_count};
  const Sweep46::Run own_surfaces{nullptr, md.first_surface, md.surface_count};
  if (start[0] == end[0] && start[1] == end[1] && start[2] == end[2]) {
    if (model != 0) {
      s.test_runs(own_brushes, own_surfaces);
    } else {
      s.position_test();
    }
  } else {
    s.point = s.size[0][0] == 0 && s.size[0][1] == 0 && s.size[0][2] == 0;
    for (int k = 0; k < 3; ++k) s.extents[k] = s.point ? 0.0f : s.size[1][k];
    if (model != 0) {
      s.sweep_runs(own_brushes, own_surfaces);
    } else {
      s.node_sweep(0, 0, 1, s.start, s.end);
    }
  }
  if (s.r.fraction == 1) {
    for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
  } else {
    for (int k = 0; k < 3; ++k) s.r.end[k] = start[k] + s.r.fraction * (end[k] - start[k]);
  }
  return s.r;
}

int32_t BrushTracer::contents_v46(const float p[3], uint32_t model) const {
  const Map& m = *map_;
  const uint32_t* list = nullptr;
  uint32_t first = 0, count = 0;
  if (model != 0) {
    first = m.models[model].first_brush;
    count = m.models[model].brush_count;
  } else {
    if (m.nodes.empty()) return 0;
    int32_t at = 0;
    for (size_t steps = 0; at >= 0 && steps <= m.nodes.size(); ++steps) {
      const WalkNode& n = walk_[size_t(at)];
      const float d = n.type < 3 ? p[n.type] - n.d : dot(n.n, p) - n.d;
      at = n.child[d < 0 ? 1 : 0];
    }
    if (at >= 0) return 0;
    const Leaf& l = m.leaves[size_t(-(at + 1))];
    list = m.leaf_brushes.data();
    first = l.first_brush;
    count = l.brushes;
  }
  int32_t contents = 0;
  for (uint32_t k = 0; k < count; ++k) {
    const Brush& b = m.brushes[list ? list[first + k] : first + k];
    uint32_t i = 0;
    for (; i < b.sides; ++i) {
      const Plane& pl = m.planes[m.brush_sides[b.first_side + i].plane];
      if (dot(p, pl.n) > pl.d) break;
    }
    if (i == b.sides) contents |= b.contents;
  }
  return contents;
}

}  // namespace ge::brush
