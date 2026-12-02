// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A BOX SWEPT THROUGH A MAP'S BRUSHES (38): where a box (mins, maxs about a point) moving from a
// start to an end first touches a brush whose contents share a bit with a mask, and the contents
// at a point. The trace a version 38 map's player move, shots and monsters collide through; every
// float rule below is fixed so the bits are the same everywhere (tests/golden/brush_trace.txt).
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
//   the mask is skipped; each of its brushes is clipped once a trace.
// - **Clipping to a brush** uses the whole trace's start and end: each side's plane is pushed out
//   by the box's corner; the entering fraction is the largest (d1 − 1/32) / (d1 − d2), the leaving
//   the smallest (d1 + 1/32) / (d1 − d2), each in double rounded to float. A box that never starts
//   out is start solid (and all solid when it never gets out); otherwise an entering fraction
//   below the leaving one and the trace's fraction becomes the trace's, with the plane, the side's
//   surface and the brush's contents. So a trace stops 1/32 short of the plane it hits.
// - The end point is the end at fraction 1, else start + fraction × (end − start) in float.
//
// A trace through a model other than the world reads that model's head node: the caller moves the
// points into the model's frame (entities, rotation and the area tree are the game's). A map
// whose tree shares a node between parents still ends: the walk stops after visiting as many
// nodes and leaves as the map has.
//
// A VERSION 46 MAP is traced by its own rules (trace_v46.cpp), through its brushes and its curved
// patches (patch_solid.hpp), the answer in the same `Trace`:
//
// - **The box is centred first**: the trace moves the start and the end by the box's middle and
//   sweeps the symmetric box, so a slanted plane is pushed out by the same corner both ways.
// - **The stop** is 1/8 unit short of the plane hit (`kTraceEpsilon46`): the entering fraction is
//   (d1 − 1/8) / (d1 − d2), never below 0; a brush is passed by when the box starts in front of a
//   side and ends 1/8 or more in front of it (or no nearer).
// - **The tree**: a node's offset is the box's extent on an axial plane's axis, 2048 on any other
//   plane (0 for a point); a piece goes to one child only when both its ends are more than
//   offset + 1 from the plane. Leaves have no contents of their own: every brush and patch a
//   leaf lists is clipped, each once a trace.
// - **A brush model** (`model` > 0) has no tree: its own brushes and its own surfaces' patches are
//   clipped in order.
// - **The position test** lists up to 1024 leaves the box grown by 1 touches, front child first;
//   a brush holds the box when the box's bounds touch the brush's (its six axial sides) and its
//   corner is behind or on every other side; a patch holds a box (never a point) that is behind
//   or on a facet's plane and all its borders. The answer is then all solid at fraction 0.
// - **A line through a patch** hits a facet's front where it crosses the facet's plane inside
//   every border; **a box** is clipped to a facet as to a brush made of the facet's plane, its
//   borders pushed out by the box, and its back, which never stops a move.
// - **What is reported**: the plane hit as stored (a patch facet's own plane for a line; for a
//   box the facet's plane pushed out by the box's corner), the surface flags and the texture of
//   the brush side or the patch, and the contents of the brush or the patch.
// - **Contents at a point**: the OR of the contents of every brush of the point's leaf (or of the
//   model) that holds it, a point on a side counting as inside.
//
// ge:summary A box swept through a version 38 or 46 map's brushes and patches; contents at a point
// ge:keywords trace sweep box brush clip position-test start-solid all-solid fraction epsilon
// ge:keywords point-contents mask contents surface plane head-node leaf-brushes collision
// ge:keywords extended-contents extended-limits v46 patch curve facet surface-flags symmetric-box
// ge:skill brush
// ge:test tests/brush_trace_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

// The distance a trace stops short of the plane it hits (38), and in a version 46 map.
inline constexpr double kTraceEpsilon = 0.03125;
inline constexpr double kTraceEpsilon46 = 0.125;

struct Trace {
  bool all_solid = false;    // the box never left a solid
  bool start_solid = false;  // the box started inside a solid
  float fraction = 1;        // how far it went, 0..1 (1: it hit nothing)
  float end[3] = {};
  Plane plane;  // the plane hit (its normal faces the box), when fraction < 1
  // The hit side's surface: its texture (−1: none), flags and value. 46: the brush side's or the
  // patch's shader and its surface flags; value 0.
  int32_t texture = -1;
  int32_t flags = 0, value = 0;
  int32_t contents = 0;  // the hit brush's contents
};

// Traces a map, keeping which brushes a trace has clipped. Build one for a map and reuse it: a
// trace allocates nothing once built. The map must outlive it.
class BrushTracer {
 public:
  explicit BrushTracer(const Map& map);

  // The box (mins, maxs) swept from `start` to `end` through model `model`'s brushes whose
  // contents share a bit with `mask`.
  Trace trace(const float start[3], const float end[3], const float mins[3], const float maxs[3],
              int32_t mask, uint32_t model = 0);
  // The contents of the leaf `p` falls in, through model `model`'s tree (0 for a map with no
  // brushes in that leaf: the leaf's contents are the OR of the brushes that fill it). 46: the
  // OR of the contents of the brushes of that leaf, or of the model, that hold `p`.
  int32_t contents(const float p[3], uint32_t model = 0) const;
  // THE EXTENDED MODE (a Quake II game with the protocol extensions; off by default): each leaf
  // but leaf 0 also holds the OR of its brushes' contents, so a trace walks into a solid leaf
  // whose brushes the mask asks for (a player clip inside a wall's leaf) and `contents` answers
  // that wider value; and a sweep that starts and ends inside one brush stops at fraction 0 with
  // that brush's contents, the walk ending there.
  void set_extended(bool on);
  bool extended() const { return !wide_.empty(); }

  const Map& map() const { return *map_; }

 private:
  struct Sweep;
  struct Sweep46;
  void init_v46();
  Trace trace_v46(const float start[3], const float end[3], const float mins[3],
                  const float maxs[3], int32_t mask, uint32_t model);
  int32_t contents_v46(const float p[3], uint32_t model) const;
  const Map* map_;
  std::vector<uint32_t> stamp_;  // a brush's last trace
  uint32_t pass_ = 0;
  std::vector<int32_t> stack_;  // the position test's nodes
  std::vector<int32_t> wide_;   // each leaf's extended contents (empty: the ordinary mode)
  // Each node with its plane beside it, so a walk reads one record a node instead of two.
  struct WalkNode {
    float n[3];
    float d;
    int32_t child[2];
    uint32_t type;  // the plane's type: 0..2 axial
    uint32_t pad;
  };
  std::vector<WalkNode> walk_;
  // 46: each brush's bounds off its six axial sides (lo, hi; `held` 0 when it has none to read),
  // each plane's sign bits, a patch's last trace, and a line's scratch over a patch's planes.
  struct Bounds {
    float lo[3], hi[3];
    uint32_t held;
  };
  std::vector<Bounds> bounds_;
  std::vector<uint8_t> plane_bits_;
  std::vector<uint32_t> patch_stamp_;
  std::vector<uint8_t> front_;
  std::vector<float> cross_;
  int32_t leaf_contents(uint32_t leaf) const {
    return wide_.empty() ? map_->leaves[leaf].contents : wide_[leaf];
  }
};

}  // namespace ge::brush
