// A STRAND'S NODES held to the way it was laid (render/strands.hpp): the same trail whatever the
// frame rate, one node riding on the thing itself and the rest standing still behind it, a gap
// where the thing jumped, nothing laid under an id that was let go, a line laid whole linked from
// end to end; a barrel's smoke laid by the clock, and none of it left by a gun on the move. And
// the gas (render/strand.hpp): it stays where it was laid at first, widens and rises after.
//
// ge:summary Test: a trail's nodes by frame rate, jump, end and line; the gas's width and rise
// ge:keywords test render strand trail node spacing frame-rate gap head lay_strand lay_line
// ge:skill render testing
#include "render/strand.hpp"

#include <algorithm>
#include <cmath>

#include "check.hpp"
#include "render/strands.hpp"

namespace {

namespace gr = ge::render;

const gr::StrandLook& rocket() { return *gr::strand_look("strand.rocket"); }

gr::StrandPoint at(double x, double t) {
  gr::StrandPoint p;
  p.at[0] = x;
  p.at[1] = 1;
  p.t_s = t;
  return p;
}

// A rocket at 25 m/s for half a second at `hz` frames a second.
gr::Strands flown(int hz) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 4});
  const uint32_t id = gr::begin_strand(s, rocket(), 5);
  for (int i = 0; i <= hz / 2; ++i) gr::lay_strand(s, id, at(25.0 * i / hz, 10.0 + double(i) / hz));
  return s;
}

}  // namespace

TEST(looks_are_found_by_name) {
  CHECK(gr::strand_look("strand.rail") != nullptr);
  CHECK(gr::strand_look("strand.none") == nullptr);
}

TEST(the_same_trail_at_any_frame_rate) {
  const gr::Strands slow = flown(20), fast = flown(240);
  CHECK(slow.added == fast.added);
  const uint32_t n = std::min(slow.added, fast.added);
  for (uint32_t i = 0; i < n; ++i) {
    CHECK(std::abs(slow.ring[i].at[0] - fast.ring[i].at[0]) < 0.01f);
    CHECK(std::abs(slow.ring[i].born - fast.ring[i].born) < 0.01f);
    CHECK(slow.ring[i].serial == i);
    CHECK(slow.ring[i].prev == (i == 0 ? gr::kStrandNone : i - 1));
  }
  // The last rides on the rocket, the others a spacing apart.
  CHECK(std::abs(fast.ring[n - 1].at[0] - 12.5f) < 0.01f);
  CHECK(std::abs(fast.ring[2].at[0] - fast.ring[1].at[0] - rocket().spacing_m) < 0.01f);
}

// A place that comes in steps with a little step back between them: what the rocket throws behind
// it is still thrown behind it, at every picture.
TEST(a_stepping_rocket_throws_its_smoke_behind_it) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 4});
  const uint32_t id = gr::begin_strand(s, rocket(), 5);
  for (int i = 0; i <= 60; ++i) {
    const int packet = i / 2;
    gr::StrandPoint p = at(0.38 * packet - (i % 2 ? 0.02 : 0.0), 10 + 0.01 * i);
    p.at[2] = i % 2 ? 0.01 : 0.0;
    gr::lay_strand(s, id, p);
    if (i < 2) continue;
    const gr::GpuStrandNode& head = s.ring[s.added - 1];
    CHECK(head.drift[0] < -0.95f * rocket().kick_mps);
  }
}

TEST(a_jump_leaves_a_gap) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 4});
  const uint32_t id = gr::begin_strand(s, rocket(), 5);
  gr::lay_strand(s, id, at(0, 0));
  gr::lay_strand(s, id, at(0.3, 0.012));
  gr::lay_strand(s, id, at(40, 0.024));
  CHECK(s.added == 3);
  CHECK(s.ring[2].prev == gr::kStrandNone);
}

TEST(a_fuse_lying_still_smokes_on) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 4});
  const gr::StrandLook& fuse = *gr::strand_look("strand.fuse");
  CHECK(fuse.fizz > 0 && fuse.fizz <= gr::kStrandFizz);
  const uint32_t id = gr::begin_strand(s, fuse, 5);
  for (int i = 0; i <= 72; ++i) gr::lay_strand(s, id, at(0, i / 72.0));
  // A node each `rest_s` of the second, linked, and the one riding on it, laid with the last at
  // birth.
  CHECK(s.added >= 7 && s.added <= 10);
  for (uint32_t i = 1; i < s.added; ++i) {
    CHECK(s.ring[i].prev == i - 1);
    CHECK(s.ring[i].born >= s.ring[i - 1].born);
  }
  // A rocket held still leaves none.
  gr::Strands r;
  gr::reset_strands(r, {.capacity = 256, .flying = 4});
  const uint32_t still = gr::begin_strand(r, rocket(), 5);
  for (int i = 0; i <= 72; ++i) gr::lay_strand(r, still, at(0, i / 72.0));
  CHECK(r.added == 2);
}

TEST(an_ended_strand_takes_no_more) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 2});
  const uint32_t id = gr::begin_strand(s, rocket(), 5);
  CHECK(gr::lay_strand(s, id, at(0, 0)));
  gr::end_strand(s, id);
  CHECK(!gr::lay_strand(s, id, at(1, 0.01)));
  // More begun than there are seats: the longest untouched goes.
  const uint32_t a = gr::begin_strand(s, rocket(), 1), b = gr::begin_strand(s, rocket(), 2);
  gr::lay_strand(s, a, at(0, 1));
  gr::lay_strand(s, b, at(0, 2));
  const uint32_t c = gr::begin_strand(s, rocket(), 3);
  CHECK(c != a && c != b);
  CHECK(!gr::lay_strand(s, a, at(1, 2.01)));
  CHECK(gr::lay_strand(s, b, at(1, 2.01)));
}

TEST(a_line_is_linked_from_end_to_end) {
  gr::Strands s;
  gr::reset_strands(s, {.capacity = 256, .flying = 2});
  gr::lay_line(s, *gr::strand_look("strand.rail"), 9, at(0, 0), at(200, 0));
  CHECK(s.added > 10 && s.added <= 70);
  for (uint32_t i = 1; i < s.added; ++i) CHECK(s.ring[i].prev == i - 1);
  CHECK(std::abs(s.ring[s.added - 1].at[0] - 200) < 1e-3f);
}

TEST(a_bullet_leaves_nothing_in_air_and_bubbles_under_water) {
  const gr::StrandLook& round = *gr::strand_look("strand.pellet");
  CHECK(round.thick == 0 && round.glow_keys == 0 && round.coil_m == 0);
  CHECK(round.bubbles > 0);
}

TEST(a_still_barrel_breathes_and_a_moving_one_leaves_nothing) {
  const gr::StrandLook& wisp = *gr::strand_look("strand.wisp");
  for (const int hz : {30, 240}) {
    for (const double mps : {0.0, 5.0}) {
      gr::Strands s;
      gr::reset_strands(s, {.capacity = 256, .flying = 2});
      const uint32_t id = gr::begin_strand(s, wisp, 5);
      for (int i = 0; i <= hz / 2; ++i) {
        gr::lay_strand(s, id, at(mps * i / hz, 10.0 + double(i) / hz));
      }
      // A node a beat, moving or not, each further up the thread than the last.
      CHECK(s.added == static_cast<uint32_t>(std::ceil(0.5 / wisp.every_s)) + 1);
      for (uint32_t i = 0; i < s.added; ++i) {
        CHECK(i == 0 || s.ring[i].along > s.ring[i - 1].along);
        const float left = gr::strand_stirred(wisp, s.ring[i].drift);
        CHECK(mps > 0 ? left < 0.01f : left > 0.99f);
      }
    }
  }
}

TEST(the_gas_widens_and_rises) {
  gr::GpuStrandNode n{};
  float p[3], q[3];
  gr::strand_place(rocket(), n, 0, p);
  CHECK(std::abs(p[0]) + std::abs(p[1]) + std::abs(p[2]) < 1e-4f);
  gr::strand_place(rocket(), n, 1.5f, q);
  CHECK(q[1] > 0.1f);
  CHECK(gr::strand_width(rocket(), 1) > 3 * gr::strand_width(rocket(), 0));
}
