// SHOOTER'S EDGE'S OWN BACKGROUND: a dark steel tread plate, lit from above its middle and falling
// off into the corners, behind the loading screen (loading_page.hpp) and the console of Shooter's
// Edge itself. It is made, not painted: a recipe of the engine's textures (docs/textures.md) is
// baked to one tile, and the tile is laid over the picture and lit once on the CPU, so the picture
// is the same everywhere and nothing is shipped but the recipe's text.
//
// ge:summary Shooter's Edge's dark metal background: a baked plate lit once, for loading, console
// ge:keywords shell plate metal floor tread background loading console-background steel
// ge:keywords shell_plate bake_plate
// ge:skill ui textures
// ge:test tests/shooters_edge_loading_page_test.cpp
#pragma once

#include "ui/image.hpp"

namespace shooters_edge::menu {

// The plate lit, `w` by `h` px.
ge::ui::Image bake_plate(int w, int h);

}  // namespace shooters_edge::menu
