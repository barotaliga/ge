// SHOOTER'S EDGE'S LOGO as the hub's pages head themselves with it (engine/hub/style.cpp's
// `arena` look): the orange peak, cut from below, and the name beside it in capitals. Drawn from
// shapes and the engine's own type at any size.
//
// ge:summary Shooter's Edge's logo, the hub's peak and name, drawn at any size
// ge:keywords logo brand mark wordmark peak hub arena draw_logo logo_width
// ge:skill ui
// ge:test tests/shooters_edge_loading_page_test.cpp
#pragma once

#include "ui/draw.hpp"

namespace shooters_edge::menu {

inline constexpr ge::ui::Color kShellAccent = ge::ui::hex(0xff7a2e);
inline constexpr ge::ui::Color kShellInk = ge::ui::hex(0xf1ece6);
inline constexpr ge::ui::Color kShellDim = ge::ui::hex(0xc4bab0);

// The peak alone, in the square `r`.
void draw_mark(ge::ui::DrawList& dl, ge::ui::Rect r);
// The logo's width with letters `size` px tall, and the logo centred on `x`, `mid` its middle.
float logo_width(float size);
void draw_logo(ge::ui::DrawList& dl, float x, float mid, float size);

}  // namespace shooters_edge::menu
