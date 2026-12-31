// THE MATCHES OF THE RECORDING BEING WATCHED, as `demo_match` lists them and jumps to them
// (shooter/demo_transport.hpp): what the recording's metadata says (demo_metadata.hpp), read whole
// the first time they are asked for.
//
// ge:summary The playing recording's matches: each one's start, map, sides and score in a line
// ge:keywords demo_match matches jump-to-match demo-metadata match-list next-match
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#pragma once

#include <vector>

#include "shooter/demo_transport.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// The matches of the recording `start` stands at the beginning of, in order; none when it cannot
// be read or its game has no words for it.
std::vector<ge::shooter::DemoMatch> demo_matches(const Demo& start);

}  // namespace shooters_edge::client
