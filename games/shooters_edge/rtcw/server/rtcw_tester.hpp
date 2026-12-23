// A PLAYER THAT PLAYS A CAMPAIGN LEVEL: a bot in the player's own slot, playing by commands alone
// under the level's rules as a person at the keys does, so a level's way from its start to its
// exit is walked by a machine and its outcome held by a digest. It is the project's own tester,
// not one of the game's characters.
//
// - **The plan** (`rtcw_tester_plan`): a level's steps in order, off its way through the map: reach
//   the trigger that sets off a name, reach a place, use a named thing (a door, or a switch by its
//   name or by what it sets off), stand on a lift, be carried to a place by what he stands on,
//   break a named thing, kill a named character where he is or lie in wait for him at a place, and
//   go quietly or not. A step is done when the player's box touches the trigger, comes within
//   `kNear` of the place, the door has moved, the switch was pressed, the thing is broken or the
//   character dead. What a plan names and the level lacks is a fault.
// - **Shut off**: when no way leads to the step's place he tries the switches he can get to, and
//   the places that unlock a door for whoever comes there, the nearest first, and waits `kSeeMs`
//   for what each does. When there is none to try, or the step's
//   trigger still sleeps, he hunts whoever of the enemy is left and can be got at, as many a level
//   opens its next part by the fallen.
// - **Moving**: along the way the shared search finds (rtcw_tester_way.hpp) to the step's place,
//   by the keys its feet press (rtcw_tester_feet.hpp fits them to this game's move);
//   an enemy he only has a knife for, and things worth having near by, come first (a thing with no
//   way to it, a long one, one up a ladder, or not had in `kWantsMs`, he gives up on for a while).
//   Badly hurt he remembers what heals a long way off, and near his end he runs for it out of a
//   fight.
// - **What bars the way**: a shut door ahead is looked at and used (the use key let go between
//   presses), and he waits out of its swing till it stands open; something that breaks is shot,
//   under his feet too when the way goes down through it. Stood still for two seconds he jumps,
//   then steps aside, a side by the dice.
// - **Fighting** (rtcw_tester_fight.hpp): the nearest enemy he sees is faced at `kTurn` degrees a
//   second and shot at the head with the gun for the distance. Near by he steps from side to side,
//   far off he crouches and holds still, one too far or that nothing hurts he shoots at in passing,
//   and with an empty clip or badly hurt he goes out of sight. What takes many rounds gets the big
//   gun, a giant a rocket from far off, and from what runs at him with its hands he backs away.
// - **Whoever runs him** may save the level and copy him, and go on from both when he dies, as the
//   `rtcw-play` lab does; `waits_until` then makes him take his time, so that he does not do the
//   same again.
//
// ge:summary Return to Castle Wolfenstein's tester: a bot that plays a campaign level through
// ge:keywords rtcw tester playthrough campaign-bot player-bot plan step play-through
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooterbots/way_feet.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_way.hpp"

namespace shooters_edge::server {

enum class RtcwTesterGoal : uint8_t {
  kTrigger,
  kPlace,
  kUse,
  kBoard,
  kRide,
  kBreak,
  kKill,
  kSnipe,
  kQuiet,
  kLoud,
  kInHaste,
  kHunt,
  kDrop
};

struct RtcwTesterStep {
  RtcwTesterGoal goal = RtcwTesterGoal::kPlace;
  // The trigger's target, a door's name, a switch's or breakable's name or target, a character's
  // name, the script of the lift he boards; a place's is for people.
  std::string_view name;
  // The place; which of two triggers; where to stand to break a thing or to lie in wait, or to use
  // one when anywhere beside it will not do; what he drops down, from beside it, for a trigger with
  // no way to it but the fall (`kDrop`).
  sh::Vec3f at;
  int32_t objective =
      0;  // kHunt: its number; he hunts the enemy till the level's script calls it met
  int32_t stays_ms = 0;  // kPlace: how long he keeps to it
};

// A place that hurts, and the level ms it last did.
struct RtcwTesterHurts {
  int32_t entity = -1, at = 0;
};

// The way through the campaign's level `map`; empty when none is written down.
std::span<const RtcwTesterStep> rtcw_tester_plan(std::string_view map);

// A thing he gave up on, the level ms he did, and where he stood; `tried` when he was long about
// it, not when it was only too far off.
struct RtcwTesterGivenUp {
  int32_t entity = -1, at = 0;
  sh::Vec3f from;
  bool tried = true;
  int32_t lasts = 30'000;  // ms he thinks no more of it
};

struct RtcwTester {
  std::span<const RtcwTesterStep> plan;
  size_t step = 0;          // the plan's length once it is through
  size_t goes_back_to = 0;  // the step he left to take a ride again, 0 none
  RtcwWays ways;
  sb::Way way;               // the way he is on; no steps: none
  sb::WayFeet feet;          // and how far along it he is
  sh::Vec3f way_lo, way_hi;  // where it leads
  // The thing lying about that he goes for, and those he gave up on.
  int32_t wants = -1, wanted = -1, wants_for = 0;  // the last he wanted, and for how long
  std::vector<RtcwTesterGivenUp> given_up;
  int32_t ask_again_at = 0, feel_again_at = 0;
  int32_t ended_at = -1;  // level ms he came to its end, and what he came for was not done; -1 not
  sh::Vec3f view;         // degrees
  sh::Vec3f stood;
  int32_t stood_since = 0;                // level ms he has been about `stood`
  int32_t quiet_since = 0;                // level ms he last saw an enemy
  int32_t step_since = 0;                 // level ms the step was begun, or last got on with
  int32_t prey_health = 0;                // of the one the step is after (0: not looked at yet)
  int32_t there_since = -1;               // at the place he is to stay at
  int32_t awake = -1;                     // the trigger he is after, when it could go off just now
  int32_t enemy = -1;                     // whom he fights: a client slot
  int32_t enemy_left = 0;                 // his health
  int32_t fought = -1, seen_at = 0;       // whom he fought last, and the level ms he last saw him
  int32_t hurt_him_at = 0;                // level ms he was last hurt, or first seen
  int32_t vain_since = 0;                 // level ms his fighting last did or cost anything
  int32_t spares = -1, spares_until = 0;  // whom his fire does nothing to, let be till then
  int32_t health = 0;                     // his own, a think ago
  int32_t hit_at = 0;                     // level ms he last lost some of it
  int32_t breathed_at = 0;                // level ms his head was last out of the water
  int32_t opened = -1;                    // the door he had opened, till it stands open
  // Out of the enemies' sight: where, until when, and when he may hide again.
  sh::Vec3f hide_at;
  int32_t hide_until = 0, hide_again_at = 0;
  // No way on: the charge he goes to set off, from where, and until when.
  int32_t charge = -1, charge_until = 0;
  int32_t dud = -1,
          dud_until = 0;  // the one his fire did not bring down, and till when he lets it be
  sh::Vec3f charge_at, charge_from;
  int32_t barred = -1;           // the entity in his way
  int32_t barred_since = 0;      // level ms; a shut door that long has its switch elsewhere
  int32_t barred_at = 0;         // level ms a shut door last did
  float side = -90;              // which way he steps to get loose, degrees from his view
  int32_t shots = 0;             // commands with the trigger down
  int32_t used = -1;             // the thing his last press of the use key met
  int32_t goal_pressed_ms = -1;  // when he last pressed the switch his step is to use
  int32_t hunted = -1;           // whom he hunts: a client slot
  int32_t quarry = -1, quarry_since = 0;  // the last he set out after, and since when
  int32_t tries = -1;                     // the switch he tries, the step being shut off
  int32_t tried_at = 0;                   // level ms he last pressed one
  int32_t tries_since = 0;                // level ms he came up to the one he tries
  int32_t led_at = 0;                     // level ms a way last led on
  int32_t hunts_until = 0;                // level ms: the step is shut off, and he hunts meanwhile
  bool no_way = false;                    // that is so for want of a way, not of a shut door
  std::vector<RtcwTesterHurts> hurts;     // the places that hurt now and then
  int32_t held_since = -1;                // level ms he has stood before one till it stops; -1 not
  int32_t waits_until = 0;                // level ms he stands still till, by whoever runs him
  int32_t cut_again = 0;                  // when he next asks for a scene to end
  int32_t watched_since = 0;              // level ms he last watched none
  // How long the scene of a camera's name runs, in ms; 0 when there is none of that name.
  std::function<int32_t(std::string_view)> scene_ms;
  int32_t scene_ends_at = 0;  // level ms its camera is at its end
  int32_t lost = 0;           // times he found no way, and those in a row now
  int32_t lost_running = 0;
  std::vector<int32_t> step_ms;  // level ms each step was done at
  std::string fault;
  ge::core::Rng dice = ge::core::make_rng(1);
  // The small ones together, so they leave no gaps.
  bool hides = false;        // he is out of the enemies' sight, or on his way there
  bool shot_charge = false;  // he has fired at `charge`
  bool pressed = false;      // the use key was down in his last command
  bool checked = false;      // the plan's names were looked up
  RtcwTesterManner manner = RtcwTesterManner::kLoud;  // how he goes about it, by the plan
};

// What the server sent the player since last asked (`r.out`, emptied), answered as his client does:
// a scene's start and stop are owned to, and a scene he watches is cut short.
void rtcw_tester_hears(RtcwGameRules& r, RtcwTester& t, int32_t slot);
// The command of the player in `slot` for the level's time now.
gc::RtcwCommand rtcw_tester_think(RtcwGameRules& r, RtcwTester& t, int32_t slot);

}  // namespace shooters_edge::server
