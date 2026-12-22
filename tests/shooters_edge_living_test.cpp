// games/shooters_edge/client/figures_living.hpp: a light of the moment handed to the living light
// falls off as the modern look's does, a light keeps its seat while brighter ones come and go, and
// a posed model's box holds every vertex of it.
//
// ge:summary Test: the window's living light: guests of the moment's lights, their seats, a pose's box
// ge:keywords test r_living living-light guest_of seat_guests guest-slot pose_box figures
// ge:skill testing shooter
#include "shooters_edge/client/figures_living.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "check.hpp"
#include "relight/field.hpp"

namespace {

using namespace shooters_edge::client;
using ge::brush::app::DynamicLight;

DynamicLight light_at(double x, double bright, int entity = 0) {
  DynamicLight l;
  l.pos[0] = x;
  l.radius = 6;
  l.colour[0] = l.colour[1] = l.colour[2] = bright;
  l.entity = entity;
  return l;
}

}  // namespace

// At 3 m the guest lights a face as the classic's straight line does (radius 6: half), short of
// the edge's easing, and nothing at its reach.
TEST(guest_falls_as_the_modern_look) {
  const ge::bake::Light g = guest_of(light_at(0, 2), 1.5);
  const double at3 = g.colour[0] * ge::relight::lamp_fall(g, 3);
  const double eased = std::pow(1 - std::pow(0.5, 4), 2);
  CHECK(std::fabs(at3 - 2 * 1.5 * 0.5 * eased) < 1e-9);
  CHECK(ge::relight::lamp_fall(g, 6) == 0);
}

TEST(guests_keep_their_seats) {
  GuestSeats seats;
  const double eye[3] = {0, 0, 0};
  const std::vector<DynamicLight> first = {light_at(1, 1, 7), light_at(3, 2, 9)};
  seat_guests(seats, first, 1, eye);
  CHECK(seats.lights.size() == 2);
  const auto seat_of = [&](int entity) {
    return std::find(seats.entity.begin(), seats.entity.end(), entity) - seats.entity.begin();
  };
  const auto seven = seat_of(7);
  // A brighter light comes and 9 goes: 7 stays where it was, moved on.
  const std::vector<DynamicLight> second = {light_at(2, 9, 11), light_at(1.5, 1, 7)};
  seat_guests(seats, second, 1, eye);
  CHECK(seat_of(7) == seven);
  CHECK(seats.lights[size_t(seven)].pos[0] == 1.5);
  CHECK(seat_of(11) != seven);
  // More than there are seats for: the brightest at the eye are kept.
  std::vector<DynamicLight> many;
  for (int i = 0; i < 40; i++) many.push_back(light_at(i * 0.1, 1 + i, 100 + i));
  seat_guests(seats, many, 1, eye);
  CHECK(seats.lights.size() == ge::render::kRelightGuests);
  CHECK(size_t(seat_of(139)) < seats.lights.size());
  CHECK(size_t(seat_of(100)) == seats.lights.size());
  // A bright detail of a wall is no guest.
  DynamicLight accent = light_at(1, 5);
  accent.accent = true;
  seat_guests(seats, std::vector<DynamicLight>{accent}, 1, eye);
  CHECK(seats.lights.empty());
}

TEST(pose_box_holds_the_model) {
  ge::render::MorphModel shape;
  shape.positions = {{-1, 0, 0, 2, 0, 0, 0, 3, 0}};
  ge::render::MorphPose pose;
  pose.position[0] = 10;
  pose.rotation[1] = pose.rotation[3] = std::sqrt(0.5f);  // a quarter turn about y: x to -z
  pose.scale = 2;
  float lo[3], hi[3];
  pose_box(shape, pose, lo, hi);
  CHECK(std::fabs(lo[0] - 10) < 1e-4 && std::fabs(hi[0] - 10) < 1e-4);
  CHECK(std::fabs(lo[1]) < 1e-4 && std::fabs(hi[1] - 6) < 1e-4);
  CHECK(std::fabs(lo[2] + 4) < 1e-4 && std::fabs(hi[2] - 2) < 1e-4);
  // A frame past its own (a body falling limp): the ball it turns in.
  pose.frame_a = pose.frame_b = 5;
  pose_box(shape, pose, lo, hi);
  CHECK(std::fabs(hi[0] - lo[0] - 12) < 1e-3);
}
