// SHOOTER'S EDGE'S LOADING SCREEN: the logo, the game being loaded, a bar that moves with the work
// done and a few words saying what is being done, over the shell's own plate (shell_plate.hpp).
// The caller says what is loading (`LoadingWork`: the game, the words, the share done); the page
// moves its bar smoothly toward that share and never back while the same work goes on.
//
// A classic game in its own look (`vid_classic`) keeps the loading screen it had; this one is
// Shooter's Edge's.
//
// ge:summary Shooter's Edge's loading screen: logo, the game's name, a bar and what it is doing
// ge:keywords loading-screen loading progress bar logo splash start switch-game shell
// ge:keywords LoadingWork LoadingBar draw_loading_page
// ge:skill ui
// ge:test tests/shooters_edge_loading_page_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::menu {

struct LoadingWork {
  std::string game;  // the game being loaded, as players call it ("" Shooter's Edge itself)
  std::string what;  // what is being done ("Loading the weapons")
  float done = 0;    // the share of all of it done, 0..1
};

// The bar as shown: eased toward the work's share, never back until `restart`.
struct LoadingBar {
  float shown = 0;
  void restart() { shown = 0; }
  // `dt` s later with `done` of the work done.
  void step(float done, double dt);
};

// The whole screen, `w` by `h` px, over `plate` (null or empty: plain dark grey).
void draw_loading_page(ge::ui::DrawList& dl, const LoadingWork& work, float shown,
                       const ge::ui::Image* plate, int w, int h);

}  // namespace shooters_edge::menu
