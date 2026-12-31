// What can be seen from where, and the doors that part it (rtcw_sight.hpp).
//
// ge:summary The rules' sight worked: the doors' areas joined, a place and a box asked about
// ge:keywords rtcw sight visibility area door rtcw_sees rtcw_sees_box rtcw_sight_door
// ge:skill shooter classic gen3
// ge:test tests/rtcw_sight_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_sight.hpp"

#include <algorithm>

namespace shooters_edge::server {

namespace g3 = ge::gen3;

void rtcw_sight_start(RtcwSight& sight, const ge::bsp::Map* map) {
  g3::sight_start(sight.map, map);
  sight.open.clear();
}

void rtcw_sight_door(RtcwSight& sight, const RtcwEnt& door, bool open) {
  if (sight.map.map == nullptr) return;
  const auto kept = std::ranges::find(sight.open, door.s.number, &RtcwOpenDoor::entity);
  if (open == (kept != sight.open.end())) return;
  if (!open) {
    g3::sight_join(sight.map, kept->area, kept->other, false);
    sight.open.erase(kept);
    return;
  }
  const g3::SightReach leaf = g3::sight_reach(sight.map, door.r.absmin, door.r.absmax);
  if (leaf.area2 < 0) return;  // it stands within one area
  g3::sight_join(sight.map, leaf.area, leaf.area2, true);
  sight.open.push_back({door.s.number, leaf.area, leaf.area2});
}

void rtcw_sight_rejoin(RtcwSight& sight) {
  g3::sight_start(sight.map, sight.map.map);
  for (const RtcwOpenDoor& d : sight.open) g3::sight_join(sight.map, d.area, d.other, true);
}

bool rtcw_sees(const RtcwSight& sight, sh::Vec3f eye, sh::Vec3f at) {
  const g3::SightEye there = g3::sight_eye(sight.map, at);
  g3::SightReach reach;
  reach.anywhere = true;
  reach.area = there.area;
  reach.clusters = 1;
  reach.cluster[0] = there.cluster;
  return g3::sight_sees(sight.map, g3::sight_eye(sight.map, eye), reach);
}

bool rtcw_sees_box(const RtcwSight& sight, sh::Vec3f eye, sh::Vec3f lo, sh::Vec3f hi) {
  return g3::sight_sees(sight.map, g3::sight_eye(sight.map, eye),
                        g3::sight_reach(sight.map, lo, hi));
}

}  // namespace shooters_edge::server
