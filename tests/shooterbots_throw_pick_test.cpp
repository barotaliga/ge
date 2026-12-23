// A THROW PICKED BY FLYING IT FIRST (kits/shooterbots/throw_pick.hpp), over a flight of the
// test's own: a lob under gravity that bounces off a floor until its fuse is out, with a wall in
// the way that turns it back. The pick lands by the target, over the wall where one stands; it is
// refused when it would burst by the thrower, by a team mate or behind the wall, and when it only
// ever bursts far off; one lit in the hand is held until its fuse suits the way.
//
// ge:summary Tests: a throw flown first lands by the target, spares friends, holds a lit one
// ge:keywords test throw-pick grenade lob foresee-flight fuse cook-grenade teammate-in-blast
// ge:skill shooterbots testing
#include <array>

#include "check.hpp"
#include "shooterbots/throw_pick.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;

namespace {

constexpr float kGravity = 800, kStep = 0.01f;
constexpr Vec3f kHand{0, 0, 60}, kBody{0, 0, 24};

// The floor is z 0; the wall stands at x `wall` from the floor to `wall_top` (0: none).
struct Yard {
  float wall = 0, wall_top = 0, speed = 700;

  sb::ThrowFlight fly(Vec3f angles, float fuse) const {
    sb::ThrowFlight f;
    Vec3f at = kHand;
    Vec3f rate = ge::shooter::angle_vectors(angles).forward * speed;
    while (f.seconds < fuse) {
      f.seconds += kStep;
      rate.z -= kGravity * kStep;
      const Vec3f next = at + rate * kStep;
      if (wall_top > 0 && at.x < wall && next.x >= wall && next.z < wall_top) {
        rate.x = -rate.x * 0.5f;
        if (f.lands == 0) f.lands = f.seconds;
        continue;
      }
      at = next;
      if (at.z > 0) continue;
      at.z = 0;
      if (f.lands == 0) f.lands = f.seconds;
      rate = rate * 0.4f;
      rate.z = -rate.z;
    }
    f.at = at;
    f.bursts = true;
    return f;
  }

  bool clear(Vec3f a, Vec3f b) const {
    if (wall_top <= 0 || (a.x < wall) == (b.x < wall)) return true;
    const float z = a.z + (b.z - a.z) * (wall - a.x) / (b.x - a.x);
    return z >= wall_top;
  }

  sb::ThrowAsk ask(Vec3f target) const {
    sb::ThrowAsk a;
    a.from = kHand;
    a.self = kBody;
    a.target = target;
    a.blast = 150;
    a.fuse = 2.5f;
    a.fly = [this](Vec3f angles, float fuse) { return fly(angles, fuse); };
    a.clear = [this](Vec3f from, Vec3f to) { return clear(from, to); };
    return a;
  }
};

}  // namespace

TEST(the_throw_that_lands_by_the_target_is_found_though_no_height_listed_does) {
  const Yard yard;
  for (const float far : {350.0f, 500.0f, 700.0f}) {
    const sb::ThrowPick pick = sb::pick_throw(yard.ask({far, 0, 24}));
    CHECK(pick);
    CHECK(pick.off < 40);
    CHECK(pick.hold == 0.0f);
    CHECK(pick.flown > 10);
  }
}

TEST(a_wall_between_is_thrown_over_not_against) {
  const Yard yard{.wall = 250, .wall_top = 180};
  const sb::ThrowPick pick = sb::pick_throw(yard.ask({450, 0, 24}));
  CHECK(pick);
  CHECK(pick.flight.at.x > 250);
  CHECK(pick.angles.x < -30);  // up and over
}

TEST(one_that_would_only_burst_behind_the_wall_from_its_target_is_refused) {
  const Yard yard{.wall = 400, .wall_top = 2000};
  const sb::ThrowPick pick = sb::pick_throw(yard.ask({440, 0, 24}));
  CHECK(!pick);
  CHECK(pick.no == sb::ThrowNo::walled || pick.no == sb::ThrowNo::far_off);
}

TEST(a_throw_that_would_reach_the_thrower_or_a_team_mate_is_refused_with_the_reason) {
  const Yard yard;
  const sb::ThrowPick near = sb::pick_throw(yard.ask({120, 0, 24}));
  CHECK(!near);
  CHECK(near.no != sb::ThrowNo::dud);

  sb::ThrowAsk ask = yard.ask({500, 0, 24});
  const std::array<Vec3f, 1> mates{Vec3f{520, 40, 24}};
  ask.mates = mates;
  const sb::ThrowPick among = sb::pick_throw(ask);
  CHECK(!among);
  CHECK(among.no == sb::ThrowNo::mates);
}

TEST(a_target_out_of_reach_and_a_flight_that_never_bursts_are_no_throws) {
  const Yard yard;
  const sb::ThrowPick far = sb::pick_throw(yard.ask({4000, 0, 24}));
  CHECK(!far);
  CHECK(far.no == sb::ThrowNo::far_off);

  sb::ThrowAsk ask = yard.ask({500, 0, 24});
  ask.fly = [](Vec3f, float) { return sb::ThrowFlight{}; };
  CHECK(sb::pick_throw(ask).no == sb::ThrowNo::dud);
  ask.fly = nullptr;
  CHECK(sb::pick_throw(ask).no == sb::ThrowNo::dud);
}

TEST(a_lit_one_is_held_until_it_goes_off_just_after_it_lands) {
  const Yard yard;
  sb::ThrowAsk ask = yard.ask({500, 0, 24});
  ask.burns = true;
  ask.fuse = 4;
  const sb::ThrowPick pick = sb::pick_throw(ask);
  CHECK(pick);
  CHECK(pick.hold > 1);
  CHECK(pick.flight.seconds >= ask.least_fuse - 0.02f);
  CHECK(pick.flight.seconds < pick.flight.lands + ask.after_land + 0.05f);
  // The hand is never kept closed past the least of its fuse.
  CHECK(pick.hold <= ask.fuse - ask.least_fuse + 0.001f);
}

TEST(a_target_on_the_move_is_thrown_at_where_it_will_be) {
  const Yard yard;
  sb::ThrowAsk ask = yard.ask({450, 0, 24});
  ask.target_rate = {200, 0, 0};
  const sb::ThrowPick pick = sb::pick_throw(ask);
  CHECK(pick);
  CHECK(pick.flight.at.x > 500);
}

TEST(only_the_nearest_may_be_judged_and_only_the_heights_given_flown) {
  const Yard yard;
  // Level, then a lob: the level one comes to lie nearer, by a team mate.
  const std::array<float, 2> heights{0, -60};
  sb::ThrowAsk ask = yard.ask({420, 0, 24});
  ask.pitches = heights;
  ask.finer = 0;
  ask.worth_within = 1000;
  ask.self_spare = -1000;
  const sb::ThrowPick any = sb::pick_throw(ask);
  CHECK(any);
  CHECK(any.flown == 2);
  const std::array<Vec3f, 1> mates{any.flight.at};
  ask.mates = mates;
  ask.mate_spare = 5 - ask.blast;
  const sb::ThrowPick other = sb::pick_throw(ask);
  CHECK(other);
  CHECK(other.angles.x != any.angles.x);
  ask.nearest_only = true;
  const sb::ThrowPick nearest = sb::pick_throw(ask);
  CHECK(!nearest);
  CHECK(nearest.no == sb::ThrowNo::mates);
  CHECK(nearest.angles.x == any.angles.x);
}

TEST(a_lit_one_in_the_hand_goes_when_its_fuse_suits_and_at_the_last_whatever) {
  constexpr sb::ThrowHeld kHeld{.suits = 2.3f, .last = 0.9f};
  CHECK(!sb::throw_let_go(kHeld, 3, true, true));
  CHECK(sb::throw_let_go(kHeld, 2.2f, true, true));
  CHECK(!sb::throw_let_go(kHeld, 2.2f, true, false));
  CHECK(!sb::throw_let_go(kHeld, 2.2f, false, true));
  CHECK(sb::throw_let_go(kHeld, 0.9f, false, false));
}
