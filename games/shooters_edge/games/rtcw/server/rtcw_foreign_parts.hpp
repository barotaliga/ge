// WHAT ANOTHER GAME'S MAP DOES THAT NO MAP OF RETURN TO CASTLE WOLFENSTEIN'S OWN DOES, on a level
// marked foreign (`RtcwRulesSettings::foreign`, rtcw_foreign_map.hpp). On the game's own levels
// none of this runs.
//
// - **Who comes near.** A door marked so (`approach`) opens to a body in the space about it, turns
//   back for one while it shuts, and stays open while one stands there: `near`, sixty units to
//   each side; `thin`, twice that through its thin side. A `lift` is a door that opens upwards: it
//   sets out under whoever stands on it and waits a second after the last has left it.
// - **Teleporters** (`trigger_teleport`): a living body in its brushes, or in the box between its
//   `mins` and `maxs`, stands at the place it names, turned that way, going forward at 400; whoever
//   stood there dies.
// - **Trains** (`func_train`) go from corner to corner (`path_corner`), each naming the next: at
//   their own speed or the corner's, waiting there as long as it says (below 0: until used). One
//   with flag 1 waits to be used first; a use of a moving one stops it at the next corner.
// - **Bobbing brushes** (`func_bobbing`) go up and down `height` units (flag 1 along x, 2 along y)
//   in `speed` seconds; a **pendulum** (`func_pendulum`) swings `speed` degrees to each side, as
//   fast as its length has it. Both crush what they press.
//
// ge:summary Doors and lifts that open to who comes near, teleporters, trains on another's map
// ge:keywords rtcw foreign remix approach lift func_plat trigger_teleport telefrag func_train
// ge:keywords path_corner func_bobbing func_pendulum rtcw_foreign_moved
// ge:skill shooter classic
// ge:test tests/rtcw_foreign_parts_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpot;

// The space in which a body opens the door `lead`, or sends the lift.
struct RtcwApproach {
  int32_t lead = 0;
  bool lift = false;
  ge::shooter::Vec3f lo{}, hi{};
};

struct RtcwForeignGate {
  int32_t entity = 0;
  bool boxed = false;  // it has no brushes: the box is its own
  ge::shooter::Vec3f lo{}, hi{};
};

struct RtcwTrain {
  int32_t entity = 0;
  float speed = 100;
  ge::shooter::Vec3f corner;  // of its brushes, laid on the path's corners
  int32_t at = -1;            // the corner it stands at or left last
  int32_t leaves_ms = -1;     // level ms it sets out from there (-1: when used)
  bool runs = false;          // it is on its way to the next
  bool stops = false;         // it was used on its way: it stays at the next
};

struct RtcwForeignParts {
  std::vector<RtcwApproach> approaches;
  std::vector<RtcwForeignGate> gates;
  std::vector<RtcwTrain> trains;
  int32_t teleported = 0;  // how often, for the tests and labs
};

// Entity `e` set up from its spawn, linked already; false when it is none of these.
bool rtcw_foreign_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// Every entity is in and every door stands where it starts.
void rtcw_foreign_finish(RtcwGameRules& r);
// The body in `slot` has moved: what it came near to, and what it stands in.
void rtcw_foreign_moved(RtcwGameRules& r, int32_t slot);
void rtcw_foreign_frame(RtcwGameRules& r);
// Somebody stands on every start of the side whose start is `full`: another to appear at, the other
// side's, else free ground beside `full`. A wave is often more players than such a map has starts.
const RtcwSpot* rtcw_foreign_spot(RtcwGameRules& r, const RtcwSpot* full);
// A train is used; false when `entity` is none.
bool rtcw_foreign_use(RtcwGameRules& r, int32_t entity);

}  // namespace shooters_edge::server
