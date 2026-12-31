// A SINGLE PLAYER CHARACTER'S MOVES: how a character of the campaign gets somewhere over the
// level's bot map, and how its script sends it to a marker.
//
// - **What it thinks** (`RtcwCastThink`): a character either stands idle or chases an entity (a
//   marker its script named), within a reach and with or without slowing near it. Each think begins
//   with its pace back at full, any view lock let go, and a stride its script set for one frame
//   (walk or crouch) back to its own.
// - **The chase** (`rtcw_cast_chase_step`): it goes idle when it has nothing to chase, when its
//   script has stopped asking for the goto (the ask is renewed every frame it runs: half a second),
//   or when, slowing near, it is within reach and on the ground: then, unless it was its script's
//   goto, it stands by what it chased (`rtcw_cast_chase_idle_step`) instead. It stands by too while
//   a character it chases has not joined yet early in the level (the first 3 seconds); later it
//   gives up. Any change of what it does by its own turn marks the think as changed then and
//   forgets the ways given up on; the script's goto holds only while that mark is the one it
//   started under. Idle forgets any enemy it held.
// - **Standing by** (`rtcw_cast_chase_idle_step`): it goes idle with nothing to stand by, waits
//   while that is not in the level or a goto's ask has run out, and chases it again (slowing) once
//   it is further than the reach; otherwise it stays and faces its last enemy, else the character
//   it stands by.
// - **Slowing near** (`rtcw_cast_pace_for_distance`): with a reach under 48, the pace falls with
//   the distance left past the reach, over what it covers in a fifth of a second walking or
//   crouching and three tenths running: from a fifth (three tenths crouching) up to full.
// - **The script's goto** (`rtcw_cast_goto`): if the character is already chasing the marker of
//   that name under the same think, the goto is done once it is within reach slowing, or within 64
//   not stopping, and it goes idle; otherwise the ask is renewed. Else the marker is looked up by
//   name (any case) among the markers: none is a fault, within 8 is done at once, else the chase
//   starts (reach 8 slowing, 32 with `nostop`) and the goto waits. `walktomarker` and
//   `crouchtomarker` walk or crouch for the frame while it is not done, or, stopping, still moving.
// - **To a character** (`gotocast`, `walktocast`, `crouchtocast`): the same with the character of
//   that exact name (`player` the player) and the name its spawner bore (a character keeps it): a
//   chase slowing to within 64, done within 64, not a goto (the chase goes on when the script stops
//   asking); walking or crouching while not done. `followcast` starts that chase and is done at
//   once: within reach the follower stands by.
// - **A move** (`rtcw_cast_move_to`): the goal is an 8-unit box round the point, in the area a
//   move to that character last found it in (within a tenth of a second) or else the point's area
//   (searched a little upwards and round about when the point lies in none). A new goal point, or
//   a character slower than 100, forgets the ways given up on; chasing without slowing, it runs
//   into the goal at full speed. The bot library moves it with the
//   character's ways (no jump pads, weapon jumps, ramp, strafe or double jumps, no lava); a failed
//   move forgets those ways and stands still. A good move to another character keeps that
//   character's area for the next mover; when the way sets the view it is locked there (the
//   character moves once facing it), otherwise, unless it fired this frame, it looks at the goal
//   while barely moving, else along its velocity, else along its move; where the route turns a
//   corner ahead it swings that view towards the corner by up to 45 degrees and looks half as far
//   up or down as the route (unless it moves only forward). Told to
//   route by hand to a marker, it walks straight at it, slowing inside 64.
//
// ge:summary Return to Castle Wolfenstein's character moves: the chase, script gotos, bot moves
// ge:keywords rtcw cast move chase gotomarker walktomarker crouchtomarker move-to-pos
// ge:keywords gotocast walktocast crouchtocast followcast chase-idle
// ge:keywords speed-scale slow-approach bot-map
// ge:skill shooter
// ge:test tests/rtcw_cast_move_test.cpp
#pragma once

#include <cstdint>
#include <limits>

#include "gen3/aas.hpp"
#include "gen3/bot_move.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_run.hpp"

namespace shooters_edge::server {

// What a character does as it thinks.
enum class RtcwCastFunc : uint8_t {
  kIdle,
  kChase,
  kChaseIdle,
  kInspectFriend,
  kInspectImpact,
  kInspectNoise,
  kBattle,       // it stands and shoots
  kBattleChase,  // it goes after its enemy, shooting as it can
  kTakeCover,    // it runs to where its enemy does not see it, and stays a while
  kHunt,         // it follows the trail of an enemy out of sight
  kAmbush,       // it waits, hidden, for its enemy to come back
  kAvoidDanger,  // it runs from a danger and stays away while it lasts
  kFlush,        // it throws a grenade after an enemy out of sight
  kKick,         // it runs to a grenade to kick it back
  kRoll,         // it rolls out of its enemy's aim
  kDoorway,      // it waits beside a door (rtcw_campaign_doorway.hpp)
  kMountedGun,   // it is at a mounted gun (rtcw_campaign_mount.hpp)
  kOwnMove,      // a monster's own move (rtcw_campaign_blows.hpp)
  kFlip          // it tumbles on along its way (rtcw_campaign_roll.hpp)
};
// How it carries itself: its own way, walking or crouching.
enum class RtcwStride : uint8_t { kOwn, kWalk, kCrouch };

inline constexpr int32_t kRtcwNever = std::numeric_limits<int32_t>::min() / 2;
// How long into the level a character still waits for another to join (ms).
inline constexpr int32_t kRtcwJoinWaitMs = 3000;
// How near a character's chase of another comes, and how near its script's goto counts as there.
inline constexpr float kRtcwReachCast = 64;
// What a character told to stay chases: no entity, but the place where it was told so.
inline constexpr int32_t kRtcwFollowsPlace = ge::classic::kRtcwEntityNone;

struct RtcwCastThink {
  RtcwCastFunc func = RtcwCastFunc::kIdle;
  int32_t changed_at = 0;  // ms: when it last changed what it does by its own turn
  int32_t follow = -1;     // the entity chased
  float reach = 0;
  bool slow = false;  // slows near it and stops within reach
  bool is_goto = false;
  int32_t asked_until = 0;                     // ms: a goto runs while its script asks
  RtcwCastFunc after = RtcwCastFunc::kBattle;  // what it goes back to from a roll or a tumble
  RtcwStride stride = RtcwStride::kOwn;
  bool stride_frame = false;  // the stride holds for this frame only
  float pace = 1;
  bool view_locked = false;
  ge::shooter::Vec3f lock;   // the angles a locked view keeps
  ge::shooter::Vec3f place;  // where it stays, when that is what it follows
};

// What a character's moving keeps between frames.
struct RtcwCastMove {
  ge::gen3::BotMoveState ms;
  ge::shooter::Vec3f went;  // the last goal point
  bool has_went = false;
  bool blocked = false;  // something stood in its last move's way
  // Where a move to this character last found it, and when.
  int32_t area = 0;
  int32_t area_at = kRtcwNever;
};

// The area a point lies in, else one a short line from it reaches (upwards, then round about).
int32_t rtcw_cast_point_area(const ge::gen3::Aas& aas, ge::shooter::Vec3f p);

void rtcw_cast_think_begins(RtcwCastThink& t);
// Goes idle; `turned`: by its own turn, which marks the think as changed.
void rtcw_cast_idle(RtcwCastThink& t, RtcwCastMove& m, int32_t now, bool turned);
void rtcw_cast_chase_start(RtcwCastThink& t, int32_t entity, float reach, bool slow);
// Stands by `entity` within `reach`.
void rtcw_cast_chase_idle_start(RtcwCastThink& t, RtcwCastMove& m, int32_t entity, float reach);
// Marks the think as changed by its own turn at `now`.
void rtcw_cast_turned(RtcwCastThink& t, RtcwCastMove& m, int32_t now);

struct RtcwChaseNow {
  int32_t now = 0;
  float distance = 0;  // to the entity chased
  bool grounded = false;
  bool scripted = false;  // it is the script's goto entity
  bool ready = true;      // it is in the level
  bool waits = false;     // a character, which may still join early in the level
};
// kHold: it stands by what it chased.
enum class RtcwChaseStep : uint8_t { kIdle, kMove, kHold };
RtcwChaseStep rtcw_cast_chase_step(const RtcwCastThink& t, const RtcwChaseNow& now);
enum class RtcwChaseIdleStep : uint8_t { kIdle, kWait, kChase, kStay };
RtcwChaseIdleStep rtcw_cast_chase_idle_step(const RtcwCastThink& t, const RtcwChaseNow& now);

struct RtcwSpeeds {
  float run = 0, walk = 0, crouch = 0;
};
// The pace for `distance` left to a reach of `reach`.
float rtcw_cast_pace_for_distance(RtcwStride stride, bool crouching, float distance, float reach,
                                  const RtcwSpeeds& speeds);

// The pace a chase slows to with `distance` left: only a slowing chase with a reach under 48.
void rtcw_cast_chase_slows(RtcwCastThink& t, float distance, bool crouching,
                           const RtcwSpeeds& speeds);

struct RtcwGotoNow {
  int32_t now = 0;
  bool chasing_named = false;  // the entity its goto chases bears the name asked
  float to_chased = 0;         // the distance to it
  int32_t marker = -1;         // the marker (or character) of that name (-1: none)
  float to_marker = 0;
  bool nostop = false;
  bool cast = false;  // to a character
};
enum class RtcwGotoOut : uint8_t { kDone, kGoing, kStarted, kNoMarker };
RtcwGotoOut rtcw_cast_goto(RtcwCastThink& t, RtcwCastMove& m, RtcwScriptStatus& status,
                           const RtcwGotoNow& now);
// Whether a stride's goto (`walktomarker`, `crouchtomarker`) is done, given the goto's answer;
// the stride is set for the frame when it is not.
bool rtcw_cast_goto_stride(RtcwCastThink& t, RtcwGotoOut out, RtcwStride stride, bool nostop,
                           bool moving);

struct RtcwMoveBody {
  int32_t slot = 0;
  ge::shooter::Vec3f origin, velocity, view;
  float view_height = 0, think_s = 0, running_speed = 0;
  bool on_ground = false, ducked = false, knocked = false, water_jump = false;
  bool fired = false;          // it fired this frame: its view stays on its aim
  bool route_by_hand = false;  // it walks straight at markers
  bool walk_forward = false;   // it moves only forward: it never looks round corners
};
struct RtcwMoveGoal {
  ge::shooter::Vec3f at;
  int32_t entity = -1;
  int32_t area = 0;
  bool marker = false;
  int32_t ways = 0;  // the ways it may use (tfl::k*); 0: a character's
};
struct RtcwMoveOut {
  bool failure = false;
  bool view_set = false;     // `ideal` is where it now wants to look
  bool on_obstacle = false;  // the move stands it on an obstacle
  ge::shooter::Vec3f ideal;
};

// The ways a character may use.
int32_t rtcw_cast_ways();
// The goal area for a move to `at` chasing `entity`, given that entity's move when it is a
// character (null otherwise).
int32_t rtcw_cast_goal_area(const ge::gen3::Aas& aas, const RtcwCastMove* of, int32_t now,
                            ge::shooter::Vec3f at);
// One move towards `goal`; the hands it leaves are `lib.hands[body.slot]`.
RtcwMoveOut rtcw_cast_move_to(ge::gen3::BotLib& lib, RtcwCastThink& t, RtcwCastMove& m,
                              const RtcwMoveBody& body, const RtcwMoveGoal& goal);

}  // namespace shooters_edge::server
