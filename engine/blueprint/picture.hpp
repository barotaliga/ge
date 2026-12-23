// ANY PICTURE GROWN, from bytes to bytes. A wall repeats; a figure's skin, a sky's one face and a
// menu's lettering do not, and some have parts that are seen through or that shine. What does not
// repeat is given a rim of its own last texels before it is read, so nothing comes in from the far
// side; what is seen through is painted over with the colour beside it, so no fringe of a colour
// nobody saw is left; and a mask (the clear parts, the shining ones) is grown along its own
// outline, a stair of texels drawn as the slope or the ring it stood for.
//
// ge:summary Skins, skies, lettering and cut-outs grown with their see-through and glowing parts
// ge:keywords picture skin sprite sky font alpha mask cutout transparent glow emissive grow tile
// ge:keywords upscale blueprint rim padding fringe
// ge:skill textures
// ge:test tests/blueprint_picture_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "blueprint/maps.hpp"

namespace ge::blueprint {

struct PictureOptions {
  GrowOptions grow;
  bool tiles_x = true, tiles_y = true;  // whether it goes on past its sides
  bool cut = false;                     // whether its alpha is meant: 0 is seen through
};

// `rgba` is w * h * 4 bytes, sRGB. `glow`, when it is not empty, is w * h bytes: how much of each
// texel shines by itself; the result then has a glow map. The colour map's alpha is the picture's
// own grown when `cut` is set, else 255.
MapSet grow_picture(const std::vector<uint8_t>& rgba, int w, int h, const PictureOptions& o,
                    const std::vector<uint8_t>& glow = {});

// A mask, 0..1 a texel, grown `scale` times along its outline. One that is only ever 0 or 1 stays
// hard, an edge about a source texel's third wide; a soft one keeps its slopes.
Plane grown_mask(const Plane& mask, int scale);

}  // namespace ge::blueprint
