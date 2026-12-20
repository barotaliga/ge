// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE BRUSH TRACE BY QUAKE III'S RULES (`TraceRules::q3`, trace.hpp): the box swept about its
// middle, the tree walked and a brush clipped (through crossing.hpp), a patch met
// (patch_clip.hpp), the position test.
// The comments below say where a double enters; every dot product is three float products summed
// left to right. The map's format decides only what is walked: a model's tree where it has one,
// else its own brushes and surfaces; a leaf's patches where the map has any.
//
// - **The box is centred first**: the trace moves the start and the end by the box's middle and
//   sweeps the symmetric box, so a slanted plane is pushed out by the same corner both ways.
// - **The stop** is 1/8 unit short of the plane hit (`kTraceEpsilonQ3`): the entering fraction is
//   (d1 − 1/8) / (d1 − d2), never below 0; a brush is passed by when the box starts in front of a
//   side and ends 1/8 or more in front of it (or no nearer).
// - **The tree**: a node's offset is the box's extent on an axial plane's axis, 2048 on any other
//   plane (0 for a point); a piece goes to one child only when both its ends are more than
//   offset + 1 from the plane. A leaf's contents are not asked: every brush and patch a leaf lists
//   is clipped, each once a trace.
// - **The position test** lists up to 1024 leaves the box grown by 1 touches, front child first;
//   a brush holds the box when the box's bounds touch the brush's (its six axial sides, when its
//   first six sides are those; a version 46 map's are read so unasked) and its corner is behind or
//   on every other side; a patch holds a box (never a point) that is behind or on a facet's plane
//   and all its borders. The answer is then all solid at fraction 0.
// - **A line through a patch** hits a facet's front where it crosses the facet's plane inside
//   every border; **a box** is clipped to a facet as to a brush made of the facet's plane, its
//   borders pushed out by the box, and its back, which never stops a move.
// - **What is reported**: the plane hit as stored (a patch facet's own plane for a line; for a
//   box the facet's plane pushed out by the box's corner), the surface flags and the texture of
//   the brush side or the patch, and the contents of the brush or the patch (unless the tracer
//   keeps a held solid's contents quiet: a sweep that never leaves a brush, a patch holding the
//   box).
// - **A capsule** (`trace_capsule`) walks the tree, lists the position test's leaves and meets a
//   patch as a line exactly as its box would; everywhere a plane is pushed out by the box's corner
//   it is pushed out by the radius instead and met by the nearer half sphere, and the bounds a
//   position test holds against a brush's are the capsule's.
//
// ge:summary The brush trace by Quake III's rules: centred box, tree walk, brush clip, position
// ge:summary test
// ge:keywords trace q3 rules sweep clip brush patch facet position-test epsilon offset
// ge:keywords symmetric-box centred signbits brush-model leaf-surfaces brush-bounds
// ge:keywords capsule sphere half-sphere radius
// ge:skill brush
// ge:test tests/brush_trace_q3_test.cpp
#include <cmath>
#include <cstring>

#include "brush/crossing.hpp"
#include "brush/patch_clip.hpp"
#include "brush/trace.hpp"

namespace ge::brush {

namespace {

constexpr int kPositionLeaves = 1024;  // the leaves a position test reads
constexpr float kSlantReach = 2048;    // a box's reach across a plane off the axes, in the tree
constexpr ClipRules kRules{kTraceEpsilonQ3, true};

using patch_clip::dot3;

// One axis of a box about its middle.
struct Halves {
  float mid, low, high;
};
Halves halves(float lo, float hi) {
  const float mid = (lo + hi) * 0.5f;
  return {mid, lo - mid, hi - mid};
}

}  // namespace

struct BrushTracer::SweepQ3 {
  BrushTracer& t;
  const Map& m;
  const int32_t mask;
  size_t budget;
  Trace r;
  float from[3], to[3];   // the move, of the box's middle
  float low[3], high[3];  // the box about its middle
  float corner[8][3];     // the corner that reaches a plane first, by the plane's sign bits
  float span[4] = {};     // the box's reach in the tree: along each axis, and across a slant
  float lo[3], hi[3];     // the bounds of all the move sweeps
  bool point = false;
  // A capsule's (`trace_capsule`): its radius, and its half spheres' centres from the middle.
  bool capsule = false;
  float radius = 0;
  float offset[3] = {};

  SweepQ3(BrushTracer& tracer, const float start[3], const float end[3], const float mins[3],
          const float maxs[3], int32_t mask_in, const float* axis)
      : t(tracer),
        m(*tracer.map_),
        mask(mask_in),
        budget(tracer.map_->nodes.size() + tracer.map_->leaves.size()) {
    for (int k = 0; k < 3; ++k) {
      const Halves h = halves(mins[k], maxs[k]);
      low[k] = h.low;
      high[k] = h.high;
      from[k] = start[k] + h.mid;
      to[k] = end[k] + h.mid;
      const bool rising = from[k] < to[k];
      lo[k] = (rising ? from[k] : to[k]) + h.low;
      hi[k] = (rising ? to[k] : from[k]) + h.high;
      r.end[k] = end[k];
    }
    for (int bits = 0; bits < 8; ++bits) {
      for (int k = 0; k < 3; ++k) corner[bits][k] = ((bits >> k) & 1) != 0 ? high[k] : low[k];
    }
    if (axis) shape_capsule(axis);
  }

  // The box becomes the capsule it stands for, and the bounds its sweep's.
  void shape_capsule(const float axis[3]) {
    capsule = true;
    radius = high[0] > high[2] ? high[2] : high[0];
    const float along = high[2] - radius;
    for (int k = 0; k < 3; ++k) {
      offset[k] = axis[k] * along;
      const bool rising = from[k] < to[k];
      const float reach = std::fabs(offset[k]);
      lo[k] = (rising ? from[k] : to[k]) - reach - radius;
      hi[k] = (rising ? to[k] : from[k]) + reach + radius;
    }
  }

  patch_clip::Move move() const { return {from, to, corner, capsule ? offset : nullptr, radius}; }

  // The solid the box stands in: the trace ends where it started. `told`: its contents reported.
  void held_by(int32_t contents, bool told = true) {
    r.start_solid = r.all_solid = true;
    r.fraction = 0;
    if (told) r.contents = contents;
  }

  // How far in front of a brush side's plane, pushed out by the box, a point of the move is. A
  // capsule pushes it out by its radius and meets it with its nearer half sphere.
  float ahead(const BrushSide& side, const float at[3]) const {
    const Plane& p = m.planes[side.plane];
    if (capsule) {
      const bool lower = dot3(p.n, offset) > 0;
      float q[3];
      for (int k = 0; k < 3; ++k) q[k] = lower ? at[k] - offset[k] : at[k] + offset[k];
      return dot3(q, p.n) - (p.d + radius);
    }
    return dot3(at, p.n) - (p.d - dot3(corner[t.plane_bits_[side.plane]], p.n));
  }

  bool fresh_brush(uint32_t b) {
    if (t.stamp_[b] == t.pass_) return false;
    t.stamp_[b] = t.pass_;
    return (m.brushes[b].contents & mask) != 0;
  }
  int32_t patch_texture(uint32_t p) const {
    return int32_t(m.surfaces[m.patch_grids[p].surface].texture);
  }
  bool fresh_patch(uint32_t p) {
    if (t.patch_stamp_[p] == t.pass_) return false;
    t.patch_stamp_[p] = t.pass_;
    return (m.textures[size_t(patch_texture(p))].contents & mask) != 0;
  }

  // Whether the brush holds the box where it stands: the swept bounds against the brush's, then
  // the box's corner against every side past the six axial ones (every side, where the brush's
  // first six are not those).
  bool holds(uint32_t bi) const {
    const Brush& b = m.brushes[bi];
    const Bounds& bb = t.bounds_[bi];
    if (b.sides == 0 || bb.held == kNoBounds) return false;
    const bool boxed = bb.held == kAxialFirst;
    for (int k = 0; boxed && k < 3; ++k) {
      if (lo[k] > bb.hi[k] || hi[k] < bb.lo[k]) return false;
    }
    for (uint32_t i = boxed ? 6 : 0; i < b.sides; ++i) {
      if (ahead(m.brush_sides[b.first_side + i], from) > 0) return false;
    }
    return true;
  }

  void clip_brush(uint32_t bi) {
    const Brush& b = m.brushes[bi];
    const BrushSide* sides = m.brush_sides.data() + b.first_side;
    const SolidPass s = pass_solid(int(b.sides), kRules, [&](int i) {
      return Ends{ahead(sides[i], from), ahead(sides[i], to)};
    });
    if (s.clear || b.sides == 0) return;
    if (s.starts_in) {
      r.start_solid = true;
      if (s.ends_in) held_by(b.contents, t.held_contents_);
    } else if (s.hits_before(r.fraction)) {
      const BrushSide& lead = sides[s.lead];
      r.fraction = s.slab.enter;
      r.plane = m.planes[lead.plane];
      r.texture = lead.texture;
      r.flags = lead.flags;
      r.value = lead.value;
      r.contents = b.contents;
    }
  }

  // A patch against the move: a line through its facets, or the box clipped to them. The plane
  // is the last facet's hit; the surface is told when the move got shorter.
  void clip_patch(uint32_t pi) {
    const PatchSolid& pc = m.patch_solids[pi];
    const patch_clip::Hit h =
        point ? patch_clip::line(pc, move(), kRules, r.fraction, t.front_.data(), t.cross_.data())
              : patch_clip::box(pc, move(), kRules, r.fraction);
    if (!h.hit) return;
    if (h.fraction < r.fraction) {
      const Texture& tex = m.textures[size_t(patch_texture(pi))];
      r.texture = patch_texture(pi);
      r.flags = int32_t(tex.flags);
      r.contents = tex.contents;
      r.value = 0;
    }
    r.fraction = h.fraction;
    r.plane.d = h.plane[3];
    for (int a = 0; a < 3; ++a) r.plane.n[a] = h.plane[a];
  }

  // A leaf's (or a brush model's) brushes and surfaces: `list` null reads the run itself.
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

  // The position test over a run; `r.all_solid` says whether something held the box.
  void stand_in(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count; ++k) {
      const uint32_t b = brushes.at(k);
      if (!fresh_brush(b) || !holds(b)) continue;
      held_by(m.brushes[b].contents);
      return;
    }
    for (uint32_t k = 0; k < surfaces.count; ++k) {
      const Surface& s = m.surfaces[surfaces.at(k)];
      if (s.patch < 0 || !fresh_patch(uint32_t(s.patch))) continue;
      if (!patch_clip::inside(m.patch_solids[size_t(s.patch)], move(), kRules)) continue;
      held_by(m.textures[s.texture].contents, t.held_contents_);
      return;
    }
  }

  void sweep_through(Run brushes, Run surfaces) {
    for (uint32_t k = 0; k < brushes.count && r.fraction != 0; ++k) {
      if (fresh_brush(brushes.at(k))) clip_brush(brushes.at(k));
    }
    for (uint32_t k = 0; k < surfaces.count && r.fraction != 0; ++k) {
      const int32_t p = m.surfaces[surfaces.at(k)].patch;
      if (p >= 0 && fresh_patch(uint32_t(p))) clip_patch(uint32_t(p));
    }
  }

  // What walk_pieces asks of a sweep (crossing.hpp). A piece goes to one child only when both its
  // ends are more than the reach and 1 from the plane.
  static constexpr double stop = kTraceEpsilonQ3;
  static constexpr float margin = 1;
  const BrushTracer::WalkNode& node(int32_t i) const { return t.walk_[size_t(i)]; }
  float reach(const BrushTracer::WalkNode& n) const { return span[n.type < 3 ? n.type : 3]; }
  void leaf(uint32_t i) {
    const Leaf& l = m.leaves[i];
    sweep_through(leaf_brushes(l), leaf_surfaces(l));
  }

  // A box with no low half is swept as a point: it reaches nowhere in the tree, pushes no plane
  // out, and meets a patch as a line.
  void begin_sweep() {
    point = low[0] == 0 && low[1] == 0 && low[2] == 0;
    if (point) std::memset(corner, 0, sizeof(corner));
    for (int k = 0; k < 3; ++k) span[k] = point ? 0.0f : high[k];
    span[3] = point ? 0.0f : kSlantReach;
  }

  // The position test down a tree: the leaves the box grown by 1 touches, listed front child
  // first, then read in that order.
  void stand(int32_t head) {
    float blo[3], bhi[3];
    for (int k = 0; k < 3; ++k) {
      blo[k] = from[k] + low[k] - 1;
      bhi[k] = from[k] + high[k] + 1;
    }
    std::vector<int32_t>& stack = t.stack_;
    stack.clear();
    stack.push_back(head);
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
      const BrushTracer::WalkNode& n = node(num);
      const Sides s = sides_of(n, blo, bhi);
      // The front child is read first: pushed last. A plane the box is on neither side of (a
      // number that is none) sends it down both.
      if (s.back || !s.front) stack.push_back(n.child[1]);
      if (s.front || !s.back) stack.push_back(n.child[0]);
    }
    for (int i = 0; i < leaves && !r.all_solid; ++i) {
      const Leaf& l = m.leaves[size_t(found[i])];
      stand_in(leaf_brushes(l), leaf_surfaces(l));
    }
  }
};

void BrushTracer::init_parts() {
  const Map& m = *map_;
  plane_bits_.resize(m.planes.size());
  for (size_t i = 0; i < m.planes.size(); ++i)
    plane_bits_[i] = uint8_t(patch_clip::sign_bits(m.planes[i].n));
  bounds_.resize(m.brushes.size());
  for (size_t i = 0; i < m.brushes.size(); ++i) {
    const Brush& b = m.brushes[i];
    Bounds& bb = bounds_[i];
    bb = Bounds{};
    bb.held = kNoBounds;
    if (size_t(b.first_side) + 6 > m.brush_sides.size()) continue;
    // The six sides from the brush's first, whatever it counts: −x, +x, −y, +y, −z, +z. A 46 map's
    // are read as those unasked; any other map's only when they are.
    const BrushSide* s = &m.brush_sides[b.first_side];
    bool axial = b.sides >= 6;
    for (int k = 0; k < 6 && axial && m.family != Family::v46; ++k) {
      const float* n = m.planes[s[k].plane].n;
      for (int a = 0; a < 3; ++a)
        axial = axial && n[a] == (a == k / 2 ? (k & 1 ? 1.0f : -1.0f) : 0.0f);
    }
    if (m.family != Family::v46 && !axial) {
      bb.held = kEverySide;
      continue;
    }
    for (int k = 0; k < 3; ++k) {
      bb.lo[k] = -m.planes[s[size_t(k) * 2].plane].d;
      bb.hi[k] = m.planes[s[size_t(k) * 2 + 1].plane].d;
    }
    bb.held = kAxialFirst;
  }
  patch_stamp_.assign(m.patch_solids.size(), 0);
  size_t most = 0;
  for (const PatchSolid& p : m.patch_solids) most = p.planes.size() > most ? p.planes.size() : most;
  front_.assign(most, 0);
  cross_.assign(most, 0);
}

Trace BrushTracer::trace_q3(const float start[3], const float end[3], const float mins[3],
                            const float maxs[3], int32_t mask, uint32_t model, const float* axis) {
  const Map& m = *map_;
  SweepQ3 s(*this, start, end, mins, maxs, mask, axis);
  if (model >= m.models.size() || m.leaves.empty()) return s.r;
  const Model& md = m.models[model];
  const bool tree = model_has_tree(model);
  // A model without a tree is read whole: its own brushes and surfaces.
  const SweepQ3::Run brushes{nullptr, md.first_brush, md.brush_count};
  const SweepQ3::Run surfaces{nullptr, md.first_surface,
                              m.patch_solids.empty() ? 0 : md.surface_count};
  const bool moves = start[0] != end[0] || start[1] != end[1] || start[2] != end[2];
  if (moves) s.begin_sweep();
  if (tree && moves) {
    walk_pieces(s, pieces_, md.head_node, s.from, s.to);
  } else if (tree) {
    s.stand(md.head_node);
  } else if (moves) {
    s.sweep_through(brushes, surfaces);
  } else {
    s.stand_in(brushes, surfaces);
  }
  for (int k = 0; k < 3 && s.r.fraction != 1; ++k)
    s.r.end[k] = start[k] + s.r.fraction * (end[k] - start[k]);
  return s.r;
}

}  // namespace ge::brush
