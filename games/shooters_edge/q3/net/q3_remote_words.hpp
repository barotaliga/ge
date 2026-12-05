// The joined window's console words about its connection to a Quake III Arena server.
//
// `configstrings` lists what the server's game state and its later commands set, numbered;
// `clientinfo` says how far the join has come, the server and the player's own info;
// `fs_referencedlist` names the packs the level is played out of. Each says so when the window
// is on no such server.
//
// ge:summary Quake III Arena's joined window: configstrings, clientinfo, fs_referencedlist
// ge:keywords q3 remote console words configstrings clientinfo fs_referencedlist packs
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <string>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"

namespace shooters_edge::net {

// The lines each word prints, apart from the console for a test to read.
std::vector<std::string> q3_remote_strings(const Remote& r);
std::vector<std::string> q3_remote_client_info(const Remote& r);
std::vector<std::string> q3_remote_packs_read(const Remote& r);

void add_q3_remote_words(ge::console::Console& con, Remote& r);

}  // namespace shooters_edge::net
