// Tests: a demo's file name from a template (engine/replay/demo_name.hpp): the date and time in
// the facts' local time, the sides with the player's first, versus in a team game, a duel, an
// ffa and alone, pov and multiview, parts in brackets dropped when a word is empty, unknown words
// kept, values cleaned, the cap, and a taken name numbered.
//
// ge:summary Tests: a demo's file name from a template, cleaned, capped and made unique
// ge:keywords test demo-name fill_demo_name free_demo_name demo_name_pov demo_name_multiview
// ge:skill replay testing
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "check.hpp"
#include "console/cvar.hpp"
#include "replay/demo_name.hpp"

namespace rp = ge::replay;

namespace {

// 1998-08-07 21:30:05 UTC.
constexpr int64_t kWhen = 902525405;

rp::DemoNameFacts clan_fight() {
  rp::DemoNameFacts f;
  f.unix_s = kWhen;
  f.map = "e1m2";
  f.game = "qw";
  f.mode = "4on4";
  f.server = "Pub #1";
  f.teams = true;
  f.sides = {{"deathrow", {"ann", "bob"}}, {"clan9", {"Nikodemus", "cid"}}};
  f.pov = "nikodemus";
  return f;
}

}  // namespace

TEST(the_defaults_name_a_clan_fight_as_asked) {
  rp::DemoNameFacts f = clan_fight();
  CHECK_MSG(rp::fill_demo_name(rp::kDemoNamePov, f) ==
                "1998-08-07_clan9_vs_deathrow_e1m2_4on4_pov-nikodemus",
            rp::fill_demo_name(rp::kDemoNamePov, f));
  f.pov.clear();  // every player: the sides as given
  CHECK_MSG(rp::fill_demo_name(rp::kDemoNameMultiview, f) ==
                "1998-08-07_deathrow_vs_clan9_e1m2_4on4_multiview",
            rp::fill_demo_name(rp::kDemoNameMultiview, f));
}

TEST(every_word_fills) {
  rp::DemoNameFacts f = clan_fight();
  f.utc_offset_s = 2 * 3600;  // local time two hours east: past midnight, the next day
  f.unix_s = kWhen + 2 * 3600;
  CHECK_MSG(rp::fill_demo_name("{date}_{time}", f) == "1998-08-08_01-30-05",
            rp::fill_demo_name("{date}_{time}", f));
  CHECK(rp::fill_demo_name("{year}{month}{day}-{hour}{minute}{second}", f) == "19980808-013005");
  CHECK(rp::fill_demo_name("{game}-{mode}-{server}", f) == "qw-4on4-Pub_1");
  CHECK(rp::fill_demo_name("{team}_{enemy}_{player}_{pov}", f) ==
        "clan9_deathrow_nikodemus_pov-nikodemus");
  CHECK(rp::fill_demo_name("{teams}", f) == "clan9_vs_deathrow");
  CHECK(rp::fill_demo_name("{unknown}_{map}", f) == "{unknown}_e1m2");  // kept as written
}

TEST(versus_without_teams) {
  rp::DemoNameFacts f;
  f.unix_s = kWhen;
  f.map = "dm4";
  f.pov = "bob";
  f.sides = {{"ann", {"ann"}}, {"bob", {"bob"}}};
  CHECK(rp::fill_demo_name("{versus}", f) == "bob_vs_ann");  // the player first
  f.sides.push_back({"cid", {"cid"}});
  CHECK(rp::fill_demo_name("{versus}_{map}", f) == "ffa_dm4");
  f.sides = {{"bob", {"bob"}}};
  CHECK(rp::fill_demo_name("{versus}", f) == "solo");
  f.sides.clear();
  CHECK(rp::fill_demo_name(rp::kDemoNameMultiview, f) == "1998-08-07_dm4_multiview");
}

TEST(a_bracketed_part_goes_when_a_word_in_it_is_empty) {
  rp::DemoNameFacts f = clan_fight();
  CHECK(rp::fill_demo_name("{map}[_{mode}][_on-{server}]", f) == "e1m2_4on4_on-Pub_1");
  f.mode.clear();
  f.server.clear();
  CHECK(rp::fill_demo_name("{map}[_{mode}][_on-{server}]", f) == "e1m2_2on2");  // by the sides
  f.pov = "nobody";  // a player on no side: no team, no enemy
  CHECK(rp::fill_demo_name("{map}[_{team}_vs_{enemy}]", f) == "e1m2");
}

// With no mode word from the game, the sides' sizes say it; with no sides it drops out whole.
TEST(the_mode_is_read_off_the_sides_when_the_game_gives_none) {
  rp::DemoNameFacts f;
  f.unix_s = kWhen;
  f.map = "dm2";
  f.teams = true;
  f.sides = {{"red", {"a", "b", "c", "d"}}, {"blue", {"e", "f", "g", "h"}}};
  CHECK(rp::fill_demo_name(rp::kDemoNameMultiview, f) ==
        "1998-08-07_red_vs_blue_dm2_4on4_multiview");
  f.sides[1].players.pop_back();
  CHECK(rp::fill_demo_name("{mode}", f) == "4on3");
  f.teams = false;
  f.sides = {{"ann", {"ann"}}, {"bob", {"bob"}}};
  CHECK(rp::fill_demo_name("{mode}", f) == "1on1");
  f.sides.push_back({"cid", {"cid"}});
  CHECK(rp::fill_demo_name("{mode}", f) == "ffa");
  f.sides.clear();
  CHECK(rp::fill_demo_name(rp::kDemoNameMultiview, f) == "1998-08-07_dm2_multiview");
}

TEST(names_are_cleaned_and_capped) {
  CHECK(rp::demo_name_part("  The Clan: <9>/x ") == "The_Clan_9_x");
  CHECK(rp::demo_name_part("../..") == "");
  CHECK(rp::demo_name_part("a.b-c") == "a.b-c");
  rp::DemoNameFacts f = clan_fight();
  f.map = "";
  CHECK(rp::fill_demo_name("{map}__x/y:{map}", f) == "x_y");
  CHECK(rp::fill_demo_name("{map}", f) == "demo");
  f.map = std::string(300, 'm');
  CHECK(rp::fill_demo_name("{map}", f).size() == rp::kDemoNameMost);
}

TEST(a_taken_name_is_numbered) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_replay_demo_name_test";
  fs::remove_all(dir);
  fs::create_directories(dir);
  constexpr std::string_view exts[] = {".ged", ".geds"};
  CHECK(rp::free_demo_name(dir, "m", exts) == "m");
  std::ofstream(dir / "m.ged") << "x";
  std::ofstream(dir / "m_2.geds") << "x";
  CHECK(rp::free_demo_name(dir, "m", exts) == "m_3");
  fs::remove_all(dir);
}

TEST(both_settings_register_with_their_defaults) {
  ge::console::Cvars cvars;
  std::string pov, multi;
  rp::add_demo_name_cvars(cvars, ge::console::kArchive, &pov, &multi);
  CHECK(cvars.find("demo_name_pov") != nullptr && pov == rp::kDemoNamePov);
  CHECK(cvars.find("demo_name_multiview") != nullptr && multi == rp::kDemoNameMultiview);
  cvars.set("demo_name_pov", "{map}_{pov}", ge::console::Source::local);
  CHECK(pov == "{map}_{pov}");
}
