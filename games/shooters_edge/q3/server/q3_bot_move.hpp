// QUAKE III ARENA'S BOTS MOVING ALONG THEIR WAYS: how one of the original bots gets to a goal
// over the bot map, frame by frame, as the original bot library moves it, so it runs, jumps,
// climbs, rides and waits where theirs did.
//
// - **Which way next**: from the bot's area (its own, or the nearest area with ways out within a
//   few units), the way whose end is quickest to the goal, leaving out kinds the bot may not use,
//   the area it just came from while the goal is the same, a way it gave up on more than four
//   times in six seconds, and ways that lead through a spot it was told to avoid. A way is kept
//   until it times out (5 to 10 seconds by kind), the area or the goal changes.
// - **Each kind of way** has its own hands: walking (slower near a gap, crouching into a
//   crouch-only area), crouching, barrier jumps, ladders, walking off ledges (with air control
//   down to the landing), jumps from a run-up, swimming and jumping out of water, teleporters,
//   elevators and bobbing platforms (wait at the bottom, ride to the centre, step off at the top),
//   rocket and BFG jumps (look straight down, jump and fire), jump pads. Off the ground the same
//   way is finished in the air.
// - **Blocked**: an entity in the way three units ahead, or one stood on outside any area with
//   ways, is reported with the entity; standing on a mover that is not the way's, the mover's own
//   way is taken.
// - **The grappling hook's way** (only when the bot may use it, `q3tfl::kGrapple`: `bot_grapple`):
//   the bot walks to the way's start looking at its end, and once there and aimed (within two
//   degrees) throws the hook, if the line to the end is clear; it holds fire while the hook flies
//   or pulls, and lets go when it is pulled close to the end and gets no closer, or when the hook
//   has been gone or stuck for 0.4 seconds; leaving that way lets the hook go.
//
// ge:summary Quake III Arena's bots moving to a goal: the next way, each kind's hands, blocked
// ge:keywords q3 bot-move move-to-goal travel-types elevator func-bob rocket-jump avoid-spots
// ge:keywords q3_bot_move_to_goal q3_bot_move_in_direction movement-view-target botlib
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_bot_world.hpp"

namespace shooters_edge::server {

// What an inline model of the map is to the bots, from its entity's class.
// The bot library's state over one map, shared by every bot on it.
struct Q3BotLib {
  const Q3Aas* aas = nullptr;
  Q3AasRoutes routes;
  Q3AasLinks links;
  Q3AasWorld world;
  Q3AasPhysics physics;
  Q3BotEntities entities;  // the brush models and the entities the game hands over
  float time = 0;          // the bot library's clock, seconds
  // The server's step, barrier and gravity, and the weapons of a weapon jump (from the settings).
  float step = 0, barrier = 0, gravity = 0;
  int32_t rocket_weapon = 0, bfg_weapon = 0;
  // The grappling hook: its weapon, and the entity kind its thrown hook travels as.
  int32_t grapple_weapon = 0, missile_kind = 0;
  ge::core::Rng rng = ge::core::make_rng(0x51b07);
  std::vector<Q3BotHands> hands;  // per client
};

// The bot library over `aas` (which must outlive it) and the map's brush models, with as many
// bots as the settings' `maxclients` and entities as their `maxentities`.
Q3BotLib q3_bot_lib(const Q3Aas& aas, const Q3BotSettings& settings,
                    std::vector<Q3BotModel> models = {});
// Begins a frame at clock `time` (seconds): the world's entities are handed over after it.
void q3_bot_start_frame(Q3BotLib& lib, float time);

// Move flags (bits): set by the game each frame (on the ground, teleported, water jump, walk,
// grapple pull) or by the moving itself.
namespace q3mfl {
inline constexpr int32_t kBarrierJump = 1, kOnGround = 2, kSwimming = 4, kAgainstLadder = 8,
                         kWaterJump = 16, kTeleported = 32, kGrapplePull = 64, kActiveGrapple = 128,
                         kGrappleReset = 256, kWalk = 512;
}  // namespace q3mfl
// What a move answers (bits), and why it failed or waits.
namespace q3mr {
inline constexpr int32_t kMovementView = 1, kSwimView = 2, kWaiting = 4, kMovementViewSet = 8,
                         kMovementWeapon = 16, kOnObstacle = 32, kOnBob = 64, kOnElevator = 128,
                         kBlockedBySpot = 256;
inline constexpr int32_t kElevatorUp = 1, kWaitForBob = 2, kBadGrapplePath = 4, kInSolid = 8;
}  // namespace q3mr
// How a bot moves in a direction (bits).
namespace q3mv {
inline constexpr int32_t kWalk = 1, kCrouch = 2, kJump = 4, kGrapple = 8, kRocketJump = 16,
                         kBfgJump = 32;
}  // namespace q3mv
// Avoid spots: clear them all, always avoid, or never let one block the way entirely.
inline constexpr int32_t kQ3AvoidClear = 0, kQ3AvoidAlways = 1, kQ3AvoidDontBlock = 2;

struct Q3BotAvoidSpot {
  sh::Vec3f at;
  float radius = 0;
  int32_t kind = 0;
};

struct Q3BotGoal {
  sh::Vec3f origin;
  int32_t area = 0;
  sh::Vec3f mins, maxs;
  int32_t entity = 0, number = 0, flags = 0, item = 0;
};

// One bot's moving state: the inputs the game sets each frame, then what the moving keeps.
struct Q3BotMoveState {
  sh::Vec3f origin, velocity, view_offset, view;
  int32_t entity = 0, client = 0, presence = kQ3AasPresenceStand;
  float think_time = 0;
  int32_t area = 0, last_area = 0, last_goal_area = 0, last_way = 0;
  sh::Vec3f last_origin;
  int32_t way_area = 0, flags = 0, jumped_way = 0;
  float way_until = 0;
  // The one way given up on lately: until when, and how often in a row.
  int32_t avoid_way = 0, avoid_tries = 0;
  float avoid_until = 0;
  std::vector<Q3BotAvoidSpot> spots;
  // The hook on a grapple way: the flat distance to the way's end last frame, and the clock when
  // the hook was last seen flying or pulling (0: not on such a way).
  float grapple_distance = 0, grapple_seen = 0;
};

// The game's per-frame inputs (`flags`: only on ground, teleported, water jump, walk and grapple
// pull are taken; the others are kept as the moving left them).
struct Q3BotMoveInit {
  sh::Vec3f origin, velocity, view_offset, view;
  int32_t entity = 0, client = 0, presence = kQ3AasPresenceStand;
  float think_time = 0;
  int32_t flags = 0;
};
void q3_bot_move_begin(Q3BotMoveState& ms, const Q3BotMoveInit& init);

struct Q3BotMoveResult {
  bool failure = false, blocked = false;
  int32_t why = 0;      // q3mr kElevatorUp ... kInSolid
  int32_t blocker = 0;  // the entity in the way
  int32_t travel = 0;   // the kind of the way used, with its team bits
  int32_t flags = 0;    // q3mr bits
  int32_t weapon = 0;   // the weapon the move uses (a weapon jump)
  sh::Vec3f dir, view;  // `view`: the angles the move wants, with kMovementView
};

// Moves the bot one frame towards `goal`, using what `allowed` (q3tfl bits) lets it.
Q3BotMoveResult q3_bot_move_to_goal(Q3BotLib& lib, Q3BotMoveState& ms, const Q3BotGoal* goal,
                                    int32_t allowed);
// Moves the bot one frame in `dir` (q3mv kinds); false when the move would fail or hurt.
bool q3_bot_move_in_direction(Q3BotLib& lib, Q3BotMoveState& ms, sh::Vec3f dir, float speed,
                              int32_t kind);
// The area with ways out a point stands in, or the nearest one around it (0: none at all).
int32_t q3_bot_way_area(const Q3BotLib& lib, sh::Vec3f origin);
// The same, also asked at the floor below the point when `at_floor` (a bot on an entity).
int32_t q3_bot_way_area_at_floor(const Q3BotLib& lib, sh::Vec3f origin, bool at_floor);
// The area of a body of entity `entity` at `origin` by what it stands on: on a lift or a bobbing
// platform, the area its way leads to; on another entity, the area under it.
int32_t q3_bot_standing_area(const Q3BotLib& lib, sh::Vec3f origin, int32_t entity);
// A point `ahead` units along the bot's route to look at; false without a way or goal.
bool q3_bot_view_target(Q3BotLib& lib, const Q3BotMoveState& ms, const Q3BotGoal* goal,
                        int32_t allowed, float ahead, sh::Vec3f& target);
// Where along the route from `origin` the goal's entity would first see the bot (20 ways at most).
bool q3_bot_predict_visible(Q3BotLib& lib, sh::Vec3f origin, int32_t area, const Q3BotGoal* goal,
                            int32_t allowed, sh::Vec3f& target);
void q3_bot_add_avoid_spot(Q3BotMoveState& ms, sh::Vec3f at, float radius, int32_t kind);
void q3_bot_reset_avoid_ways(Q3BotMoveState& ms);
void q3_bot_reset_last_avoid_way(Q3BotMoveState& ms);

// The kind of an inline model by its entity's class name.
Q3BotModelKind q3_bot_model_kind(const char* classname);

}  // namespace shooters_edge::server
