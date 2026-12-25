// Marks on a map: whole however slantwise they are pressed, a square to each wall of a corner, and
// none past the reach of half a side.
//
// ge:summary Tests: a mark is a whole square on every face it reaches, whatever way it is pressed
// ge:keywords rtcw mark decal cut_rtcw_mark corner slant
// ge:skill render testing

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_mark.hpp"

namespace gb = ge::brush;
namespace cl = shooters_edge::client;

namespace {

struct Hall {
  gb::Map map;
  float floor[3] = {}, corner[3] = {};
  explicit Hall(gb::Family family = gb::Family::v46) {
    const gb::Fixture fx = gb::sample_fixture();
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK(gb::write_bsp(fx, family, &bytes, &error));
    CHECK(gb::read_bsp(bytes, &map, &error));
    const gb::FixtureRoom& room = fx.rooms[0];
    for (size_t i = 0; i < 3; ++i) {
      const auto lo = static_cast<float>(room.min[i]), hi = static_cast<float>(room.max[i]);
      floor[i] = i < 2 ? (lo + hi) / 2 : lo;
      corner[i] = lo + (i < 2 ? 2.0f : 0.0f);
    }
  }
};

// How far its points spread along each axis.
std::vector<float> spread(const gb::MarkCut& cut) {
  std::vector<float> out;
  for (size_t i = 0; i < 3; ++i) {
    float lo = 1e9f, hi = -1e9f;
    for (const gb::MarkPoint& p : cut.points)
      lo = std::fmin(lo, p.pos[i]), hi = std::fmax(hi, p.pos[i]);
    out.push_back(hi - lo);
  }
  return out;
}

}  // namespace

TEST(rtcw_a_slantwise_mark_is_as_large_as_a_straight_one) {
  const Hall hall;
  gb::MarkCut straight, slant;
  CHECK(cl::cut_rtcw_mark(hall.map, hall.floor, {0, 0, 1}, 0, 8, &straight) > 0);
  CHECK(cl::cut_rtcw_mark(hall.map, hall.floor, {0.9f, 0, 0.436f}, 0, 8, &slant) > 0);
  const std::vector<float> a = spread(straight), b = spread(slant);
  CHECK(std::abs(a[0] - 16) < 0.1f);
  for (size_t i = 0; i < 3; ++i) CHECK(std::abs(a[i] - b[i]) < 0.1f);
}

TEST(rtcw_a_mark_in_a_corner_climbs_the_walls) {
  const Hall hall;
  gb::MarkCut cut;
  CHECK(cl::cut_rtcw_mark(hall.map, hall.corner, {0, 0, 1}, 0, 8, &cut) >= 3);
  const std::vector<float> size = spread(cut);
  CHECK(size[2] > 5);
}

TEST(rtcw_a_mark_reaches_half_its_side) {
  const Hall hall;
  gb::MarkCut cut;
  const float over[3] = {hall.floor[0], hall.floor[1], hall.floor[2] + 9};
  CHECK(cl::cut_rtcw_mark(hall.map, over, {0, 0, 1}, 0, 8, &cut) == 0);
  CHECK(cl::cut_rtcw_mark(hall.map, over, {0, 0, 1}, 0, 10, &cut) > 0);
}

// Another game's map keeps no normal with its faces.
TEST(rtcw_a_mark_lies_on_a_map_of_leaves_alone) {
  const Hall hall(gb::Family::v29);
  gb::MarkCut cut;
  CHECK(cl::cut_rtcw_mark(hall.map, hall.floor, {0, 0, 1}, 0, 8, &cut) > 0);
  CHECK(std::abs(spread(cut)[0] - 16) < 0.1f);
}
