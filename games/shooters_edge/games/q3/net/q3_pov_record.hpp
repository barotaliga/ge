// EVERY PLAYER'S OWN CLIENT RECORDING, WRITTEN BY THE QUAKE III ARENA SERVER (`sv_demo_pov 1`):
// for each connection, the `.dm_68` its client keeps when it records from the start: from the
// message carrying its game state on, every message the server sent it as one block (the
// message's sequence, its length, the message as it was before the channel masked it, which is
// the client's message once unmasked), and the end mark (two words of -1) when it goes. A
// message sent in pieces is one block, as the client joins it. The game's client recording holds
// no commands, so the file is the messages alone. With nothing lost each block is the client's own
// byte for byte; a message that never reached him is in the server's file and not in his.
//
// THE FILE'S NAME is the server's `demo_name_pov` (replay/demo_name.hpp), as QuakeWorld's: when
// the connection began, the map, the players in the game as it ends (their teams in a team game)
// and whose view it is.
//
//   q3_pov_attach(r, end)        the recorder put on a started server end's hooks
//   q3_pov_take(r, path)         the next packed file for the demo master
//
// ge:summary Every player's own Quake III Arena client recording (.dm_68), written by the server
// ge:keywords sv_demo_pov pov client-recording every-player per-player server-side dm_68 q3
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q3_pov_record_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/pov_files.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"

namespace shooters_edge::net {

struct Q3PovSeat {
  bool on = false;
  // What the file's name is filled from (demo_name_pov): when it began, the map, whose it is.
  int64_t started_unix = 0;
  std::string map, player;
  std::vector<uint8_t> bytes;
  int64_t blocks = 0;
};

struct Q3PovRecorder {
  bool on = false;  // sv_demo_pov: a connection's file begins only while it is set
  client::PovFiles files;
  std::vector<Q3PovSeat> seats;
  const Q3ServerEnd* end = nullptr;       // the server end attached (its players name the files)
  std::function<std::string()> map_name;  // the level's name for the files; unset: "map"
  std::function<int64_t()> unix_time;     // the date in the files' names; unset: none
};

void q3_pov_attach(Q3PovRecorder& r, Q3ServerEnd& end);
// Every file still being written ended (the server going away).
void q3_pov_end_all(Q3PovRecorder& r);
bool q3_pov_take(Q3PovRecorder& r, std::string& path);

}  // namespace shooters_edge::net
