// A MAP SURVEYED FOR A LAB: what each place of a map is, told the same way in every family, so a
// lab or an agent places an eye, a view or a run without probing the map by hand. The brush tool
// (tool.hpp) prints each as JSON.
//
// - **Cells**: a leaf's contents as one word, `empty`, `solid`, `water`, `slime`, `lava` or `sky`.
//   29 and BSP2 read their codes (−2 solid, −3 water, −4 slime, −5 lava, −6 sky; a current, −9 and
//   below, is water; any other code is empty); 38 its bits (solid or window is solid, then lava,
//   slime, water); 46 stores none, so a leaf is solid or empty.
// - **Liquid bodies**: the world's water, slime and lava leaves, each kind's leaves joined where
//   their boxes touch or overlap, one body a pool. A body's box is its leaves' boxes together and
//   its depth the box's height, so a leaf box that reaches above the surface reads deeper than the
//   pool is. Deepest first. A body's `narrowest` is its box's smaller side across (x or y): a
//   slab of liquid a few units thick (a window, a gate's face) reads deep and narrow.
// - **A slice**: the world's leaf cells sampled on a plane across the world model's box, one
//   character a cell at the cell's centre (`cell_char`). On `--x` the columns run along y and the
//   rows down z; on `--y` the columns along x, rows down z; on `--z` the columns along x and the
//   rows down y (north at the top).
// - **An entity's place**: a brush entity (`model` `*<n>`) is its model's box moved by its
//   `origin`; any other entity is its `origin`. An entity with neither has no place.
//
// ge:summary A map surveyed: leaf cells by family, liquid bodies, a slice, entities near a point
// ge:keywords survey cell contents slice cross-section liquid liquids pool deepest depth near
// ge:keywords radius entity-place brush-bounds origin glob class-glob cell_at point-contents
// ge:keywords line_clear clear_share room-over line-of-sight segment occlusion
// ge:skill brush agent-interface
// ge:test tests/brush_survey_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

enum class Cell : uint8_t { empty, solid, water, slime, lava, sky };

Cell leaf_cell(const Map& map, const Leaf& leaf);
// The cell the point `p` (map units) lies in: its world leaf's, either family's codes read (a 46
// map's leaves keep no contents: its water, slime and lava come off the leaf's brushes holding p).
// A window's view of a liquid (a body burning, a player wading) asks this, never a leaf's raw code.
Cell cell_at(const Map& map, const float p[3]);
const char* cell_name(Cell c);
// THE OPEN SPOTS: points `step` units apart across the world model's box (from its corner plus half
// a step) that lie in an empty, water, slime or lava cell, at most `most`, x fastest, then y, then
// z: where a player can be, to ask a question of every place (pruning place names).
std::vector<std::array<float, 3>> open_spots(const Map& map, float step, size_t most = 400000);
// `.` empty, `#` solid, `~` water, `%` slime, `!` lava, `^` sky.
char cell_char(Cell c);

// THE MARCH: a walk from `from` along the unit `dir` (map units, z up), `step` units a pace, out to
// `reach`: the first sky (Cell::sky) or wall (Cell::solid) it enters, Cell::empty when neither is
// within reach. The 38 and 46 families keep no sky leaves (their sky is a wall's face): there a
// wall entered through a sky face (one marked in the leaf just left whose box, widened by a pace,
// holds the point) is the sky. `sky_faces` reads sky faces so in every family: a 29 map whose
// compiler folded its sky brushes into the solid (no sky leaf left) has its sky only as faces too.
Cell march(const Map& map, const double from[3], const double dir[3], double reach, double step,
           bool sky_faces = false);

// THE CLEAR LINE: whether the segment from `from` to `to` (map units, z up) crosses no solid leaf
// of the world model's tree: the segment cut at every node plane it crosses, each piece sent down
// the side it lies on, the near piece first. Light seen past a wall's corner, a pillar between a
// lamp and the gun in the player's hands. A map with no tree is all clear.
bool line_clear(const Map& map, const double from[3], const double to[3]);
// How much of that segment lies before the first solid leaf it enters, 0 (it starts in one) to 1
// (it enters none): the room over a pool up to the floor laid over it.
double clear_share(const Map& map, const double from[3], const double to[3]);

struct LiquidBody {
  Cell kind = Cell::water;
  float mins[3] = {}, maxs[3] = {};
  uint32_t leaves = 0;  // the wet leaves it joins (46: the liquid brushes)
  float depth() const { return maxs[2] - mins[2]; }
  float narrowest() const { return std::min(maxs[0] - mins[0], maxs[1] - mins[1]); }
};

// The world's liquid bodies, deepest first (then by kind and the box's corner).
std::vector<LiquidBody> liquid_bodies(const Map& map);

struct Slice {
  int axis = 0;                   // 0 x, 1 y, 2 z: the axis the plane is across
  double at = 0, step = 0;        // the plane's coordinate, a cell's size (map units)
  double u0 = 0, v0 = 0;          // the first column's and the first row's centre
  int u_axis = 1, v_axis = 2;     // the axes the columns and the rows run along
  std::vector<std::string> rows;  // top row first; the v coordinate falls row by row
};

// The world's cells on the plane `axis` = `at`, `step` units a cell, over the world model's box.
// `step` <= 0 picks one that keeps the longer side to about 96 cells. `near` (a point, or null)
// keeps the grid to `radius` units round it on the plane's two axes, so a fine step fits (a
// button's recess at 2 units a cell). `hull` 1..3 samples the world's clip hull instead of the
// drawn leaves (29 and BSP2 only): where a player's ORIGIN cannot be, so clip brushes show (hull 1,
// a standing player, drawn nowhere). False with the reason when the plane misses the box, the map
// has no such hull or the grid would pass `max_cells` a side.
bool slice_map(const Map& map, int axis, double at, double step, Slice* out, std::string* error,
               int max_cells = 400, const float* near = nullptr, double radius = 0, int hull = 0);

// Where entity `e` is: its box (a point entity's is its origin twice). False when it has none.
bool entity_place(const Map& map, const Entity& e, float mins[3], float maxs[3]);
// The distance from `p` to the box (0 inside it).
double box_distance(const float mins[3], const float maxs[3], const float p[3]);

// Whether `name` matches `glob` (`*` any run, `?` any one character; case kept).
bool glob_match(std::string_view glob, std::string_view name);

}  // namespace ge::brush
