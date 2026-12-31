// The joined window's console words about its connection to a Quake III Arena server.
//
// `configstrings` lists what the server's game state and its later commands set, numbered;
// `clientinfo` says how far the join has come, the server and the player's own info;
// `fs_referencedlist` names the packs the level is played out of. Each says so when the window
// is on no such server.
//
// And the servers looked for from the console, joined or not, on a socket of its own: `ping
// <server>` asks one, `localservers` the LAN (the game's four ports), `globalservers <master>
// <protocol> [words]` the master numbered in `sb_masters` (counted from 0). Each server that
// answers is a line as it comes ("<address> <ping> ms <players>/<slots> <map> <name>"); one
// slower than `cl_maxping` (800 ms) is left out; the last line counts them. A sweep typed again
// starts over; a join leaves it running.
//
// ge:summary Quake III Arena's console words: configstrings, clientinfo, packs, servers looked for
// ge:keywords q3 remote console words configstrings clientinfo fs_referencedlist packs
// ge:keywords localservers globalservers ping cl_maxping server-sweep
// ge:keywords q3_own_server_line addbot botlist forceteam hostline
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <string>
#include <vector>

#include "console/console.hpp"
#include "net/server_list.hpp"
#include "net/transport.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

// The lines each word prints, apart from the console for a test to read.
std::vector<std::string> q3_remote_strings(const Remote& r);
std::vector<std::string> q3_remote_client_info(const Remote& r);
std::vector<std::string> q3_remote_packs_read(const Remote& r);

// Servers looked for from the console.
struct Q3Sweep {
  ge::net::Transport own;
  ge::net::Transport* link = nullptr;  // the socket to ask over instead (a test's)
  bool opened = false;
  bool on = false;
  int max_ping_ms = 800;
  ge::net::ServerList list;
  std::vector<bool> told;              // per entry: its line said
  uint64_t master_addresses_told = 0;  // the masters' servers already counted aloud
};

// Start looking: `lan` broadcast to the game's ports, `masters` asked for their lists, `servers`
// asked each. False, and `why`, when no socket opens.
bool q3_sweep_start(Q3Sweep& s, bool lan, const std::vector<ge::net::Address>& masters,
                    const std::vector<ge::net::Address>& servers, int64_t now_us, std::string& why);
// Answers since the last frame, a line each into `said`; the count once every one is in.
void q3_sweep_step(Q3Sweep& s, int64_t now_us, std::vector<std::string>& said);

void add_q3_remote_words(ge::console::Console& con, Remote& r);
// A word of the game's own server console typed in the window (`addbot sarge 4`, `botlist`,
// `forceteam`, the ban list, `timelimit 7` and the game's other settings, `map_restart`) while the
// server joined is the one this machine started: run on that server's console through `hostline`,
// as a game hosted in the window hears it. False: another word, or another server, and the line
// goes on to the server as a player's.
bool q3_own_server_line(Remote& r, const std::string& line);

}  // namespace shooters_edge::net
