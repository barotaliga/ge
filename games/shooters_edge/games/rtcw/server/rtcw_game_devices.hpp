// THINGS A MAP SETS GOING in Return to Castle Wolfenstein's single player.
//
// - A **turning brush** (`func_rotating`) spins for good about its own middle, `speed` degrees a
//   second: from the start when it is marked so, else once it is used. One marked hidden is out of
//   the world until then.
// - A **rocket launcher in the wall** (`shooter_rocket`) sends a rocket, as strong as the player's,
//   at what it names (or the way it points), `random` degrees to either side, each time it is used.
// - A **part that hangs** (`rtcw_hang`): a level script puts a truck's wheels, a saw's blade or a
//   tank's gun on a named point of the thing that carries it.
// - An **emitter** (`misc_tagemitter`) and a plane's two **fire trails** (`misc_firetrails`) hang
// on
//   a named point of a scripted mover's model: the clients are told the pair in a text. A use turns
//   them on or off: the trails burn from the start, an emitter does not.
//
// ge:summary Return to Castle Wolfenstein's turning brushes, wall rockets, emitters, fire trails
// ge:keywords rtcw func_rotating shooter_rocket misc_tagemitter misc_firetrails attach tag use
// ge:skill shooter
// ge:test tests/rtcw_game_devices_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// The types clients draw the two by, the texts that pair them with their points, and the flag of a
// thing so paired.
inline constexpr int32_t kRtcwTypeEmitter = 15, kRtcwTypeFireTrail = 29;
inline constexpr int32_t kRtcwSpTextAttached = 1136, kRtcwMostAttached = 32;
inline constexpr int32_t kRtcwFlagAttached = 0x80000;

// A mortar went off; its text says how it shows: 1 smoke, 2 a flash.
inline constexpr int32_t kRtcwSpEventMortar = 103;

struct RtcwDevice {
  int32_t entity = 0;
  RtcwSpawnClass kind = kRtcwSpawnNone;
  int32_t due_ms = -1;   // level ms what it names is looked up (-1: done)
  int32_t mark = -1;     // a launcher's: what it fires at; a hanging thing's: the mover it is on
  int32_t hangs_on = 0;  // which of the trail's points: 1 or 2
};
using RtcwDevices = std::vector<RtcwDevice>;

// A scripted thing that hangs on another (`rtcw_hang`).
struct RtcwHung {
  int32_t entity = 0, on = 0;
};

// Entity `e.number` set up from its spawn; false when it is none of these.
bool rtcw_device_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// It is used; false when it is none.
bool rtcw_device_use(RtcwGameRules& r, int32_t entity);
// Entity `entity`, a scripted thing, hangs on the point `tag` of `on`'s model from now on (a level
// script's order): it faces as the point does and goes along with `on`.
void rtcw_hang(RtcwGameRules& r, int32_t entity, int32_t on, std::string_view tag);
// Each frame: what is due looked up, and what hangs on a mover taken along.
void rtcw_devices_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
