// THE CROSSHAIR ROW'S PREVIEW, in every game's menu: while the `r_crosshair` row has the focus, the
// style it shows is drawn beside the page's rows on a small dark plate, as big as it is in the
// match and in the colour, size and opacity the player set, so each press left or right shows the
// next one. On the modern menu's Crosshair page (crosshair_page.hpp) it stands beside the style's
// row whatever row has the focus, so each slider is seen at work. It is drawn from the settings the
// match draws from. The game's own crosshair (0) has no preview: the game's pages are as they were.
//
// The styles' names are written here once for every game's row, in the case its menu writes.
//
// ge:summary The menu's crosshair row: the ten styles' names, and the one shown drawn beside it
// ge:keywords menu crosshair r_crosshair crosshair-style preview live-preview crosshair-row plate
// ge:skill ui
// ge:test tests/shooters_edge_menu_crosshair_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "hud/crosshair.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kCrosshairStyleRow = "r_crosshair";

// The row's values: the game's own, then the ten.
inline constexpr Choice kCrosshairStyles[] = {
    {"GAME'S OWN", "0"}, {"DOT", "1"},     {"OPEN CROSS", "2"},  {"CROSS AND DOT", "3"},
    {"T", "4"},          {"RING", "5"},    {"BROKEN RING", "6"}, {"SIDE ARCS", "7"},
    {"CHEVRON", "8"},    {"NEEDLES", "9"}, {"HORIZON", "10"}};
inline constexpr Choice kCrosshairStylesLower[] = {
    {"game's own", "0"}, {"dot", "1"},     {"open cross", "2"},  {"cross and dot", "3"},
    {"T", "4"},          {"ring", "5"},    {"broken ring", "6"}, {"side arcs", "7"},
    {"chevron", "8"},    {"needles", "9"}, {"horizon", "10"}};

// Where the plate stands on a `width` x `height` window: right of the page's rows (`rows`, their
// boxes as drawn) level with the focused one, else left of them, else in the lower right corner.
ge::ui::Rect crosshair_plate(const std::vector<ge::ui::Rect>& rows, size_t focus, int width,
                             int height);

// The plate and `s`'s style on it, cut at its edges, when `menu`'s focused row is the crosshair's
// or its page the modern menu's with a crosshair on; else nothing. `palette`: the loaded game's.
void draw_crosshair_preview(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                            const std::vector<ge::ui::Rect>& rows,
                            const ge::hud::CrosshairSettings* s, std::span<const uint8_t> palette,
                            int width, int height);

}  // namespace shooters_edge::menu
