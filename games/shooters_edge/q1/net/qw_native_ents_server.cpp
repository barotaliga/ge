// The native protocol's entities, the server's half (qw_native_ents.hpp): the rows set from the
// rules' world each frame and each carried client's sight as the snapshots' interest. Apart from
// the rows' codec and the client's half so a client links without the server.
//
// ge:summary The native protocol's entities, server half: rows set each frame, interest from sight
// ge:keywords native-protocol native-entities replication snapshot entity-row interest server
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#include "shooters_edge/q1/net/qw_native_ents.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q1/net/qw_server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

// A row the same bit for bit as last frame's (a NaN field compares by its bits too).
bool same_bits(const double* a, const double* b) {
  for (int i = 0; i < kNativeRowFields; ++i) {
    if (std::bit_cast<uint64_t>(a[i]) != std::bit_cast<uint64_t>(b[i])) return false;
  }
  return true;
}

bool sees(void* ctx, int client, int index) {
  const auto* e = static_cast<const NativeEntsServer*>(ctx);
  const auto c = static_cast<size_t>(client);
  return c < e->seen.size() && static_cast<size_t>(index) < e->seen[c].size() &&
         e->seen[c][static_cast<size_t>(index)] != 0;
}

// A player whose state a frame sends (in the rules' game, not a spectator).
bool in_game(const QwServer& s, int k) {
  return s.clients[k].rules_active && !s.clients[k].spectator &&
         s.game->sv.clients[static_cast<size_t>(k)].active;
}

}  // namespace

void native_ents_start(NativeEntsServer& e, gn::Node& node) {
  gn::ReplicateConfig c = native_ents_config();
  c.visible = sees;
  gn::replicate_server_init(e.rep, native_ents_schema(), c, node);
  e.id_of.assign(size_t{kNativeMaxRows} * 2, gn::kNoEntity);
  e.last_row.assign(e.id_of.size() * size_t{kNativeRowFields}, 0.0);
  e.last_id.assign(e.id_of.size(), gn::kNoEntity);
  e.seen.assign(gn::kMaxPeers, {});
  e.taken.assign(gn::kMaxPeers, 0);
  e.framed.assign(gn::kMaxPeers, 0);
  e.on = true;
}

void native_ents_receive(NativeEntsServer& e, std::vector<NativeMoveIn>& moves) {
  if (!e.on) return;
  gn::replicate_server_receive(e.rep);
  for (const gn::Event& ev : e.rep.node->events)  // a peer gone: its next client counts afresh
    if (ev.type == gn::EventType::disconnected && ev.peer >= 0 &&
        static_cast<size_t>(ev.peer) < e.taken.size())
      e.taken[static_cast<size_t>(ev.peer)] = 0;
  const auto n = static_cast<size_t>(e.rep.schema.input_size);
  for (int peer = 0; peer < static_cast<int>(e.rep.clients.size()); peer++) {
    gn::ReplicateClientSlot& c = e.rep.clients[static_cast<size_t>(peer)];
    if (c.queue_seq.empty()) continue;
    // Taken as they came: the queue emptied, the replication told they are applied.
    for (size_t k = 0; k < c.queue_seq.size(); k++) {
      const NativeMove m = native_move_read(&c.inputs[k * n]);
      // A repeat the replication stood in for a long loss carries the move before it: the
      // loop's own count of the moves lost stands in for those.
      uint32_t& taken = e.taken[static_cast<size_t>(peer)];
      if (taken != 0 && m.sequence <= taken) continue;
      taken = m.sequence;
      moves.push_back({peer, m});
    }
    std::memcpy(c.last, &c.inputs[c.inputs.size() - n], n);
    c.applied = c.queue_seq.back();
    c.next_seq = c.applied + 1;
    c.fresh = true;
    c.queue_seq.clear();
    c.queue_view.clear();
    c.inputs.clear();
  }
}

void native_ents_frame(NativeEntsServer& e, const QwServer& s) {
  if (!e.on) return;
  const sh::Server& sv = s.game->sv;
  const int top = std::min(sv.num_edicts, static_cast<int>(e.id_of.size()));
  double row[kNativeRowFields];
  for (int n = 0; n < static_cast<int>(e.id_of.size()); n++) {
    uint16_t& id = e.id_of[static_cast<size_t>(n)];
    if (n >= 1 && n <= sv.set.maxclients) {  // a player's row, while he is in the game
      if (!in_game(s, n - 1)) {
        if (id != gn::kNoEntity) gn::replicate_despawn(e.rep, id);
        id = gn::kNoEntity;
        continue;
      }
      native_player_row(player_state(s, n - 1, -1), row);
    } else {
      const bool exists =
          n > sv.set.maxclients && n < top && !sv.edicts[static_cast<size_t>(n)].free;
      const EntityState st = exists ? entity_state(s, n) : EntityState{};
      if (st.modelindex == 0) {
        if (id != gn::kNoEntity) gn::replicate_despawn(e.rep, id);
        id = gn::kNoEntity;
        continue;
      }
      native_row(st, row);
    }
    double* last = &e.last_row[static_cast<size_t>(n) * size_t{kNativeRowFields}];
    uint16_t& last_id = e.last_id[static_cast<size_t>(n)];
    if (id == gn::kNoEntity) {
      id = gn::replicate_spawn(e.rep, -1, row);
    } else if (last_id == id && same_bits(last, row)) {
      continue;  // the same row as last frame: the replication holds it already
    } else {
      gn::replicate_set(e.rep, id, row);
    }
    std::memcpy(last, row, sizeof(row));
    last_id = id;
  }
  // The rows' index by id, once a frame (the sight pass asks it of every entity seen).
  e.index_by_id.assign(e.index_by_id.size(), -1);
  for (size_t i = 0; i < e.rep.ids.size(); i++) {
    const uint16_t id = e.rep.ids[i];
    if (id == gn::kNoEntity) continue;
    if (id >= e.index_by_id.size()) e.index_by_id.resize(size_t{id} + 1, -1);
    if (e.index_by_id[id] < 0) e.index_by_id[id] = static_cast<int32_t>(i);
  }
  // Each carried client's sight, by row index, from the classic frame's own choice.
  for (std::vector<uint8_t>& v : e.seen) v.assign(e.rep.ids.size(), 0);
  const gn::Node& node = *e.rep.node;
  for (int j = 0; j < sh::kMaxClients; j++) {
    const QwClient& c = s.clients[j];
    if (c.state != ConnState::spawned) continue;
    int peer = -1;
    for (int p = 0; p < static_cast<int>(node.peers.size()); p++)
      if (gn::peer_connected(node, p) && node.peers[static_cast<size_t>(p)].address == c.address)
        peer = p;
    if (peer < 0) continue;
    // Paced by his classic frame: no frame went to him this time (nothing heard from him since
    // the last, or his rate choked it), so no snapshot goes either.
    uint32_t& framed = e.framed[static_cast<size_t>(peer)];
    e.rep.clients[static_cast<size_t>(peer)].hold = c.ch.outgoing_sequence == framed;
    framed = c.ch.outgoing_sequence;
    visible_entities(s, j, e.scratch);
    std::vector<uint8_t>& seen = e.seen[static_cast<size_t>(peer)];
    const auto see = [&](int number) {
      const uint16_t id = e.id_of[static_cast<size_t>(number)];
      const int i = id == gn::kNoEntity || id >= e.index_by_id.size() ? -1 : e.index_by_id[id];
      if (i >= 0) seen[static_cast<size_t>(i)] = 1;
    };
    for (const EntityState& st : e.scratch) see(st.number);
    // The other players he would be sent a player's state of (his own and the one he tracks come
    // on the classic frame).
    const sh::Vec3f me = sv.edicts[static_cast<size_t>(j) + 1].origin;
    for (int k = 0; k < sh::kMaxClients; k++) {
      if (k == j || k == c.track || !in_game(s, k)) continue;
      const sh::Vec3f it = sv.edicts[static_cast<size_t>(k) + 1].origin;
      if (s.game->vis && !s.game->vis(s.game->vis_ctx, me, it, true)) continue;
      see(k + 1);
    }
  }
  e.rep.config.visible_ctx = &e;  // where the server is now, should it have moved
  gn::replicate_server_tick(e.rep);
}

}  // namespace shooters_edge::net
