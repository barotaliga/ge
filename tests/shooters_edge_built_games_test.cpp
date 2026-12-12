// The games a build plays: one game's build is that game's own client (profiles/built_games.hpp).
//
// ge:summary Tests the one-game build's test: one id is one game, two are not
// ge:keywords se_games built-games one-game
// ge:skill shooter testing
#include "check.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace pf = shooters_edge::profiles;

TEST(one_id_is_one_games_own_client) {
  CHECK(pf::one_game("q1") && pf::only_game("q1") == "q1");
  CHECK(pf::one_game("q2") && pf::only_game("q2") == "q2");
}

TEST(two_ids_or_none_are_not_one_game) {
  CHECK(!pf::one_game("q1,q2") && pf::only_game("q1,q2").empty());
  CHECK(!pf::one_game("") && pf::only_game("").empty());
}

TEST(this_build_says_which) {
  CHECK(pf::one_game_build() == (pf::kBuiltGames.find(',') == std::string_view::npos));
}

TEST(a_game_is_built_when_the_list_names_it_whole) {
  CHECK(pf::names_game("q1,q2,q3", "q2") && pf::names_game("q3", "q3"));
  CHECK(!pf::names_game("q1,q2", "q") && !pf::names_game("q1,q2", "q3"));
  CHECK(!pf::names_game("", "q1") && !pf::names_game("q1,q2", ""));
}
