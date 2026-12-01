// Quake II's entities on the native protocol (q2_native_ents.hpp): the rows set from the rules'
// world, each carried viewer's frame list as its interest, and the client's frames written back.
//
// ge:summary Quake II's native entities: rows set, interest from the frame, frames written back
// ge:keywords native-protocol native-entities replication q2 splice entity-row
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/q2/net/q2_native_ents.hpp"
#include "shooters_edge/q2/client/q2_demo_dm2.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/q2/net/q2_net_server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

// The row's fields, in order.
enum Field : uint8_t {
  kNumber,
  kOriginX,
  kAngleX = kOriginX + 3,
  kModel0 = kAngleX + 3,
  kFrame = kModel0 + 4,
  kSkin,
  kEffects,
  kRenderFx,
  kSound,
  kEvent,
  kSolid,
  kMoreEffects,
  kAlpha,
  kScale,
  kLoopVolume,
  kLoopAttenuation,
  kFieldCount,
};
static_assert(kFieldCount == kQ2RowFields);

constexpr int kRows = sv::kQ2Entities;
constexpr uint32_t kRemove = 1u << 6, kNumberShort = 1u << 8;  // an entry's flags
constexpr uint8_t kFrameId = 20;                               // the frame's message

gn::FieldSpec count(int bits) {
  gn::FieldSpec f;
  f.bits = static_cast<uint8_t>(bits);
  f.min = 0;
  f.max = static_cast<double>((uint64_t{1} << bits) - 1);
  f.extrapolate = false;
  return f;
}

gn::FieldSpec signed24() {  // an origin in eighths of a unit, the widest the wire carries
  gn::FieldSpec f;
  f.bits = 24;
  f.min = -8388608;
  f.max = 8388607;
  return f;
}

bool sees(void* ctx, int client, int index) {
  const auto* e = static_cast<const Q2NativeEntsServer*>(ctx);
  const auto c = static_cast<size_t>(client);
  return c < e->seen.size() && static_cast<size_t>(index) < e->seen[c].size() &&
         e->seen[c][static_cast<size_t>(index)] != 0;
}

int index_of(const gn::ReplicateServer& rep, uint16_t id) {
  for (size_t i = 0; i < rep.ids.size(); i++)
    if (rep.ids[i] == id) return static_cast<int>(i);
  return -1;
}

gn::ReplicateConfig config() {
  gn::ReplicateConfig c;
  c.snapshot_channel = kNativeSnapshotChannel;
  c.input_channel = kNativeInputChannel;
  c.max_entities = kRows;
  c.send_every = 1;
  c.tick_hz = kQ2NativeTickHz;
  c.redundancy = 3;  // a move and the two before it, as a classic packet carries them
  c.cmd_rate = 0;    // every move as it is made
  c.ring = 32;
  c.sync = false;
  c.spring = false;
  c.cubic = false;
  c.extrapolate_s = 0;
  return c;
}

int32_t i32_at(const std::vector<uint8_t>& b, size_t at) {
  uint32_t v = 0;
  std::memcpy(&v, b.data() + at, 4);
  return static_cast<int32_t>(v);
}

// A state that differs from `s` in every field, so a delta from it writes them all.
sv::Q2EntityState every_field_off(const sv::Q2EntityState& s) {
  sv::Q2EntityState o = s;
  for (int k = 0; k < 3; k++) {
    o.origin[k] = s.origin[k] + 1;
    o.old_origin[k] = s.old_origin[k] + 1;
    o.angles[k] = static_cast<uint8_t>(s.angles[k] + 1);
  }
  for (int& m : o.model) m += 1;
  o.frame += 1;
  o.skin += 1;
  o.effects += 1;
  o.renderfx += 1;
  o.sound += 1;
  o.solid += 1;
  o.more_effects += 1;
  o.alpha = static_cast<uint8_t>(s.alpha + 1);
  o.scale = static_cast<uint8_t>(s.scale + 1);
  o.loop_volume = static_cast<uint8_t>(s.loop_volume + 1);
  o.loop_attenuation = static_cast<uint8_t>(s.loop_attenuation + 1);
  return o;
}

}  // namespace

gn::Schema q2_native_ents_schema() {
  gn::Schema s;
  s.fields = kQ2RowFields;
  s.spec[kNumber] = count(13);
  for (int k = 0; k < 3; k++) {
    s.spec[kOriginX + k] = signed24();
    s.spec[kAngleX + k] = count(8);
  }
  for (int k = 0; k < 4; k++) s.spec[kModel0 + k] = count(16);
  s.spec[kFrame] = count(16);
  s.spec[kSkin] = count(32);
  s.spec[kEffects] = count(32);
  s.spec[kRenderFx] = count(32);
  s.spec[kSound] = count(16);
  s.spec[kEvent] = count(8);
  s.spec[kSolid] = count(32);
  s.spec[kMoreEffects] = count(32);
  s.spec[kAlpha] = count(8);
  s.spec[kScale] = count(8);
  s.spec[kLoopVolume] = count(8);
  s.spec[kLoopAttenuation] = count(8);
  s.input_size = kQ2NativeMoveBytes;  // a move (no step: the rules run it)
  return s;
}

void q2_native_row(int number, const sv::Q2EntityState& st, double* row) {
  row[kNumber] = number;
  for (int k = 0; k < 3; k++) {
    row[kOriginX + k] = st.origin[k];
    row[kAngleX + k] = st.angles[k];
  }
  for (int k = 0; k < 4; k++) row[kModel0 + k] = st.model[k] & 0xffff;
  row[kFrame] = st.frame & 0xffff;
  row[kSkin] = st.skin;
  row[kEffects] = st.effects;
  row[kRenderFx] = st.renderfx;
  row[kSound] = st.sound & 0xffff;
  row[kEvent] = st.event & 0xff;
  row[kSolid] = static_cast<uint32_t>(st.solid);
  row[kMoreEffects] = st.more_effects;
  row[kAlpha] = st.alpha;
  row[kScale] = st.scale;
  row[kLoopVolume] = st.loop_volume;
  row[kLoopAttenuation] = st.loop_attenuation;
}

sv::Q2EntityState q2_native_row_state(const double* row, int& number) {
  const auto u = [&](int f) { return static_cast<uint32_t>(row[f]); };
  sv::Q2EntityState st;
  st.present = true;
  number = static_cast<int>(u(kNumber));
  for (int k = 0; k < 3; k++) {
    st.origin[k] = static_cast<int32_t>(row[kOriginX + k]);
    st.old_origin[k] = st.origin[k];
    st.angles[k] = static_cast<uint8_t>(u(kAngleX + k));
  }
  for (int k = 0; k < 4; k++) st.model[k] = static_cast<int>(u(kModel0 + k));
  st.frame = static_cast<int>(u(kFrame));
  st.skin = u(kSkin);
  st.effects = u(kEffects);
  st.renderfx = u(kRenderFx);
  st.sound = static_cast<int>(u(kSound));
  st.event = static_cast<int>(u(kEvent));
  st.solid = static_cast<int>(u(kSolid));
  st.more_effects = u(kMoreEffects);
  st.alpha = static_cast<uint8_t>(u(kAlpha));
  st.scale = static_cast<uint8_t>(u(kScale));
  st.loop_volume = static_cast<uint8_t>(u(kLoopVolume));
  st.loop_attenuation = static_cast<uint8_t>(u(kLoopAttenuation));
  return st;
}

void q2_native_move_write(const Q2NativeMove& m, uint8_t* out) {
  gn::Writer w = gn::make_writer(out, kQ2NativeMoveBytes);
  gn::write_u8(w, m.cmd.msec);
  for (const int16_t a : m.cmd.angles) gn::write_u16(w, static_cast<uint16_t>(a));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.forward));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.side));
  gn::write_u16(w, static_cast<uint16_t>(m.cmd.up));
  gn::write_u8(w, m.cmd.buttons);
  gn::write_u8(w, m.cmd.impulse);
  gn::write_u8(w, m.cmd.light);
  gn::write_u32(w, m.sequence);
  gn::write_u32(w, static_cast<uint32_t>(m.frame));
}

Q2NativeMove q2_native_move_read(const uint8_t* in) {
  gn::Reader r = gn::make_reader(in, kQ2NativeMoveBytes);
  Q2NativeMove m;
  m.cmd.msec = gn::read_u8(r);
  for (int16_t& a : m.cmd.angles) a = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.forward = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.side = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.up = static_cast<int16_t>(gn::read_u16(r));
  m.cmd.buttons = gn::read_u8(r);
  m.cmd.impulse = gn::read_u8(r);
  m.cmd.light = gn::read_u8(r);
  m.sequence = gn::read_u32(r);
  m.frame = static_cast<int32_t>(gn::read_u32(r));
  return m;
}

void q2_native_ents_start(Q2NativeEntsServer& e, gn::Node& node) {
  gn::ReplicateConfig c = config();
  c.visible = sees;
  gn::replicate_server_init(e.rep, q2_native_ents_schema(), c, node);
  e.id_of.assign(kRows, gn::kNoEntity);
  e.seen.assign(gn::kMaxPeers, {});
  e.taken.assign(gn::kMaxPeers, 0);
  e.on = true;
}

void q2_native_ents_receive(Q2NativeEntsServer& e, std::vector<Q2NativeMoveIn>& moves) {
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
      const Q2NativeMove m = q2_native_move_read(&c.inputs[k * n]);
      // A repeat the replication stood in for a long loss carries the move before it: the
      // rules' own count of the packets lost stands in for those.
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

void q2_native_ents_frame(Q2NativeEntsServer& e, const Q2NetServer& s) {
  if (!e.on || s.rules == nullptr) return;
  const sv::RulesCommon& rules = **s.rules;
  double row[kQ2RowFields];
  for (int n = 1; n < kRows; n++) {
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

void q2_native_ents_join(Q2NativeEntsClient& e, gn::Node& node, int server_peer) {
  gn::replicate_client_init(e.rep, q2_native_ents_schema(), config(), node, server_peer);
  e.on = true;
}

void q2_native_ents_tick(Q2NativeEntsClient& e) {
  if (!e.on) return;
  gn::replicate_client_receive(e.rep);
}

void q2_native_ents_move(Q2NativeEntsClient& e, const Q2NativeMove& m) {
  if (!e.on) return;
  uint8_t in[kQ2NativeMoveBytes];
  q2_native_move_write(m, in);
  gn::replicate_client_input(e.rep, in);
}

bool q2_native_ents_splice(Q2NativeEntsClient& e, sv::Q2Wire& wire, std::vector<uint8_t>& block) {
  if (!e.on || !e.rep.has_snapshot || wire.opt.ext >= 2) return false;
  const int level = wire.opt.ext;
  if (!e.scratch_ready) {
    client::q2_stream_begin(e.scratch);
    e.scratch_ready = true;
  }
  client::q2_scratch_clear(e.scratch);
  e.scratch.state.protocol = level > 0 ? 3433 + level : 34;  // the blocks' own form
  // The frame's message: its number, the frame it deltas from, and its list's end.
  size_t at = 0, frame_at = 0, frame_end = 0;
  bool found = false;
  std::string error;
  const std::span<const uint8_t> b(block);
  while (at < block.size()) {
    size_t end = 0;
    const bool is_frame = (block[at] & 31) == kFrameId;
    if (!client::q2_message_end(e.scratch, b, at, end, error) || end <= at) return false;
    if (is_frame) {
      frame_at = at;
      frame_end = end;
      found = true;
      break;
    }
    at = end;
  }
  if (!found || frame_end < frame_at + 11) return false;
  const int32_t number = i32_at(block, frame_at + 1), delta = i32_at(block, frame_at + 5);
  // What the viewer's reader holds to delta from: the frame it names, as written here.
  const Q2NativeEntsClient::Kept& base_kept = e.kept[static_cast<size_t>(delta) & 15];
  const bool have_base = delta > 0 && base_kept.number == delta;
  // The newest snapshot's rows, as the viewer's frame would have shown them.
  const gn::Snap& snap = e.rep.ring[e.rep.newest % e.rep.ring.size()];
  const bool fresh_snapshot = snap.tick != e.used_tick;
  e.used_tick = snap.tick;
  Q2NativeEntsClient::Kept& out = e.kept[static_cast<size_t>(number) & 15];
  out.number = number;
  out.entities.assign(static_cast<size_t>(kRows), sv::Q2EntityState{});
  const gn::Schema& schema = e.rep.schema;
  double row[kQ2RowFields] = {};
  for (const gn::Row& r : snap.rows) {
    for (int f = 0; f < kQ2RowFields; f++) row[f] = gn::dequantize(schema.spec[f], r.q[f]);
    int n = 0;
    sv::Q2EntityState st = q2_native_row_state(row, n);
    if (n <= 0 || n >= kRows) continue;
    if (!fresh_snapshot) st.event = 0;  // a snapshot's events go out once
    out.entities[static_cast<size_t>(n)] = st;
  }
  // The entries: a remove for what left, each shown entity's delta from what the reader holds,
  // and a new one whole (every field, so its baseline, which this end does not keep, is beside
  // the point; its old origin its own place).
  std::vector<uint8_t> entries;
  const sv::Q2EntityState zero;
  for (int n = 1; n < kRows; n++) {
    sv::Q2EntityState& s = out.entities[static_cast<size_t>(n)];
    const sv::Q2EntityState& was = have_base ? base_kept.entities[static_cast<size_t>(n)] : zero;
    const auto remove = [&] {
      sv::q2_write_entity_ext(entries, kRemove | (n >= 256 ? kNumberShort : 0u), n, s, s, level);
    };
    if (!s.present) {
      if (was.present) remove();
      continue;
    }
    const bool fresh = !was.present;
    const sv::Q2EntityState base = fresh ? every_field_off(s) : was;
    if (!fresh) std::memcpy(s.old_origin, was.origin, sizeof s.old_origin);
    if (wire.opt.protocol != 34) {
      sv::q2_entity_for_ext(wire, n, base, s);
      if (!s.present) {
        if (was.present) remove();
        continue;
      }
    }
    const bool player = n <= ge::shooter::kMaxClients;
    const uint64_t f = sv::q2_entity_flags_ext(base, s, n, fresh || player, level);
    if ((f & ~uint64_t{kNumberShort}) != 0) sv::q2_write_entity_ext(entries, f, n, base, s, level);
  }
  // In before the list's end (its last two bytes, the end entry).
  block.insert(block.begin() + static_cast<std::ptrdiff_t>(frame_end - 2), entries.begin(),
               entries.end());
  e.spliced++;
  return true;
}

}  // namespace shooters_edge::net
