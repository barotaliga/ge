// QUAKE III ARENA'S BOT MAP (`maps/<name>.aas`, beside the map), its places asked, its routes and
// detours: the shared bot map (kits/gen3/aas.hpp, aas_sample.hpp, aas_route.hpp,
// aas_detours.hpp) under the names the game's bots use. The calls are the kit's own
// (`ge::gen3::aas_read`, `ge::gen3::aas_route` ...).
//
// ge:summary Quake III Arena's bot map: the shared bot map, routes and detours under its names
// ge:keywords q3 aas bot-map areas reachability clusters portals travel-type presence-type
// ge:keywords q3tfl bot-routes detours botlib
// ge:skill bots shooter gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "gen3/aas.hpp"
#include "gen3/aas_detours.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;
namespace q3tfl = ge::gen3::tfl;

using Q3AasBox = ge::gen3::AasBox;
using Q3AasPlane = ge::gen3::AasPlane;
using Q3AasEdge = ge::gen3::AasEdge;
using Q3AasFace = ge::gen3::AasFace;
using Q3AasArea = ge::gen3::AasArea;
using Q3AasAreaSettings = ge::gen3::AasAreaSettings;
using Q3AasWay = ge::gen3::AasWay;
using Q3AasNode = ge::gen3::AasNode;
using Q3AasPortal = ge::gen3::AasPortal;
using Q3AasCluster = ge::gen3::AasCluster;
using Q3Aas = ge::gen3::Aas;
using Q3Travel = ge::gen3::Travel;
using Q3AasEntityHit = ge::gen3::AasEntityHit;
using Q3AasLinks = ge::gen3::AasLinks;
using Q3AasHit = ge::gen3::AasHit;
using Q3AasCrossing = ge::gen3::AasCrossing;
using Q3AasEntityClip = ge::gen3::AasEntityClip;
using Q3AasTable = ge::gen3::AasTable;
using Q3AasRoutes = ge::gen3::AasRoutes;
using Q3Detour = ge::gen3::Detour;
inline constexpr int32_t kQ3AasPresenceNone = ge::gen3::kAasPresenceNone;
inline constexpr int32_t kQ3AasPresenceStand = ge::gen3::kAasPresenceStand;
inline constexpr int32_t kQ3AasPresenceCrouch = ge::gen3::kAasPresenceCrouch;
inline constexpr int32_t kQ3TravelKindMask = ge::gen3::kTravelKindMask;
inline constexpr int32_t kQ3TravelNotRed = ge::gen3::kTravelNotRed;
inline constexpr int32_t kQ3TravelNotBlue = ge::gen3::kTravelNotBlue;
inline constexpr int32_t kQ3TravelKinds = ge::gen3::kTravelKinds;
inline constexpr int32_t kQ3BotTrainLeg = ge::gen3::kBotTrainLeg;
inline constexpr int32_t kQ3AasFaceSolid = ge::gen3::kAasFaceSolid;
inline constexpr int32_t kQ3AasFaceLadder = ge::gen3::kAasFaceLadder;
inline constexpr int32_t kQ3AasFaceGround = ge::gen3::kAasFaceGround;
inline constexpr int32_t kQ3AasFaceGap = ge::gen3::kAasFaceGap;
inline constexpr int32_t kQ3AasFaceLiquid = ge::gen3::kAasFaceLiquid;
inline constexpr int32_t kQ3AasFaceLiquidTop = ge::gen3::kAasFaceLiquidTop;
inline constexpr int32_t kQ3AasFaceBridge = ge::gen3::kAasFaceBridge;
inline constexpr int32_t kQ3AasWater = ge::gen3::kAasWater;
inline constexpr int32_t kQ3AasLava = ge::gen3::kAasLava;
inline constexpr int32_t kQ3AasSlime = ge::gen3::kAasSlime;
inline constexpr int32_t kQ3AasClusterPortal = ge::gen3::kAasClusterPortal;
inline constexpr int32_t kQ3AasTelePortal = ge::gen3::kAasTelePortal;
inline constexpr int32_t kQ3AasRoutePortal = ge::gen3::kAasRoutePortal;
inline constexpr int32_t kQ3AasTeleporter = ge::gen3::kAasTeleporter;
inline constexpr int32_t kQ3AasJumpPad = ge::gen3::kAasJumpPad;
inline constexpr int32_t kQ3AasDoNotEnter = ge::gen3::kAasDoNotEnter;
inline constexpr int32_t kQ3AasViewPortal = ge::gen3::kAasViewPortal;
inline constexpr int32_t kQ3AasMover = ge::gen3::kAasMover;
inline constexpr int32_t kQ3AasNotRed = ge::gen3::kAasNotRed;
inline constexpr int32_t kQ3AasNotBlue = ge::gen3::kAasNotBlue;
inline constexpr int32_t kQ3AasModelShift = ge::gen3::kAasModelShift;
inline constexpr int32_t kQ3AasGrounded = ge::gen3::kAasGrounded;
inline constexpr int32_t kQ3AasLadder = ge::gen3::kAasLadder;
inline constexpr int32_t kQ3AasLiquid = ge::gen3::kAasLiquid;
inline constexpr int32_t kQ3AasDisabled = ge::gen3::kAasDisabled;
inline constexpr int32_t kQ3AasBridge = ge::gen3::kAasBridge;
inline constexpr int32_t kQ3AasBlastGoal = ge::gen3::kAasBlastGoal;

}  // namespace shooters_edge::server
