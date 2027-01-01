// A GLYPH SHEET'S CURSOR DRAWN LARGE: the arrowhead beside a menu's chosen row is a small painted
// pyramid, every texel its own shade, so its outline traced and its shades run together come out as
// a soft lump. Here it is drawn as what it is: three flat sides that meet in a point, lit from
// above, over its own shadow, in the colours its texels have.
//
// ge:summary The arrowhead of a bitmap font's sheet drawn large: three flat sides over a shadow
// ge:keywords cursor arrowhead glyph font conchars upscale pyramid facet menu arrow
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_letters_test.cpp
#pragma once

#include "assets/image.hpp"

namespace ge::classic {

// Draws the cell of `sheet` at (`x0`, `y0`), `side` texels each way, `scale` times larger into
// `out` when it holds an arrowhead that points right; false, and nothing drawn, when it does not.
bool draw_cursor(const assets::Image& sheet, int x0, int y0, int side, int scale,
                 assets::Image* out);

}  // namespace ge::classic
