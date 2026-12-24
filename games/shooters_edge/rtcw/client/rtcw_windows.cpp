// The windows of Return to Castle Wolfenstein's maps (rtcw_windows.hpp).
//
// ge:summary The table of the pictures in Return to Castle Wolfenstein's maps that are windows
// ge:keywords rtcw rtcw-windows rtcw_window_rows window-row glass pane painted-window
// ge:skill brush classic
// ge:test tests/rtcw_looks_test.cpp
#include "shooters_edge/rtcw/client/rtcw_windows.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::Window;
using ge::brush::WindowRow;

constexpr WindowRow kRows[] = {
    // Panes, most of them breakable. Wired and iced glass is not here: the mesh and the frost are
    // the picture, and a clear pane would lose them.
    {"textures/sfx/glass", Window::clear},
    {"textures/sfx/tramglass2", Window::clear},
    {"textures/props/fwindow1", Window::clear},
    // A laboratory cabinet's door, whose own picture is a room painted on it.
    {"textures/sfx/glass_awf", Window::mirror},
    // Windows painted on solid walls: the chateau's leaded ones, the barracks', the houses'. One
    // painted with the stone round it is not here: its stones would be taken for panes.
    {"textures/chateau/window_c*", Window::painted},
    {"textures/miltary_wall/window_m02", Window::painted},
    {"textures/miltary_wall/window_m02a", Window::painted},
    {"textures/lights/window_m02", Window::painted},
    {"textures/training/window_m02", Window::painted},
    {"textures/training/window_m04", Window::painted},
    {"textures/town_window/window_c01", Window::painted},
    {"textures/snow/s_window_c08", Window::painted},
    {"textures/village/villwin_c12a", Window::painted},
    {"textures/village/villwin_c15", Window::painted},
    {"textures/village/villwin_c16", Window::painted},
    {"textures/village/villwin_c18", Window::painted},
    {"textures/windows/dam_window1", Window::painted},
    {"textures/windows/dam_window1_nolight", Window::painted},
};

}  // namespace

std::span<const ge::brush::WindowRow> rtcw_window_rows() { return kRows; }

}  // namespace shooters_edge::client
