// A CLASSIC MAP AS A LEVEL TO FIND WAYS IN (kits/shooterbots/way.hpp), read from the map file
// alone: no bot map, no server. Quake's family (29, BSP2) by its clip hulls, Quake II's (38) and
// the third generation's (46) by their brushes.
//
// What its entities make of the level, at rest as the map starts:
//
// - WALLS that are models of their own (`func_wall`, a button) are solid; one that a shot blows up
//   (`func_explosive`) is an open zone, one that only something else sets off a bar;
// - A DOOR that opens to a touch is an open zone, a moment's wait, its entity the zone's thing. One
//   opened from elsewhere (it has a `targetname`, or wants a key) stands shut, a bar: `way_barred`
//   names it, and `way_map_door` opens it;
// - A LIFT (`func_plat`) carries him from its foot to the floor beside its top;
// - A TELEPORTER carries him to where it leads (teleporters.hpp). What throws him (a push, a jump
//   pad) is left out: he walks round it;
// - A BRUSH THAT HURTS (`trigger_hurt`) is a risk, one that kills is never gone through.
//
// A game with its own server knows its movers better than their map does and hands the search its
// own zones and carries; this is for a bot that has only the map, a lab and a test.
//
// ge:summary A classic map file as a way level: hulls or brushes, doors, lifts, teleporters, harm
// ge:keywords way way-map way-finding level entities func_door func_plat trigger_teleport
// ge:keywords trigger_hurt barred door lift no-bot-map version-29 version-38 version-46
// ge:skill classic shooterbots bots
// ge:test tests/classic_way_map_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "shooter/bsp_world.hpp"
#include "shooter/world.hpp"
#include "shooterbots/way_world.hpp"

namespace ge::bsp {
class BrushTracer;
struct Map;
}  // namespace ge::bsp

namespace ge::classic {

struct WayMap {
  WayMap();
  ~WayMap();
  WayMap(const WayMap&) = delete;
  WayMap& operator=(const WayMap&) = delete;

  // Something worth going to: a start or an item, its class and the box a body touches it by.
  struct Spot {
    std::string name;
    ge::shooter::Vec3f lo, hi;
    bool start = false;
    int flags = 0;  // its spawn flags: Quake tells its boxes of health apart by them
  };

  ge::shooter::BspWorld hulls;                   // 29 and BSP2
  std::unique_ptr<ge::bsp::BrushTracer> tracer;  // 38, 46: reads the map it was made of
  ge::shooter::MoveWorld world, unbarred;        // with the shut doors, and without
  std::vector<ge::shooterbots::WayZone> zones;   // a thing is an entity's index in the map
  std::vector<ge::shooterbots::WayCarry> carries;
  std::vector<ge::shooterbots::WayThing> shut;  // the doors that stand shut
  std::vector<Spot> spots;
  ge::shooterbots::WayWorld way;
  struct Door {  // one that no touch opens
    ge::shooterbots::WayThing thing;
    ge::shooter::Solid solid;
    bool open = false;
  };
  std::vector<Door> doors;
  int left_out = 0;  // solid models past the most a move takes

  [[nodiscard]] ge::shooterbots::WayLevel level() const;
};

// Which of a map's things are there: those a skill or a match leaves out are not.
struct WayMapMode {
  int skill = 1;
  bool match = false;
};

// `map` must outlive `out`. False with `error`: a family without a player's hull or brushes.
bool way_map(const ge::bsp::Map& map, const ge::shooterbots::WayWalker& body, WayMap* out,
             std::string* error, const WayMapMode& mode = {});
// The door of entity `thing` has opened (or shut again).
void way_map_door(WayMap& m, int32_t thing, bool open);

}  // namespace ge::classic
