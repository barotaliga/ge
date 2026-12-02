// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Builds a patch's solid: the grid flattened and thinned, a plane a triangle, a facet a cell (or
// two), its borders, its bevels from its outline. patch_solid.hpp says what each step is for; the
// comments here say where a double enters and what order the floats are combined in, since the
// planes feed the trace and must be the same bits on every machine.
//
// ge:summary Builds a patch's solid: grid subdivision, shared planes, facets, borders, bevels
// ge:keywords patch solid build grid subdivide transpose wrap degenerate plane facet border
// ge:keywords bevel winding chop base-winding edge-plane inward
// ge:skill brush
// ge:test tests/brush_patch_solid_test.cpp
#include "brush/patch_solid.hpp"

#include <cmath>
#include <cstring>

namespace ge::brush {

namespace {

constexpr float kBig = 65535;       // a winding's first size, and the bound a facet must stay in
constexpr int kMaxWinding = 64;     // points on a facet's outline
constexpr double kOnPlane = 0.1;    // a point this near a plane is on it
constexpr double kSamePoint = 0.1;  // points this near on every axis are one
constexpr double kSameNormal = 0.0001, kSameDist = 0.02;
constexpr float kChop = 0.1f;

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void cross(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}
// Scales `v` to length 1 (left alone at length 0); the length it had.
float normalize(float v[3]) {
  const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (length != 0) {
    const float inv = 1 / length;
    v[0] *= inv;
    v[1] *= inv;
    v[2] *= inv;
  }
  return length;
}
double mag(float x) { return std::fabs(double(x)); }

struct Point {
  float v[3];
};

struct Grid {
  int width = 0, height = 0;
  bool wrap_width = false, wrap_height = false;
  std::vector<Point> points;  // [column][row], kMaxPatchGrid a column
  float* at(int i, int j) { return points[size_t(i) * kMaxPatchGrid + size_t(j)].v; }
};

void copy(const float from[3], float to[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

// Whether the curve through a, b (the middle control point) and c strays 16 units or more from
// the straight line a..c at its middle. The curve's middle is summed in double.
bool needs_subdivision(const float a[3], const float b[3], const float c[3]) {
  float delta[3];
  for (int k = 0; k < 3; ++k) {
    const auto line = float(0.5 * double(a[k] + c[k]));
    const auto curve = float(0.5 * (0.5 * double(a[k] + b[k]) + 0.5 * double(b[k] + c[k])));
    delta[k] = curve - line;
  }
  return std::sqrt(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) >= 16;
}

// The points a, out1, out2, out3, c: the same curve as two pieces.
void subdivide(const float a[3], const float b[3], const float c[3], float out1[3], float out2[3],
               float out3[3]) {
  for (int k = 0; k < 3; ++k) {
    out1[k] = float(0.5 * double(a[k] + b[k]));
    out3[k] = float(0.5 * double(b[k] + c[k]));
    out2[k] = float(0.5 * double(out1[k] + out3[k]));
  }
}

void transpose(Grid& g) {
  float temp[3];
  if (g.width > g.height) {
    for (int i = 0; i < g.height; ++i) {
      for (int j = i + 1; j < g.width; ++j) {
        if (j < g.height) {
          copy(g.at(i, j), temp);
          copy(g.at(j, i), g.at(i, j));
          copy(temp, g.at(j, i));
        } else {
          copy(g.at(j, i), g.at(i, j));
        }
      }
    }
  } else {
    for (int i = 0; i < g.width; ++i) {
      for (int j = i + 1; j < g.height; ++j) {
        if (j < g.width) {
          copy(g.at(j, i), temp);
          copy(g.at(i, j), g.at(j, i));
          copy(temp, g.at(i, j));
        } else {
          copy(g.at(i, j), g.at(j, i));
        }
      }
    }
  }
  std::swap(g.width, g.height);
  std::swap(g.wrap_width, g.wrap_height);
}

void set_wrap_width(Grid& g) {
  int i = 0;
  for (; i < g.height; ++i) {
    int k = 0;
    for (; k < 3; ++k) {
      const float d = g.at(0, i)[k] - g.at(g.width - 1, i)[k];
      if (double(d) < -kSamePoint || double(d) > kSamePoint) break;
    }
    if (k != 3) break;
  }
  g.wrap_width = i == g.height;
}

// Drops the middle column of every three the curve stays near the line through, and halves the
// others until it does. False when the grid would pass `kMaxPatchGrid` columns.
bool subdivide_columns(Grid& g) {
  for (int i = 0; i < g.width - 2;) {
    int j = 0;
    for (; j < g.height; ++j) {
      if (needs_subdivision(g.at(i, j), g.at(i + 1, j), g.at(i + 2, j))) break;
    }
    if (j == g.height) {
      for (j = 0; j < g.height; ++j) {
        for (int k = i + 2; k < g.width; ++k) copy(g.at(k, j), g.at(k - 1, j));
      }
      --g.width;
      ++i;
      continue;
    }
    if (g.width + 2 > kMaxPatchGrid) return false;
    for (j = 0; j < g.height; ++j) {
      float prev[3], mid[3], next[3];
      copy(g.at(i, j), prev);
      copy(g.at(i + 1, j), mid);
      copy(g.at(i + 2, j), next);
      for (int k = g.width - 1; k > i + 1; --k) copy(g.at(k, j), g.at(k + 2, j));
      subdivide(prev, mid, next, g.at(i + 1, j), g.at(i + 2, j), g.at(i + 3, j));
    }
    g.width += 2;
  }
  return true;
}

bool same_point(const float a[3], const float b[3]) {
  for (int k = 0; k < 3; ++k) {
    const float d = a[k] - b[k];
    if (double(d) < -kSamePoint || double(d) > kSamePoint) return false;
  }
  return true;
}

void remove_degenerate_columns(Grid& g) {
  for (int i = 0; i < g.width - 1; ++i) {
    int j = 0;
    for (; j < g.height; ++j) {
      if (!same_point(g.at(i, j), g.at(i + 1, j))) break;
    }
    if (j != g.height) continue;
    for (j = 0; j < g.height; ++j) {
      for (int k = i + 2; k < g.width; ++k) copy(g.at(k, j), g.at(k - 1, j));
    }
    --g.width;
    --i;
  }
}

// A facet's outline while it is cut: at most kMaxWinding points, with room for a cut's four more.
struct Winding {
  int n = 0;
  float p[kMaxWinding + 8][3];
};

// The whole plane as a square of side 2 × kBig about its point nearest the origin. False when
// the normal has no largest component (a number that is not one).
bool base_winding(const float normal[3], float dist, Winding* w) {
  float most = -kBig;
  int x = -1;
  for (int k = 0; k < 3; ++k) {
    const auto v = float(std::fabs(double(normal[k])));
    if (v > most) {
      x = k;
      most = v;
    }
  }
  if (x == -1) return false;
  float up[3] = {0, 0, 0};
  up[x == 2 ? 0 : 2] = 1;
  const float v = dot(up, normal);
  for (int k = 0; k < 3; ++k) up[k] = up[k] + normal[k] * -v;
  if (normalize(up) == 0) up[0] = up[1] = up[2] = 0;
  float org[3], right[3];
  for (int k = 0; k < 3; ++k) org[k] = normal[k] * dist;
  cross(up, normal, right);
  for (int k = 0; k < 3; ++k) {
    up[k] = up[k] * kBig;
    right[k] = right[k] * kBig;
  }
  for (int k = 0; k < 3; ++k) {
    w->p[0][k] = (org[k] - right[k]) + up[k];
    w->p[1][k] = (org[k] + right[k]) + up[k];
    w->p[2][k] = (org[k] + right[k]) - up[k];
    w->p[3][k] = (org[k] - right[k]) - up[k];
  }
  w->n = 4;
  return true;
}

enum Side { kFront, kBack, kOn };
enum class Chop { kept, gone, overflow };

// Keeps the part of `w` in front of the plane; points within `epsilon` of it count as on it.
Chop chop(Winding* w, const float normal[3], float dist, float epsilon) {
  float dists[kMaxWinding + 9];
  int sides[kMaxWinding + 9];
  int counts[3] = {0, 0, 0};
  const int n = w->n;
  for (int i = 0; i < n; ++i) {
    float d = dot(w->p[i], normal);
    d -= dist;
    dists[i] = d;
    sides[i] = d > epsilon ? kFront : d < -epsilon ? kBack : kOn;
    ++counts[sides[i]];
  }
  sides[n] = sides[0];
  dists[n] = dists[0];
  if (counts[kFront] == 0) return Chop::gone;
  if (counts[kBack] == 0) return Chop::kept;
  Winding f;
  for (int i = 0; i < n; ++i) {
    if (f.n + 2 > kMaxWinding + 8) return Chop::overflow;
    const float* p1 = w->p[i];
    if (sides[i] == kOn) {
      copy(p1, f.p[f.n++]);
      continue;
    }
    if (sides[i] == kFront) copy(p1, f.p[f.n++]);
    if (sides[i + 1] == kOn || sides[i + 1] == sides[i]) continue;
    // The point where the edge crosses the plane; exact on an axial plane.
    const float* p2 = w->p[(i + 1) % n];
    const float t = dists[i] / (dists[i] - dists[i + 1]);
    float* mid = f.p[f.n++];
    for (int k = 0; k < 3; ++k) {
      if (normal[k] == 1) {
        mid[k] = dist;
      } else if (normal[k] == -1) {
        mid[k] = -dist;
      } else {
        mid[k] = p1[k] + t * (p2[k] - p1[k]);
      }
    }
  }
  if (f.n > n + 4 || f.n > kMaxWinding) return Chop::overflow;
  *w = f;
  return Chop::kept;
}

struct Builder {
  Grid& g;
  std::vector<PatchPlane>& planes;
  std::vector<PatchFacet>& facets;
  std::vector<int32_t> cell;  // each grid cell's two triangle planes
  std::string why;

  int32_t& cell_plane(int i, int j, int tri) {
    return cell[(size_t(i) * kMaxPatchGrid + size_t(j)) * 2 + size_t(tri)];
  }

  static uint8_t signbits(const float n[3]) {
    return uint8_t((n[0] < 0 ? 1 : 0) | (n[1] < 0 ? 2 : 0) | (n[2] < 0 ? 4 : 0));
  }

  int32_t add_plane(const float plane[4]) {
    if (int(planes.size()) == kMaxPatchPlanes) {
      why = "more than " + std::to_string(kMaxPatchPlanes) + " planes";
      return -2;
    }
    PatchPlane p;
    copy(plane, p.n);
    p.d = plane[3];
    p.signbits = signbits(plane);
    planes.push_back(p);
    return int32_t(planes.size()) - 1;
  }

  // The plane through three points, its normal out of the clockwise side. False when they are in
  // a line.
  static bool plane_from_points(float plane[4], const float a[3], const float b[3],
                                const float c[3]) {
    float d1[3], d2[3];
    for (int k = 0; k < 3; ++k) {
      d1[k] = b[k] - a[k];
      d2[k] = c[k] - a[k];
    }
    cross(d2, d1, plane);
    if (normalize(plane) == 0) return false;
    plane[3] = dot(a, plane);
    return true;
  }

  // The triangle's plane: one already there that faces its way and holds its three points, else
  // a new one. −1: the points are in a line. −2: too many planes.
  int32_t find_plane(const float p1[3], const float p2[3], const float p3[3]) {
    float plane[4];
    if (!plane_from_points(plane, p1, p2, p3)) return -1;
    for (size_t i = 0; i < planes.size(); ++i) {
      const PatchPlane& q = planes[i];
      if (dot(plane, q.n) < 0) continue;
      bool on = true;
      for (const float* p : {p1, p2, p3}) {
        const float d = dot(p, q.n) - q.d;
        if (double(d) < -kOnPlane || double(d) > kOnPlane) {
          on = false;
          break;
        }
      }
      if (on) return int32_t(i);
    }
    return add_plane(plane);
  }

  // Whether `p` is `plane`, or `plane` turned round (`*flipped`).
  static bool plane_equal(const PatchPlane& p, const float plane[4], bool* flipped) {
    if (mag(p.n[0] - plane[0]) < kSameNormal && mag(p.n[1] - plane[1]) < kSameNormal &&
        mag(p.n[2] - plane[2]) < kSameNormal && mag(p.d - plane[3]) < kSameDist) {
      *flipped = false;
      return true;
    }
    const float inv[4] = {-plane[0], -plane[1], -plane[2], -plane[3]};
    if (mag(p.n[0] - inv[0]) < kSameNormal && mag(p.n[1] - inv[1]) < kSameNormal &&
        mag(p.n[2] - inv[2]) < kSameNormal && mag(p.d - inv[3]) < kSameDist) {
      *flipped = true;
      return true;
    }
    return false;
  }

  // The same plane either way round, else a new one.
  int32_t find_plane_either(const float plane[4], bool* flipped) {
    for (size_t i = 0; i < planes.size(); ++i) {
      if (plane_equal(planes[i], plane, flipped)) return int32_t(i);
    }
    *flipped = false;
    return add_plane(plane);
  }

  Side point_side(const float p[3], int32_t plane) const {
    if (plane == -1) return kOn;
    const PatchPlane& q = planes[size_t(plane)];
    const float d = dot(p, q.n) - q.d;
    if (double(d) > kOnPlane) return kFront;
    if (double(d) < -kOnPlane) return kBack;
    return kOn;
  }

  // A cell's triangle's plane, the other triangle's when it has none.
  int32_t grid_plane(int i, int j, int tri) {
    const int32_t p = cell_plane(i, j, tri);
    return p != -1 ? p : cell_plane(i, j, tri ^ 1);
  }

  // A border along an edge of cell (i, j) with nothing across it: the plane through the edge and
  // a point 4 units up the cell's own plane. `k`: 0 top, 1 right, 2 bottom, 3 left, 4 and 5 the
  // diagonal out of triangle 0 and 1. A cell with no plane at all has no such border (−1).
  int32_t edge_plane(int i, int j, int k) {
    const float *p1 = nullptr, *p2 = nullptr;
    int tri = 0;
    bool turned = false;
    switch (k) {
      case 0:
        p1 = g.at(i, j), p2 = g.at(i + 1, j), tri = 0;
        break;
      case 2:
        p1 = g.at(i, j + 1), p2 = g.at(i + 1, j + 1), tri = 1, turned = true;
        break;
      case 3:
        p1 = g.at(i, j), p2 = g.at(i, j + 1), tri = 1, turned = true;
        break;
      case 1:
        p1 = g.at(i + 1, j), p2 = g.at(i + 1, j + 1), tri = 0;
        break;
      case 4:
        p1 = g.at(i + 1, j + 1), p2 = g.at(i, j), tri = 0;
        break;
      default:
        p1 = g.at(i, j), p2 = g.at(i + 1, j + 1), tri = 1;
        break;
    }
    const int32_t p = grid_plane(i, j, tri);
    if (p < 0) return -1;
    float up[3];
    for (int a = 0; a < 3; ++a) up[a] = p1[a] + planes[size_t(p)].n[a] * 4;
    return turned ? find_plane(p2, p1, up) : find_plane(p1, p2, up);
  }

  // Which side of each border the facet lies on; a border all its points lie on is dropped (−1).
  // `which`: −1 the whole cell, 0 and 1 its triangles.
  void set_border_inward(PatchFacet& f, int i, int j, int which) {
    const float* pts[4];
    int n = 3;
    if (which == -1) {
      pts[0] = g.at(i, j), pts[1] = g.at(i + 1, j), pts[2] = g.at(i + 1, j + 1);
      pts[3] = g.at(i, j + 1);
      n = 4;
    } else if (which == 0) {
      pts[0] = g.at(i, j), pts[1] = g.at(i + 1, j), pts[2] = g.at(i + 1, j + 1);
    } else {
      pts[0] = g.at(i + 1, j + 1), pts[1] = g.at(i, j + 1), pts[2] = g.at(i, j);
    }
    for (int k = 0; k < f.borders; ++k) {
      int front = 0, back = 0;
      for (int l = 0; l < n; ++l) {
        const Side s = point_side(pts[l], f.border[k]);
        front += s == kFront;
        back += s == kBack;
      }
      if (front && !back) {
        f.inward[k] = true;
      } else if (back && !front) {
        f.inward[k] = false;
      } else if (!front && !back) {
        f.border[k] = -1;
      } else {
        f.inward[k] = false;  // the border cuts the facet
      }
    }
  }

  // The border's plane as the facet sees it: its normal out of the facet.
  void border_out(const PatchFacet& f, int k, float plane[4]) const {
    const PatchPlane& q = planes[size_t(f.border[k])];
    if (f.inward[k]) {
      copy(q.n, plane);
      plane[3] = q.d;
    } else {
      for (int a = 0; a < 3; ++a) plane[a] = 0.0f - q.n[a];
      plane[3] = -q.d;
    }
  }

  // Whether the facet's borders close it: its outline is there and within the map.
  bool validate(const PatchFacet& f, bool* fatal) {
    if (f.plane == -1) return false;
    Winding w;
    const PatchPlane& sp = planes[size_t(f.plane)];
    if (!base_winding(sp.n, sp.d, &w)) {
      *fatal = true;
      why = "a facet's plane is not a number";
      return false;
    }
    for (int k = 0; k < f.borders; ++k) {
      if (f.border[k] == -1) return false;
      float plane[4];
      border_out(f, k, plane);
      const Chop c = chop(&w, plane, plane[3], kChop);
      if (c == Chop::gone) return false;
      if (c == Chop::overflow) {
        *fatal = true;
        why = "a facet's outline has more than 64 points";
        return false;
      }
    }
    float lo[3] = {kBig, kBig, kBig}, hi[3] = {-kBig, -kBig, -kBig};
    for (int i = 0; i < w.n; ++i) {
      for (int a = 0; a < 3; ++a) {
        if (w.p[i][a] < lo[a]) lo[a] = w.p[i][a];
        if (w.p[i][a] > hi[a]) hi[a] = w.p[i][a];
      }
    }
    for (int a = 0; a < 3; ++a) {
      if (hi[a] - lo[a] > kBig || lo[a] >= kBig || hi[a] <= -kBig) return false;
    }
    return true;
  }

  bool push_border(PatchFacet& f, int32_t plane, bool inward) {
    if (plane == -2) return false;
    if (f.borders >= kMaxFacetBorders) {
      why = "a facet with more than " + std::to_string(kMaxFacetBorders) + " borders";
      return false;
    }
    f.border[f.borders] = plane;
    f.inward[f.borders] = inward;
    ++f.borders;
    return true;
  }

  // Adds the facet's bevels and its back. False: a limit was passed (`why`).
  bool add_bevels(PatchFacet& f) {
    Winding w;
    const PatchPlane sp = planes[size_t(f.plane)];
    if (!base_winding(sp.n, sp.d, &w)) {
      why = "a facet's plane is not a number";
      return false;
    }
    float plane[4];
    for (int k = 0; k < f.borders; ++k) {
      if (f.border[k] == f.plane) continue;
      border_out(f, k, plane);
      const Chop c = chop(&w, plane, plane[3], kChop);
      if (c == Chop::gone) return true;  // no outline: the facet stays without bevels or a back
      if (c == Chop::overflow) {
        why = "a facet's outline has more than 64 points";
        return false;
      }
    }
    float lo[3] = {kBig, kBig, kBig}, hi[3] = {-kBig, -kBig, -kBig};
    for (int i = 0; i < w.n; ++i) {
      for (int a = 0; a < 3; ++a) {
        if (w.p[i][a] < lo[a]) lo[a] = w.p[i][a];
        if (w.p[i][a] > hi[a]) hi[a] = w.p[i][a];
      }
    }
    const auto present = [&](const float q[4], bool* flipped) {
      if (plane_equal(planes[size_t(f.plane)], q, flipped)) return true;
      for (int i = 0; i < f.borders; ++i) {
        if (plane_equal(planes[size_t(f.border[i])], q, flipped)) return true;
      }
      return false;
    };
    // The six axial planes of the outline's box.
    for (int axis = 0; axis < 3; ++axis) {
      for (int dir = -1; dir <= 1; dir += 2) {
        plane[0] = plane[1] = plane[2] = 0;
        plane[axis] = float(dir);
        plane[3] = dir == 1 ? hi[axis] : -lo[axis];
        bool flipped = false;
        if (present(plane, &flipped)) continue;
        const int32_t at = find_plane_either(plane, &flipped);
        if (!push_border(f, at, flipped)) return false;
      }
    }
    // For every slanted edge of the outline, the planes through it along each axis that keep the
    // whole outline behind them.
    for (int j = 0; j < w.n; ++j) {
      const int next = (j + 1) % w.n;
      float vec[3];
      for (int a = 0; a < 3; ++a) vec[a] = w.p[j][a] - w.p[next][a];
      if (normalize(vec) < 0.5f) continue;
      // An edge within 0.0001 of an axis is that axis.
      for (int a = 0; a < 3; ++a) {
        if (mag(vec[a] - 1) < kSameNormal) {
          vec[0] = vec[1] = vec[2] = 0;
          vec[a] = 1;
          break;
        }
        if (mag(vec[a] - -1.0f) < kSameNormal) {
          vec[0] = vec[1] = vec[2] = 0;
          vec[a] = -1;
          break;
        }
      }
      if (vec[0] == -1 || vec[0] == 1 || vec[1] == -1 || vec[1] == 1 || vec[2] == -1 || vec[2] == 1)
        continue;
      for (int axis = 0; axis < 3; ++axis) {
        for (int dir = -1; dir <= 1; dir += 2) {
          float along[3] = {0, 0, 0};
          along[axis] = float(dir);
          cross(vec, along, plane);
          if (normalize(plane) < 0.5f) continue;
          plane[3] = dot(w.p[j], plane);
          int l = 0;
          for (; l < w.n; ++l) {
            const float d = dot(w.p[l], plane) - plane[3];
            if (double(d) > 0.1) break;
          }
          if (l < w.n) continue;
          bool flipped = false;
          if (present(plane, &flipped)) continue;
          const int32_t at = find_plane_either(plane, &flipped);
          if (at == -2) return false;
          // A bevel that leaves nothing of the outline is not one (its plane stays listed).
          Winding w2 = w;
          const PatchPlane& q = planes[size_t(at)];
          float cut[4];
          if (flipped) {
            copy(q.n, cut);
            cut[3] = q.d;
          } else {
            for (int a = 0; a < 3; ++a) cut[a] = -q.n[a];
            cut[3] = -q.d;
          }
          const Chop c = chop(&w2, cut, cut[3], kChop);
          if (c == Chop::gone) continue;
          if (c == Chop::overflow) {
            why = "a facet's outline has more than 64 points";
            return false;
          }
          if (!push_border(f, at, flipped)) return false;
        }
      }
    }
    // Its own plane as its back.
    return push_border(f, f.plane, true);
  }

  // Validates `f` and, when it holds, bevels and keeps it. False: a limit was passed.
  bool keep(PatchFacet& f) {
    bool fatal = false;
    if (!validate(f, &fatal)) return !fatal;
    if (!add_bevels(f)) return false;
    facets.push_back(f);
    return true;
  }

  bool run() {
    cell.assign(size_t(kMaxPatchGrid) * kMaxPatchGrid * 2, -1);
    // A plane for each triangle of the grid.
    for (int i = 0; i < g.width - 1; ++i) {
      for (int j = 0; j < g.height - 1; ++j) {
        const int32_t a = find_plane(g.at(i, j), g.at(i + 1, j), g.at(i + 1, j + 1));
        if (a == -2) return false;
        cell_plane(i, j, 0) = a;
        const int32_t b = find_plane(g.at(i + 1, j + 1), g.at(i, j + 1), g.at(i, j));
        if (b == -2) return false;
        cell_plane(i, j, 1) = b;
      }
    }
    enum { kTop, kRight, kBottom, kLeft };
    for (int i = 0; i < g.width - 1; ++i) {
      for (int j = 0; j < g.height - 1; ++j) {
        int32_t borders[4];
        const int32_t own0 = cell_plane(i, j, 0), own1 = cell_plane(i, j, 1);
        // Each edge's border: the neighbour's plane, else (none, or the cell's own) an edge plane.
        const auto border = [&](int which, bool has, int ni, int nj, int ntri, bool wraps, int wi,
                                int wj, int32_t own, int edge) {
          int32_t b = -1;
          if (has) {
            b = cell_plane(ni, nj, ntri);
          } else if (wraps) {
            b = cell_plane(wi, wj, ntri);
          }
          if (b == -1 || b == own) b = edge_plane(i, j, edge);
          borders[which] = b;
          return b != -2;
        };
        if (!border(kTop, j > 0, i, j - 1, 1, g.wrap_height, i, g.height - 2, own0, 0))
          return false;
        if (!border(kBottom, j < g.height - 2, i, j + 1, 0, g.wrap_height, i, 0, own1, 2))
          return false;
        if (!border(kLeft, i > 0, i - 1, j, 0, g.wrap_width, g.width - 2, j, own1, 3)) return false;
        if (!border(kRight, i < g.width - 2, i + 1, j, 1, g.wrap_width, 0, j, own0, 1))
          return false;

        if (int(facets.size()) == kMaxPatchFacets) {
          why = "more than " + std::to_string(kMaxPatchFacets) + " facets";
          return false;
        }
        PatchFacet f;
        if (own0 == own1) {
          if (own0 == -1) continue;  // the cell is a line or a point
          f.plane = own0;
          f.borders = 4;
          f.border[0] = borders[kTop];
          f.border[1] = borders[kRight];
          f.border[2] = borders[kBottom];
          f.border[3] = borders[kLeft];
          set_border_inward(f, i, j, -1);
          if (!keep(f)) return false;
          continue;
        }
        f.plane = own0;
        f.borders = 3;
        f.border[0] = borders[kTop];
        f.border[1] = borders[kRight];
        f.border[2] = own1;
        if (f.border[2] == -1) {
          f.border[2] = borders[kBottom];
          if (f.border[2] == -1) f.border[2] = edge_plane(i, j, 4);
          if (f.border[2] == -2) return false;
        }
        set_border_inward(f, i, j, 0);
        if (!keep(f)) return false;

        if (int(facets.size()) == kMaxPatchFacets) {
          why = "more than " + std::to_string(kMaxPatchFacets) + " facets";
          return false;
        }
        f = PatchFacet{};
        f.plane = own1;
        f.borders = 3;
        f.border[0] = borders[kBottom];
        f.border[1] = borders[kLeft];
        f.border[2] = own0;
        if (f.border[2] == -1) {
          f.border[2] = borders[kTop];
          if (f.border[2] == -1) f.border[2] = edge_plane(i, j, 5);
          if (f.border[2] == -2) return false;
        }
        set_border_inward(f, i, j, 1);
        if (!keep(f)) return false;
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
  Grid g;
  g.width = width;
  g.height = height;
  g.points.resize(size_t(kMaxPatchGrid) * kMaxPatchGrid);
  for (int i = 0; i < width; ++i) {
    for (int j = 0; j < height; ++j) {
      copy(points.data() + (size_t(j) * size_t(width) + size_t(i)) * 3, g.at(i, j));
    }
  }
  const char* wide = "its grid subdivides past 129 points a side";
  set_wrap_width(g);
  if (!subdivide_columns(g)) return fail(wide);
  remove_degenerate_columns(g);
  transpose(g);
  set_wrap_width(g);
  if (!subdivide_columns(g)) return fail(wide);
  remove_degenerate_columns(g);

  PatchSolid& s = *out;
  s.planes.clear();
  s.facets.clear();
  for (int a = 0; a < 3; ++a) {
    s.lo[a] = 99999;
    s.hi[a] = -99999;
  }
  for (int i = 0; i < g.width; ++i) {
    for (int j = 0; j < g.height; ++j) {
      const float* p = g.at(i, j);
      for (int a = 0; a < 3; ++a) {
        if (p[a] < s.lo[a]) s.lo[a] = p[a];
        if (p[a] > s.hi[a]) s.hi[a] = p[a];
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
