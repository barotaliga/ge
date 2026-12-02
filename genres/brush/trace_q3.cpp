// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE BRUSH TRACE BY QUAKE III'S RULES (`TraceRules::q3`, trace.hpp): the box swept about its
// middle, the tree walk, a brush clipped, a patch met (patch_clip.hpp), the position test.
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
//   the brush side or the patch, and the contents of the brush or the patch.
//
// ge:summary The brush trace by Quake III's rules: centred box, tree walk, brush clip, position
// ge:summary test
// ge:keywords trace q3 rules sweep clip brush patch facet position-test epsilon offset
// ge:keywords symmetric-box centred signbits brush-model leaf-surfaces brush-bounds
// ge:skill brush
// ge:test tests/brush_trace_q3_test.cpp
#include "brush/patch_clip.hpp"
#include "brush/trace.hpp"

namespace ge::brush {

namespace {

constexpr int kPositionLeaves = 1024;  // the leaves a position test reads
constexpr patch_clip::FacetRules kFacets{kTraceEpsilonQ3, true};

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace

struct BrushTracer::SweepQ3 {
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
  // every side past the six axial ones (every side, where the brush's first six are not those).
  void test_brush(uint32_t bi) {
    const Brush& b = m.brushes[bi];
    if (b.sides == 0) return;
    const Bounds& bb = t.bounds_[bi];
    if (bb.held == kNoBounds) return;
    uint32_t i = 0;
    if (bb.held == kAxialFirst) {
      for (int k = 0; k < 3; ++k) {
        if (lo[k] > bb.hi[k] || hi[k] < bb.lo[k]) return;
      }
      i = 6;
    }
    for (; i < b.sides; ++i) {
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
      if (d1 > 0 && (double(d2) >= kTraceEpsilonQ3 || d2 >= d1)) return;
      if (d1 <= 0 && d2 <= 0) continue;
      if (d1 > d2) {  // entering: the largest fraction, never below 0
        auto f = float((double(d1) - kTraceEpsilonQ3) / double(d1 - d2));
        if (f < 0) f = 0;
        if (f > enter) {
          enter = f;
          lead = &side;
        }
      } else {  // leaving: the smallest, never above 1
        auto f = float((double(d1) + kTraceEpsilonQ3) / double(d1 - d2));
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
      r.value = lead->value;
      r.contents = b.contents;
    }
  }

  patch_clip::Move move() const { return {start, end, offsets}; }

  // A patch against the move: a line through its facets, or the box clipped to them.
  void clip_patch(uint32_t pi) {
    const PatchSolid& pc = m.patch_solids[pi];
    const patch_clip::Hit h =
        point ? patch_clip::line(pc, move(), kFacets, r.fraction, t.front_.data(), t.cross_.data())
              : patch_clip::box(pc, move(), kFacets, r.fraction);
    if (!h.hit) return;
    for (int a = 0; a < 3; ++a) r.plane.n[a] = h.plane[a];
    r.plane.d = h.plane[3];
    if (h.fraction < r.fraction) {
      const uint32_t tex = m.surfaces[m.patch_grids[pi].surface].texture;
      r.texture = int32_t(tex);
      r.flags = int32_t(m.textures[tex].flags);
      r.value = 0;
      r.contents = m.textures[tex].contents;
    }
    r.fraction = h.fraction;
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
      if (patch_clip::inside(m.patch_solids[size_t(p)], move(), kFacets)) {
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

  Run leaf_brushes(const Leaf& l) const {
    return {m.leaf_brushes.data(), l.first_brush, l.brushes};
  }
  Run leaf_surfaces(const Leaf& l) const {
    return {m.marks.data(), l.first_mark, m.patch_solids.empty() ? 0 : l.marks};
  }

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
        far = float((double(t1 + offset) + kTraceEpsilonQ3) * double(idist));
        near = float((double(t1 - offset) + kTraceEpsilonQ3) * double(idist));
      } else if (t1 > t2) {
        const auto idist = float(1.0 / double(t1 - t2));
        side = 0;
        far = float((double(t1 - offset) - kTraceEpsilonQ3) * double(idist));
        near = float((double(t1 + offset) + kTraceEpsilonQ3) * double(idist));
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

  void position_test(int32_t head) {
    float blo[3], bhi[3];
    for (int k = 0; k < 3; ++k) {
      blo[k] = start[k] + size[0][k] - 1;
      bhi[k] = start[k] + size[1][k] + 1;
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
                            const float maxs[3], int32_t mask, uint32_t model) {
  const Map& m = *map_;
  SweepQ3 s{
      *this, m, {}, {}, {}, {}, {}, {}, {}, false, mask, {}, m.nodes.size() + m.leaves.size()};
  for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
  if (model >= m.models.size() || m.leaves.empty()) return s.r;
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
  const bool tree = model_has_tree(model);
  const SweepQ3::Run own_brushes{nullptr, md.first_brush, md.brush_count};
  const SweepQ3::Run own_surfaces{nullptr, md.first_surface,
                                  m.patch_solids.empty() ? 0 : md.surface_count};
  if (start[0] == end[0] && start[1] == end[1] && start[2] == end[2]) {
    if (tree) {
      s.position_test(md.head_node);
    } else {
      s.test_runs(own_brushes, own_surfaces);
    }
  } else {
    s.point = s.size[0][0] == 0 && s.size[0][1] == 0 && s.size[0][2] == 0;
    for (int k = 0; k < 3; ++k) s.extents[k] = s.point ? 0.0f : s.size[1][k];
    if (tree) {
      s.node_sweep(md.head_node, 0, 1, s.start, s.end);
    } else {
      s.sweep_runs(own_brushes, own_surfaces);
    }
  }
  if (s.r.fraction == 1) {
    for (int k = 0; k < 3; ++k) s.r.end[k] = end[k];
  } else {
    for (int k = 0; k < 3; ++k) s.r.end[k] = start[k] + s.r.fraction * (end[k] - start[k]);
  }
  return s.r;
}

}  // namespace ge::brush
