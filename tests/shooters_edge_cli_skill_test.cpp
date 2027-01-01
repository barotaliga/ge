// The player's agent skill as `secli install-skills` writes it: the game's own topics (hosting and
// its further pages, games/shooters_edge/cli/skills/) are in it, each named by the page that leads
// to it, with nothing only the source tree has.
//
// ge:summary Test: Shooter's Edge's topics of the player's agent skill are whole and found
// ge:keywords test secli install-skills skill-topics hosting skill-faults
// ge:skill agent-interface testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/spec.hpp"

namespace gc = ge::gamecli;

TEST(the_games_topics_are_whole) {
  const std::vector<std::string> faults = gc::skill_faults(shooters_edge::cli::spec());
  for (const std::string& f : faults) CHECK_MSG(false, f);
  const auto& topics = shooters_edge::cli::spec().topics;
  CHECK(std::ranges::any_of(
      topics, [](const std::string& t) { return t.find("\nname: hosting\n") != t.npos; }));
}
