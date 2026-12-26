// engine/relight's doorways: which ways cross a shut door's box; a field built with its doors named
// is the same light as one without, and remembers what comes through each doorway; kept as bytes it
// comes back whole, and one whose gates name no door is refused. What the light does once the door
// shuts is tests/render_relight_test.cpp's.
//
// ge:summary Tests for the light through a doorway: gates, stand-ins, lamps by a door, the bytes
// ge:keywords test relight door doorway gate_between through door-lamp stand-in store
// ge:skill render testing
#include "relight/doors.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "relight/store.hpp"
#include "relight_two_rooms.hpp"

namespace {

namespace b = ge::bake;
namespace rl = ge::relight;

rl::Spec coarse() {
  rl::Spec spec;
  spec.spacing = 0.1;
  spec.occlusion = 0;
  return spec;
}

}  // namespace

TEST(a_way_crosses_the_doors_between_its_ends) {
  const std::vector<b::DoorBox> doors = {{{0, 0, 0}, {0.2f, 2, 1}}, {{3, 0, 0}, {3.2f, 2, 1}}};
  const float left[3] = {-1, 1, 0.5f}, middle[3] = {1.5f, 1, 0.5f}, right[3] = {5, 1, 0.5f},
              over[3] = {1.5f, 6, 0.5f}, face[3] = {0.2f, 1, 0.5f}, sill[3] = {0.1f, 0, 0.5f};
  CHECK(rl::gate_between(doors, left, middle) == 0xffff0000u);
  CHECK(rl::gate_between(doors, middle, left) == 0xffff0000u);
  CHECK(rl::gate_between(doors, middle, right) == 0xffff0001u);
  CHECK(rl::gate_between(doors, left, right) == 0x00010000u);
  CHECK(rl::gate_between(doors, middle, over) == rl::kNoGate);
  CHECK(rl::gate_between(doors, face, right) == 0xffff0001u);  // off the door's own face
  CHECK(rl::gate_between(doors, sill, left) == rl::kNoGate);
  CHECK(rl::gate_between(doors, middle, middle) == rl::kNoGate);
  CHECK(rl::gate_between({}, left, right) == rl::kNoGate);
}

TEST(a_field_with_doors_is_the_same_light_and_knows_what_comes_through) {
  b::Scene s = ge::test::two_rooms(false);
  const rl::Field open = rl::build_field(s, coarse());
  CHECK(open.through.empty() && open.door_lamps.empty());
  s.doors.push_back(ge::test::kDoorway);
  const rl::Field f = rl::build_field(s, coarse());
  CHECK(f.nodes.size() == open.nodes.size() && !f.through.empty() && !f.door_lamps.empty());
  double all = 0, apart = 0;
  for (size_t n = 0; n < f.nodes.size(); n++) {
    for (size_t k = 0; k < 3; k++) {
      all += double{open.nodes[n].light[k]};
      apart += std::fabs(double{open.nodes[n].light[k]} - double{f.nodes[n].light[k]});
    }
  }
  CHECK_MSG(apart < all * 1e-3, "the doors moved " + std::to_string(apart / all));
  // The stand-ins hold what the tiles behind them send, and a lamp that comes by the door only
  // lights tiles on the other side of it, never more than it gives them.
  size_t lit = 0;
  for (const rl::Through& t : f.through) lit += t.light[0] > 0 ? 1 : 0;
  CHECK(lit * 10 > f.through.size() * 9);
  for (const rl::DoorLamp& d : f.door_lamps) {
    CHECK(d.lamp == 0u && d.gate == 0xffff0000u && f.tiles[d.tile].centre[0] > -0.2f);
    CHECK(d.share <= f.tiles[d.tile].share[0] * 1.001f);
  }
  const std::vector<uint8_t> bytes = rl::write_field(f);
  rl::Field back;
  std::string why;
  CHECK_MSG(rl::read_field(bytes, s, back, why), why);
  CHECK(back.through.size() == f.through.size() && back.doors.size() == 1u);
  CHECK(rl::write_field(back) == bytes);
  rl::Field wrong = f;
  wrong.through[0].gate = 0xffff0007u;
  CHECK(!rl::read_field(rl::write_field(wrong), s, back, why));
}
