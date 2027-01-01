// Tests: the demo list's facts from the standard's own examples and from a file of two matches.
//
// ge:summary Tests: metadata shown as the demo list's facts: the match picked, watchers, unknowns
// ge:keywords test demo-metadata recording-facts shown_match spectator scoreboard
// ge:skill replay testing
// ge:test tests/replay_metadata_facts_test.cpp
#include "replay/metadata_facts.hpp"

#include <string>

#include "check.hpp"

namespace md = ge::replay::metadata;

namespace {

md::Demo demo(const std::string& rest) {
  md::Metadata m;
  std::string error;
  if (!md::read_metadata(
          R"({"format":"demo-metadata","version":"1.0","filename":"a","game":"quakeworld",)" + rest,
          m, error))
    ge::test::fail("demo", 0, error);
  return m.demos.at(0);
}

}  // namespace

TEST(the_last_match_played_to_its_end_is_shown) {
  const md::Demo d = demo(R"("start":"2004","duration_ms":9,
    "recording":{"type":"mvd","seen_by":[2]},
    "players":[{"id":1,"name":"a","colors":[4,13]},{"id":2,"name":"b"},
      {"id":3,"name":"w","present":[{"from_ms":0,"to_ms":9,"as":"spectator"}]}],
    "matches":[
      {"map":"dm4","end":"limit"},
      {"map":"dm6","mode":"duel","end":"limit","teams":[],"players":[
        {"player":1,"score":-2,"deaths":3,"played_ms":600000},{"player":2}]},
      {"map":"dm2","end":"aborted"}]})");
  const ge::replay::RecordingFacts f = md::facts_of(d);
  CHECK(f.map == "dm6" && f.mode == "duel" && f.format == "mvd" && f.recorder == "b");
  CHECK(f.start_s == 1072915200 && f.duration_ms == 9 && !f.teamplay);
  CHECK(f.players.size() == 3);
  if (f.players.size() != 3) return;
  CHECK(f.players[0].score == -2 && f.players[0].minutes == 10 && f.players[0].bottom == 13);
  CHECK(f.players[1].score == ge::replay::kNoFigure && !f.players[1].spectator);
  CHECK(f.players[2].name == "w" && f.players[2].spectator);
}

TEST(a_watchers_ping_is_the_one_of_the_match_shown) {
  // The last stretch he watched that reaches into the match; one after it says nothing of it.
  const md::Demo d = demo(R"("players":[{"id":1,"name":"a"},
      {"id":2,"name":"w","present":[{"from_ms":0,"to_ms":200,"as":"spectator","ping_ms":90},
        {"from_ms":300,"to_ms":500,"as":"spectator","ping_ms":38},
        {"from_ms":600,"to_ms":700,"as":"spectator","ping_ms":12}]},
      {"id":3,"name":"x","present":[{"from_ms":0,"to_ms":700,"as":"spectator"}]}],
    "matches":[{"map":"dm6","start_ms":100,"end_ms":600,"players":[{"player":1,"ping_ms":25}]}]})");
  const ge::replay::RecordingFacts f = md::facts_of(d);
  CHECK(f.players.size() == 3);
  if (f.players.size() != 3) return;
  CHECK(f.players[0].ping == 25 && f.players[1].ping == 38);
  CHECK(f.players[2].ping == ge::replay::kNoFigure);
}

TEST(a_demo_that_says_nothing_gives_nothing) {
  const ge::replay::RecordingFacts f = md::facts_of(demo(R"("maps":["dm1"]})"));
  CHECK(f.map == "dm1" && f.start_s == 0 && f.duration_ms == -1 && f.players.empty());
}
