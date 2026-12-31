// RETURN TO CASTLE WOLFENSTEIN'S PLAYER MOVE: its records, numbers and world. One command moves
// one player through a world, as the game's server and its predicting client both run it.
//
// The state is two records: what the client is told (`RtcwPlayerState`, rtcw_state.hpp) and what
// only the server keeps between commands (`RtcwMoveKeep` here: the old and outside events, the
// sprint's tiredness, the jump's time, the fire button's release, the spread as a fraction, each
// weapon's heat, the lean's hold). The world is the caller's (`RtcwWorld`: a trace and the
// contents at a point), so the same move runs over a map's brushes, a server's entities and a
// test's course. The game's single player server traces a player as the capsule its box stands
// for; its multiplayer server traces the box.
//
// The move's own dice (the breath a jump lets out, the weapon's spread kicking up) come from the
// caller (`RtcwMove::dice`), so a recording repeats and a test can hold them.
//
// ge:summary Return to Castle Wolfenstein's move: its records, numbers, world and the server's keep
// ge:keywords rtcw rtcw-move player-move move-keep sprint stamina lean ladder crouch weapon-time
// ge:keywords rtcw_move rtcw_world rtcw_trace rtcw_move_keep run-speed-scale sprint-speed-scale
// ge:keywords capsule-trace dice
// ge:skill classic shooter move
// ge:test tests/rtcw_move_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::shooter {
struct BodyBoxes;
}

namespace ge::classic {

using ge::shooter::Vec3f;

// The move's kinds (`RtcwPlayerState::move_type`).
enum RtcwMoveType : int32_t {  // NOLINT(performance-enum-size): a 32-bit state field
  kRtcwMoveNormal = 0,
  kRtcwMoveNoclip = 1,
  kRtcwMoveSpectator = 2,  // flies, stopped by walls
  kRtcwMoveDead = 3,
  kRtcwMoveFreeze = 4,
  kRtcwMoveIntermission = 5,
};

// The command's buttons and weapon buttons.
inline constexpr int32_t kRtcwButtonAttack = 1, kRtcwButtonTalk = 2, kRtcwButtonUseHoldable = 4,
                         kRtcwButtonGesture = 8, kRtcwButtonWalking = 16, kRtcwButtonSprint = 32,
                         kRtcwButtonActivate = 64, kRtcwButtonAny = 128;
inline constexpr int32_t kRtcwWeaponAttack2 = 1, kRtcwWeaponZoom = 2, kRtcwWeaponQuickGrenade = 4,
                         kRtcwWeaponReload = 8, kRtcwWeaponLeanLeft = 16, kRtcwWeaponLeanRight = 32;
inline constexpr int32_t kRtcwWeaponDrop = 64;  // multiplayer: drop the weapon

// The move's flags (`RtcwPlayerState::move_flags`).
inline constexpr int32_t kRtcwFlagDucked = 1, kRtcwFlagJumpHeld = 2, kRtcwFlagLadder = 4,
                         kRtcwFlagBackwardsJump = 8, kRtcwFlagBackwardsRun = 16,
                         kRtcwFlagTimeLand = 32, kRtcwFlagTimeKnockback = 64,
                         kRtcwFlagTimeWaterJump = 256, kRtcwFlagRespawned = 512,
                         kRtcwFlagUseItemHeld = 1024, kRtcwFlagFollow = 4096,
                         kRtcwFlagScoreboard = 8192, kRtcwFlagLimbo = 16384;
// Single player: no wishes, buttons or kick are taken (a scripted scene); multiplayer: the
// grapple's pull, which nothing sets.
inline constexpr int32_t kRtcwFlagIgnoreInput = 2048;
// Single player: the hold after a saved game loads; multiplayer: the player locked in place.
inline constexpr int32_t kRtcwFlagTimeLoad = 32768;

// The entity flag of a player who looks through a scope or binoculars.
inline constexpr int32_t kRtcwEntityZooming = 0x400000;

// The stats the move reads (`RtcwPlayerState::stats`).
inline constexpr int kRtcwStatHealth = 0, kRtcwStatHoldable = 1, kRtcwStatArmor = 2,
                     kRtcwStatKeys = 3, kRtcwStatDeadYaw = 4, kRtcwStatMaxHealth = 6,
                     kRtcwStatPlayerClass = 7;
// Quake II's things of capture the flag, where the server lends them (classic remix): the tech he
// carries (0: none), how fast the hook that holds draws him (0: it does not), and where it holds,
// in whole units. The move draws him by these alone, so a client foresees it.
inline constexpr int kRtcwStatTech = 10, kRtcwStatHookSpeed = 11, kRtcwStatHookPoint = 12;
inline constexpr int32_t kRtcwTechAccel = 3;  // the tech his weapons work twice as fast by

// The surface flag a ladder's faces carry: a player facing one and pressing on climbs.
inline constexpr int32_t kRtcwSurfLadder = 0x8;

// A spawned player's body, the same in both releases.
inline constexpr float kRtcwBoxHalf = 18, kRtcwBoxLow = -24, kRtcwBoxHigh = 48;
inline constexpr float kRtcwViewStand = 40, kRtcwViewCrouch = 16, kRtcwViewDead = -16;
inline constexpr float kRtcwRunSpeedScale = 0.8f, kRtcwSprintSpeedScale = 1.1f,
                       kRtcwCrouchSpeedScale = 0.25f;
inline constexpr int32_t kRtcwSprintFull = 20000;  // the stamina a rested player has, ms
// The yaw of a dead body that turns to nobody: its view goes where it looks.
inline constexpr int32_t kRtcwLooksAbout = 999;
inline constexpr int32_t kRtcwDefaultGravity = 800, kRtcwDefaultSpeed = 320;
inline constexpr int kRtcwMaxTouch = 32;

// One trace's answer, as the world gives it.
struct RtcwTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  Vec3f end;
  Vec3f normal;  // the plane hit
  int32_t surface_flags = 0;
  int32_t contents = 0;
  int32_t entity = kRtcwEntityNone;  // the entity hit: kRtcwEntityWorld for the map
};

// The world a move collides through: the box from `start` to `end` against everything `mask`
// names but the entity `pass` (the player itself), and the contents at a point.
struct RtcwWorld {
  void* ctx = nullptr;
  RtcwTrace (*trace)(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                     int32_t mask) = nullptr;
  int32_t (*contents)(void* ctx, Vec3f point, int32_t pass) = nullptr;
};

// What the server keeps of a player between commands and never sends.
struct RtcwMoveKeep {
  int32_t old_event_sequence = 0;
  int32_t external_event = 0, external_event_parm = 0, external_event_time = 0;
  int32_t item = 0, holding = 0;
  int32_t ping = 0;
  int32_t move_frame_count = 0;
  int32_t entity_event_sequence = 0;
  int32_t sprint_exert_time = 0;  // ms: when sprinting last tired the player
  int32_t jump_time = 0;          // ms: when the last jump went
  int32_t weapon_anim_timer = 0;
  int32_t released_fire = 0;   // 1: the fire button has come up since the last shot; 2: and gone
                               // down again before the weapon was ready (rtcw_worn_press)
  float aim_spread_float = 0;  // the spread before it is rounded for the client
  int32_t last_fire_time = 0;
  int32_t quick_grenade_time = 0;
  int32_t lean_stop_time = 0;  // ms: a lean stopped by a wall stays stopped until then
  int32_t weapon_heats[kRtcwMaxWeapons] = {};
  int32_t venom_time = 0;
  int32_t accuracy_show = 0, accuracy_hide = 0;  // single player
  int32_t identify_client = 0;                   // multiplayer
  int32_t block_center_view_time = 0;  // multiplayer, ms: a scoped shot holds the view off-centre
  // Quake II's fire run in the hands (rtcw_worn_trigger): its frame, 0 when none is under way, and
  // the shots of the held trigger in a row. Last: what is above is the release's own.
  int32_t run_frame = 0, run_shots = 0;
};

// What the body's animation is asked (an animation script, rtcw_anim_play.hpp, answers): an event
// played, a condition told (`condition` an `RtcwAnimCond`, rtcw_anim_script.hpp), the clips for a
// way of moving (`movetype` an `RtcwMovetype`; the answer below 0 when the script holds none) and
// the distance between footfalls of the legs' clip at a speed (below 0: the clip sets none, and the
// footsteps keep the move's own beat). Unset: the body has no script and nothing plays.
struct RtcwBodyAnim {
  void* ctx = nullptr;
  void (*event)(void* ctx, RtcwPlayerState& ps, int32_t event, bool keep_going,
                bool force) = nullptr;
  void (*condition)(void* ctx, int32_t client, int32_t condition, int32_t value) = nullptr;
  int32_t (*move)(void* ctx, RtcwPlayerState& ps, int32_t movetype) = nullptr;
  float (*footstep_gap)(void* ctx, const RtcwPlayerState& ps, float xy_speed) = nullptr;
};

// The breath a running player lets out, which the game keeps once for every player it moves:
// at most one every half second of command time, never the same of the three twice running.
struct RtcwExertVoice {
  int32_t last_time = 0;
  int32_t last = 0;
};

// Multiplayer's mounted gun as the player holds it: the view turns at most 300 degrees a second
// and stays within the gun's arcs about the way it points (degrees).
struct RtcwMountedGun {
  float vertical_arc = 0, horizontal_arc = 0;
  float center[3] = {};
};

// The move's dice: a whole number 0..0x7fff a throw.
struct RtcwDice {
  void* ctx = nullptr;
  int32_t (*roll)(void* ctx) = nullptr;
};

// The server's settings the move reads.
struct RtcwMoveRules {
  RtcwRelease release = RtcwRelease::kSingle;
  int32_t game_type = kRtcwGameSingle;
  bool reloading = false;  // the campaign's level-load hold: no weapon goes off
  int32_t soldier_charge_ms = 0, engineer_charge_ms = 0, medic_charge_ms = 0,
          lieutenant_charge_ms = 0;
};

struct RtcwWorn;      // rtcw_worn_arms.hpp
struct RtcwWornMove;  // rtcw_worn_move.hpp

struct RtcwMove {
  // In.
  RtcwCommand cmd{}, old_cmd{};
  int32_t trace_mask = kRtcwMaskPlayerSolid;
  bool no_footsteps = false;
  bool no_weapon_clips = false;    // the server's setting: weapons fire from the ammo, no clips
  const RtcwWorn* worn = nullptr;  // another game's weapons, fired from this one's
  const RtcwWornMove* physics = nullptr;         // a player's: another game's movement
  const ge::shooter::BodyBoxes* body = nullptr;  // and its box, which the state's sizes are of
  bool gauntlet_hit = false;
  bool auto_reload = false;  // multiplayer: the player's own setting to reload an empty clip
  int32_t fixed_msec = 0;    // above 0: steps of this length
  RtcwDice dice{};
  RtcwBodyAnim anim{};
  RtcwExertVoice* voice = nullptr;  // the server's; none: no breath is heard
  RtcwMountedGun gun{};
  // Out, of the last step run.
  int32_t touch_count = 0;
  int32_t touch[kRtcwMaxTouch] = {};
  Vec3f mins, maxs;
  int32_t water_type = 0;
  int32_t water_level = 0;
  float xy_speed = 0;
};

// THE MOVE. One command run on `ps`: cut into steps no longer than `m.fixed_msec` (66 ms without
// one), each moved through `world` by the release's own rules (rtcw_move.cpp): the view and the
// lean, the duck, the ground, the ladder, the one way of moving that applies (flying, the
// ladder, a jump out of water, swimming, walking, falling), the stamina, the weapon in the hands
// (rtcw_hands.hpp), the footsteps and the splashes, the velocity snapped whole. A command older
// than the state is dropped; one more than a second ahead moves only its last second.
void rtcw_move(RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwMove& m, const RtcwWorld& world,
               const RtcwMoveRules& rules);

// An angle in degrees as a command's 16-bit turn.
inline int32_t rtcw_angle_to_short(float degrees) {
  return static_cast<int32_t>(degrees * 65536 / 360) & 65535;
}

}  // namespace ge::classic
