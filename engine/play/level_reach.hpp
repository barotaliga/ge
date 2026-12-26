// THE SURVEY: a level's switches, doors and exits as seen from one spot, each with the seconds it
// is away or the shut doors before it. Whoever writes a bot's list of goals reads it to pick the
// next one, and a run that gives up prints it. A game fills it from its own way search; the engine
// sorts it (`by_way`) and turns it round (`barriers`): for each shut door, how many places wait
// behind it and which switch in reach opens it.
//
// ge:summary The survey of a level from one spot: ways, shut doors, and the switches that open them
// ge:keywords level reach reachable shut-off barrier door switch trigger plan way list_reach
// ge:keywords level_reach reach_place barriers reach_text
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#pragma once

#include <array>
#include <string>
#include <vector>

namespace ge::play {

struct ReachPlace {
  std::string name;   // as the level spells it, with its number when names repeat
  std::string kind;   // "switch", "door", "exit", ...
  std::string opens;  // what it sets off, "" when nothing is known
  std::array<double, 3> at{};
  double way_s = -1;                 // how long the way takes; negative: none
  std::vector<std::string> shut_by;  // with no way: what stands between, the nearest first
};

struct Reach {
  std::vector<ReachPlace> places;
};

// The places with a way, the quickest first, then those with none, by name.
std::vector<ReachPlace> by_way(const Reach& reach);

// What shuts places off, and how many it is the FIRST thing in the way of; the most first.
struct Barrier {
  std::string name;
  int places = 0;
  std::string opened_by;  // a place with a way that opens it, "" when none is known
};
std::vector<Barrier> barriers(const Reach& reach);

}  // namespace ge::play
