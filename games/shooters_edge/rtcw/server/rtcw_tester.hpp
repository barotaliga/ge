// A PLAYER THAT PLAYS A CAMPAIGN LEVEL: a bot in the player's own slot, playing by commands alone
// under the level's rules as a person at the keys does, so a level's way from its start to its
// exit is walked by a machine and its outcome held by a digest. It is the project's own tester,
// not one of the game's characters.
//
// - **The plan** (`rtcw_tester_plan`): a level's steps in order, off its way through the map: reach
//   the trigger that sets off a name, reach a place, or use a named thing. A step is done when the
//   player's box touches the trigger, comes within `kNear` of the place, or the thing has moved.
//   What a plan names and the level lacks is a fault.
// - **Moving**: along the way his own pathfinder finds (rtcw_tester_way.hpp) to the step's place;
//   an enemy he only has a knife for, and things worth having near by, come first (a thing with no
//   way to it, a long one, or not had in `kWantsMs`, he gives up on). Off an edge he goes slowly.
// - **What bars the way**: a shut door ahead is looked at and used (the use key let go between
//   presses), and he backs out of its swing; something that breaks is shot, under his feet too when
//   the way goes down through it. Stood still for two seconds he jumps, then steps
//   aside, a side by the dice.
// - **Fighting** (rtcw_tester_fight.hpp): the nearest enemy he sees is faced at `kTurn` degrees a
//   second and shot at the head with the gun for the distance. Near by he steps from side to side,
//   far off he crouches and holds still, one too far or that nothing hurts he shoots at in passing,
//   and with an empty clip or badly hurt he goes out of sight.
//
// ge:summary Return to Castle Wolfenstein's tester: a bot that plays a campaign level through
// ge:keywords rtcw tester playthrough campaign-bot player-bot plan step play-through
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_way.hpp"

namespace shooters_edge::server {

enum class RtcwTesterGoal : uint8_t { kTrigger, kPlace, kUse };

struct RtcwTesterStep {
  RtcwTesterGoal goal = RtcwTesterGoal::kPlace;
  std::string_view name;  // the trigger's target, or the thing's name; a place's is for people
  sh::Vec3f at;           // a place, or where to stand to use the thing
};

// The way through the campaign's level `map`; empty when none is written down.
std::span<const RtcwTesterStep> rtcw_tester_plan(std::string_view map);

struct RtcwTester {
  std::span<const RtcwTesterStep> plan;
  size_t step = 0;  // the plan's length once it is through
  RtcwWays ways;
  std::vector<RtcwWayPoint> way;  // the way he is on, and the point of it he goes to
  size_t way_at = 0;
  sh::Vec3f way_lo, way_hi;  // where it leads
  // The thing lying about that he goes for, and those he gave up on.
  int32_t wants = -1, wants_since = 0;
  std::vector<int32_t> given_up;
  int32_t ask_again_at = 0, feel_again_at = 0;
  sh::Vec3f view;  // degrees
  sh::Vec3f stood;
  int32_t stood_since = 0;           // level ms he has been about `stood`
  int32_t step_since = 0;            // level ms the step was begun
  int32_t enemy = -1;                // whom he fights: a client slot
  int32_t enemy_left = 0;            // his health
  int32_t fought = -1, seen_at = 0;  // whom he fought last, and the level ms he last saw him
  int32_t hurt_him_at = 0;           // level ms he was last hurt, or first seen
  // Out of the enemies' sight: where, until when, and when he may hide again.
  bool hides = false;
  sh::Vec3f hide_at;
  int32_t hide_until = 0, hide_again_at = 0;
  // No way on: the charge he goes to set off, from where, and until when.
  int32_t charge = -1, charge_until = 0;
  sh::Vec3f charge_at, charge_from;
  // Before a gap: he steps back for a run, then runs.
  int32_t backs_since = -1;  // level ms he began to step back; -1 not
  bool runs = false;
  int32_t barred = -1;   // the entity in his way
  float side = 1;        // which way he steps aside, 1 the right
  bool pressed = false;  // the use key was down in his last command
  int32_t shots = 0;     // commands with the trigger down
  bool checked = false;  // the plan's names were looked up
  bool cut = false;      // he asked for the scene to end
  int32_t lost = 0;      // times he found no way, and those in a row now
  int32_t lost_running = 0;
  std::vector<int32_t> step_ms;  // level ms each step was done at
  std::string fault;
  ge::core::Rng dice = ge::core::make_rng(1);
};

// What the server sent the player since last asked (`r.out`, emptied), answered as his client does:
// a scene's start and stop are owned to, and a scene he watches is cut short.
void rtcw_tester_hears(RtcwGameRules& r, RtcwTester& t, int32_t slot);
// The command of the player in `slot` for the level's time now.
gc::RtcwCommand rtcw_tester_think(RtcwGameRules& r, RtcwTester& t, int32_t slot);

}  // namespace shooters_edge::server
