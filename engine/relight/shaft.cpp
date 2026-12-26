// The shaft's planes, the walk that collects what they hold, and the rays over a lamp's disc.
//
// ge:summary Defines lamp_seen, faces_near, blocked and nearest_block
// ge:keywords relight shaft planes occluder walk soft-shadow disc-samples moller-trumbore vector
// ge:skill render perf
// ge:test tests/relight_field_test.cpp
#include "relight/shaft.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::relight {

namespace {

constexpr int kStack = 96;
constexpr int kMostSamples = 64;
constexpr int kFew = 8;  // samples tried before the rest

struct Plane {
  float n[3], d;  // inside: n . x <= d
};

struct Shaft {
  std::array<Plane, 6> planes;
  int count = 0;
};

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The used points' four corners round them on the sheet, `wider` m past them and lifted off it.
bool corners_of(const Sheet& sheet, const TilePoints& pts, float wider, float out[4][3]) {
  float u[3], v[3], n[3];
  for (int k = 0; k < 3; k++) {
    u[k] = static_cast<float>(sheet.u[k]);
    v[k] = static_cast<float>(sheet.v[k]);
    n[k] = static_cast<float>(sheet.n[k]);
  }
  float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
  for (int i = 0; i < kPoints * kPoints; i++) {
    if (!pts.used[i]) continue;
    const float a = dot3(pts.p[i], u), b = dot3(pts.p[i], v);
    lo[0] = std::min(lo[0], a);
    hi[0] = std::max(hi[0], a);
    lo[1] = std::min(lo[1], b);
    hi[1] = std::max(hi[1], b);
  }
  if (lo[0] > hi[0]) return false;
  const float d = static_cast<float>(sheet.d) + kLift;
  for (int k = 0; k < 2; k++) {
    lo[k] -= wider;
    hi[k] += wider;
  }
  const float at[4][2] = {{lo[0], lo[1]}, {hi[0], lo[1]}, {hi[0], hi[1]}, {lo[0], hi[1]}};
  for (int c = 0; c < 4; c++)
    for (int k = 0; k < 3; k++) out[c][k] = u[k] * at[c][0] + v[k] * at[c][1] + n[k] * d;
  return true;
}

Shaft make_shaft(const Sheet& sheet, const float c[4][3], const ShaftLamp& lamp) {
  Shaft s;
  float mid[3], n[3];
  for (int k = 0; k < 3; k++) {
    mid[k] = (c[0][k] + c[1][k] + c[2][k] + c[3][k]) / 4;
    n[k] = static_cast<float>(sheet.n[k]);
  }
  // Nothing at or under the tile's own plane stands in its light.
  s.planes[s.count++] = {{-n[0], -n[1], -n[2]}, -(static_cast<float>(sheet.d) + kLift * 0.2f)};
  // Nothing past the lamp does either.
  float a[3];
  for (int k = 0; k < 3; k++) a[k] = lamp.pos[k] - mid[k];
  const float al = std::sqrt(dot3(a, a));
  if (al > 1e-6f) {
    for (float& k : a) k /= al;
    s.planes[s.count++] = {{a[0], a[1], a[2]}, dot3(a, lamp.pos) + lamp.radius};
  }
  for (int e = 0; e < 4; e++) {
    const float* p = c[e];
    const float* q = c[(e + 1) & 3];
    float x[3], y[3];
    for (int k = 0; k < 3; k++) {
      x[k] = q[k] - p[k];
      y[k] = lamp.pos[k] - p[k];
    }
    Plane pl{{x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]}, 0};
    const float len = std::sqrt(dot3(pl.n, pl.n));
    if (len < 1e-9f) continue;
    float side = 0;
    for (int k = 0; k < 3; k++) side += pl.n[k] * (mid[k] - p[k]);
    const float sign = side > 0 ? -1 / len : 1 / len;
    for (float& k : pl.n) k *= sign;
    pl.d = dot3(pl.n, lamp.pos) + lamp.radius;
    for (int k = 0; k < 4; k++) pl.d = std::max(pl.d, dot3(pl.n, c[k]));
    pl.d += 1e-4f;
    s.planes[s.count++] = pl;
  }
  return s;
}

bool outside(const Shaft& s, const bake::BvhNode& n) {
  for (int i = 0; i < s.count; i++) {
    const Plane& p = s.planes[i];
    float least = 0;
    for (int k = 0; k < 3; k++) least += p.n[k] * (p.n[k] > 0 ? n.lo[k] : n.hi[k]);
    if (least > p.d) return true;
  }
  return false;
}

bool outside(const Shaft& s, const float* prim) {
  for (int i = 0; i < s.count; i++) {
    const Plane& p = s.planes[i];
    const float a = dot3(p.n, prim) - p.d;
    if (a > 0 && a + dot3(p.n, prim + 3) > 0 && a + dot3(p.n, prim + 6) > 0) return true;
  }
  return false;
}

template <class Out>
void collect(const bake::Bvh& tree, Out&& skip_node, const auto& skip_face, Blockers& out) {
  out.clear();
  out.tree = &tree;
  if (tree.tris.empty()) return;
  uint32_t stack[kStack];
  int top = 0;
  stack[top++] = 0;
  while (top > 0) {
    const bake::BvhNode& n = tree.nodes[stack[--top]];
    if (skip_node(n)) continue;
    if (n.count > 0) {
      for (uint32_t i = n.first; i < n.first + n.count; i++) {
        const float* prim = &tree.prim[size_t{i} * 9];
        if (skip_face(prim)) continue;
        if (tree.cut.empty() || tree.cut[i] == bake::kNoHoles) {
          out.solid.add(prim);
        } else {
          out.cut.add(prim);
          out.tri.push_back(i);
        }
      }
    } else if (top + 2 <= kStack) {
      stack[top++] = n.first + 1;
      stack[top++] = n.first;
    }
  }
}

// The blockers that come within `reach` of the tile put first; how many they are.
size_t beside_first(const float c[4][3], float reach, FaceRows& b) {
  float lo[3], hi[3];
  for (int k = 0; k < 3; k++) {
    lo[k] = std::min({c[0][k], c[1][k], c[2][k], c[3][k]}) - reach;
    hi[k] = std::max({c[0][k], c[1][k], c[2][k], c[3][k]}) + reach;
  }
  size_t first = 0;
  for (size_t i = 0; i < b.size(); i++) {
    bool away = false;
    for (size_t k = 0; k < 3; k++) {
      const float p = b.row[k][i], q = p + b.row[3 + k][i], r = p + b.row[6 + k][i];
      away = away || std::min({p, q, r}) > hi[k] || std::max({p, q, r}) < lo[k];
    }
    if (away) continue;
    for (auto& row : b.row) std::swap(row[i], row[first]);
    first++;
  }
  return first;
}

// Points over a disc of radius 1, an even spread (the golden angle), in an order whose first eight
// are an even spread too.
const std::array<std::array<float, 2>, kMostSamples>& disc_points(int count) {
  static const auto make = [](int n) {
    std::array<std::array<float, 2>, kMostSamples> out{};
    // An additive recurrence on the plastic number: the first few are spread as well as all of
    // them.
    for (int i = 0; i < n; i++) {
      const double x = 0.5 + i * 0.7548776662466927, y = 0.5 + i * 0.5698402909980532;
      const double r = std::sqrt(x - std::floor(x)), a = (y - std::floor(y)) * 6.283185307179586;
      out[static_cast<size_t>(i)] = {static_cast<float>(r * core::libm::cos(a)),
                                     static_cast<float>(r * core::libm::sin(a))};
    }
    return out;
  };
  static const std::array<std::array<std::array<float, 2>, kMostSamples>, 4> sets = {
      make(8), make(16), make(32), make(64)};
  return sets[count <= 8 ? 0 : count <= 16 ? 1 : count <= 32 ? 2 : 3];
}

constexpr size_t kLane = 16;

// Whether one of the faces `at` .. `at` + kLane (none past `count`) crosses the line.
bool lane_crossed(const FaceRows& b, size_t at, size_t count, const float o[3], const float d[3],
                  float t0, float t1) {
  const float *vx = b.row[0].data(), *vy = b.row[1].data(), *vz = b.row[2].data();
  const float *ax = b.row[3].data(), *ay = b.row[4].data(), *az = b.row[5].data();
  const float *bx = b.row[6].data(), *by = b.row[7].data(), *bz = b.row[8].data();
  const size_t end = std::min(count, at + kLane);
  int any = 0;
  for (size_t i = at; i < end; i++) {
    const float qx = d[1] * bz[i] - d[2] * by[i], qy = d[2] * bx[i] - d[0] * bz[i],
                qz = d[0] * by[i] - d[1] * bx[i];
    const float det = ax[i] * qx + ay[i] * qy + az[i] * qz;
    // Every test is multiplied through by det's sign, so nothing divides.
    const float sg = det < 0 ? -1.0f : 1.0f, ad = det * sg;
    const float sx = (o[0] - vx[i]) * sg, sy = (o[1] - vy[i]) * sg, sz = (o[2] - vz[i]) * sg;
    const float u = sx * qx + sy * qy + sz * qz;
    const float rx = sy * az[i] - sz * ay[i], ry = sz * ax[i] - sx * az[i],
                rz = sx * ay[i] - sy * ax[i];
    const float v = d[0] * rx + d[1] * ry + d[2] * rz;
    const float t = bx[i] * rx + by[i] * ry + bz[i] * rz;
    any |= static_cast<int>(ad > 1e-12f) & static_cast<int>(u >= 0) & static_cast<int>(v >= 0) &
           static_cast<int>(u + v <= ad) & static_cast<int>(t > t0 * ad) &
           static_cast<int>(t < t1 * ad);
  }
  return any != 0;
}

struct Crossing {
  float t = -INFINITY, b1 = 0, b2 = 0;  // t in the line's lengths; -inf: it misses the face
};

Crossing cross_face(const FaceRows& b, size_t i, const float o[3], const float d[3]) {
  const float a[3] = {b.row[3][i], b.row[4][i], b.row[5][i]};
  const float c[3] = {b.row[6][i], b.row[7][i], b.row[8][i]};
  const float q[3] = {d[1] * c[2] - d[2] * c[1], d[2] * c[0] - d[0] * c[2],
                      d[0] * c[1] - d[1] * c[0]};
  const float det = dot3(a, q);
  if (det > -1e-12f && det < 1e-12f) return {};
  const float inv = 1 / det;
  const float s[3] = {o[0] - b.row[0][i], o[1] - b.row[1][i], o[2] - b.row[2][i]};
  const float u = dot3(s, q) * inv;
  const float r[3] = {s[1] * a[2] - s[2] * a[1], s[2] * a[0] - s[0] * a[2],
                      s[0] * a[1] - s[1] * a[0]};
  const float v = dot3(d, r) * inv, t = dot3(c, r) * inv;
  if (!(u >= 0 && v >= 0 && u + v <= 1)) return {};
  return {t, u, v};
}

}  // namespace

bool blocked(const FaceRows& b, size_t count, size_t& last, const float o[3], const float d[3],
             float t0, float t1) {
  // What stood in the last ray's way most often stands in this one's.
  if (last < count && lane_crossed(b, last, count, o, d, t0, t1)) return true;
  for (size_t at = 0; at < count; at += kLane) {
    if (at == last || !lane_crossed(b, at, count, o, d, t0, t1)) continue;
    last = at;
    return true;
  }
  return false;
}

bool blocked_by_cut(const Blockers& b, const float o[3], const float d[3], float t0, float t1) {
  const size_t count = b.cut.size();
  for (size_t at = 0; at < count; at += kLane) {
    if (!lane_crossed(b.cut, at, count, o, d, t0, t1)) continue;
    for (size_t i = at; i < std::min(count, at + kLane); i++) {
      const Crossing x = cross_face(b.cut, i, o, d);
      if (x.t > t0 && x.t < t1 && !bake::passes(*b.tree, b.tri[i], x.b1, x.b2)) return true;
    }
  }
  return false;
}

float nearest_block(const Blockers& b, const float o[3], const float d[3], float t0, float t1) {
  float best = t1;
  for (size_t i = 0; i < b.solid.size(); i++) {
    const float t = cross_face(b.solid, i, o, d).t;
    if (t > t0 && t < best) best = t;
  }
  for (size_t i = 0; i < b.cut.size(); i++) {
    const Crossing x = cross_face(b.cut, i, o, d);
    if (x.t > t0 && x.t < best && !bake::passes(*b.tree, b.tri[i], x.b1, x.b2)) best = x.t;
  }
  return best;
}

Seen lamp_seen(const bake::Bvh& tree, const Sheet& sheet, const TilePoints& pts,
               const ShaftLamp& lamp, int samples, float round, Blockers& found, float* share) {
  constexpr int kAll = kPoints * kPoints;
  std::fill(share, share + kAll, 1.0f);
  float c[4][3];
  if (!corners_of(sheet, pts, round, c)) return Seen::hidden;
  const float n[3] = {static_cast<float>(sheet.n[0]), static_cast<float>(sheet.n[1]),
                      static_cast<float>(sheet.n[2])};
  // One wall before the whole tile is most of what a lamp a room away meets: the face the middle's
  // ray hits, tried on the corners' alone.
  float mid[3];
  bake::Ray ray;
  for (int k = 0; k < 3; k++) {
    mid[k] = (c[0][k] + c[1][k] + c[2][k] + c[3][k]) / 4;
    ray.o[k] = mid[k];
    ray.d[k] = lamp.pos[k] - mid[k];
  }
  ray.t_min = 1e-6f;
  ray.t_max = 1;
  const bake::Hit hit = bake::closest_hit(tree, ray);
  const Shaft shaft = make_shaft(sheet, c, lamp);
  collect(
      tree, [&](const bake::BvhNode& b) { return outside(shaft, b); },
      [&](const float* prim) { return outside(shaft, prim); }, found);
  if (found.empty()) return Seen::whole;

  const float dist = std::sqrt(dot3(ray.d, ray.d));
  float axis[3], x[3], y[3];
  for (int k = 0; k < 3; k++) axis[k] = ray.d[k] / std::max(dist, 1e-6f);
  const int least = std::fabs(axis[0]) < std::fabs(axis[1])
                        ? (std::fabs(axis[0]) < std::fabs(axis[2]) ? 0 : 2)
                        : (std::fabs(axis[1]) < std::fabs(axis[2]) ? 1 : 2);
  float e[3] = {0, 0, 0};
  e[least] = 1;
  x[0] = axis[1] * e[2] - axis[2] * e[1];
  x[1] = axis[2] * e[0] - axis[0] * e[2];
  x[2] = axis[0] * e[1] - axis[1] * e[0];
  const float xl = 1 / std::sqrt(dot3(x, x));
  for (float& k : x) k *= xl;
  y[0] = axis[1] * x[2] - axis[2] * x[1];
  y[1] = axis[2] * x[0] - axis[0] * x[2];
  y[2] = axis[0] * x[1] - axis[1] * x[0];

  const size_t beside = beside_first(c, round, found.solid);
  size_t last = 0, last_beside = 0;
  auto open = [&](const float p[3], float dx, float dy) {
    float o[3], d[3], to[3], off[3];
    for (int k = 0; k < 3; k++) {
      o[k] = p[k] + n[k] * kLift;
      to[k] = lamp.pos[k] - o[k];
      off[k] = (x[k] * dx + y[k] * dy) * lamp.radius;
    }
    // A wide lamp reaches behind the face's own plane, where no wall is asked for: the place across
    // the lamp stands for one there.
    const float side = dot3(n, to) + dot3(n, off) < 0 ? -1.0f : 1.0f;
    for (int k = 0; k < 3; k++) d[k] = to[k] + off[k] * side;
    return !blocked(found.solid, found.solid.size(), last, o, d, 1e-6f, 0.9995f) &&
           !blocked_by_cut(found, o, d, 1e-6f, 0.9995f);
  };
  const int total = samples <= 8 ? 8 : samples <= 16 ? 16 : samples <= 32 ? 32 : 64;
  const auto& disc = disc_points(total);
  // A point stands for the wall round it: each sample starts at its own place there, so an edge
  // sharper than the lattice is carried as its share of a cell and runs straight between points.
  // A place behind another wall falls back on the point itself.
  std::array<float, kMostSamples> away_u, away_v;
  for (int s = 0; s < total; s++) {
    const auto& at = disc[static_cast<size_t>((s * 5 + 3) % total)];
    away_u[static_cast<size_t>(s)] = -at[1] * round;
    away_v[static_cast<size_t>(s)] = at[0] * round;
  }
  float u[3], v[3];
  for (int k = 0; k < 3; k++) {
    u[k] = static_cast<float>(sheet.u[k]);
    v[k] = static_cast<float>(sheet.v[k]);
  }
  auto sample = [&](const float p[3], int s) {
    float from[3], step[3], at[3];
    for (int k = 0; k < 3; k++) {
      from[k] = p[k] + n[k] * kLift;
      step[k] = u[k] * away_u[static_cast<size_t>(s)] + v[k] * away_v[static_cast<size_t>(s)];
      at[k] = p[k] + step[k];
    }
    const auto& to = disc[static_cast<size_t>(s)];
    const bool back =
        beside > 0 && blocked(found.solid, beside, last_beside, from, step, -0.15f, 1);
    return open(back ? p : at, to[0], to[1]);
  };
  if (hit.hit()) {
    // Behind something: a coarse look, and only a tile that glimpses the lamp goes on. Each point
    // tries its own three places, so the tile between them tries them all many times over.
    bool glimpse = false;
    int turn = 0;
    for (int j = 0; j < kPoints && !glimpse; j += 2) {
      for (int i = 0; i < kPoints && !glimpse; i += 2, turn += 3) {
        const int at = j * kPoints + i;
        if (!pts.used[at]) continue;
        for (int s = 0; s < 3 && !glimpse; s++) glimpse = sample(pts.p[at], (turn + s) % total);
      }
    }
    if (!glimpse) return Seen::hidden;
  }
  std::array<int, kAll> few;
  for (int i = 0; i < kAll; i++) {
    few[static_cast<size_t>(i)] = -1;
    if (!pts.used[i]) continue;
    int seen = 0;
    for (int at = 0; at < kFew; at++) seen += sample(pts.p[i], at) ? 1 : 0;
    few[static_cast<size_t>(i)] = seen;
  }
  bool all = true, none = true;
  for (int i = 0; i < kAll; i++) {
    int seen = few[static_cast<size_t>(i)], sent = kFew;
    if (seen < 0) continue;
    // An edge runs here when the few disagree, among themselves or with a point beside this one.
    const int col = i % kPoints, row = i / kPoints;
    auto differs = [&](int dx, int dy) {
      if (col + dx < 0 || col + dx >= kPoints || row + dy < 0 || row + dy >= kPoints) return false;
      const int other = few[size_t(row + dy) * kPoints + size_t(col + dx)];
      return other >= 0 && other != seen;
    };
    if ((seen > 0 && seen < kFew) || differs(1, 0) || differs(-1, 0) || differs(0, 1) ||
        differs(0, -1)) {
      for (; sent < total; sent++) seen += sample(pts.p[i], sent) ? 1 : 0;
    }
    share[i] = static_cast<float>(seen) / static_cast<float>(sent);
    all = all && seen == sent;
    none = none && seen == 0;
  }
  return none ? Seen::hidden : all ? Seen::whole : Seen::edged;
}

void faces_near(const bake::Bvh& tree, const Sheet& sheet, const TilePoints& pts, float reach,
                Blockers& out) {
  out.clear();
  float c[4][3];
  if (!corners_of(sheet, pts, 0, c)) return;
  float lo[3], hi[3], n[3];
  for (int k = 0; k < 3; k++) {
    n[k] = static_cast<float>(sheet.n[k]);
    lo[k] = std::min({c[0][k], c[1][k], c[2][k], c[3][k]}) - reach;
    hi[k] = std::max({c[0][k], c[1][k], c[2][k], c[3][k]}) + reach;
  }
  const float least = static_cast<float>(sheet.d) + kLift * 0.2f;
  collect(
      tree,
      [&](const bake::BvhNode& b) {
        float most = 0;
        for (int k = 0; k < 3; k++) {
          if (b.lo[k] > hi[k] || b.hi[k] < lo[k]) return true;
          most += n[k] * (n[k] > 0 ? b.hi[k] : b.lo[k]);
        }
        return most < least;
      },
      [&](const float* p) {
        const float a = dot3(n, p) - least;
        if (a < 0 && a + dot3(n, p + 3) < 0 && a + dot3(n, p + 6) < 0) return true;
        for (int k = 0; k < 3; k++) {
          const float s = std::min({p[k], p[k] + p[3 + k], p[k] + p[6 + k]});
          const float b = std::max({p[k], p[k] + p[3 + k], p[k] + p[6 + k]});
          if (s > hi[k] || b < lo[k]) return true;
        }
        return false;
      },
      out);
}

}  // namespace ge::relight
