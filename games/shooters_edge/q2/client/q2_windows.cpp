// The windows of Quake II's maps (q2_windows.hpp).
//
// ge:summary The table of the pictures in Quake II's maps that are windows
// ge:keywords q2 q2-windows q2_window_rows window-row glass pane painted-window
// ge:skill brush shooter
// ge:test tests/shooters_edge_windows_test.cpp
#include "shooters_edge/q2/client/q2_windows.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::Window;
using ge::brush::WindowRow;

constexpr WindowRow kRows[] = {
    // Panes, most of them breakable: scratched, stained, with the Strogg emblem or a wire mesh.
    {"window*", Window::clear},
    {"brwind5_2", Window::clear},
    {"wndow0_*", Window::clear},
    {"wndow1_1", Window::clear},
    {"wndow1_2", Window::clear},
    {"sglass*", Window::clear},  // stained glass
    // The same drawn solid, over a wall: lit panels.
    {"wndow1_5", Window::painted},
    {"wndow1_7", Window::painted},
    {"sglass3", Window::painted},
};

}  // namespace

std::span<const ge::brush::WindowRow> q2_window_rows() { return kRows; }

}  // namespace shooters_edge::client
