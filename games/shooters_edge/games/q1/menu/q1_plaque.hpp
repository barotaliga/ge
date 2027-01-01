// Quake's menu plaque drawn large: the slab of brown stone beside every page, QUAKE cut into it
// and the maker's sign under it. It is painted 32 x 144 texels, too few to enlarge: whatever
// reads the painting turns its chips and its dither into blots. So the slab is made again with
// the painting's colours: its stone with an even grain, its bevelled edge, and the five letters
// cut as deep as they are painted, from the outlines the menu's own letters are drawn by
// (q1_copper_letters.hpp), lit from above. The sign at its foot is the painting's own, its shapes
// followed texel by texel and its edges drawn sharp; nothing of it is kept here.
//
// ge:summary Quake's menu plaque drawn large: stone, cut letters lit from above, the sign traced
// ge:keywords menu q1 qplaque plaque stone slab carved engraved letters sign upscale enhanced
// ge:skill ui
// ge:test tests/shooters_edge_menu_pages_test.cpp
#pragma once

#include "ui/image.hpp"

namespace shooters_edge::menu {

// The plaque's size on a page, classic px.
constexpr int kPlaqueW = 32, kPlaqueH = 144;

// The plaque `d` pixels a texel from `small`, the pack's own (32 x 144, in its colours); empty
// when `small` is another picture than the one the letters were measured on.
ge::ui::Image large_plaque(const ge::ui::Image& small, int d);

// The wall behind the menu and the console, its sign cut sharp: `small` the pack's own picture
// (320 x 200), whose sign is followed, over the stone of its `enhanced` copy; empty for another.
ge::ui::Image large_wall(const ge::ui::Image& small, const ge::ui::Image& enhanced, int d);

}  // namespace shooters_edge::menu
