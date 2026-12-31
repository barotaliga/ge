// The hosted game library's calls, the parts their files share: the host being called, the
// limits, leaving a call, formatting, events and reach. Not part of the public API
// (q2_native_host.hpp).
//
// ge:summary The hosted game library's calls: the helpers and cross-file calls of
// ge:summary q2_native_calls*.cpp
// ge:keywords game-library native-calls native-helpers
// ge:skill shooter mod
// ge:test tests/shooters_edge_q2_native_test.cpp
#pragma once

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>

#include "bsp/areas.hpp"
#include "shooter/turned.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_native_host.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::server {
namespace detail::q2_native_calls {
namespace sh = ge::shooter;
namespace br = ge::bsp;
namespace cp = ge::classic::protocol;
using native::NativeEntityHead;
using native::NativeMoveBlock;
using native::NativeTrace;

inline NativeHost* g_host = nullptr;  // the host whose library is being called

constexpr uint8_t kSvcSound = 9, kSvcPrint = 10, kSvcCenterPrint = 15;
constexpr int32_t kContentsMonster = 0x2000000, kContentsDeadMonster = 0x4000000;
constexpr size_t kMostMessage = 1400;
constexpr int kChanNoHearing = 8, kChanReliable = 16;

// Leaves the library's call (`error` and the faults the interface makes fatal); never returns.
// The text is set before the jump, so no string of the caller's frame is alive across it (a jump
// skips destructors): callers that build one assign `error_text` and call `leave`.
[[noreturn]] inline void leave(NativeHost& h) {
  h.dead = true;
  if (h.jump != nullptr) std::longjmp(*h.jump, 1);  // NOLINT(cert-err52-cpp): the interface's own
  std::abort();
}

[[noreturn]] inline void fail(NativeHost& h, const char* text) {
  h.error_text = text;
  leave(h);
}

inline std::string vformat(const char* fmt, va_list ap, size_t most) {
  std::string out(most, '\0');
  // NOLINTNEXTLINE(clang-analyzer-valist.Uninitialized): each caller starts `ap`
  const int n = std::vsnprintf(out.data(), most, fmt != nullptr ? fmt : "", ap);
  out.resize(n < 0 ? 0 : std::min(size_t(n), most - 1));
  return out;
}

inline int slot_of(const NativeHost& h, const NativeEntityHead* e) {
  const int n = h.number_of(e);
  return n >= 1 && n <= h.max_clients ? n - 1 : -1;
}

inline void put(std::vector<uint8_t>& to, const std::vector<uint8_t>& bytes) {
  to.insert(to.end(), bytes.begin(), bytes.end());
}

inline sh::Vec3f vec(const float* v) {
  return v != nullptr ? sh::Vec3f{v[0], v[1], v[2]} : sh::Vec3f{};
}

// The same effect as an event for the window's own game (rules_runner.hpp's `out`): `to` a bit
// per slot.
inline NetEvent& add_event(NativeHost& h, EventKind kind, uint32_t to, bool reliable,
                           std::string text) {
  NetEvent& ev = h.s->out.events.emplace_back();
  ev.kind = kind;
  ev.to = to;
  ev.reliable = reliable;
  ev.time = h.clock;
  ev.text = std::move(text);
  h.s->out.events_total++;
  return ev;
}

// Every slot in the game, as event bits.
inline uint32_t begun_bits(const NativeHost& h) {
  uint32_t to = 0;
  for (int i = 0; i < h.max_clients && i < 32; i++)
    if (h.begun[i]) to |= uint32_t(1) << i;
  return to;
}

// The cluster of the point, or -1 outside every one.
inline int32_t cluster_at(const NativeHost& h, const float* p) {
  if (!h.map || h.map->leaves.empty()) return 0;
  const uint32_t leaf = br::leaf_at(*h.map, p);
  return leaf < h.map->leaves.size() ? h.map->leaves[leaf].cluster : -1;
}

bool area_joined(const NativeHost& h, const float* a, const float* b);

// Whether a message at `origin` (in cluster `from`) reaches slot `slot` (`see`: the visible set,
// else the hearable): the slot's entity's origin, not its eye, in the set, and its area joined to
// the point's through the open portals.
inline bool reaches(const NativeHost& h, const float* origin, int32_t from, int slot, bool see) {
  const NativeEntityHead* e = h.entity(slot + 1);
  const int32_t to = cluster_at(h, e->s.origin);
  if (from < 0 || to < 0) return false;
  if (!h.map) return true;  // a map of clip hulls: every point in every set
  if (!(see ? br::cluster_sees(*h.map, from, to) : br::cluster_hears(*h.map, from, to)))
    return false;
  return area_joined(h, origin, e->s.origin);
}

// The bytes to every slot `to` reaches (0 all, 1 hearable, 2 visible; reliable or not).
inline void send_to(NativeHost& h, const float* origin, int to, bool reliable,
                    const std::vector<uint8_t>& bytes) {
  const int32_t from = to == 0 ? 0 : cluster_at(h, origin);
  for (int i = 0; i < h.max_clients; i++) {
    if (!h.connected[i] || (!reliable && !h.begun[i])) continue;
    if (to != 0 && !reaches(h, origin, from, i, to == 2)) continue;
    put(reliable ? h.s->raw.reliable[i] : h.s->raw.datagram[i], bytes);
  }
}

inline void text_message(std::vector<uint8_t>& b, uint8_t id, int level, const std::string& text) {
  b.push_back(id);
  if (level >= 0) b.push_back(static_cast<uint8_t>(level));
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
}

// --- prints ---

// Whether a print of `level` reaches the player in `slot` by the `msg` level in its user info.
inline bool print_reaches_slot(const NativeHost& h, int slot, int level) {
  int msg = 0;
  for (const auto& [k, v] : h.s->clients[slot].userinfo)
    if (k == "msg") msg = cp::msg_level_of(v);
  return cp::print_reaches(level, msg, false);
}

// Calls one piece makes into another.
bool touches(const float* lo, const float* hi, const NativeEntityHead* e);
void fill_plane(native::NativePlane& p, const float n[3], float d);
NativeTrace brush_trace(NativeHost& h, uint32_t model, const float* origin, const float* start,
                        const float* mins, const float* maxs, const float* end, int mask);
bool turned_angles(const NativeEntityHead* e, sh::Vec3f& a);
NativeTrace turned_trace(NativeHost& h, uint32_t model, const float* origin, sh::Vec3f angles,
                         const float* start, const float* mins, const float* maxs, const float* end,
                         int mask);
uint32_t brush_model(const NativeHost& h, const NativeEntityHead* e);
ge::classic::Q2Trace move_trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                sh::Vec3f end);
ge::classic::Q2Trace move_trace_mask(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                     sh::Vec3f end, int32_t mask);
ge::classic::Q2Trace move_trace_new(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                    sh::Vec3f end);
void write(NativeHost& h, uint32_t v, int bytes);
void c_tag_free(void* p);

// Each piece fills its own calls into the table (q2_native_calls.cpp: native_fill_imports).
void fill_world_imports(native::NativeImports& t);
void fill_wire_imports(native::NativeImports& t);

}  // namespace detail::q2_native_calls

}  // namespace shooters_edge::server
