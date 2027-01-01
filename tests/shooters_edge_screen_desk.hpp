// A SCREEN FOR THE MENU'S TESTS: two displays with their modes, the settings and the trial in
// memory, and no window.
//
// ge:summary A screen desk in memory for tests of the menu's screen rows
// ge:keywords test screen-desk fixed-desk display-modes
// ge:skill ui testing
// ge:test tests/shooters_edge_menu_screen_test.cpp
#pragma once

#include <vector>

#include "ui/screen_rows.hpp"

namespace test_screen {

struct FixedDesk : ge::ui::ScreenDesk {
  std::vector<ge::ui::ScreenFacts> all{
      {.name = "Laptop",
       .own = {2880, 1800, 120},
       .modes = {{2880, 1800, 120}, {1920, 1200, 120}, {1920, 1200, 50}, {1600, 1200, 85}}},
      {.name = "Projector", .own = {1400, 1050, 50}, .modes = {{1400, 1050, 50}}}};
  ge::ui::ScreenChoice kept{.mode = {960, 600, 0}}, tried;
  double left = 0;

  const std::vector<ge::ui::ScreenFacts>& screens() const override { return all; }
  int screen_under() const override { return 1; }
  ge::ui::ScreenChoice now() const override { return kept; }
  void try_out(const ge::ui::ScreenChoice& c) override { tried = c, left = 15; }
  double trial_left() const override { return left; }
  void keep() override { kept = tried, left = 0; }
  void go_back() override { left = 0; }
};

}  // namespace test_screen
