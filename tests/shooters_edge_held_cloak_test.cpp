// The held weapon turned to glass while the player is unseen (client/held/held_cloak.hpp).
//
// ge:summary The held weapon's glass: the ring taken, its last seconds, a jump, the classic look
// ge:keywords held-cloak ring invisibility cloak_hand cloak_of r_viewmodel_cloak falter
// ge:skill shooter held-weapons
#include "shooters_edge/client/held/held_cloak.hpp"

#include <cmath>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace cl = shooters_edge::client;
namespace view = shooters_edge::view;

namespace {

constexpr double kStep = 0.05;

// A joined Quake server's player over time: each step of `kStep` s with or without the ring.
struct Watch {
  cl::DemoState s;
  cl::HeldCloak c;
  view::ViewSettings settings;
  double t = 10;
  Watch() {
    s.format = cl::DemoFormat::client;
    s.stats[cl::kStatHealth] = 100;
  }
  view::HandFrame step(bool ring, double dt = kStep) {
    s.stats[cl::kStatItems] = ring ? 524288 : 0;
    t += dt;
    view::HandFrame f;
    const cl::CloakSeen seen = cl::cloak_of(s, c, t);
    cl::cloak_hand(c, seen, s.player, true, settings, t, dt, f);
    return f;
  }
  view::HandFrame run(bool ring, double seconds) {
    view::HandFrame f;
    for (int left = int(std::ceil(seconds / kStep - 1e-6)); left > 0; --left) f = step(ring);
    return f;
  }
};

}  // namespace

TEST(the_ring_sweeps_the_weapon_to_glass_and_back) {
  Watch w;
  CHECK(w.run(false, 1).cloak == 0);
  const view::HandFrame first = w.step(true);
  CHECK(first.cloak > 0 && first.cloak < 0.5f);
  CHECK(w.run(true, 1).cloak == 1);
  const view::HandFrame leaving = w.step(false);
  CHECK(leaving.cloak > 0.5f && leaving.cloak < 1);
  CHECK(w.run(false, 1).cloak == 0);
}

TEST(a_ring_seen_taken_falters_over_its_last_seconds) {
  Watch w;
  w.run(false, 1);
  CHECK(w.run(true, 20).cloak_falter == 0);
  CHECK(w.run(true, 9).cloak_falter > 0.3f);
}

TEST(a_ring_already_worn_shows_whole_at_once_and_says_nothing_of_its_end) {
  Watch w;
  CHECK(w.step(true).cloak == 1);
  CHECK(w.run(true, 29).cloak_falter == 0);
  w.s.player = 3;  // another player watched, who has none
  CHECK(w.step(false).cloak == 0);
  CHECK(w.step(true, 60).cloak == 1);  // a recording jumped to where he wears it
}

TEST(the_classic_look_holds_nothing_and_the_setting_keeps_it_solid) {
  Watch w;
  w.settings.classic = true;
  CHECK(w.step(false).drawn);
  const view::HandFrame classic = w.step(true);
  CHECK(!classic.drawn && classic.cloak == 0);
  w.settings.classic = false;
  w.settings.cloak = false;
  const view::HandFrame solid = w.run(true, 1);
  CHECK(solid.drawn && solid.cloak == 0);
}

TEST(the_third_family_says_its_own_seconds) {
  Watch w;
  w.s.format = cl::DemoFormat::q3;
  w.s.cloak_left_s = 20;
  CHECK(w.step(false).cloak == 1);
  w.s.cloak_left_s = 1;
  CHECK(w.step(false).cloak_falter > 0.5f);
  w.s.cloak_left_s = -1;
  CHECK(w.run(false, 1).cloak == 0);
}
