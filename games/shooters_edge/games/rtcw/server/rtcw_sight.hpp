// WHAT CAN BE SEEN FROM WHERE, as the rules ask it: the map's own visibility, with the doors now
// shut counted. A place sees another when the map lets their clusters see each other and no shut
// door parts their areas (kits/gen3/sight.hpp works both out). The characters ask it before they
// trace a look or a shot, the camera and the columns of snow before they show, a door before it is
// heard, and a body before its joints are worked.
//
// A door joins the two areas its shut leaf lies in from the moment it starts to open until it is
// shut again. The pair is kept with the door, as an open leaf no longer lies between them: a save
// writes the open doors, and a level read back joins the same pairs.
//
//   rtcw_sight_start(game.sight, map.level);      once a level; every door shut
//   rtcw_sight_door(game.sight, door, true);      as it starts to open, while it stands shut
//   if (rtcw_sees(game.sight, eye, at)) ...
//
// A sight with no map (a level built by a test) sees everything.
//
// ge:summary What the rules see from where: the map's visibility and its shut doors
// ge:keywords rtcw sight visibility cluster area door open shut rtcw_sees save
// ge:skill shooter classic gen3
// ge:test tests/rtcw_sight_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gen3/sight.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

// An open door and the two areas it joins.
struct RtcwOpenDoor {
  int32_t entity = -1;
  int32_t area = -1, other = -1;
};

struct RtcwSight {
  ge::gen3::Sight map;
  std::vector<RtcwOpenDoor> open;
};

// `map` may be null; it must outlive the sight.
void rtcw_sight_start(RtcwSight& sight, const ge::bsp::Map* map);
void rtcw_sight_door(RtcwSight& sight, const RtcwEnt& door, bool open);
// The areas joined anew as `sight.open` says, after a save was read into it.
void rtcw_sight_rejoin(RtcwSight& sight);

bool rtcw_sees(const RtcwSight& sight, sh::Vec3f eye, sh::Vec3f at);
// Whether any of the box `lo` to `hi` may be seen.
bool rtcw_sees_box(const RtcwSight& sight, sh::Vec3f eye, sh::Vec3f lo, sh::Vec3f hi);

}  // namespace shooters_edge::server
