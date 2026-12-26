// WHAT CAN BE GOT TO FROM HERE, AND WHAT SHUTS OFF THE REST: the first thing to read when a level's
// plan is written, and again when a run is stuck. A game's way search fills the list: every
// trigger, switch, door and person worth a way, how long the way takes, and for one with no way
// what stands between, the nearest first. The nearest thing with a way is most likely the next
// goal; what most of the others are shut off by is what a goal has to open (`barriers`).
//
// ge:summary What a level's bot can reach from a place, and what shuts off everything else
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
