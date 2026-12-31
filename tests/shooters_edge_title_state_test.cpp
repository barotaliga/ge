// Tests: when the window leaves its title (games/shooters_edge/client/window/title_state.hpp).
//
// ge:summary Tests: a map played with the menu shut leaves the title
// ge:keywords test title on_title togglemenu newgame
// ge:skill ui testing
#include "check.hpp"
#include "shooters_edge/client/window/title_state.hpp"

namespace cl = shooters_edge::client;

TEST(a_map_started_from_the_console_leaves_the_title) {
  // `newgame` typed in the console, the menu never opened: once the map plays, the title is
  // left, so Escape's menu is drawn over the game.
  CHECK(!cl::still_on_title(true, false, true));
  // The title's menu up, or no map yet: still the title.
  CHECK(cl::still_on_title(true, true, true));
  CHECK(cl::still_on_title(true, false, false));
  // Off the title stays off.
  CHECK(!cl::still_on_title(false, true, true));
}
