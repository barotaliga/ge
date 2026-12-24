// The windows of Quake's maps (q1_windows.hpp).
//
// ge:summary The table of the pictures in Quake's maps that are windows
// ge:keywords q1 q1-windows q1_window_rows window-row glass pane painted-window
// ge:skill brush shooter
// ge:test tests/shooters_edge_windows_test.cpp
#include "shooters_edge/q1/client/q1_windows.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::Window;
using ge::brush::WindowRow;

constexpr WindowRow kRows[] = {
    // All painted on solid walls: the game draws no face see-through.
    {"window*", Window::painted},  // arched and leaded church windows
    {"wizwin*", Window::painted},  // stained glass with a figure
    {"smwpwin1", Window::painted},
};

}  // namespace

std::span<const ge::brush::WindowRow> q1_window_rows() { return kRows; }

}  // namespace shooters_edge::client
