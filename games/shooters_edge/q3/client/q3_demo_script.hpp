// A SCRIPTED QUAKE III ARENA RECORDING, written by the server messages' own writers: what the
// tests and the labs read where no pack is at hand. The recording player runs a circle among four
// resting items (each with a baseline, so they cost a snapshot nothing), another player crosses
// the room, rockets are launched, fly on a path of their own and are removed, and the server says
// a line now and then. Snapshots are deltas from two messages back, as over a real link; a
// message can be lost every so often, and the snapshots after it are deltas from an older one.
//
// ge:summary A scripted Quake III Arena recording for tests and labs, by the messages' writers
// ge:keywords q3 demo dm_68 fixture script write_q3_demo q3demoscript lost-message delta-base
// ge:skill shooter replay net testing
// ge:test tests/shooters_edge_q3_demo_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace shooters_edge::client {

struct Q3DemoScript {
  std::string map = "q3dm17";
  int protocol = 68;  // as the server info names it (0: not named)
  int snapshots = 200;
  int step_ms = 50;       // between snapshots
  int first_message = 7;  // the first block's sequence
  int lose_every = 0;     // a message lost at every this many (0: none)
  int whole_every = 0;    // a snapshot from nothing at every this many (0: only the first)
  bool seats = false;     // the two players named, one on each side of a team game
  int level_start = 0;    // the server's clock when the level began (the recording begins at 10000)
  // Deaths the server tells everyone of: from this snapshot, who, by whom, and the game's number
  // for how (its rules' means of death).
  struct Death {
    int snapshot = 0, victim = 0, killer = 0, means = 0;
  };
  std::vector<Death> deaths = {};
  // Commands the server sends with a snapshot, as `cs 6 "2"` or `scores ...`.
  std::vector<std::pair<int, std::string>> commands = {};
};

std::vector<uint8_t> write_q3_demo(const Q3DemoScript& script);
// The game's sample (`ClientModule::sample_recording`): two players of a team game for a second.
std::vector<uint8_t> q3_sample_recording();

}  // namespace shooters_edge::client
