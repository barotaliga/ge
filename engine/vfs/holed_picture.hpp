// A PICTURE WITH HOLES: palette numbers, which of its texels are there, and the texel that stands
// at the place it is drawn. No number is given up to mean see-through, so all 256 are colours. What
// a reader of a game's own picture format fills, and an original game's artist draws;
// render/sprites.hpp takes one as a sprite's or a wall's picture (`number_frame`),
// render/sprite_set.hpp colours one.
//
// ge:summary A picture of palette numbers with holes and an origin
// ge:keywords vfs indexed picture palette-numbers holes mask transparent see-through origin sprite
// ge:keywords holed_picture patch column-picture
// ge:skill vfs
// ge:test tests/render_sprite_set_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "vfs/wad.hpp"

namespace ge::vfs {

struct HoledPicture {
  IndexedPicture picture;
  std::vector<uint8_t> there;  // a byte a texel, 0 a hole; empty: no holes
  float origin[2] = {0, 0};    // the texel at the picture's place: x right, y down
};

}  // namespace ge::vfs
