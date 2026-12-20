// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE BRUSH TRACE BY QUAKE II'S RULES (`TraceRules::q2`, trace.hpp): the position test, the sweep
// down the node tree and clipping to a brush (both through crossing.hpp, with the other rules), a
// patch met (patch_clip.hpp); and what any rules share:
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
#include "brush/crossing.hpp"
#include "brush/patch_clip.hpp"

namespace ge::brush {

namespace {

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float mag(float x) { return x < 0 ? -x : x; }
constexpr ClipRules kRules{kTraceEpsilon, false};

}  // namespace

struct BrushTracer::Sweep {
  BrushTracer& t;
  const Map& m;
  float start[3], end[3], mins[3], maxs[3], extents[3];
  float corner[8][3];  // the box's corner that reaches a plane first, by the plane's sign bits
  bool point = false;
  int32_t mask = 0;
  Trace r;
  size_t budget = 0;  // nodes and leaves the walk may still visit

  // The move and its box. A box of no size is a point: it has no extents.
  void take_box(const float from[3], const float to[3], const float lo[3], const float hi[3]) {
    point = true;
    for (int k = 0; k < 3; ++k) point = point && lo[k] == 0 && hi[k] == 0;
    for (int k = 0; k < 3; ++k) {
      start[k] = from[k];
      end[k] = r.end[k] = to[k];
      mins[k] = lo[k];
      maxs[k] = hi[k];
      const float widest = -lo[k] > hi[k] ? -lo[k] : hi[k];
      extents[k] = point ? 0.0f : widest;
    }
    for (int bits = 0; bits < 8; ++bits) {
      for (int k = 0; k < 3; ++k) corner[bits][k] = ((bits >> k) & 1) != 0 ? hi[k] : lo[k];
    }
  }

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

  // How far in front of a side's plane, pushed out by the box, a point of the move is.
  float ahead(const BrushSide& side, const float at[3]) const {
    const Plane& p = m.planes[side.plane];
    return dot(at, p.n) - pushed(p);
  }

  void clip(const Brush& b) {
    const BrushSide* sides = m.brush_sides.data() + b.first_side;
    const SolidPass s = pass_solid(int(b.sides), kRules, [&](int i) {
      return Ends{ahead(sides[i], start), ahead(sides[i], end)};
    });
    if (s.clear) return;
    if (s.starts_in) {
      r.start_solid = true;
      if (s.ends_in) r.all_solid = true;
      if (s.ends_in && t.extended()) {  // stopped where it stands, the brush named
        r.fraction = 0;
        r.contents = b.contents;
      }
    } else if (s.hits_before(r.fraction)) {
      const BrushSide& lead = sides[s.lead];
      r.fraction = s.slab.enter < 0 ? 0 : s.slab.enter;
      r.plane = m.planes[lead.plane];
      r.texture = lead.texture;
      r.flags = lead.flags;
      r.value = lead.value;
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
    const patch_clip::Move mv{start, end, corner};
    const patch_clip::Hit h =
        point ? patch_clip::line(pc, mv, kRules, r.fraction, t.front_.data(), t.cross_.data())
              : patch_clip::box(pc, mv, kRules, r.fraction);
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
      if (!patch_clip::inside(m.patch_solids[size_t(p)], {start, end, corner}, kRules)) continue;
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

  // What walk_pieces asks of a sweep (crossing.hpp). A piece goes to one child when both its
  // ends are the reach or more in front of the plane, or more than the reach behind it.
  static constexpr double stop = kTraceEpsilon;
  static constexpr float margin = 0;
  const BrushTracer::WalkNode& node(int32_t i) const { return t.walk_[size_t(i)]; }
  // The box's reach across a node's plane: its extent on an axial plane's axis, else the extents
  // times the normal's magnitudes, each product in float and their sum in double.
  float reach(const BrushTracer::WalkNode& n) const {
    if (n.type < 3) return extents[n.type];
    if (point) return 0;
    double sum = 0;
    for (int k = 0; k < 3; ++k) sum += double(mag(extents[k] * n.n[k]));
    return float(sum);
  }
  void leaf(uint32_t i) {
    if (leaf_open(i)) sweep_runs(leaf_brushes(m.leaves[i]), leaf_surfaces(m.leaves[i]));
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
      const Sides s = sides_of(m.planes[node.plane], lo, hi);
      // The front child is visited first: pushed last.
      if (s.back) stack.push_back(node.child[1]);
      if (s.front) stack.push_back(node.child[0]);
    }
  }
};

BrushTracer::BrushTracer(const Map& map) : BrushTracer(map, map_rules(map.family)) {}

BrushTracer::BrushTracer(const Map& map, TraceRules rules)
    : map_(&map), rules_(rules), stamp_(map.brushes.size(), 0) {
  stack_.reserve(64);
  pieces_.reserve(64);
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
  return trace_by_rules(start, end, mins, maxs, mask, model, nullptr);
}

Trace BrushTracer::trace_capsule(const float start[3], const float end[3], const float mins[3],
                                 const float maxs[3], int32_t mask, uint32_t model,
                                 const float axis[3]) {
  static constexpr float kUp[3] = {0, 0, 1};
  return trace_by_rules(start, end, mins, maxs, mask, model, axis ? axis : kUp);
}

Trace BrushTracer::trace_by_rules(const float start[3], const float end[3], const float mins[3],
                                  const float maxs[3], int32_t mask, uint32_t model,
                                  const float* axis) {
  if (++pass_ == 0) {  // the stamps wrapped: start them again
    for (uint32_t& s : stamp_) s = 0;
    for (uint32_t& s : patch_stamp_) s = 0;
    pass_ = 1;
  }
  return rules_ == TraceRules::q3 ? trace_q3(start, end, mins, maxs, mask, model, axis)
                                  : trace_q2(start, end, mins, maxs, mask, model);
}

Trace BrushTracer::trace_q2(const float start[3], const float end[3], const float mins[3],
                            const float maxs[3], int32_t mask, uint32_t model) {
  const Map& m = *map_;
  Sweep s{*this, m, {}, {}, {}, {}, {}, {}, false, mask, {}, m.nodes.size() + m.leaves.size()};
  s.take_box(start, end, mins, maxs);
  if (model >= m.models.size() || (m.brushes.empty() && m.patch_solids.empty())) return s.r;
  const Model& md = m.models[model];
  const bool tree = model_has_tree(model);
  const bool moves = start[0] != end[0] || start[1] != end[1] || start[2] != end[2];
  // A model without a tree is read whole: its own brushes and surfaces.
  const Sweep::Run brushes{nullptr, md.first_brush, md.brush_count};
  const Sweep::Run surfaces{nullptr, md.first_surface,
                            m.patch_solids.empty() ? 0 : md.surface_count};
  if (tree && moves) {
    walk_pieces(s, pieces_, md.head_node, s.start, s.end);
  } else if (tree) {
    s.position_test(md.head_node);
  } else if (moves) {
    s.sweep_runs(brushes, surfaces);
  } else {
    s.test_runs(brushes, surfaces);
  }
  for (int k = 0; k < 3; ++k) {
    if (!moves) {
      s.r.end[k] = start[k];
    } else if (s.r.fraction != 1) {
      s.r.end[k] = start[k] + s.r.fraction * (end[k] - start[k]);
    }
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
