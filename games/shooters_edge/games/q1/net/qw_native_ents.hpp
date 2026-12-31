// ENTITIES ON THE NATIVE PROTOCOL (M18x slice 3): a client that joined our QuakeWorld server
// through the node (net/native.hpp) is sent the world's entities as the engine's replication
// snapshots (net/replicate.hpp) on the node's own channels, in place of the classic packet
// entities: each entity a row of quantized fields, deltas against the snapshot the client acked,
// interest from the same sight the classic frame uses (`visible_entities`), the stalest rows first
// when a snapshot is full. The client reads the newest snapshot into the same entity list the
// classic frame fills, so what is drawn never knows which road the entities came by.
//
// THE ROW is an entity's whole classic state: its number, model, frame, colour map, skin, effects,
// transparency, scale, tint (three bytes in one field), place on the classic eighth of a unit over
// +-16384 and its angles in 16 bits each, so every value the classic codec carries comes through.
//
// THE PLAYERS (slice 3's end) ride the same snapshots: each other player a row numbered by his
// entity (his slot + 1), his angles his move's view, beside them his velocity, the time since his
// last move, that move's milliseconds and axes and his flags (dead, gibbed, on the ground, solid,
// his move type), which mark the row a player's. Interest is the classic frame's: a player the
// client would be sent a playerinfo of. His own state and the player he tracks stay on the classic
// frame's playerinfo, in step with the moves his prediction starts from (svc ge_moved). The
// client sets each as his playerinfo would (his time the snapshot's arrival) and writes them into
// the recording as playerinfo, so what is drawn never knows the road.
//
// THE PACE is the classic frame's: a client is sent a snapshot only in a server frame that sent
// him his classic frame (one goes when a packet of his came in since the last, and his rate lets
// it), so under a slow, lossy link the node sends no more often than the classic stream would.
//
// THE MOVES (slice 4) are the replication's inputs: each one the classic move (its milliseconds,
// view on the classic 16-bit angles, the three axes, buttons, impulse) with the sequence of the
// classic packet it belongs to and the newest server frame the client had then (its low 16 bits:
// the server widens them by its own count), every input message carrying the last three, as a
// classic packet carries its three, so two lost in a row cost nothing. The snapshots' acks ride
// them. The server takes them as they come (no buffer: the classic move's own speed and skew
// checks guard the clock) and runs them through the same loop as the classic moves, under their
// classic sequences; a client whose moves came this way has its classic moves ignored, so each
// move is run once. The server tells it, in each datagram, the newest move the frame has run
// (svc ge_moved), and the client predicts from there.
//
//   server: native_ents_start(e, node) once the tunnel is up; after the tunnel's update
//           native_ents_receive(e, moves); after the frame native_ents_frame(e, s)
//   client: native_ents_join(e, node, peer) once the tunnel joins; each tick native_ents_tick(e),
//           native_ents_move(e, move) for each move sent, native_ents_read(e, out) for a frame's
//           entity list
//
// ge:summary The native protocol's entities: replication snapshots in place of packet entities
// ge:keywords native-protocol native-entities replication snapshot entity-row packet-entities
// ge:keywords native_ents_frame native_ents_read interest delta native-players player-row
// ge:keywords native_player_row playerinfo
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/replicate.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/games/q1/net/qw_delta.hpp"

namespace shooters_edge::net {

struct QwServer;

inline constexpr int kNativeRowFields = 24;
inline constexpr int kNativeMaxRows = 1024;  // the rows a server replicates
inline constexpr int kNativeMoveBytes = 21;  // the move 15, its sequence 4, the frame it had 2
inline constexpr int kNativeTickHz = 77;     // the server's frames a second, which tick replication

// The row's schema (no step: the server sets every row from the rules' world).
ge::net::Schema native_ents_schema();
ge::net::ReplicateConfig native_ents_config();
// An entity's state as a row, and a row back as the state (on the row's grid).
void native_row(const EntityState& st, double* row);
EntityState native_row_state(const double* row);
// A player's state as a row (number his slot + 1, his angles his move's view), whether a row is a
// player's, and a player's row back (his msec and command known, no weapon frame).
void native_player_row(const PlayerState& p, double* row);
bool native_row_is_player(const double* row);
PlayerState native_row_player(const double* row);

// A move as it rides an input.
struct NativeMove {
  ge::shooter::MoveCmd cmd;
  uint32_t sequence = 0;  // the classic packet's it belongs to
  uint32_t acked = 0;     // the newest server frame the client had (read: its low 16 bits)
};
void native_move_write(const NativeMove& m, uint8_t* out);  // kNativeMoveBytes
NativeMove native_move_read(const uint8_t* in);
// A move as the server's loop takes it: the client's peer, the move.
struct NativeMoveIn {
  int peer = -1;
  NativeMove move;
};

struct NativeEntsServer {
  bool on = false;
  ge::net::ReplicateServer rep;
  std::vector<uint16_t> id_of;  // by edict number: its row's id (kNoEntity: none)
  // By edict number: the row last handed to the replication and the id it went to; a row equal
  // to it is not set again (the replication holds it already, normalized the same way).
  std::vector<double> last_row;
  std::vector<uint16_t> last_id;
  std::vector<int32_t> index_by_id;  // a frame's row index by id (-1: none), for the sight pass
  std::vector<std::vector<uint8_t>> seen;  // by peer, by row index: sent to that peer now
  std::vector<EntityState> scratch;
  std::vector<uint32_t> taken;   // by peer: the newest move's classic sequence taken (0: none)
  std::vector<uint32_t> framed;  // by peer: his classic frame's sequence at the last snapshot
};

void native_ents_start(NativeEntsServer& e, ge::net::Node& node);
// After the tunnel's update: the clients' inputs read, every move that came appended to `moves`
// in its client's order (the repeats the replication fills a long loss with left out).
void native_ents_receive(NativeEntsServer& e, std::vector<NativeMoveIn>& moves);
// After the rules' frame: every entity's row set, each carried client's sight taken, the
// snapshots due sent.
void native_ents_frame(NativeEntsServer& e, const QwServer& s);

struct NativeEntsClient {
  bool on = false;
  ge::net::ReplicateClient rep;
  std::vector<PlayerState> players;  // the newest snapshot's other players, by slot
  uint32_t players_tick = 0;         // the snapshot they were read from
};

void native_ents_join(NativeEntsClient& e, ge::net::Node& node, int server_peer);
// After the tunnel's update: the snapshots read.
void native_ents_tick(NativeEntsClient& e);
// A move sent up (with the acks), the two before it again beside it.
void native_ents_move(NativeEntsClient& e, const NativeMove& m);
// The newest snapshot's entities, by number, and (when `players` is given) its players, by slot;
// false when none has come yet.
bool native_ents_read(const NativeEntsClient& e, std::vector<EntityState>& out,
                      std::vector<PlayerState>* players = nullptr);

}  // namespace shooters_edge::net
