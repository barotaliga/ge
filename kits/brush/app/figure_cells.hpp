// WHERE THE FIGURES' SHADOWS CAN FALL (the modern look's figures over the lightmaps, bsp.wgsl's
// figures_hidden): the box every one of them in view lies in, cut in kFigureCells cells, each a
// mask of the lights whose figures could hide something of it. A pixel asks its cell first: most
// pixels' mask is empty, and one read there takes the place of a walk over every light and of a
// search through its casters' cube that finds none (docs/perf.md). A cell's mask errs toward yes
// and the lights it names are asked as before, so the picture is the same.
//
// Where the cells say yes, the light's WAYS do the fine work: the faces of a cube round it cut in
// kWaySide a side, each holding how near the light the nearest caster is that a search along it
// could meet. A point nearer than that, or along a way with none, is asked no further: the texel
// is far narrower than a cell, so what is left to search is little more than the shadows.
//
// Each caster is marked by its own cone from the light, from where it stands to the light's reach,
// widened by what the shadow's search reaches round a point's way at that distance: so a room full
// of items marks the strips behind them, not the room.
//
// ge:summary The cells a figure's shadow can fall in: a mask of the lights a cell, one read a pixel
// ge:keywords figure cells mask caster-cone shadows lightmap_shadows light-cull figures_hidden
// ge:keywords mark_figure_cells reaches_pool figures_dry
// ge:skill brush render
// ge:test tests/brush_figure_cells_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/casters.hpp"
#include "brush/map.hpp"

namespace ge::brush::app {

inline constexpr uint32_t kFigureCellsX = 32, kFigureCellsY = 16, kFigureCellsZ = 32;
inline constexpr uint32_t kFigureCells = kFigureCellsX * kFigureCellsY * kFigureCellsZ;
inline constexpr uint32_t kFigureCellWords = kFigureCells / 2;  // sixteen bits a cell

// A light whose figures throw shadows: its place, its reach, its source's radius (how soft they
// are), and its casters (casters.hpp's caster_ways).
struct FigureLight {
  std::array<float, 3> at = {0, 0, 0};
  float reach = 0, source = 0;
  std::span<const CasterWay> casters;
};

// WHICH ROOMS THE CASTERS STAND IN: a caster the map's visibility hides from a light throws no
// shadow of it, the wall between them dark already, however near through the wall it stands.
class CasterRooms {
 public:
  // `map` and `boxes` (world m) are read again by nothing after.
  CasterRooms(const Map& map, std::span<const CasterBox> boxes);
  // The boxes (the constructor's, handed in again) a light at `at` (world m) could see into
  // `out`. A box or a light in a liquid (its surface hides nothing from the light, whatever the
  // visibility says) or in no room is seen.
  void boxes_seen(const float at[3], std::span<const CasterBox> boxes,
                  std::vector<CasterBox>* out) const;

 private:
  const Map* map_;
  std::vector<int32_t> clusters_;  // each box's, one box's after another's
  std::vector<size_t> ends_;       // where each box's end in it
  std::vector<uint8_t> anywhere_;  // 1 a box: seen by every light
};

// How far round the way to a point `far` m from a light with a source of radius `source` its
// shadow's search reaches, radians: bsp.wgsl's soft_shadow, and a texel of the casters' cube.
double search_reach(double source, double far);

// The view the shadows are seen in: its planes (render/view.hpp's CameraMatrices) and its eye.
struct FigureView {
  const float (*planes)[4] = nullptr;  // five; null: every way
  const double* eye = nullptr;
};

// The box the shadows of `lights` (at most sixteen; bit i the i-th) lie in: its corner and its
// cells a metre each way, and the cells' masks into `words` (x first, then y, then z; the even
// cell in a word's low half). With nothing to hide no point is inside it.
struct FigureCells {
  std::array<float, 3> corner = {1e9f, 1e9f, 1e9f};
  std::array<float, 3> per_m = {1, 1, 1};
};
FigureCells mark_figure_cells(std::span<const FigureLight> lights, const FigureView& view,
                              std::span<uint32_t, kFigureCellWords> words);

inline constexpr uint32_t kWaySide = 32;
inline constexpr uint32_t kWayTexels = 6 * kWaySide * kWaySide;
inline constexpr uint32_t kWayWords = kWayTexels / 2;  // a light's: sixteen bits a texel
inline constexpr uint32_t kNoCaster = 0xffff;
// The ways of `light` into `words` (the faces in bsp.wgsl's cube_uv's order, a row after another,
// the even texel in a word's low half): the nearest caster along each in 65534ths of the reach,
// rounded down; kNoCaster with none. The casters whose shadows are out of `view` are left out.
void mark_figure_ways(const FigureLight& light, const FigureView& view,
                      std::span<uint32_t, kWayWords> words);

// Whether light `light` reaches the water of a pool (its plan x0 z0 x1 z1 and its level, m): then a
// shadow of its figures may come bent through the surface (render/wgsl/through_water.wgsl).
bool reaches_pool(const FigureLight& light, const float plan[4], float level);

}  // namespace ge::brush::app
