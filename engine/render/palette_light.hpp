// PALETTE LIGHT (docs/rendering.md § Palette pictures): how dark a picture of palette numbers is
// drawn. A LIGHT TABLE holds rows of 256 numbers, each row the numbers drawn in place of the
// picture's own at one darkness; a RULE says which row a surface's light and distance take.
// Everything is in steps, so the light falls in bands.
//
// - THE RULE (`PaletteLightRule`) is a table of its own: a row for each level of light and each
// step of
//   distance, filled with whatever whole numbers a game's own arithmetic gives, so nothing is
//   rounded here. The step is `scale * distance` or, `inverse`, `scale / distance`, its fraction
//   dropped and held to the last step.
// - `sloped_rule` fills one from a slope: a first row, so many rows a level of light and a step of
//   distance, held between a lowest and a highest row.
//
// These are the CPU twins of render/wgsl/palette_light.wgsl.
//
// ge:summary Palette light: the light table row a light and a distance take, by a rule as data
// ge:keywords render palette light-table light-row colormap bands banded distance diminishing rule
// ge:keywords light_row distance_step sloped_rule indexed numbers
// ge:skill render
// ge:test tests/render_palette_light_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::render {

struct PaletteLightRule {
  uint32_t lights = 1;        // levels of light, 0 the first
  uint32_t steps = 1;         // steps of distance
  float scale = 1;            // steps a metre, or step-metres when `inverse`
  bool inverse = false;       // the step grows as the thing comes nearer
  std::vector<uint8_t> rows;  // lights x steps: the light table's row
};

struct PaletteSlope {
  uint32_t lights = 1, steps = 1;
  float scale = 1;
  bool inverse = false;
  double first = 0;      // the row at light 0, step 0
  double per_light = 0;  // rows a level of light
  double per_step = 0;   // rows a step of distance
  uint8_t lowest = 0, highest = 0;
};
// Each row the sum's whole part, held between the lowest and the highest.
PaletteLightRule sloped_rule(const PaletteSlope& slope);

uint32_t distance_step(const PaletteLightRule& rule, float distance_m);
// The row for level `light` (past the last: the last) at `distance_m` along the way the eye looks.
uint8_t light_row(const PaletteLightRule& rule, uint32_t light, float distance_m);
// The number drawn for `number` through row `row` of the light table `table` (256 numbers a row).
// A row the table lacks leaves the number as it is.
uint8_t lit_number(std::span<const uint8_t> table, uint32_t row, uint8_t number);

}  // namespace ge::render
