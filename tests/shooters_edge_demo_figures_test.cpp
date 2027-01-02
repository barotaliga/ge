// WHEN A MATCH'S FIGURES ARE READ AGAIN (games/shooters_edge/client/demos/demo.hpp,
// `figures_moment`): a world read with nobody named is made again at once, so a player who has just
// joined a server meets the others in their own looks; one made again on a thread while the last
// stays drawn (a joined match) is made at once, so a bot added mid-match wears its own figure; one
// that stops the picture (a timedemo) read with names waits for the viewer to go down or the level
// to end.
//
// ge:summary Tests: the moment a match's figures are read again, at once after a join
// ge:keywords test figures_moment figures-read-again join stand-in intermission addbot newcomer
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace cl = shooters_edge::client;

TEST(a_world_read_with_nobody_named_is_made_again_at_once) {
  cl::DemoState alive;
  alive.stats[cl::kStatHealth] = 100;
  const std::vector<std::string> nobody = {"", "", ""};
  CHECK(cl::figures_moment({}, alive));
  CHECK(cl::figures_moment(nobody, alive));
}

TEST(a_world_read_with_names_waits_for_the_viewer_to_go_down_or_the_level_to_end) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  const std::vector<std::string> named = {"", "visor/blue"};
  CHECK(!cl::figures_moment(named, s));
  s.stats[cl::kStatHealth] = 0;
  CHECK(cl::figures_moment(named, s));
  s.stats[cl::kStatHealth] = 100;
  s.intermission = true;
  CHECK(cl::figures_moment(named, s));
}

TEST(a_world_made_again_behind_the_drawn_one_is_made_at_once_for_a_newcomer) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  const std::vector<std::string> named = {"sarge/default", ""};
  CHECK(!cl::figures_moment(named, s));
  CHECK(cl::figures_moment(named, s, true));
}

TEST(a_figure_its_world_was_not_read_with_is_missing_before_any_picture) {
  cl::ClientModule module;
  module.frame_things = [](const cl::DemoState&) { return cl::FrameThings{}; };
  cl::DemoState s;
  s.module = &module;
  s.figures = {"sarge", "", "guest"};
  s.skins = {"default", "", ""};
  s.figure_keys = {"", "", "quake:player"};
  cl::MapLoad load;
  CHECK(cl::figures_missing(load, s));
  load.figures = {"sarge/default", "", "quake:player"};
  CHECK(!cl::figures_missing(load, s));
  load.figures = {"sarge/default"};  // an earlier film's people
  CHECK(cl::figures_missing(load, s));
  s.figures = s.skins = s.figure_keys = {"", ""};
  CHECK(!cl::figures_missing(load, s));
}
