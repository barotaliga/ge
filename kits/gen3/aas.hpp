// A BOT MAP (`maps/<name>.aas`, beside the map): the space a bot can stand, crouch,
// swim or fly in, cut into convex areas, and every way from one area into another. The third
// generation's bots plan and move by it; this is its reading and the questions asked of it most.
//
// - **The file**: a header (the mark `EAAS`, version 4, 5 or 8, the map's checksum) and fourteen
//   lumps of fixed-size records: boxes a bot is present as (standing, crouching), corners, planes,
//   edges and their index, faces and their index, areas and their settings, the ways between
//   areas (reachabilities), the tree that finds a point's area, and the clusters and the portals
//   between them the routing is split by. Versions 5 and 8 hide the lump table under a byte mask.
//   Every number that points into another lump is checked, so a damaged file is refused with the
//   lump and the record named, never read past.
// - **A point's area** (`aas_area_at`): the tree walked from its first node, by the side of
//   each plane the point is on, to an area (0: solid, or outside the space).
// - **Version 8** keeps every record of version 5 but the area settings, which add the ground's
//   steepness (0 flat to 1 steep: the mean over the area's ground faces of one less the upward
//   normal's height), read by the run across an area (aas_route.hpp). Some of its area marks sit
//   on other bits (`aas_marks`): do-not-enter-large on 1024, a mover on 2048, no team bars, no
//   bridges.
// - **The writer** (`aas_bytes`), the same bytes again: tests build small bot maps with it.
//
// A map's bot file is only good for the map it was made from: `map_checksum` is the map file's
// checksum (`ge::brush::md4_word` of the whole map), which the server compares before taking it.
//
// ge:summary The bot map (.aas): areas, faces, ways between areas, a point's area
// ge:keywords aas bot-map areas reachability clusters portals aas_read aas_area_at
// ge:keywords travel-type presence-type botlib area-settings aas_bytes steepness aas-version-8
// ge:keywords do-not-enter-large aas_marks
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::gen3 {

namespace sh = ge::shooter;

// How a bot is present in a place: as nothing (solid), standing, crouching (bits).
inline constexpr int32_t kAasPresenceNone = 1, kAasPresenceStand = 2, kAasPresenceCrouch = 4;

// The ways from one area into another, by what a bot must do (the low 24 bits of a way's kind;
// the high bits bar a team from it).
enum class Travel : int32_t {  // NOLINT(performance-enum-size): a way's 24-bit kind, unchecked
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
inline constexpr int32_t kTravelKindMask = 0xFFFFFF, kTravelNotRed = 1 << 24,
                         kTravelNotBlue = 2 << 24, kTravelKinds = 32;
// A bobbing way's flags (the high half of its face; the low bits give the axis): one leg of a
// train's round of stops, so the platform counts as at the leg's start only when it stands beside
// the way's start too (a round may pass the same place along the axis on another leg).
inline constexpr int32_t kBotTrainLeg = 4;

// A face's kind (bits).
inline constexpr int32_t kAasFaceSolid = 1, kAasFaceLadder = 2, kAasFaceGround = 4, kAasFaceGap = 8,
                         kAasFaceLiquid = 16, kAasFaceLiquidTop = 32, kAasFaceBridge = 64;
// What an area holds (bits); a mover's model number in the top byte.
inline constexpr int32_t kAasWater = 1, kAasLava = 2, kAasSlime = 4, kAasClusterPortal = 8,
                         kAasTelePortal = 16, kAasRoutePortal = 32, kAasTeleporter = 64,
                         kAasJumpPad = 128, kAasDoNotEnter = 256, kAasViewPortal = 512,
                         kAasMover = 1024, kAasNotRed = 2048, kAasNotBlue = 4096,
                         kAasModelShift = 24;
// An area's kind (bits).
inline constexpr int32_t kAasGrounded = 1, kAasLadder = 2, kAasLiquid = 4, kAasDisabled = 8,
                         kAasBridge = 16, kAasBlastGoal = 8192;
// Version 8's area contents where they differ from versions 4 and 5 (which have a mover on 1024
// and the teams' bars on 2048 and 4096): an area a large body must not enter, and a mover.
inline constexpr int32_t kAas8DoNotEnterLarge = 1024, kAas8Mover = 2048;

// The marks whose bits depend on the bot map's version: each an area contents bit (an area flag
// for `bridge`), 0 where the version has none.
struct AasMarks {
  int32_t mover = 0, do_not_enter_large = 0, not_red = 0, not_blue = 0, bridge = 0;
};
AasMarks aas_marks(int32_t version);

struct AasBox {
  int32_t presence = 0, flags = 0;
  sh::Vec3f mins, maxs;
};
struct AasPlane {
  sh::Vec3f normal;
  float dist = 0;
  int32_t type = 0;
};
struct AasEdge {
  int32_t v[2] = {};
};
struct AasFace {
  int32_t plane = 0, flags = 0, edge_count = 0, first_edge = 0, front = 0, back = 0;
};
struct AasArea {
  int32_t number = 0, face_count = 0, first_face = 0;
  sh::Vec3f mins, maxs, center;
};
struct AasAreaSettings {
  int32_t contents = 0, flags = 0, presence = 0;
  int32_t cluster = 0;  // negative: the area is the portal of that number
  int32_t cluster_area = 0, way_count = 0, first_way = 0;
  float steepness = 0;  // version 8: the ground's steepness, 0 flat to 1 (0 in older versions)
};
// A way from an area into `area`, through `face` and over `edge`, from `start` to `end`.
struct AasWay {
  int32_t area = 0, face = 0, edge = 0;
  sh::Vec3f start, end;
  int32_t kind = 0;   // a Travel, with the team bits
  uint16_t time = 0;  // hundredths of a second
};
// Below a node, by the side of its plane: a node (positive), an area (negative), solid (0).
struct AasNode {
  int32_t plane = 0, child[2] = {};
};
struct AasPortal {
  int32_t area = 0, front = 0, back = 0, cluster_area[2] = {};
};
struct AasCluster {
  int32_t area_count = 0, way_area_count = 0, portal_count = 0, first_portal = 0;
};

struct Aas {
  int32_t version = 5;  // 4 and 5 read the same; 8 adds the steepness and moves some marks
  int32_t map_checksum = 0;
  std::vector<AasBox> boxes;
  std::vector<sh::Vec3f> corners;
  std::vector<AasPlane> planes;
  std::vector<AasEdge> edges;
  std::vector<int32_t> edge_index;  // signed: a negative entry walks the edge backwards
  std::vector<AasFace> faces;
  std::vector<int32_t> face_index;  // signed: a positive entry's plane faces into the area
  std::vector<AasArea> areas;
  std::vector<AasAreaSettings> settings;
  std::vector<AasWay> ways;
  std::vector<AasNode> nodes;
  std::vector<AasPortal> portals;
  std::vector<int32_t> portal_index;
  std::vector<AasCluster> clusters;
};

// The bot map in `bytes` into `out`; false with what is wrong (the lump and the record) when the
// file is not one or is damaged.
bool aas_read(std::span<const uint8_t> bytes, Aas& out, std::string& error);

// The file's bytes for `aas`: version 8 when `aas.version` is 8, else version 5.
std::vector<uint8_t> aas_bytes(const Aas& aas);

// The area `point` is in; 0 when it is in solid or outside the space.
int32_t aas_area_at(const Aas& aas, sh::Vec3f point);

// What a way asks of a bot.
inline Travel travel_of(const AasWay& way) {
  return static_cast<Travel>(way.kind & kTravelKindMask);
}

}  // namespace ge::gen3
