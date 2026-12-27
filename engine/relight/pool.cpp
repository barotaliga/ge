// A pool's points: the lamps each sees by shadow rays, the room over it by rays spread as a flat
// face takes them, and what they come to in a frame.
//
// ge:summary Defines build_pool (a liquid's points, lamps and room by rays) and light_pool
// ge:keywords relight build_pool light_pool pool-light shadow-ray cosine-hemisphere flicker flash
// ge:skill render water
// ge:test tests/relight_pool_test.cpp
#include "relight/pool.hpp"

#include <algorithm>
#include <cmath>

#include "relight/body.hpp"
#include "relight/crew.hpp"
#include "relight/lattice.hpp"
#include "relight/sky_seen.hpp"

namespace ge::relight {

namespace {

// A golden angle on: each ray of a round from the one before.
constexpr double kGoldenCos = -0.7373688780783197, kGoldenSin = 0.6754902942615238;
constexpr double kLift = 0.05;   // m: a point is asked for this far over the surface
constexpr double kInset = 0.06;  // m: and this far in from the box's edge, which a wall stands on
constexpr size_t kNear = 24;     // lamps a point asks about at most

struct Asked {
  const Field& field;
  const bake::Scene& scene;
  const bake::Bvh& tree;
  const PoolSpec& spec;
  std::vector<bake::Light> lamps;
};

double most(const double c[3]) { return std::max(c[0], std::max(c[1], c[2])); }

bool sees(const bake::Scene& scene, const bake::Bvh& tree, const double p[3],
          const bake::Light& l) {
  bake::Ray ray;
  const bool sun = l.kind == bake::LightKind::sun;
  for (int k = 0; k < 3; k++) {
    ray.o[k] = static_cast<float>(p[k]);
    ray.d[k] = static_cast<float>(sun ? -l.dir[k] : l.pos[k] - p[k]);
  }
  ray.t_min = 0;
  ray.t_max = sun ? 1e6f : 0.98f;
  const bake::Hit hit = bake::closest_hit(tree, ray);
  return !hit.hit() || scene.materials[scene.tri_material[hit.tri]].sky;
}

// The irradiance a unit of `l`'s colour puts on a level face at `p`, nothing in the way.
double on_level(const bake::Light& l, const double p[3]) {
  if (l.kind == bake::LightKind::sun) return std::max(-l.dir[1], 0.0);
  double to[3], d2 = 0;
  for (int k = 0; k < 3; k++) {
    to[k] = l.pos[k] - p[k];
    d2 += to[k] * to[k];
  }
  const double dist = std::sqrt(d2);
  if (l.reach > 0 && dist >= l.reach) return 0;
  double e = lamp_fall(l, dist) * std::max(lamp_turn(l, to[1], dist), 0.0);
  if (l.kind == bake::LightKind::spot && e > 0) {
    const double c =
        -(to[0] * l.dir[0] + to[1] * l.dir[1] + to[2] * l.dir[2]) / std::max(dist, 1e-6);
    const double in = std::clamp((c - l.cone_cos[1]) / (l.cone_cos[0] - l.cone_cos[1]), 0.0, 1.0);
    e *= in * in * (3 - 2 * in);
  }
  return e;
}

// Whether `p` is in the open: what lies over it is met from the front, or is the sky.
bool in_the_open(const Asked& a, const double p[3]) {
  static constexpr double kWays[5][3] = {
      {0, 1, 0}, {.6, .8, 0}, {-.6, .8, 0}, {0, .8, .6}, {0, .8, -.6}};
  int met = 0, behind = 0;
  for (const auto& d : kWays) {
    bake::Ray ray;
    for (int k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(p[k]);
      ray.d[k] = static_cast<float>(d[k]);
    }
    const bake::Hit hit = bake::closest_hit(a.tree, ray);
    if (!hit.hit()) continue;
    met++;
    const uint32_t sheet = a.field.tri_sheet[hit.tri];
    if (sheet == kNone) continue;  // the sky, or another liquid: met from either side
    const double* n = a.field.sheets[sheet].n;
    if (d[0] * n[0] + d[1] * n[1] + d[2] * n[2] > 0) behind++;
  }
  return met > 0 && behind * 2 < met;
}

void find_lamps(const Asked& a, const double p[3], const double wide[2], PoolPoint& out,
                double extra[3]) {
  struct Near {
    uint16_t lamp;
    double share, worth;
  };
  std::array<Near, kNear> near{};
  size_t count = 0;
  for (size_t i = 0; i < a.lamps.size(); i++) {
    if (!a.spec.day && a.lamps[i].kind == bake::LightKind::sun) continue;
    const double share = on_level(a.lamps[i], p), worth = share * most(a.lamps[i].colour);
    if (worth < a.spec.faint) continue;
    size_t at = count < near.size() ? count++ : near.size();
    if (at == near.size()) {
      if (near[at - 1].worth >= worth) continue;
      at--;
    }
    for (; at > 0 && near[at - 1].worth < worth; at--) near[at] = near[at - 1];
    near[at] = {static_cast<uint16_t>(i), share, worth};
  }
  const int points = std::max(a.spec.lamp_points, 1);
  // The places round it that are in the open with it: no wall stands between.
  std::vector<std::array<double, 3>> from;
  for (int s = 0; s < points; s++) {
    const double u = 0.5 + 0.7548776662466927 * (s + 1), v = 0.5 + 0.5698402909980532 * (s + 1);
    const std::array<double, 3> q = {p[0] + (u - std::floor(u) - 0.5) * wide[0], p[1],
                                     p[2] + (v - std::floor(v) - 0.5) * wide[1]};
    bake::Ray ray;
    for (size_t k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(p[k]);
      ray.d[k] = static_cast<float>(q[k] - p[k]);
    }
    ray.t_min = 0;
    ray.t_max = 1;
    if (points > 1 && !bake::occluded(a.tree, ray)) from.push_back(q);
  }
  if (from.empty()) from.push_back({p[0], p[1], p[2]});
  for (size_t i = 0; i < count; i++) {
    int open = 0;
    for (const auto& q : from)
      open += sees(a.scene, a.tree, q.data(), a.lamps[near[i].lamp]) ? 1 : 0;
    const double seen = double(open) / static_cast<double>(from.size());
    near[i].share *= seen;
    near[i].worth *= seen;
  }
  std::stable_sort(near.begin(), near.begin() + static_cast<std::ptrdiff_t>(count),
                   [](const Near& x, const Near& y) { return x.worth > y.worth; });
  double full = 0;
  for (size_t i = 0; i < count && near[i].worth > 0; i++) {
    if (i < size_t{kPoolLamps}) {
      out.lamp[i] = near[i].lamp;
      out.share[i] = static_cast<float>(near[i].share);
      full += near[i].worth;
    } else {
      for (int k = 0; k < 3; k++) extra[k] += a.lamps[near[i].lamp].colour[k] * near[i].share;
    }
  }
  out.full = static_cast<float>(full);
}

// What the walls and the sky over `p` put on a level face: rays spread by their share of it. `sky`
// (null: no dome) gets how much of it hangs on each of the sky's pieces.
void find_room(const Asked& a, const double p[3], double room[3], PoolLight::Pieces* sky) {
  const int rays = std::max(a.spec.rays, 8);
  double c = 1, s = 0;
  for (int r = 0; r < rays; r++) {
    const double ring2 = (r + 0.5) / rays, ring = std::sqrt(ring2);
    const double way[3] = {ring * c, std::sqrt(1 - ring2), ring * s};
    const double turned = c * kGoldenCos - s * kGoldenSin;
    s = s * kGoldenCos + c * kGoldenSin;
    c = turned;
    bake::Ray ray;
    for (int k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(p[k]);
      ray.d[k] = static_cast<float>(way[k]);
    }
    ray.t_min = 0;
    const bake::Hit hit = bake::closest_hit(a.tree, ray);
    if (!hit.hit()) continue;
    const bake::Material& m = a.scene.materials[a.scene.tri_material[hit.tri]];
    float shown[3] = {0, 0, 0};
    if (m.sky && !a.spec.day) continue;
    if (m.sky && a.field.dome) {
      const auto piece = static_cast<size_t>(bake::dome_piece(way));
      std::copy_n(a.field.dome->light[piece].data(), 3, shown);
      if (sky != nullptr)
        for (float& part : (*sky)[piece]) part += 1.0f / static_cast<float>(rays);
    } else if (m.sky) {
      for (size_t k = 0; k < 3; k++)
        shown[k] = a.field.learnt.lamps.empty() ? a.scene.sky[k]
                                                : static_cast<float>(a.field.learnt.sky[k]);
    } else if (a.field.tri_sheet[hit.tri] != kNone) {
      double at[3], on[2];
      for (int k = 0; k < 3; k++) at[k] = p[k] + way[k] * double{hit.t};
      const uint32_t t = tile_under(a.field, a.field.tri_sheet[hit.tri], at, on);
      if (t != kNone) given_back(a.field, a.scene, t, {}, shown);
      if (t != kNone && sky != nullptr) {
        const Tile& tile = a.field.tiles[t];
        sky_seen(a.field, t, [&](size_t piece, double share) {
          for (size_t k = 0; k < 3; k++)
            (*sky)[piece][k] += static_cast<float>(share * double{tile.albedo[k]} / rays);
        });
      }
    }
    for (int k = 0; k < 3; k++) room[k] += (double{shown[k]} + double{m.emit[k]}) / rays;
  }
}

void ask_point(const Asked& a, const double at[2], const double wide[2], uint16_t self,
               PoolPoint& out, PoolLight::Pieces* sky) {
  out.lamp.fill(kNoLamp);
  out.share.fill(0);
  out.of = kNoLamp;
  const double p[3] = {at[0], a.spec.level + kLift, at[1]};
  if ((a.spec.open && !a.spec.open(at[0], at[1])) || !in_the_open(a, p)) return;
  out.of = self;
  double room[3] = {0, 0, 0}, extra[3] = {0, 0, 0};
  find_lamps(a, p, wide, out, extra);
  find_room(a, p, room, sky);
  const double under[3] = {at[0], a.spec.level - kLift, at[1]};
  out.gain = static_cast<float>(gain_under(a.field, a.tree, under));
  for (size_t k = 0; k < 3; k++)
    out.room[k] = static_cast<float>(room[k] + extra[k] * double{out.gain});
}

// Where column `i` of row `j` stands among points `wide` a row.
size_t spot_of(int i, int j, int wide) {
  return static_cast<size_t>(j) * static_cast<size_t>(wide) + static_cast<size_t>(i);
}

double place(const double lo, const double hi, int i, int n) {
  return n > 1 ? lo + (hi - lo) * i / (n - 1) : 0.5 * (lo + hi);
}

// The points in rock take after the nearest open one; false: there is none.
bool lend(PoolLight& pool, const double step[2]) {
  std::vector<uint16_t> open;
  for (size_t i = 0; i < pool.points.size(); i++)
    if (pool.points[i].of != kNoLamp) open.push_back(static_cast<uint16_t>(i));
  if (open.empty()) return false;
  for (size_t i = 0; i < pool.points.size(); i++) {
    if (pool.points[i].of != kNoLamp) continue;
    double best = 1e300;
    for (const uint16_t o : open) {
      const int here = static_cast<int>(i);
      const double dx = (here % pool.nx - o % pool.nx) * step[0];
      const int rows = here / pool.nx - o / pool.nx;
      const double dz = rows * step[1];
      const double d2 = dx * dx + dz * dz;
      if (d2 >= best) continue;
      best = d2;
      pool.points[i].of = o;
    }
  }
  return true;
}

// The guests' light added: each seen or not from every other point, blended between them.
void add_guest(const PoolLight& pool, const bake::Light& l, const bake::Scene& scene,
               const bake::Bvh& tree, std::vector<float>& out) {
  const int cx = pool.nx / 2 + 1, cz = pool.nz / 2 + 1;
  std::array<float, size_t{kPoolPoints}> seen{};
  auto spot = [&](int i, int j, double p[3]) {
    const double in_x = std::min(kInset, 0.25 * (pool.box[2] - pool.box[0]));
    const double in_z = std::min(kInset, 0.25 * (pool.box[3] - pool.box[1]));
    p[0] = std::clamp(place(pool.box[0], pool.box[2], i, pool.nx), pool.box[0] + in_x,
                      pool.box[2] - in_x);
    p[1] = pool.level + kLift;
    p[2] = std::clamp(place(pool.box[1], pool.box[3], j, pool.nz), pool.box[1] + in_z,
                      pool.box[3] - in_z);
  };
  const double faint = 0.01 / std::max(most(l.colour), 1e-9);
  bool any = false;
  for (int j = 0; j < cz; j++) {
    for (int i = 0; i < cx; i++) {
      const PoolPoint& at =
          pool.points[spot_of(std::min(2 * i, pool.nx - 1), std::min(2 * j, pool.nz - 1), pool.nx)];
      double p[3];
      spot(at.of % pool.nx, at.of / pool.nx, p);
      if (on_level(l, p) < faint || !sees(scene, tree, p, l)) continue;
      seen[spot_of(i, j, cx)] = 1;
      any = true;
    }
  }
  if (!any) return;
  for (int j = 0; j < pool.nz; j++) {
    for (int i = 0; i < pool.nx; i++) {
      const size_t n = spot_of(i, j, pool.nx);
      const int a = i / 2, b = j / 2;
      const float x = (i & 1) != 0 ? 0.5f : 0.0f, z = (j & 1) != 0 ? 0.5f : 0.0f;
      auto s = [&](int u, int v) {
        return seen[spot_of(std::min(u, cx - 1), std::min(v, cz - 1), cx)];
      };
      const float share = (s(a, b) * (1 - x) + s(a + 1, b) * x) * (1 - z) +
                          (s(a, b + 1) * (1 - x) + s(a + 1, b + 1) * x) * z;
      if (share <= 0) continue;
      double p[3];
      spot(i, j, p);
      const double e = on_level(l, p) * double{share};
      for (size_t k = 0; k < 3; k++) out[n * 3 + k] += static_cast<float>(l.colour[k] * e);
    }
  }
}

}  // namespace

PoolLight build_pool(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                     const PoolSpec& spec) {
  PoolLight pool;
  const double size[2] = {spec.box[2] - spec.box[0], spec.box[3] - spec.box[1]};
  if (!(size[0] > 0 && size[1] > 0) || tree.nodes.empty() || field.tri_sheet.empty()) return pool;
  std::copy_n(spec.box, 4, pool.box);
  pool.level = spec.level;
  for (double cell = std::max(spec.cell, 0.05);; cell *= 1.05) {
    pool.nx = static_cast<int>(std::min(std::ceil(size[0] / cell), 1e4)) + 1;
    pool.nz = static_cast<int>(std::min(std::ceil(size[1] / cell), 1e4)) + 1;
    if (pool.nx * pool.nz <= kPoolPoints) break;
  }
  Asked a{field, scene, tree, spec, {}};
  for (size_t i = 0; i < scene.lights.size(); i++) {
    a.lamps.push_back(field_lamp(field, scene.lights, i));
    std::array<float, 3> c{};
    for (size_t k = 0; k < 3; k++) c[k] = static_cast<float>(a.lamps[i].colour[k]);
    pool.colour.push_back(c);
  }
  pool.points.resize(spot_of(0, pool.nz, pool.nx));
  if (field.dome) {
    pool.dome = *field.dome;
    pool.sky.resize(pool.points.size());  // zeroed
  }
  const double step[2] = {size[0] / (pool.nx - 1), size[1] / (pool.nz - 1)};
  const double in[2] = {std::min(kInset, 0.25 * size[0]), std::min(kInset, 0.25 * size[1])};
  crew(pool.points.size(), spec.workers == 0 ? crew_size() : spec.workers, spec.stop,
       [&](size_t from, size_t to) {
         for (size_t i = from; i < to && !told(spec.stop); i++) {
           const int x = static_cast<int>(i) % pool.nx, z = static_cast<int>(i) / pool.nx;
           const double at[2] = {std::clamp(place(spec.box[0], spec.box[2], x, pool.nx),
                                            spec.box[0] + in[0], spec.box[2] - in[0]),
                                 std::clamp(place(spec.box[1], spec.box[3], z, pool.nz),
                                            spec.box[1] + in[1], spec.box[3] - in[1])};
           ask_point(a, at, step, static_cast<uint16_t>(i), pool.points[i],
                     pool.sky.empty() ? nullptr : &pool.sky[i]);
         }
       });
  if (told(spec.stop) || !lend(pool, step)) return {};
  return pool;
}

void light_pool(const PoolLight& pool, std::span<const float> levels,
                std::span<const bake::Light> guests, const bake::Scene& scene,
                const bake::Bvh* tree, std::vector<float>& out, const bake::SkyDome* sky) {
  out.assign(pool.points.size() * 3, 0.0f);
  const bool turned = sky != nullptr && !pool.sky.empty() && sky->light != pool.dome.light;
  for (size_t i = 0; i < pool.points.size(); i++) {
    const PoolPoint& p = pool.points[i];
    if (p.of != i) continue;
    float now = 0;
    float* to = &out[i * 3];
    for (size_t s = 0; s < size_t{kPoolLamps} && p.lamp[s] != kNoLamp; s++) {
      const size_t who = p.lamp[s];
      const float e = p.share[s] * (who < levels.size() ? levels[who] : 1.0f);
      const std::array<float, 3>& c = pool.colour[who];
      for (size_t k = 0; k < 3; k++) to[k] += c[k] * e * p.gain;
      now += e * std::max(c[0], std::max(c[1], c[2]));
    }
    const float room = (now + 1e-6f) / (p.full + 1e-6f);
    std::array<float, 3> all = p.room;
    if (turned)
      for (size_t piece = 0; piece < sky->light.size(); piece++)
        for (size_t k = 0; k < 3; k++)
          all[k] += pool.sky[i][piece][k] * (sky->light[piece][k] - pool.dome.light[piece][k]);
    for (size_t k = 0; k < 3; k++) to[k] += std::max(all[k], 0.0f) * room;
  }
  for (size_t i = 0; i < pool.points.size(); i++) {
    const size_t of = pool.points[i].of;
    if (of != i) std::copy_n(&out[of * 3], 3, &out[i * 3]);
  }
  if (tree == nullptr || pool.empty()) return;
  for (const bake::Light& l : guests) add_guest(pool, l, scene, *tree, out);
}

}  // namespace ge::relight
