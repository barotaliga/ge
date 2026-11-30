// The native protocol's entities (qw_native_ents.hpp): the rows set from the rules' world each
// frame, each carried client's sight as the snapshots' interest, and the client's list read back.
//
// ge:summary The native protocol's entities: rows set, interest from sight, the client's list
// ge:keywords native-protocol native-entities replication snapshot entity-row interest
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#include "shooters_edge/net/qw_native_ents.hpp"

#include <algorithm>

#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/qw_server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

// The row's fields, in order.
enum Field : uint8_t {
  kNumber,
  kModel,
  kFrame,
  kColormap,
  kSkin,
  kEffects,
  kAlpha,
  kScale,
  kTint,
  kOriginX,
  kAngleX = kOriginX + 3,
  kFieldCount = kAngleX + 3,
};
static_assert(kFieldCount == kNativeRowFields);

constexpr int kMaxRows = 1024;
constexpr double kGridHalf = 16384;  // origins over +-16384 on the classic 1/8 unit grid

gn::FieldSpec count(int bits) {
  gn::FieldSpec f;
  f.bits = static_cast<uint8_t>(bits);
  f.min = 0;
  f.max = static_cast<double>((1u << bits) - 1);
  f.extrapolate = false;
  return f;
}

bool sees(void* ctx, int client, int index) {
  const auto* e = static_cast<const NativeEntsServer*>(ctx);
  const auto c = static_cast<size_t>(client);
  return c < e->seen.size() && static_cast<size_t>(index) < e->seen[c].size() &&
         e->seen[c][static_cast<size_t>(index)] != 0;
}

int index_of(const gn::ReplicateServer& rep, uint16_t id) {
  for (size_t i = 0; i < rep.ids.size(); i++)
    if (rep.ids[i] == id) return static_cast<int>(i);
  return -1;
}

}  // namespace

gn::Schema native_ents_schema() {
  gn::Schema s;
  s.fields = kNativeRowFields;
  s.spec[kNumber] = count(12);
  s.spec[kModel] = count(12);
  s.spec[kFrame] = count(8);
  s.spec[kColormap] = count(8);
  s.spec[kSkin] = count(8);
  s.spec[kEffects] = count(16);
  s.spec[kAlpha] = count(8);
  s.spec[kScale] = count(8);
  s.spec[kTint] = count(24);
  for (int k = 0; k < 3; k++) {
    gn::FieldSpec o;
    o.bits = 18;
    o.min = -kGridHalf;
    o.max = -kGridHalf + static_cast<double>((1u << 18) - 1) / 8;
    s.spec[kOriginX + k] = o;
    gn::FieldSpec a;
    a.bits = 16;
    a.min = 0;
    a.max = 360;
    a.angle = true;
    s.spec[kAngleX + k] = a;
  }
  s.input_size = 1;  // an ack's carrier: the server steps nothing with it
  return s;
}

gn::ReplicateConfig native_ents_config() {
  gn::ReplicateConfig c;
  c.snapshot_channel = kNativeSnapshotChannel;
  c.input_channel = kNativeInputChannel;
  c.max_entities = kMaxRows;
  c.send_every = 1;  // every frame, as the classic frame sends its entities
  c.tick_hz = kNativeTickHz;
  c.redundancy = 1;
  c.cmd_rate = 20;  // the acks: a snapshot's delta reaches back this far, not each tick
  c.ring = 64;      // so the acked one is held under a slow link's round trip
  c.sync = false;
  c.spring = false;
  c.cubic = false;
  c.extrapolate_s = 0;
  return c;
}

void native_row(const EntityState& st, double* row) {
  row[kNumber] = st.number;
  row[kModel] = st.modelindex;
  row[kFrame] = st.frame;
  row[kColormap] = st.colormap;
  row[kSkin] = st.skin;
  row[kEffects] = st.effects;
  row[kAlpha] = st.alpha;
  row[kScale] = st.scale;
  row[kTint] = static_cast<double>((st.colormod[0] & 255) | (st.colormod[1] & 255) << 8 |
                                   (st.colormod[2] & 255) << 16);
  const float o[3] = {st.origin.x, st.origin.y, st.origin.z};
  const float a[3] = {st.angles.x, st.angles.y, st.angles.z};
  for (int k = 0; k < 3; k++) {
    row[kOriginX + k] = o[k];
    row[kAngleX + k] = a[k];
  }
}

EntityState native_row_state(const double* row) {
  const auto n = [&](int f) { return static_cast<int>(row[f]); };
  EntityState st;
  st.number = n(kNumber);
  st.modelindex = n(kModel);
  st.frame = n(kFrame);
  st.colormap = n(kColormap);
  st.skin = n(kSkin);
  st.effects = n(kEffects);
  st.alpha = n(kAlpha);
  st.scale = n(kScale);
  const auto tint = static_cast<uint32_t>(n(kTint));
  st.colormod[0] = static_cast<int>(tint & 255);
  st.colormod[1] = static_cast<int>((tint >> 8) & 255);
  st.colormod[2] = static_cast<int>((tint >> 16) & 255);
  st.origin = {static_cast<float>(row[kOriginX]), static_cast<float>(row[kOriginX + 1]),
               static_cast<float>(row[kOriginX + 2])};
  st.angles = {static_cast<float>(row[kAngleX]), static_cast<float>(row[kAngleX + 1]),
               static_cast<float>(row[kAngleX + 2])};
  return st;
}

void native_ents_start(NativeEntsServer& e, gn::Node& node) {
  gn::ReplicateConfig c = native_ents_config();
  c.visible = sees;
  gn::replicate_server_init(e.rep, native_ents_schema(), c, node);
  e.id_of.assign(size_t{kMaxRows} * 2, gn::kNoEntity);
  e.seen.assign(gn::kMaxPeers, {});
  e.on = true;
}

void native_ents_frame(NativeEntsServer& e, const QwServer& s) {
  if (!e.on) return;
  gn::replicate_server_receive(e.rep);
  const sh::Server& sv = s.game->sv;
  const int top = std::min(sv.num_edicts, static_cast<int>(e.id_of.size()));
  double row[kNativeRowFields];
  for (int n = 0; n < static_cast<int>(e.id_of.size()); n++) {
    uint16_t& id = e.id_of[static_cast<size_t>(n)];
    const bool exists = n > sv.set.maxclients && n < top && !sv.edicts[static_cast<size_t>(n)].free;
    const EntityState st = exists ? entity_state(s, n) : EntityState{};
    if (st.modelindex == 0) {
      if (id != gn::kNoEntity) gn::replicate_despawn(e.rep, id);
      id = gn::kNoEntity;
      continue;
    }
    native_row(st, row);
    if (id == gn::kNoEntity)
      id = gn::replicate_spawn(e.rep, -1, row);
    else
      gn::replicate_set(e.rep, id, row);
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
    visible_entities(s, j, e.scratch);
    std::vector<uint8_t>& seen = e.seen[static_cast<size_t>(peer)];
    for (const EntityState& st : e.scratch) {
      const uint16_t id = e.id_of[static_cast<size_t>(st.number)];
      const int i = id == gn::kNoEntity ? -1 : index_of(e.rep, id);
      if (i >= 0) seen[static_cast<size_t>(i)] = 1;
    }
  }
  e.rep.config.visible_ctx = &e;  // where the server is now, should it have moved
  gn::replicate_server_tick(e.rep);
}

void native_ents_join(NativeEntsClient& e, gn::Node& node, int server_peer) {
  gn::replicate_client_init(e.rep, native_ents_schema(), native_ents_config(), node, server_peer);
  e.on = true;
}

void native_ents_tick(NativeEntsClient& e) {
  if (!e.on) return;
  gn::replicate_client_receive(e.rep);
  const uint8_t ack = 0;
  gn::replicate_client_input(e.rep, &ack);
}

bool native_ents_read(const NativeEntsClient& e, std::vector<EntityState>& out) {
  out.clear();
  if (!e.on || !e.rep.has_snapshot) return false;
  const gn::Snap& snap = e.rep.ring[e.rep.newest % e.rep.ring.size()];
  if (!snap.valid) return false;
  const gn::Schema& schema = e.rep.schema;
  double row[kNativeRowFields] = {};
  for (const gn::Row& r : snap.rows) {
    for (int f = 0; f < kNativeRowFields; f++) row[f] = gn::dequantize(schema.spec[f], r.q[f]);
    out.push_back(native_row_state(row));
  }
  std::sort(out.begin(), out.end(),
            [](const EntityState& a, const EntityState& b) { return a.number < b.number; });
  return true;
}

}  // namespace shooters_edge::net
