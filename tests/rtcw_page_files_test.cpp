// games/shooters_edge/games/rtcw/client/rtcw_page_files.cpp: what a hub's page fetches to play one
// of Return to Castle Wolfenstein's recordings: a match's own gear, calls and status bar and none
// of the campaign's, the campaign's and none of the match's, each character's folder and his
// voice's, and the character the game falls back on.
//
// ge:summary Test: the files a page needs for Return to Castle Wolfenstein, by program
// ge:summary and character
// ge:keywords test rtcw rtcw_page_files page_files recorded basics match campaign characters
// ge:skill shooter net testing
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"

namespace cl = shooters_edge::client;

namespace {

bool holds(const std::vector<std::string>& names, std::string_view n) {
  return std::ranges::find(names, n) != names.end();
}

std::vector<std::string> named(std::initializer_list<const char*> figures,
                               std::string_view map = {}) {
  const auto s = std::make_unique<cl::DemoState>();
  s->map = map;
  std::copy(figures.begin(), figures.end(), s->figure_keys.begin());
  std::vector<std::string> out;
  cl::kRtcwPageFiles.recorded(*s, out);
  return out;
}

}  // namespace

TEST(the_games_row_is_on_its_adapter_and_its_words_go_along_whole) {
  CHECK(cl::rtcw_adapter().page_files == &cl::kRtcwPageFiles);
  std::vector<std::string> names;
  cl::game_basics(cl::rtcw_adapter(), names);
  for (const char* words : {"scripts/", "sound/scripts/", "text/", "fonts/"})
    CHECK_MSG(holds(names, words), words);
  CHECK(holds(names, "models/weapons2/") && holds(names, "sound/weapons/"));
}

TEST(a_match_names_its_own_gear_and_each_character_with_his_voice) {
  const std::vector<std::string> names =
      named({"multi", "multi_axis/redsoldier1/redsoldier1", "", "multi/bluemedic1/bluemedic1"});
  CHECK(holds(names, "models/multiplayer/") && holds(names, "sound/multiplayer/"));
  CHECK(holds(names, "ui_mp/hud.menu") && !holds(names, "ui/hud.menu"));
  CHECK(holds(names, "models/players/multi_axis/") && holds(names, "sound/player/multi_axis/"));
  CHECK(holds(names, "models/players/multi/"));
  CHECK(holds(names, "sound/player/bj2/"));  // the voice of one without his own
  CHECK(!holds(names, "models/players//"));  // a row nobody has yet names nothing
}

TEST(the_campaign_names_its_own_bar_and_no_match_gear) {
  const std::vector<std::string> names = named({"single", "infantryss/default/default"});
  CHECK(holds(names, "ui/hud.menu") && !holds(names, "ui_mp/hud.menu"));
  CHECK(!holds(names, "models/multiplayer/"));
  CHECK(holds(names, "models/players/infantryss/") && holds(names, "sound/player/infantryss/"));
  CHECK(holds(names, "models/players/bj2/"));
}

// A level's spoken lines are heard by names its recording never turns into files.
TEST(a_campaigns_level_brings_the_lines_spoken_in_it) {
  const std::vector<std::string> level = named({"single"}, "escape1");
  CHECK(holds(level, "sound/scenaric/escape1/") && holds(level, "sound/scenaric/general/"));
  CHECK(holds(named({"single"}, "cutscene6"), "sound/scenaric/cs6/"));
  CHECK(!holds(named({"multi"}, "mp_beach"), "sound/scenaric/mp_beach/"));
  CHECK(!holds(named({"single"}), "sound/scenaric//"));  // before the level is known
}

// Nobody knows who will join a match being played: both sides' men and the match's gear go along.
TEST(a_live_match_has_both_sides_and_the_matchs_gear_before_anyone_is_in_it) {
  const auto men = cl::kRtcwPageFiles.figures;
  for (const char* n : {"models/players/multi/", "models/players/multi_axis/"})
    CHECK_MSG(std::ranges::find(men, n) != men.end(), n);
  const auto live = cl::kRtcwPageFiles.match;
  for (const char* n : {"models/multiplayer/", "sound/multiplayer/", "ui_mp/hud.menu"})
    CHECK_MSG(std::ranges::find(live, n) != live.end(), n);
  CHECK(std::ranges::find(live, "ui/hud.menu") == live.end());
}

// The guns on their stands, the barrels, the doors' and the breaking walls' sounds are named by no
// map: a recording lists the ones its server took up, a live match's page has to bring them all.
TEST(a_live_match_brings_what_a_map_places_without_naming_its_file) {
  const auto live = cl::kRtcwPageFiles.match;
  const auto heard = cl::kRtcwPageFiles.heard;
  const std::vector<std::string> recorded = named({"multi"}, "mp_assault");
  for (const char* n :
       {"models/mapobjects/weapons/", "models/furniture/barrel/", "models/furniture/chair/"}) {
    CHECK_MSG(std::ranges::find(live, n) != live.end(), n);
    CHECK_MSG(!holds(recorded, n), n);
  }
  for (const char* n : {"sound/movers/", "sound/world/glassbreak.wav", "sound/props/chair/",
                        "sound/scenaric/assault/big_gate2.wav"}) {
    CHECK_MSG(std::ranges::find(heard, n) != heard.end(), n);
    CHECK_MSG(!holds(recorded, n), n);
  }
  CHECK(std::ranges::find(heard, "sound/multiplayer/") != heard.end());  // the calls and blasts
}
