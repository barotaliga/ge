// Where the air over a pool stands (bsp_pool_air.hpp).
//
// ge:summary Definitions for a pool's air: its covers, the smoke's tops, the movers' lids
// ge:keywords bsp brush air_cover haze_cover air_tops mover_lids lid_air under_grates
// ge:skill brush water
// ge:test tests/brush_bsp_liquids_test.cpp
#include "brush/app/bsp_pool_air.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "render/fog.hpp"
#include "render/lava_air.hpp"

namespace ge::brush::app {

Cell cell_of(const Map& map, double x, double y, double z) {
  const float f[3] = {float(x / kUnitM), float(z / kUnitM), float(y / kUnitM)};
  return cell_at(map, f);
}

namespace {

constexpr double kOpen = 1e30;  // a room with nothing over it within reach
constexpr double kNone = -1;    // no liquid there

// A grid over the pool's box, its cells kCoverLeastM across or more, `most` of them a side at most.
std::pair<int, int> grid_over(const LiquidPatch& p, int most) {
  const double dx = p.box[2] - p.box[0], dz = p.box[3] - p.box[1];
  if (!(dx > 0) || !(dz > 0)) return {0, 0};
  const double cell = std::max(kCoverLeastM, std::max(dx, dz) / most);
  return {std::clamp(int(std::ceil(dx / cell)), 1, most),
          std::clamp(int(std::ceil(dz / cell)), 1, most)};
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

// Each cell's room over the liquid (m): kNone where the pool is not, kOpen with nothing solid
// within `reach`.
std::vector<double> rooms_over(const Map& map, const LiquidPatch& p, double reach, int nx, int nz) {
  constexpr double kOffM = 0.01;  // just over the top, out of the liquid's own faces
  std::vector<double> room(size_t(nx) * size_t(nz), kNone);
  for (int j = 0; j < nz; ++j) {
    for (int i = 0; i < nx; ++i) {
      const double x = p.box[0] + (i + 0.5) / nx * (p.box[2] - p.box[0]);
      const double z = p.box[1] + (j + 0.5) / nz * (p.box[3] - p.box[1]);
      if (p.model == 0 ? !liquid(cell_of(map, x, p.level - 0.1, z))
                       : cell_of(map, x, p.level + kOffM, z) == Cell::solid)
        continue;
      const double from[3] = {x / kUnitM, z / kUnitM, (p.level + kOffM) / kUnitM};
      const double to[3] = {from[0], from[1], (p.level + reach) / kUnitM};
      const double share = clear_share(map, from, to);
      room[size_t(j) * size_t(nx) + size_t(i)] =
          share < 1 ? kOffM + share * (reach - kOffM) : kOpen;
    }
  }
  under_grates(map, p, reach, nx, nz, room);
  return room;
}

// The least room of the pool's cells within `r` cells of (i, j).
double least_room(const std::vector<double>& room, int nx, int nz, int i, int j, int r) {
  double least = kOpen;
  for (int b = std::max(0, j - r); b <= std::min(nz - 1, j + r); ++b) {
    for (int a = std::max(0, i - r); a <= std::min(nx - 1, i + r); ++a) {
      const double near = room[size_t(b) * size_t(nx) + size_t(a)];
      if (near >= 0) least = std::min(least, near);
    }
  }
  return least;
}

}  // namespace

render::LiquidCover air_cover(const Map& map, const LiquidPatch& p) {
  render::LiquidCover c;
  std::tie(c.nx, c.nz) = grid_over(p, render::kLiquidCoverSide);
  const double dx = p.box[2] - p.box[0], dz = p.box[3] - p.box[1];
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
  std::tie(c.nx, c.nz) = grid_over(p, render::kFogCoverSide);
  if (c.nx == 0) return c;
  const std::vector<double> room = rooms_over(map, p, top_m + bleed_m, c.nx, c.nz);
  const int r = int(
      std::ceil(bleed_m / std::min((p.box[2] - p.box[0]) / c.nx, (p.box[3] - p.box[1]) / c.nz)));
  c.cells.assign(room.size(), 0);
  for (int j = 0; j < c.nz; ++j) {
    for (int i = 0; i < c.nx; ++i) {
      const size_t at = size_t(j) * size_t(c.nx) + size_t(i);
      if (room[at] < 0) continue;
      const double least = least_room(room, c.nx, c.nz, i, j, r);
      c.cells[at] =
          least >= kOpen ? render::kFogCoverWhole : render::fog_cover_cell(least - bleed_m);
    }
  }
  return c;
}

uint8_t air_top_cell(double top_m) {
  if (top_m >= render::kAirTop) return render::kAirOpen;
  return uint8_t(std::max(top_m, 0.0) / render::kAirTopStep + 1e-6);
}

AirTops air_tops(const Map& map, const LiquidPatch& p) {
  AirTops t;
  t.at = {p.box[0], p.level, p.box[1]};
  std::tie(t.nx, t.nz) = grid_over(p, render::kLiquidCoverSide);
  if (t.nx == 0) return t;
  const std::vector<double> room = rooms_over(map, p, render::kAirTop, t.nx, t.nz);
  t.cells.assign(room.size(), 0);
  for (int j = 0; j < t.nz; ++j) {
    for (int i = 0; i < t.nx; ++i) {
      const size_t at = size_t(j) * size_t(t.nx) + size_t(i);
      if (room[at] >= 0) t.cells[at] = air_top_cell(least_room(room, t.nx, t.nz, i, j, 1));
    }
  }
  return t;
}

bool tops_hold(const AirTops& t, const LiquidPatch& p) {
  constexpr double kMovedM = 0.1;
  return std::abs(t.at[0] - p.box[0]) < kMovedM && std::abs(t.at[1] - p.level) < kMovedM &&
         std::abs(t.at[2] - p.box[1]) < kMovedM;
}

void mover_lids(const Map& map, std::span<const Mover> movers, std::vector<LidBox>& out) {
  out.clear();
  for (const Mover& m : movers) {
    if (m.hidden || m.model == 0 || m.model >= map.models.size()) continue;
    const Model& model = map.models[m.model];
    double a[3], b[3];
    to_engine(model.mins, a);
    to_engine(model.maxs, b);
    // A turned model (a rotating door, a fan) by the box round its eight corners turned about the
    // map's origin, as it is drawn, then moved by its offset.
    const double qx = m.rotation[0], qy = m.rotation[1], qz = m.rotation[2], qw = m.rotation[3];
    LidBox lid{.lo = {}, .hi = {}, .model = m.model};
    for (int k = 0; k < 3; ++k) lid.lo[k] = 1e30, lid.hi[k] = -1e30;
    for (int c = 0; c < 8; ++c) {
      const double p[3] = {(c & 1) ? b[0] : a[0], (c & 2) ? b[1] : a[1], (c & 4) ? b[2] : a[2]};
      // p + 2w (q x p) + 2 q x (q x p)
      const double t[3] = {2 * (qy * p[2] - qz * p[1]), 2 * (qz * p[0] - qx * p[2]),
                           2 * (qx * p[1] - qy * p[0])};
      const double r[3] = {p[0] + qw * t[0] + (qy * t[2] - qz * t[1]),
                           p[1] + qw * t[1] + (qz * t[0] - qx * t[2]),
                           p[2] + qw * t[2] + (qx * t[1] - qy * t[0])};
      for (int k = 0; k < 3; ++k) {
        lid.lo[k] = std::min(lid.lo[k], r[k] + m.offset[k]);
        lid.hi[k] = std::max(lid.hi[k], r[k] + m.offset[k]);
      }
    }
    out.push_back(lid);
  }
}

bool lid_air(const LiquidPatch& p, std::span<const LidBox> lids, AirTops& t) {
  const bool was = t.lidded, fresh = std::exchange(t.fresh, false);
  t.lidded = false;
  if (t.cells.empty()) return fresh;
  const double cx = (p.box[2] - p.box[0]) / t.nx, cz = (p.box[3] - p.box[1]) / t.nz;
  for (const LidBox& l : lids) {
    // Sunk in the melt, or over the smoke's reach: no lid. A lid's cells and those beside it.
    if (int64_t(l.model) == p.model || l.hi[1] <= p.level || l.lo[1] >= p.level + render::kAirTop)
      continue;
    const int i0 = std::max(0, int(std::floor((l.lo[0] - p.box[0]) / cx)) - 1);
    const int i1 = std::min(t.nx - 1, int(std::floor((l.hi[0] - p.box[0]) / cx)) + 1);
    const int j0 = std::max(0, int(std::floor((l.lo[2] - p.box[1]) / cz)) - 1);
    const int j1 = std::min(t.nz - 1, int(std::floor((l.hi[2] - p.box[1]) / cz)) + 1);
    if (i0 > i1 || j0 > j1) continue;
    if (!t.lidded) t.lowered = t.cells;
    t.lidded = true;
    const uint8_t cap = air_top_cell(l.lo[1] - p.level);
    for (int j = j0; j <= j1; ++j) {
      for (int i = i0; i <= i1; ++i) {
        uint8_t& c = t.lowered[size_t(j) * size_t(t.nx) + size_t(i)];
        c = std::min(c, cap);
      }
    }
  }
  return fresh || t.lidded || was;
}

}  // namespace ge::brush::app
