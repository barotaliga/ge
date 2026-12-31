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
// OUR OWN CLIENT'S CLOCK (kGeClock). A server writing these files offers the bit, and our client
// sends with each move the moments it took in each packet and made each command by its own clock
// (clc::ge_clock), until a packet of its that carried them is acknowledged. Then the server holds
// each packet back until the client names it, writes it at the client's time, leaves out the ones
// the client never named (lost on the way) and writes each command at the time the client made it:
// the file is the client's own, byte for byte, times and losses too. A packet still unnamed when
// the connection ends is one the client never kept. A classic client sends no clock, and its file
// is the server's estimate as above; so is ours while it has sent none (`late`).
//
// What his program keeps for itself is left out as it leaves it out (qw_record.hpp's
// `record_packet`: the settings sheet, the node's own messages, voice). A player through the
// native node gets, as his program's recording does, every packet's players and the whole list of
// entities he sees added (qw_frame.cpp builds them). Bots and the listen server's own seat send no
// packets and get no file.
//
//   pov_sent(r, s, slot, packet, n, extra)   after each datagram to a client (qw_frame.cpp)
//   pov_move(r, s, slot, cmds, sequence)           each move packet read (qw_server.cpp)
//   pov_clock(r, s, slot, first, notes)            a clock message read (qw_server.cpp)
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
// ge:keywords client-clock pov_clock lost-packets
// ge:skill net shooter replay
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/demos/demo_done.hpp"
#include "shooters_edge/client/demos/pov_files.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"

namespace shooters_edge::net {

struct QwServer;

// One finished file: its name (`demo_name_pov` filled, and the extension) and bytes.
struct PovFile {
  std::string name;
  int slot = -1;
  std::vector<uint8_t> bytes;
  int64_t packets = 0, commands = 0, commands_unknown = 0;
  int64_t lost = 0;  // packets the client's clock said never came (left out)
  int64_t late = 0;  // packets written at the server's estimate while a clock was awaited
  bool clocked = false;
};

// A packet held back until the client's clock names it.
struct PovHeld {
  uint32_t seq = 0;
  uint8_t header[8] = {};
  std::vector<uint8_t> payload;
  std::vector<std::pair<size_t, size_t>> messages;
  double estimate = 0;  // the server's time for it, should no clock come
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
  // The client's clock (kGeClock): packets held, the commands read by sequence, the next note's
  // number, whether any note came.
  bool clocked = false;
  bool clock_seen = false;
  std::deque<PovHeld> held;
  sh::MoveCmd cmd_of[64] = {};
  uint32_t cmd_seq[64] = {};
  uint32_t newest_move = 0;
  uint32_t clock_next = 0;
  int64_t lost = 0, late = 0;
};

struct PovRecorder {
  // Where the files go ("": kept in `finished` for the caller, as a lab or a test does).
  std::string dir;
  std::string name_template;  // demo_name_pov ("": its default)
  PovSeat seats[sh::kMaxClients];
  std::vector<PovFile> finished;
  int64_t files = 0, bytes = 0;
  std::vector<std::string> errors;  // files that could not be written, with the reason
  // Each file written, packed as `.ged` beside it for the demo master (ServerGame::recording_done);
  // a file the pack refuses gets its line in `errors`.
  client::DemoDone done;
  std::vector<client::PovLeft> left;  // who has just gone (client/demos/pov_files.hpp)
};

// A datagram of `n` bytes the server sent `slot`: `extra` the messages the native node carried
// instead, added as his program adds them (empty for a classic link). Starts the file on the
// connection's first packet.
void pov_sent(PovRecorder& r, const QwServer& s, int slot, const uint8_t* packet, size_t n,
              std::span<const uint8_t> extra = {});
// A move packet of `slot` with sequence `sequence`: its three commands, the newest last.
void pov_move(PovRecorder& r, const QwServer& s, int slot, const sh::MoveCmd (&cmds)[3],
              uint32_t sequence);
// A clock message of `slot`: notes numbered from `first` (its low 16 bits), oldest first.
void pov_clock(PovRecorder& r, const QwServer& s, int slot, uint16_t first,
               std::span<const ClockNote> notes);
// The recorder attached to the server (null: detached), the clock offered in its server info.
void pov_attach(QwServer& s, PovRecorder* r);
// The connection of `slot` ended: its file finished (written into `dir`, or kept in `finished`),
// named from `name_template` with the sides on `s` now.
void pov_end(PovRecorder& r, const QwServer& s, int slot);

}  // namespace shooters_edge::net
