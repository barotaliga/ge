// The hosted game library's calls on the move and the wire (q2_native.hpp; each call's duties
// are porting/shooters-edge/q2-game-library.md § 2): the player move, effects, multicast and
// unicast, the writes, and tagged memory.
//
// ge:summary The hosted game library's move and wire calls: pmove, multicast, writes, tag memory
// ge:keywords game-library native-calls pmove multicast unicast write-byte tag-malloc
// ge:skill shooter mod
// ge:test tests/shooters_edge_q2_native_test.cpp
#include "shooters_edge/games/q2/server/q2_native_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_native_calls;

namespace detail::q2_native_calls {

template <class Block>
int32_t move_contents(void* ctx, sh::Vec3f p) {
  const auto* pm = static_cast<const Block*>(ctx);
  const float q[3] = {p.x, p.y, p.z};
  return pm->pointcontents(q);
}

// One command through Quake II's move, for either interface's move record: the original's 16-bit
// state, or the newer one's 32-bit state, its ladder mask and flag and its ground plane.
template <class Block>
void run_pmove(Block* pm) {
  constexpr bool kNew = std::is_same_v<Block, native::NativeMoveBlockNew>;
  NativeHost& h = *g_host;
  ge::classic::Q2Move m;
  m.s.type = static_cast<ge::classic::Q2Type>(pm->s.type);
  for (int k = 0; k < 3; k++) {
    m.s.origin[k] = pm->s.origin[k];
    m.s.velocity[k] = pm->s.velocity[k];
    m.s.delta_angles[k] = pm->s.delta_angles[k];
    m.cmd.angles[k] = pm->cmd.angles[k];
  }
  m.s.flags = pm->s.flags;
  m.s.time = pm->s.time;
  m.s.gravity = pm->s.gravity;
  m.cmd.msec = pm->cmd.msec;
  m.cmd.buttons = pm->cmd.buttons;
  m.cmd.forward = pm->cmd.forward;
  m.cmd.side = pm->cmd.side;
  m.cmd.up = pm->cmd.up;
  m.cmd.impulse = pm->cmd.impulse;
  m.cmd.light = pm->cmd.light;
  m.changed = pm->snapinitial != 0;
  m.air_accelerate = h.air_accelerate;
  if constexpr (kNew) {
    m.ladder_mask = true;
    m.ladder_flag = true;
  }
  native_move_ranges(h, m);
  if (h.thinking >= 0 && h.thinking < h.max_clients) {  // the server's defaults when none thinks
    const int protocol = h.s->clients[size_t(h.thinking)].protocol;
    if (protocol != 0) ge::classic::q2_fly_for_protocol(m, protocol);
  }
  if (h.worn_feel != nullptr) ge::classic::q2_feel(m, *h.worn_feel);  // another game's physics
  ge::classic::Q2World world{pm, move_trace, move_contents<Block>};
  if constexpr (kNew) {
    world.trace = move_trace_new;
    world.trace_mask = move_trace_mask;
  }
  ge::classic::q2_move(m, world);
  using Packed = std::remove_reference_t<decltype(pm->s.origin[0])>;
  using Bits = std::remove_reference_t<decltype(pm->s.flags)>;
  pm->s.type = static_cast<int32_t>(m.s.type);
  for (int k = 0; k < 3; k++) {
    pm->s.origin[k] = static_cast<Packed>(m.s.origin[k]);
    pm->s.velocity[k] = static_cast<Packed>(m.s.velocity[k]);
    pm->s.delta_angles[k] = m.s.delta_angles[k];
  }
  pm->s.flags = static_cast<Bits>(m.s.flags);
  pm->s.time = static_cast<Bits>(m.s.time);
  pm->s.gravity = m.s.gravity;
  pm->numtouch = std::min(m.touches, native::kNativeTouch);
  for (int i = 0; i < pm->numtouch; i++) pm->touchents[i] = h.entity(std::max(0, m.touch[i]));
  pm->view_angles[0] = m.view_angles.x;
  pm->view_angles[1] = m.view_angles.y;
  pm->view_angles[2] = m.view_angles.z;
  pm->view_height = m.view_height;
  const float lo[3] = {m.mins.x, m.mins.y, m.mins.z}, hi[3] = {m.maxs.x, m.maxs.y, m.maxs.z};
  std::memcpy(pm->mins, lo, sizeof lo);
  std::memcpy(pm->maxs, hi, sizeof hi);
  pm->groundentity = m.ground_entity >= 0 ? h.entity(m.ground_entity) : nullptr;
  if constexpr (kNew) {
    const ge::classic::Q2Plane& g = m.ground_plane;
    pm->groundplane = {{g.normal.x, g.normal.y, g.normal.z}, g.dist, g.type, g.signbits, {0, 0}};
  }
  pm->watertype = m.water_type;
  pm->waterlevel = m.water_level;
}

// The game's move call: the record is the newer interface's when the library is.
void c_pmove(NativeMoveBlock* pm) {
  if (g_host->new_interface)
    run_pmove(reinterpret_cast<native::NativeMoveBlockNew*>(pm));
  else
    run_pmove(pm);
}

// --- messages ---

// A temporary entity the game multicast, as the named effect the window's game draws (the kinds
// and payloads Quake II's recordings carry, games/q2/client/q2_demo_dm2.cpp): a hit's sparks,
// blood, a blast, a teleport's flash, the rail's line. Other kinds go to real clients alone.
void effect_event(NativeHost& h, const std::vector<uint8_t>& b) {
  if (b.size() < 8 || b[0] != 3) return;
  const auto at = [&b](size_t i) {
    sh::Vec3f v;
    float* c[3] = {&v.x, &v.y, &v.z};
    for (size_t k = 0; k < 3; k++)
      *c[k] =
          static_cast<float>(static_cast<int16_t>(b[i + 2 * k] | (b[i + 2 * k + 1] << 8))) * 0.125f;
    return v;
  };
  const char* name = nullptr;
  switch (b[1]) {
    case 0:
    case 4:
    case 14:
      name = "te_gunshot";
      break;
    case 1:
    case 26:
    case 42:
      name = "te_blood";
      break;
    case 2:
    case 9:
    case 12:
    case 13:
    case 30:
    case 43:
    case 44:
    case 46:
    case 55:
      name = "te_sparks";
      break;
    case 5:
    case 6:
    case 7:
    case 8:
    case 17:
    case 18:
    case 20:
    case 21:
    case 28:
    case 35:
    case 47:
    case 51:
    case 53:
    case 54:
      name = "te_explosion1";
      break;
    case 22:
    case 48:
      name = "te_teleport";
      break;
    case 3: {
      if (b.size() < 14) return;
      const sh::Vec3f to = at(8);
      NetEvent& ev = add_event(h, EventKind::trail_effect, begun_bits(h), false, "te_railtrail");
      ev.origin = at(2);
      ev.values[0] = to.x;
      ev.values[1] = to.y;
      ev.values[2] = to.z;
      return;
    }
    default:
      return;
  }
  NetEvent& ev = add_event(h, EventKind::point_effect, begun_bits(h), false, name);
  ev.origin = at(2);
  // A hit's kinds carry the surface's way after the point: the direction table's entry.
  const uint8_t kind = b[1];
  const bool way = kind == 0 || kind == 1 || kind == 2 || kind == 4 || kind == 9 || kind == 12 ||
                   kind == 13 || kind == 14;
  if (way && b.size() >= 9 && b[8] < ge::classic::protocol::kDirections) {
    const auto& d = ge::classic::protocol::directions()[b[8]];
    ev.values[0] = d[0];
    ev.values[1] = d[1];
    ev.values[2] = d[2];
  }
}

void c_multicast(const float* origin, int to) {
  NativeHost& h = *g_host;
  if (to < 0 || to > 5) {
    h.error_text = "a message sent to no kind of set (" + std::to_string(to) + ")";
    leave(h);
  }
  const std::vector<uint8_t> bytes = std::move(h.buf);
  h.buf.clear();
  send_to(h, origin, to % 3 == 0 ? 0 : to % 3 == 1 ? 1 : 2, to >= 3, bytes);
  effect_event(h, bytes);
}

// A layout program (message 4 and its text) or the inventory (5 and 256 counts) sent to a slot,
// kept for the window's game.
void keep_shown(NativeHost& h, int slot, const std::vector<uint8_t>& b) {
  if (slot < 0 || slot >= 32 || b.empty()) return;
  if (b[0] == 4) {
    const auto end = std::find(b.begin() + 1, b.end(), uint8_t{0});
    h.layout[slot].assign(b.begin() + 1, end);
  } else if (b[0] == 5 && b.size() >= 1 + 2 * 256) {
    h.inventory[slot].resize(256);
    for (size_t k = 0; k < 256; k++)
      h.inventory[slot][k] = static_cast<int16_t>(b[1 + 2 * k] | (b[2 + 2 * k] << 8));
  }
}

void c_unicast(NativeEntityHead* ent, int reliable) {
  NativeHost& h = *g_host;
  const int slot = slot_of(h, ent);
  if (ent == nullptr || slot < 0) return;  // the bytes wait for the next message
  keep_shown(h, slot, h.buf);
  put(reliable != 0 ? h.s->raw.reliable[slot] : h.s->raw.datagram[slot], h.buf);
  h.buf.clear();
}

void write(NativeHost& h, uint32_t v, int bytes) {
  if (h.buf.size() + size_t(bytes) > kMostMessage) fail(h, "the game's message overflowed");
  for (int k = 0; k < bytes; k++) h.buf.push_back(static_cast<uint8_t>((v >> (8 * k)) & 0xFF));
}

void c_write_char(int c) { write(*g_host, static_cast<uint32_t>(c), 1); }
void c_write_byte(int c) { write(*g_host, static_cast<uint32_t>(c), 1); }
void c_write_short(int c) { write(*g_host, static_cast<uint32_t>(c), 2); }
void c_write_long(int c) { write(*g_host, static_cast<uint32_t>(c), 4); }
void c_write_float(float f) {
  uint32_t u = 0;
  std::memcpy(&u, &f, sizeof u);
  write(*g_host, u, 4);
}
void c_write_string(const char* s) {
  NativeHost& h = *g_host;
  for (const char* p = s; p != nullptr && *p != 0; p++) write(h, static_cast<uint8_t>(*p), 1);
  write(h, 0, 1);
}
// A position: three words of eighths, or under the extended limits' second level three 23-bit
// coordinates (absolute), as that level's clients read every position.
void c_write_position(const float* p) {
  NativeHost& h = *g_host;
  for (int k = 0; k < 3; k++) {
    const auto v = static_cast<int32_t>(p[k] * 8);
    if (h.ext < 2) {
      write(h, static_cast<uint32_t>(v), 2);
      continue;
    }
    uint8_t b[3];
    ge::net::Writer w = ge::net::make_writer(b, sizeof b);
    ge::classic::protocol::write_q2_coord23(w, v, 0);
    for (size_t i = 0; i < w.size; i++) write(h, b[i], 1);
  }
}
// The direction's index into the protocol's table of 162 directions (a missing one: 0).
void c_write_dir(const float* d) {
  write(*g_host, d != nullptr ? static_cast<uint32_t>(cp::direction_index(d)) : 0u, 1);
}
void c_write_angle(float f) {
  write(*g_host, static_cast<uint32_t>(static_cast<int32_t>(f * 256.0f / 360.0f)), 1);
}

// --- memory ---

void* c_tag_malloc(int size, int tag) {
  NativeHost& h = *g_host;
  if (size < 0) fail(h, "the game asked for a negative amount of memory");
  void* p = std::calloc(size_t(std::max(size, 1)), 1);
  if (p == nullptr) fail(h, "out of memory for the game");
  h.blocks[p] = tag < 0 || tag > 65535 ? 0 : tag;
  return p;
}

void c_tag_free(void* p) {
  NativeHost& h = *g_host;
  if (p == nullptr) return;
  const auto at = h.blocks.find(p);
  if (at == h.blocks.end()) fail(h, "the game freed memory it was never given");
  h.blocks.erase(at);
  std::free(p);
}

void c_free_tags(int tag) {
  NativeHost& h = *g_host;
  if (tag < 1 || tag > 65535) return;
  for (auto it = h.blocks.begin(); it != h.blocks.end();) {
    if (it->second == tag) {
      std::free(it->first);
      it = h.blocks.erase(it);
    } else {
      ++it;
    }
  }
}

void fill_wire_imports(native::NativeImports& t) {
  t.pmove = c_pmove;
  t.multicast = c_multicast;
  t.unicast = c_unicast;
  t.write_char = c_write_char;
  t.write_byte = c_write_byte;
  t.write_short = c_write_short;
  t.write_long = c_write_long;
  t.write_float = c_write_float;
  t.write_string = c_write_string;
  t.write_position = c_write_position;
  t.write_dir = c_write_dir;
  t.write_angle = c_write_angle;
  t.tag_malloc = c_tag_malloc;
  t.tag_free = c_tag_free;
  t.free_tags = c_free_tags;
}

}  // namespace detail::q2_native_calls

void native_note_turns(NativeQ2& s) {
  NativeHost& h = *s.host;
  constexpr float kDegreesATurn = 360.0f / 65536;
  for (int i = 0; i < h.max_clients && i < 32; i++) {
    const NativeEntityHead* e = h.entity(i + 1);
    NativeHost::View& v = h.views[i];
    if (!h.begun[i] || e->client == nullptr) {
      v = {};
      continue;
    }
    h.with_player(e, [&](const auto& ps) {
      const bool living = ps.stats[1] > 0;
      const auto& now = ps.move.delta_angles;
      if (!std::equal(now, now + 3, v.told)) {
        std::copy(now, now + 3, v.told);
        float to[3];
        for (int k = 0; k < 3; k++)
          to[k] = float(static_cast<int16_t>(v.named[k] + now[k])) * kDegreesATurn;
        s.sv.edicts[size_t(i) + 1].v_angle = {to[0], to[1], to[2]};  // before the next rows
        s.tell_turn(i, v.alive && living, {to[0], to[1], to[2]}, v.told);
      }
      v.alive = living;
    });
  }
}

}  // namespace shooters_edge::server
