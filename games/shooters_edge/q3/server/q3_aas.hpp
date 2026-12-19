// QUAKE III ARENA'S BOT MAP (`maps/<name>.aas`, beside the map): the space a bot can stand, crouch,
// swim or fly in, cut into convex areas, and every way from one area into another. Quake III
// Arena's own bots plan and move by it; this is its reading and the questions asked of it most.
//
// - **The file**: a header (the mark `EAAS`, version 4 or 5, the map's checksum) and fourteen
//   lumps of fixed-size records: boxes a bot is present as (standing, crouching), corners, planes,
//   edges and their index, faces and their index, areas and their settings, the ways between
//   areas (reachabilities), the tree that finds a point's area, and the clusters and the portals
//   between them the routing is split by. Version 5 hides its lump table under a byte mask. Every
//   number that points into another lump is checked, so a damaged file is refused with the lump
//   and the record named, never read past.
// - **A point's area** (`q3_aas_area_at`): the tree walked from its first node, by the side of
//   each plane the point is on, to an area (0: solid, or outside the space).
// - **The writer** (`q3_aas_bytes`), the same bytes again: tests build small bot maps with it.
//
// A map's bot file is only good for the map it was made from: `map_checksum` is the map file's
// checksum (`ge::brush::md4_word` of the whole map), which the server compares before taking it.
//
// ge:summary Quake III Arena's bot map (.aas): areas, faces, ways between areas, a point's area
// ge:keywords q3 aas bot-map areas reachability clusters portals q3_aas_read q3_aas_area_at
// ge:keywords travel-type presence-type botlib area-settings q3_aas_bytes
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

// How a bot is present in a place: as nothing (solid), standing, crouching (bits).
inline constexpr int32_t kQ3AasPresenceNone = 1, kQ3AasPresenceStand = 2, kQ3AasPresenceCrouch = 4;

// The ways from one area into another, by what a bot must do (the low 24 bits of a way's kind;
// the high bits bar a team from it).
enum class Q3Travel : int32_t {  // NOLINT(performance-enum-size): a way's 24-bit kind, unchecked
  invalid = 1,
  walk,
  crouch,
  barrier_jump,
  jump,
  ladder,
  walk_off_ledge,
  swim,
  water_jump,
  teleport,
  elevator,
  rocket_jump,
  bfg_jump,
  grapple,
  double_jump,
  ramp_jump,
  strafe_jump,
  jump_pad,
  func_bob,
};
inline constexpr int32_t kQ3TravelKindMask = 0xFFFFFF, kQ3TravelNotRed = 1 << 24,
                         kQ3TravelNotBlue = 2 << 24, kQ3TravelKinds = 32;
// A bobbing way's flags (the high half of its face; the low bits give the axis): one leg of a
// train's round of stops, so the platform counts as at the leg's start only when it stands beside
// the way's start too (a round may pass the same place along the axis on another leg).
inline constexpr int32_t kQ3BotTrainLeg = 4;

// A face's kind (bits).
inline constexpr int32_t kQ3AasFaceSolid = 1, kQ3AasFaceLadder = 2, kQ3AasFaceGround = 4,
                         kQ3AasFaceGap = 8, kQ3AasFaceLiquid = 16, kQ3AasFaceLiquidTop = 32,
                         kQ3AasFaceBridge = 64;
// What an area holds (bits); a mover's model number in the top byte.
inline constexpr int32_t kQ3AasWater = 1, kQ3AasLava = 2, kQ3AasSlime = 4, kQ3AasClusterPortal = 8,
                         kQ3AasTelePortal = 16, kQ3AasRoutePortal = 32, kQ3AasTeleporter = 64,
                         kQ3AasJumpPad = 128, kQ3AasDoNotEnter = 256, kQ3AasViewPortal = 512,
                         kQ3AasMover = 1024, kQ3AasNotRed = 2048, kQ3AasNotBlue = 4096,
                         kQ3AasModelShift = 24;
// An area's kind (bits).
inline constexpr int32_t kQ3AasGrounded = 1, kQ3AasLadder = 2, kQ3AasLiquid = 4, kQ3AasDisabled = 8,
                         kQ3AasBridge = 16, kQ3AasBlastGoal = 8192;

struct Q3AasBox {
  int32_t presence = 0, flags = 0;
  sh::Vec3f mins, maxs;
};
struct Q3AasPlane {
  sh::Vec3f normal;
  float dist = 0;
  int32_t type = 0;
};
struct Q3AasEdge {
  int32_t v[2] = {};
};
struct Q3AasFace {
  int32_t plane = 0, flags = 0, edge_count = 0, first_edge = 0, front = 0, back = 0;
};
struct Q3AasArea {
  int32_t number = 0, face_count = 0, first_face = 0;
  sh::Vec3f mins, maxs, center;
};
struct Q3AasAreaSettings {
  int32_t contents = 0, flags = 0, presence = 0;
  int32_t cluster = 0;  // negative: the area is the portal of that number
  int32_t cluster_area = 0, way_count = 0, first_way = 0;
};
// A way from an area into `area`, through `face` and over `edge`, from `start` to `end`.
struct Q3AasWay {
  int32_t area = 0, face = 0, edge = 0;
  sh::Vec3f start, end;
  int32_t kind = 0;   // a Q3Travel, with the team bits
  uint16_t time = 0;  // hundredths of a second
};
// Below a node, by the side of its plane: a node (positive), an area (negative), solid (0).
struct Q3AasNode {
  int32_t plane = 0, child[2] = {};
};
struct Q3AasPortal {
  int32_t area = 0, front = 0, back = 0, cluster_area[2] = {};
};
struct Q3AasCluster {
  int32_t area_count = 0, way_area_count = 0, portal_count = 0, first_portal = 0;
};

struct Q3Aas {
  int32_t version = 5;
  int32_t map_checksum = 0;
  std::vector<Q3AasBox> boxes;
  std::vector<sh::Vec3f> corners;
  std::vector<Q3AasPlane> planes;
  std::vector<Q3AasEdge> edges;
  std::vector<int32_t> edge_index;  // signed: a negative entry walks the edge backwards
  std::vector<Q3AasFace> faces;
  std::vector<int32_t> face_index;  // signed: a positive entry's plane faces into the area
  std::vector<Q3AasArea> areas;
  std::vector<Q3AasAreaSettings> settings;
  std::vector<Q3AasWay> ways;
  std::vector<Q3AasNode> nodes;
  std::vector<Q3AasPortal> portals;
  std::vector<int32_t> portal_index;
  std::vector<Q3AasCluster> clusters;
};

// The bot map in `bytes` into `out`; false with what is wrong (the lump and the record) when the
// file is not one or is damaged.
bool q3_aas_read(std::span<const uint8_t> bytes, Q3Aas& out, std::string& error);

// The file's bytes for `aas` (version 5).
std::vector<uint8_t> q3_aas_bytes(const Q3Aas& aas);

// The area `point` is in; 0 when it is in solid or outside the space.
int32_t q3_aas_area_at(const Q3Aas& aas, sh::Vec3f point);

// What a way asks of a bot.
inline Q3Travel q3_travel_of(const Q3AasWay& way) {
  return static_cast<Q3Travel>(way.kind & kQ3TravelKindMask);
}

}  // namespace shooters_edge::server
