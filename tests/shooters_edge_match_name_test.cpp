// games/shooters_edge/client/match_name: the match's kind from its players, teams and settings;
// the engine's template (`demo_name_pov`) filled for a duel, a 2on2, a 4on4, a free for all and a
// solo game, watching and with a nick; a kind's own pattern when the player sets one; the
// cleaning of names (unfit characters one `_`, folders kept in the pattern, never from a name);
// the free `_2`, `_3` number over several extensions; the settings and their words.
//
// ge:summary Tests the match name: kinds, codes, cleaning, free numbers, settings
// ge:keywords test match-name match_type match_format easyrecord free_match_file demo_name_pov
// ge:skill shooter testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/match_name.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

cl::MatchFacts facts(std::vector<cl::NamedPlayer> players, int teamplay, int me = 0) {
  cl::MatchFacts f;
  f.players = std::move(players);
  f.me = me;
  f.teamplay = teamplay;
  f.map = "dm4";
  f.gamedir = "qw";
  f.year = 2026;
  f.month = 11;
  f.day = 20;
  f.hour = 9;
  f.minute = 5;
  f.second = 7;
  return f;
}

std::string named(const cl::MatchFacts& f, const cl::MatchWords& w = {},
                  const std::string& setting = "", const std::string& value = "") {
  ge::console::Console con{false};
  cl::add_match_cvars(con);
  if (!setting.empty()) con.cvars().set(setting, value, ge::console::Source::local);
  return cl::match_name(f, w, [&con](const std::string& name) {
    const ge::console::Cvar* v = con.cvars().find(name);
    return v != nullptr ? v->value : std::string();
  });
}

}  // namespace

TEST(the_kind_follows_the_players_and_teams) {
  CHECK(cl::match_type(facts({}, 0)).empty());
  CHECK(cl::match_type(facts({{"a", "", false}}, 0)) == "solo");
  CHECK(cl::match_type(facts({{"a", "", false}, {"b", "", false}}, 0)) == "duel");
  CHECK(cl::match_type(facts({{"a", "red", false}, {"b", "red", false}}, 2)) == "unknown");
  CHECK(cl::match_type(facts({{"a", "", false}, {"b", "", false}, {"c", "", false}}, 0)) == "ffa");
  CHECK(cl::match_type(facts({{"a", "red", false},
                              {"b", "red", false},
                              {"c", "blue", false},
                              {"d", "blue", false},
                              {"w", "", true}},
                             2)) == "2on2");
  std::vector<cl::NamedPlayer> eight;
  eight.reserve(9);
  for (int i = 0; i < 8; i++) eight.push_back({"p" + std::to_string(i), i < 4 ? "red" : "blue"});
  CHECK(cl::match_type(facts(eight, 2)) == "4on4");
  eight.push_back({"x", "green", false});
  CHECK(cl::match_type(facts(eight, 2)) == "multiteam");
  cl::MatchFacts coop = facts({{"a", "", false}, {"b", "", false}}, 0);
  coop.deathmatch = 0;
  CHECK(cl::match_type(coop) == "coop");
  cl::MatchFacts race = facts({{"a", "", false}, {"b", "", false}}, 0);
  race.race = true;
  CHECK(cl::match_type(race) == "race");
  CHECK(cl::match_format_setting("tfduel") == "match_format_tf_duel");
  CHECK(cl::match_format_setting("unknown").empty());
}

TEST(the_template_names_a_duel_a_2on2_a_4on4_an_ffa_and_a_solo_game) {
  const cl::MatchFacts duel = facts({{"me", "", false}, {"you", "", false}}, 0);
  CHECK_MSG(named(duel) == "2026-11-20_me_vs_you_dm4_duel_pov-me", named(duel));
  const cl::MatchFacts two = facts(
      {{"bo", "blue", false}, {"me", "red", false}, {"al", "red", false}, {"cy", "blue", false}}, 2,
      1);
  CHECK(named(two) == "2026-11-20_red_vs_blue_dm4_2on2_pov-me");  // your team first
  std::vector<cl::NamedPlayer> eight;
  eight.reserve(9);
  for (int i = 0; i < 8; i++) eight.push_back({"p" + std::to_string(i), i < 4 ? "red" : "blue"});
  CHECK_MSG(named(facts(eight, 2, 5)) == "2026-11-20_blue_vs_red_dm4_4on4_pov-p5",
            named(facts(eight, 2, 5)));
  const cl::MatchFacts ffa = facts({{"me", "", false}, {"b", "", false}, {"c", "", false}}, 0);
  CHECK_MSG(named(ffa) == "2026-11-20_ffa_dm4_pov-me", named(ffa));
  CHECK_MSG(named(facts({{"me", "", false}}, 0)) == "2026-11-20_solo_dm4_pov-me",
            named(facts({{"me", "", false}}, 0)));
  cl::MatchFacts watched = duel;
  watched.players.push_back({"eye", "", true});
  watched.me = 2;
  watched.spectating = true;
  CHECK_MSG(named(watched) == "2026-11-20_me_vs_you_dm4_duel_pov-eye", named(watched));
  cl::MatchWords w;
  w.nick = "ace";
  CHECK_MSG(named(duel, w) == "2026-11-20_me_vs_you_dm4_duel_pov-ace", named(duel, w));
  CHECK(named(duel, {}, "demo_name_pov", "{date}_{time}_{mode}_{player}_{map}") ==
        "2026-11-20_09-05-07_duel_me_dm4");
  CHECK(cl::expand_match_name("%Y-%m-%d %H%Q%S %G %x %%", duel, w) == "2026-11-20 090507 qw %x %");
}

TEST(a_kind_s_own_pattern_names_it_when_set) {
  const cl::MatchFacts duel = facts({{"me", "", false}, {"you", "", false}}, 0);
  CHECK(named(duel, {}, "match_format_duel", "duel/%n - %p%v%e - [dmm%D] - [%M]") ==
        "duel/me - me_vs_you - [dmm1] - [dm4]");
  const cl::MatchFacts two = facts(
      {{"me", "red", false}, {"bo", "blue", false}, {"al", "red", false}, {"cy", "blue", false}},
      2);
  CHECK(named(two, {}, "match_format_2on2", "2on2/%n - [%k%v%l] - [%M]") ==
        "2on2/me - [me_&_al_vs_bo_&_cy] - [dm4]");
  cl::MatchFacts watched = duel;
  watched.players.push_back({"eye", "", true});
  watched.me = 2;
  watched.spectating = true;
  CHECK(named(watched, {}, "match_format_duel", "duel/%n - %p%v%e") ==
        "duel/eye(SPEC) - me_vs_you");
}

TEST(names_lose_the_characters_a_file_cannot_hold) {
  CHECK(cl::clean_match_text("a  b", false) == "a_b");
  CHECK(cl::clean_match_text("a/b:c", false) == "a_b_c");
  CHECK(cl::clean_match_text("\\tdm/x y", true) == "tdm/x y");
  const cl::MatchFacts slash = facts({{"a/b", "", false}, {"c", "", false}}, 0);
  CHECK(named(slash, {}, "match_format_duel", "duel/%n - %p%v%e - [dmm%D] - [%M]") ==
        "duel/a_b - a_b_vs_c - [dmm1] - [dm4]");  // no folder from a name
  CHECK_MSG(named(slash) == "2026-11-20_a_b_vs_c_dm4_duel_pov-a_b", named(slash));
}

TEST(the_number_is_the_first_free_in_every_extension) {
  const fs::path dir = fs::temp_directory_path() / "ge_match_name_test";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  CHECK(cl::free_match_file(dir, "m", {"qwd", "mvd"}) == "m");
  std::ofstream(dir / "m.qwd") << "x";
  std::ofstream(dir / "m_2.mvd") << "x";
  CHECK(cl::free_match_file(dir, "m", {"qwd", "mvd"}) == "m_3");
  CHECK(cl::free_match_file(dir, "m", {"qwd"}) == "m_2");
  ge::test::clear_dir(dir);
}

TEST(the_settings_are_the_classic_layer_s) {
  ge::console::Console con{false};
  cl::add_match_cvars(con);
  CHECK(con.cvars().find("match_format_duel")->layer == "classic");
  CHECK(con.cvars().find("match_format_duel")->value.empty());   // the template names it
  CHECK(con.cvars().find("demo_name_pov")->layer != "classic");  // the engine's, every game's
  CHECK(con.cvars().find("demo_name_pov")->value == "{date}_{versus}_{map}_{mode}_pov-{player}");
  CHECK(con.cvars().find("match_auto_record")->value == "0");
  CHECK(con.cvars().find("match_auto_minlength")->value == "30");
  con.cvars().set("match_name_versus", "-v-", ge::console::Source::local);
  CHECK(cl::match_words(con.cvars()).versus == "-v-");
}
