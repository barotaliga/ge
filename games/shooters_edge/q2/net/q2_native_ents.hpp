// QUAKE II'S ENTITIES ON THE NATIVE PROTOCOL (M18x slice 3): a client that joined our Quake II
// server through the node (net/native.hpp) is sent the world's entities as the engine's
// replication snapshots (net/replicate.hpp) on the node's own channels, in place of the frame's
// packet entities: each entity a row of its wire state (`sv::Q2EntityState`), its interest the
// numbers its frame would have listed (the sight's cut and the cap; `Q2Wire::elsewhere`).
//
// THE CLIENT RECORDS WHAT IT DRAWS: our Quake II client reads every frame through its recording
// (q2/net/q2_client.hpp), so the entities go back into each frame's block before it is kept: from
// the frame the block deltas from (the client's own ring of what it wrote), the snapshot's rows
// with what the server's frame does to each viewer (the old origin from the frame it deltas from,
// and the later protocols' leavings-out, `q2_entity_for_ext`), written as protocol 34's entries. A
// recording is a stock one whichever road the entities came by.
//
// A snapshot's events (footsteps, a teleport's flash) go out once: a frame that reuses the
// snapshot the one before it used carries no events.
//
//   server: q2_native_ents_start(e, node) once the tunnel is up; each frame, after every client's
//           frame, q2_native_ents_frame(e, s)
//   client: q2_native_ents_join(e, node, peer); each tick q2_native_ents_tick(e); each kept block
//           q2_native_ents_splice(e, wire, block)
//
// ge:summary Quake II's entities on the native protocol: snapshot rows written back into frames
// ge:keywords native-protocol native-entities replication snapshot q2 packet-entities splice
// ge:keywords q2_native_ents_frame q2_native_ents_splice entity-row
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_native_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/replicate.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/q2/server/q2_wire.hpp"

namespace shooters_edge::net {

struct Q2NetServer;

inline constexpr int kQ2RowFields = 23;
inline constexpr int kQ2NativeTickHz =
    40;  // nominal: one goes each rules frame (10 to 60 a second)

ge::net::Schema q2_native_ents_schema();
void q2_native_row(int number, const server::Q2EntityState& st, double* row);
server::Q2EntityState q2_native_row_state(const double* row, int& number);

struct Q2NativeEntsServer {
  bool on = false;
  ge::net::ReplicateServer rep;
  std::vector<uint16_t> id_of;             // by entity number: its row's id (kNoEntity: none)
  std::vector<std::vector<uint8_t>> seen;  // by peer, by row index
};

void q2_native_ents_start(Q2NativeEntsServer& e, ge::net::Node& node);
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
  client::Demo scratch;    // the recording's reader, to find the frame in a block
  bool scratch_ready = false;
};

void q2_native_ents_join(Q2NativeEntsClient& e, ge::net::Node& node, int server_peer);
void q2_native_ents_tick(Q2NativeEntsClient& e);
// The block's frame given the newest snapshot's entities in its list (`wire`: the viewer's
// options, slot and asked leavings-out, as the server's frame for it holds them). False when the
// block holds no frame, no snapshot has come, or the viewer is on the extended limits' second
// level, whose origins are relative and which the server still sends classically (left as it was).
bool q2_native_ents_splice(Q2NativeEntsClient& e, server::Q2Wire& wire,
                           std::vector<uint8_t>& block);

}  // namespace shooters_edge::net
