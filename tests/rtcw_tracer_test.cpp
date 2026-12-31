// A line through a map that keeps only a tree of open and solid leaves: it stops just over
// the floor, begins inside a wall as solid, and is open in the air.
//
// ge:summary Tests: a line stops on a face, begins in a wall or meets nothing in a map of leaves
// ge:keywords rtcw rtcw_tracer line-trace leaf-tree v29
// ge:skill render testing

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_tracer.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"

namespace gb = ge::bsp;
namespace gc = ge::classic;
namespace cl = shooters_edge::client;

namespace {

constexpr float kPoint[3] = {};

struct Room {
  gb::Map map;
  float low[3] = {}, middle[3] = {};
  explicit Room(gb::Family family) {
    const gb::Fixture fx = gb::sample_fixture();
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK(gb::write_bsp(fx, family, &bytes, &error));
    CHECK(gb::read_bsp(bytes, &map, &error));
    for (size_t i = 0; i < 3; ++i) {
      low[i] = static_cast<float>(fx.rooms[0].min[i]);
      middle[i] = (low[i] + static_cast<float>(fx.rooms[0].max[i])) / 2;
    }
  }
};

}  // namespace

TEST(rtcw_a_line_stops_on_the_floor_of_a_map_of_leaves) {
  const Room room(gb::Family::v29);
  const float under[3] = {room.middle[0], room.middle[1], room.low[2] - 32};
  const gb::Trace t =
      cl::RtcwTracer(room.map, nullptr).trace(room.middle, under, kPoint, kPoint, gc::kRtcwSolid);
  CHECK(t.fraction < 1 && !t.start_solid);
  CHECK(t.plane.n[2] == 1);
  // As far off it as this game's own lines stop.
  CHECK(std::abs(t.end[2] - room.low[2] - static_cast<float>(gb::kTraceEpsilonQ3)) < 0.01f);
}

TEST(rtcw_a_line_between_two_open_places_meets_nothing) {
  const Room room(gb::Family::v29);
  const float near[3] = {room.middle[0] + 8, room.middle[1], room.middle[2]};
  const gb::Trace t =
      cl::RtcwTracer(room.map, nullptr).trace(room.middle, near, kPoint, kPoint, gc::kRtcwSolid);
  CHECK(t.fraction == 1);
  CHECK(t.end[0] == near[0]);
}

TEST(rtcw_a_line_that_begins_in_a_wall_says_so) {
  const Room room(gb::Family::v29);
  const float under[3] = {room.middle[0], room.middle[1], room.low[2] - 8};
  const cl::RtcwTracer way(room.map, nullptr);
  const gb::Trace t = way.trace(under, room.middle, kPoint, kPoint, gc::kRtcwSolid);
  CHECK(t.start_solid && t.fraction == 0);
  CHECK(way.contents(under) == gc::kRtcwSolid);
  CHECK(way.contents(room.middle) == 0);
}
