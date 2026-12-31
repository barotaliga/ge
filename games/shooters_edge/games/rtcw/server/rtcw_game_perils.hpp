// WHAT ELSE HARMS A BODY in Return to Castle Wolfenstein's single player, beside rounds and blasts:
//
// - **Fire.** What the flames and the tesla's bolts meet is worked out in rtcw_game_fires.hpp; what
//   a spirit or a falling stone meets a client says (`rtcw_peril_told`, the words
//   `cld <whom> <by whom> <what>`). `rtcw_peril_met` is the harm. A flame does no harm of its own:
//   it sets the player alight at once, the dead too, and a character once enough of them came
//   together. A burning character loses 2 a frame until it falls, the player a point now and then
//   for a second; a flame-proof character never burns.
// - **Lightning** passes the armoured giants and the lopers by.
// - **Falls**: 10, 15, 25 or 50 by the height and then death, each but the last taking the legs
//   away for a moment, unless the ground is slick (`rtcw_peril_moved`, after each move).
// - **Water** over the head for 12 seconds, then harm every second, 4 and rising to 15, which no
//   armour keeps out. **Lava**, by how deep it is stood in.
//
// - **Crushed** (`rtcw_crushed`): a door that meets a body on its way takes a little from it, a
//   swinging one all from the dead; a scripted mover stops for no one and kills; what swings to
//   and fro kills too. An item or a grenade in the way is gone.
//
// The rules' frame runs `rtcw_perils_frame` once everyone has moved.
//
// ge:summary Return to Castle Wolfenstein's fire, lightning, falls, drowning and lava on a body
// ge:keywords rtcw burning on-fire flamethrower tesla lightning cld spirit debris fall-damage
// ge:keywords crushed crusher door-damage drowning air lava perils
// ge:skill shooter
// ge:test tests/rtcw_game_perils_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What met a body.
enum class RtcwPerilTold : uint8_t { kDebris = 1, kSpirit, kBossLightning, kTesla, kFlame };

inline constexpr int32_t kRtcwTeslaTakes = 8;  // a strike of the player's tesla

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
// `what` of `by`'s met the body in `slot` (single player).
void rtcw_peril_met(RtcwGameRules& r, int32_t slot, int32_t by, RtcwPerilTold what);
// A client's `cld` words, the first of them that; false when they say nothing.
bool rtcw_peril_told(RtcwGameRules& r, const std::vector<std::string_view>& words);
void rtcw_perils_frame(RtcwGameRules& r);

// The part `by` came upon `entity` and could not push it on.
struct RtcwCrush {
  int32_t entity = 0, by = 0;
};
inline constexpr int32_t kRtcwCrushed = 99999;  // what kills whatever it meets
void rtcw_crushed(RtcwGameRules& r, const RtcwCrush& c);

}  // namespace shooters_edge::server
