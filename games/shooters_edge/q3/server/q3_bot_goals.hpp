// QUAKE III ARENA'S BOT GOALS: the items a bot can go for, where they lie on the level, and how a
// bot picks the next one by what it wants (its item weights), how far it is and what it has just
// taken, as the original bots do.
//
// - **The item kinds** are data, never a table in the code: the item list (`items.c` by default,
//   or any list a game hands over, so a remix hands its own items) names each kind's classname,
//   name, model number, inventory slot, respawn time and box. A level item is tied to an entity by
//   its model number.
// - **Level items** come from the map's entities whose classname is a kind's: dropped to the floor
//   (a suspended item off the ground is reached from the jump pad that throws a body through it,
//   or not at all), their goal area the best area under them. `notfree`, `notteam`, `notsingle`
//   and `notbot` keep one out of a game type or from bots; `item_botroam` is a roaming goal with a
//   weight of its own. Each frame, items the game hands over are tied to their level items, and an
//   item of a known kind lying elsewhere is a dropped item, kept for 30 seconds (never one dropped
//   on a jump pad).
// - **Places and camp spots**: `target_location` (a name) and `info_camp` (range, weight, wait,
//   random) in the map, for goals by name and camping.
// - **A goal state** per bot: a stack of up to 7 goals, and up to 256 goals to avoid until a time.
// - **Choosing**: every level item open to the game type and tied to an entity (or a roaming goal)
//   is weighed undecided by the bot's weights for what it holds (a dropped item gets the dropped
//   weight more, a roaming goal its own weight times), divided by its travel time in hundredths;
//   an item still avoided past the time to get there is passed over; the best is pushed and
//   avoided for its respawn time (10 at least, 30 when it has none; 10 for a dropped item). A goal
//   near the bot is chosen the same way within a time limit and only when the way back to the long
//   term goal is no longer than the bot's own.
//
// ge:summary Quake III Arena's bot goals: item kinds as data, level items, goal stacks, choosing
// ge:keywords q3 bot-goals level-items item-config items-c goal-stack avoid-goals camp-spots
// ge:keywords target-location info-camp long-term-goal nearby-goal dropped-items item-botroam
// ge:keywords q3_bot_choose_goal q3_bot_items_for_level remix-items
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "shooters_edge/q3/server/q3_bot_move.hpp"
#include "shooters_edge/q3/server/q3_bot_weights.hpp"
#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace shooters_edge::server {

// A goal's flags (bits).
namespace q3gfl {
inline constexpr int32_t kItem = 1, kRoam = 2, kDropped = 4;
// A brain's own: the water's surface, when it went for air (the library sets none of its own).
inline constexpr int32_t kAir = 128;
}  // namespace q3gfl
// A level item's flags (bits).
namespace q3ifl {
inline constexpr int32_t kNotFree = 1, kNotTeam = 2, kNotSingle = 4, kNotBot = 8, kRoam = 16;
}  // namespace q3ifl

// The game types the level items' flags look at: below `kQ3BotTeamGames` a free-for-all kind.
inline constexpr int32_t kQ3BotSingleGame = 2, kQ3BotTeamGames = 3;

struct Q3BotItemKind {
  std::string classname, name, model;
  int32_t model_index = 0, type = 0, slot = 0;  // slot: in the bot's inventory
  float respawn = 0;
  sh::Vec3f mins, maxs;
};

struct Q3BotLevelItem {
  int32_t number = 0, kind = 0, flags = 0;
  float roam = 0;  // an item_botroam's weight
  sh::Vec3f origin;
  int32_t goal_area = 0;
  sh::Vec3f goal_origin;
  int32_t entity = 0;
  float timeout = 0;  // a dropped item's: gone after it
};

struct Q3BotSpot {
  sh::Vec3f origin;
  int32_t area = 0;
  std::string name;
  float range = 0, weight = 0, wait = 0, random = 0;  // camp spots'
};

struct Q3BotItems {
  std::vector<Q3BotItemKind> kinds;
  std::vector<Q3BotLevelItem> level;     // the newest first
  std::vector<Q3BotSpot> places, camps;  // the last in the map first
  int32_t from_map = 0;                  // level items numbered from the map
  int32_t game_type = 0;
  int32_t most_level = 256;  // level items at once
  int32_t item_entity = 2;   // the entity kind of an item the game hands over
  float dropped_weight = 1000;
  std::vector<std::string> notes;  // what reading and placing said
};

// The item kinds of `file` (at most `most`), read through `open`; false with a note on a fault.
bool q3_bot_read_item_kinds(const Q3ScriptOpen& open, const std::string& file,
                            std::vector<Q3BotItemKind>& out, std::vector<std::string>& notes,
                            int32_t most = 256);

// The level's items, places and camp spots from the map's entities (the kinds already set).
void q3_bot_items_for_level(Q3BotItems& items, const Q3BotLib& lib,
                            std::span<const ge::brush::Entity> map);
// Ties the items the game handed over this frame to level items; times out dropped items.
void q3_bot_update_items(Q3BotItems& items, const Q3BotLib& lib);
// The name of level item `number`, "" when there is none.
std::string q3_bot_goal_name(const Q3BotItems& items, int32_t number);

// The next level item after `after` (-1: the first) named `name` (case ignored) open to the game
// type: its number, -1 when none.
int32_t q3_bot_level_item_goal(const Q3BotItems& items, int32_t after, std::string_view name,
                               Q3BotGoal& goal);
bool q3_bot_place_goal(const Q3BotItems& items, std::string_view name, Q3BotGoal& goal);
// Camp spot `n` (0 the first): n + 1, 0 past the last.
int32_t q3_bot_camp_goal(const Q3BotItems& items, int32_t n, Q3BotGoal& goal);

inline constexpr size_t kQ3BotGoalStack = 8, kQ3BotAvoidGoals = 256;

struct Q3BotGoalState {
  int32_t client = 0;
  std::shared_ptr<Q3BotWeights> weights;
  std::vector<int32_t> weight_of_kind;  // per item kind, -1: none
  int32_t last_area = 0;                // the last area with ways the bot was in
  std::vector<Q3BotGoal> stack;         // at most kQ3BotGoalStack - 1
  std::array<int32_t, kQ3BotAvoidGoals> avoid{};
  std::array<float, kQ3BotAvoidGoals> avoid_until{};
};

// The bot's item weights read from `file` and tied to the item kinds; false when they can't be.
bool q3_bot_goal_weights(Q3BotGoalState& gs, Q3BotWeightBook& book, const Q3BotItems& items,
                         const std::string& file);
void q3_bot_reset_goals(Q3BotGoalState& gs);
void q3_bot_push_goal(Q3BotGoalState& gs, const Q3BotGoal& goal, std::vector<std::string>& notes);
void q3_bot_pop_goal(Q3BotGoalState& gs);
bool q3_bot_top_goal(const Q3BotGoalState& gs, Q3BotGoal& goal);
bool q3_bot_second_goal(const Q3BotGoalState& gs, Q3BotGoal& goal);

// Goal `number` avoided for `seconds` from `now`; negative seconds: its respawn time.
void q3_bot_avoid_goal(Q3BotGoalState& gs, const Q3BotItems& items, int32_t number, float seconds,
                       float now);
// Seconds goal `number` is still avoided, 0 when it is not.
float q3_bot_avoid_goal_time(const Q3BotGoalState& gs, int32_t number, float now);
void q3_bot_forget_avoid_goal(Q3BotGoalState& gs, int32_t number, float now);
void q3_bot_reset_avoid_goals(Q3BotGoalState& gs);

// Pushes the item the bot wants most for `inventory` from `origin` over the ways `allowed` lets
// it take: false when there is none.
bool q3_bot_choose_long_goal(Q3BotGoalState& gs, const Q3BotItems& items, Q3BotLib& lib,
                             sh::Vec3f origin, std::span<const int32_t> inventory, int32_t allowed);
// The same for an item within `max_time` (hundredths) that keeps the way to `long_goal`.
bool q3_bot_choose_near_goal(Q3BotGoalState& gs, const Q3BotItems& items, Q3BotLib& lib,
                             sh::Vec3f origin, std::span<const int32_t> inventory, int32_t allowed,
                             const Q3BotGoal* long_goal, float max_time);

// Whether a standing body at `origin` touches `goal`'s box.
bool q3_bot_touching_goal(sh::Vec3f origin, const Q3BotGoal& goal);
// Whether an item goal's middle is in sight of `eye` but its entity has not been handed over for
// half a second (taken).
bool q3_bot_goal_seen_gone(const Q3BotLib& lib, int32_t viewer, sh::Vec3f eye,
                           const Q3BotGoal& goal);

}  // namespace shooters_edge::server
