// EVERY PLAYER'S OWN CLIENT RECORDING, WRITTEN BY THE QUAKE II SERVER (`sv_demo_pov 1`): for each
// connection, the `.dm2` its client keeps when it records from its first packet: every in-band
// payload the server sent it as one block (a length, the payload; keep-alives with no payload left
// out, as the client leaves them out), and the end mark (-1) when it goes. What is ours in them is
// hidden in stuffed comments, as our client's `record` hides it (q2_demo_hidden.hpp), so any
// Quake II program plays the file. A client recording of this protocol holds no commands, so the
// file is the packets alone. With nothing lost each block is the client's own byte for byte; a
// payload that never reached him is in the server's file but not in his.
//
// THE FILE'S NAME is the server's `demo_name_pov` (replay/demo_name.hpp), as QuakeWorld's: when
// the connection began, the map, the players in the game as it ends (each his own side) and whose
// view it is.
//
// Written for clients of protocol 34 on the classic channel. A later protocol's payloads are not
// protocol 34's blocks (its client turns them into them, q2_proto_in.hpp), and a link the native
// node carries gets entities its client adds itself: those connections get no file.
//
//   q2_pov_set(s, on, dir)        `sv_demo_pov` (the server core's): files into `dir`, or off
//   q2_pov_sent(s, slot, payload) after each datagram to a client: its payload
//   q2_pov_end(s, slot)           the connection gone: its file written and queued
//   q2_pov_take(s, path)          the next packed file for the demo master
//
// ge:summary Every player's own Quake II client recording (.dm2), written live by the server
// ge:keywords sv_demo_pov pov client-recording every-player per-player server-side dm2 q2
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_pov_record_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/pov_files.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"

namespace shooters_edge::net {

struct Q2PovSeat {
  bool on = false;
  int userid = -1;
  // What the file's name is filled from (demo_name_pov): when it began, the map, whose it is.
  int64_t started_unix = 0;
  std::string map, player;
  std::vector<uint8_t> bytes;
  int64_t blocks = 0;
  std::unique_ptr<client::Demo> reader;  // the payloads read, for where their messages lie
};

struct Q2PovRecorder {
  bool on = false;  // off: no new file begins (the ones finished are still due)
  client::PovFiles files;
  Q2PovSeat seats[sh::kMaxClients];
};

// On: each connection's file begun from its first packet, going into `dir` ("": kept in memory).
// Off: each open file ended.
void q2_pov_set(Q2NetServer& s, bool on, const std::string& dir);
void q2_pov_sent(Q2NetServer& s, int slot, std::span<const uint8_t> payload);
void q2_pov_end(Q2NetServer& s, int slot);
bool q2_pov_take(Q2NetServer& s, std::string& path);

}  // namespace shooters_edge::net
