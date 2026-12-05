// EVERY PLAYER'S OWN CLIENT RECORDING, WRITTEN BY THE SERVER (`sv_demo_pov 1`): for each player
// who joins over the network, the file his own program would have kept had he typed `record` as
// he connected: every packet the server sent him, as it went (header and messages), and every
// command he sent, from his move packets. One file a connection, from the first packet to the
// drop; a map change goes on in the same file, as a client's recording does.
//
// WHAT IT CAN AND CANNOT MATCH. The packets are the bytes the server built for him, so a file
// matches his own recording message for message while nothing is lost on the way. What the server
// cannot know: which of its packets never reached him (they are in this file, not in his), the
// client's clock (each record's time is the server's, a packet's put half the round trip later,
// a command's half earlier, never going back), and the low bits of his view angles (the move
// carries them as 16-bit turns). A move packet repeats the two commands before it, so the
// commands of up to two lost packets in a row are taken from the next one; a longer gap is filled
// with empty commands (`commands_unknown`), so the file's commands stay in step with its packets'
// sequences.
//
// What his program keeps for itself is left out as it leaves it out (qw_record.hpp's
// `record_packet`: the settings sheet, the node's own messages, voice). A player through the
// native node gets, as his program's recording does, every packet's players and the whole list of
// entities he sees added (qw_frame.cpp builds them). Bots and the listen server's own seat send no
// packets and get no file.
//
//   pov_sent(r, s, slot, packet, n, extra)   after each datagram to a client (qw_frame.cpp)
//   pov_move(r, s, slot, cmds, sequence)           each move packet read (qw_server.cpp)
//   pov_end(r, s, slot)                            the client dropped: the file written or kept
//
// THE FILE'S NAME is the server's `demo_name_pov` (replay/demo_name.hpp), filled when the file
// ends: the date the connection began, the sides then (teams with teamplay on, else each player),
// the map it began on and the player, so `2026-11-20_red_vs_blue_dm2_2on2_pov-niko.qwd`; `_2`, `_3`
// when taken.
//
// ge:summary Every player's own client recording, written live by the server from what it sent
// ge:keywords sv_demo_pov pov client-recording every-player per-player server-side qwd
// ge:keywords training-data commands packets byte-identical pov_sent pov_move pov_end
// ge:skill net shooter replay
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/q1/net/qw_record.hpp"

namespace shooters_edge::net {

struct QwServer;

// One finished file: its name (`demo_name_pov` filled, and the extension) and bytes.
struct PovFile {
  std::string name;
  int slot = -1;
  std::vector<uint8_t> bytes;
  int64_t packets = 0, commands = 0, commands_unknown = 0;
};

struct PovSeat {
  bool on = false;
  int userid = 0;                 // the connection the file is of
  ClientRecorder rec;             // plain, no voice: as a player's own recording on disk
  int64_t started_unix = 0;       // the server's clock when the connection began (0: none)
  std::string map, player, team;  // the map then, the player's name and team as plain letters
  double last_time = 0;           // the newest record's time (times never go back)
  uint32_t last_move = 0;         // the newest move packet's sequence (0: none yet)
  int64_t commands_unknown = 0;
  int64_t unsplit = 0;  // packets whose messages did not read: kept whole, nothing left out
};

struct PovRecorder {
  // Where the files go ("": kept in `finished` for the caller, as a lab or a test does).
  std::string dir;
  std::string name_template;  // demo_name_pov ("": its default)
  PovSeat seats[sh::kMaxClients];
  std::vector<PovFile> finished;
  int64_t files = 0, bytes = 0;
  std::vector<std::string> errors;  // files that could not be written, with the reason
};

// A datagram of `n` bytes the server sent `slot`: `extra` the messages the native node carried
// instead, added as his program adds them (empty for a classic link). Starts the file on the
// connection's first packet.
void pov_sent(PovRecorder& r, const QwServer& s, int slot, const uint8_t* packet, size_t n,
              std::span<const uint8_t> extra = {});
// A move packet of `slot` with sequence `sequence`: its three commands, the newest last.
void pov_move(PovRecorder& r, const QwServer& s, int slot, const sh::MoveCmd (&cmds)[3],
              uint32_t sequence);
// The connection of `slot` ended: its file finished (written into `dir`, or kept in `finished`),
// named from `name_template` with the sides on `s` now.
void pov_end(PovRecorder& r, const QwServer& s, int slot);

}  // namespace shooters_edge::net
