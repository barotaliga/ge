// Quake II's protocol 34 entity and player deltas, written: the flags a change sets, an entity's
// entry and a player's state, and the frame's area bits (q2_wire.hpp). Pure: no runner and no
// map, so a network client and a demo writer link it without the server.
//
// ge:summary Quake II's wire codec: entity delta flags and entries, player state, area bits
// ge:keywords q2 wire packetentities playerinfo delta areabits codec netclient
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#include "shooters_edge/games/q2/server/q2_wire_internal.hpp"

namespace shooters_edge::server {

int32_t q2_map_checksum(std::span<const uint8_t> bsp) {
  return static_cast<int32_t>(ge::bsp::md4_word(bsp));
}

namespace detail::q2_wire {

// The bits of the fields an entity has three or four of, by index.
constexpr uint32_t kOriginBits[3] = {kOriginX, kOriginY, kOriginZ};
constexpr uint32_t kAngleBits[3] = {kAnglePitch, kAngleYaw, kAngleRoll};
constexpr uint32_t kModelBits[4] = {kModel, kModel2, kModel3, kModel4};

// The bits of the entries that differ between two arrays.
template <class T, size_t N>
uint32_t differing(const T (&was)[N], const T (&now)[N], const uint32_t (&bits)[N]) {
  uint32_t out = 0;
  for (size_t k = 0; k < N; k++)
    if (now[k] != was[k]) out |= bits[k];
  return out;
}

// The flags for a value's width: a byte (`lo`), a word below `long_from` (`hi`), else a long
// (both).
template <class T>
uint32_t width_bits(T v, uint32_t lo, uint32_t hi, T long_from) {
  if (v < 256) return lo;
  return v < long_from ? hi : (lo | hi);
}

// The flags a delta from `from` to `to` sets (`old` forces the old origin).
uint32_t delta_flags(const Q2EntityState& from, const Q2EntityState& to, int number, bool old) {
  uint32_t f = differing(from.origin, to.origin, kOriginBits) |
               differing(from.angles, to.angles, kAngleBits) |
               differing(from.model, to.model, kModelBits);
  if (to.frame != from.frame) f |= to.frame < 256 ? kFrameByte : kFrameShort;
  if (to.skin != from.skin) f |= width_bits<decltype(to.skin)>(to.skin, kSkinLo, kSkinHi, 65536);
  if (to.effects != from.effects)
    f |= width_bits<decltype(to.effects)>(to.effects, kEffectsLo, kEffectsHi, 32768);
  if (to.renderfx != from.renderfx)
    f |= width_bits<decltype(to.renderfx)>(to.renderfx, kRenderLo, kRenderHi, 32768);
  if (to.sound != from.sound) f |= kSoundBit;
  if (to.event) f |= kEvent;
  if (to.solid != from.solid) f |= kSolid;
  if (old || (to.renderfx & kBeam)) f |= kOldOrigin;
  if (number >= 256) f |= kNumberShort;
  return f;
}

void sized(Out& o, uint32_t v, bool lo, bool hi) {
  if (lo && hi)
    o.i32(static_cast<int32_t>(v));
  else if (hi)
    o.i16(static_cast<int32_t>(v));
  else
    o.u8(v);
}

// One entity entry: the header bytes, the number, the fields in the wire's order.
void write_entity(Out& o, uint32_t f, int number, const Q2EntityState& to, bool long_solid) {
  // The header: each byte above the first travels when it holds a bit, and the byte below it
  // says so.
  constexpr uint32_t kMore[3] = {kMore1, kMore2, kMore3};
  for (int byte = 3; byte >= 1; byte--)
    if (((f >> (8 * byte)) & 0xFFu) != 0) f |= kMore[byte - 1];
  o.u8(f & 0xFFu);
  for (int byte = 1; byte <= 3; byte++)
    if (f & kMore[byte - 1]) o.u8((f >> (8 * byte)) & 0xFFu);
  if (f & kNumberShort)
    o.i16(number);
  else
    o.u8(static_cast<uint32_t>(number));
  if (f & kRemove) return;
  for (int k = 0; k < 4; k++)
    if (f & kModelBits[k]) o.u8(static_cast<uint32_t>(to.model[k]));
  if (f & kFrameByte) o.u8(static_cast<uint32_t>(to.frame));
  if (f & kFrameShort) o.i16(to.frame);
  const struct {
    uint32_t value, lo, hi;
  } wide[] = {{to.skin, kSkinLo, kSkinHi},
              {to.effects, kEffectsLo, kEffectsHi},
              {to.renderfx, kRenderLo, kRenderHi}};
  for (const auto& w : wide)
    if (f & (w.lo | w.hi)) sized(o, w.value, (f & w.lo) != 0, (f & w.hi) != 0);
  for (int k = 0; k < 3; k++)
    if (f & kOriginBits[k]) o.i16(to.origin[k]);
  for (int k = 0; k < 3; k++)
    if (f & kAngleBits[k]) o.u8(to.angles[k]);
  if (f & kOldOrigin)
    for (const int32_t v : to.old_origin) o.i16(v);
  if (f & kSoundBit) o.u8(static_cast<uint32_t>(to.sound));
  if (f & kEvent) o.u8(static_cast<uint32_t>(to.event));
  if (f & kSolid) {
    if (long_solid)
      o.i32(q2_long_solid(to.solid));
    else
      o.i16(to.solid);
  }
}

void write_player(Out& o, const Q2PlayerState& a, const Q2PlayerState& b) {
  const auto same3 = [](const auto& x, const auto& y) {
    return x[0] == y[0] && x[1] == y[1] && x[2] == y[2];
  };
  uint16_t f = kGunIndex;  // always, as the game's own server sends it
  if (b.type != a.type) f |= kPmType;
  if (!same3(b.origin, a.origin)) f |= kPmOrigin;
  if (!same3(b.velocity, a.velocity)) f |= kPmVelocity;
  if (b.time != a.time) f |= kPmTime;
  if (b.flags != a.flags) f |= kPmFlags;
  if (b.gravity != a.gravity) f |= kPmGravity;
  if (!same3(b.delta_angles, a.delta_angles)) f |= kPmDelta;
  if (!same3(b.view_offset, a.view_offset)) f |= kViewOffset;
  if (!same3(b.view_angles, a.view_angles)) f |= kViewAngles;
  if (!same3(b.kick, a.kick)) f |= kKick;
  if (b.gun_frame != a.gun_frame) f |= kGunFrame;
  if (std::memcmp(b.blend, a.blend, sizeof b.blend) != 0) f |= kBlend;
  if (b.fov != a.fov) f |= kFov;
  if (b.rdflags != a.rdflags) f |= kRdFlags;
  o.u8(kPlayerInfo);
  o.i16(f);
  if (f & kPmType) o.u8(b.type);
  if (f & kPmOrigin)
    for (const int32_t v : b.origin) o.i16(v);
  if (f & kPmVelocity)
    for (const int32_t v : b.velocity) o.i16(v);
  if (f & kPmTime) o.u8(b.time);
  if (f & kPmFlags) o.u8(b.flags);
  if (f & kPmGravity) o.i16(b.gravity);
  if (f & kPmDelta)
    for (const int16_t v : b.delta_angles) o.i16(v);
  if (f & kViewOffset)
    for (const int8_t v : b.view_offset) o.u8(static_cast<uint8_t>(v));
  if (f & kViewAngles)
    for (const int16_t v : b.view_angles) o.i16(v);
  if (f & kKick)
    for (const int8_t v : b.kick) o.u8(static_cast<uint8_t>(v));
  if (f & kGunIndex) o.u8(b.gun_index);
  if (f & kGunFrame) {
    o.u8(b.gun_frame);
    for (const int8_t v : b.gun_offset) o.u8(static_cast<uint8_t>(v));
    for (const int8_t v : b.gun_angles) o.u8(static_cast<uint8_t>(v));
  }
  if (f & kBlend)
    for (const uint8_t v : b.blend) o.u8(v);
  if (f & kFov) o.u8(b.fov);
  if (f & kRdFlags) o.u8(b.rdflags);
  uint32_t mask = 0;
  for (int i = 0; i < 32; i++)
    if (b.stats[i] != a.stats[i]) mask |= 1u << i;
  o.i32(static_cast<int32_t>(mask));
  for (int i = 0; i < 32; i++)
    if (mask & (1u << i)) o.i16(b.stats[i]);
}

}  // namespace detail::q2_wire

using namespace detail::q2_wire;

uint32_t q2_entity_flags(const Q2EntityState& from, const Q2EntityState& to, int number, bool old) {
  return delta_flags(from, to, number, old);
}

void q2_write_entity(std::vector<uint8_t>& out, uint32_t flags, int number,
                     const Q2EntityState& to) {
  Out o{out};
  write_entity(o, flags, number, to);
}

void q2_write_player(std::vector<uint8_t>& out, const Q2PlayerState& from,
                     const Q2PlayerState& to) {
  Out o{out};
  write_player(o, from, to);
}

void q2_write_area_bits(std::vector<uint8_t>& out, const Q2Wire& w) {
  if (w.area_bits.empty()) {
    out.push_back(32);
    out.insert(out.end(), 32, 0xFF);
    return;
  }
  out.push_back(static_cast<uint8_t>(w.area_bits.size()));
  out.insert(out.end(), w.area_bits.begin(), w.area_bits.end());
}

}  // namespace shooters_edge::server
