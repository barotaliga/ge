// A PICTURE IN ROWS WITH GAPS: palette indices row by row from the top, and a mask of which are
// pixels. What this kit's column pictures and wall pictures are laid out into.
//
// To be replaced: a palette picture with a mask is any game's, and this file goes when the engine
// has its own (M61ag). Nothing but the two vectors is here, so add nothing.
//
// ge:summary Palette indices in rows with a mask of the gaps, until the engine has its own
// ge:keywords pixels palette-index mask gap see-through rows indexed-picture
// ge:skill gen1
// ge:test tests/gen1_picture_test.cpp
#pragma once

#include <cstdint>
#include <vector>

namespace ge::gen1 {

struct Pixels {
  int width = 0, height = 0;
  std::vector<uint8_t> index, solid;  // solid: 1 for a pixel, 0 for a gap
};

}  // namespace ge::gen1
