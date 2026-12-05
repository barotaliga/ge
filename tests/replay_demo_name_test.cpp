// Tests: a recording's name from a template (engine/replay/demo_name.hpp). The defaults name a
// clan match from one player's view and from every player's; {versus} reads teams, a duel, a
// free-for-all and a lone player; {mode} is the game's word or read off the sides, and is not said
// twice beside {versus}; empty words fold away, [parts] with an empty word drop out, unknown words
// stay; values and the template's text become safe file names, capped; the date is told in the
// zone given; the first free stem is found beside files already there.
//
// ge:summary Tests: demo names from templates: words, versus, mode, cleaning, parts, free stem
// ge:keywords test demo-name fill_demo_name free_demo_name versus multiview pov mode
// ge:skill replay testing
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "console/cvar.hpp"
#include "console/words.hpp"
#include "replay/demo_name.hpp"
#include "replay/demo_name_defaults.hpp"

namespace gr = ge::replay;

namespace {

constexpr int64_t kNov15 = 1794732612;  // 2026-11-15 08:50:12 UTC

gr::DemoNameFacts clan_match() {
  gr::DemoNameFacts f;
  f.unix_s = kNov15;
  f.map = "e1m2";
  f.game = "qw";
  f.server = "Clan Arena #1";
  f.teams = true;
  f.pov = "nikodemus";
  // The player's side is not first: the filler puts it there.
  f.sides = {{"deathrow", {"ranger", "bj", "doom", "sarge"}},
             {"clan9", {"nikodemus", "sid", "ola", "kim"}}};
  return f;
}

#define NAMED(tmpl, facts, want)                                   \
  do {                                                             \
    const std::string got_ = gr::fill_demo_name((tmpl), (facts));  \
    CHECK_MSG(got_ == (want), "got " + got_ + ", want " + (want)); \
  } while (0)

}  // namespace

TEST(the_defaults_name_a_clan_match_from_a_player_and_from_everyone) {
  gr::DemoNameFacts f = clan_match();
  NAMED(gr::kDemoNamePov, f, std::string("2026-11-15_clan9_vs_deathrow_e1m2_4on4_pov-nikodemus"));
  f.pov.clear();  // a multiview keeps the game's order of sides
  NAMED(gr::kDemoNameMultiview, f, std::string("2026-11-15_deathrow_vs_clan9_e1m2_4on4_multiview"));
}

TEST(versus_reads_a_duel_a_free_for_all_a_lone_player_and_nobody) {
  gr::DemoNameFacts f;
  f.unix_s = kNov15;
  f.map = "dm4";
  f.pov = "me";
  f.sides = {{"you", {"you"}}, {"me", {"me"}}};
  NAMED(gr::kDemoNamePov, f, std::string("2026-11-15_me_vs_you_dm4_1on1_pov-me"));
  f.mode = "duel";  // the game's own word wins
  NAMED(gr::kDemoNamePov, f, std::string("2026-11-15_me_vs_you_dm4_duel_pov-me"));
  f.mode.clear();
  f.sides.push_back({"them", {"them"}});
  // ffa is said once, by {versus}, and {mode} folds away with its '_'.
  NAMED(gr::kDemoNamePov, f, std::string("2026-11-15_ffa_dm4_pov-me"));
  f.sides = {{"me", {"me"}}};
  NAMED(gr::kDemoNamePov, f, std::string("2026-11-15_solo_dm4_pov-me"));
  f.sides.clear();
  f.pov.clear();
  NAMED(gr::kDemoNameMultiview, f, std::string("2026-11-15_dm4_multiview"));
  CHECK(gr::demo_name_mode(f).empty());
}

TEST(a_mode_from_the_sides_is_nonn_and_unknown_without_two_teams) {
  gr::DemoNameFacts f = clan_match();
  CHECK(gr::demo_name_mode(f) == "4on4");
  f.sides[0].players.pop_back();
  CHECK(gr::demo_name_mode(f) == "3on4");
  f.sides.push_back({"third", {"x"}});
  CHECK(gr::demo_name_mode(f).empty());
  CHECK(gr::demo_name_versus(f) == "clan9_vs_deathrow_vs_third");
}

TEST(every_word_fills_and_unknown_words_stay) {
  gr::DemoNameFacts f = clan_match();
  NAMED("{year}{month}{day}-{hour}{minute}{second}_{time}", f,
        std::string("20261115-085012_08-50-12"));
  NAMED("{game}-{server}-{team}-{enemy}-{player}-{pov}", f,
        std::string("qw-Clan_Arena_1-clan9-deathrow-nikodemus-pov-nikodemus"));
  NAMED("{teams}_{nope}", f, std::string("clan9_vs_deathrow_{nope}"));
}

TEST(a_part_in_brackets_drops_out_when_a_word_in_it_is_empty) {
  gr::DemoNameFacts f = clan_match();
  NAMED("{map}[_on_{server}]", f, std::string("e1m2_on_Clan_Arena_1"));
  f.server.clear();
  NAMED("{map}[_on_{server}]", f, std::string("e1m2"));
  NAMED("{map}_{server}_{game}", f, std::string("e1m2_qw"));  // no doubled '_'
}

TEST(values_and_text_become_a_safe_file_name_capped) {
  gr::DemoNameFacts f;
  f.unix_s = kNov15;
  f.map = "maps/odd map";
  f.pov = "\x8e\x8fNiko<>|*";  // a player's coloured letters and a file system's specials
  NAMED("../{map}/x:{player}", f, std::string("maps_odd_map_x_Niko"));
  f.map = std::string(300, 'a');
  const std::string long_name = gr::fill_demo_name(gr::kDemoNamePov, f);
  CHECK(long_name.size() <= gr::kDemoNameMax);
  NAMED("", f, std::string("demo"));
  NAMED("{server}", f, std::string("demo"));
}

TEST(the_date_is_told_in_the_zone_given) {
  gr::DemoNameFacts f = clan_match();
  f.utc_offset_s = int64_t{16} * 3600;  // past midnight there
  NAMED("{date}_{time}", f, std::string("2026-11-16_00-50-12"));
  f.unix_s = 0;
  f.utc_offset_s = -3600;
  NAMED("{date}_{time}", f, std::string("1969-12-31_23-00-00"));
  const gr::DemoClock leap = gr::demo_clock(951825600, 0);
  CHECK(leap.year == 2000 && leap.month == 2 && leap.day == 29 && leap.hour == 12);
  // The local zone comes back as a whole number of minutes within a day.
  const int64_t off = gr::local_utc_offset(kNov15);
  CHECK(off % 60 == 0 && off > -86400 && off < 86400);
}

TEST(a_free_stem_takes_the_next_number_for_every_extension) {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_replay_demo_name_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  CHECK(gr::free_demo_name(dir, "m", {".ged", ".geds"}) == "m");
  std::ofstream(dir / "m.ged") << "x";
  CHECK(gr::free_demo_name(dir, "m", {".ged", ".geds"}) == "m_2");
  std::ofstream(dir / "m_2.geds") << "x";  // a series under the next name takes it too
  CHECK(gr::free_demo_name(dir, "m", {".ged", ".geds"}) == "m_3");
  CHECK(gr::free_demo_name(dir, "m", {".mvd"}) == "m");
  std::filesystem::remove_all(dir);
}

TEST(a_client_binds_both_templates_with_sound_words) {
  ge::console::Cvars cv(false);
  std::string pov, multiview = "{map}";
  gr::add_demo_name_cvars(cv, ge::console::kArchive, &pov, &multiview);
  CHECK(pov == gr::kDemoNamePov && multiview == "{map}");  // an empty field takes the default
  for (const char* name : {"demo_name_pov", "demo_name_multiview"}) {
    const ge::console::Cvar* v = cv.find(name);
    CHECK_MSG(v != nullptr, name);
    if (v != nullptr)
      CHECK_MSG(ge::console::words_fault(*v).empty(),
                std::string(name) + ": " + ge::console::words_fault(*v));
  }
  cv.set("demo_name_pov", "{player}_{map}", ge::console::Source::local);
  CHECK(pov == "{player}_{map}");
}
