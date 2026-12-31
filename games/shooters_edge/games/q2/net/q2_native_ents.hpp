// QUAKE II'S ENTITIES ON THE NATIVE PROTOCOL (M18x slice 3): a client that joined our Quake II
// server through the node (net/native.hpp) is sent the world's entities as the engine's
// replication snapshots (net/replicate.hpp) on the node's own channels, in place of the frame's
// packet entities: each entity a row of its wire state (`sv::Q2EntityState`), its interest the
// numbers its frame would have listed (the sight's cut and the cap; `Q2Wire::elsewhere`).
//
// THE CLIENT RECORDS WHAT IT DRAWS: our Quake II client reads every frame through its recording
// (games/q2/net/q2_client.hpp), so the entities go back into each frame's block before it is kept:
// from the frame the block deltas from (the client's own ring of what it wrote), the snapshot's
// rows with what the server's frame does to each viewer (the old origin from the frame it deltas
// from, and the later protocols' leavings-out, `q2_entity_for_ext`), written as protocol 34's
// entries. A recording is a stock one whichever road the entities came by.
//
// A snapshot's events (footsteps, a teleport's flash) go out once: a frame that reuses the
// snapshot the one before it used carries no events.
//
// THE MOVES (slice 4) are the replication's inputs, as QuakeWorld's are
// (games/q1/net/qw_native_ents.hpp): each one the classic move (its milliseconds, view, axes,
// buttons, impulse and light) with the sequence of the classic packet it belongs to and the frame
// the client had then, every input message carrying the last three, as a classic packet carries its
// three. The server runs them through the rules as protocol 34's packets under those sequences and
// ignores the client's classic moves, so each is run once; each frame tells the client the newest
// move run (svc 117, `ge moved`), which its prediction starts after. The classic packet then goes
// only for what it carries, at least 20 a second, its sequence spent for each move between.
//
//   server: q2_native_ents_start(e, node) once the tunnel is up; after the tunnel's update
//           q2_native_ents_receive(e, moves); each frame, after every client's frame,
//           q2_native_ents_frame(e, s)
//   client: q2_native_ents_join(e, node, peer); each tick q2_native_ents_tick(e); each move made
//           q2_native_ents_move(e, move); each kept block q2_native_ents_splice(e, wire, block)
//
// ge:summary Quake II's entities on the native protocol: snapshot rows written back into frames
// ge:keywords native-protocol native-entities replication snapshot q2 packet-entities splice
// ge:keywords q2_native_ents_frame q2_native_ents_splice entity-row native-moves q2_native_move
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_native_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/replicate.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

namespace shooters_edge::net {

struct Q2NetServer;

inline constexpr int kQ2RowFields = 26;
inline constexpr int kQ2NativeTickHz =
    40;  // nominal: one goes each rules frame (10 to 60 a second)

inline constexpr int kQ2NativeMoveBytes = 24;  // the move 16, its sequence 4, the frame it had 4

ge::net::Schema q2_native_ents_schema();
void q2_native_row(int number, const server::Q2EntityState& st, double* row);
server::Q2EntityState q2_native_row_state(const double* row, int& number);

// A move as it rides an input.
struct Q2NativeMove {
  Q2Cmd cmd;
  uint32_t sequence = 0;  // the classic packet's it belongs to
  int32_t frame = -1;     // the newest server frame the client had (-1: asks for a whole one)
};
void q2_native_move_write(const Q2NativeMove& m, uint8_t* out);  // kQ2NativeMoveBytes
Q2NativeMove q2_native_move_read(const uint8_t* in);
// A move as the server takes it: the client's peer, the move.
struct Q2NativeMoveIn {
  int peer = -1;
  Q2NativeMove move;
};

struct Q2NativeEntsServer {
  bool on = false;
  ge::net::ReplicateServer rep;
  std::vector<uint16_t> id_of;             // by entity number: its row's id (kNoEntity: none)
  std::vector<std::vector<uint8_t>> seen;  // by peer, by row index
  std::vector<uint32_t> taken;  // by peer: the newest move's classic sequence taken (0: none)
};

void q2_native_ents_start(Q2NativeEntsServer& e, ge::net::Node& node);
// After the tunnel's update: the clients' inputs read, every move that came appended to `moves`
// in its client's order (the repeats the replication fills a long loss with left out).
void q2_native_ents_receive(Q2NativeEntsServer& e, std::vector<Q2NativeMoveIn>& moves);
void q2_native_ents_frame(Q2NativeEntsServer& e, const Q2NetServer& s);

struct Q2NativeEntsClient {
  bool on = false;
  ge::net::ReplicateClient rep;
  // What it wrote into each frame it kept, by frame number (a ring as the server's), to delta the
  // next from.
  struct Kept {
    int32_t number = -1;
    std::vector<server::Q2EntityState> entities;  // by entity number
  };
  Kept kept[16];
  uint32_t used_tick = 0;  // the snapshot the last frame took its entities from
  int64_t spliced = 0;     // frames written back
  int64_t held = 0;        // entities whose turn waited for the next frame: no room in the block
  client::Demo scratch;    // the recording's reader, to find the frame in a block
  bool scratch_ready = false;
};

void q2_native_ents_join(Q2NativeEntsClient& e, ge::net::Node& node, int server_peer);
// After the tunnel's update: the snapshots read.
void q2_native_ents_tick(Q2NativeEntsClient& e);
// A move sent up (with the acks), the two before it again beside it.
void q2_native_ents_move(Q2NativeEntsClient& e, const Q2NativeMove& m);
// The block's frame given the newest snapshot's entities in its list (`wire`: the viewer's
// options, slot and asked leavings-out, as the server's frame for it holds them). False when the
// block holds no frame, no snapshot has come, or the viewer is on the extended limits' second
// level, whose origins are relative and which the server still sends classically (left as it was).
bool q2_native_ents_splice(Q2NativeEntsClient& e, server::Q2Wire& wire,
                           std::vector<uint8_t>& block);

}  // namespace shooters_edge::net
