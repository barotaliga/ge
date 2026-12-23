// GROUND ASKED OF THE WORLD, for a game whose walls no table can name (bot_walls.hpp ties ground to
// the walls a game lists): scripts move them, two stand in one place, one comes in as another goes.
//
// - **Marked ground** (`bot_marked_ground`): every area the build marked as a mover's, with a probe
//   for each: the point a small body is put at in the game's own world. A look (`bot_ground_look`)
//   asks at all of them first, then holds shut the ones where the body would stand in something
//   and lets go of the ones that are clear, in the same count the walls hold theirs in. The game
//   says how often, and may skip a look while nothing moved.
// - **The way beside a wall** (`bot_way_beside`): for a bot held up at one, a pair of points before
//   and behind it, slid along the wall until a body passes between them. Not on the bot map: the
//   bot walks it by itself.
// - **Places** (`bot_place_under`, `bot_places_in`): ground a bot stands on under a point, sought
//   from more than one height, and round a thing with a box, one place an area.
//
// ge:summary Marked ground shut by a body put in it, the way beside a wall, places under a point
// ge:keywords bot-map marked-ground wall-look way-beside-wall door-gap place-under places-in-box
// ge:keywords ground-under goal-places body-test bot_ground_look bot_way_beside
// ge:skill gen3 bots
// ge:test tests/gen3_bot_ground_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "gen3/aas.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/bot_walls.hpp"

namespace ge::gen3 {

struct BotMarkedGround {
  std::vector<int32_t> areas;      // the marked ones a bot can walk out of
  std::vector<sh::Vec3f> probes;   // beside them: where each is asked at
  std::vector<uint8_t> filled;     // beside them: 1 while the last look found something there
  uint32_t fills = 0, clears = 0;  // how often a look found one filled, and clear again
};

// The marked ground of a bot map. An area without an end on some side has no middle to ask at: its
// probe is in the midst of its ways, `lift` higher.
BotMarkedGround bot_marked_ground(const Aas& aas, float lift = 4);

// Whether something of the world a body may not enter is in the box `mins`..`maxs`.
using BotStands = std::function<bool(sh::Vec3f mins, sh::Vec3f maxs)>;

// Asks at every probe with a body of `half` its size each way round it. What is filled is held
// shut in `walls` and `routes`, what is clear let go. How many changed.
int32_t bot_ground_look(BotMarkedGround& ground, BotWalls& walls, AasRoutes& routes, sh::Vec3f half,
                        const BotStands& stands);

// Whether a box `mins`..`maxs` goes from `from` to `to` in the game's world.
using BotPasses = std::function<bool(sh::Vec3f from, sh::Vec3f to, sh::Vec3f mins, sh::Vec3f maxs)>;

struct BotBesideAsk {
  sh::Vec3f at;                    // the bot's origin
  sh::Vec3f wall_mins, wall_maxs;  // where the wall is now
  sh::Vec3f mins{-18, -18, -6};    // the body that is to pass; its feet lifted over steps
  sh::Vec3f maxs{18, 18, 48};
  int32_t tries = 48;  // offsets along the wall: 0, one step each way, two steps each way, ...
  float step = 24;     // between two offsets
  float off = 40;      // from each face of the wall to its point
};
struct BotBeside {
  sh::Vec3f near, far;
  int32_t tried = 0;
};
std::optional<BotBeside> bot_way_beside(const BotBesideAsk& ask, const BotPasses& passes);

struct BotPlaceAsk {
  std::span<const float> starts = {};  // heights over the point, each tried in turn (empty: 0)
  float drop = 160;                    // looked down
  int32_t presence = kAasPresenceCrouch;
};
struct BotPlace {
  int32_t area = 0;  // 0: none
  sh::Vec3f at;
};
// The ground a body comes to rest on under `point` on the bot map alone.
BotPlace bot_place_under(const Aas& aas, sh::Vec3f point, const BotPlaceAsk& ask = {});

struct BotBoxAsk {
  BotPlaceAsk place;
  int32_t across = 5, high = 4;  // points tried along x and y, and z
  float below = 48;              // ground this far under the box is another floor
  float wider = 0;               // none found: once more with the sides this much further out
};
// The places in and under the box, each area's nearest to its middle, from the middle outwards.
std::vector<BotPlace> bot_places_in(const Aas& aas, sh::Vec3f mins, sh::Vec3f maxs,
                                    const BotBoxAsk& ask = {});

}  // namespace ge::gen3
