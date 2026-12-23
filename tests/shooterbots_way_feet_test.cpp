// FOUND WAYS PLAYED BY THE MOVE (kits/shooterbots/way_feet.hpp, way_play.hpp): the nav course's
// trips gone by a player's own commands through Quake's move, on clip hulls.
//
// ge:summary Tests: found ways played to their goals by Quake's own move on the nav course
// ge:keywords test way feet way_play player_move leap hop stairs clip-hull
// ge:skill shooterbots bots testing
#include <string>

#include "check.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/way_play.hpp"
#include "shooterbots/way_world.hpp"
#include "shooters_edge/q1/defs/q1_move.hpp"
#include "shooters_edge/sim/nav_course.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace se = shooters_edge::sim;

TEST(the_course_is_played_on_clip_hulls) {
  se::NavCourse map;
  se::build_nav_course(map);
  sh::MoveWorld world;
  sb::map_world(map.world.model(), world);
  sh::MoveSettings set;
  ge::classic::q1_plays(set);
  sb::WayWorld way;
  way.world = &world;
  way.body = sb::way_walker(set);
  sb::WayMemory memory(way.body);
  sb::WaySearch search(memory);
  const sh::Vec3f trips[][2] = {{map.platform, map.east_ledge},
                                {map.pit_floor, map.crate_top},
                                {map.east_floor, map.platform},
                                {map.crate_top, map.east_floor}};
  for (const auto& t : trips) {
    sb::WayPlaySettings how;
    how.limit_s = 20;
    how.asks = 2;
    const sb::WayPlayed p = sb::way_play(search, way.level(), way.body, world, set, t[0],
                                         sb::way_to_spot(t[1], 12), how);
    CHECK_MSG(p.reached, "from " + std::to_string(t[0].x) + ", " + std::to_string(t[0].y) + " to " +
                             std::to_string(t[1].x) + ", " + std::to_string(t[1].y) + ": " +
                             std::to_string(p.asked) + " ways asked for");
  }
}
