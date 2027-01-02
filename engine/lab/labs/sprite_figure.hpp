// A MADE-UP FIGURE for the sprite labs: a little walker built of balls, drawn as palette numbers
// from five ways round (the other three of its eight sides are mirrors), in two steps, with a
// palette of sixteen ramps, its shirt in one ramp so a table can recolour it, and a lantern held
// before the eye.
//
// ge:summary The sprite labs' made-up figure: eight sides in palette numbers, a lantern
// ge:keywords lab sprite figure sides palette numbers ramps made-up walker lantern recolour
// ge:skill render labs
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "render/sprite_set.hpp"

namespace ge::lab::sprite_figure {

// A picture of palette numbers: `there` is 0 in its holes.
struct Numbers {
  uint32_t width = 0, height = 0;
  std::vector<uint8_t> numbers, there;
  float origin[2] = {0, 0};
};

// Sixteen ramps of sixteen shades, dark to light: 0 greys, kShirt green, then red, blue and gold
// (the other shirts), skin, leather, flame.
inline constexpr uint8_t kShirt = 1, kSkin = 5, kLeather = 6, kFlame = 7;
std::vector<uint8_t> palette();
// The table that draws the shirt in `ramp`.
std::vector<uint8_t> shirt_table(uint8_t ramp);

inline constexpr uint32_t kSteps = 2, kDrawnSides = 5;
// The figure's pictures: step 0's five sides from its front round to its back, then step 1's.
std::vector<Numbers> walker();
// Its set, its first picture at `first` in the atlas's list.
render::SpriteSet walker_set(uint32_t first);
// A lantern in a hand, seen from behind, its origin at the bottom middle; `lit` its flash alone.
Numbers lantern(bool lit);

render::SpriteFrame coloured(const Numbers& n, const std::vector<uint8_t>& palette,
                             const std::vector<uint8_t>& table);

}  // namespace ge::lab::sprite_figure
