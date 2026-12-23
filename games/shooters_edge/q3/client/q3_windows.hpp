// THE WINDOWS OF QUAKE III ARENA'S MAPS: which of its maps' pictures are glass (brush/windows.hpp), so the modern
// look draws them as real panes that mirror their rooms (r_glass).
//
// ge:summary Which pictures of Quake III Arena's maps are windows, for the modern look's real glass
// ge:keywords q3 q3-windows window-row window_rows glass pane painted-window r_glass
// ge:skill brush shooter
// ge:test tests/shooters_edge_windows_test.cpp
#pragma once

#include <span>

#include "brush/windows.hpp"

namespace shooters_edge::client {

std::span<const ge::brush::WindowRow> q3_window_rows();

}  // namespace shooters_edge::client
