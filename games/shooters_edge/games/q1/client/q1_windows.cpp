// The windows of Quake's maps (q1_windows.hpp).
//
// ge:summary The table of the pictures in Quake's maps that are windows
// ge:keywords q1 q1-windows q1_window_rows window-row glass pane painted-window
// ge:skill bsp shooter
// ge:test tests/shooters_edge_windows_test.cpp
#include "shooters_edge/games/q1/client/q1_windows.hpp"

namespace shooters_edge::client {

namespace {

using ge::bsp::Window;
using ge::bsp::WindowRow;

constexpr WindowRow kRows[] = {
    // All painted on solid walls: the game draws no face see-through.
    {"window*", Window::painted},  // arched and leaded church windows
    {"wizwin*", Window::painted},  // stained glass with a figure
    {"smwpwin1", Window::painted},
};

}  // namespace

std::span<const ge::bsp::WindowRow> q1_window_rows() { return kRows; }

}  // namespace shooters_edge::client
