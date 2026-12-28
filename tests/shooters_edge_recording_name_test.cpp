// games/shooters_edge/classic/content/recording_name.hpp: what a recording's file name says of its
// match, in the shapes the recorders in use write and in our own.
//
// ge:summary Test: a recording's file name read into its map, mode, sides, day and recorder
// ge:keywords test recording-name facts_from_name file-name demo-name sides map mode day
// ge:skill replay testing
#include "check.hpp"
#include "shooters_edge/classic/content/recording_name.hpp"

TEST(a_recorders_names_are_read) {
  ge::replay::RecordingFacts f;
  CHECK(ge::classic::facts_from_name("4on4_red_vs_blue[dm3]20261019-1608.mvd", f));
  CHECK(f.map == "dm3" && f.mode == "4on4" && f.start_s > 0);
}

TEST(our_own_names_are_read_too) {
  ge::replay::RecordingFacts f;
  CHECK(ge::classic::facts_from_name("2026-10-19_red_vs_dark_blue_dm3_4on4_pov-ada.mvd", f));
  CHECK(f.teams.size() == 2 && f.teams[1].name == "dark_blue" && f.map == "dm3");
  CHECK(f.mode == "4on4" && f.recorder == "ada" && f.start_s > 0);
  CHECK(!ge::classic::facts_from_name("mygame.mvd", f));
}
