// Quake II's client recording read frame by frame, the parts its files share: the settings
// strings' layouts, the limits, the reads of points, angles and entity deltas. Not part of the
// public API (q2_demo_dm2.hpp).
//
// ge:summary Quake II's .dm2 reader: the layouts, limits and reads shared by q2_demo_dm2*.cpp
// ge:keywords q2 dm2 int23 entity-delta dm2-reader-helpers
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_q2_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/client/q2_flash_fx.hpp"
#include "shooters_edge/games/q2/client/q2_temp_fx.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

namespace shooters_edge::client {
namespace detail::q2_demo_dm2 {
// A server info line stuffed at the signon ("//info cr_items q1\n", games/q2/server/q2_wire.hpp's
// `kStuffedInfo`) set in `info`: true; false when the line is not one.
inline bool read_stuffed_info(std::string_view text,
                              std::vector<std::pair<std::string, std::string>>& info) {
  if (text.substr(0, server::kStuffedInfo.size()) != server::kStuffedInfo) return false;
  text.remove_prefix(server::kStuffedInfo.size());
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.remove_suffix(1);
  const size_t space = text.find(' ');
  if (space == std::string_view::npos || space == 0) return true;  // a damaged one: dropped
  std::string key(text.substr(0, space)), value(text.substr(space + 1));
  for (auto& [k, v] : info)
    if (k == key) {
      v = std::move(value);
      return true;
    }
  info.emplace_back(std::move(key), std::move(value));
  return true;
}

// The message ids.
enum : uint8_t {
  kBad = 0,
  kMuzzleFlash = 1,
  kMuzzleFlash2 = 2,
  kTempEntity = 3,
  kLayout = 4,
  kInventory = 5,
  kNop = 6,
  kDisconnect = 7,
  kReconnect = 8,
  kSound = 9,
  kPrint = 10,
  kStuffText = 11,
  kServerData = 12,
  kConfigString = 13,
  kSpawnBaseline = 14,
  kCenterPrint = 15,
  kDownload = 16,
  kPlayerInfo = 17,
  kPacketEntities = 18,
  kDeltaPacketEntities = 19,
  kFrame = 20,
  kGeVoice = 121,   // the game's own: a voice (net/voice_route.hpp)
  kGeFeel = 122,    // the game's own: the move's feel (games/q2/net/q2_net_server.cpp)
  kGeOrigin = 123,  // the game's own, only to a client that agreed it (q2_net_server.hpp)
  kGeMoves = 124,   // the game's own too: the other players' moves
  kGeStats = 125,   // and every player's state, in a multiview recording's view (q2_demo_mvd2.hpp)
  kGeShare = 126,   // and the easy jump's share (games/q2/net/q2_net_server.hpp)
  kGeAccountKey = 127,  // and the tag of its logins' key
  kGeBack = 119,        // and an item taken and when it comes back
  kGeSheet = 120,       // and a part of the settings sheet (games/q2/net/q2_votes.hpp)
  kGeArsenal = 118,     // and the weapons held and the ammunition (games/q2/net/q2_net_server.hpp)
  kGeMoved = 117,       // and the newest of the player's moves through the node run
  kGeMatch = 114,       // and the match's phase (net/ge_ext.hpp)
  kGeMatchKept = 116,   // the same as recordings hold it; never sent (a frame's id, q2_proto_in)
  kGeScores = 115,      // and every player's frags (net/ge_ext.hpp)
  kGeRoster = 111,   // and every player's frags and ping as the server's status answer tells them
  kGeWatched = 112,  // and the commands of the player followed (net/ge_ext.hpp)
};

// The settings strings' ranges: protocol 34's, and the extended limits' (3434 to 3436), whose
// lists are longer and start further on.
struct CsLayout {
  int max_clients, models, sounds, images, skins, general, max;
};
constexpr CsLayout kClassicCs{30, 32, 288, 544, 1312, 1568, 2080};
constexpr CsLayout kExtendedCs{60, 62, 8254, 10302, 12862, 13118, 13630};
constexpr int kCsStatusBar = 5;  // the bar's program, in either layout (its items: skins - 256)
constexpr int kMostEntities = 1024, kMostEntitiesExt = 8192;
constexpr int kMostBlock = 1400;      // the protocol's largest message
constexpr int kMostBlockExt = 32768;  // an extended recording's

// The extended recording's level: 0 protocol 34 and older, 1 3434 (wider fields), 2 3435 (int23
// points, 64 stats), 3 3436 (fog).
inline int ext_of(int protocol) {
  return protocol >= 3434 && protocol <= 3436 ? protocol - 3433 : 0;
}
inline const CsLayout& layout_of(int protocol) {
  return ext_of(protocol) > 0 ? kExtendedCs : kClassicCs;
}
inline int most_entities(int protocol) {
  return ext_of(protocol) > 0 ? kMostEntitiesExt : kMostEntities;
}
constexpr int kDirections = ge::classic::protocol::kDirections;

// The entity header's flag bits.
enum : uint32_t {
  kOriginX = 1u << 0,
  kOriginY = 1u << 1,
  kAngle2 = 1u << 2,
  kAngle3 = 1u << 3,
  kFrame8 = 1u << 4,
  kEvent = 1u << 5,
  kRemove = 1u << 6,
  kMore1 = 1u << 7,
  kNumber16 = 1u << 8,
  kOriginZ = 1u << 9,
  kAngle1 = 1u << 10,
  kModel = 1u << 11,
  kRenderFxLow = 1u << 12,
  kEffectsLow = 1u << 14,
  kMore2 = 1u << 15,
  kSkinLow = 1u << 16,
  kFrame16 = 1u << 17,
  kRenderFxHigh = 1u << 18,
  kEffectsHigh = 1u << 19,
  kModel2 = 1u << 20,
  kModel3 = 1u << 21,
  kModel4 = 1u << 22,
  kMore3 = 1u << 23,
  kOldOrigin = 1u << 24,
  kSkinHigh = 1u << 25,
  kSoundBit = 1u << 26,
  kSolid = 1u << 27,
};

// The player state's flag bits.
enum : uint16_t {
  kPmType = 1 << 0,
  kPmOrigin = 1 << 1,
  kPmVelocity = 1 << 2,
  kPmTime = 1 << 3,
  kPmFlags = 1 << 4,
  kPmGravity = 1 << 5,
  kPmDelta = 1 << 6,
  kViewOffset = 1 << 7,
  kViewAngles = 1 << 8,
  kKick = 1 << 9,
  kBlend = 1 << 10,
  kFov = 1 << 11,
  kGunModel = 1 << 12,
  kGunFrame = 1 << 13,
  kRdFlags = 1 << 14,
};

// The stats the status bar's program draws as its big numbers, and the one that says which of them
// a blow just took from.
constexpr int kSeqHealth = 1, kSeqAmmo = 3, kSeqArmour = 5, kSeqFlashes = 15, kSeqChase = 16;
// The entity events (the event byte) and the sound channels they play on.
constexpr int kSqTeleporterBit = 131072;  // an entity's effect: the pad's fountain
constexpr int kEvItemRespawn = 1, kEvFootstep = 2, kEvFallShort = 3, kEvFall = 4, kEvFallFar = 5,
              kEvPlayerTeleport = 6;
constexpr int kChanAuto = 0, kChanWeapon = 1, kChanBody = 4;

using Frame = std::vector<std::pair<int, DemoEntity>>;

// An int23 coordinate in 1/8 unit: a word whose bit 0 clear makes bits 1 to 15 a delta from
// `base`; set, a byte more and bits 1 to 23 are the value itself.
inline int32_t int23(DemoMsg& m, int32_t base) {
  const uint32_t w = static_cast<uint32_t>(m.u16());
  if ((w & 1u) == 0) {
    int32_t d = static_cast<int32_t>(w >> 1);
    if (d >= 1 << 14) d -= 1 << 15;
    return base + d;
  }
  int32_t v = static_cast<int32_t>((w | static_cast<uint32_t>(m.u8()) << 16) >> 1);
  if (v >= 1 << 22) v -= 1 << 23;
  return v;
}
inline float coord(DemoMsg& m) {
  return static_cast<float>(m.int23 ? int23(m, 0) : m.i16()) * 0.125f;
}
inline sh::Vec3f pos(DemoMsg& m) {
  const float x = coord(m), y = coord(m), z = coord(m);
  return {x, y, z};
}
// An entity's origin coordinate: a short, or on 3435 on an int23 against its base's (the base
// is a whole number of eighths, exact in a float under 2^24 eighths, so the cast is exact).
inline float origin_coord(DemoMsg& m, float base) {
  if (!m.int23) return static_cast<float>(m.i16()) * 0.125f;
  return static_cast<float>(int23(m, static_cast<int32_t>(base * 8.0f))) * 0.125f;
}
inline float angle8(DemoMsg& m) { return static_cast<float>(m.i8()) * (360.0f / 256.0f); }
inline float angle16(int16_t a) { return static_cast<float>(a) * (360.0f / 65536.0f); }

// The extended header's bits (3434 on): bit 31 a fifth byte (bits 32 to 39).
constexpr uint64_t kMore4 = 1ull << 31, kModel16 = 1ull << 28, kMoreFxLow = 1ull << 29,
                   kAlpha = 1ull << 30, kScale = 1ull << 32, kMoreFxHigh = 1ull << 33;

// The entity header: its flags and number. `ext` (3434 on) reads a fifth flags byte.
inline uint64_t entity_bits(DemoMsg& m, int& number, int ext) {
  uint64_t bits = static_cast<uint32_t>(m.u8());
  if ((bits & kMore1) != 0) bits |= static_cast<uint64_t>(m.u8()) << 8;
  if ((bits & kMore2) != 0) bits |= static_cast<uint64_t>(m.u8()) << 16;
  if ((bits & kMore3) != 0) bits |= static_cast<uint64_t>(m.u8()) << 24;
  if (ext > 0 && (bits & kMore4) != 0) bits |= static_cast<uint64_t>(m.u8()) << 32;
  number = (bits & kNumber16) != 0 ? m.u16() : m.u8();
  return bits;
}

// A size picked by two flags of the header: low alone a byte, high alone a short, both a long.
inline int32_t sized64(DemoMsg& m, uint64_t bits, uint64_t low, uint64_t high) {
  if ((bits & low) != 0 && (bits & high) != 0) return m.i32();
  if ((bits & low) != 0) return m.u8();
  if ((bits & high) != 0) return m.i16();
  return 0;
}

// The entity's fields after its number, onto `e` (its base). `ext` as `ext_of`: model indices
// shorts under bit 28, the sound a word, the solid a long, then more effects, alpha and scale.
// One entity's update over `e`; `event` (when given) its event byte, 0 when the update has none.
inline void entity_delta(DemoMsg& m, uint64_t bits, DemoEntity& e, int ext, int* event = nullptr) {
  const bool wide_model = ext > 0 && (bits & kModel16) != 0;
  const auto model = [&] { return wide_model ? m.u16() : m.u8(); };
  if ((bits & kModel) != 0) e.model = model();
  if ((bits & kModel2) != 0) e.more[0] = model();
  if ((bits & kModel3) != 0) e.more[1] = model();
  if ((bits & kModel4) != 0) e.more[2] = model();
  if ((bits & kFrame8) != 0) e.frame = m.u8();
  if ((bits & kFrame16) != 0) e.frame = m.i16();
  if ((bits & (kSkinLow | kSkinHigh)) != 0) e.skin = sized64(m, bits, kSkinLow, kSkinHigh);
  if ((bits & (kEffectsLow | kEffectsHigh)) != 0)
    e.effects = sized64(m, bits, kEffectsLow, kEffectsHigh);
  if ((bits & (kRenderFxLow | kRenderFxHigh)) != 0)
    e.render_fx = sized64(m, bits, kRenderFxLow, kRenderFxHigh);
  if ((bits & kOriginX) != 0) e.origin.x = origin_coord(m, e.origin.x);
  if ((bits & kOriginY) != 0) e.origin.y = origin_coord(m, e.origin.y);
  if ((bits & kOriginZ) != 0) e.origin.z = origin_coord(m, e.origin.z);
  if ((bits & kAngle1) != 0) e.angles.x = angle8(m);
  if ((bits & kAngle2) != 0) e.angles.y = angle8(m);
  if ((bits & kAngle3) != 0) e.angles.z = angle8(m);
  if ((bits & kOldOrigin) != 0) e.beam_end = pos(m);
  if ((bits & kSoundBit) != 0) {
    if (ext > 0) {  // the index in bits 0 to 13; a loop volume (bit 14), a loop attenuation (15)
      const int w = m.u16();
      e.loop = w & 0x3fff;
      e.loop_volume = (w & 0x4000) != 0 ? m.u8() : -1;
      e.loop_attenuation = (w & 0x8000) != 0 ? m.u8() : -1;
    } else {
      e.loop = m.u8();
      e.loop_volume = e.loop_attenuation = -1;
    }
  }
  if ((bits & kEvent) != 0) {
    const int ev = m.u8();
    if (event != nullptr) *event = ev;
  }
  if ((bits & kSolid) != 0) {
    if (ext > 0)
      m.i32();  // the extension's wider box, not read: no box predicted against
    else
      e.solid = m.i16() & 0xffff;
  }
  if (ext == 0) return;
  if ((bits & (kMoreFxLow | kMoreFxHigh)) != 0) sized64(m, bits, kMoreFxLow, kMoreFxHigh);
  if ((bits & kAlpha) != 0) e.alpha = static_cast<float>(m.u8()) / 255.0f;
  if ((bits & kScale) != 0) e.scale = static_cast<float>(m.u8()) / 16.0f;
}

inline std::string at_byte(const DemoMsg& m) { return " at byte " + std::to_string(m.at); }

inline bool bad_number(int n, int most, const DemoMsg& m, const char* what, std::string& error) {
  if (n >= 0 && n < most) return false;
  error = std::string("the ") + what + " names entity " + std::to_string(n) + at_byte(m) +
          ", past the game's " + std::to_string(most - 1) + ": the recording is damaged";
  return true;
}

void set_string(Demo& d, int index, std::string text);
void server_data(Demo& d, DemoMsg& m);
uint64_t varint(DemoMsg& m);
void player_info(DemoMsg& m, Q2View& v, int ext);
bool packet_entities(Demo& d, DemoMsg& m, const Frame* from, Frame& to,
                     std::vector<std::pair<int, int>>& events, std::string& error);
sh::Vec3f entity_at(const DemoState& s, int n);
bool seen(const DemoState& s, int n);
void arrival(DemoState& s, int n, const char* name, bool last_place = false);
void flash_sound(DemoState& s, int n, const sh::Vec3f& at);
void gun_flash(DemoState& s, int n, int value, bool monster);
bool is_flash(const std::string& name);
void event_sound(DemoState& s, int n, int event, int32_t number);
bool frame(Demo& d, DemoMsg& m, std::string& error);
void sound(DemoState& s, DemoMsg& m);
bool direction(DemoMsg& m, std::string& error, sh::Vec3f* way = nullptr);
bool temp_entity(DemoState& s, DemoMsg& m, std::string& error);
bool read_message(Demo& d, DemoMsg& m, bool& framed, std::string& error);
bool read_block(Demo& d, DemoMsg& m, bool& framed, std::string& error);
int32_t i32_at(std::span<const uint8_t> b, size_t at);

}  // namespace detail::q2_demo_dm2

}  // namespace shooters_edge::client
