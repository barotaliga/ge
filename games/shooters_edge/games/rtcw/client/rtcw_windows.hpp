// THE WINDOWS OF RETURN TO CASTLE WOLFENSTEIN'S MAPS: which of its maps' pictures are glass
// (bsp/windows.hpp), so the modern look draws them as real panes that mirror their rooms
// (r_glass).
//
// ge:summary Which pictures of Return to Castle Wolfenstein's maps are windows, for real glass
// ge:keywords rtcw rtcw-windows window-row window_rows glass pane painted-window r_glass
// ge:skill bsp classic
// ge:test tests/rtcw_looks_test.cpp
#pragma once

#include <span>

#include "bsp/windows.hpp"

namespace shooters_edge::client {

std::span<const ge::bsp::WindowRow> rtcw_window_rows();

}  // namespace shooters_edge::client
