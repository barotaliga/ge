// THE CROSSHAIR ELEMENT: the engine's crosshair settings (hud/crosshair.hpp: the mark, its colour,
// size and opacity) over Shooter's Edge's HUD art: mark 1 the set's own crosshair picture, a
// colour number from the set's palette (the classic set's; the free set's a grey).
//
// A STYLE PICKED (`r_crosshair` 1 to 10, the engine's own ten) is drawn in the element's place at
// the screen's own pixels: the element then holds a clear picture (`styled_crosshair`), so the
// layout places it, hides it and moves it as it does the mark, and `draw_placed_crosshair` draws
// the style in the middle of where it was put.
//
// ge:summary Shooter's Edge's crosshair element: the engine's settings over the HUD set's art
// ge:keywords crosshair fill_crosshair crosshair-element r_crosshair crosshair-style
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include "hud/crosshair.hpp"
#include "hud/layout.hpp"
#include "shooters_edge/hud/art.hpp"

namespace shooters_edge::hud {

// The crosshair element's content this frame from the settings and the set (`dead`: none), moved
// by crosshair_x and crosshair_y, coloured by `health` when the game's setting asks.
void fill_crosshair(ge::hud::Content& c, const ge::hud::CrosshairSettings& s, const HudArt& art,
                    bool dead, int health = 100);

// Whether `c` is the clear picture `fill_crosshair` leaves for a picked style.
bool styled_crosshair(const ge::hud::Content& c);

// The picked style of `s` in `tint`, in the middle of `where` (the element as the layout placed
// it) on a `width` x `height` screen, a whole number of pixels from the screen's own middle.
void draw_placed_crosshair(ge::ui::DrawList& dl, const ge::hud::CrosshairSettings& s,
                           ge::ui::Color tint, const ge::ui::Rect& where, int width, int height);

}  // namespace shooters_edge::hud
