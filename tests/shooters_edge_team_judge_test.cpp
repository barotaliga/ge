// The judge of a bot change (se-team's `--judge`): its head to head and what it says of it.
//
// ge:summary Test: a bot change's head to head cancels the map's favour and names luck as luck
// ge:keywords se-team judge head-to-head standard-error verdict luck
// ge:skill bots labs
#include <string>

#include "check.hpp"
#include "shooters_edge/labs/team_judge.hpp"

namespace st = shooters_edge::labs::se_team;

TEST(a_map_that_favours_red_gives_the_change_nothing) {
  const st::Edge e = st::edge_of({10, 12, 11}, {10, 12, 11});
  CHECK(e.mean == 0);
  CHECK(std::string(st::verdict_of(e)) == "luck");
}

TEST(a_change_ahead_on_both_colours_is_better_and_the_other_way_worse) {
  const st::Edge up = st::edge_of({14, 16, 15, 15}, {4, 6, 5, 7});
  CHECK(up.mean == 4.75);
  CHECK(std::string(st::verdict_of(up)) == "better");
  const st::Edge down = st::edge_of({4, 6, 5, 7}, {14, 16, 15, 15});
  CHECK(std::string(st::verdict_of(down)) == "worse");
}

TEST(a_mean_its_seeds_do_not_agree_on_is_luck_and_so_is_one_seed) {
  CHECK(std::string(st::verdict_of(st::edge_of({20, -14, 9}, {-3, 5, 0}))) == "luck");
  CHECK(std::string(st::verdict_of(st::edge_of({20}, {0}))) == "luck");
}
