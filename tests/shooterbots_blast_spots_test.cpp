// BLASTS TO COME (kits/shooterbots/blast_spots.hpp): a bot in a grenade's reach runs out of
// it, away from every burst and along a free way; one outside stops short of it and goes on once
// it has gone off; a charge with time enough left is crossed; what is sheltered from a burst is
// not in it; a route through a blast due is told apart from one round it.
//
// ge:summary Tests: a bot leaves a grenade's reach, waits outside it, crosses a slow charge
// ge:keywords test blast-spots avoid-blast leave-blast wait-for-blast dynamite sheltered
// ge:skill shooterbots testing
#include <array>
#include <vector>

#include "check.hpp"
#include "shooterbots/blast_spots.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using Do = sb::BlastStep::Do;

TEST(inside_out_by_the_way_that_leads_furthest_from_every_burst) {
  const std::array<sb::BlastSpot, 1> one{
      sb::BlastSpot{.id = 7, .at = {40, 0, 0}, .reach = 150, .blows_at = 11}};
  sb::BlastAsk ask{.spots = one, .at = {}, .want = {1, 0, 0}, .now = 10};
  const sb::BlastStep away = sb::blast_step(ask);
  CHECK(away.what == Do::leave);
  CHECK(away.spot == 7);
  CHECK(away.dir.x < -0.9f);

  // Walled in on that side: another way, still out of it.
  ask.room = [](Vec3f dir, float most) { return dir.x < -0.3f ? 0.0f : most; };
  const sb::BlastStep aside = sb::blast_step(ask);
  CHECK(aside.what == Do::leave);
  CHECK(aside.dir.x >= -0.3f);
  CHECK(aside.dir.x < 0.2f);

  // Nowhere to go: it goes on as it meant to.
  ask.room = [](Vec3f, float) { return 0.0f; };
  CHECK(sb::blast_step(ask).what == Do::go);
}

TEST(inside_two_not_out_of_one_into_the_other) {
  const std::array<sb::BlastSpot, 2> two{
      sb::BlastSpot{.id = 1, .at = {60, 0, 0}, .reach = 150, .blows_at = 11},
      sb::BlastSpot{.id = 2, .at = {-200, 0, 0}, .reach = 150, .blows_at = 11.5f}};
  const sb::BlastStep step = sb::blast_step({.spots = two, .at = {}, .now = 10});
  CHECK(step.what == Do::leave);
  CHECK(step.dir.y > 0.5f || step.dir.y < -0.5f);
}

TEST(outside_stopped_short_of_then_crossed_once_it_has_gone_off) {
  const std::array<sb::BlastSpot, 1> one{
      sb::BlastSpot{.id = 3, .at = {300, 0, 0}, .reach = 150, .blows_at = 11}};
  sb::BlastAsk ask{.spots = one, .at = {}, .want = {320, 0, 0}, .now = 10};
  CHECK(sb::blast_step(ask).what == Do::wait);
  CHECK(sb::blast_step(ask).spot == 3);
  ask.want = {-320, 0, 0};
  CHECK(sb::blast_step(ask).what == Do::go);
  ask.want = {320, 0, 0};
  ask.now = 11.01f;
  CHECK(sb::blast_step(ask).what == Do::go);
}

TEST(a_charge_with_time_enough_left_is_crossed_and_stood_by_until_it_is_time_to_go) {
  const std::array<sb::BlastSpot, 1> slow{
      sb::BlastSpot{.id = 4, .at = {200, 0, 0}, .reach = 150, .blows_at = 40}};
  CHECK(sb::blast_step({.spots = slow, .at = {}, .want = {1, 0, 0}, .now = 10}).what == Do::go);
  sb::BlastAsk beside{.spots = slow, .at = {200, 10, 0}, .now = 10};
  CHECK(sb::blast_step(beside).what == Do::go);
  beside.now = 39;
  CHECK(sb::blast_step(beside).what == Do::leave);
}

TEST(behind_a_wall_from_it_is_not_in_it) {
  const std::array<sb::BlastSpot, 1> one{
      sb::BlastSpot{.id = 5, .at = {40, 0, 0}, .reach = 150, .blows_at = 11}};
  sb::BlastAsk ask{.spots = one, .at = {}, .want = {-1, 0, 0}, .now = 10};
  ask.sheltered = [](const sb::BlastSpot&, Vec3f place) { return place.x < 20; };
  CHECK(sb::blast_step(ask).what == Do::go);
}

TEST(a_route_over_blast_spots_is_told_from_the_one_round_it) {
  const std::array<sb::BlastSpot, 1> one{
      sb::BlastSpot{.id = 6, .at = {300, 0, 0}, .reach = 120, .blows_at = 11.5f}};
  const sb::BlastAsk ask{.spots = one, .at = {}, .now = 10};
  const std::vector<Vec3f> over{{0, 0, 0}, {600, 0, 0}},
      round{{0, 0, 0}, {0, 300, 0}, {600, 300, 0}};
  CHECK(sb::blast_on_route(ask, over) == 0);
  CHECK(sb::blast_on_route(ask, round) == -1);
}

TEST(the_place_to_run_to_is_the_soonest_reached_outside_every_burst) {
  const std::array<sb::BlastSpot, 2> two{
      sb::BlastSpot{.id = 1, .at = {0, 0, 0}, .reach = 200, .blows_at = 15},
      sb::BlastSpot{.id = 2, .at = {300, 0, 0}, .reach = 200, .blows_at = 16}};
  const Vec3f bot{50, 0, 0};
  CHECK(sb::blast_reaching(two, bot, 10, 8) == 0);
  CHECK(sb::blast_reaching(two, bot, 10, 4) == -1);  // not due yet
  CHECK(sb::blast_reaching(two, bot, 15, 8) == -1);  // gone off
  sb::RefugeAsk ask{.spots = two, .from = 0, .now = 10};
  ask.way = [&](Vec3f p) { return ge::shooter::length(p - bot) / 100; };
  const sb::Refuge near = sb::blast_refuge(ask);
  CHECK(near.found);
  CHECK(sb::blast_reaching(two, near.at, 10, 8) == -1);
  CHECK(near.at.x > 0);  // round the near side, as far as the second burst lets it

  // The quick places take longer than it has: one it is at in time, though it is further.
  ask.way = [](Vec3f p) { return p.y > 0 ? 6.0f : 4.5f + p.y * -0.001f; };
  CHECK(sb::blast_refuge(ask).at.y <= 0);
  ask.in_time = false;
  ask.way = [](Vec3f p) { return p.x < 0 ? 30.0f : -1.0f; };
  CHECK(sb::blast_refuge(ask).found);
  ask.ground = [](Vec3f&) { return false; };
  CHECK(!sb::blast_refuge(ask).found);
}
