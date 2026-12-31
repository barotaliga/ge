// Quake II's entities on the native protocol, the server's frame (q2_native_ents.hpp): the rows
// set from the rules' world and each carried viewer's frame list as its interest. Apart from the
// rest so a network client links the protocol without the rules.
//
// ge:summary Quake II's native entities, server frame: rows from the rules, interest per viewer
// ge:keywords native-protocol native-entities replication q2 entity-row interest
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_native_ents.hpp"

#include "shooters_edge/games/q2/net/q2_net_server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

int index_of(const gn::ReplicateServer& rep, uint16_t id) {
  for (size_t i = 0; i < rep.ids.size(); i++)
    if (rep.ids[i] == id) return static_cast<int>(i);
  return -1;
}

}  // namespace

void q2_native_ents_frame(Q2NativeEntsServer& e, const Q2NetServer& s) {
  if (!e.on || s.rules == nullptr) return;
  const sv::RulesCommon& rules = **s.rules;
  double row[kQ2RowFields];
  for (int n = 1; n < sv::kQ2Entities; n++) {
    uint16_t& id = e.id_of[static_cast<size_t>(n)];
    const sv::Q2EntityState st = sv::q2_entity_state(rules, n);
    if (!st.present) {
      if (id != gn::kNoEntity) gn::replicate_despawn(e.rep, id);
      id = gn::kNoEntity;
      continue;
    }
    q2_native_row(n, st, row);
    if (id == gn::kNoEntity)
      id = gn::replicate_spawn(e.rep, -1, row);
    else
      gn::replicate_set(e.rep, id, row);
  }
  // Each carried viewer's interest: the numbers its frame would have listed.
  for (std::vector<uint8_t>& v : e.seen) v.assign(e.rep.ids.size(), 0);
  const gn::Node& node = *e.rep.node;
  for (const Q2NetClient& c : s.clients) {
    if (c.stage != Q2Slot::active || !c.wire.entities_elsewhere) continue;
    int peer = -1;
    for (int p = 0; p < static_cast<int>(node.peers.size()); p++)
      if (gn::peer_connected(node, p) && node.peers[static_cast<size_t>(p)].address == c.address)
        peer = p;
    if (peer < 0) continue;
    std::vector<uint8_t>& seen = e.seen[static_cast<size_t>(peer)];
    for (const int n : c.wire.elsewhere) {
      const uint16_t id = e.id_of[static_cast<size_t>(n)];
      const int i = id == gn::kNoEntity ? -1 : index_of(e.rep, id);
      if (i >= 0) seen[static_cast<size_t>(i)] = 1;
    }
  }
  e.rep.config.visible_ctx = &e;
  gn::replicate_server_tick(e.rep);
}

}  // namespace shooters_edge::net
