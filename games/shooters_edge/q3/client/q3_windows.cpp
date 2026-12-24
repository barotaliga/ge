// The windows of Quake III Arena's maps (q3_windows.hpp).
//
// ge:summary The table of the pictures in Quake III Arena's maps that are windows
// ge:keywords q3 q3-windows q3_window_rows window-row glass pane painted-window
// ge:skill brush shooter
// ge:test tests/shooters_edge_windows_test.cpp
#include "shooters_edge/q3/client/q3_windows.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::Window;
using ge::brush::WindowRow;

constexpr WindowRow kRows[] = {
    // The pane between two rooms, whose own picture is a reflection painted on it.
    {"textures/base_wall/glass01", Window::mirror},
    // Gothic windows painted on their walls.
    {"textures/gothic_block/evil_e3bwindow", Window::painted},
    {"textures/gothic_block/evil_e3window_dark", Window::painted},
    {"textures/gothic_block/mkc_evil_e3window", Window::painted},
    {"textures/gothic_trim/window_pitted_rust", Window::painted},
    {"textures/gothic_wall/window_evil6a", Window::painted},
    {"textures/proto2/xglass01", Window::painted},  // Team Arena's stained glass
};

}  // namespace

std::span<const ge::brush::WindowRow> q3_window_rows() { return kRows; }

}  // namespace shooters_edge::client
