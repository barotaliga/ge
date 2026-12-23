// GROUND ABOUT TO BLOW (kits/shooterbots/hot_ground.hpp): a bot in a grenade's reach runs out of
// it, away from every burst and along a free way; one outside stops short of it and goes on once
// it has gone off; a charge with time enough left is crossed; what is sheltered from a burst is
// not in it; a route over hot ground is told apart from one round it.
//
// ge:summary Tests: a bot leaves a grenade's reach, waits outside it, crosses a slow charge
// ge:keywords test hot-ground avoid-blast leave-blast wait-for-blast dynamite sheltered
// ge:skill shooterbots testing
#include <array>
#include <vector>

#include "check.hpp"
#include "shooterbots/hot_ground.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using Do = sb::HotStep::Do;

TEST_CASE("inside: out by the way that leads furthest from every burst") {
  const std::array<sb::HotSpot, 1> one{sb::HotSpot{.id = 7, .at = {40, 0, 0}, .reach = 150,
                                                   .blows_at = 11}};
  sb::HotAsk ask{.spots = one, .at = {}, .want = {1, 0, 0}, .now = 10};
  const sb::HotStep away = sb::hot_step(ask);
  CHECK(away.what == Do::leave);
  CHECK_EQ(away.spot, 7);
  CHECK(away.dir.x < -0.9f);

  // Walled in on that side: another way, still out of it.
  ask.room = [](Vec3f dir, float most) { return dir.x < -0.3f ? 0.0f : most; };
  const sb::HotStep aside = sb::hot_step(ask);
  CHECK(aside.what == Do::leave);
  CHECK(aside.dir.x >= -0.3f);
  CHECK(aside.dir.x < 0.2f);

  // Nowhere to go: it goes on as it meant to.
  ask.room = [](Vec3f, float) { return 0.0f; };
  CHECK(sb::hot_step(ask).what == Do::go);
}

TEST_CASE("inside two: not out of one into the other") {
  const std::array<sb::HotSpot, 2> two{
      sb::HotSpot{.id = 1, .at = {60, 0, 0}, .reach = 150, .blows_at = 11},
      sb::HotSpot{.id = 2, .at = {-200, 0, 0}, .reach = 150, .blows_at = 11.5f}};
  const sb::HotStep step = sb::hot_step({.spots = two, .at = {}, .now = 10});
  CHECK(step.what == Do::leave);
  CHECK(step.dir.y > 0.5f || step.dir.y < -0.5f);
}

TEST_CASE("outside: stopped short of, then crossed once it has gone off") {
  const std::array<sb::HotSpot, 1> one{sb::HotSpot{.id = 3, .at = {300, 0, 0}, .reach = 150,
                                                   .blows_at = 11}};
  sb::HotAsk ask{.spots = one, .at = {}, .want = {320, 0, 0}, .now = 10};
  CHECK(sb::hot_step(ask).what == Do::wait);
  CHECK_EQ(sb::hot_step(ask).spot, 3);
  ask.want = {-320, 0, 0};
  CHECK(sb::hot_step(ask).what == Do::go);
  ask.want = {320, 0, 0};
  ask.now = 11.01f;
  CHECK(sb::hot_step(ask).what == Do::go);
}

TEST_CASE("a charge with time enough left is crossed, and stood by until it is time to go") {
  const std::array<sb::HotSpot, 1> slow{sb::HotSpot{.id = 4, .at = {200, 0, 0}, .reach = 150,
                                                    .blows_at = 40}};
  CHECK(sb::hot_step({.spots = slow, .at = {}, .want = {1, 0, 0}, .now = 10}).what == Do::go);
  sb::HotAsk beside{.spots = slow, .at = {200, 10, 0}, .now = 10};
  CHECK(sb::hot_step(beside).what == Do::go);
  beside.now = 39;
  CHECK(sb::hot_step(beside).what == Do::leave);
}

TEST_CASE("behind a wall from it is not in it") {
  const std::array<sb::HotSpot, 1> one{sb::HotSpot{.id = 5, .at = {40, 0, 0}, .reach = 150,
                                                   .blows_at = 11}};
  sb::HotAsk ask{.spots = one, .at = {}, .want = {-1, 0, 0}, .now = 10};
  ask.sheltered = [](const sb::HotSpot&, Vec3f place) { return place.x < 20; };
  CHECK(sb::hot_step(ask).what == Do::go);
}

TEST_CASE("a route over hot ground is told from the one round it") {
  const std::array<sb::HotSpot, 1> one{sb::HotSpot{.id = 6, .at = {300, 0, 0}, .reach = 120,
                                                   .blows_at = 11.5f}};
  const sb::HotAsk ask{.spots = one, .at = {}, .now = 10};
  const std::vector<Vec3f> over{{0, 0, 0}, {600, 0, 0}}, round{{0, 0, 0}, {0, 300, 0}, {600, 300, 0}};
  CHECK_EQ(sb::hot_on_way(ask, over), 0);
  CHECK_EQ(sb::hot_on_way(ask, round), -1);
}
