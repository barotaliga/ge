// QUAKE III ARENA'S DEATH LINES: a cause of the level said whoever did it, one's own weapon by the
// voice, a kill with the weapon's words round the killer, "died." for the rest; the killer's
// centred line with the place under it when no teams play; and every line read back by the frag
// feed's templates into killer, weapon and victim.
//
// ge:summary Tests: Quake III Arena's death lines, the killer's centred line, the feed's templates
// ge:keywords test q3 obituary death-line you-fragged q3_death_line q3_obituaries
// ge:skill shooter testing
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_obituary.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace gc = ge::classic;
namespace cl = shooters_edge::client;

TEST(a_death_is_worded_by_how_and_whose) {
  const auto male = gc::Q3Voice::male;
  CHECK(cl::q3_death_line(gc::kQ3MeansFalling, "anna", "", false, male) == "anna cratered.");
  // A cause of the level is the same when a player is blamed.
  CHECK(cl::q3_death_line(gc::kQ3MeansLava, "anna", "bo", false, male) ==
        "anna does a back flip into the lava.");
  CHECK(cl::q3_death_line(gc::kQ3MeansRocket, "anna", "bo", false, male) == "anna ate bo's rocket");
  CHECK(cl::q3_death_line(gc::kQ3MeansRocketSplash, "anna", "bo", false, male) ==
        "anna almost dodged bo's rocket");
  CHECK(cl::q3_death_line(gc::kQ3MeansRailgun, "anna", "bo", false, male) ==
        "anna was railed by bo");
  CHECK(cl::q3_death_line(gc::kQ3MeansTelefrag, "anna", "bo", false, male) ==
        "anna tried to invade bo's personal space");
  CHECK(cl::q3_death_line(gc::kQ3MeansUnknown, "anna", "bo", false, male) ==
        "anna was killed by bo");
  CHECK(cl::q3_death_line(gc::kQ3MeansUnknown, "anna", "", false, male) == "anna died.");
}

TEST(ones_own_weapon_is_worded_by_the_voice) {
  CHECK(cl::q3_death_line(gc::kQ3MeansRocketSplash, "anna", "anna", true, gc::Q3Voice::female) ==
        "anna blew herself up.");
  CHECK(cl::q3_death_line(gc::kQ3MeansGrenadeSplash, "bo", "bo", true, gc::Q3Voice::neuter) ==
        "bo tripped on its own grenade.");
  CHECK(cl::q3_death_line(gc::kQ3MeansPlasmaSplash, "bo", "bo", true, gc::Q3Voice::male) ==
        "bo melted himself.");
  CHECK(cl::q3_death_line(gc::kQ3MeansBfgSplash, "bo", "bo", true, gc::Q3Voice::male) ==
        "bo should have used a smaller gun.");
  CHECK(cl::q3_death_line(gc::kQ3MeansRailgun, "bo", "bo", true, gc::Q3Voice::male) ==
        "bo killed himself.");
  // The kill command is a cause, not a weapon.
  CHECK(cl::q3_death_line(gc::kQ3MeansSuicide, "bo", "bo", true, gc::Q3Voice::male) ==
        "bo suicides.");
}

TEST(the_killer_reads_whom_and_where_he_stands_when_no_teams_play) {
  CHECK(cl::q3_fragged_line("anna", true, 0, false, 5) == "You fragged anna");
  CHECK(cl::q3_fragged_line("anna", false, 0, false, 5) ==
        "You fragged anna\n^41st^7 place with 5");
  CHECK(cl::q3_fragged_line("anna", false, 3, true, 2) ==
        "You fragged anna\nTied for 4th place with 2");
}

TEST(the_feed_reads_every_line_back) {
  ge::shooter::ObituaryBook book;
  cl::q3_obituaries(book);
  CHECK(book.size() > 20);
  const std::array<std::string, 2> names = {"anna", "bo"};
  const auto rocket =
      book.read(cl::q3_death_line(gc::kQ3MeansRocket, "anna", "bo", false, {}), names);
  CHECK(rocket.has_value());
  if (!rocket) return;
  CHECK(rocket->killer == "bo" && rocket->victim == "anna" && rocket->weapon == "rl");
  CHECK(rocket->kind == ge::shooter::FragKind::frag);
  const auto own = book.read(
      cl::q3_death_line(gc::kQ3MeansRocketSplash, "bo", "bo", true, gc::Q3Voice::female), names);
  CHECK(own.has_value());
  if (!own) return;
  CHECK(own->kind == ge::shooter::FragKind::self && own->victim == "bo" && own->weapon == "rl");
  const auto fall = book.read(cl::q3_death_line(gc::kQ3MeansFalling, "anna", "", false, {}), names);
  CHECK(fall.has_value());
  if (!fall) return;
  CHECK(fall->kind == ge::shooter::FragKind::world && fall->victim == "anna");
}

TEST(a_line_with_coloured_names_is_read) {
  ge::shooter::ObituaryBook book;
  cl::q3_obituaries(book);
  const std::array<std::string, 2> names = {"Willits", "^2F^7red^2o"};
  const auto o = book.read("Willits ate ^2F^7red^2o's rocket", names);
  CHECK(o.has_value());
  if (!o) return;
  CHECK_MSG(o->killer == "^2F^7red^2o" && o->victim == "Willits", o->killer + "|" + o->victim);
}

// A figure's voice is its table's `sex` line, read from the files the game screen hands over; a
// figure with no table, or no files at all, speaks as the male voice.
TEST(a_figures_voice_is_read_from_its_table) {
  const auto table = [](const char* sex) {
    std::string text = std::string("sex ") + sex + "\n";
    for (int clip = 0; clip < 25; clip++) text += "0 1 0 10\n";
    return std::vector<uint8_t>(text.begin(), text.end());
  };
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"models/players/major/animation.cfg", table("f")},
      {"models/players/orbb/animation.cfg", table("n")},
      {"models/players/sarge/animation.cfg", table("m")}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::classic::content::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp.vfs, "pak0.pak", pak, "baseq3", &error), error);
  using V = ge::classic::Q3Voice;
  CHECK(cl::q3_figure_voice("major") == V::male);  // no files handed yet
  cl::q3_read_voices_from(&sp);
  CHECK(cl::q3_figure_voice("major") == V::female && cl::q3_figure_voice("orbb") == V::neuter);
  CHECK(cl::q3_figure_voice("sarge") == V::male && cl::q3_figure_voice("nobody") == V::male);
  CHECK(cl::q3_death_line(gc::kQ3MeansRocketSplash, "Major", "Major", true,
                          cl::q3_figure_voice("major")) == "Major blew herself up.");
  cl::q3_read_voices_from(nullptr);
  CHECK(cl::q3_figure_voice("major") == V::male);
}
