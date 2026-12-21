// WHERE A CHARACTER GOES IN A FIGHT: two searches over the bot map's ways, breadth first, by the
// route cache's area sight (aas_cache.hpp) and what the game says of a place: the nearest area to
// HIDE in from an enemy, and the nearest area to ATTACK one from round a place.
//
// - **Both** take a way only when `allowed` lets a bot use it and the area it leads into, never
//   into an area with a ladder, one shut to routing or the enemy's own.
// - **Hiding** (`bot_hiding_area`) keeps the best time to each area: the time so far, the run
//   across the area to the way and the way itself. With the enemy over 32 units away it passes
//   over a way that comes nearer to the enemy than the character is now and within 256 of it, or
//   that ends past the middle between them, and one that comes nearer the enemy than where it was
//   entered costs 10 hundredths of a second a unit. An area with someone in it costs 10 seconds.
//   A character the enemy does not see now never crosses an area the enemy's area sees. An area
//   hides when it has a sight row, the enemy's area does not see it and the game's `hidden` says
//   its floor point is out of sight; the soonest reached is the answer.
// - **Attacking** (`bot_attack_spot`) walks outward from `centre` through areas whose floor point
//   is within `range` of it and that the character reaches sooner than the best so far. An area
//   serves when it has a sight row, the enemy's area sees it and the game's `can_attack` agrees
//   from its floor point.
// - **Bounded**: each search counts what it looks at and stops widening at its limit; the best
//   found by then is the answer.
//
//   BotHideWork work;  // kept by the caller; work.capped = false at each frame's start
//   int32_t area = bot_hiding_area(lib, cache, {self, enemy, allowed, unseen, hidden, taken}, work,
//                                  floor);  // 0: none
//
// ge:summary Where a character hides from an enemy or attacks one from: searches over the bot map
// ge:keywords bot hide hiding-area cover attack-spot area-sight route-cache breadth-first
// ge:keywords bot_hiding_area bot_attack_spot combat
// ge:skill gen3 bots
// ge:test tests/gen3_bot_spots_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gen3/aas_cache.hpp"
#include "gen3/bot_move.hpp"

namespace ge::gen3 {

// What a game answers of an area and the point on its floor.
struct BotSpotAsk {
  bool (*ask)(void* user, int32_t area, sh::Vec3f floor) = nullptr;
  void* user = nullptr;
  bool operator()(int32_t area, sh::Vec3f floor, bool unasked) const {
    return ask == nullptr ? unasked : ask(user, area, floor);
  }
};

inline constexpr int32_t kHideMostWays = 3000, kAttackMostWays = 200;

struct BotHide {
  sh::Vec3f self, enemy;
  int32_t allowed = tfl::kDefault;  // the kinds of way and area (tfl bits)
  bool unseen = false;              // the enemy does not see the character now
  BotSpotAsk hidden = {};           // out of the enemy's sight there (none: always); asked once
  BotSpotAsk taken = {};            // someone else is in the area (none: never)
  int32_t most_ways = kHideMostWays;
};

// The hiding search's buffers, kept between calls.
struct BotHideWork {
  struct Area {
    int32_t kept = -1;    // the best time to it, hundredths of a second; -1 not reached
    int32_t time = 0;     // the time walked on with, its costs in it
    sh::Vec3f entry;      // where it was entered
    bool queued = false;  // waiting to be walked from
    int8_t hidden = -1;   // what `hidden` said; -1 not asked
  };
  std::vector<Area> areas;
  std::vector<int32_t> queue;
  // A search reached its limit: further ones answer none until the caller clears it (each frame).
  bool capped = false;
};

// The soonest reached area that hides the character, its floor point in `floor`; 0 when none.
int32_t bot_hiding_area(const BotLib& lib, const AasCache& cache, const BotHide& hide,
                        BotHideWork& work, sh::Vec3f& floor);

struct BotAttack {
  sh::Vec3f self, centre, enemy;
  float range = 0;  // from `centre`
  int32_t allowed = tfl::kDefault;
  BotSpotAsk can_attack = {};  // from there (none: always)
  int32_t most_ways = kAttackMostWays;
};

struct BotAttackWork {
  std::vector<uint8_t> walked;  // per area
  std::vector<int32_t> queue;
};

// The soonest reached area to attack from, its floor point in `floor`; 0 when none.
int32_t bot_attack_spot(BotLib& lib, const AasCache& cache, const BotAttack& attack,
                        BotAttackWork& work, sh::Vec3f& floor);

}  // namespace ge::gen3
