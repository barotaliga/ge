// THE MODELS THAT DRESS A LEVEL in Return to Castle Wolfenstein's campaign, no part of its brushes:
//
// - **Decorations** (`props_decoration`): a model that stands, moves by its frames, hums, breaks,
//   or several of these, by its flags. Named, one unseen is seen, one that moves when broken moves,
//   and any other is hidden. One with health is solid in a box of its own and breaks: it uses what
//   it names, goes to pieces, and is gone or plays its frames out.
// - **Suits of armour** (`props_statue`): touched or shot they topple forward over two seconds, and
//   what is in the way as they come down is hurt and driven back; furniture there breaks.
// - **Placed models** (`misc_gamemodel`): trees and bushes at a size of their own, some with a
// trunk
//   in the way.
// - **Pipes and casks** (`func_leaky`): a round that meets one leaves a hole it leaks from, so many
//   holes and no more.
// - **A spot a character's effects come from** (`ai_effect`): told to the clients once the
// character
//   of its name is in the level.
// - **Markers** (`ai_marker`): where scripts send characters; each is set on the floor under it.
//
// No campaign level gives one a light of its own, so that key is not read.
//
// ge:summary Return to Castle Wolfenstein's decorations, toppling statues, placed models and leaks
// ge:keywords rtcw props_decoration props_statue misc_gamemodel func_leaky ai_effect decoration
// ge:keywords ai_marker statue armour topple tree leak steam oil wine emitter radio
// ge:skill shooter
// ge:test tests/rtcw_game_dressing_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_furniture.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpEntity;

// Single player's types of a placed model and of a character's effect spot, and the event of a
// leak.
inline constexpr int32_t kRtcwTypePlacedModel = 19, kRtcwTypeCastEffect = 34;
inline constexpr int32_t kRtcwSpEventLeak = 116;

// A decoration or a statue.
struct RtcwDressing {
  int32_t entity = 0;
  int32_t flags = 0;  // the map's own, the first turned as it is shown and hidden
  int32_t health = 0;
  int32_t shards = 0;                     // how many pieces it goes to
  int32_t last_frame = 0, loop_from = 0;  // it moves up to the first, and on from the second
  int32_t due_ms = -1;                    // level ms of its next frame (-1: it is still)
  int32_t strikes_ms = -1;                // a statue's: level ms from which it hurts, -1 upright
  int32_t steps = 0;                      // a falling one's, since it last struck
  int32_t damage = 0;                     // what it does to a body under it
  RtcwStuff stuff = RtcwStuff::kWood;
  bool statue = false;
  bool frail = false;  // a blow can still do something to it
  bool gone = false;
};

struct RtcwLeak {
  int32_t entity = 0;
  int32_t stuff = 0;  // what runs out: 1 oil, 3 steam, 4 wine, 5 smoke, 6 sparks
  int32_t force = 0, lasts_ms = 0;
  int32_t left = 0;  // how many more holes it takes
};

struct RtcwDressings {
  std::vector<RtcwDressing> all;
  std::vector<RtcwLeak> leaks;
  std::vector<int32_t> spots;  // effect spots whose character is not in yet
  int32_t broken = 0;
};

// Entity `e.number` set up from its spawn; false when it is none of these.
bool rtcw_dressing_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// Whether a blow can do something to `entity`.
bool rtcw_dressing_frail(const RtcwGameRules& r, int32_t entity);
// `damage` dealt to `entity` by `by` (whoever or whatever struck it); true when it is one of those.
bool rtcw_dressing_harm(RtcwGameRules& r, int32_t entity, int32_t by, int32_t damage);
// `body` touched `entity`.
void rtcw_dressing_touch(RtcwGameRules& r, int32_t entity, int32_t body);
// Used by name; false when it is none of these.
bool rtcw_dressing_use(RtcwGameRules& r, int32_t entity);
// A round ended at `met`: what it met may leak from there.
void rtcw_dressing_shot(RtcwGameRules& r, const RtcwTrace& met);
// Each frame: what moves goes on, and what falls strikes.
void rtcw_dressings_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
