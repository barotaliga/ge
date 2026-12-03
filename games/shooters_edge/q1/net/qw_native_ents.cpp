// The native protocol's entities (qw_native_ents.hpp): the rows set from the rules' world each
// frame, each carried client's sight as the snapshots' interest, and the client's list read back.
//
// ge:summary The native protocol's entities: rows set, interest from sight, the client's list
// ge:keywords native-protocol native-entities replication snapshot entity-row interest
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#include "shooters_edge/q1/net/qw_native_ents.hpp"

#include <algorithm>
#include <cstring>

#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q1/net/qw_server.hpp"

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
  // A player's own (zero on an entity's row): his velocity, the time since his last move, that
  // move's own milliseconds and axes, and the flags; his angles are his move's view.
  kVelocityX = kAngleX + 3,
  kMsec = kVelocityX + 3,
  kMoveMsec,
  kForward,
  kSide,
  kUp,
  kPlayerFlags,
  kFieldCount,
};
static_assert(kFieldCount == kNativeRowFields);

// kPlayerFlags: the row is a player's, then his state's bits; his move type above them.
constexpr uint32_t kIsPlayer = 1, kDead = 2, kGib = 4, kOnGround = 8, kSolid = 16;
constexpr int kPmShift = 5;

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

gn::FieldSpec signed16() {  // a whole number over -32768..32767
  gn::FieldSpec f = count(16);
  f.min = -32768;
  f.max = 32767;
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
    s.spec[kVelocityX + k] = signed16();
  }
  s.spec[kMsec] = count(8);
  s.spec[kMoveMsec] = count(8);
  s.spec[kForward] = signed16();
  s.spec[kSide] = signed16();
  s.spec[kUp] = signed16();
  s.spec[kPlayerFlags] = count(8);
  s.input_size = kNativeMoveBytes;  // a move (no step: the server's loop runs it)
  return s;
}

gn::ReplicateConfig native_ents_config() {
  gn::ReplicateConfig c;
  c.snapshot_channel = kNativeSnapshotChannel;
  c.input_channel = kNativeInputChannel;
  c.max_entities = kMaxRows;
  c.send_every = 1;  // every frame, as the classic frame sends its entities
  c.tick_hz = kNativeTickHz;
  c.redundancy = 3;  // a move and the two before it, as a classic packet carries them
  c.cmd_rate = 0;    // every move as it is made
  c.ring = 64;       // so the acked one is held under a slow link's round trip
  c.sync = false;
  c.spring = false;
  c.cubic = false;
  c.extrapolate_s = 0;
  return c;
}

void native_row(const EntityState& st, double* row) {
  for (int f = kVelocityX; f < kFieldCount; f++) row[f] = 0;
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

void native_player_row(const PlayerState& p, double* row) {
  EntityState st;
  st.number = p.slot + 1;
  st.modelindex = p.modelindex;
  st.frame = p.frame;
  st.skin = p.skin;
  st.effects = p.effects;
  st.alpha = p.alpha;
  st.scale = p.scale;
  st.origin = p.origin;
  st.angles = p.command.angles;
  native_row(st, row);
  const float v[3] = {p.velocity.x, p.velocity.y, p.velocity.z};
  for (int k = 0; k < 3; k++) row[kVelocityX + k] = v[k];
  row[kMsec] = p.msec;
  row[kMoveMsec] = p.command.msec;
  row[kForward] = p.command.forward;
  row[kSide] = p.command.side;
  row[kUp] = p.command.up;
  row[kPlayerFlags] = static_cast<double>(kIsPlayer | (p.dead ? kDead : 0) | (p.gib ? kGib : 0) |
                                          (p.onground ? kOnGround : 0) | (p.solid ? kSolid : 0) |
                                          static_cast<uint32_t>(p.pm) << kPmShift);
}

bool native_row_is_player(const double* row) {
  return (static_cast<uint32_t>(row[kPlayerFlags]) & kIsPlayer) != 0;
}

PlayerState native_row_player(const double* row) {
  const auto n = [&](int f) { return static_cast<int>(row[f]); };
  const EntityState st = native_row_state(row);
  PlayerState p;
  p.slot = st.number - 1;
  p.modelindex = st.modelindex;
  p.frame = st.frame;
  p.skin = st.skin;
  p.effects = st.effects;
  p.alpha = st.alpha;
  p.scale = st.scale;
  p.origin = st.origin;
  p.velocity = {static_cast<float>(row[kVelocityX]), static_cast<float>(row[kVelocityX + 1]),
                static_cast<float>(row[kVelocityX + 2])};
  p.has_msec = true;
  p.msec = n(kMsec);
  p.has_command = true;
  p.command.angles = st.angles;
  p.command.msec = static_cast<uint8_t>(n(kMoveMsec));
  p.command.forward = static_cast<int16_t>(n(kForward));
  p.command.side = static_cast<int16_t>(n(kSide));
  p.command.up = static_cast<int16_t>(n(kUp));
  const auto flags = static_cast<uint32_t>(n(kPlayerFlags));
  p.dead = (flags & kDead) != 0;
  p.gib = (flags & kGib) != 0;
  p.onground = (flags & kOnGround) != 0;
  p.solid = (flags & kSolid) != 0;
  p.pm = static_cast<PmType>(flags >> kPmShift);
  return p;
}

void native_move_write(const NativeMove& m, uint8_t* out) {
  gn::Writer w = gn::make_writer(out, kNativeMoveBytes);
  gn::write_u8(w, m.cmd.msec);
  gn::write_u16(w, angle16_to_wire(m.cmd.angles.x));
  gn::write_u16(w, angle16_to_wire(m.cmd.angles.y));
  gn::write_u16(w, angle16_to_wire(m.cmd.angles.z));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.forward));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.side));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.up));
  gn::write_u8(w, m.cmd.buttons);
  gn::write_u8(w, m.cmd.impulse);
  gn::write_u32(w, m.sequence);
  gn::write_u16(w, static_cast<uint16_t>(m.acked & 0xffff));
}

NativeMove native_move_read(const uint8_t* in) {
  gn::Reader r = gn::make_reader(in, kNativeMoveBytes);
  NativeMove m;
  m.cmd.msec = gn::read_u8(r);
  m.cmd.angles.x = angle16_from_wire(gn::read_u16(r));
  m.cmd.angles.y = angle16_from_wire(gn::read_u16(r));
  m.cmd.angles.z = angle16_from_wire(gn::read_u16(r));
  m.cmd.forward = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.side = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.up = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.buttons = gn::read_u8(r);
  m.cmd.impulse = gn::read_u8(r);
  m.sequence = gn::read_u32(r);
  m.acked = gn::read_u16(r);
  return m;
}

namespace {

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
  e.id_of.assign(size_t{kMaxRows} * 2, gn::kNoEntity);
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
    // Paced by his classic frame: no frame went to him this time (nothing heard from him since
    // the last, or his rate choked it), so no snapshot goes either.
    uint32_t& framed = e.framed[static_cast<size_t>(peer)];
    e.rep.clients[static_cast<size_t>(peer)].hold = c.ch.outgoing_sequence == framed;
    framed = c.ch.outgoing_sequence;
    visible_entities(s, j, e.scratch);
    std::vector<uint8_t>& seen = e.seen[static_cast<size_t>(peer)];
    const auto see = [&](int number) {
      const uint16_t id = e.id_of[static_cast<size_t>(number)];
      const int i = id == gn::kNoEntity ? -1 : index_of(e.rep, id);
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

void native_ents_join(NativeEntsClient& e, gn::Node& node, int server_peer) {
  gn::replicate_client_init(e.rep, native_ents_schema(), native_ents_config(), node, server_peer);
  e.on = true;
}

void native_ents_tick(NativeEntsClient& e) {
  if (!e.on) return;
  gn::replicate_client_receive(e.rep);
}

void native_ents_move(NativeEntsClient& e, const NativeMove& m) {
  if (!e.on) return;
  uint8_t in[kNativeMoveBytes];
  native_move_write(m, in);
  gn::replicate_client_input(e.rep, in);
}

bool native_ents_read(const NativeEntsClient& e, std::vector<EntityState>& out,
                      std::vector<PlayerState>* players) {
  out.clear();
  if (players != nullptr) players->clear();
  if (!e.on || !e.rep.has_snapshot) return false;
  const gn::Snap& snap = e.rep.ring[e.rep.newest % e.rep.ring.size()];
  if (!snap.valid) return false;
  const gn::Schema& schema = e.rep.schema;
  double row[kNativeRowFields] = {};
  for (const gn::Row& r : snap.rows) {
    for (int f = 0; f < kNativeRowFields; f++) row[f] = gn::dequantize(schema.spec[f], r.q[f]);
    if (!native_row_is_player(row))
      out.push_back(native_row_state(row));
    else if (players != nullptr)
      players->push_back(native_row_player(row));
  }
  if (players != nullptr)
    std::sort(players->begin(), players->end(),
              [](const PlayerState& a, const PlayerState& b) { return a.slot < b.slot; });
  std::sort(out.begin(), out.end(),
            [](const EntityState& a, const EntityState& b) { return a.number < b.number; });
  return true;
}

}  // namespace shooters_edge::net
