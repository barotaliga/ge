// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE BRUSH TRACE BY QUAKE II'S RULES (`TraceRules::q2`, trace.hpp): the position test, the sweep
// down the node tree, clipping to a brush, a patch met (patch_clip.hpp); and what any rules share:
// the tracer's making, the rules chosen a trace, the contents at a point. Every float rule is
// fixed (tests/golden/brush_trace.txt); the comments below say where a double enters.
//
// - **The position test** (start equals end): every leaf the box grown by 1 touches, front child
//   first; the first brush the box is inside of (its corner for each side, behind or on the side's
//   plane) makes the trace all solid and start solid at fraction 0, with that brush's contents.
// - **The sweep** walks the node tree from the model's head node with the piece's fractions and
//   points. A node's offset is the box's reach across its plane: the box's extent on an axial
//   plane's axis (type 0..2: only that coordinate is tested), else the extents times the normal's
//   magnitudes, each product in float and their sum in double. A piece wholly in front of the
//   offset goes to the front child, wholly behind −offset to the back; otherwise it is split at
//   the near and far fractions, each (t1 ∓ offset ± 1/32) × (1 / (t1 − t2)), the sum and the
//   reciprocal rounded to float, the product in double, held to 0..1. A leaf whose contents miss
//   the mask is skipped (a map whose leaves hold no contents skips none); each of its brushes is
//   clipped once a trace.
// - **Clipping to a brush** uses the whole trace's start and end: each side's plane is pushed out
//   by the box's corner; the entering fraction is the largest (d1 − 1/32) / (d1 − d2), the leaving
//   the smallest (d1 + 1/32) / (d1 − d2), each in double rounded to float. A box that never starts
//   out is start solid (and all solid when it never gets out); otherwise an entering fraction
//   below the leaving one and the trace's fraction becomes the trace's, with the plane, the side's
//   surface and the brush's contents. So a trace stops 1/32 short of the plane it hits.
// - **A curved patch** (patch_solid.hpp, patch_clip.hpp) is met facet by facet: a line where it
//   crosses a facet's front inside every border, a box as a thin brush of the facet's plane, its
//   borders each pushed out by the corner its outward face meets first, and its back; the stop is
//   1/32 and the plane reported is the one hit as the patch holds it, facing out. A position test
//   finds a box (never a point) that is behind or on a facet's plane and all its borders.
// - The end point is the end at fraction 1, else start + fraction × (end − start) in float.
//
// ge:summary The brush trace by Quake II's rules, the rules chosen a trace, and point contents
// ge:keywords trace sweep clip brush position-test point-contents epsilon offset idist q2 rules
// ge:keywords patch facet brush-model leaf-contents set_rules
// ge:skill brush
// ge:test tests/brush_trace_test.cpp
#include "brush/trace.hpp"
#include "brush/patch_clip.hpp"

namespace ge::brush {

namespace {

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float mag(float x) { return x < 0 ? -x : x; }
constexpr patch_clip::FacetRules kFacets{kTraceEpsilon, false};

}  // namespace

struct BrushTracer::Sweep {
  BrushTracer& t;
  const Map& m;
  float start[3], end[3], mins[3], maxs[3], extents[3];
  float offsets[8][3];  // the box's corner that reaches a plane first, by the plane's sign bits
  bool point = false;
  int32_t mask = 0;
  Trace r;
  size_t budget = 0;  // nodes and leaves the walk may still visit

  // A side's plane pushed out by the box's corner (its max on axes where the normal is negative,
  // its min elsewhere): the plane's distance less the corner's dot with the normal.
  float pushed(const Plane& p) const {
    if (point) return p.d;
    float ofs[3];
    for (int k = 0; k < 3; ++k) ofs[k] = p.n[k] < 0 ? maxs[k] : mins[k];
    return p.d - dot(ofs, p.n);
  }

  // Whether the brush is new to this trace and shares the mask (it is stamped either way).
  bool fresh(uint32_t b) {
    if (t.stamp_[b] == t.pass_) return false;
    t.stamp_[b] = t.pass_;
    return (m.brushes[b].contents & mask) != 0 && m.brushes[b].sides > 0;
  }

  void clip(const Brush& b) {
    float enter = -1, leave = 1;
    bool gets_out = false, starts_out = false;
    const BrushSide* lead = nullptr;
    for (uint32_t i = 0; i < b.sides; ++i) {
      const BrushSide& side = m.brush_sides[b.first_side + i];
      const Plane& p = m.planes[side.plane];
      const float dist = pushed(p);
      const float d1 = dot(start, p.n) - dist;
      const float d2 = dot(end, p.n) - dist;
      if (d2 > 0) gets_out = true;
      if (d1 > 0) starts_out = true;
      if (d1 > 0 && d2 >= d1) return;  // in front of this side and not coming closer
      if (d1 <= 0 && d2 <= 0) continue;
      const float span = d1 - d2;
      if (d1 > d2) {  // entering: the largest fraction
        const auto f = float((double(d1) - kTraceEpsilon) / double(span));
        if (f > enter) {
          enter = f;
          lead = &side;
        }
      } else {  // leaving: the smallest
        const auto f = float((double(d1) + kTraceEpsilon) / double(span));
        if (f < leave) leave = f;
      }
    }
    if (!starts_out) {
      r.start_solid = true;
      if (!gets_out) {
        r.all_solid = true;
        if (t.extended()) {  // stopped where it stands, the brush named
          r.fraction = 0;
          r.contents = b.contents;
        }
      }
      return;
    }
    if (enter < leave && enter > -1 && enter < r.fraction && lead) {
      r.fraction = enter < 0 ? 0 : enter;
      r.plane = m.planes[lead->plane];
      r.texture = lead->texture;
      r.flags = lead->flags;
      r.value = lead->value;
      r.contents = b.contents;
    }
  }

  bool inside(const Brush& b) const {
    for (uint32_t i = 0; i < b.sides; ++i) {
      const Plane& p = m.planes[m.brush_sides[b.first_side + i].plane];
      if (dot(start, p.n) - pushed(p) > 0) return false;
    }
    return true;
  }

  // A patch new to this trace whose contents share the mask (it is stamped either way).
  bool fresh_patch(uint32_t p) {
    if (t.patch_stamp_[p] == t.pass_) return false;
    t.patch_stamp_[p] = t.pass_;
    return (m.textures[m.surfaces[m.patch_grids[p].surface].texture].contents & mask) != 0;
  }

  void clip_patch(uint32_t pi) {
    const PatchSolid& pc = m.patch_solids[pi];
    const patch_clip::Move mv{start, end, offsets};
    const patch_clip::Hit h =
        point ? patch_clip::line(pc, mv, kFacets, r.fraction, t.front_.data(), t.cross_.data())
              : patch_clip::box(pc, mv, kFacets, r.fraction);
    if (!h.hit || !(h.fraction < r.fraction)) return;
    const uint32_t tex = m.surfaces[m.patch_grids[pi].surface].texture;
    r.fraction = h.fraction;
    for (int a = 0; a < 3; ++a) r.plane.n[a] = h.plane[a];
    r.plane.d = h.plane[3];
    r.plane.type = 3;
    r.texture = int32_t(tex);
    r.flags = int32_t(m.textures[tex].flags);
    r.value = 0;
    r.contents = m.textures[tex].contents;
  }

  // A leaf's (or a model's own) brushes and surfaces: `list` null reads the run itself.
  struct Run {
    const uint32_t* list;
    uint32_t first, count;
    uint32_t at(uint32_t k) const { return list ? list[first + k] : first + k; }
  };
  Run leaf_brushes(const Leaf& l) const {
    return {m.leaf_brushes.data(), l.first_brush, l.brushes};
  }
  Run leaf_surfaces(const Leaf& l) const {
    return {m.marks.data(), l.first_mark, m.patch_solids.empty() ? 0 : l.marks};
  }

  void sweep_runs(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count; ++k) {
      const uint32_t b = brushes.at(k);
      if (!fresh(b)) continue;
      clip(m.brushes[b]);
      if (r.fraction == 0) return;
    }
    for (uint32_t k = 0; k < surfaces.count; ++k) {
      const int32_t p = m.surfaces[surfaces.at(k)].patch;
      if (p < 0 || !fresh_patch(uint32_t(p))) continue;
      clip_patch(uint32_t(p));
      if (r.fraction == 0) return;
    }
  }

  // The position test over a run: true when something holds the box.
  bool test_runs(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count; ++k) {
      const uint32_t b = brushes.at(k);
      if (!fresh(b) || !inside(m.brushes[b])) continue;
      r.start_solid = r.all_solid = true;
      r.fraction = 0;
      r.contents = m.brushes[b].contents;
      return true;
    }
    if (point) return false;
    for (uint32_t k = 0; k < surfaces.count; ++k) {
      const int32_t p = m.surfaces[surfaces.at(k)].patch;
      if (p < 0 || !fresh_patch(uint32_t(p))) continue;
      if (!patch_clip::inside(m.patch_solids[size_t(p)], {start, end, offsets}, kFacets)) continue;
      r.start_solid = r.all_solid = true;
      r.fraction = 0;
      r.contents = m.textures[m.surfaces[surfaces.at(k)].texture].contents;
      return true;
    }
    return false;
  }

  // Whether a leaf's contents let the mask in. A map whose leaves hold none lets every mask in.
  bool leaf_open(uint32_t leaf) const {
    return m.family == Family::v46 || (t.leaf_contents(leaf) & mask) != 0;
  }

  void leaf_sweep(uint32_t leaf) {
    const Leaf& l = m.leaves[leaf];
    if (!leaf_open(leaf)) return;
    sweep_runs(leaf_brushes(l), leaf_surfaces(l));
  }

  void node_sweep(int32_t num, float p1f, float p2f, const float p1[3], const float p2[3]) {
    const BrushTracer::WalkNode* nodes = t.walk_.data();
    float t1, t2, offset;
    const BrushTracer::WalkNode* at;
    // Down the tree while the piece lies wholly on one side of each node's plane.
    for (;;) {
      if (r.fraction <= p1f || budget == 0) return;
      --budget;
      if (num < 0) {
        leaf_sweep(uint32_t(-(num + 1)));
        return;
      }
      at = &nodes[size_t(num)];
      const BrushTracer::WalkNode& p = *at;
      if (p.type < 3) {
        t1 = p1[p.type] - p.d;
        t2 = p2[p.type] - p.d;
        offset = extents[p.type];
      } else {
        t1 = dot(p1, p.n) - p.d;
        t2 = dot(p2, p.n) - p.d;
        // Each product in float, the sum in double.
        offset = point ? 0.0f
                       : float(double(mag(extents[0] * p.n[0])) + double(mag(extents[1] * p.n[1])) +
                               double(mag(extents[2] * p.n[2])));
      }
      if (t1 >= offset && t2 >= offset) {
        num = p.child[0];
        continue;
      }
      if (t1 < -offset && t2 < -offset) {
        num = p.child[1];
        continue;
      }
      break;
    }
    const BrushTracer::WalkNode& node = *at;
    int side;
    float near, far;
    if (t1 < t2) {
      const auto idist = float(1.0 / double(t1 - t2));
      side = 1;
      far = float((double(t1 + offset) + kTraceEpsilon) * double(idist));
      near = float((double(t1 - offset) + kTraceEpsilon) * double(idist));
    } else if (t1 > t2) {
      const auto idist = float(1.0 / double(t1 - t2));
      side = 0;
      far = float((double(t1 - offset) - kTraceEpsilon) * double(idist));
      near = float((double(t1 + offset) + kTraceEpsilon) * double(idist));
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
    for (int k = 0; k < 3; ++k) mid[k] = p1[k] + near * (p2[k] - p1[k]);
    node_sweep(node.child[side], p1f, midf, p1, mid);
    midf = p1f + (p2f - p1f) * far;
    for (int k = 0; k < 3; ++k) mid[k] = p1[k] + far * (p2[k] - p1[k]);
    node_sweep(node.child[side ^ 1], midf, p2f, mid, p2);
  }

  // Which sides of plane `p` the box [lo, hi] touches: 1 front, 2 back, 3 both.
  static int box_side(const Plane& p, const float lo[3], const float hi[3]) {
    if (p.type < 3) {
      if (p.d <= lo[p.type]) return 1;
      if (p.d >= hi[p.type]) return 2;
      return 3;
    }
    float a[3], b[3];  // the corners farthest along the normal and against it
    for (int k = 0; k < 3; ++k) {
      a[k] = p.n[k] < 0 ? lo[k] : hi[k];
      b[k] = p.n[k] < 0 ? hi[k] : lo[k];
    }
    int s = 0;
    if (dot(a, p.n) >= p.d) s |= 1;
    if (dot(b, p.n) < p.d) s |= 2;
    return s;
  }

  void position_test(int32_t head) {
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) {
      lo[k] = start[k] + mins[k] - 1;
      hi[k] = start[k] + maxs[k] + 1;
    }
    std::vector<int32_t>& stack = t.stack_;
    stack.clear();
    stack.push_back(head);
    while (!stack.empty() && budget > 0) {
      --budget;
      const int32_t num = stack.back();
      stack.pop_back();
      if (num < 0) {
        const Leaf& l = m.leaves[size_t(-(num + 1))];
        if (!leaf_open(uint32_t(-(num + 1)))) continue;
        if (test_runs(leaf_brushes(l), leaf_surfaces(l))) return;
        continue;
      }
      const Node& node = m.nodes[size_t(num)];
      const int s = box_side(m.planes[node.plane], lo, hi);
      // The front child is visited first: pushed last.
      if (s & 2) stack.push_back(node.child[1]);
      if (s & 1) stack.push_back(node.child[0]);
    }
  }
};

BrushTracer::BrushTracer(const Map& map) : BrushTracer(map, map_rules(map.family)) {}

BrushTracer::BrushTracer(const Map& map, TraceRules rules)
    : map_(&map), rules_(rules), stamp_(map.brushes.size(), 0) {
  stack_.reserve(64);
  walk_.resize(map.nodes.size());
  for (size_t i = 0; i < map.nodes.size(); ++i) {
    const Node& n = map.nodes[i];
    const Plane& p = map.planes[n.plane];
    WalkNode& w = walk_[i];
    for (int k = 0; k < 3; ++k) w.n[k] = p.n[k];
    w.d = p.d;
    w.child[0] = n.child[0];
    w.child[1] = n.child[1];
    w.type = p.type;
    w.pad = 0;
  }
  init_parts();
}

Trace BrushTracer::trace(const float start[3], const float end[3], const float mins[3],
                         const float maxs[3], int32_t mask, uint32_t model) {
  if (++pass_ == 0) {  // the stamps wrapped: start them again
    for (uint32_t& s : stamp_) s = 0;
    for (uint32_t& s : patch_stamp_) s = 0;
    pass_ = 1;
  }
  return rules_ == TraceRules::q3 ? trace_q3(start, end, mins, maxs, mask, model)
                                  : trace_q2(start, end, mins, maxs, mask, model);
}

Trace BrushTracer::trace_q2(const float start[3], const float end[3], const float mins[3],
                            const float maxs[3], int32_t mask, uint32_t model) {
  const Map& m = *map_;
  Sweep s{*this, m, {}, {}, {}, {}, {}, {}, false, mask, {}, m.nodes.size() + m.leaves.size()};
  bool point = true;
  for (int k = 0; k < 3; ++k) {
    s.start[k] = start[k];
    s.end[k] = end[k];
    s.mins[k] = mins[k];
    s.maxs[k] = maxs[k];
    s.extents[k] = -mins[k] > maxs[k] ? -mins[k] : maxs[k];
    point = point && mins[k] == 0 && maxs[k] == 0;
  }
  s.point = point;
  if (point) {
    for (float& e : s.extents) e = 0;
  }
  for (int bits = 0; bits < 8; ++bits) {
    for (int k = 0; k < 3; ++k) s.offsets[bits][k] = (bits >> k) & 1 ? maxs[k] : mins[k];
  }
  if (model >= m.models.size() || (m.brushes.empty() && m.patch_solids.empty())) {
    for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
    return s.r;
  }
  const Model& md = m.models[model];
  const bool tree = model_has_tree(model);
  const Sweep::Run own_brushes{nullptr, md.first_brush, md.brush_count};
  const Sweep::Run own_surfaces{nullptr, md.first_surface,
                                m.patch_solids.empty() ? 0 : md.surface_count};
  if (start[0] == end[0] && start[1] == end[1] && start[2] == end[2]) {
    if (tree) {
      s.position_test(md.head_node);
    } else {
      s.test_runs(own_brushes, own_surfaces);
    }
    for (int k = 0; k < 3; ++k) s.r.end[k] = start[k];
    return s.r;
  }
  if (tree) {
    s.node_sweep(md.head_node, 0, 1, s.start, s.end);
  } else {
    s.sweep_runs(own_brushes, own_surfaces);
  }
  if (s.r.fraction == 1) {
    for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
  } else {
    for (int k = 0; k < 3; ++k) s.r.end[k] = start[k] + s.r.fraction * (end[k] - start[k]);
  }
  return s.r;
}

int32_t BrushTracer::contents(const float p[3], uint32_t model) const {
  const Map& m = *map_;
  if (model >= m.models.size() || m.leaves.empty()) return 0;
  if (m.family == Family::v46) return contents_brushes(p, model);
  int32_t at = m.models[model].head_node;
  for (size_t steps = 0; at >= 0 && steps <= m.nodes.size(); ++steps) {
    const Node& n = m.nodes[size_t(at)];
    const Plane& pl = m.planes[n.plane];
    const float d = pl.type < 3 ? p[pl.type] - pl.d : dot(p, pl.n) - pl.d;
    at = n.child[d < 0 ? 1 : 0];
  }
  if (at >= 0) return 0;
  return leaf_contents(uint32_t(-(at + 1)));
}

int32_t BrushTracer::contents_brushes(const float p[3], uint32_t model) const {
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

void BrushTracer::set_extended(bool on) {
  wide_.clear();
  if (!on) return;
  const Map& m = *map_;
  wide_.resize(m.leaves.size());
  for (size_t i = 0; i < m.leaves.size(); ++i) {
    const Leaf& l = m.leaves[i];
    wide_[i] = l.contents;
    if (i == 0) continue;  // the shared outside leaf keeps its own
    for (uint32_t k = 0; k < l.brushes; ++k)
      wide_[i] |= m.brushes[m.leaf_brushes[l.first_brush + k]].contents;
  }
  if (wide_.empty()) wide_.push_back(0);  // a map with no leaves: still marked extended
}

}  // namespace ge::brush
