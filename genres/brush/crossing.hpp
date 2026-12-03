// Copyright (C) 1997-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT ONE PLANE MAKES OF A MOVE, for everything the brush trace clips (trace.hpp): a brush's
// side, a patch facet's plane or border (patch_clip.hpp), a node's plane in the tree. The trace's
// own parts, included by its halves only. Four pieces:
//
// - **`crossing`**: from the signed distances of a move's two ends to a plane (pushed out by the
//   box already), what the plane does to the move: it stays clear in front (the solid is missed),
//   it stays behind (the plane says nothing), it enters at a fraction or it leaves at one.
// - **`Slab`** and **`pass_solid`**: a convex solid's planes taken together: the latest entry and
//   the earliest leaving, which plane the move enters through last, and whether each end of the
//   move is inside. The move hits the solid when it enters before it leaves.
// - **`sides_of`**: which sides of a plane a standing box reaches, for the position test's walk.
// - **`walk_pieces`**: a move walked down a node tree, cut at each plane its box straddles into
//   the piece on the near side, walked first, and the piece past the plane, kept on a stack. A
//   piece that starts at or past the trace's fraction is dropped.
//
// What a set of rules decides (`ClipRules`): the stop, how far short of a plane a move ends (1/32
// or 1/8); and `centred`: a move that ends the stop or more in front of a plane it started in
// front of is clear of it, an entering fraction is held at 0 and a leaving one at 1.
//
// Every fraction is a sum with the stop in double, divided (or scaled by a reciprocal rounded to
// float) in double, and rounded to float.
//
// ge:summary One plane against a move: clear, behind, enters or leaves; a solid's slab; the tree
// ge:summary walked in pieces
// ge:keywords crossing slab enter leave clear behind clip rules stop centred cut piece walk tree
// ge:keywords sides_of box-sides position-test
// ge:skill brush
// ge:test tests/brush_trace_q3_test.cpp
#pragma once

#include <cstdint>

namespace ge::brush {

struct ClipRules {
  double stop;   // the distance a move ends short of the plane it hits
  bool centred;  // the box is swept about its middle: the wider clear test and the held fractions
};

enum class Pass : uint8_t { clear, behind, enters, leaves };

struct Crossing {
  Pass pass;
  float at;  // the fraction of the move, for `enters` and `leaves`
};

// `from` and `to`: the move's start and end, as distances in front of the plane.
inline Crossing crossing(float from, float to, const ClipRules& rules) {
  if (from > 0) {
    if (to >= from) return {Pass::clear, 0};
    if (rules.centred && double(to) >= rules.stop) return {Pass::clear, 0};
  } else if (to <= 0) {
    return {Pass::behind, 0};
  }
  const double gap = double(from - to);
  if (from > to) {
    const auto at = float((double(from) - rules.stop) / gap);
    return {Pass::enters, rules.centred && at < 0 ? 0.0f : at};
  }
  const auto at = float((double(from) + rules.stop) / gap);
  return {Pass::leaves, rules.centred && at > 1 ? 1.0f : at};
}

struct Slab {
  float enter = -1, leave = 1;

  // Takes one plane's crossing in. True when it is now the latest the move enters through.
  bool take(const Crossing& c) {
    if (c.pass == Pass::enters && c.at > enter) {
      enter = c.at;
      return true;
    }
    if (c.pass == Pass::leaves && c.at < leave) leave = c.at;
    return false;
  }
  bool crossed() const { return enter < leave; }
};

// A move's two ends, as distances in front of a plane.
struct Ends {
  float from, to;
};

// What a convex solid's planes, taken in order, make of a move.
struct SolidPass {
  bool clear = false;     // the move stays in front of one plane: the solid is missed
  bool starts_in = true;  // the start is behind or on every plane (read before a clear one)
  bool ends_in = true;    // and the end
  int lead = -1;          // the plane the move enters through last; −1: none
  Slab slab;
  // The move comes into the solid, short of `fraction`.
  bool hits_before(float fraction) const {
    return lead >= 0 && slab.crossed() && slab.enter < fraction;
  }
};

// `ends(i)`: the move's ends in front of plane `i` of `planes`, the plane pushed out by the box.
template <class EndsOf>
SolidPass pass_solid(int planes, const ClipRules& rules, EndsOf&& ends) {
  SolidPass out;
  for (int i = 0; i < planes && !out.clear; ++i) {
    const Ends e = ends(i);
    out.starts_in = out.starts_in && !(e.from > 0);
    out.ends_in = out.ends_in && !(e.to > 0);
    const Crossing c = crossing(e.from, e.to, rules);
    out.clear = c.pass == Pass::clear;
    if (!out.clear && out.slab.take(c)) out.lead = i;
  }
  return out;
}

// THE SIDES OF A PLANE A BOX REACHES, for a standing box sorted down a tree. On an axial plane
// (`type` under 3) the box is wholly in front when its low face is at the plane or past it, and
// wholly behind when its high face is at the plane or short of it. On any other plane its two
// corners farthest along the normal and against it decide.
struct Sides {
  bool front, back;
};

template <class PlaneOf>
Sides sides_of(const PlaneOf& p, const float lo[3], const float hi[3]) {
  if (p.type < 3) {
    const bool past = p.d <= lo[p.type];
    return {past || !(p.d >= hi[p.type]), !past};
  }
  float most = 0, least = 0;  // the box's farthest and nearest reach along the normal
  for (int k = 0; k < 3; ++k) {
    const bool down = p.n[k] < 0;
    most += p.n[k] * (down ? lo[k] : hi[k]);
    least += p.n[k] * (down ? hi[k] : lo[k]);
  }
  return {most >= p.d, least < p.d};
}

// Where a piece of a move is cut at a plane its box straddles, as fractions of the piece: the
// near part ends at `near`, the far part starts at `far`; `first` is the child the piece starts
// on the side of (0 front, 1 back). `t1`, `t2`: the piece's ends in front of the plane; `reach`:
// the box's reach across it.
struct Cut {
  float near, far;
  int first;
};

inline Cut cut(float t1, float t2, float reach, double stop) {
  const bool rising = t1 < t2;
  if (!rising && !(t1 > t2)) return {1, 0, 0};
  const auto unit = [](float f) { return f < 0 ? 0.0f : f > 1 ? 1.0f : f; };
  const double scale = double(float(1.0 / double(t1 - t2)));
  // The near part runs to the box's leading face past the stop; the far part starts where its
  // trailing face is the stop short of the plane.
  const float lead = rising ? -reach : reach;
  const double short_of = rising ? stop : -stop;
  const auto near = float((double(t1 + lead) + stop) * scale);
  const auto far = float((double(t1 - lead) + short_of) * scale);
  return {unit(near), unit(far), rising ? 1 : 0};
}

// Walks the move from `a` to `b` down the tree from `head`. `Sweep` gives: `r` (the trace so far),
// `budget` (the node visits left), `node(i)` (a record with n, d, type and child), `reach(node)`,
// `margin` (how far past the reach both ends must be for a piece to go one way), `stop`, and
// `leaf(index)`. `todo`: a vector of pieces {node, f0, f1, a, b}, kept by the tracer.
template <class Sweep, class Pieces>
void walk_pieces(Sweep& s, Pieces& todo, int32_t head, const float a[3], const float b[3]) {
  using Piece = typename Pieces::value_type;
  todo.clear();
  todo.push_back(Piece{head, 0, 1, {a[0], a[1], a[2]}, {b[0], b[1], b[2]}});
  while (!todo.empty()) {
    Piece p = todo.back();
    todo.pop_back();
    for (;;) {
      if (s.r.fraction <= p.f0) break;
      if (s.budget == 0) return;
      --s.budget;
      if (p.node < 0) {
        s.leaf(uint32_t(-(p.node + 1)));
        break;
      }
      const auto& n = s.node(p.node);
      const bool axial = n.type < 3;
      const float t1 =
          (axial ? p.a[n.type] : n.n[0] * p.a[0] + n.n[1] * p.a[1] + n.n[2] * p.a[2]) - n.d;
      const float t2 =
          (axial ? p.b[n.type] : n.n[0] * p.b[0] + n.n[1] * p.b[1] + n.n[2] * p.b[2]) - n.d;
      const float reach = s.reach(n);
      const float clear = reach + s.margin;
      if (t1 >= clear && t2 >= clear) {
        p.node = n.child[0];
      } else if (t1 < -clear && t2 < -clear) {
        p.node = n.child[1];
      } else {
        const Cut c = cut(t1, t2, reach, s.stop);
        Piece far = p;
        far.node = n.child[c.first ^ 1];
        far.f0 = p.f0 + (p.f1 - p.f0) * c.far;
        p.node = n.child[c.first];
        p.f1 = p.f0 + (p.f1 - p.f0) * c.near;
        for (int k = 0; k < 3; ++k) {
          const float span = p.b[k] - p.a[k];
          far.a[k] = p.a[k] + c.far * span;
          p.b[k] = p.a[k] + c.near * span;
        }
        todo.push_back(far);
      }
    }
  }
}

}  // namespace ge::brush
