// The air's cells: the grid over the world's box, each cell moved out of the rock it may stand in,
// its lamps by shadow rays, its room and sky by a round of rays, and the cells in solid filled from
// their neighbours.
//
// ge:summary Defines build_air: the grid, each cell's lamps, room, sky and walls by rays
// ge:keywords relight build_air air-cell shadow-ray fibonacci-sphere dilate inside-solid
// ge:skill render
// ge:test tests/relight_air_test.cpp
#include "relight/air.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "relight/body.hpp"
#include "relight/crew.hpp"
#include "relight/lattice.hpp"
#include "relight/store.hpp"

namespace ge::relight {

namespace {

// A golden angle on: each ray of a round from the one before.
constexpr double kGoldenCos = -0.7373688780783197, kGoldenSin = 0.6754902942615238;
constexpr size_t kNear = 24;  // lamps a cell asks about at most

struct Way {
  double d[3];
};

std::vector<Way> round_of(int rays) {
  std::vector<Way> out;
  double c = 1, s = 0;
  for (int r = 0; r < rays; r++) {
    const double y = 1 - (2.0 * r + 1) / rays, ring = std::sqrt(1 - y * y);
    out.push_back({{ring * c, y, ring * s}});
    const double turned = c * kGoldenCos - s * kGoldenSin;
    s = s * kGoldenCos + c * kGoldenSin;
    c = turned;
  }
  return out;
}

struct Asked {
  const Field& field;
  const bake::Scene& scene;
  const bake::Bvh& tree;
  const AirSpec& spec;
  std::vector<bake::Light> lamps;
  std::vector<Way> ways;
  bool sky = false;  // the scene has faces of sky
};

bake::Hit look(const Asked& a, const double p[3], const double d[3], double most) {
  bake::Ray ray;
  for (int k = 0; k < 3; k++) {
    ray.o[k] = static_cast<float>(p[k]);
    ray.d[k] = static_cast<float>(d[k]);
  }
  ray.t_min = 0;
  ray.t_max = static_cast<float>(most);
  return bake::closest_hit(a.tree, ray);
}

bool is_sky(const Asked& a, const bake::Hit& hit) {
  return a.scene.materials[a.scene.tri_material[hit.tri]].sky;
}

// Whether a ray along `d` met the back of the face it hit: it set out from inside something.
bool from_behind(const Asked& a, const bake::Hit& hit, const double d[3]) {
  const uint32_t sheet = a.field.tri_sheet[hit.tri];
  if (sheet == kNone) return false;  // sky and liquids are met from either side
  const double* n = a.field.sheets[sheet].n;
  return d[0] * n[0] + d[1] * n[1] + d[2] * n[2] > 0;
}

// The walls' distances from `p` each of the six ways, and whether `p` is in the open.
bool walls_round(const Asked& a, const double p[3], double wall[6]) {
  int behind = 0, met = 0;
  for (size_t f = 0; f < 6; f++) {
    double d[3] = {0, 0, 0};
    d[f / 2] = (f & 1) != 0 ? 1 : -1;
    const bake::Hit hit = look(a, p, d, 1e6);
    wall[f] = hit.hit() ? double{hit.t} : 1e6;
    if (!hit.hit()) continue;
    met++;
    if (from_behind(a, hit, d)) behind++;
  }
  // Past the world's hull nothing is met, or its backs.
  return met > 0 && behind * 3 < met;
}

bool sees(const Asked& a, const double p[3], const bake::Light& l) {
  double d[3];
  const bool sun = l.kind == bake::LightKind::sun;
  for (int k = 0; k < 3; k++) d[k] = sun ? -l.dir[k] : l.pos[k] - p[k];
  if (!a.sky) {
    bake::Ray ray;
    for (int k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(p[k]);
      ray.d[k] = static_cast<float>(d[k]);
    }
    ray.t_min = 0;
    ray.t_max = sun ? 1e6f : 0.98f;
    return !bake::occluded(a.tree, ray);
  }
  const bake::Hit hit = look(a, p, d, sun ? 1e6 : 0.98);
  return !hit.hit() || is_sky(a, hit);
}

double most(const double c[3]) { return std::max(c[0], std::max(c[1], c[2])); }

int8_t signed_byte(double v) {
  return static_cast<int8_t>(std::lround(std::clamp(v, -1.0, 1.0) * 127));
}

uint8_t byte_of(double v) {
  return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255));
}

// A cell's worth of light, before it is packed: what adds up over rays and lamps.
struct Gathered {
  double room[3] = {0, 0, 0}, room_way[3] = {0, 0, 0}, room_all = 0;
  double sky = 0, sky_way[3] = {0, 0, 0};

  void add(const double light[3], const double way[3]) {
    const double worth = light[0] + light[1] + light[2];
    for (int k = 0; k < 3; k++) {
      room[k] += light[k];
      room_way[k] += worth * way[k];
    }
    room_all += worth;
  }
};

void look_round(const Asked& a, const double p[3], Gathered& g) {
  const double each = 1.0 / static_cast<double>(a.ways.size());
  for (const Way& way : a.ways) {
    const bake::Hit hit = look(a, p, way.d, 1e6);
    if (!hit.hit() || is_sky(a, hit)) {
      if (!hit.hit() && a.sky) continue;  // through a crack
      g.sky += each;
      for (int k = 0; k < 3; k++) g.sky_way[k] += each * way.d[k];
      continue;
    }
    float shown[3] = {0, 0, 0};
    if (a.field.tri_sheet[hit.tri] != kNone) {
      double at[3], on[2];
      for (int k = 0; k < 3; k++) at[k] = p[k] + way.d[k] * double{hit.t};
      const uint32_t t = tile_under(a.field, a.field.tri_sheet[hit.tri], at, on);
      if (t != kNone) given_back(a.field, a.scene, t, {}, shown);
    }
    const bake::Material& m = a.scene.materials[a.scene.tri_material[hit.tri]];
    double light[3];
    for (int k = 0; k < 3; k++) light[k] = (double{shown[k]} + double{m.emit[k]}) * each;
    g.add(light, way.d);
  }
}

// The lamps that matter at `p`, asked for from a few places in the cell; those past the six go in
// the room's light.
void find_lamps(const Asked& a, const double p[3], double side, const double wall[6], AirCell& cell,
                Gathered& g) {
  struct Near {
    uint16_t lamp;
    double worth;
    double seen;
  };
  std::array<Near, kNear> near{};
  size_t count = 0;
  for (size_t i = 0; i < a.lamps.size(); i++) {
    const bake::Light& l = a.lamps[i];
    double dist2 = 0;
    for (int k = 0; k < 3; k++) dist2 += (l.pos[k] - p[k]) * (l.pos[k] - p[k]);
    const bool sun = l.kind == bake::LightKind::sun;
    // The part of the cell nearest the lamp has most of its light.
    const double dist = std::max(std::sqrt(dist2) - 0.5 * side, 0.0);
    if (!sun && l.reach > 0 && dist >= l.reach) continue;
    const double worth = most(l.colour) * (sun ? 1.0 : lamp_fall(l, dist));
    if (worth < a.spec.faint) continue;
    size_t at = count < near.size() ? count++ : near.size();
    if (at == near.size()) {
      if (near[at - 1].worth >= worth) continue;
      at--;
    }
    for (; at > 0 && near[at - 1].worth < worth; at--) near[at] = near[at - 1];
    near[at] = {static_cast<uint16_t>(i), worth, 0};
  }
  const int points = std::max(a.spec.lamp_points, 1);
  for (size_t i = 0; i < count; i++) {
    int open = 0;
    for (int s = 0; s < points; s++) {
      // Spread by three irrational steps; never through a wall beside the cell's middle.
      double q[3];
      const double step[3] = {0.8191725133961645, 0.6710436067037893, 0.5497004779019703};
      for (size_t k = 0; k < 3; k++) {
        const double u = 0.5 + step[k] * (s + 1);
        const double off = ((u - std::floor(u)) - 0.5) * side;
        q[k] = p[k] + std::clamp(off, -0.9 * wall[2 * k], 0.9 * wall[2 * k + 1]);
      }
      if (sees(a, points == 1 ? p : q, a.lamps[near[i].lamp])) open++;
    }
    near[i].seen = double(open) / points;
  }
  std::stable_sort(
      near.begin(), near.begin() + static_cast<std::ptrdiff_t>(count),
      [](const Near& x, const Near& y) { return x.worth * x.seen > y.worth * y.seen; });
  size_t named = 0;
  for (size_t i = 0; i < count; i++) {
    if (near[i].seen <= 0) break;
    if (named < size_t{kAirLamps}) {
      cell.lamp[named] = near[i].lamp;
      cell.seen[named++] = std::max<uint8_t>(byte_of(near[i].seen), 1);
      continue;
    }
    const bake::Light& l = a.lamps[near[i].lamp];
    double way[3], len = 0;
    for (int k = 0; k < 3; k++) {
      way[k] = l.kind == bake::LightKind::sun ? -l.dir[k] : l.pos[k] - p[k];
      len += way[k] * way[k];
    }
    len = std::sqrt(std::max(len, 1e-9));
    // A lamp's irradiance over the whole round is a quarter of it in even light.
    const double e = 0.25 * near[i].seen * near[i].worth / std::max(most(l.colour), 1e-9);
    const double light[3] = {l.colour[0] * e, l.colour[1] * e, l.colour[2] * e};
    for (double& w : way) w /= len;
    g.add(light, way);
  }
}

void light_cell(const Asked& a, const double middle[3], double side, AirCell& cell) {
  cell = {};
  std::fill(std::begin(cell.lamp), std::end(cell.lamp), kNoLamp);
  // Its middle may stand in rock while most of it is open: the nearest of a few places that is
  // clear speaks for it.
  static constexpr double kTries[15][3] = {
      {0, 0, 0},         {0, .38, 0},       {0, -.38, 0},      {.38, 0, 0},
      {-.38, 0, 0},      {0, 0, .38},       {0, 0, -.38},      {.38, .38, .38},
      {-.38, .38, .38},  {.38, .38, -.38},  {-.38, .38, -.38}, {.38, -.38, .38},
      {-.38, -.38, .38}, {.38, -.38, -.38}, {-.38, -.38, -.38}};
  double p[3], wall[6];
  bool open = false;
  for (const auto& t : kTries) {
    for (int k = 0; k < 3; k++) p[k] = middle[k] + t[k] * side;
    open = walls_round(a, p, wall);
    if (open) break;
  }
  if (!open) return;
  cell.open = 255;
  Gathered g;
  look_round(a, p, g);
  find_lamps(a, p, side, wall, cell, g);
  for (size_t f = 0; f < 6; f++) {
    // From the cell's middle, whichever place spoke for it.
    const double off = (p[f / 2] - middle[f / 2]) * ((f & 1) != 0 ? 1 : -1);
    const double cells = std::max(wall[f] + off, 0.0) / side;
    cell.wall[f] = static_cast<uint8_t>(std::clamp(cells / double{kAirWallStep}, 0.0, 255.0));
  }
  const float room[3] = {static_cast<float>(g.room[0]), static_cast<float>(g.room[1]),
                         static_cast<float>(g.room[2])};
  cell.room = pack_light(room);
  cell.sky = byte_of(g.sky);
  for (size_t k = 0; k < 3; k++) {
    cell.room_way[k] = signed_byte(g.room_way[k] / std::max(g.room_all, 1e-9));
    cell.sky_way[k] = signed_byte(g.sky_way[k] / std::max(g.sky, 1e-9));
  }
}

constexpr double kFitting = 0.6;  // m: a lamp nearer than this to a face is fixed to it

// The lamp `l` in the fog: its own near limit, wider the farther it hangs from any face.
AirLamp air_lamp(const Asked& a, const bake::Light& l) {
  double near = std::max(l.core, l.radius);
  if (l.kind != bake::LightKind::sun) {
    double gap = 3;
    for (const Way& way : a.ways) {
      const bake::Hit hit = look(a, l.pos, way.d, gap);
      if (hit.hit() && !is_sky(a, hit)) gap = std::min(gap, double{hit.t});
    }
    near = std::max(near, 1.5 * (gap - kFitting));
  }
  return {static_cast<float>(near * near), static_cast<float>(1 / std::max(most(l.colour), 1e-9))};
}

// Each cell in solid takes after the first open one beside it.
void lend(AirField& air) {
  const std::vector<AirCell> were = air.cells;
  const auto row = static_cast<std::ptrdiff_t>(air.n[0]);
  const std::ptrdiff_t step[3] = {1, row, row * static_cast<std::ptrdiff_t>(air.n[1])};
  size_t i = 0;
  for (uint32_t z = 0; z < air.n[2]; z++) {
    for (uint32_t y = 0; y < air.n[1]; y++) {
      for (uint32_t x = 0; x < air.n[0]; x++, i++) {
        if (were[i].open != 0) continue;
        const uint32_t at[3] = {x, y, z};
        for (size_t f = 0; f < 6; f++) {
          const bool up = (f & 1) != 0;
          if (up ? at[f / 2] + 1 >= air.n[f / 2] : at[f / 2] == 0) continue;
          const AirCell& by = were[static_cast<size_t>(static_cast<std::ptrdiff_t>(i) +
                                                       (up ? 1 : -1) * step[f / 2])];
          if (by.open != 255) continue;
          air.cells[i] = by;
          air.cells[i].open = 1;
          break;
        }
      }
    }
  }
}

}  // namespace

AirField build_air(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                   const AirSpec& spec) {
  AirField air;
  if (scene.triangles() == 0 || tree.nodes.empty() || field.tri_sheet.empty()) return air;
  Asked a{field, scene, tree, spec, {}, round_of(std::max(spec.rays, 8)), false};
  for (size_t i = 0; i < scene.lights.size(); i++)
    a.lamps.push_back(field_lamp(field, scene.lights, i));
  a.sky = std::any_of(scene.materials.begin(), scene.materials.end(),
                      [](const bake::Material& m) { return m.sky; });
  double size[3];
  for (int k = 0; k < 3; k++) {
    air.lo[k] = double{tree.nodes[0].lo[k]};
    size[k] = double{tree.nodes[0].hi[k]} - air.lo[k];
  }
  air.cell = std::max(spec.cell, 0.1);
  for (;;) {
    uint64_t all = 1;
    for (int k = 0; k < 3; k++) {
      air.n[k] = static_cast<uint32_t>(std::max(std::ceil(size[k] / air.cell), 1.0));
      all *= air.n[k];
    }
    if (all <= std::max(spec.max_cells, 1u)) break;
    air.cell *= 1.1;
  }
  // The box's slack shared by both its sides.
  for (int k = 0; k < 3; k++) air.lo[k] -= 0.5 * (air.n[k] * air.cell - size[k]);
  air.cells.resize(size_t{air.n[0]} * air.n[1] * air.n[2]);
  crew(air.cells.size(), spec.workers == 0 ? crew_size() : spec.workers, spec.stop,
       [&](size_t from, size_t to) {
         for (size_t i = from; i < to && !told(spec.stop); i++) {
           const size_t at[3] = {i % air.n[0], i / air.n[0] % air.n[1], i / air.n[0] / air.n[1]};
           double middle[3];
           for (size_t k = 0; k < 3; k++)
             middle[k] = air.lo[k] + (static_cast<double>(at[k]) + 0.5) * air.cell;
           light_cell(a, middle, air.cell, air.cells[i]);
         }
       });
  if (told(spec.stop)) return {};
  lend(air);
  for (const bake::Light& l : a.lamps) air.lamps.push_back(air_lamp(a, l));
  return air;
}

}  // namespace ge::relight
