// Quake II's protocol 34 server messages, the parts their files share: the message codes
// and bits, the output buffer, the temp-entity names and the calls one file makes into another.
// Not part of the public API (q2_wire.hpp).
//
// ge:summary Quake II's wire, server side: the codes, bits and cross-file calls of q2_wire*.cpp
// ge:keywords q2 wire wire-helpers
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_wire.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>

#include "bsp/areas.hpp"
#include "bsp/md4.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q2/defs/q2_limits.hpp"
#include "shooters_edge/games/q2/defs/q2_told_shot.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"

namespace shooters_edge::server {
namespace detail::q2_wire {
namespace sh = ge::shooter;

// Server message ids.
constexpr uint8_t kPrint = 10, kStuffText = 11, kServerData = 12, kConfigString = 13,
                  kBaseline = 14, kCenterPrint = 15, kPlayerInfo = 17, kPacketEntities = 18,
                  kFrame = 20, kSound = 9, kLayout = 4, kInventory = 5, kTempEntity = 3,
                  kMuzzleFlash = 1, kMuzzleFlash2 = 2;

// Configstring slots.
constexpr int kCsName = 0, kCsSky = 2, kCsSkyAxis = 3, kCsSkyRotate = 4, kCsStatusBar = 5,
              kCsMaxClients = 30, kCsChecksum = 31, kCsModels = 32, kCsSounds = 288,
              kCsImages = 544, kCsLights = 800, kCsItems = 1056, kCsSkins = 1312;

// An entity delta's flag bits.
constexpr uint32_t kOriginX = 1u << 0, kOriginY = 1u << 1, kAngleYaw = 1u << 2,
                   kAngleRoll = 1u << 3, kFrameByte = 1u << 4, kEvent = 1u << 5, kRemove = 1u << 6,
                   kMore1 = 1u << 7, kNumberShort = 1u << 8, kOriginZ = 1u << 9,
                   kAnglePitch = 1u << 10, kModel = 1u << 11, kRenderLo = 1u << 12,
                   kEffectsLo = 1u << 14, kMore2 = 1u << 15, kSkinLo = 1u << 16,
                   kFrameShort = 1u << 17, kRenderHi = 1u << 18, kEffectsHi = 1u << 19,
                   kModel2 = 1u << 20, kModel3 = 1u << 21, kModel4 = 1u << 22, kMore3 = 1u << 23,
                   kOldOrigin = 1u << 24, kSkinHi = 1u << 25, kSoundBit = 1u << 26,
                   kSolid = 1u << 27;
constexpr uint32_t kBeam = 128;  // the render effect that always carries its old origin

// The player state's flag bits.
constexpr uint16_t kPmType = 1 << 0, kPmOrigin = 1 << 1, kPmVelocity = 1 << 2, kPmTime = 1 << 3,
                   kPmFlags = 1 << 4, kPmGravity = 1 << 5, kPmDelta = 1 << 6, kViewOffset = 1 << 7,
                   kViewAngles = 1 << 8, kKick = 1 << 9, kBlend = 1 << 10, kFov = 1 << 11,
                   kGunIndex = 1 << 12, kGunFrame = 1 << 13, kRdFlags = 1 << 14;

struct Out {
  std::vector<uint8_t>& b;
  void u8(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); }
  void i16(int32_t v) {
    const auto u = static_cast<uint16_t>(v);
    u8(u & 0xFFu);
    u8(u >> 8);
  }
  void i32(int64_t v) {
    const auto u = static_cast<uint32_t>(v);
    for (int k = 0; k < 4; k++) u8((u >> (8 * k)) & 0xFFu);
  }
  void str(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    u8(0);
  }
};

inline int16_t coord(float v) { return static_cast<int16_t>(static_cast<int32_t>(v * 8.0f)); }
inline uint8_t angle8(float deg) {
  return static_cast<uint8_t>(static_cast<int32_t>(deg * 256.0f / 360.0f) & 0xFF);
}
inline int16_t angle16(float deg) {
  return static_cast<int16_t>(static_cast<int32_t>(deg * 65536.0f / 360.0f) & 0xFFFF);
}
inline int8_t quarter(float v) {
  return static_cast<int8_t>(std::clamp(v * 4.0f, -128.0f, 127.0f));
}

// A named effect (a point or a line the rules threw) as the protocol's temporary entity: its kind
// byte and payload. How each kind's bytes run: a point; a point and a direction byte; a count, a
// point, a direction and a colour; two points (a line); an entity and two points; two entities
// (the struck, then the striker in the event's level) and two points (the end, then the start).
// A steam jet: its effect id (-1 a puff), count, point, direction, colour, speed and, with an id,
// how long it lasts in ms.
enum class TeBody : uint8_t {
  point,
  point_dir,
  splash,
  line,
  entity_line,
  cable,
  count,
  lightning,
  id_point,
  steam,
  count_point
};
struct TeName {
  const char* name;
  uint8_t kind;
  TeBody body;
  uint8_t colour;  // a splash's
};
constexpr TeName kTeNames[] = {
    {"te_gunshot", 0, TeBody::point_dir, 0},
    {"te_damage_dealt", 128, TeBody::count, 0},  // the hit report: one short, the points dealt
    {"te_blood", 1, TeBody::point_dir, 0},
    {"te_blaster", 2, TeBody::point_dir, 0},
    {"te_railtrail", 3, TeBody::line, 0},
    {"te_shotgun", 4, TeBody::point_dir, 0},
    {"te_explosion1", 5, TeBody::point, 0},
    {"te_explosion2", 6, TeBody::point, 0},
    {"te_explosion", 7, TeBody::point, 0},  // our rules' blast: a rocket's
    {"te_rocket_explosion", 7, TeBody::point, 0},
    {"te_grenade_explosion", 8, TeBody::point, 0},
    {"te_sparks", 9, TeBody::point_dir, 0},
    {"te_splash", 10, TeBody::splash, 0},
    {"te_splash_sparks", 10, TeBody::splash, 1},
    {"te_splash_water", 10, TeBody::splash, 2},
    {"te_splash_mud", 10, TeBody::splash, 3},
    {"te_splash_slime", 10, TeBody::splash, 4},
    {"te_splash_lava", 10, TeBody::splash, 5},
    {"te_splash_blood", 10, TeBody::splash, 6},
    {"te_bubbletrail", 11, TeBody::line, 0},
    {"te_screen_sparks", 12, TeBody::point_dir, 0},
    {"te_shield_sparks", 13, TeBody::point_dir, 0},
    {"te_bullet_sparks", 14, TeBody::point_dir, 0},
    {"te_laser_sparks", 15, TeBody::splash, 0},  // the colour the laser's event carries
    {"te_parasite_attack", 16, TeBody::entity_line, 0},
    {"te_medic_cable_attack", 19, TeBody::entity_line, 0},
    {"te_grapple_cable", 24, TeBody::cable, 0},
    {"te_bfg_explosion", 20, TeBody::point, 0},
    {"te_bfg_bigexplosion", 21, TeBody::point, 0},
    {"te_boss_teleport", 22, TeBody::point, 0},
    // A pack's (The Reckoning's): the welder's and a cycling push's sparks in the event's colour,
    // a gekk's blood, the phalanx's blast.
    {"te_welding_sparks", 25, TeBody::splash, 0},
    {"te_greenblood", 26, TeBody::point_dir, 0},
    {"te_plasma_explosion", 28, TeBody::point, 0},
    {"te_tunnel_sparks", 29, TeBody::splash, 0},
    {"te_teleport", 48, TeBody::point, 0},
    // Ground Zero's: the rocket and grenade bursts under water, the tesla's bolt, the plasma beam
    // (a player's and a monster's), its bubbles, sparks and steam, more blood, the chainfist's
    // smoke, electric sparks, the disruptor's burst, the A-M bomb's blast and its big explosion,
    // the flechette's mark.
    {"te_rocket_explosion_water", 17, TeBody::point, 0},
    {"te_grenade_explosion_water", 18, TeBody::point, 0},
    {"te_lightning", 33, TeBody::lightning, 0},
    {"te_heatbeam", 38, TeBody::entity_line, 0},
    {"te_monster_heatbeam", 39, TeBody::entity_line, 0},
    {"te_bubbletrail2", 41, TeBody::line, 0},
    {"te_moreblood", 42, TeBody::point_dir, 0},
    {"te_heatbeam_sparks", 43, TeBody::point_dir, 0},
    {"te_heatbeam_steam", 44, TeBody::point_dir, 0},
    {"te_chainfist_smoke", 45, TeBody::point, 0},
    {"te_electric_sparks", 46, TeBody::point_dir, 0},
    {"te_tracker_explosion", 47, TeBody::point, 0},
    {"te_nukeblast", 51, TeBody::point, 0},
    {"te_explosion1_big", 53, TeBody::point, 0},
    {"te_flechette", 55, TeBody::point_dir, 0},
    {"te_blaster2", 30, TeBody::point_dir, 0},
    // The black widow's: her beam-out (a short, its id, then the point), her splash as she goes,
    // and the blast that throws no sparks.
    {"te_widowbeamout", 50, TeBody::id_point, 0},
    {"te_widowsplash", 52, TeBody::point, 0},
    {"te_explosion1_np", 54, TeBody::point, 0},
    {"te_steam", 40, TeBody::steam, 0},  // target_steam's jet
    // Quake's own looks (its weapons fired whole by Quake II's rules,
    // shooters_edge/games/q1/defs/q1_arms.hpp), sent only to our own client
    // (Q2WireOptions::quake_looks): a spike's and a big spike's hit, a pellet's (its count, then
    // the point), blood (the same), a blast, the shaft (its owner, the start, the end).
    {"q1_spike", 129, TeBody::point, 0},
    {"q1_superspike", 130, TeBody::point, 0},
    {"q1_gunshot", 131, TeBody::count_point, 0},
    {"q1_blood", 132, TeBody::count_point, 0},
    {"q1_explosion", 133, TeBody::point, 0},
    {"q1_lightning2", 134, TeBody::entity_line, 0},
    // Quake III Arena's rail's line (its weapons fired whole by Quake II's rules), to our client
    // alone the same way.
    {"q3_railtrail", 135, TeBody::line, 0},
    // A lent flamethrower's (q2_lent_arms.hpp), the same way: each flame it lights (its owner, the
    // nozzle, where the fire would reach), and a body burning.
    {"ge_flame", 136, TeBody::entity_line, 0},
    {"ge_burning", 137, TeBody::point, 0},
};

bool write_flash(Out& o, const NetEvent& e);
bool write_temp_entity(Out& o, const NetEvent& e, bool quake_looks);
int wire_model(int ours);
struct ConfigViews {
  std::array<std::string_view, kQ2ConfigStrings> cs;
  std::array<std::string, sh::kMaxClients + 3> own;  // the size, the checksum, the map, the skins
  void read(const RulesCommon& c, const Q2WireOptions& opt);
};
void config_strings(const RulesCommon& c, const Q2WireOptions& opt, std::vector<std::string>& cs);
int packed_solid(const WorldEntity& e, bool brush);
bool entity_shown(const RulesCommon& c, int n);
Q2EntityState entity_state(const RulesCommon& c, int n);
uint32_t delta_flags(const Q2EntityState& from, const Q2EntityState& to, int number, bool old);
void sized(Out& o, uint32_t v, bool lo, bool hi);
void write_entity(Out& o, uint32_t f, int number, const Q2EntityState& to, bool long_solid = false);
Q2PlayerState player_state(const RulesCommon& c, int slot, const ge::classic::Q2State* move);
void write_player(Out& o, const Q2PlayerState& a, const Q2PlayerState& b);
bool long_solid(const Q2WireOptions& opt);
bool to_slot(const NetEvent& e, int slot);
size_t frame_cap(const Q2Wire& w, size_t written);
size_t entity_room(size_t cap);
void sight_eye(const Q2PlayerState& p, float eye[3]);
bool bit(const std::vector<uint8_t>& bits, int32_t c);
bool follows(const Q2Wire& w, const RulesCommon& c, const NetEvent& e);
bool loop_out_of_reach(const Q2EntityState& s, float d2);
std::vector<uint8_t> over_cap(const Q2Wire& w, const RulesCommon& c, const float eye[3], bool cut);

}  // namespace detail::q2_wire

}  // namespace shooters_edge::server
