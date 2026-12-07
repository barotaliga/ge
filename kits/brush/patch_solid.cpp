// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Builds a patch's solid (patch_solid.hpp says what each part is for). The steps, in order:
//
// - **The grid as lines**: the control points held as a list of lines (first the columns), each a
//   list of points. `flatten` drops or halves lines until every curve along the list is flat,
//   `drop_repeats` removes a line that repeats the one before it; `turned` gives the same grid as
//   lines the other way, and the two run again. So the grid the facets are cut from has the
//   patch's rows as its lines.
// - **Cells**: a plane for each triangle of each cell, shared where one fits (`plane_through`);
//   then a facet for each cell, or two, with the planes across its edges as borders (`kAcross`).
// - **Outlines**: a facet's plane as a huge square, trimmed by each border in turn (`trim`). It
//   proves the borders close the facet, and its box and its slanted edges give the bevels.
//
// The comments say where a double enters and what order the floats are combined in, since the
// planes feed the trace and must be the same bits on every machine.
//
// ge:summary Builds a patch's solid: the grid thinned line by line, shared planes, facets, bevels
// ge:keywords patch solid build grid lines flatten halve repeat turned plane facet border bevel
// ge:keywords outline trim whole-plane edge-plane inward cell across
// ge:skill brush
// ge:test tests/brush_patch_solid_test.cpp
#include "brush/patch_solid.hpp"

#include <cmath>
#include <cstring>

namespace ge::brush {

namespace {

constexpr float kBig = 65535;       // half an outline's first size, and the bound a facet stays in
constexpr int kMaxOutline = 64;     // points on a facet's outline
constexpr float kBend = 16;         // a curve this far from its chord, or more, is not flat
constexpr double kOnPlane = 0.1;    // a point this near a plane is on it
constexpr double kSamePoint = 0.1;  // points this near on every axis are one
constexpr double kSameNormal = 0.0001, kSameDist = 0.02;
constexpr float kTrim = 0.1f;        // an outline's point this near a border is on it
constexpr int32_t kNoPlane = -1;     // three points in a line, or a cell edge with nothing to use
constexpr int32_t kPlanesFull = -2;  // the patch is past its planes: the build is refused

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void cross(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}
float length(const float v[3]) { return std::sqrt(dot(v, v)); }
// Scales `v` to length 1 (left alone at length 0); the length it had.
float normalize(float v[3]) {
  const float was = length(v);
  if (was == 0) return was;
  const float inv = 1 / was;
  for (int k = 0; k < 3; ++k) v[k] *= inv;
  return was;
}
double mag(float x) { return std::fabs(double(x)); }
void put(float to[3], const float from[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

// ---- the grid, as lines of points ---------------------------------------------------------------

struct Point {
  float v[3];
};
using Line = std::vector<Point>;

// The point midway between two, each axis summed in float and halved in double.
Point midway(const Point& a, const Point& b) {
  Point m;
  for (int k = 0; k < 3; ++k) m.v[k] = float(0.5 * double(a.v[k] + b.v[k]));
  return m;
}

// Whether the curve from a to c by the control point b strays `kBend` or more from the straight
// line at its middle. The curve's middle is summed in double.
bool bends(const Point& a, const Point& b, const Point& c) {
  const Point chord = midway(a, c);
  float off[3];
  for (int k = 0; k < 3; ++k) {
    const double curve = 0.5 * (0.5 * double(a.v[k] + b.v[k]) + 0.5 * double(b.v[k] + c.v[k]));
    off[k] = float(curve) - chord.v[k];
  }
  return length(off) >= kBend;
}

bool bends(const Line& a, const Line& b, const Line& c) {
  for (size_t j = 0; j < a.size(); ++j) {
    if (bends(a[j], b[j], c[j])) return true;
  }
  return false;
}

bool repeats(const Line& a, const Line& b) {
  for (size_t j = 0; j < a.size(); ++j) {
    for (int k = 0; k < 3; ++k) {
      if (mag(a[j].v[k] - b[j].v[k]) > kSamePoint) return false;
    }
  }
  return true;
}

// Lines i and i + 2 are on the curves, i + 1 their control line. Where the curves are flat the
// control line goes; where not, it becomes three (the two halves' control lines about a new line
// on the curves) and the first half is looked at again. False when the list would pass
// `kMaxPatchGrid` lines.
bool flatten(std::vector<Line>& lines) {
  for (size_t i = 0; i + 2 < lines.size();) {
    if (!bends(lines[i], lines[i + 1], lines[i + 2])) {
      lines.erase(lines.begin() + ptrdiff_t(i) + 1);
      ++i;
      continue;
    }
    if (lines.size() + 2 > size_t(kMaxPatchGrid)) return false;
    const size_t across = lines[i].size();
    Line first(across), on(across), second(across);
    for (size_t j = 0; j < across; ++j) {
      first[j] = midway(lines[i][j], lines[i + 1][j]);
      second[j] = midway(lines[i + 1][j], lines[i + 2][j]);
      on[j] = midway(first[j], second[j]);
    }
    lines[i + 1] = std::move(first);
    lines.insert(lines.begin() + ptrdiff_t(i) + 2, {std::move(on), std::move(second)});
  }
  return true;
}

void drop_repeats(std::vector<Line>& lines) {
  for (size_t i = 0; i + 1 < lines.size();) {
    if (repeats(lines[i], lines[i + 1])) {
      lines.erase(lines.begin() + ptrdiff_t(i) + 1);
    } else {
      ++i;
    }
  }
}

// The same grid as lines the other way.
std::vector<Line> turned(const std::vector<Line>& lines) {
  std::vector<Line> out(lines.empty() ? 0 : lines[0].size(), Line(lines.size()));
  for (size_t i = 0; i < lines.size(); ++i) {
    for (size_t j = 0; j < out.size(); ++j) out[j][i] = lines[i][j];
  }
  return out;
}

// Thins the lines. Whether the list wrapped (its ends repeat) is read first, in `*wraps`.
bool thin(std::vector<Line>& lines, bool* wraps) {
  *wraps = repeats(lines.front(), lines.back());
  if (!flatten(lines)) return false;
  drop_repeats(lines);
  return true;
}

struct Grid {
  std::vector<Line> lines;  // [i][j]
  bool wraps_i = false, wraps_j = false;
  int cells_i() const { return int(lines.size()) - 1; }
  int cells_j() const { return lines.empty() ? 0 : int(lines[0].size()) - 1; }
  // A cell's corner: 0 at (i, j), then round by (i + 1, j), (i + 1, j + 1) and (i, j + 1).
  const float* corner(int i, int j, int c) const {
    const size_t far_i = c == 1 || c == 2 ? 1 : 0, far_j = c >= 2 ? 1 : 0;
    return lines[size_t(i) + far_i][size_t(j) + far_j].v;
  }
};
// A cell's two triangles, by its corners.
constexpr int kTriangle[2][3] = {{0, 1, 2}, {2, 3, 0}};

// ---- a facet's outline
// ------------------------------------------------------------------------------

// At most kMaxOutline points, with room for what one trim may add before it is refused.
struct Outline {
  int n = 0;
  float p[kMaxOutline + 8][3];
};

struct Box {
  float lo[3] = {kBig, kBig, kBig}, hi[3] = {-kBig, -kBig, -kBig};
  void take(const float p[3]) {
    for (int k = 0; k < 3; ++k) {
      lo[k] = p[k] < lo[k] ? p[k] : lo[k];
      hi[k] = p[k] > hi[k] ? p[k] : hi[k];
    }
  }
};

// The whole plane as a square of side 2 × kBig about its point nearest the origin. False when
// the normal has no largest component (a number that is not one).
bool whole_plane(const PatchPlane& plane, Outline* w) {
  int lean = -1;
  float most = -kBig;
  for (int k = 0; k < 3; ++k) {
    const auto size = float(mag(plane.n[k]));
    if (size > most) {
      lean = k;
      most = size;
    }
  }
  if (lean < 0) return false;
  // Up: an axis the normal does not lean on, less its part along the normal.
  float up[3] = {0, 0, 0};
  up[lean == 2 ? 0 : 2] = 1;
  const float along = dot(up, plane.n);
  for (int k = 0; k < 3; ++k) up[k] = up[k] + plane.n[k] * -along;
  if (normalize(up) == 0) std::memset(up, 0, sizeof(up));
  float right[3];
  cross(up, plane.n, right);
  static constexpr float kCorner[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};  // right, up
  for (int k = 0; k < 3; ++k) {
    const float middle = plane.n[k] * plane.d;
    const float r = right[k] * kBig, u = up[k] * kBig;
    for (int c = 0; c < 4; ++c) {
      const float side = middle + kCorner[c][0] * r;
      w->p[c][k] = side + kCorner[c][1] * u;
    }
  }
  w->n = 4;
  return true;
}

enum class Trim : uint8_t { kept, gone, overflow };

// Keeps the part of `w` in front of `plane`; a point within `near` of it is on it.
Trim trim(Outline* w, const float plane[4], float near) {
  const int n = w->n;
  float ahead[kMaxOutline + 8];
  int front = 0, back = 0;
  for (int i = 0; i < n; ++i) {
    ahead[i] = dot(w->p[i], plane) - plane[3];
    front += ahead[i] > near;
    back += ahead[i] < -near;
  }
  if (front == 0) return Trim::gone;
  if (back == 0) return Trim::kept;
  const auto side = [&](int i) { return ahead[i] > near ? 1 : ahead[i] < -near ? -1 : 0; };
  Outline out;
  for (int i = 0; i < n; ++i) {
    if (out.n + 2 > kMaxOutline + 8) return Trim::overflow;
    const int j = i + 1 == n ? 0 : i + 1;
    const float* here = w->p[i];
    if (side(i) >= 0) put(out.p[out.n++], here);
    if (side(i) * side(j) >= 0) continue;
    // The edge to the next point crosses the plane: the crossing is exact on an axial plane.
    const float* next = w->p[j];
    const float t = ahead[i] / (ahead[i] - ahead[j]);
    float* at = out.p[out.n++];
    for (int k = 0; k < 3; ++k) {
      const float between = here[k] + t * (next[k] - here[k]);
      at[k] = plane[k] == 1 ? plane[3] : plane[k] == -1 ? -plane[3] : between;
    }
  }
  if (out.n > n + 4 || out.n > kMaxOutline) return Trim::overflow;
  *w = out;
  return Trim::kept;
}

// Whether a unit vector lies within 0.0001 of an axis, either way.
bool on_an_axis(const float v[3]) {
  for (int k = 0; k < 3; ++k) {
    if (mag(v[k] - 1) < kSameNormal || mag(v[k] + 1) < kSameNormal) return true;
  }
  return false;
}

// ---- planes, facets, bevels
// -------------------------------------------------------------------------

enum Edge : uint8_t { kTop, kRight, kBottom, kLeft, kSlash0, kSlash1 };

// A cell's edge by its corners, the triangle whose plane stands on it, and whether the border's
// plane is wound the other way. The two slashes are the diagonal, out of triangle 0 and 1.
struct EdgeEnds {
  int from, to, tri;
  bool turned;
};
constexpr EdgeEnds kEdgeEnds[6] = {{0, 1, 0, false}, {1, 2, 0, false}, {3, 2, 1, true},
                                   {0, 3, 1, true},  {2, 0, 0, false}, {0, 2, 1, false}};

// The cell across each edge, in the order the borders are found: which triangle of it faces
// this cell, and which triangle of this cell faces it.
struct Across {
  int di, dj, theirs, ours;
  Edge edge;
};
constexpr Across kAcross[4] = {
    {0, -1, 1, 0, kTop}, {0, 1, 0, 1, kBottom}, {-1, 0, 0, 1, kLeft}, {1, 0, 1, 0, kRight}};

// A triangle facet's two edges of the cell, and the edge its third border falls back on.
constexpr Edge kTriangleEdges[2][3] = {{kTop, kRight, kBottom}, {kBottom, kLeft, kTop}};

struct Builder {
  const Grid& g;
  std::vector<PatchPlane>& planes;
  std::vector<PatchFacet>& facets;
  std::vector<int32_t> cell;  // each grid cell's two triangle planes
  std::string why;

  int32_t& cell_plane(int i, int j, int tri) {
    return cell[(size_t(i) * size_t(g.cells_j()) + size_t(j)) * 2 + size_t(tri)];
  }

  int32_t add_plane(const float plane[4]) {
    if (int(planes.size()) == kMaxPatchPlanes) {
      why = "more than " + std::to_string(kMaxPatchPlanes) + " planes";
      return kPlanesFull;
    }
    PatchPlane p;
    put(p.n, plane);
    p.d = plane[3];
    p.signbits = uint8_t((plane[0] < 0 ? 1 : 0) | (plane[1] < 0 ? 2 : 0) | (plane[2] < 0 ? 4 : 0));
    planes.push_back(p);
    return int32_t(planes.size()) - 1;
  }

  bool lies_on(const PatchPlane& q, const float p[3]) const {
    return !(mag(dot(p, q.n) - q.d) > kOnPlane);
  }

  // The plane of the triangle a, b, c, its normal out of the side they run clockwise on: one
  // already there that faces its way and holds the three points, else a new one. `kNoPlane`: the
  // points are in a line.
  int32_t plane_through(const float a[3], const float b[3], const float c[3]) {
    float ab[3], ac[3], plane[4];
    for (int k = 0; k < 3; ++k) {
      ab[k] = b[k] - a[k];
      ac[k] = c[k] - a[k];
    }
    cross(ac, ab, plane);
    if (normalize(plane) == 0) return kNoPlane;
    plane[3] = dot(a, plane);
    for (size_t i = 0; i < planes.size(); ++i) {
      const PatchPlane& q = planes[i];
      if (dot(plane, q.n) < 0) continue;
      if (lies_on(q, a) && lies_on(q, b) && lies_on(q, c)) return int32_t(i);
    }
    return add_plane(plane);
  }

  // 1: `p` is the plane `q`; −1: it is `q` turned round; 0: neither.
  static int same_plane(const PatchPlane& p, const float q[4]) {
    for (const float turn : {1.0f, -1.0f}) {
      bool same = mag(p.d - turn * q[3]) < kSameDist;
      for (int k = 0; same && k < 3; ++k) same = mag(p.n[k] - turn * q[k]) < kSameNormal;
      if (same) return int(turn);
    }
    return 0;
  }

  // A border standing on a cell's edge where no neighbour gives one: the plane through the edge
  // and a point 4 units up the plane of the triangle beside it (the cell's other triangle's,
  // when that one has none). `kNoPlane`: the cell has no plane at all.
  int32_t edge_plane(int i, int j, Edge edge) {
    const EdgeEnds& e = kEdgeEnds[edge];
    int32_t beside = cell_plane(i, j, e.tri);
    if (beside == kNoPlane) beside = cell_plane(i, j, e.tri ^ 1);
    if (beside < 0) return kNoPlane;
    const float* from = g.corner(i, j, e.from);
    const float* to = g.corner(i, j, e.to);
    float raised[3];
    for (int a = 0; a < 3; ++a) raised[a] = from[a] + planes[size_t(beside)].n[a] * 4;
    return e.turned ? plane_through(to, from, raised) : plane_through(from, to, raised);
  }

  // The plane of the triangle across a cell's edge, round the grid's end where it wraps.
  int32_t across(int i, int j, const Across& a) {
    int ni = i + a.di, nj = j + a.dj;
    if (ni < 0 || ni >= g.cells_i()) {
      if (!g.wraps_i) return kNoPlane;
      ni = ni < 0 ? g.cells_i() - 1 : 0;
    }
    if (nj < 0 || nj >= g.cells_j()) {
      if (!g.wraps_j) return kNoPlane;
      nj = nj < 0 ? g.cells_j() - 1 : 0;
    }
    return cell_plane(ni, nj, a.theirs);
  }

  // Which side of each border the facet lies on; a border all its corners lie on is dropped
  // (`kNoPlane`). `corners`: the facet's, of the cell's four.
  void face_borders(PatchFacet& f, int i, int j, const int* corners, int count) {
    for (int k = 0; k < f.borders; ++k) {
      if (f.border[k] == kNoPlane) continue;
      const PatchPlane& q = planes[size_t(f.border[k])];
      bool front = false, back = false;
      for (int c = 0; c < count; ++c) {
        const float* p = g.corner(i, j, corners[c]);
        const auto d = double(dot(p, q.n) - q.d);
        front = front || d > kOnPlane;
        back = back || d < -kOnPlane;
      }
      // Behind it, or cut by it: the border faces out.
      f.inward[k] = front && !back;
      if (!front && !back) f.border[k] = kNoPlane;
    }
  }

  // A border's plane as the facet sees it from inside: facing the facet.
  void border_plane(const PatchFacet& f, int k, float plane[4]) const {
    const PatchPlane& q = planes[size_t(f.border[k])];
    for (int a = 0; a < 3; ++a) plane[a] = f.inward[k] ? q.n[a] : 0.0f - q.n[a];
    plane[3] = f.inward[k] ? q.d : -q.d;
  }

  enum class Shape : uint8_t { closed, open, refused };

  // The facet's plane trimmed by its borders. `past_own`: a border that is the facet's own plane
  // is passed by. Open: a border is missing or nothing is left. Refused: past a limit (`why`).
  Shape outline(const PatchFacet& f, bool past_own, Outline* w) {
    if (!whole_plane(planes[size_t(f.plane)], w)) {
      why = "a facet's plane is not a number";
      return Shape::refused;
    }
    for (int k = 0; k < f.borders; ++k) {
      if (past_own && f.border[k] == f.plane) continue;
      if (f.border[k] == kNoPlane) return Shape::open;
      float plane[4];
      border_plane(f, k, plane);
      const Trim t = trim(w, plane, kTrim);
      if (t == Trim::gone) return Shape::open;
      if (t == Trim::overflow) {
        why = "a facet's outline has more than 64 points";
        return Shape::refused;
      }
    }
    return Shape::closed;
  }

  bool add_border(PatchFacet& f, int32_t plane, bool inward) {
    if (plane == kPlanesFull) return false;
    if (f.borders >= kMaxFacetBorders) {
      why = "a facet with more than " + std::to_string(kMaxFacetBorders) + " borders";
      return false;
    }
    f.border[f.borders] = plane;
    f.inward[f.borders++] = inward;
    return true;
  }

  // Offers `q` as a bevel: taken unless the facet has that plane already, either way round, as
  // its own or a border. With `rest`, the facet's outline, a bevel that would leave nothing of
  // it is not taken (its plane stays among the patch's). False: a limit was passed (`why`).
  bool offer_bevel(PatchFacet& f, const float q[4], const Outline* rest) {
    if (same_plane(planes[size_t(f.plane)], q) != 0) return true;
    for (int k = 0; k < f.borders; ++k) {
      if (same_plane(planes[size_t(f.border[k])], q) != 0) return true;
    }
    int32_t at = kNoPlane;
    bool turned = false;
    for (size_t i = 0; i < planes.size() && at == kNoPlane; ++i) {
      const int way = same_plane(planes[i], q);
      if (way == 0) continue;
      at = int32_t(i);
      turned = way < 0;
    }
    if (at == kNoPlane) at = add_plane(q);
    if (at == kPlanesFull) return false;
    if (rest != nullptr) {
      const PatchPlane& p = planes[size_t(at)];
      const float turn = turned ? 1.0f : -1.0f;
      const float keep[4] = {turn * p.n[0], turn * p.n[1], turn * p.n[2], turn * p.d};
      Outline left = *rest;
      const Trim t = trim(&left, keep, kTrim);
      if (t == Trim::gone) return true;
      if (t == Trim::overflow) {
        why = "a facet's outline has more than 64 points";
        return false;
      }
    }
    return add_border(f, at, turned);
  }

  // The facet's bevels, then its own plane as its back. A facet with no outline left once its
  // own plane is passed by stays as it is. False: a limit was passed (`why`).
  bool bevel(PatchFacet& f) {
    Outline w;
    const Shape shape = outline(f, true, &w);
    if (shape != Shape::closed) return shape == Shape::open;
    Box box;
    for (int i = 0; i < w.n; ++i) box.take(w.p[i]);
    // The six faces of the outline's box: each axis, low face first.
    for (int face = 0; face < 6; ++face) {
      const int axis = face / 2;
      const bool high = face % 2 != 0;
      float q[4] = {0, 0, 0, high ? box.hi[axis] : -box.lo[axis]};
      q[axis] = high ? 1.0f : -1.0f;
      if (!offer_bevel(f, q, nullptr)) return false;
    }
    // For every edge of the outline off the axes, the planes through it and along each axis
    // that keep the whole outline behind them.
    for (int i = 0; i < w.n; ++i) {
      const float* here = w.p[i];
      const float* next = w.p[(i + 1) % w.n];
      float edge[3];
      for (int k = 0; k < 3; ++k) edge[k] = here[k] - next[k];
      if (normalize(edge) < 0.5f || on_an_axis(edge)) continue;
      for (int face = 0; face < 6; ++face) {
        float axis[3] = {0, 0, 0};
        axis[face / 2] = face % 2 != 0 ? 1.0f : -1.0f;
        float q[4];
        cross(edge, axis, q);
        if (normalize(q) < 0.5f) continue;
        q[3] = dot(here, q);
        bool behind = true;
        for (int l = 0; l < w.n && behind; ++l) behind = !(double(dot(w.p[l], q) - q[3]) > 0.1);
        if (behind && !offer_bevel(f, q, &w)) return false;
      }
    }
    return add_border(f, f.plane, true);
  }

  // Keeps the facet when its borders close it within the map, bevelled. False: a limit was
  // passed (`why`); a facet that is not closed is only left out.
  bool keep(PatchFacet& f) {
    if (f.plane == kNoPlane) return true;
    Outline w;
    const Shape shape = outline(f, false, &w);
    if (shape != Shape::closed) return shape == Shape::open;
    Box box;
    for (int i = 0; i < w.n; ++i) box.take(w.p[i]);
    for (int k = 0; k < 3; ++k) {
      if (box.hi[k] - box.lo[k] > kBig || box.lo[k] >= kBig || box.hi[k] <= -kBig) return true;
    }
    if (!bevel(f)) return false;
    facets.push_back(f);
    return true;
  }

  bool room_for_a_facet() {
    if (int(facets.size()) < kMaxPatchFacets) return true;
    why = "more than " + std::to_string(kMaxPatchFacets) + " facets";
    return false;
  }

  // The facets of cell (i, j): one of four borders where its triangles share a plane, else one
  // a triangle of three: two of the cell's edges and the other triangle's plane (where that one
  // has none, the border of the cell's edge beyond it, else a plane on the diagonal).
  bool cut_cell(int i, int j) {
    const int32_t own[2] = {cell_plane(i, j, 0), cell_plane(i, j, 1)};
    int32_t border[4];
    for (const Across& a : kAcross) {
      int32_t b = across(i, j, a);
      if (b == kNoPlane || b == own[a.ours]) b = edge_plane(i, j, a.edge);
      if (b == kPlanesFull) return false;
      border[a.edge] = b;
    }
    if (!room_for_a_facet()) return false;
    if (own[0] == own[1]) {
      if (own[0] == kNoPlane) return true;  // the cell is a line or a point
      PatchFacet f;
      f.plane = own[0];
      for (f.borders = 0; f.borders < 4; ++f.borders) f.border[f.borders] = border[f.borders];
      static constexpr int kAll[4] = {0, 1, 2, 3};
      face_borders(f, i, j, kAll, 4);
      return keep(f);
    }
    for (int tri = 0; tri < 2; ++tri) {
      if (tri == 1 && !room_for_a_facet()) return false;
      const Edge* edges = kTriangleEdges[tri];
      int32_t third = own[tri ^ 1];
      if (third == kNoPlane) third = border[edges[2]];
      if (third == kNoPlane) third = edge_plane(i, j, tri == 0 ? kSlash0 : kSlash1);
      if (third == kPlanesFull) return false;
      PatchFacet f;
      f.plane = own[tri];
      f.borders = 3;
      f.border[0] = border[edges[0]];
      f.border[1] = border[edges[1]];
      f.border[2] = third;
      face_borders(f, i, j, kTriangle[tri], 3);
      if (!keep(f)) return false;
    }
    return true;
  }

  bool run() {
    const int ni = g.cells_i(), nj = g.cells_j();
    if (ni <= 0 || nj <= 0) return true;
    cell.assign(size_t(ni) * size_t(nj) * 2, kNoPlane);
    for (int i = 0; i < ni; ++i) {
      for (int j = 0; j < nj; ++j) {
        for (int tri = 0; tri < 2; ++tri) {
          const int* c = kTriangle[tri];
          const int32_t p =
              plane_through(g.corner(i, j, c[0]), g.corner(i, j, c[1]), g.corner(i, j, c[2]));
          if (p == kPlanesFull) return false;
          cell_plane(i, j, tri) = p;
        }
      }
    }
    for (int i = 0; i < ni; ++i) {
      for (int j = 0; j < nj; ++j) {
        if (!cut_cell(i, j)) return false;
      }
    }
    return true;
  }
};

}  // namespace

bool build_patch_solid(std::span<const float> points, int width, int height, PatchSolid* out,
                       std::string* why) {
  const auto fail = [&](const std::string& what) {
    if (why) *why = what;
    return false;
  };
  if (width <= 2 || height <= 2 || (width & 1) == 0 || (height & 1) == 0 || width > kMaxPatchGrid ||
      height > kMaxPatchGrid || points.size() != size_t(width) * size_t(height) * 3) {
    return fail("a patch of " + std::to_string(width) + " × " + std::to_string(height) +
                " control points (odd, 3.." + std::to_string(kMaxPatchGrid) + ")");
  }
  for (const float x : points) {
    if (!(x - x == 0)) return fail("a control point is not a number");
  }
  // The columns first, then the same grid as rows.
  std::vector<Line> columns{size_t(width), Line(size_t(height))};
  for (size_t i = 0; i < columns.size(); ++i) {
    for (size_t j = 0; j < columns[i].size(); ++j)
      put(columns[i][j].v, points.data() + (j * size_t(width) + i) * 3);
  }
  const char* wide = "its grid subdivides past 129 points a side";
  Grid g;
  if (!thin(columns, &g.wraps_j)) return fail(wide);
  g.lines = turned(columns);
  if (!thin(g.lines, &g.wraps_i)) return fail(wide);

  PatchSolid& s = *out;
  s.planes.clear();
  s.facets.clear();
  for (int a = 0; a < 3; ++a) {
    s.lo[a] = 99999;
    s.hi[a] = -99999;
  }
  for (const Line& line : g.lines) {
    for (const Point& p : line) {
      for (int a = 0; a < 3; ++a) {
        s.lo[a] = p.v[a] < s.lo[a] ? p.v[a] : s.lo[a];
        s.hi[a] = p.v[a] > s.hi[a] ? p.v[a] : s.hi[a];
      }
    }
  }
  Builder b{g, s.planes, s.facets, {}, {}};
  if (!b.run()) return fail(b.why);
  for (int a = 0; a < 3; ++a) {
    s.lo[a] -= 1;
    s.hi[a] += 1;
  }
  return true;
}

}  // namespace ge::brush
