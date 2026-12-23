// MOVABLE WALLS ON A BOT MAP (aas.hpp): a door only a far button opens, a barrier blown
// up, a gate that falls. A bot map is one picture of the level, so such a wall is built as ground
// (a bot could cross there with the wall gone) and that ground is shut to routing for as long as
// the wall stands in it.
//
// - **At the build**, a game names the brush entities that may go (`BotWallRule`, handed in by
//   `BotSettings::walls`): their volumes become marks of the bot map, the mover's bit and the
//   model's number, never walls. A door is one without being named. The rule's `id` is part of the
//   kept file's key, so a rule that changes its answer changes its `id`.
// - **In the match**, `bot_walls_add` finds the ground each wall fills where it rests, and
//   `bot_walls_see` is told each frame where the wall is: in its place the ground is shut, gone or
//   far enough out of the way it opens. Two walls in one doorway each hold it: it opens when the
//   last one leaves. The shut areas are said again every frame, so a bot that opened one for a
//   route of its own opens it for that moment only.
// - **A wall moved only part of the way** leaves a gap when a body fits between where its edge was
//   and where it is (`bot_wall_gap`): beside it, or under or over it, standing or crouched.
// - **A second set of routes** (`BotWalls::through`), in which every wall is open, answers how far
//   it would be with the wall gone, and `bot_wall_on_way` which wall is met first: what a bot
//   weighs before it goes to open one.
// - **False ground** (`bot_shut_false_ground`): an area whose ways arrive and leave further apart
//   than the area is long was joined up wrongly by whatever built the map; routes over it promise
//   what no body can walk, so it is shut for the match.
//
// ge:summary Movable walls on a bot map: their ground marked, shut while they stand, gaps
// ge:keywords bot-map bot-walls walls-that-go breakable-wall shut-area open-area door-gap
// ge:keywords false-ground through-routes wall-on-way ground-under aas_open_area target-opened-door
// ge:skill gen3 bots
// ge:test tests/gen3_bot_walls_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "gen3/aas.hpp"
#include "gen3/aas_route.hpp"

namespace ge::brush {
struct Entity;
struct Map;
}  // namespace ge::brush

namespace ge::gen3 {

// A game's rule for the build: whether the brush entity `e` of `map` may be gone in a match.
struct BotWallRule {
  std::string_view id;
  bool (*goes)(const ge::brush::Map& map, const ge::brush::Entity& e) = nullptr;
};

// Where a wall is at a moment: `stands` false when it is gone or lets bodies through.
struct BotWallNow {
  bool stands = false;
  sh::Vec3f mins, maxs;  // its box in the world
};

struct BotWall {
  int32_t entity = 0;          // the game's own number for it
  sh::Vec3f mins, maxs;        // its box where it rests in the way
  std::vector<int32_t> areas;  // the ground it fills there
  uint32_t opened = 0;         // how often it got out of the way
  bool shut = false;           // that ground is held shut by this wall
};

struct BotWalls {
  std::vector<BotWall> all;
  std::vector<int32_t> held;          // per area: how many reasons hold it shut
  std::vector<int32_t> false_ground;  // the areas shut for the whole match
  AasRoutes through;                  // the routes with every wall open
  uint32_t shuts = 0, opens = 0;      // how often a wall shut its ground, and opened it
};

// No walls yet over the bot map `routes` run on (which must outlive the answer).
BotWalls bot_walls(const Aas& aas);

// Holds `area` shut for `more` reasons (below 0: lets go of so many); it opens when none is left. A
// wall in its place, ground found filled (bot_ground.hpp) and false ground each hold it so.
void bot_hold_area(BotWalls& walls, AasRoutes& routes, int32_t area, int32_t more);
// Says again what is held shut: a bot's own route may have opened an area for a moment.
void bot_held_again(const BotWalls& walls, AasRoutes& routes);

// Adds the wall `entity` that rests in the box `mins`..`maxs`, `model` its inline model's number
// (0: none). Its ground is the areas marked with that model, and those wholly in its place whatever
// their mark (another wall this match leaves out may have given them its own); on a bot map without
// the mark (one built elsewhere), the areas that lie inside the wall, a little over allowed. The
// wall's index, or -1 when it fills no ground a bot walks on.
int32_t bot_walls_add(BotWalls& walls, const Aas& aas, int32_t entity, int32_t model,
                      sh::Vec3f mins, sh::Vec3f maxs);

// Tells where wall `index` is this frame: its ground is shut or opened in `routes`. True when
// that changed.
bool bot_walls_see(BotWalls& walls, const Aas& aas, AasRoutes& routes, size_t index,
                   const BotWallNow& now);

// Opens every wall's ground (the match over, or the walls no longer watched).
void bot_walls_drop(BotWalls& walls, AasRoutes& routes);

// The gap a wall leaves that rests in `rest` and is at `now`: where a body's origin passes
// (`mins`..`maxs`, on the wall's floor) and how it goes there (standing when it fits, else
// crouched). `presence` 0: none.
struct BotWallGap {
  int32_t presence = 0;
  sh::Vec3f mins, maxs;
};
BotWallGap bot_wall_gap(const Aas& aas, sh::Vec3f rest_mins, sh::Vec3f rest_maxs,
                        const BotWallNow& now);

// The first wall still shut on the way from `area` (from `origin` in it) to `goal` with every
// wall open, and the whole way's time in hundredths of a second (0: no such way): the wall's
// index, or -1 when none stands on it.
int32_t bot_wall_on_way(BotWalls& walls, const Aas& aas, int32_t area, sh::Vec3f origin,
                        int32_t goal, int32_t allowed, int32_t& time);

// The area a bot can walk out of under `point`, looking `drop` down from just above it, and where
// it is met; 0: none. `lowest` takes the last one met instead of the first.
int32_t bot_ground_under(const Aas& aas, sh::Vec3f point, float drop, sh::Vec3f* at = nullptr,
                         bool lowest = false);

// The box round every place ways arrive at an area and leave it from (no way: mins over maxs).
struct BotAreaSpread {
  sh::Vec3f mins, maxs;
};
std::vector<BotAreaSpread> bot_area_spread(const Aas& aas);
constexpr float kBotEndless = 16384;  // an area this long from corner to corner has no end

// The areas joined up wrongly: the places ways arrive at and leave from spread over more than the
// area's own size and `slack` along x, y or z. An area without an end has no size to go by: it is
// one when its ways spread over `endless` units from corner to corner. `slack` below 0 looks at
// those alone. (Honest ways may start a jump beside their area: over 36 shipped bot maps a slack of
// 32 names 168 areas, 128 none.)
struct BotFalseRule {
  float slack = 128;
  float endless = 1000;
};
std::vector<int32_t> bot_false_ground(const Aas& aas, const BotFalseRule& rule);
// Shuts them in both sets of routes for the match; how many.
int32_t bot_shut_false_ground(BotWalls& walls, const Aas& aas, AasRoutes& routes,
                              const BotFalseRule& rule);

}  // namespace ge::gen3
