// A classic map's liquids as ours (bsp_liquids.hpp).
//
// ge:summary A classic map's water, lava and slime tops made bodies of our water and liquids
// ge:keywords bsp brush liquids water lava slime body volume hull v2 add_bsp_liquids
// ge:keywords pool-site wind-exposure shelter still-pool eye_water_body pool_in_view mirror-pick
// ge:skill brush water render
#include "brush/app/bsp_liquids.hpp"
#include "brush/srgb.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_living.hpp"
#include "brush/light_probe.hpp"
#include "brush/survey.hpp"
#include "render/fog.hpp"
#include "water/liquids.hpp"

namespace ge::brush::app {

namespace {

constexpr double kPi = 3.14159265358979323846;

// The cell at an engine point (x, up, z in metres): survey.hpp's `cell_at`, which reads a 46
// map's liquids off the brushes that hold the point (its leaves hold none).
Cell cell_of(const Map& map, double x, double y, double z) {
  const float f[3] = {float(x / kUnitM), float(z / kUnitM), float(y / kUnitM)};
  return cell_at(map, f);
}

bool liquid(Cell c) { return c == Cell::water || c == Cell::slime || c == Cell::lava; }

// What a ray from (x, y, z) along the unit (dx, dy, dz) meets within `reach` m: the sky, a wall or
// neither, marched through the leaves a quarter metre a step (survey.hpp's `march`).
Cell ray_meets(const Map& map, double x, double y, double z, double dx, double dy, double dz,
               double reach, double step = 0.25) {
  const double from[3] = {x / kUnitM, z / kUnitM, y / kUnitM};
  const double dir[3] = {dx, dz, dy};
  return march(map, from, dir, reach / kUnitM, step / kUnitM);
}

// Whether that ray reaches the sky before a wall.
bool reaches_sky(const Map& map, double x, double y, double z, double dx, double dy, double dz,
                 double reach) {
  return ray_meets(map, x, y, z, dx, dy, dz, reach) == Cell::sky;
}

// The room (m, a cell of `room`'s nx by nz over the pool) held under the lit see-through faces laid
// over a liquid within `reach`: a grate or a glass floor no brush of which is solid (46,
// Texture::clear). Unlit ones are light in the air (a beam, a flame) and hold nothing.
void under_grates(const Map& map, const LiquidPatch& p, double reach, int nx, int nz,
                  std::vector<double>& room) {
  const double dx = (p.box[2] - p.box[0]) / nx, dz = (p.box[3] - p.box[1]) / nz;
  for (const Surface& sf : map.surfaces) {
    if (sf.lightmap < 0 || sf.texture >= map.textures.size()) continue;
    const Texture& t = map.textures[sf.texture];
    if (!t.clear || t.sky || t.liquid != Liquid::none) continue;
    for (uint32_t i = sf.first; i + 2 < sf.first + sf.count; i += 3) {
      double x[3], y[3], z[3];
      for (uint32_t k = 0; k < 3; ++k) {
        const float* at = map.vertices[map.indices[i + k]].pos;
        x[k] = at[0] * kUnitM, y[k] = at[2] * kUnitM, z[k] = at[1] * kUnitM;
      }
      if (std::min({y[0], y[1], y[2]}) > p.level + reach || std::max({y[0], y[1], y[2]}) <= p.level)
        continue;
      const double area = (x[1] - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (z[1] - z[0]);
      if (std::fabs(area) < 1e-9) continue;  // upright: over nothing
      const auto cell = [](double at, double from, double wide, int most) {
        return std::clamp(int(std::floor((at - from) / wide)), 0, most - 1);
      };
      const int i0 = cell(std::min({x[0], x[1], x[2]}), p.box[0], dx, nx);
      const int i1 = cell(std::max({x[0], x[1], x[2]}), p.box[0], dx, nx);
      const int j0 = cell(std::min({z[0], z[1], z[2]}), p.box[1], dz, nz);
      const int j1 = cell(std::max({z[0], z[1], z[2]}), p.box[1], dz, nz);
      for (int b = j0; b <= j1; ++b) {
        for (int a = i0; a <= i1; ++a) {
          const double px = p.box[0] + (a + 0.5) * dx, pz = p.box[1] + (b + 0.5) * dz;
          const double u = ((px - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (pz - z[0])) / area;
          const double v = ((x[1] - x[0]) * (pz - z[0]) - (px - x[0]) * (z[1] - z[0])) / area;
          if (u < 0 || v < 0 || u + v > 1) continue;
          const double up = y[0] + u * (y[1] - y[0]) + v * (y[2] - y[0]) - p.level;
          double& here = room[size_t(b) * size_t(nx) + size_t(a)];
          if (up > 0 && up <= reach && here >= 0) here = std::min(here, up);
        }
      }
    }
  }
}

}  // namespace

render::LiquidCover air_cover(const Map& map, const LiquidPatch& p) {
  render::LiquidCover c;
  const double dx = p.box[2] - p.box[0], dz = p.box[3] - p.box[1];
  if (!(dx > 0) || !(dz > 0)) return c;
  const double cell = std::max(kCoverLeastM, std::max(dx, dz) / render::kLiquidCoverSide);
  c.nx = std::clamp(int(std::ceil(dx / cell)), 1, render::kLiquidCoverSide);
  c.nz = std::clamp(int(std::ceil(dz / cell)), 1, render::kLiquidCoverSide);
  c.open.assign(size_t(c.nx) * size_t(c.nz), 0);
  for (int j = 0; j < c.nz; ++j) {
    for (int i = 0; i < c.nx; ++i) {
      const double x = p.box[0] + (i + 0.5) / c.nx * dx;
      const double z = p.box[1] + (j + 0.5) / c.nz * dz;
      bool open = liquid(cell_of(map, x, p.level - 0.1, z));
      for (double up = 0.1; open && up <= kCoverLidM + 1e-9; up += 0.1)
        open = cell_of(map, x, p.level + up, z) != Cell::solid;
      c.open[size_t(j) * size_t(c.nx) + size_t(i)] = open ? 1 : 0;
    }
  }
  return c;
}

HazeCover haze_cover(const Map& map, const LiquidPatch& p, double top_m, double bleed_m) {
  HazeCover c;
  const double dx = p.box[2] - p.box[0], dz = p.box[3] - p.box[1];
  if (!(dx > 0) || !(dz > 0)) return c;
  const double cell = std::max(kCoverLeastM, std::max(dx, dz) / render::kFogCoverSide);
  c.nx = std::clamp(int(std::ceil(dx / cell)), 1, render::kFogCoverSide);
  c.nz = std::clamp(int(std::ceil(dz / cell)), 1, render::kFogCoverSide);
  // Each cell's room over the liquid (m): -1 no liquid at the top, kOpen nothing within reach.
  constexpr double kOpen = 1e30, kStepM = 0.05;
  const double reach = top_m + bleed_m;
  std::vector<double> room(size_t(c.nx) * size_t(c.nz), -1);
  for (int j = 0; j < c.nz; ++j) {
    for (int i = 0; i < c.nx; ++i) {
      const double x = p.box[0] + (i + 0.5) / c.nx * dx;
      const double z = p.box[1] + (j + 0.5) / c.nz * dz;
      if (!liquid(cell_of(map, x, p.level - 0.1, z))) continue;
      double up = kStepM;
      while (up <= reach + 1e-9 && cell_of(map, x, p.level + up, z) != Cell::solid) up += kStepM;
      room[size_t(j) * size_t(c.nx) + size_t(i)] = up <= reach + 1e-9 ? up - kStepM : kOpen;
    }
  }
  under_grates(map, p, reach, c.nx, c.nz, room);
  const int r = int(std::ceil(bleed_m / std::min(dx / c.nx, dz / c.nz)));
  c.cells.assign(room.size(), 0);
  for (int j = 0; j < c.nz; ++j) {
    for (int i = 0; i < c.nx; ++i) {
      if (room[size_t(j) * size_t(c.nx) + size_t(i)] < 0) continue;
      double least = kOpen;
      for (int b = std::max(0, j - r); b <= std::min(c.nz - 1, j + r); ++b) {
        for (int a = std::max(0, i - r); a <= std::min(c.nx - 1, i + r); ++a) {
          const double near = room[size_t(b) * size_t(c.nx) + size_t(a)];
          if (near >= 0) least = std::min(least, near);
        }
      }
      c.cells[size_t(j) * size_t(c.nx) + size_t(i)] =
          least >= kOpen ? render::kFogCoverWhole : render::fog_cover_cell(least - bleed_m);
    }
  }
  return c;
}

double open_sky_of(const Map& map, const LiquidPatch& p) {
  int seen = 0, open = 0;
  for (int i = 0; i < 8; ++i) {
    for (int j = 0; j < 8; ++j) {
      const double x = p.box[0] + (i + 0.5) / 8 * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / 8 * (p.box[3] - p.box[1]);
      const double y = p.level + 0.1;
      const Cell here = cell_of(map, x, y, z);
      if (here == Cell::solid) continue;  // the point is in a wall, not over the pool
      const Cell c = here == Cell::sky ? Cell::sky : ray_meets(map, x, y, z, 0, 1, 0, 299.5, 0.5);
      if (c == Cell::sky) ++open;
      if (c != Cell::empty) ++seen;
    }
  }
  return seen > 0 ? double(open) / seen : 1.0;
}

PoolSite pool_site(const Map& map, const LiquidPatch& p, double from) {
  PoolSite site;
  site.light[0] = -1;
  // THE DEPTH: down from the top through the map's liquid leaves, on a grid over the box.
  for (int i = 0; i < 6; ++i) {
    for (int j = 0; j < 6; ++j) {
      const double x = p.box[0] + (i + 0.5) / 6 * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / 6 * (p.box[3] - p.box[1]);
      int k = 0;  // tenths of a metre down from 5 cm under the top
      while (k < 640 && liquid(cell_of(map, x, p.level - 0.05 - 0.1 * k, z))) ++k;
      if (k > 0) site.depth = std::max(site.depth, 0.1 * k);
    }
  }
  // THE AIR UNDER IT: on a finer grid (a shaft a player drops through may be a few metres across),
  // down from the top to the liquid's end, and air there rather than a bed.
  for (int i = 0; i < 16 && !site.open_below; ++i) {
    for (int j = 0; j < 16 && !site.open_below; ++j) {
      const double x = p.box[0] + (i + 0.5) / 16 * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / 16 * (p.box[3] - p.box[1]);
      int k = 0;
      while (k < 640 && liquid(cell_of(map, x, p.level - 0.05 - 0.1 * k, z))) ++k;
      if (k == 0) continue;
      site.open_below = cell_of(map, x, p.level - 0.05 - 0.1 * k, z) == Cell::empty;
    }
  }
  // THE AIR: rays from points over the pool (3 x 3, at a hand and at a man's height over the
  // water), sixteen ways round at four heights and one straight up, out to 48 m.
  constexpr int kWays = 16;
  constexpr double kElevations[4] = {0, 0.35, 0.8, 1.2};  // rad: level, 20, 45 and 70 degrees
  double sky = 0, sky_weight = 0, up = 0, up_weight = 0;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      const double x = p.box[0] + (i + 0.5) / 3 * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / 3 * (p.box[3] - p.box[1]);
      for (const double h : {0.3, 1.5}) {
        const double y = p.level + h;
        if (cell_of(map, x, y, z) == Cell::solid) continue;  // in a wall over the pool
        for (int e = 0; e < 4; ++e) {
          const double ce = std::cos(kElevations[e]), se = std::sin(kElevations[e]);
          for (int w = 0; w < kWays; ++w) {
            const double b = 2 * kPi * w / kWays;  // the bearing the ray points to
            const bool open = reaches_sky(map, x, y, z, std::sin(b) * ce, se, std::cos(b) * ce, 48);
            if (e < 2) {
              // A low ray pointing the way the wind comes from: a window it blows in by.
              const double toward = std::max(0.0, std::cos(b - from));
              up += toward * toward * (open ? 1 : 0);
              up_weight += toward * toward;
            } else {
              sky += se * (open ? 1 : 0);
              sky_weight += se;
            }
          }
        }
        sky += kWays * (reaches_sky(map, x, y, z, 0, 1, 0, 48) ? 1 : 0);
        sky_weight += kWays;
      }
    }
  }
  site.sky = sky_weight > 0 ? sky / sky_weight : 0;
  site.upwind = up_weight > 0 ? up / up_weight : 0;
  // The wind in by the windows nearly whole, a courtyard's walls keeping most of what blows over
  // them off its floor.
  site.exposure = std::clamp(0.8 * site.upwind + 0.25 * site.sky * site.sky, 0.0, 1.0);
  return site;
}

double pool_sunlit(const Map& map, const LiquidPatch& p, const double sun[3]) {
  if (sun[1] <= 0.02) return 0;
  int seen = 0, lit = 0;
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 4; ++j) {
      const double x = p.box[0] + (i + 0.5) / 4 * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / 4 * (p.box[3] - p.box[1]);
      const double y = p.level + 0.05;
      if (cell_of(map, x, y, z) == Cell::solid) continue;  // in a wall over the pool
      ++seen;
      lit += reaches_sky(map, x, y, z, sun[0], sun[1], sun[2], 256) ? 1 : 0;
    }
  }
  return seen > 0 ? double(lit) / seen : 0.0;
}

void light_pools_by_sun(render::Water& water, const Map& map, LiquidWorld& lw,
                        const double sun[3]) {
  const double turned = lw.sun[0] * sun[0] + lw.sun[1] * sun[1] + lw.sun[2] * sun[2];
  if (turned > 0.99996) return;  // within half a degree of the last
  for (int k = 0; k < 3; ++k) lw.sun[k] = sun[k];
  int slot = 0;
  for (size_t i = 0; i < lw.kinds.size(); ++i) {
    if (lw.kinds[i] != kWater) continue;
    if (slot >= int(water.bodies.size())) break;
    render::set_water_sunlit(water, slot++, pool_sunlit(map, lw.patches[i], sun));
  }
}

LiquidRows rows_of(Family family) {
  LiquidRows rows;
  // Looked down on, through little of the haze that dims and warms a tall hall's lava, the whole
  // glow of the bare melt came out pink-white.
  rows.lava_emissivity *= lava_share(family);
  if (family == Family::v29 || family == Family::bsp2) return rows;
  if (family == Family::v38) {
    // A vat of pulp, a sewer and a coolant tank are all slime to these maps: each is the colour its
    // map paints it. The scum took the sky's light for its own and hid that colour.
    rows.slime_painted = true;
    rows.slime_grime.glow = 0.25;
    rows.slime_grime.scum = rows.slime_grime.debris = rows.slime_grime.film = 0;
  }
  if (family != Family::v46) return rows;
  // "nordic-clear" takes all the light in a few metres: a pool ten metres deep over a lit bed was
  // black, looked straight down on.
  rows.water_look = rows.opaque_water_look = "pool";
  // Clear as that is, a flooded floor's water a hand deep was not there to see.
  rows.murk_depth = 1;
  rows.murk = {.chlorophyll = 1, .sediment = 2, .sediment_slope = 3};
  rows.slime_grime = {.scum = 0,
                      .grime = 0.6,
                      .debris = 0,
                      .film = 0,
                      .bubbles = 3,
                      .glow = 1.6,
                      .light = {0.0, 0.9, 0.03},
                      .absorb = {2500, 45, 1500}};
  return rows;
}

double pool_width(const LiquidPatch& p) {
  return p.area / std::max(p.box[2] - p.box[0] + p.box[3] - p.box[1], 1e-6);
}

water::Rgb paint_of(const Scene& scene, const LiquidPatch& p) {
  const Map& map = scene.map;
  // The texture most of the pool's top is drawn with.
  std::vector<double> area(map.textures.size(), 0.0);
  int64_t corner = -1;  // a map vertex drawn with it
  double most = 0;
  for (const Surface& sf : map.surfaces) {
    if (sf.texture >= area.size() || sf.count == 0) continue;
    double here = 0;
    for (uint32_t i = 0; i + 2 < sf.count; i += 3) {
      const float* v[3];
      bool on = true;
      for (uint32_t k = 0; k < 3; ++k) {
        v[k] = map.vertices[map.indices[sf.first + i + k]].pos;
        const double x = v[k][0] * kUnitM, z = v[k][1] * kUnitM;
        on = on && std::fabs(v[k][2] * kUnitM - p.level) < 0.02 && x > p.box[0] - 0.02 &&
             x < p.box[2] + 0.02 && z > p.box[1] - 0.02 && z < p.box[3] + 0.02;
      }
      if (!on) break;
      here += std::fabs(double(v[1][0] - v[0][0]) * double(v[2][1] - v[0][1]) -
                        double(v[2][0] - v[0][0]) * double(v[1][1] - v[0][1]));
    }
    if (here <= 0) continue;
    area[sf.texture] += here;
    if (area[sf.texture] > most) most = area[sf.texture], corner = map.indices[sf.first];
  }
  // Its colour, each texel weighed by its own brightness: green veins on a black ground are a green
  // ooze to the eye, where their plain mean is a grey brown.
  double sum[3] = {0, 0, 0}, weight = 0;
  const Atlas& a = scene.textures;
  for (const DrawVertex& dv : scene.vertices) {
    if (int64_t(dv.source) != corner || a.levels.empty()) continue;
    const auto x0 = uint32_t(dv.rect[0]), y0 = uint32_t(dv.rect[1]);
    const auto x1 = std::min(x0 + uint32_t(dv.rect[2]), a.width);
    const auto y1 = std::min(y0 + uint32_t(dv.rect[3]), a.height);
    for (uint32_t y = y0; y < y1; ++y)
      for (uint32_t x = x0; x < x1; ++x) {
        const uint8_t* t = &a.levels[0][(size_t(y) * a.width + x) * 4];
        const double c[3] = {srgb_decode(t[0]), srgb_decode(t[1]), srgb_decode(t[2])};
        const double w = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
        for (int k = 0; k < 3; ++k) sum[k] += w * c[k];
        weight += w;
      }
    break;
  }
  const auto of = [&](int k) {
    return weight > 0 ? std::clamp(sum[k] / weight, 0.004, 0.9) : 0.05;
  };
  return {of(0), of(1), of(2)};
}

void share_pool_light(LiquidWorld& lw) {
  const size_t n = lw.patches.size();
  std::vector<size_t> pool(n);
  for (size_t i = 0; i < n; ++i) pool[i] = i;
  const auto touch = [&](const LiquidPatch& a, const LiquidPatch& b) {
    return a.kind == b.kind && std::fabs(a.level - b.level) < 0.02 && a.box[0] < b.box[2] + 0.02 &&
           b.box[0] < a.box[2] + 0.02 && a.box[1] < b.box[3] + 0.02 && b.box[1] < a.box[3] + 0.02;
  };
  for (size_t i = 0; i < n; ++i) {
    if (lw.kinds[i] == kWater) continue;
    for (size_t k = i + 1; k < n; ++k) {
      if (pool[i] == pool[k] || !touch(lw.patches[i], lw.patches[k])) continue;
      const size_t from = pool[k], to = pool[i];
      for (size_t& q : pool)
        if (q == from) q = to;
    }
  }
  for (size_t r = 0; r < n; ++r) {
    double open = 0, area = 0, light[3] = {0, 0, 0}, lit = 0;
    for (size_t i = 0; i < n; ++i) {
      if (pool[i] != r) continue;
      const double a = lw.patches[i].area;
      open += a * lw.open[i];
      area += a;
      if (lw.sites[i].light[0] < 0) continue;
      for (int k = 0; k < 3; ++k) light[k] += a * lw.sites[i].light[k];
      lit += a;
    }
    if (area <= 0) continue;
    for (size_t i = 0; i < n; ++i) {
      if (pool[i] != r) continue;
      lw.open[i] = open / area;
      for (int k = 0; k < 3 && lit > 0; ++k) lw.sites[i].light[k] = light[k] / lit;
    }
  }
}

// The silt hides the bed as much as `murk_depth` of it would.
std::optional<water::Constituents> thin_water(const std::string& look, double depth,
                                              const LiquidRows& rows) {
  const water::Constituents* clear = water::find_look(look);
  if (clear == nullptr || depth <= 0 || depth >= rows.murk_depth) return std::nullopt;
  const double k = rows.murk_depth / std::max(depth, 0.1) - 1;
  water::Constituents c = *clear;
  c.cdom += rows.murk.cdom * k;
  c.chlorophyll += rows.murk.chlorophyll * k;
  c.sediment += rows.murk.sediment * k;
  c.sediment_slope = rows.murk.sediment_slope;
  return c;
}

LiquidWorld liquid_world(const Scene& scene, const LiquidRows& rows, double wind, double from) {
  ge::wind::Field f;
  f.mean = wind;
  f.from = from;
  LiquidWorld out{water::World(f), {}, {}, {}, {}, {}, {0, 0, 0}, wind, from};
  water::World& world = out.world;
  const LightProbe probe = make_light_probe(scene.map);
  int waters = 0;
  for (const LiquidPatch& p : scene.liquids) {
    if (p.kind == kWater && waters >= kPoolBodies) continue;
    water::Stuff stuff = water::liquid(p.kind == kLava    ? rows.lava
                                       : p.kind == kSlime ? rows.slime
                                                          : rows.water);
    if (p.kind == kWater) stuff.look = p.alpha >= 1 ? rows.opaque_water_look : rows.water_look;
    PoolSite site = pool_site(scene.map, p, from);
    if (p.model > 0) {  // the map's own cells hold none of it: its model's height
      const Model& m = scene.map.models[size_t(p.model)];
      site.depth = double(m.maxs[2] - m.mins[2]) * kUnitM;
    }
    if (p.kind == kWater && rows.murk_depth > 0)
      stuff.water = thin_water(stuff.look, site.depth, rows);
    // The bed's light: the lightmaps under a grid of points just over the top.
    double sum[3] = {0, 0, 0};
    int lit = 0;
    for (int i = 0; i < 3; ++i) {
      for (int j = 0; j < 3; ++j) {
        const double x = p.box[0] + (i + 0.5) / 3 * (p.box[2] - p.box[0]);
        const double z = p.box[1] + (j + 0.5) / 3 * (p.box[3] - p.box[1]);
        const float at[3] = {float(x / kUnitM), float(z / kUnitM), float((p.level + 0.2) / kUnitM)};
        float rgb[3];
        if (!light_below(probe, scene.map, at, rgb, float((site.depth + 1) / kUnitM))) continue;
        for (int k = 0; k < 3; ++k) sum[k] += rgb[k];
        ++lit;
      }
    }
    if (lit > 0)
      for (int k = 0; k < 3; ++k) site.light[k] = sum[k] / lit;
    const double depth = std::max(site.depth, rows.least_depth);
    water::Hull h;
    h.planes = {{0, 1, 0, p.level},  {0, -1, 0, -(p.level - depth)},
                {1, 0, 0, p.box[2]}, {-1, 0, 0, -p.box[0]},
                {0, 0, 1, p.box[3]}, {0, 0, -1, -p.box[1]}};
    const water::Hull hulls[1] = {h};
    const int i = water::add_volume(world, hulls, stuff);
    water::Body& b = world.bodies[size_t(i)];
    b.level = p.level;
    for (int k = 0; k < 4; ++k) b.box[k] = p.box[k];
    water::lay_waves(world, i, std::max(p.box[2] - p.box[0], p.box[3] - p.box[1]),
                     wind * site.exposure, from);
    waters += p.kind == kWater;
    out.kinds.push_back(p.kind);
    out.open.push_back(open_sky_of(scene.map, p));
    if (rows.slime_painted && p.kind == kSlime) site.paint = paint_of(scene, p);
    out.sites.push_back(site);
    out.patches.push_back(p);
    // A pool that moves passes what stands round it at its own level alone: its air is open.
    out.covers.push_back(p.kind == kWater || p.model != 0 ? render::LiquidCover{}
                                                          : air_cover(scene.map, p));
  }
  share_pool_light(out);
  return out;
}

void relay_liquid_wind(gpu::Device& device, render::Water& water, LiquidWorld& lw, double wind,
                       double from) {
  lw.wind = wind;
  lw.from = from;
  lw.world.wind.mean = wind;
  lw.world.wind.from = from;
  int slot = 0;
  for (size_t i = 0; i < lw.world.bodies.size(); ++i) {
    if (lw.kinds[i] != kWater) continue;
    water::Body& b = lw.world.bodies[i];
    water::lay_waves(lw.world, int(i), std::max(b.box[2] - b.box[0], b.box[3] - b.box[1]),
                     wind * lw.sites[i].exposure, from);
    if (slot < int(water.bodies.size())) render::set_water_body(device, water, slot, b);
    ++slot;
  }
}

void relay_liquid_pace(gpu::Device& device, render::Water& water, const LiquidWorld& lw,
                       double pace) {
  int slot = 0;
  for (size_t i = 0; i < lw.world.bodies.size(); ++i) {
    if (lw.kinds[i] != kWater) continue;
    if (slot < int(water.bodies.size()))
      render::set_water_pace(device, water, slot, lw.world.bodies[i], pace);
    ++slot;
  }
}

void move_liquids(const BspDraw& draw, render::Liquids& liquids, LiquidWorld& lw,
                  const LiquidRows& rows) {
  size_t at = 0;
  for (size_t i = 0; i < lw.world.bodies.size() && i < lw.patches.size(); ++i) {
    // The slots in the order add_bsp_liquids made them.
    if (lw.kinds[i] == kWater ||
        !render::find_liquid_look(lw.kinds[i] == kLava ? rows.lava : rows.slime))
      continue;
    const size_t slot_at = at++;
    const LiquidPatch& p = lw.patches[i];
    if (p.model == 0 || slot_at >= liquids.bodies.size() ||
        size_t(p.model) >= draw.mover_rows.size())
      continue;
    const GpuMover& m = draw.mover_rows[size_t(p.model)];
    render::Liquids::Slot& slot = liquids.bodies[slot_at];
    slot.hidden = slot.hidden || m.range[2] != 0;
    water::Body& b = lw.world.bodies[i];
    const double level = p.level + double(m.offset[1]);
    slot.floor += level - b.level;
    b.level = level;
    slot.staged.info[0] = static_cast<float>(level);
    for (size_t k = 0; k < 4; ++k) {
      b.box[k] = p.box[k] + double(m.offset[(k & 1) * 2]);
      slot.staged.box[k] = static_cast<float>(b.box[k]);
    }
  }
}

namespace {

constexpr double kFlickerSeenM = 45;  // a pool's light farther off keeps its mean

// Each lava pool that has a slot in the pass that draws it: `each(slot, patch)`.
template <class Each>
void lava_slots(const LiquidWorld& lw, const LiquidRows& rows, Each each) {
  int32_t slot = 0;
  for (size_t i = 0; i < lw.world.bodies.size() && i < lw.patches.size(); ++i) {
    if (lw.kinds[i] == kWater ||
        !render::find_liquid_look(lw.kinds[i] == kLava ? rows.lava : rows.slime))
      continue;
    if (lw.kinds[i] == kLava) each(slot, lw.patches[i]);
    ++slot;
  }
}

}  // namespace

void level_lava_lamps(BspDraw& draw, const render::Liquids& liquids, const LiquidWorld& lw,
                      const LiquidRows& rows, const double eye[3]) {
  if (draw.lava_bodies.size() != draw.lava.size()) {
    // Each light over the pool it was made for (lava_lights: a grid over the box, 0.25 m up).
    draw.lava_bodies.assign(draw.lava.size(), -1);
    lava_slots(lw, rows, [&](int32_t slot, const LiquidPatch& p) {
      for (size_t k = 0; k < draw.lava.size(); ++k) {
        const PointLight& l = draw.lava[k];
        if (l.model == p.model && std::abs(l.pos[1] - p.level) < 0.5 && l.pos[0] >= p.box[0] &&
            l.pos[0] <= p.box[2] && l.pos[2] >= p.box[1] && l.pos[2] <= p.box[3])
          draw.lava_bodies[k] = slot;
      }
    });
  }
  draw.lava_levels.assign(draw.lava.size(), 1.0f);
  for (size_t k = 0; k < draw.lava.size(); ++k) {
    const int32_t body = draw.lava_bodies[k];
    if (body < 0 || size_t(body) >= liquids.bodies.size()) continue;
    const PointLight& l = draw.lava[k];
    double at[3] = {l.pos[0], l.pos[1], l.pos[2]};
    if (l.model > 0 && size_t(l.model) < draw.mover_rows.size())
      for (int c = 0; c < 3; ++c) at[c] += double(draw.mover_rows[size_t(l.model)].offset[c]);
    if (std::hypot(at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]) > kFlickerSeenM) continue;
    // The share of the pool it stands for (pool_lights: half its cell's area is its value).
    const double radius = std::max(1.5, std::sqrt(2 * l.value) * 0.6);
    draw.lava_levels[k] =
        static_cast<float>(render::lava_lamp_level(liquids, body, at[0], at[2], radius));
  }
}

void level_lava_glows(BspDraw& draw, const render::Liquids& liquids, const LiquidWorld& lw,
                      const LiquidRows& rows, const double eye[3]) {
  if (!draw.living || !draw.living->light) return;
  BspLiving& l = *draw.living;
  const std::vector<relight::Glow>& glows = l.light->field.glows;
  if (l.glow_bodies.size() != glows.size()) {
    // Each piece over the pool nearest its height; a piece's centre lies in its surface.
    constexpr double kOffM = 0.5;
    l.glow_bodies.assign(glows.size(), -1);
    std::vector<double> off(glows.size(), kOffM);
    lava_slots(lw, rows, [&](int32_t slot, const LiquidPatch& p) {
      for (size_t k = 0; k < glows.size(); ++k) {
        const float* at = glows[k].centre;
        const double up = std::abs(double{at[1]} - p.level);
        if (up >= off[k] || at[0] < p.box[0] || at[0] > p.box[2] || at[2] < p.box[1] ||
            at[2] > p.box[3])
          continue;
        off[k] = up;
        l.glow_bodies[k] = slot;
      }
    });
  }
  l.glows.assign(glows.size(), 1.0f);
  for (size_t k = 0; k < glows.size(); ++k) {
    const int32_t body = l.glow_bodies[k];
    const float* at = glows[k].centre;
    if (body < 0 || size_t(body) >= liquids.bodies.size() ||
        std::hypot(at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]) > kFlickerSeenM)
      continue;
    l.glows[k] = static_cast<float>(
        render::lava_lamp_level(liquids, body, at[0], at[2], relight::kGlowPiece / 2));
  }
}

void relay_liquid_amounts(render::Liquids& liquids, const LiquidRows& rows, double lava_bright,
                          double slime_fumes) {
  const render::LiquidLook* slime = render::find_liquid_look(rows.slime);
  for (render::Liquids::Slot& slot : liquids.bodies) {
    if (slot.staged.info[1] == 0) {
      slot.staged.lava2[0] = static_cast<float>(rows.lava_emissivity * std::max(lava_bright, 0.0));
    } else if (slime) {
      const double share = std::max(slime_fumes, 0.0);
      slot.staged.fume[1] =
          static_cast<float>(std::max(slime->fume.scale_m * rows.slime_fume_height * share, 0.05));
      slot.fume_density =
          share > 0 ? static_cast<float>(slime->fume.density * rows.slime_fume_density) : 0.0f;
    }
  }
}

void relay_own_light(render::Liquids& liquids, double was, double gain) {
  const auto k = static_cast<float>(gain / was);
  for (render::Liquids::Slot& slot : liquids.bodies)
    for (int c = 0; c < 3; ++c) slot.staged.glow[c] *= k;
}

void light_rooms(render::Water& water, render::Liquids& liquids, const LiquidWorld& lw,
                 const LiquidRows& rows, double minlight, double brightness) {
  const double m = minlight * brightness;
  const auto room_of = [&](size_t body) {
    const PoolSite& s = lw.sites[body];
    const double base =
        s.light[0] < 0
            ? rows.room
            : (0.2126 * s.light[0] + 0.7152 * s.light[1] + 0.0722 * s.light[2]) * brightness;
    return std::sqrt(base * base + m * m);
  };
  size_t w = 0, l = 0;
  for (size_t i = 0; i < lw.kinds.size(); ++i) {
    const bool wet = lw.kinds[i] == kWater;
    const auto room = static_cast<float>(room_of(i) * (wet ? rows.water_lit : 1.0));
    if (wet) {
      if (w >= water.bodies.size()) continue;
      render::Water::Slot& s = water.bodies[w++];
      s.draw.room = room;
      s.staged.emission[3] = room;
    } else if (l < liquids.bodies.size()) {
      liquids.bodies[l++].staged.flow[3] = room;
    }
  }
}

void add_bsp_liquids(gpu::Device& device, render::Water& water, render::Liquids& liquids,
                     const LiquidWorld& lw, const LiquidRows& rows) {
  const water::World& world = lw.world;
  for (size_t i = 0; i < world.bodies.size(); ++i) {
    const water::Body& b = world.bodies[i];
    if (lw.kinds[i] != kWater) {
      const render::LiquidLook* look =
          render::find_liquid_look(lw.kinds[i] == kLava ? rows.lava : rows.slime);
      if (!look) continue;
      render::LiquidLook here = *look;
      here.open_sky = lw.open[i];
      if (lw.kinds[i] == kSlime && rows.murky_slime) {
        render::SlimeLook& sl = here.slime;
        const LiquidRows::Grime& g = rows.slime_grime;
        const double k = 0.5 + g.murk;
        sl.absorb = {g.absorb.r * k, g.absorb.g * k, g.absorb.b * k};
        sl.scatter = {40 * k, 40 * k, 40 * k};
        water::Rgb light = g.light;
        if (rows.slime_painted) {
          // The absorption that gives the ooze the paint's own colour (Kubelka-Munk, as it is
          // drawn), and its light the same colour.
          const water::Rgb& c = lw.sites[i].paint;
          const auto take = [&](double a) { return 40 * k * (1 - a) * (1 - a) / (2 * a); };
          sl.absorb = {take(c.r), take(c.g), take(c.b)};
          // These maps' own light leaves a yard's walls dim under their dusk: the whole of our
          // sky's on the ooze between them paled it to straw.
          here.open_sky *= 0.05;
          // As strong as the plain slime's, whatever the paint's brightness, its hue deepened: the
          // sheen and the haze over it wash a pale hue out to grey.
          const double top = std::max({c.r, c.g, c.b}), most = std::max(g.light.r, g.light.g);
          const auto hue = [&](double a) { return most * (a / top) * (a / top); };
          light = {hue(c.r), hue(c.g), hue(c.b)};
        }
        sl.rough = 0.2 + 0.25 * g.grime;
        sl.scum = g.scum;
        sl.scum_albedo = {0.09, 0.085, 0.035};
        sl.bubbles = g.bubbles;
        sl.bubble_size = 0.05;
        sl.glow = {light.r * g.glow, light.g * g.glow, light.b * g.glow};
        sl.pulse = 0.2;
        sl.film = g.film;
        sl.grime = g.grime;
        sl.debris = g.debris;
        if (rows.slime_painted) {
          sl.scum_albedo = lw.sites[i].paint;  // the grime's too
          // A dull skin: a pool seen along its top was the grey of the room it mirrored.
          sl.rough = 0.9;
        }
      }
      if (lw.kinds[i] == kLava) {
        here.lava.core = rows.lava_core;
        here.lava.emissivity = rows.lava_emissivity;
        here.lava.ropes = rows.lava_ropes;
        here.lava.crust_rough = rows.lava_rough;
        if (pool_width(lw.patches[i]) < rows.lava_narrow) {
          here.lava.core = rows.narrow_core;
          here.lava.cover = 0;
        }
      }
      here.room = rows.room;
      const int at = render::add_liquid_body(
          device, liquids, b, here, world.wind.mean * lw.sites[i].exposure, world.wind.from + kPi,
          std::max(b.box[2] - b.box[0], b.box[3] - b.box[1]));
      if (i < lw.covers.size()) render::set_liquid_cover(liquids, at, lw.covers[i]);
    } else {
      render::WaterDraw draw;
      // The sky the surface mirrors where nothing else is reflected; the day lights the water
      // only through what of the dome is sky, and the walls' shade the map's own light keeps.
      draw.open_sky = lw.open[i];
      draw.daylight = lw.sites[i].sky;
      draw.sunlit = 0;  // none until light_pools_by_sun finds where the sun reaches
      draw.room = rows.room;
      draw.stir = rows.stir;
      draw.chop = rows.chop;
      draw.chop_shortest = rows.chop_shortest;
      draw.pace = kPoolPace;  // the game's own (Options::water_pace) by relay_liquid_pace
      draw.open_below = lw.sites[i].open_below;
      // The wind's gusts break the water into patches of ripples and calm as it reaches it.
      draw.gusts = lw.sites[i].exposure > 0 ? 1 : 0;
      render::add_water_body(device, water, b, draw);
    }
  }
}

int eye_water_body(const Map& map, const LiquidWorld& lw, const double eye[3]) {
  // Water's leaf only: an eye in lava or slime is under no water, however near a pool's level
  // stands over it (it was taken for one, and the water's view from below, Snell's window with the
  // world over it, was drawn in the lava and the slime).
  if (cell_of(map, eye[0], eye[1], eye[2]) != Cell::water) return -1;
  int best = -1, slot = 0;
  double best_d = 1e300;
  for (size_t i = 0; i < lw.world.bodies.size(); ++i) {
    if (lw.kinds[i] != kWater) continue;
    const water::Body& b = lw.world.bodies[i];
    if (slot >= kPoolBodies) break;
    if (b.level > eye[1]) {
      // How far the eye is outside the body's box in the plan, and how far under its level.
      const double dx = std::max({b.box[0] - eye[0], 0.0, eye[0] - b.box[2]});
      const double dz = std::max({b.box[1] - eye[2], 0.0, eye[2] - b.box[3]});
      const double d = dx * dx + dz * dz + 1e-3 * (b.level - eye[1]);
      if (d < best_d) {
        best_d = d;
        best = slot;
      }
    }
    ++slot;
  }
  return best;
}

namespace {

constexpr double kSwell = 0.5;  // m: the waves' most, and the leaves either side of the surface

}  // namespace

PoolSurface pool_surface(const Map& map, const float box[4], double level, double air) {
  PoolSurface out;
  std::copy_n(box, out.box.size(), out.box.begin());
  out.level = level;
  const double lo[3] = {(box[0] - kSwell) / kUnitM, (box[1] - kSwell) / kUnitM,
                        (level - kSwell) / kUnitM};
  const double hi[3] = {(box[2] + kSwell) / kUnitM, (box[3] + kSwell) / kUnitM,
                        (level + std::max(air, kSwell)) / kUnitM};
  for (const Leaf& leaf : map.leaves) {
    if (leaf.cluster < 0) continue;
    bool meets = true;
    for (int k = 0; k < 3; ++k) meets = meets && leaf.mins[k] <= hi[k] && leaf.maxs[k] >= lo[k];
    if (meets) out.clusters.push_back(leaf.cluster);
  }
  std::ranges::sort(out.clusters);
  const auto again = std::ranges::unique(out.clusters);
  out.clusters.erase(again.begin(), again.end());
  constexpr int kSide = PoolSurface::kSide;
  const double w = (box[2] - box[0]) / kSide, l = (box[3] - box[1]) / kSide;
  for (int j = 0; j < kSide; ++j)
    for (int i = 0; i < kSide; ++i) {
      const double x = box[0] + (i + 0.5) * w, z = box[1] + (j + 0.5) * l;
      const bool wet = liquid(cell_of(map, x, level - 0.1, z)) ||  // else past the pool's shore
                       liquid(cell_of(map, x, level + 0.1, z));
      out.wet[size_t(j) * kSide + size_t(i)] = wet ? 1 : 0;
    }
  return out;
}

bool pool_in_set(const Map& map, const PoolSurface& pool, const double eye[3]) {
  if (map.clusters == 0 || map.leaves.empty()) return true;
  const float from[3] = {float(eye[0] / kUnitM), float(eye[2] / kUnitM), float(eye[1] / kUnitM)};
  const int32_t cluster = map.leaves[leaf_at(map, from)].cluster;
  return cluster < 0 || std::ranges::any_of(pool.clusters, [&](int32_t at) {
           return cluster_sees(map, cluster, at);
         });
}

bool pool_may_show(const Map& map, const PoolSurface& pool, const float view_proj[16],
                   const double eye[3]) {
  const auto& box = pool.box;
  // Past one side of the view whole (its corners, a wave up and a wave down), it is not on screen.
  int past[5] = {0, 0, 0, 0, 0};
  for (int c = 0; c < 8; ++c) {
    const double p[3] = {(c & 1 ? box[2] + kSwell : box[0] - kSwell) - eye[0],
                         pool.level + (c & 2 ? kSwell : -kSwell) - eye[1],
                         (c & 4 ? box[3] + kSwell : box[1] - kSwell) - eye[2]};
    double clip[4];
    for (int k = 0; k < 4; ++k)
      clip[k] = view_proj[k] * p[0] + view_proj[4 + k] * p[1] + view_proj[8 + k] * p[2] +
                view_proj[12 + k];
    past[0] += clip[0] < -clip[3];
    past[1] += clip[0] > clip[3];
    past[2] += clip[1] < -clip[3];
    past[3] += clip[1] > clip[3];
    past[4] += clip[3] <= 0;
  }
  for (const int n : past)
    if (n == 8) return false;
  return pool_in_set(map, pool, eye);
}

double pool_in_view(const Map& map, const PoolSurface& pool, const float view_proj[16],
                    const double eye[3]) {
  constexpr int kSide = PoolSurface::kSide;
  const auto& box = pool.box;
  const double level = pool.level;
  const double w = (box[2] - box[0]) / kSide, l = (box[3] - box[1]) / kSide;
  const double part = w * l, dy = level - eye[1];
  // Just off the surface on the eye's side, so the sight line ends in what the eye is in.
  const double near = level + (dy < 0 ? 0.02 : -0.02);
  const double from[3] = {eye[0] / kUnitM, eye[2] / kUnitM, eye[1] / kUnitM};
  double seen = 0;
  for (int j = 0; j < kSide; ++j) {
    for (int i = 0; i < kSide; ++i) {
      if (pool.wet[size_t(j) * kSide + size_t(i)] == 0) continue;
      const double x = box[0] + (i + 0.5) * w, z = box[1] + (j + 0.5) * l;
      const double p[3] = {x - eye[0], dy, z - eye[2]};
      double clip[4];
      for (int k = 0; k < 4; ++k)
        clip[k] = view_proj[k] * p[0] + view_proj[4 + k] * p[1] + view_proj[8 + k] * p[2] +
                  view_proj[12 + k];
      if (clip[3] <= 0 || std::fabs(clip[0]) > clip[3] || std::fabs(clip[1]) > clip[3]) continue;
      const double to[3] = {x / kUnitM, z / kUnitM, near / kUnitM};
      if (!line_clear(map, from, to)) continue;
      // The part's solid angle, held finite for the one the eye stands right over.
      const double d2 = p[0] * p[0] + dy * dy + p[2] * p[2] + part;
      seen += part * std::fabs(dy) / (d2 * std::sqrt(d2));
    }
  }
  return seen;
}

}  // namespace ge::brush::app
