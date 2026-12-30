// THE WINDOW'S LOADING SCREEN: Shooter's Edge's page (menu/loading_page.hpp) kept over the
// window's life. A start or a switch of game is one run of the bar: its own steps first, drawn one
// frame each while the window's thread is busy with them (`loading_step`), then the first map's
// load behind the window, until its first picture or the menu. A later map with no world to show is
// a run of its own. The plate behind it, and behind the console while no game lends its own, is
// baked on a thread at the window's size.
//
// ge:summary The window's loading screen: one bar over a start or a game switch and its first map
// ge:keywords loading-screen progress bar start switch-game plate console-background
// ge:keywords LoadingScreen loading_begin loading_step loading_frame shell_plate
// ge:skill ui shooter
// ge:test tests/shooters_edge_loading_page_test.cpp
#pragma once

#include <future>
#include <string>
#include <string_view>

#include "console/view.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/loading_page.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

struct LoadingScreen {
  menu::LoadingWork work;
  menu::LoadingBar bar;
  bool up = false;       // a start or a switch of game, until what it leads to is on the screen
  bool showing = false;  // the last frame was the page
  double idle_s = 0;     // how long `up` has had nothing in flight
  ge::ui::Image plate;
  std::future<ge::ui::Image> baking;
  int baked_w = 0, baked_h = 0;  // the window's size `plate`, or the bake under way, is for
};

// The share of a start's or a switch's bar its own steps take; the first map's load has the rest.
inline constexpr float kStepsShare = 0.4f;
// How long a start with nothing in flight keeps the page: the frames between one step and the next.
inline constexpr double kIdleMostS = 1.5;

// A start (`game` "") or a switch to `game`, by the name players call it.
void loading_begin(LoadingScreen& s, std::string_view game);
// The step now begun, `done` (0..1) of the start's or the switch's own steps behind it. The bar
// goes there at once: the next frame may be seconds away.
void loading_step(LoadingScreen& s, std::string_view what, float done);
// What it led to is on the screen (a world, the menu, a server's own page).
void loading_end(LoadingScreen& s);
// A frame `dt` s after the last with `now` in flight (null: nothing). `game`: whose it is. False
// when the page is not to be drawn: nothing for `idle_most` s ends a start.
bool loading_frame(LoadingScreen& s, const menu::LoadingWork* now, std::string_view game, double dt,
                   double idle_most = kIdleMostS);

// The plate for a `w` by `h` window: null until the first bake is done (`wait`: waited for), the
// last one while another size bakes.
const ge::ui::Image* shell_plate(LoadingScreen& s, int w, int h, bool wait = false);

void draw_loading_screen(ge::ui::DrawList& dl, LoadingScreen& s, int w, int h, bool wait = false);

// The console as the window draws it: in the loaded game's look, else Shooter's Edge's own over
// the plate.
void draw_shell_console(ge::ui::DrawList& dl, const ge::console::ConsoleView& view,
                        const menu::ClassicConsole& look, LoadingScreen& s, int w, int h, double t);

}  // namespace shooters_edge::client
