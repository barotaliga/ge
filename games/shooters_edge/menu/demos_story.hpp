// WHAT HAPPENS IN A RECORDING, for DEMOS to list beside it (demos_page.hpp): the moments worth
// jumping to and the players whose eyes it can be watched through. The window reads one off the
// selected recording beside the menu (client/demo_story.hpp) and the page draws it as rows.
//
// ge:summary A recording's moments and players as DEMOS lists them, and where to begin watching
// ge:keywords demos-story moments highlights players eyes watch-from demo_story start-at jump
// ge:skill ui
// ge:test tests/shooters_edge_demo_story_test.cpp
#pragma once

#include <string>
#include <vector>

namespace shooters_edge::menu {

struct DemosMoment {
  double at_s = 0;    // on the recording's timeline
  double from_s = 0;  // where watching it begins
  int slot = -1;      // whose moment; -1: nobody's in particular
  double worth = 0;   // the more, the better
  std::string who;    // plain letters; "" nobody
  std::string what;   // "double kill", "quad, 5 kills", "takes the lead 20-19"
};

struct DemosEyes {
  int slot = 0;
  std::string name, team;  // plain letters
  int score = 0;
};

struct DemosStory {
  enum class State : unsigned char { reading, ready, failed } state = State::reading;
  double length_s = 0;
  std::vector<DemosMoment> moments;  // in time order
  std::vector<DemosEyes> players;    // the best first; empty: it has one player's eyes alone
};

// Where watching begins, asked of the window with the recording (`DemosPage::watch_from`).
struct DemosStart {
  double at_s = 0;
  int slot = -1;  // the player watched; -1: the recording's own choice
};

}  // namespace shooters_edge::menu
