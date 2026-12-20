// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A BOX SWEPT THROUGH A MAP'S BRUSHES AND CURVED PATCHES (38, 46): where a box (mins, maxs about a
// point) moving from a start to an end first touches a solid whose contents share a bit with a
// mask, and the contents at a point. The trace a player move, shots and monsters collide through.
//
// THE RULES ARE NOT THE MAP'S FORMAT. A set of rules (`TraceRules`) is how one game's physics
// meets a solid: how far short of it a move stops, how the box is held, what a position test
// reads. A tracer follows the rules it is given on whatever map it is given, so a game's collision
// goes with its physics onto another game's maps; a map's own rules (`map_rules`) are the default.
// The format decides only what there is to read: a model's tree or its own run of brushes, leaf
// contents or none, curved patches or none. Every float rule below is fixed, so the bits are the
// same everywhere (tests/golden/brush_trace.txt, tests/golden/brush_trace_q3.txt).
//
// THE TWO SETS, each stated in full at the head of its file: Quake II's (`TraceRules::q2`,
// trace.cpp: the box swept by its corners, a stop 1/32 short of the plane hit, a leaf's contents
// asked first) and Quake III's (`TraceRules::q3`, trace_q3.cpp: the box swept about its middle, a
// stop 1/8 short, every brush and patch of a leaf clipped). Both answer in the same `Trace`.
//
// WHAT THE FORMAT DECIDES, under either rules:
//
// - **A model's tree**: a 38 map's models each have a head node, walked from; a 46 map's world
//   has one, and its other models have none: their own brushes and their own surfaces' patches
//   are clipped in order. The caller moves the points into the model's frame (entities, rotation
//   and the area tree are the game's). A map whose tree shares a node between parents still ends:
//   the walk stops after visiting as many nodes and leaves as the map has.
// - **Contents at a point**: a 38 map's leaf holds them (the leaf the point falls in). A 46 map's
//   leaves hold none: the answer is the OR of the contents of every brush of the point's leaf (or
//   of the model) that holds it, a point on a side counting as inside.
//
// ge:summary A box swept through a map's brushes and patches by a game's rules; contents at a point
// ge:keywords trace sweep box brush clip position-test start-solid all-solid fraction epsilon
// ge:keywords point-contents mask contents surface plane head-node leaf-brushes collision
// ge:keywords extended-contents extended-limits v46 patch curve facet surface-flags symmetric-box
// ge:keywords trace-rules rules q2 q3 map_rules set_rules remix physics
// ge:keywords capsule sphere trace_capsule held-contents set_held_contents
// ge:skill brush
// ge:test tests/brush_trace_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

// The distance a trace stops short of the plane it hits, by Quake II's rules and by Quake III's.
inline constexpr double kTraceEpsilon = 0.03125;
inline constexpr double kTraceEpsilonQ3 = 0.125;

// How a game's physics meets a solid (above). Named by the game whose rules they are.
enum class TraceRules : uint8_t { q2, q3 };
// A map's own rules: the game its family was made for.
constexpr TraceRules map_rules(Family f) {
  return f == Family::v46 ? TraceRules::q3 : TraceRules::q2;
}

struct Trace {
  bool all_solid = false;    // the box never left a solid
  bool start_solid = false;  // the box started inside a solid
  float fraction = 1;        // how far it went, 0..1 (1: it hit nothing)
  float end[3] = {};
  Plane plane;  // the plane hit (its normal faces the box), when fraction < 1
  // The hit side's surface: its texture (−1: none), flags and value. 46: the brush side's or the
  // patch's shader and its surface flags; value 0. A patch has no side: its surface's texture.
  int32_t texture = -1;
  int32_t flags = 0, value = 0;
  int32_t contents = 0;  // the hit brush's contents
};

// Traces a map, keeping which brushes a trace has clipped. Build one for a map and reuse it: a
// trace allocates nothing once built. The map must outlive it.
class BrushTracer {
 public:
  // By the map's own rules (`map_rules`), or by the rules given.
  explicit BrushTracer(const Map& map);
  BrushTracer(const Map& map, TraceRules rules);
  // The rules every trace from here on follows. Costs nothing: set them once a match.
  void set_rules(TraceRules rules) { rules_ = rules; }
  TraceRules rules() const { return rules_; }

  // The box (mins, maxs) swept from `start` to `end` through model `model`'s brushes whose
  // contents share a bit with `mask`.
  Trace trace(const float start[3], const float end[3], const float mins[3], const float maxs[3],
              int32_t mask, uint32_t model = 0);
  // THE CAPSULE the box (mins, maxs) stands for, swept the same way (Quake III's rules only; under
  // Quake II's the box is swept). About the box's middle: its radius the smaller of the half width
  // in x and the half height (y is not read), its two half spheres' centres `axis` times (half
  // height − radius) either side of the middle, `axis` the capsule's up in the model's frame
  // (null: straight up). Each side's plane is pushed out by the radius and met by the half sphere
  // nearer it: the lower one (the middle minus the offset) when the plane's normal leans along
  // the offset, else the upper one. The swept bounds a brush's are held against are the middle's
  // reach widened by the offset's size and the radius on each axis.
  Trace trace_capsule(const float start[3], const float end[3], const float mins[3],
                      const float maxs[3], int32_t mask, uint32_t model = 0,
                      const float axis[3] = nullptr);
  // Whether, by Quake III's rules, a sweep that never leaves a brush and a position test a patch
  // holds report that solid's contents (on by default; off, they leave the contents as found: 0).
  void set_held_contents(bool told) { held_contents_ = told; }
  bool held_contents() const { return held_contents_; }
  // The contents at `p`, the same under any rules. 38: the contents of the leaf `p` falls in,
  // through model `model`'s tree. 46: the OR of the contents of the brushes of that leaf, or of
  // the model, that hold `p`.
  int32_t contents(const float p[3], uint32_t model = 0) const;
  // THE EXTENDED MODE (Quake II's rules on a 38 map, for a Quake II game with the protocol
  // extensions; off by default): each leaf
  // but leaf 0 also holds the OR of its brushes' contents, so a trace walks into a solid leaf
  // whose brushes the mask asks for (a player clip inside a wall's leaf) and `contents` answers
  // that wider value; and a sweep that starts and ends inside one brush stops at fraction 0 with
  // that brush's contents, the walk ending there.
  void set_extended(bool on);
  bool extended() const { return !wide_.empty(); }

  const Map& map() const { return *map_; }

 private:
  struct Sweep;
  struct SweepQ3;
  void init_parts();
  Trace trace_q2(const float start[3], const float end[3], const float mins[3], const float maxs[3],
                 int32_t mask, uint32_t model);
  Trace trace_q3(const float start[3], const float end[3], const float mins[3], const float maxs[3],
                 int32_t mask, uint32_t model, const float* axis);
  Trace trace_by_rules(const float start[3], const float end[3], const float mins[3],
                       const float maxs[3], int32_t mask, uint32_t model, const float* axis);
  int32_t contents_brushes(const float p[3], uint32_t model) const;
  // Whether the model is walked from a head node (else its own brushes and surfaces are read).
  bool model_has_tree(uint32_t model) const { return map_->family != Family::v46 || model == 0; }
  const Map* map_;
  TraceRules rules_;
  bool held_contents_ = true;
  std::vector<uint32_t> stamp_;  // a brush's last trace
  uint32_t pass_ = 0;
  std::vector<int32_t> stack_;  // the position test's nodes
  // A piece of a move still to be walked down the tree: from `node`, the part from fraction f0
  // at point a to f1 at b (crossing.hpp's walk).
  struct Piece {
    int32_t node;
    float f0, f1;
    float a[3], b[3];
  };
  std::vector<Piece> pieces_;
  std::vector<int32_t> wide_;  // each leaf's extended contents (empty: the ordinary mode)
  // Each node with its plane beside it, so a walk reads one record a node instead of two.
  struct WalkNode {
    float n[3];
    float d;
    int32_t child[2];
    uint32_t type;  // the plane's type: 0..2 axial
    uint32_t pad;
  };
  std::vector<WalkNode> walk_;
  // Each brush's bounds off its six axial sides (lo, hi) where its first six sides are those
  // (`held`: no six sides to read, the six axial first, or every side to be tested instead),
  // each plane's sign bits, a patch's last trace, and a line's scratch over a patch's planes.
  static constexpr uint32_t kNoBounds = 0, kAxialFirst = 1, kEverySide = 2;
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
