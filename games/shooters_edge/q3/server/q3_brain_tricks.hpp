// QUAKE III ARENA'S OWN BOTS, TAUGHT MORE THAN THEY SHIPPED WITH: three tricks out of the shared
// kits, each off until its setting asks for it, and with all three off a bot plays to the bit as
// it always did (no random number is drawn, no route asked for).
//
// - **`bot_walls`** (q3_brain_walls.cpp): the doors something else opens are watched
//   (gen3/bot_walls.hpp). While one is shut its ground is shut to every bot's routes, so none
//   walks up to it to find out; and a bot that chooses what to go for weighs opening it by the
//   best item behind it (shooterbots/goal_weigh.hpp). A trap floor stays the trap floors' own.
// - **`bot_grenades`** (q3_brain_grenades.cpp): a grenade is lobbed at the height that lands it by
//   the enemy, found by flying each (shooterbots/throw_pick.hpp) through the missiles' own flight;
//   one that would hurt the bot, a team mate or nobody is not thrown. An enemy just gone out of
//   sight is lobbed at where he was. Ground a grenade is about to burst on is left, and not
//   walked onto (shooterbots/hot_ground.hpp).
// - **`bot_unstick`** (q3_brain_unstick.cpp): a bot on its way to an item is watched
//   (shooterbots/held_up.hpp): held up or going in rounds it tries its feet, then another way,
//   then another item, and one it never gets to is left alone for a while.
//
// ge:summary Quake III Arena's bots' tricks: doors weighed, grenades flown first, getting unstuck
// ge:keywords q3 bot-brain bot_walls bot_grenades bot_unstick shut-doors lob-grenade hot-ground
// ge:keywords held-up opener-worth
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/bot_walls.hpp"
#include "shooterbots/goal_weigh.hpp"
#include "shooterbots/held_up.hpp"
#include "shooterbots/hot_ground.hpp"
#include "shooterbots/throw_pick.hpp"
#include "shooters_edge/q3/server/q3_bot_move.hpp"

namespace shooters_edge::server {

struct Q3Brains;
struct Q3Mind;

// The settings, as of this frame.
struct Q3Tricks {
  bool walls = false, grenades = false, unstick = false;
};

// What all the bots of a match share of them.
struct Q3SharedTricks {
  Q3Tricks on;
  uint32_t walls_map = 0;  // the map start the walls were found at (0: not yet)
  ge::gen3::BotWalls walls;
  float hot_at = -1;  // the library's time `hot` was read at
  std::vector<ge::shooterbots::HotSpot> hot;
  std::vector<int32_t> hot_owner;  // beside `hot`: whose each is
  // For tests and reports: openers set off for by what lay behind, grenades lobbed and refused,
  // times a bot left or stopped short of hot ground, and tried its feet, another way, another item.
  uint32_t opened_for = 0, lobbed = 0, held_fire = 0, left_ground = 0, waited = 0;
  uint32_t feet = 0, other_ways = 0, other_goals = 0;
};

// What one bot keeps of them.
struct Q3MindTricks {
  ge::shooterbots::GoalWeigher goals{
      {.settle = 0, .hold = 0}};  // as the library weighs: want over way
  int32_t opening = -1;           // the wall it set off to open last, by its number
  uint32_t opened = 0;            // how often that had opened by then
  float open_by = 0;              // when it should have opened again
  ge::shooterbots::HeldUp held;
  ge::shooterbots::ThrowPick lob;
  float lob_at = 0;  // when the next is looked for
  ge::shooterbots::HeldDo last = ge::shooterbots::HeldDo::go;
};

// The settings read.
Q3Tricks q3_brain_tricks(const ge::console::Cvars& settings);

// The walls looked at once a library frame (a map's found first; dropped when the setting went).
void q3_brain_watch_walls(Q3Brains& br);
void q3_brain_drop_walls(Q3Brains& br);
// Its next item, or the door to open for one, pushed as its goal: true with a goal. It may have
// turned to opening (`Q3Mood::opening`).
bool q3_brain_weigh_items(Q3Brains& br, Q3Mind& m);

// Whether the weapon in hand is lobbed by these rules now.
bool q3_brain_lobs(const Q3Brains& br, const Q3Mind& m);
// Turns on the best lob at the enemy (where he is, or was last seen).
void q3_brain_lob_aim(Q3Brains& br, Q3Mind& m, bool in_sight, float accuracy);
// Whether the lob is good and the view is on it.
bool q3_brain_lob_ready(Q3Brains& br, const Q3Mind& m);
// Last in a thought: off the ground a grenade is about to burst on.
void q3_brain_keep_off(Q3Brains& br, Q3Mind& m);

// After a walk toward `goal`: whether it gets on, and what it does when it does not. `near`: the
// goal is a near item's.
void q3_brain_watch_way(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal, const Q3BotMoveResult& r,
                        bool near);

}  // namespace shooters_edge::server
