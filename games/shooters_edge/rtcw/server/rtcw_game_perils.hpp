// WHAT ELSE HARMS A BODY in Return to Castle Wolfenstein's single player, beside rounds and blasts:
//
// - **Fire.** A client works out what its flames, its lightning, a spirit or a falling stone meet
//   and says so (`rtcw_peril_told`, the words `cld <whom> <by whom> <what>`); the harm is the
//   server's. A flame does no harm of its own: it sets the player alight at once, the dead too,
//   and a character once enough of them came together. A burning character loses 2 a frame until
//   it falls, the player a point now and then for a second; a flame-proof character never burns.
// - **Lightning** passes the armoured giants and the lopers by.
// - **Falls**: 10, 15, 25 or 50 by the height and then death, each but the last taking the legs
//   away for a moment, unless the ground is slick (`rtcw_peril_moved`, after each move).
// - **Water** over the head for 12 seconds, then harm every second, 4 and rising to 15, which no
//   armour keeps out. **Lava**, by how deep it is stood in.
//
// The rules' frame runs `rtcw_perils_frame` once everyone has moved.
//
// ge:summary Return to Castle Wolfenstein's fire, lightning, falls, drowning and lava on a body
// ge:keywords rtcw burning on-fire flamethrower tesla lightning cld spirit debris fall-damage
// ge:keywords drowning air lava perils
// ge:skill shooter
// ge:test tests/rtcw_game_perils_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "shooters_edge/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What a client says met a body.
enum class RtcwPerilTold : uint8_t { kDebris = 1, kSpirit, kBossLightning, kTesla, kFlame };

// A body's own, by client slot.
struct RtcwPeril {
  int32_t depth = 0, liquid = 0;  // how deep the last move left it (0 to 3), and in what
  int32_t air_until = 0;          // level ms
  int32_t choke = 0;              // what its last second without air took
  int32_t heat = 0, heat_at = 0;  // the flames that met it, cooling; level ms they last did
  int32_t burner = gc::kRtcwEntityWorld;
};

// A body come into the level: whole, and with all its air.
void rtcw_peril_clear(RtcwGameRules& r, int32_t slot);
// The body in `slot` moved, and stands `depth` deep in `liquid`; its events after `events_before`
// say how it fell.
void rtcw_peril_moved(RtcwGameRules& r, int32_t slot, int32_t depth, int32_t liquid,
                      int32_t events_before);
// A client's `cld` words, the first of them that; false when they say nothing.
bool rtcw_peril_told(RtcwGameRules& r, const std::vector<std::string_view>& words);
void rtcw_perils_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
