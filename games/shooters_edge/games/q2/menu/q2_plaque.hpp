// Quake II's menu plaque drawn large: a plate of dark steel with QUAKE 2 laid on it in thin bright
// strokes, a texel wide in the pack's 38 x 166 painting, so an enlarged copy's strokes swell, thin
// and break. Here each letter is drawn as strokes of steel, lit from above and the left as they
// are painted, over the plate's own slow light and outline.
//
// ge:summary Quake II's menu plaque drawn large: its letters as strokes of steel on its own plate
// ge:keywords menu q2 m_main_plaque plaque plate steel strokes letters upscale enhanced
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#pragma once

#include "ui/image.hpp"

namespace shooters_edge::menu {

// The plaque's size on a page, classic px.
constexpr int kSteelPlaqueW = 38, kSteelPlaqueH = 166;

// The plaque `d` pixels a texel, from the pack's own; empty when `small` is another picture than
// the one the letters were measured on.
ge::ui::Image large_steel_plaque(const ge::ui::Image& small, int d);

}  // namespace shooters_edge::menu
