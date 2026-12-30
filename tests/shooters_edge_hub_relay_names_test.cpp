// games/shooters_edge/hub/relay_names.hpp: the QuakeWorld relays' recording names read into the
// hub's mode, sides, map and date; a duel and its kinds as 1on1; both date spellings; a name of
// another shape refused; the game a recording's ending names.
//
// ge:summary Test: the relays' recording names (mode, sides, map, date)
// ge:keywords test shooters-edge hub relay-demos mvd demo-name duel sides map date
// ge:skill net testing
#include "shooters_edge/hub/relay_names.hpp"

#include "check.hpp"

using ge::hub::RelayDemoRow;
using shooters_edge::hub::recording_game;
using shooters_edge::hub::relay_demo_name;

TEST(team_match_read) {
  RelayDemoRow r;
  CHECK(relay_demo_name("4on4_red_vs_blue[dm3]20261019-1608.mvd", r));
  CHECK(r.game == "q1" && r.mode == "4on4");
  CHECK(r.map == "dm3");
  CHECK(r.sides.size() == 2 && r.sides[0] == "red" && r.sides[1] == "blue");
  CHECK(r.time_s == 1792426080);  // 2026-10-19 16:08 UTC
}

TEST(duel_kinds_and_short_date) {
  RelayDemoRow r;
  CHECK(relay_demo_name("duel_midair_milton_vs_bps[aerowalk]261019-2210_2.mvd", r));
  CHECK(r.mode == "1on1");
  CHECK(r.map == "aerowalk");
  CHECK(r.sides.size() == 2 && r.sides[0] == "milton" && r.sides[1] == "bps");
  CHECK(r.time_s == 1792426080 + 6 * 3600 + 2 * 60);
}

TEST(one_side_and_no_date) {
  RelayDemoRow r;
  CHECK(relay_demo_name("ffa_several[dm6].mvd", r));
  CHECK(r.mode == "ffa");
  CHECK(r.sides.size() == 1 && r.sides[0] == "several");
  CHECK(r.time_s == 0);
}

TEST(other_shapes_refused) {
  RelayDemoRow r;
  CHECK(!relay_demo_name("mygame.mvd", r));
  CHECK(!relay_demo_name("nounderscore[dm2]20261019-1608.mvd", r));
}

TEST(an_ending_names_its_game) {
  CHECK(recording_game("a.qwd") == "q1" && recording_game("a.b.dm2") == "q2");
  CHECK(recording_game("match.dm_68.gz") == "q3");
  CHECK(recording_game("beach.dm_60") == "rtcw" && recording_game("escape1.dm_49.gz") == "rtcw");
  CHECK(recording_game("a.dm_48").empty() && recording_game("dem").empty());
  for (const std::string& end : shooters_edge::hub::recording_endings())
    CHECK_MSG(!recording_game("a" + end).empty(), end);
}
