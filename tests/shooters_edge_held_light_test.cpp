// The held weapon's light brought to what the walls show of it (client/held_light.hpp).
//
// ge:summary The gun is as dark as the walls round it: half a light shows half its colour
// ge:keywords held_as_walls held-weapon painted_light dark-room
// ge:skill render shooter
#include "shooters_edge/client/held_light.hpp"

#include <cmath>

#include "check.hpp"

namespace cl = shooters_edge::client;
namespace vm = ge::viewmodel;

namespace {

constexpr float kGrip[3] = {0, 0, 0.5f};

vm::Lighting lit(float ambient, float direct) {
  vm::Lighting l;
  for (int k = 0; k < 3; ++k) l.ambient[k] = ambient, l.direct[k] = direct;
  return l;
}

// The share of its painted value a white face shows under the light `e`.
double shown(double e) { return e <= 0.0031308 ? e * 12.92 : 1.055 * std::pow(e, 1 / 2.4) - 0.055; }

bool near(double got, double want, double within) { return std::abs(got - want) <= within; }

}  // namespace

TEST(a_part_of_the_light_shows_that_part_of_the_colour) {
  for (const float part : {0.05f, 0.1f, 0.5f, 1.0f}) {
    vm::Lighting l = lit(0.55f * part, 0.45f * part);
    cl::held_as_walls(l, kGrip, {});
    CHECK(near(shown(double{l.ambient[0]} + double{l.direct[0]}), double{part}, 1e-3));
    // Its shape is kept: as much from above as before.
    CHECK(near(double{l.direct[0]} / double{l.ambient[0]}, 0.45 / 0.55, 1e-4));
  }
}

TEST(a_lamp_by_the_gun_keeps_its_light) {
  // A torch that throws a full light on the grip in a dark room: neither it nor the room is dimmed.
  vm::Lighting l = lit(0.1f, 0);
  l.count = 1;
  l.lights[0] = {.at = {0, 1, 0.5f}, .rgb = {1, 1, 1}, .range_m = 10, .radius_m = 0.1f};
  cl::held_as_walls(l, kGrip, {});
  CHECK(near(double{l.lights[0].rgb[0]}, 1.0, 1e-3));
  CHECK(near(double{l.ambient[0]}, 0.1, 1e-3));
}

TEST(a_lamp_seen_from_afar_is_brought_down_with_the_room) {
  vm::Lighting l = lit(0.05f, 0);
  l.count = 1;
  l.lights[0] = {.at = {0, 4, 0.5f}, .rgb = {1, 1, 1}, .range_m = 20, .radius_m = 0.1f};
  const double before = 0.05 + double{vm::light_falloff(4, 20, 0.1f)};
  cl::held_as_walls(l, kGrip, {});
  const double after =
      double{l.ambient[0]} + double{l.lights[0].rgb[0]} * double{vm::light_falloff(4, 20, 0.1f)};
  CHECK(near(shown(after), before, 1e-3));
}

TEST(the_games_own_level_counts) {
  // A game that shows its light half again as bright, and a coloured one as bright as a grey.
  vm::Lighting l = lit(0.4f, 0);
  cl::held_as_walls(l, kGrip, {.gain = 1.5});
  CHECK(near(shown(double{l.ambient[0]}), 0.6, 1e-3));
  vm::Lighting red = lit(0, 0), plain = red;
  red.ambient[0] = plain.ambient[0] = 0.3f;
  cl::held_as_walls(red, kGrip, {.brightest = true});
  cl::held_as_walls(plain, kGrip, {});
  CHECK(red.ambient[0] > plain.ambient[0]);
}

TEST(no_light_is_no_light) {
  vm::Lighting l = lit(0, 0);
  cl::held_as_walls(l, kGrip, {.gain = 1.45, .brightest = true});
  CHECK(l.ambient[0] == 0.0f && l.direct[0] == 0.0f);
}
