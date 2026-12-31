// RETURN TO CASTLE WOLFENSTEIN'S SINGLE PLAYER SPAWN: a map's entity blocks turned into the
// game's things as a level starts. The kit reads the text and applies the rules every game on it
// shares (gen3/spawn_text.hpp); this game hands in its fields, its classes and its limits.
//
// The first block must be the world: its `music`, `message` and `gravity` (800 when unset) are the
// level's. Each later block is read into an `RtcwSpEntity`: every key the game knows sets its
// field (the key's case ignored; a key given twice, the last one wins; numbers by the kit's
// number rules, a vector as three numbers, `angle` as a yaw), `\n` in a text becomes a line
// break, and every key is kept for the class's own lookups (`rtcw_sp_spawn_value`: the first
// match). A block is dropped when it says it is not for this game type (`notsingle` in the
// campaign, `notteam` in a team game, `notfree` in any other). Then its class is found, matched
// exactly: an item's class first (a flag only in the flag-carrying games), then the class table.
// A block with neither is dropped with a note. Some classes are only the map compiler's or the
// editor's and go as they spawn (`rtcw_sp_spawn_goes`: lights, groups, baked models, a train or
// a path corner missing what it needs); they take no number, since the slot is handed straight
// to the next block. The rest are numbered from the first entity past the clients, in order (the
// things a class spawns of its own come later, from the game's frame); a block with a
// `scriptName` that is not an item has a level script (its spawn event runs once the class has
// spawned).
//
// What each class then does is its own (the spawn functions, in their own files).
//
// ge:summary Return to Castle Wolfenstein's single player spawn: entity blocks to things, classes
// ge:keywords rtcw spawn spawn-table classname spawnflags notsingle notteam notfree worldspawn
// ge:keywords spawn-fields scriptname rtcw_sp_entity rtcw_sp_spawn_level rtcw_sp_spawn_class
// ge:skill shooter classic
// ge:test tests/rtcw_spawn_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/spawn_text.hpp"

namespace shooters_edge::server {

// One block's keys and values, in the map's order.
using RtcwSpawnPairs = ge::gen3::SpawnVars;

// A map's entity text as its blocks, the world's first: false when it is damaged, `fault` why.
// A brace needs a space or a line's end after it, as the game reads one.
bool rtcw_read_blocks(std::string_view text, std::vector<RtcwSpawnPairs>& blocks,
                      std::string& fault);

// Every class the single player game spawns by name, in the game's table order.
enum RtcwSpawnClass : uint8_t {
  kRtcwSpawnNone = 0,
  kRtcwSpawnInfoPlayerStart,
  kRtcwSpawnInfoPlayerDeathmatch,
  kRtcwSpawnInfoPlayerIntermission,
  kRtcwSpawnInfoNull,
  kRtcwSpawnInfoNotnull,
  kRtcwSpawnInfoNotnullBig,
  kRtcwSpawnInfoCamp,
  kRtcwSpawnFuncPlat,
  kRtcwSpawnFuncButton,
  kRtcwSpawnFuncExplosive,
  kRtcwSpawnFuncDoor,
  kRtcwSpawnFuncStatic,
  kRtcwSpawnFuncLeaky,
  kRtcwSpawnFuncRotating,
  kRtcwSpawnFuncBobbing,
  kRtcwSpawnFuncPendulum,
  kRtcwSpawnFuncTrain,
  kRtcwSpawnFuncGroup,
  kRtcwSpawnFuncTrainRotating,
  kRtcwSpawnFuncSecret,
  kRtcwSpawnFuncDoorRotating,
  kRtcwSpawnFuncTrainParticles,
  kRtcwSpawnFuncTimer,
  kRtcwSpawnFuncTramcar,
  kRtcwSpawnFuncInvisibleUser,
  kRtcwSpawnFuncBats,
  kRtcwSpawnTriggerAlways,
  kRtcwSpawnTriggerMultiple,
  kRtcwSpawnTriggerPush,
  kRtcwSpawnTriggerTeleport,
  kRtcwSpawnTriggerHurt,
  kRtcwSpawnTriggerOnce,
  kRtcwSpawnTriggerAidoor,
  kRtcwSpawnTriggerDeathCheck,
  kRtcwSpawnTargetGive,
  kRtcwSpawnTargetRemovePowerups,
  kRtcwSpawnTargetDelay,
  kRtcwSpawnTargetSpeaker,
  kRtcwSpawnTargetPrint,
  kRtcwSpawnTargetLaser,
  kRtcwSpawnTargetScore,
  kRtcwSpawnTargetTeleporter,
  kRtcwSpawnTargetRelay,
  kRtcwSpawnTargetKill,
  kRtcwSpawnTargetPosition,
  kRtcwSpawnTargetLocation,
  kRtcwSpawnTargetPush,
  kRtcwSpawnTargetScriptTrigger,
  kRtcwSpawnTargetAlarm,
  kRtcwSpawnTargetCounter,
  kRtcwSpawnTargetLock,
  kRtcwSpawnTargetEffect,
  kRtcwSpawnTargetFog,
  kRtcwSpawnTargetAutosave,
  kRtcwSpawnTargetRumble,
  kRtcwSpawnLight,
  kRtcwSpawnLightJunior,
  kRtcwSpawnPathCorner,
  kRtcwSpawnMiscTeleporterDest,
  kRtcwSpawnMiscModel,
  kRtcwSpawnMiscGamemodel,
  kRtcwSpawnMiscPortalSurface,
  kRtcwSpawnMiscPortalCamera,
  kRtcwSpawnMiscVisDummy,
  kRtcwSpawnMiscVisDummyMultiple,
  kRtcwSpawnMiscLightSurface,
  kRtcwSpawnMiscGrabberTrap,
  kRtcwSpawnMiscSpotlight,
  kRtcwSpawnMiscMg42,
  kRtcwSpawnMiscFlak,
  kRtcwSpawnMiscFiretrails,
  kRtcwSpawnMiscTagemitter,
  kRtcwSpawnShooterRocket,
  kRtcwSpawnShooterGrenade,
  kRtcwSpawnShooterZombiespit,
  kRtcwSpawnShooterMortar,
  kRtcwSpawnShooterTesla,
  kRtcwSpawnAlarmBox,
  kRtcwSpawnShooterSniper,
  kRtcwSpawnSniperBrush,
  kRtcwSpawnTeamCTFRedplayer,
  kRtcwSpawnTeamCTFBlueplayer,
  kRtcwSpawnTeamCTFRedspawn,
  kRtcwSpawnTeamCTFBluespawn,
  kRtcwSpawnTeamWOLFObjective,
  kRtcwSpawnTeamWOLFCheckpoint,
  kRtcwSpawnAiSoldier,
  kRtcwSpawnAiAmerican,
  kRtcwSpawnAiZombie,
  kRtcwSpawnAiWarzombie,
  kRtcwSpawnAiVenom,
  kRtcwSpawnAiLoper,
  kRtcwSpawnAiBossHelga,
  kRtcwSpawnAiBossHeinrich,
  kRtcwSpawnAiEliteguard,
  kRtcwSpawnAiStimsoldierDual,
  kRtcwSpawnAiStimsoldierRocket,
  kRtcwSpawnAiStimsoldierTesla,
  kRtcwSpawnAiSupersoldier,
  kRtcwSpawnAiProtosoldier,
  kRtcwSpawnAiFrogman,
  kRtcwSpawnAiBlackguard,
  kRtcwSpawnAiPartisan,
  kRtcwSpawnAiCivilian,
  kRtcwSpawnAiMarker,
  kRtcwSpawnAiEffect,
  kRtcwSpawnAiTrigger,
  kRtcwSpawnMiscSnow256,
  kRtcwSpawnMiscSnow128,
  kRtcwSpawnMiscSnow64,
  kRtcwSpawnMiscSnow32,
  kRtcwSpawnTargetSmoke,
  kRtcwSpawnMiscBubbles8,
  kRtcwSpawnMiscBubbles16,
  kRtcwSpawnMiscBubbles32,
  kRtcwSpawnMiscBubbles64,
  kRtcwSpawnMiscSpawner,
  kRtcwSpawnPropsBox32,
  kRtcwSpawnPropsBox48,
  kRtcwSpawnPropsBox64,
  kRtcwSpawnPropsSmokedust,
  kRtcwSpawnPropsDust,
  kRtcwSpawnPropsSparks,
  kRtcwSpawnPropsGunsparks,
  kRtcwSpawnPlaneWaypoint,
  kRtcwSpawnPropsMe109,
  kRtcwSpawnPropsBench,
  kRtcwSpawnPropsRadio,
  kRtcwSpawnPropsChair,
  kRtcwSpawnPropsChairHiback,
  kRtcwSpawnPropsChairSide,
  kRtcwSpawnPropsChairChat,
  kRtcwSpawnPropsChairChatarm,
  kRtcwSpawnPropsDamageinflictor,
  kRtcwSpawnPropsLockerTall,
  kRtcwSpawnPropsDesklamp,
  kRtcwSpawnPropsFlamebarrel,
  kRtcwSpawnPropsCrate64,
  kRtcwSpawnPropsFlippyTable,
  kRtcwSpawnPropsCrate32,
  kRtcwSpawnPropsCrate32x64,
  kRtcwSpawnProps58x112tablew,
  kRtcwSpawnPropsCastlebed,
  kRtcwSpawnPropsRadioSEVEN,
  kRtcwSpawnPropsSnowGenerator,
  kRtcwSpawnPropsFireColumn,
  kRtcwSpawnPropsDecoration,
  kRtcwSpawnPropsDecorBRUSH,
  kRtcwSpawnPropsStatue,
  kRtcwSpawnPropsStatueBRUSH,
  kRtcwSpawnPropsSkyportal,
  kRtcwSpawnPropsFootlocker,
  kRtcwSpawnPropsFlamethrower,
  kRtcwSpawnPropsDecorationScale,
  kRtcwSpawnTruckCam,
  kRtcwSpawnScreenFade,
  kRtcwSpawnCameraResetPlayer,
  kRtcwSpawnCameraCam,
  kRtcwSpawnDlight,
  kRtcwSpawnCorona,
  kRtcwSpawnTestGas,
  kRtcwSpawnTriggerFlagonly,
  kRtcwSpawnTriggerObjectiveInfo,
  kRtcwSpawnScriptModelMed,
  kRtcwSpawnScriptMover,
  kRtcwSpawnScriptMultiplayer,
  kRtcwSpawnCount,
};

// The fields a block's keys set. Texts are empty and numbers zero when unset.
struct RtcwSpEntity {
  int32_t number = -1;  // the entity number it spawned at
  RtcwSpawnClass spawn = kRtcwSpawnNone;
  int32_t item = 0;       // the item row (rtcw_sp_items, rtcw_mp_items) when it is an item
  bool scripted = false;  // it has a level script
  std::string class_name, model, model2, target, target_name, target_death, message, team;
  std::string ai_attributes, ai_name, ai_skin, ai_head, light_style, shader, spawn_item, track;
  std::string script_name;
  float origin[3] = {}, angles[3] = {}, rotate[3] = {}, color[3] = {};
  float speed = 0, close_speed = 0, wait = 0, random = 0, duration = 0, degrees = 0;
  float arc_h = 0, arc_v = 0, delay = 0;
  int32_t spawnflags = 0, count = 0, health = 0, damage = 0, ai_team = 0, key = 0, stand = 0;
  int32_t radius = 0, start_size = 0, end_size = 0;
  RtcwSpawnPairs pairs;  // every key as given
};

// The level a map's blocks spawn.
struct RtcwSpLevel {
  std::string music, message;
  float gravity = 800;
  std::vector<RtcwSpEntity> entities;
  std::vector<std::string> notes;  // blocks dropped for having no class
  std::string fault;               // set when the map cannot start (no world first)
  int32_t dropped = 0;             // blocks dropped for the game type
  int32_t gone = 0;                // blocks whose class goes as it spawns
};

// The first entity number past the clients.
inline constexpr int32_t kRtcwSpFirstEntity = 64;

// The class named exactly `name`, or kRtcwSpawnNone.
RtcwSpawnClass rtcw_sp_spawn_class(std::string_view name);
std::string_view rtcw_sp_spawn_class_name(RtcwSpawnClass spawn);

// A block read into its fields (its class and number not yet found).
RtcwSpEntity rtcw_sp_read_entity(const RtcwSpawnPairs& pairs);
// The first value of `key` (any case) in `pairs`, or `fallback`.
std::string_view rtcw_sp_spawn_value(const RtcwSpawnPairs& pairs, std::string_view key,
                                     std::string_view fallback = "");
// Whether a block is left out of `game_type` (RtcwGameType's numbers).
bool rtcw_sp_spawn_left_out(const RtcwSpawnPairs& pairs, int32_t game_type);

// Whether `e`'s class goes as it spawns in `game_type`.
bool rtcw_sp_spawn_goes(const RtcwSpEntity& e, int32_t game_type);

// A map's blocks, the world first, spawned for `game_type`, the first of them as entity `first`;
// `multi`: in the multiplayer game, whose items are its own (rtcw_mp_items).
RtcwSpLevel rtcw_sp_spawn_level(const std::vector<RtcwSpawnPairs>& blocks, int32_t game_type,
                                int32_t first = kRtcwSpFirstEntity, bool multi = false);

}  // namespace shooters_edge::server
