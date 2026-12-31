// THE FLAMETHROWER'S FIRE IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein. The server flies
// a coarser fire of its own by the shared law (genres/shooter/flame_stream.hpp); what players see
// of it is each client's own (client/rtcw_flames.hpp).
//
// - Every other shot sends off a **gout**: it leaves fast, is slowed to a crawl within half a
//   second, swells to a hundred units and is gone after two seconds. It slides off walls, water and
//   bodies, and flies on into the sky.
// - Ten times a second a gout burns what it can see within its size: a body five points, once a
//   frame however many gouts meet, anything else two. Its shooter burns only deep inside it.
// - A body so met is **alight** for two seconds and loses five more every 0.4 s. Those are the
//   shooter's work while the gout that lit it still flies, and nobody's afterwards.
// - Who runs along firing at their own feet burns too. Water over the head puts a body out, and a
//   body just given does not catch fire.
//
// ge:summary Return to Castle Wolfenstein's multiplayer flamethrower: gouts flown, bodies alight
// ge:keywords rtcw match flamethrower flame gout burning on-fire afterburn self-burn
// ge:keywords rtcw_match_flames_fire rtcw_match_flames_frame rtcw_match_burn
// ge:skill shooter
// ge:test tests/rtcw_match_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/flame_stream.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What a gout's touch takes; and what the fire on a body does, each so often.
inline constexpr int32_t kRtcwGoutTakes = 5, kRtcwAlightTakes = 5, kRtcwAlightEveryMs = 399;

struct RtcwGout {
  int32_t number = 0;  // its own, from 1
  int32_t shooter = 0;
  sh::Flame flame;
  float size = 1;        // it burns this far round it
  int32_t burns_ms = 0;  // level time
};

// A player's own, by client slot.
struct RtcwAlight {
  bool rests = false;    // the next shot sends off no gout
  int32_t hurt_ms = -1;  // level time a gout last took health
  int32_t ate_ms = 0;    // and the fire on the body did
  int32_t lit_by = 0;    // the gout; 0: none that has a shooter
};

struct RtcwMatchFlames {
  std::vector<RtcwGout> gouts;
  std::array<RtcwAlight, kRtcwGameClients> alight{};
  int32_t sent = 0;
};

// One shot of the flamethrower in the hands of `slot`.
void rtcw_match_flames_fire(RtcwGameRules& r, int32_t slot);
// Every gout a frame on, and what it burns.
void rtcw_match_flames_frame(RtcwGameRules& r);
// The fire on the body in `slot` eats at it.
void rtcw_match_burn(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
