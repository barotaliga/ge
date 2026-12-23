// WHERE THE AIR OVER A POOL STANDS: over the liquid alone, and only as high as the room over each
// spot of it, so no fume, haze or smoke shows on a walkway inside the pool's box, through a floor
// laid over it or in a grate's slits. Each answer is a grid over the pool's box, x fastest:
//
// - `air_cover`: open or shut, for the closed-form air a hand over a liquid (its heat, a slime's
//   gas).
// - `haze_cover`: a height a cell for the frame's area fog (render/fog.hpp), less the depth a fog's
//   cells show past it.
// - `air_tops`: a height a cell for the smoke marched over a lava (render/lava_air.hpp), as it is.
// - THE LIDS (`mover_lids`, `lid_air`): the map's tree holds only the world, so what a map moves
//   over a pool (a door, a bridge, a lift) lowers the air under it where it stands this frame.
//
// ge:summary Where a pool's fumes, haze and smoke stand: under the floors and doors over the liquid
// ge:keywords bsp brush air_cover haze_cover air_tops mover_lids lid_air lava-air smoke haze fumes
// ge:keywords through-floor walkway grate bridge-over-lava mover-lid ceiling room-over
// ge:skill brush water
// ge:test tests/brush_bsp_liquids_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/survey.hpp"
#include "render/liquid.hpp"

namespace ge::brush::app {

struct Mover;  // brush/app/bsp_draw.hpp

// The cell at an engine point (x, up, z in metres): survey.hpp's `cell_at`, which reads a 46
// map's liquids off the brushes that hold the point (its leaves hold none).
Cell cell_of(const Map& map, double x, double y, double z);
inline bool liquid(Cell c) { return c == Cell::water || c == Cell::slime || c == Cell::lava; }

// WHERE A POOL'S AIR STANDS (render/liquid.hpp's LiquidCover): a grid over its box, cells at least
// kCoverLeastM across (at most render::kLiquidCoverSide a side), open where the map has its liquid
// just under the level and nothing solid over it for kCoverLidM. A walkway, a pillar or a bank
// inside the box is closed, and so is a bridge low over the liquid (e1m1's walkways stand a hand
// over its slime), so the fumes and the heat over the liquid never stand on a floor above it.
inline constexpr double kCoverLeastM = 0.25;
inline constexpr double kCoverLidM = 1.0;
render::LiquidCover air_cover(const Map& map, const LiquidPatch& patch);
// HOW HIGH A HAZE STANDS over a pool (render/fog.hpp's FogVolume::cover): on air_cover's grid,
// each cell's room up to the first solid over the liquid (looked for up to `top_m` + `bleed_m`),
// the least of it within `bleed_m` round the cell (a grate's slits take their slab's), less
// `bleed_m`, the depth a haze shows past its top as the frame's fog cells draw it. A floor laid a
// hand over lava or slime leaves none under it; an open pit, the whole height. No liquid: 0.
struct HazeCover {
  int nx = 0, nz = 0;
  std::vector<uint8_t> cells;  // render::fog_cover_cell's, x fastest
};
HazeCover haze_cover(const Map& map, const LiquidPatch& patch, double top_m, double bleed_m);

// HOW HIGH THE SMOKE STANDS over a lava whose top is at `level` (render/lava_air.hpp's
// `set_air_tops`): on the same grid, each cell's room up to the first solid over it, looked for as
// high as the smoke rises (render::kAirTop), the least of it and of the cells beside it, so between
// two cells none is left past a floor's edge. A pool a map moves (LiquidPatch::model) holds no
// liquid in the map's tree: there every spot of its box out of the walls is lava.
struct AirTops {
  int nx = 0, nz = 0;
  std::array<double, 3> at{};    // the box's corner and the level they were found at (x, y, z)
  std::vector<uint8_t> cells;    // air_top_cell's, under the world alone
  std::vector<uint8_t> lowered;  // and under this frame's movers, where `lidded`
  bool lidded = false;
  bool fresh = true;  // not handed on yet
  std::span<const uint8_t> stands() const { return lidded ? lowered : cells; }
};
AirTops air_tops(const Map& map, const LiquidPatch& patch);
// A height over the melt (m) as a cell of them, rounded down; render::kAirOpen from kAirTop up.
uint8_t air_top_cell(double top_m);
// Whether `tops` still are the pool's where it stands: a map has not moved it.
bool tops_hold(const AirTops& tops, const LiquidPatch& patch);

// A brush model where it stands: the box round it as turned and moved (engine metres).
struct LidBox {
  double lo[3], hi[3];
  uint32_t model = 0;
};
// Every drawn mover's into `out`; a hidden one, or one the map lacks, has none.
void mover_lids(const Map& map, std::span<const Mover> movers, std::vector<LidBox>& out);
// `tops` lowered under each of `lids` that stands over the pool, none where one stands in it (a
// pool's own model never). True when what stands there has changed since the last call.
bool lid_air(const LiquidPatch& patch, std::span<const LidBox> lids, AirTops& tops);

}  // namespace ge::brush::app
