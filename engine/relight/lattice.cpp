// The sheets by plane, the tiles by a separating-axis walk over each face, the points by the
// nearest spot on the tile's faces.
//
// ge:summary Defines build_lattice, tile_points, tile_under and lent_table
// ge:keywords relight lattice sheet tile rasterize separating-axis nearest-point plane-key
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/lattice.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

#include "relight/crew.hpp"

namespace ge::relight {

namespace {

constexpr double kReach = 1.45;  // cells: a face reads a point no farther than a cell's diagonal
constexpr double kInset = 0.08;  // cells: a point moved onto a face's edge steps this far inside
constexpr double kRim = 0.01;    // cells: a gap between two faces that is no rim
constexpr uint32_t kMostAcross =
    0xffff;  // tiles a sheet has each way: the shader packs both in a word

double dot3(const double a[3], const double b[3]) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
void cross3(const double a[3], const double b[3], double out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}

struct Tri2 {
  double c[3][2];  // corners on the sheet, cells
};

struct Face {
  double n[3], d = 0, area = 0;
  bool ok = false;
};

Face face_of(const bake::Scene& s, uint32_t t) {
  double p[3][3], a[3], b[3];
  for (int c = 0; c < 3; c++)
    for (int k = 0; k < 3; k++) p[c][k] = s.positions[size_t{s.indices[t * 3 + c]} * 3 + k];
  for (int k = 0; k < 3; k++) {
    a[k] = p[1][k] - p[0][k];
    b[k] = p[2][k] - p[0][k];
  }
  Face f;
  cross3(a, b, f.n);
  const double len = std::sqrt(dot3(f.n, f.n));
  if (len < 1e-9) return f;
  for (double& k : f.n) {
    k /= len;
    if (std::fabs(k) < 1e-5) k = 0;
    if (std::fabs(k) > 1 - 1e-6) k = k > 0 ? 1 : -1;
  }
  f.d = dot3(f.n, p[0]);
  f.area = len / 2;
  f.ok = true;
  return f;
}

void axes_of(const double n[3], double u[3], double v[3]) {
  // A floor's grid runs along x and z; a wall's along the level and up it.
  const double up[3] = {0, 1, 0}, x[3] = {1, 0, 0};
  cross3(std::fabs(n[1]) > 0.999 ? x : up, n, u);
  const double len = std::sqrt(dot3(u, u));
  for (int k = 0; k < 3; k++) u[k] /= len;
  cross3(n, u, v);
}

Tri2 on_sheet(const bake::Scene& s, uint32_t t, const Sheet& sh, double inv) {
  Tri2 out;
  for (int c = 0; c < 3; c++) {
    double p[3];
    for (int k = 0; k < 3; k++) p[k] = s.positions[size_t{s.indices[t * 3 + c]} * 3 + k];
    out.c[c][0] = dot3(p, sh.u) * inv;
    out.c[c][1] = dot3(p, sh.v) * inv;
  }
  return out;
}

// Whether a triangle comes within `grow` of the square [x, x + size]^2 (separating axes; the
// growth is measured along each axis, so it errs toward yes).
bool near_square(const Tri2& t, double x, double y, double size, double grow) {
  const double mx = x + size / 2, my = y + size / 2, half = size / 2 + grow;
  double lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
  for (const auto& c : t.c) {
    for (int k = 0; k < 2; k++) {
      lo[k] = std::min(lo[k], c[k]);
      hi[k] = std::max(hi[k], c[k]);
    }
  }
  if (lo[0] > mx + half || hi[0] < mx - half || lo[1] > my + half || hi[1] < my - half)
    return false;
  for (int e = 0; e < 3; e++) {
    const double* a = t.c[e];
    const double* b = t.c[(e + 1) % 3];
    const double* c = t.c[(e + 2) % 3];
    double nx = b[1] - a[1], ny = a[0] - b[0];
    if (nx * (c[0] - a[0]) + ny * (c[1] - a[1]) > 0) {
      nx = -nx;
      ny = -ny;
    }  // now it points away from the third corner
    const double near =
        nx * (mx - a[0]) + ny * (my - a[1]) - half * (std::fabs(nx) + std::fabs(ny));
    if (near > 1e-9 * (std::fabs(nx) + std::fabs(ny))) return false;
  }
  return true;
}

// The nearest spot of a triangle to q; its squared distance (0: q is on it).
double nearest(const Tri2& t, const double q[2], double out[2]) {
  bool pos = false, neg = false;
  for (int e = 0; e < 3; e++) {
    const double* a = t.c[e];
    const double* b = t.c[(e + 1) % 3];
    const double w = (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0]);
    pos = pos || w > 1e-12;
    neg = neg || w < -1e-12;
  }
  if (!(pos && neg)) {
    out[0] = q[0];
    out[1] = q[1];
    return 0;
  }
  double best = 1e300;
  for (int e = 0; e < 3; e++) {
    const double* a = t.c[e];
    const double* b = t.c[(e + 1) % 3];
    const double dx = b[0] - a[0], dy = b[1] - a[1], len2 = dx * dx + dy * dy;
    const double s =
        len2 > 0 ? std::clamp(((q[0] - a[0]) * dx + (q[1] - a[1]) * dy) / len2, 0.0, 1.0) : 0;
    const double x = a[0] + dx * s, y = a[1] + dy * s;
    const double d2 = (q[0] - x) * (q[0] - x) + (q[1] - y) * (q[1] - y);
    if (d2 < best) {
      best = d2;
      out[0] = x;
      out[1] = y;
    }
  }
  return best;
}

struct Span {
  int32_t lo[2], hi[2];  // tiles
};
Span span_of(const Tri2& t, double grow) {
  Span s{};
  for (int k = 0; k < 2; k++) {
    const double a = std::min({t.c[0][k], t.c[1][k], t.c[2][k]}) - grow;
    const double b = std::max({t.c[0][k], t.c[1][k], t.c[2][k]}) + grow;
    s.lo[k] = static_cast<int32_t>(std::floor(a / kCells));
    s.hi[k] = static_cast<int32_t>(std::floor(b / kCells));
  }
  return s;
}

// The tiles at one spacing; false when they are more than `most`.
bool lay(const bake::Scene& scene, double spacing, uint32_t most, Field& field) {
  const double inv = 1 / spacing;
  field.spacing = spacing;
  field.table.clear();
  field.tiles.clear();
  const auto tris = static_cast<uint32_t>(scene.triangles());
  std::vector<Span> spans(field.sheets.size(),
                          Span{{INT32_MAX, INT32_MAX}, {INT32_MIN, INT32_MIN}});
  for (uint32_t t = 0; t < tris; t++) {
    const uint32_t s = field.tri_sheet[t];
    if (s == kNone) continue;
    const Span a = span_of(on_sheet(scene, t, field.sheets[s], inv), 0);
    for (int k = 0; k < 2; k++) {
      spans[s].lo[k] = std::min(spans[s].lo[k], a.lo[k]);
      spans[s].hi[k] = std::max(spans[s].hi[k], a.hi[k]);
    }
  }
  size_t entries = 0;
  for (size_t s = 0; s < field.sheets.size(); s++) {
    Sheet& sh = field.sheets[s];
    sh.tx = spans[s].lo[0];
    sh.ty = spans[s].lo[1];
    sh.w = static_cast<uint32_t>(spans[s].hi[0] - spans[s].lo[0] + 1);
    sh.h = static_cast<uint32_t>(spans[s].hi[1] - spans[s].lo[1] + 1);
    sh.first = static_cast<uint32_t>(entries);
    entries += size_t{sh.w} * sh.h;
    if (std::max(sh.w, sh.h) > kMostAcross) return false;
  }
  if (entries > size_t{most} * 16) return false;
  field.table.assign(entries, kNone);
  for (uint32_t t = 0; t < tris; t++) {
    const uint32_t s = field.tri_sheet[t];
    if (s == kNone) continue;
    const Sheet& sh = field.sheets[s];
    const Tri2 tri = on_sheet(scene, t, sh, inv);
    const Span a = span_of(tri, 0);
    for (int32_t y = a.lo[1]; y <= a.hi[1]; y++) {
      for (int32_t x = a.lo[0]; x <= a.hi[0]; x++) {
        uint32_t& entry = field.table[sh.first + static_cast<uint32_t>(y - sh.ty) * sh.w +
                                      static_cast<uint32_t>(x - sh.tx)];
        if (entry != kNone || !near_square(tri, x * kCells, y * kCells, kCells, 1e-6)) continue;
        if (field.tiles.size() >= most) return false;
        entry = static_cast<uint32_t>(field.tiles.size());
        Tile tile{};
        tile.sheet = s;
        tile.x = x;
        tile.y = y;
        field.tiles.push_back(tile);
      }
    }
  }
  return true;
}

using Planes = std::map<std::array<int64_t, 4>, uint32_t>;

// A face's plane in steps (1/2048 of its normal, 2 mm), and where a part of it lies near the middle
// of two steps, the other one: two triangles of one flat wall may round to either.
struct PlaneKey {
  std::array<int64_t, 4> at, other;

  explicit PlaneKey(const Face& f) {
    const double part[4] = {f.n[0] * 2048, f.n[1] * 2048, f.n[2] * 2048, f.d * 500};
    for (size_t k = 0; k < 4; k++) {
      at[k] = other[k] = std::llround(part[k]);
      const double off = part[k] - static_cast<double>(at[k]);
      if (std::fabs(off) > 0.25) other[k] += off > 0 ? 1 : -1;
    }
  }
  // The sheet a face of this plane has made, or kNone.
  uint32_t known(const Planes& planes) const {
    for (unsigned turn = 0; turn < 16; turn++) {
      std::array<int64_t, 4> k = at;
      bool same = false;
      for (size_t i = 0; i < 4; i++) {
        if ((turn >> i & 1) == 0) continue;
        same = same || other[i] == at[i];
        k[i] = other[i];
      }
      if (same) continue;
      if (const auto found = planes.find(k); found != planes.end()) return found->second;
    }
    return kNone;
  }
};

using Edges = std::map<std::pair<uint32_t, uint32_t>, uint32_t>;  // two corners: a sheet at them

std::pair<uint32_t, uint32_t> edge_of(const bake::Scene& s, uint32_t t, size_t e) {
  const uint32_t a = s.indices[size_t{t} * 3 + e], b = s.indices[size_t{t} * 3 + (e + 1) % 3];
  return {std::min(a, b), std::max(a, b)};
}

// The sheet of a neighbour across an edge that this face lies on but for the rounding of its
// corners, or kNone: a flat wall whose corners a map kept in whole steps is not quite flat, and its
// parts must share one sheet, since they share corners.
uint32_t joined(const bake::Scene& s, uint32_t t, const Face& f, const Edges& edges,
                const std::vector<Sheet>& sheets) {
  constexpr double kSame = 0.9995;  // the cosine of 1.8 degrees
  constexpr double kOff = 0.004;    // m
  for (size_t e = 0; e < 3; e++) {
    const auto found = edges.find(edge_of(s, t, e));
    if (found == edges.end()) continue;
    const Sheet& sh = sheets[found->second];
    bool on = dot3(sh.n, f.n) > kSame;
    for (size_t c = 0; c < 3 && on; c++) {
      const float* p = &s.positions[size_t{s.indices[size_t{t} * 3 + c]} * 3];
      on = std::fabs(sh.n[0] * p[0] + sh.n[1] * p[1] + sh.n[2] * p[2] - sh.d) < kOff;
    }
    if (on) return found->second;
  }
  return kNone;
}

constexpr double kTouch = 0.015;  // m: faces of one plane this near each other are one wall

bool touches(const Tri2& a, const Tri2& b) {
  double at[2];
  for (const auto& c : a.c)
    if (nearest(b, c, at) <= kTouch * kTouch) return true;
  for (const auto& c : b.c)
    if (nearest(a, c, at) <= kTouch * kTouch) return true;
  return false;
}

// One face laid on its plane: what of it is asked when two are held against each other.
struct Laid {
  Tri2 tri;
  std::array<double, 2> lo, hi;  // its box, kTouch wider all round
  uint32_t t;                    // the scene's triangle
};

Laid laid_on(const bake::Scene& scene, uint32_t t, const Sheet& sheet) {
  Laid l{on_sheet(scene, t, sheet, 1), {}, {}, t};
  const auto& [a, b, c] = l.tri.c;
  for (size_t k = 0; k < 2; k++) {
    l.lo[k] = std::min({a[k], b[k], c[k]}) - kTouch;
    l.hi[k] = std::max({a[k], b[k], c[k]}) + kTouch;
  }
  return l;
}

// The faces of one plane by squares of it, about one face a square: who may touch whom.
struct Squares {
  std::array<double, 2> lo{0, 0};
  double side = 1;
  std::array<size_t, 2> count{1, 1};
  std::vector<std::vector<uint32_t>> in;  // each square's faces, by their place in the list

  explicit Squares(const std::vector<Laid>& faces) {
    std::array<double, 2> hi = faces.front().hi;
    lo = faces.front().lo;
    for (const Laid& f : faces) {
      for (size_t k = 0; k < 2; k++) {
        lo[k] = std::min(lo[k], f.lo[k]);
        hi[k] = std::max(hi[k], f.hi[k]);
      }
    }
    const double area = (hi[0] - lo[0]) * (hi[1] - lo[1]);
    side = std::max(std::sqrt(area / static_cast<double>(faces.size())), 4 * kTouch);
    for (size_t k = 0; k < 2; k++) count[k] = static_cast<size_t>((hi[k] - lo[k]) / side) + 1;
    in.resize(count[0] * count[1]);
    for (uint32_t i = 0; i < faces.size(); i++)
      under(faces[i], [&](std::vector<uint32_t>& square) { square.push_back(i); });
  }

  // Every square the face's box reaches into.
  template <class Each>
  void under(const Laid& f, const Each& each) {
    const auto at = [&](double p, size_t k) { return static_cast<size_t>((p - lo[k]) / side); };
    for (size_t y = at(f.lo[1], 1); y <= at(f.hi[1], 1); y++)
      for (size_t x = at(f.lo[0], 0); x <= at(f.hi[0], 0); x++) each(in[y * count[0] + x]);
  }
};

// The faces of one plane in the parts that hang together, walked neighbour by neighbour. Hands
// `each` every face with its part's number, 0 the first face's.
template <class Each>
void walk_parts(const std::vector<Laid>& faces, const std::atomic<bool>* stop, const Each& each) {
  Squares squares(faces);
  std::vector<bool> known(faces.size(), false);
  std::vector<uint32_t> edge;  // faces of this part whose neighbours are still to be asked for
  uint32_t part = 0;
  for (uint32_t first = 0; first < faces.size(); first++) {
    if (known[first]) continue;
    known[first] = true;
    edge.assign(1, first);
    while (!edge.empty() && !told(stop)) {
      const Laid& from = faces[edge.back()];
      edge.pop_back();
      each(from.t, part);
      squares.under(from, [&](std::vector<uint32_t>& square) {
        std::erase_if(square, [&](uint32_t i) {
          if (!known[i] && touches(from.tri, faces[i].tri)) {
            known[i] = true;
            edge.push_back(i);
          }
          return known[i];
        });
      });
    }
    part++;
  }
}

// Faces of one plane that nothing joins get a sheet each, the first face's part the plane's own.
// They lie in different rooms as often as not (a stair's riser over a wall of the cellar below),
// and on one sheet a tile across the gap would name the lamps, and take the mood, of both.
void part_sheets(const bake::Scene& scene, const std::atomic<bool>* stop, Field& field) {
  std::vector<std::vector<Laid>> planes(field.sheets.size());
  for (uint32_t t = 0; t < field.tri_sheet.size(); t++)
    if (const uint32_t s = field.tri_sheet[t]; s != kNone)
      planes[s].push_back(laid_on(scene, t, field.sheets[s]));
  for (size_t s = 0; s < planes.size() && !told(stop); s++) {
    if (planes[s].size() < 2) continue;
    const Sheet plane = field.sheets[s];
    const auto more = static_cast<uint32_t>(field.sheets.size());  // the second part's sheet
    walk_parts(planes[s], stop, [&](uint32_t t, uint32_t part) {
      if (part == 0) return;
      field.tri_sheet[t] = more + part - 1;
      field.sheets.resize(more + part, plane);
    });
  }
}

}  // namespace

void build_lattice(const bake::Scene& scene, const Spec& spec, Field& field, Lattice& lattice) {
  const auto tris = static_cast<uint32_t>(scene.triangles());
  field.tri_sheet.assign(tris, kNone);
  field.sheets.clear();
  // The largest first: its plane is the truest, and its thin neighbours join it.
  std::vector<std::pair<double, uint32_t>> order;
  for (uint32_t t = 0; t < tris; t++) {
    if (scene.materials[scene.tri_material[t]].sky) continue;
    if (const Face f = face_of(scene, t); f.ok) order.emplace_back(-f.area, t);
  }
  std::sort(order.begin(), order.end());
  Planes planes;
  Edges edges;
  for (const auto& [less, t] : order) {
    if (told(spec.stop)) return;
    const Face f = face_of(scene, t);
    const PlaneKey key(f);
    uint32_t sheet = key.known(planes);
    if (sheet == kNone) sheet = joined(scene, t, f, edges, field.sheets);
    if (sheet == kNone) {
      sheet = static_cast<uint32_t>(field.sheets.size());
      planes.emplace(key.at, sheet);
      Sheet sh{};
      for (int k = 0; k < 3; k++) sh.n[k] = f.n[k];
      sh.d = f.d;
      axes_of(f.n, sh.u, sh.v);
      field.sheets.push_back(sh);
    }
    field.tri_sheet[t] = sheet;
    for (size_t e = 0; e < 3; e++) edges.try_emplace(edge_of(scene, t, e), sheet);
  }
  part_sheets(scene, spec.stop, field);
  double spacing = spec.spacing;
  while (!told(spec.stop) && !lay(scene, spacing, spec.max_tiles, field)) spacing *= 1.25;
  if (told(spec.stop)) return;

  // The triangles near each tile, by counting then filling.
  const double inv = 1 / spacing;
  lattice.tri_first.assign(field.tiles.size() + 1, 0);
  auto walk = [&](auto&& each) {
    for (uint32_t t = 0; t < tris && !told(spec.stop); t++) {
      const uint32_t s = field.tri_sheet[t];
      if (s == kNone) continue;
      const Sheet& sh = field.sheets[s];
      const Tri2 tri = on_sheet(scene, t, sh, inv);
      const Span a = span_of(tri, kReach);
      const int32_t x1 = sh.tx + static_cast<int32_t>(sh.w),
                    y1 = sh.ty + static_cast<int32_t>(sh.h);
      for (int32_t y = std::max(a.lo[1], sh.ty); y <= a.hi[1] && y < y1; y++) {
        for (int32_t x = std::max(a.lo[0], sh.tx); x <= a.hi[0] && x < x1; x++) {
          const uint32_t tile = field.table[sh.first + static_cast<uint32_t>(y - sh.ty) * sh.w +
                                            static_cast<uint32_t>(x - sh.tx)];
          if (tile != kNone && near_square(tri, x * kCells, y * kCells, kCells, kReach))
            each(tile, t);
        }
      }
    }
  };
  walk([&](uint32_t tile, uint32_t) { lattice.tri_first[tile + 1]++; });
  for (size_t i = 1; i < lattice.tri_first.size(); i++)
    lattice.tri_first[i] += lattice.tri_first[i - 1];
  lattice.tris.resize(lattice.tri_first.back());
  std::vector<uint32_t> at(lattice.tri_first.begin(), lattice.tri_first.end() - 1);
  walk([&](uint32_t tile, uint32_t t) { lattice.tris[at[tile]++] = t; });
}

namespace {

// A point on the very rim of the faces steps kInset inside: a wall that stands there, at a line of
// the lattice, would have it on its own plane, and half the rays from it start behind the wall.
void off_the_rim(const std::vector<Tri2>& faces, double at[2]) {
  const auto covered = [&](double x, double y) {
    const double q[2] = {x, y};
    double near[2];
    return std::any_of(faces.begin(), faces.end(),
                       [&](const Tri2& t) { return nearest(t, q, near) <= kRim * kRim; });
  };
  int away[2] = {0, 0};
  for (int y = -1; y <= 1; y++) {
    for (int x = -1; x <= 1; x++) {
      if ((x == 0 && y == 0) || covered(at[0] + x * kInset, at[1] + y * kInset)) continue;
      away[0] -= x;
      away[1] -= y;
    }
  }
  const auto step = [](int d) { return d > 0 ? kInset : d < 0 ? -kInset : 0.0; };
  const double to[2] = {at[0] + step(away[0]), at[1] + step(away[1])};
  if (!covered(to[0], to[1])) return;
  at[0] = to[0];
  at[1] = to[1];
}

}  // namespace

void tile_points(const bake::Scene& scene, const Field& field, const Lattice& lattice,
                 uint32_t tile, TilePoints& out) {
  const Tile& ti = field.tiles[tile];
  const Sheet& sh = field.sheets[ti.sheet];
  const uint32_t first = lattice.tri_first[tile], last = lattice.tri_first[tile + 1];
  std::vector<Tri2> flat(last - first);
  for (uint32_t i = first; i < last; i++)
    flat[i - first] = on_sheet(scene, lattice.tris[i], sh, 1 / field.spacing);
  out.count = 0;
  for (int j = 0; j < kPoints; j++) {
    for (int i = 0; i < kPoints; i++) {
      const double q[2] = {static_cast<double>(ti.x * kCells + i),
                           static_cast<double>(ti.y * kCells + j)};
      double best = 1e300, at[2] = {q[0], q[1]};
      uint32_t which = 0;
      for (uint32_t k = 0; k < flat.size() && best > 0; k++) {
        double near[2] = {q[0], q[1]};
        const double d2 = nearest(flat[k], q, near);
        if (d2 < best) {
          best = d2;
          at[0] = near[0];
          at[1] = near[1];
          which = k;
        }
      }
      if (best > 0) {
        const Tri2& t = flat[which];
        const double cx = (t.c[0][0] + t.c[1][0] + t.c[2][0]) / 3 - at[0];
        const double cy = (t.c[0][1] + t.c[1][1] + t.c[2][1]) / 3 - at[1];
        const double len = std::sqrt(cx * cx + cy * cy), step = std::min(kInset, len / 2);
        if (len > 0) {
          at[0] += cx / len * step;
          at[1] += cy / len * step;
        }
      } else {
        off_the_rim(flat, at);
      }
      const int o = j * kPoints + i;
      out.used[o] = best <= kReach * kReach;
      out.count += out.used[o] ? 1 : 0;
      out.moved[o] = at[0] != q[0] || at[1] != q[1];
      out.away[o] = static_cast<float>(std::sqrt(best));
      out.tri[o] = lattice.tris[first + which];
      for (int k = 0; k < 3; k++) {
        out.p[o][k] = static_cast<float>((sh.u[k] * at[0] + sh.v[k] * at[1]) * field.spacing +
                                         sh.n[k] * sh.d);
      }
    }
  }
}

uint32_t tile_under(const Field& field, uint32_t sheet, const double p[3], double at[2]) {
  // The shader's own way (relight_surface): past a face's rim, the tile beside is asked.
  const Sheet& sh = field.sheets[sheet];
  const double s = dot3(p, sh.u) / field.spacing, t = dot3(p, sh.v) / field.spacing;
  const double fx = std::floor(s / kCells), fy = std::floor(t / kCells);
  const double inx = s / kCells - fx, iny = t / kCells - fy;
  const int32_t to[2] = {inx > 0.5 ? 1 : -1, iny > 0.5 ? 1 : -1};
  const bool across = std::fabs(inx - 0.5) > std::fabs(iny - 0.5);
  const int32_t steps[4][2] = {{0, 0},
                               {across ? to[0] : 0, across ? 0 : to[1]},
                               {across ? 0 : to[0], across ? to[1] : 0},
                               {to[0], to[1]}};
  for (const auto& step : steps) {
    const int32_t x = static_cast<int32_t>(fx) - sh.tx + step[0],
                  y = static_cast<int32_t>(fy) - sh.ty + step[1];
    if (x < 0 || y < 0 || x >= static_cast<int32_t>(sh.w) || y >= static_cast<int32_t>(sh.h))
      continue;
    const uint32_t tile =
        field.table[sh.first + static_cast<uint32_t>(y) * sh.w + static_cast<uint32_t>(x)];
    if (tile == kNone) continue;
    at[0] = std::clamp(s - (x + sh.tx) * kCells, 0.0, static_cast<double>(kCells));
    at[1] = std::clamp(t - (y + sh.ty) * kCells, 0.0, static_cast<double>(kCells));
    return tile;
  }
  at[0] = at[1] = 0;
  return kNone;
}

std::vector<uint32_t> lent_table(const Field& field) {
  std::vector<uint32_t> table(field.table);
  std::vector<uint32_t> front;  // a sheet's places in the order the walk outward reaches them
  for (const Sheet& sh : field.sheets) {
    front.clear();
    for (uint32_t i = 0; i < sh.w * sh.h; i++)
      if (table[sh.first + i] != kNone) front.push_back(i);
    for (size_t k = 0; k < front.size(); k++) {
      const uint32_t i = front[k], x = i % sh.w, y = i / sh.w;
      const uint32_t lent = table[sh.first + i] | kLent;
      const auto lend = [&](bool inside, uint32_t to) {
        if (!inside || table[sh.first + to] != kNone) return;
        table[sh.first + to] = lent;
        front.push_back(to);
      };
      lend(x > 0, i - 1);
      lend(x + 1 < sh.w, i + 1);
      lend(y > 0, i - sh.w);
      lend(y + 1 < sh.h, i + sh.w);
    }
  }
  return table;
}

}  // namespace ge::relight
