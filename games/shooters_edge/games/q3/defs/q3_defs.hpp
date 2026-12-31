// QUAKE III ARENA'S SHARED NUMBERS: what the values in its shared records (q3_state.hpp) mean,
// wherever two halves of the game must agree: the move and the rules, the server and the client's
// prediction, the wire and a compiled module. Each is the number a compiled module and a recorded
// demo carry, so none may be renumbered.
//
//  - a player state's move type, move flags and weapon state, and a command's buttons;
//  - an entity's flags and kinds, the teams and the game types;
//  - a brush's contents and a surface's flags, as far as the game reads them, and the masks a
//    trace takes;
//  - the slots of a player state's stats, persistant and powerups arrays; the holdables and
//  weapons;
//  - the events an entity or a player state carries, and the animations of a player's two halves.
//
// ge:summary Quake III Arena's shared numbers: move types, flags, buttons, contents, slots, events
// ge:keywords q3 q3-defs move-type move-flags buttons entity-flags contents surface-flags masks
// ge:keywords stats persistant powerups holdables weapons teams game-types events animations
// ge:keywords toggle-bit entity-kinds
// ge:skill classic shooter
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>

#include "gen3/contents.hpp"

namespace ge::classic {

// How a player state moves.
enum Q3MoveType : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3MoveNormal = 0,         // runs, jumps and turns
  kQ3MoveNoclip = 1,         // flies through everything
  kQ3MoveSpectator = 2,      // flies, stopped by walls
  kQ3MoveDead = 3,           // no wish and no turning; still falls
  kQ3MoveFreeze = 4,         // held in place
  kQ3MoveIntermission = 5,   // no move and no view change
  kQ3MoveSoloIntermission = 6,
};

// A player state's move flags. The three timed ones share the one timer (`move_time`).
inline constexpr int32_t kQ3MfDucked = 1, kQ3MfJumpHeld = 2, kQ3MfBackwardsJump = 8,
                         kQ3MfBackwardsRun = 16, kQ3MfTimeLand = 32, kQ3MfTimeKnockback = 64,
                         kQ3MfTimeWaterJump = 256, kQ3MfRespawned = 512, kQ3MfUseItemHeld = 1024,
                         kQ3MfGrapplePull = 2048, kQ3MfFollow = 4096, kQ3MfScoreboard = 8192,
                         kQ3MfInvulExpand = 16384;
inline constexpr int32_t kQ3MfAllTimes = kQ3MfTimeWaterJump | kQ3MfTimeLand | kQ3MfTimeKnockback;

enum Q3WeaponState : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3WeaponReady = 0,
  kQ3WeaponRaising = 1,
  kQ3WeaponDropping = 2,
  kQ3WeaponFiring = 3,
};

// A command's buttons.
inline constexpr int32_t kQ3ButtonAttack = 1, kQ3ButtonTalk = 2, kQ3ButtonUseHoldable = 4,
                         kQ3ButtonGesture = 8, kQ3ButtonWalking = 16, kQ3ButtonAffirmative = 32,
                         kQ3ButtonNegative = 64, kQ3ButtonGetFlag = 128, kQ3ButtonGuardBase = 256,
                         kQ3ButtonPatrol = 512, kQ3ButtonFollowMe = 1024, kQ3ButtonAny = 2048;

// An entity's flags (a player state's `entity_flags`). A missile reads 0x10 and 0x20 as its
// bounces; a player reads 0x10 as a player event, and 0x20 on a player is ours: his body burns
// (another game's fire on it), which a stock client draws nothing for.
inline constexpr int32_t kQ3EfDead = 0x1, kQ3EfTicking = 0x2, kQ3EfTeleportBit = 0x4,
                         kQ3EfAwardExcellent = 0x8, kQ3EfPlayerEvent = 0x10, kQ3EfBounce = 0x10,
                         kQ3EfBounceHalf = 0x20, kQ3EfAwardGauntlet = 0x40, kQ3EfNoDraw = 0x80,
                         kQ3EfFiring = 0x100, kQ3EfKamikaze = 0x200, kQ3EfMoverStop = 0x400,
                         kQ3EfAwardCapture = 0x800, kQ3EfTalk = 0x1000, kQ3EfConnection = 0x2000,
                         kQ3EfVoted = 0x4000, kQ3EfAwardImpressive = 0x8000,
                         kQ3EfAwardDefend = 0x10000, kQ3EfAwardAssist = 0x20000,
                         kQ3EfAwardDenied = 0x40000, kQ3EfTeamVoted = 0x80000,
                         kQ3EfAlight = kQ3EfBounceHalf;

// An entity's kind. An event entity's kind is `kQ3KindEvents` plus the event's number.
enum Q3EntityKind : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3KindGeneral = 0,
  kQ3KindPlayer,
  kQ3KindItem,
  kQ3KindMissile,
  kQ3KindMover,
  kQ3KindBeam,
  kQ3KindPortal,
  kQ3KindSpeaker,
  kQ3KindPushTrigger,
  kQ3KindTeleportTrigger,
  kQ3KindInvisible,
  kQ3KindGrapple,
  kQ3KindTeam,
  kQ3KindEvents,
};

// NOLINTNEXTLINE(performance-enum-size): 32 bits in the game's state
enum Q3Team : int32_t { kQ3TeamFree = 0, kQ3TeamRed, kQ3TeamBlue, kQ3TeamSpectator, kQ3TeamCount };

enum Q3GameType : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3GameFreeForAll = 0,
  kQ3GameTournament,
  kQ3GameSinglePlayer,
  kQ3GameTeam,  // the team games from here on
  kQ3GameCaptureTheFlag,
  kQ3GameOneFlag,
  kQ3GameObelisk,
  kQ3GameHarvester,
  kQ3GameTypeCount,
};

// A brush's contents, as far as the game reads them.
inline constexpr int32_t kQ3Solid = ge::gen3::kContentsSolid, kQ3Lava = ge::gen3::kContentsLava,
                         kQ3Slime = ge::gen3::kContentsSlime, kQ3Water = ge::gen3::kContentsWater,
                         kQ3Fog = ge::gen3::kContentsFog,
                         kQ3PlayerClip = ge::gen3::kContentsPlayerClip,
                         kQ3MonsterClip = ge::gen3::kContentsMonsterClip,
                         kQ3Teleporter = ge::gen3::kContentsTeleporter,
                         kQ3JumpPad = ge::gen3::kContentsJumpPad,
                         kQ3BotClip = ge::gen3::kContentsBotClip, kQ3Body = ge::gen3::kContentsBody,
                         kQ3Corpse = ge::gen3::kContentsCorpse,
                         kQ3Trigger = ge::gen3::kContentsTrigger;
inline constexpr uint32_t kQ3NoDrop = ge::gen3::kContentsNoDrop;  // an item dropped here is removed

// The masks a trace takes: a living player's, a dead one's, any liquid, a shot's.
inline constexpr int32_t kQ3MaskSolid = kQ3Solid;
inline constexpr int32_t kQ3MaskPlayerSolid = kQ3Solid | kQ3PlayerClip | kQ3Body;
inline constexpr int32_t kQ3MaskDeadSolid = kQ3Solid | kQ3PlayerClip;
inline constexpr int32_t kQ3MaskWater = kQ3Water | kQ3Lava | kQ3Slime;
inline constexpr int32_t kQ3MaskOpaque = kQ3Solid | kQ3Slime | kQ3Lava;
inline constexpr int32_t kQ3MaskShot = kQ3Solid | kQ3Body | kQ3Corpse;

// A surface's flags, as far as the game reads them: the kit's, and two of its own.
inline constexpr int32_t kQ3SurfNoDamage = ge::gen3::kSurfNoDamage,
                         kQ3SurfSlick = ge::gen3::kSurfSlick, kQ3SurfSky = ge::gen3::kSurfSky,
                         kQ3SurfLadder = ge::gen3::kSurfLadder,
                         kQ3SurfNoImpact = ge::gen3::kSurfNoImpact,
                         kQ3SurfNoMarks = ge::gen3::kSurfNoMarks, kQ3SurfFlesh = 0x40,
                         kQ3SurfMetalSteps = ge::gen3::kSurfMetalSteps,
                         kQ3SurfNoSteps = ge::gen3::kSurfNoSteps, kQ3SurfDust = 0x40000;

// The slots of a player state's `stats`.
enum Q3Stat : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3StatHealth = 0,
  kQ3StatHoldable,  // the held item's index in the item table
  kQ3StatWeapons,   // one bit a weapon owned
  kQ3StatArmor,
  kQ3StatDeadYaw,  // where a corpse's view looks: at its killer
  kQ3StatClientsReady,
  kQ3StatMaxHealth,
  kQ3StatPersistent,  // Team Arena's persistent power held: its row's index in the item table
  kQ3StatArmourTier,  // another game's armour worn (classic remix): its tier; 0 the game's own
  // Quake II's grapple and techs (classic remix): the speed his hook pulls at (0: this game's
  // own), and the tech he carries (classic::Q2Tech; 0: none).
  kQ3StatHookSpeed,
  kQ3StatTech,
};

// Quake II's Time Accel as `kQ3StatTech` tells it (classic::Q2Tech::accel).
inline constexpr int32_t kQ3TechAccel = 3;

// The slots of a player state's `persistant`, kept through a death.
enum Q3Persistant : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3PersScore = 0,
  kQ3PersHits,
  kQ3PersRank,
  kQ3PersTeam,
  kQ3PersSpawnCount,
  kQ3PersPlayerEvents,
  kQ3PersAttacker,
  kQ3PersAttackeeArmor,
  kQ3PersKilled,
  kQ3PersImpressive,
  kQ3PersExcellent,
  kQ3PersDefend,
  kQ3PersAssist,
  kQ3PersGauntletFrag,
  kQ3PersCaptures,
};

// The slots of a player state's `powerups`, and an entity state's power bits.
enum Q3Powerup : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3PowerNone = 0,
  kQ3PowerQuad,
  kQ3PowerBattleSuit,
  kQ3PowerHaste,
  kQ3PowerInvisibility,
  kQ3PowerRegeneration,
  kQ3PowerFlight,
  kQ3PowerRedFlag,
  kQ3PowerBlueFlag,
  kQ3PowerNeutralFlag,
  kQ3PowerScout,
  kQ3PowerGuard,
  kQ3PowerDoubler,
  kQ3PowerAmmoRegen,
  kQ3PowerInvulnerability,
  kQ3PowerCount,
};

enum Q3Holdable : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3HoldNone = 0,
  kQ3HoldTeleporter,
  kQ3HoldMedkit,
  kQ3HoldKamikaze,
  kQ3HoldPortal,
  kQ3HoldInvulnerability,
  kQ3HoldCount,
};

enum Q3Weapon : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3WeaponNone = 0,
  kQ3Gauntlet,
  kQ3Machinegun,
  kQ3Shotgun,
  kQ3GrenadeLauncher,
  kQ3RocketLauncher,
  kQ3LightningGun,
  kQ3Railgun,
  kQ3PlasmaGun,
  kQ3Bfg,
  kQ3GrapplingHook,
  kQ3WeaponCount,
  // Team Arena's weapons, numbered after the base game's (the base game's tables stop at
  // kQ3WeaponCount, so it never meets them).
  kQ3Nailgun = kQ3WeaponCount,
  kQ3ProxLauncher,
  kQ3Chaingun,
  kQ3TeamArenaWeaponCount,
};

// The events. An entity state's `event` also carries a two-bit sequence above the number, so the
// same event twice in a row is seen as two; an event entity is removed after `kQ3EventValidMs`.
inline constexpr int32_t kQ3EventBit1 = 0x100, kQ3EventBit2 = 0x200;
inline constexpr int32_t kQ3EventBits = kQ3EventBit1 | kQ3EventBit2;
inline constexpr int32_t kQ3EventValidMs = 300;

enum Q3Event : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3EvNone = 0,
  kQ3EvFootstep,
  kQ3EvFootstepMetal,
  kQ3EvFootSplash,
  kQ3EvFootWade,
  kQ3EvSwim,
  kQ3EvStep4,
  kQ3EvStep8,
  kQ3EvStep12,
  kQ3EvStep16,
  kQ3EvFallShort,
  kQ3EvFallMedium,
  kQ3EvFallFar,
  kQ3EvJumpPad,
  kQ3EvJump,
  kQ3EvWaterTouch,
  kQ3EvWaterLeave,
  kQ3EvWaterUnder,
  kQ3EvWaterClear,
  kQ3EvItemPickup,
  kQ3EvGlobalItemPickup,
  kQ3EvNoAmmo,
  kQ3EvChangeWeapon,
  kQ3EvFireWeapon,
  kQ3EvUseItem0,  // plus the holdable's number, sixteen in all
  kQ3EvUseItem15 = kQ3EvUseItem0 + 15,
  kQ3EvItemRespawn,
  kQ3EvItemPop,
  kQ3EvPlayerTeleportIn,
  kQ3EvPlayerTeleportOut,
  kQ3EvGrenadeBounce,
  kQ3EvGeneralSound,
  kQ3EvGlobalSound,
  kQ3EvGlobalTeamSound,
  kQ3EvBulletHitFlesh,
  kQ3EvBulletHitWall,
  kQ3EvMissileHit,
  kQ3EvMissileMiss,
  kQ3EvMissileMissMetal,
  kQ3EvRailTrail,
  kQ3EvShotgun,
  kQ3EvBullet,
  kQ3EvPain,
  kQ3EvDeath1,
  kQ3EvDeath2,
  kQ3EvDeath3,
  kQ3EvObituary,
  kQ3EvPowerupQuad,
  kQ3EvPowerupBattleSuit,
  kQ3EvPowerupRegeneration,
  kQ3EvGibPlayer,
  kQ3EvScorePlum,
  kQ3EvProximityMineStick,
  kQ3EvProximityMineTrigger,
  kQ3EvKamikaze,
  kQ3EvObeliskExplode,
  kQ3EvObeliskPain,
  kQ3EvInvulnerabilityImpact,
  kQ3EvJuiced,
  kQ3EvLightningBolt,
  kQ3EvDebugLine,
  kQ3EvStopLoopingSound,
  kQ3EvTaunt,
  kQ3EvTauntYes,
  kQ3EvTauntNo,
  kQ3EvTauntFollowMe,
  kQ3EvTauntGetFlag,
  kQ3EvTauntGuardBase,
  kQ3EvTauntPatrol,
  kQ3EventCount,
};

// What `kQ3EvGlobalTeamSound` calls out to everyone (its event's number).
enum Q3TeamCall : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3CallRedCapture = 0,
  kQ3CallBlueCapture,
  kQ3CallRedReturn,
  kQ3CallBlueReturn,
  kQ3CallRedTaken,
  kQ3CallBlueTaken,
  kQ3CallRedObeliskAttacked,
  kQ3CallBlueObeliskAttacked,
  kQ3CallRedScored,
  kQ3CallBlueScored,
  kQ3CallRedTookLead,
  kQ3CallBlueTookLead,
  kQ3CallTeamsTied,
  kQ3CallKamikaze,
};

// A player's animations: the whole body's deaths, then the torso's and the legs'. A state's
// `legs_anim` and `torso_anim` carry one with `kQ3AnimToggle` flipped each time one starts, so
// the same animation started twice restarts.
inline constexpr int32_t kQ3AnimToggle = 128;

enum Q3Anim : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3AnimDeath1 = 0,
  kQ3AnimDead1,
  kQ3AnimDeath2,
  kQ3AnimDead2,
  kQ3AnimDeath3,
  kQ3AnimDead3,
  kQ3TorsoGesture,
  kQ3TorsoAttack,
  kQ3TorsoAttack2,  // the gauntlet's
  kQ3TorsoDrop,
  kQ3TorsoRaise,
  kQ3TorsoStand,
  kQ3TorsoStand2,  // the gauntlet's
  kQ3LegsWalkCrouched,
  kQ3LegsWalk,
  kQ3LegsRun,
  kQ3LegsBack,
  kQ3LegsSwim,
  kQ3LegsJump,
  kQ3LegsLand,
  kQ3LegsJumpBack,
  kQ3LegsLandBack,
  kQ3LegsIdle,
  kQ3LegsIdleCrouched,
  kQ3LegsTurn,
  kQ3TorsoGetFlag,
  kQ3TorsoGuardBase,
  kQ3TorsoPatrol,
  kQ3TorsoFollowMe,
  kQ3TorsoAffirmative,
  kQ3TorsoNegative,
  kQ3AnimFileCount,  // the animations a player model's file lists
  kQ3LegsBackCrouched,
  kQ3LegsBackWalk,
  kQ3FlagRun,
  kQ3FlagStand,
  kQ3FlagStandToRun,
  kQ3AnimCount,
};

}  // namespace ge::classic
