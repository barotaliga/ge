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
// The moves still go the classic way (slice 4); the client acks each snapshot with a one-byte input
// every tick, which the server steps nothing with.
//
//   server: native_ents_start(e, node) once the tunnel is up; each frame native_ents_frame(e, s)
//   client: native_ents_join(e, node, peer) once the tunnel joins; each tick native_ents_tick(e),
//           native_ents_read(e, out) for a frame's entity list
//
// ge:summary The native protocol's entities: replication snapshots in place of packet entities
// ge:keywords native-protocol native-entities replication snapshot entity-row packet-entities
// ge:keywords native_ents_frame native_ents_read interest delta
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/replicate.hpp"
#include "shooters_edge/net/qw_delta.hpp"

namespace shooters_edge::net {

struct QwServer;

inline constexpr int kNativeRowFields = 15;
inline constexpr int kNativeTickHz = 77;  // the server's frames a second, which tick replication

// The row's schema (no step: the server sets every row from the rules' world).
ge::net::Schema native_ents_schema();
ge::net::ReplicateConfig native_ents_config();
// An entity's state as a row, and a row back as the state (on the row's grid).
void native_row(const EntityState& st, double* row);
EntityState native_row_state(const double* row);

struct NativeEntsServer {
  bool on = false;
  ge::net::ReplicateServer rep;
  std::vector<uint16_t> id_of;             // by edict number: its row's id (kNoEntity: none)
  std::vector<std::vector<uint8_t>> seen;  // by peer, by row index: sent to that peer now
  std::vector<EntityState> scratch;
};

void native_ents_start(NativeEntsServer& e, ge::net::Node& node);
// After the tunnel's update and the rules' frame: the clients' acks read, every entity's row set,
// each carried client's sight taken, the snapshots due sent.
void native_ents_frame(NativeEntsServer& e, const QwServer& s);

struct NativeEntsClient {
  bool on = false;
  ge::net::ReplicateClient rep;
};

void native_ents_join(NativeEntsClient& e, ge::net::Node& node, int server_peer);
// After the tunnel's update: the snapshots read and acked.
void native_ents_tick(NativeEntsClient& e);
// The newest snapshot's entities, by number; false when none has come yet.
bool native_ents_read(const NativeEntsClient& e, std::vector<EntityState>& out);

}  // namespace shooters_edge::net
