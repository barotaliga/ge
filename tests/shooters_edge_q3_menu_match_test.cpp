// A match a mod's own menus start, on the game's server (games/shooters_edge/games/q3/client/
// q3_menu_match.hpp): the map line turned into the server started with the rules, the bots sent to
// its console, `wait` dropped, other text left alone; which settings count as the server's.
//
// ge:summary Tests a mod's own menus' match handed to the game's server: map, rules, bots
// ge:keywords test q3 hosted-menus hostdedicated hostline addbot g_gametype start-server
// ge:skill ui shooter
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_menu_match.hpp"

namespace cl = shooters_edge::client;

TEST(the_settings_a_server_reads_are_its_rules) {
  CHECK(cl::q3_menu_rule_name("g_gametype") && cl::q3_menu_rule_name("G_REDTEAM"));
  CHECK(cl::q3_menu_rule_name("capturelimit") && cl::q3_menu_rule_name("sv_maxClients"));
  CHECK(cl::q3_menu_rule_name("bot_minplayers"));
  CHECK(!cl::q3_menu_rule_name("ui_netGameType") && !cl::q3_menu_rule_name("cg_thirdPerson"));
  CHECK(!cl::q3_menu_rule_name("dedicated") && !cl::q3_menu_rule_name("g_"));
}

TEST(a_map_starts_the_games_server_with_the_rules_and_its_bots) {
  const std::string out = cl::q3_menu_match_text(
      "wait ; wait ; map mpteam1\naddbot Gaunt 3.000000 Blue\naddbot Janet 3.000000 Red\n",
      {{"g_gametype", "6"}, {"g_redTeam", "The Fallen"}});
  CHECK_MSG(out ==
                "hostdedicated mpteam1 g_gametype \"6\" g_redTeam \"The Fallen\"\n"
                "hostline addbot Gaunt 3.000000 Blue\n"
                "hostline addbot Janet 3.000000 Red\n",
            out);
}

TEST(text_that_starts_no_map_is_left_as_it_was) {
  CHECK(cl::q3_menu_match_text("addbot Gaunt 3\n", {{"g_gametype", "6"}}) == "addbot Gaunt 3\n");
  CHECK(cl::q3_menu_match_text("exec default.cfg; vid_restart\n", {}) ==
        "exec default.cfg; vid_restart\n");
  CHECK(cl::q3_menu_match_text("devmap q3dm17", {}) == "hostdedicated q3dm17\n");
}
