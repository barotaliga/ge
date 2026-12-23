// engine/detail/wading.hpp: rings come while the surface lies between a body's soles and its head,
// one at the first step in, one for each so far waded and one now and then in one place; a ring
// grows, thins out and goes; the pool gives up its oldest; the ring that stays follows its body and
// swells on the clock, for no more bodies than the law says; a clock gone back starts anew. The
// left rings' squares of a zigzag are held bit for bit by tests/golden/detail_wading.txt.
//
// ge:summary Test: who wades, the rings left and the one that stays, the pool's reuse; golden
// ge:keywords test detail wade wading ripple ring water swell pool golden
// ge:skill detail testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "detail/wading.hpp"
#include "detail_support.hpp"

namespace {

namespace gd = ge::detail;

bool close_to(double got, double want, double off) { return std::fabs(got - want) <= off; }

// A pool of water a metre deep over x > 0.
bool pond(const void*, const gd::Vec3& head, const gd::Vec3& soles, double* y) {
  *y = 1;
  return soles.x > 0 && soles.y < 1 && head.y > 1;
}
constexpr gd::WadeWater kPond{nullptr, pond};

gd::Wader at(double x, double z = 0, double soles = 0, uint64_t key = 1) {
  return {key, {x, soles, z}, {x, soles + 1.7, z}};
}
void step(gd::WadeRings& r, const gd::WadeLaw& law, const gd::Wader& w, double now) {
  gd::step_wading(r, law, kPond, {&w, 1}, now);
}
std::vector<gd::WadeQuad> quads(const gd::WadeRings& r, const gd::WadeLaw& law) {
  std::vector<gd::WadeQuad> q;
  gd::wade_quads(r, law, q);
  return q;
}

}  // namespace

TEST(dry_or_under_there_is_no_ring_and_between_soles_and_head_there_is_one) {
  const gd::WadeLaw law;
  gd::WadeRings r;
  gd::reset_wading(r);
  step(r, law, at(-1), 0.1);
  CHECK(quads(r, law).empty());
  step(r, law, at(1, 0, -2), 0.2);  // under
  CHECK(quads(r, law).empty());
  step(r, law, at(1), 0.3);
  const auto q = quads(r, law);
  CHECK(q.size() == 1);
  if (q.size() == 1) {
    CHECK_BITS(q[0].at.y, 1.0);
    CHECK_BITS(q[0].half_m, law.left.from_m);
    CHECK_BITS(q[0].cover, law.left.cover);
  }
}

TEST(a_wader_leaves_a_ring_for_each_so_far_waded_and_now_and_then_while_it_stands) {
  gd::WadeLaw law;
  law.left.life_s = 100;
  gd::WadeRings r;
  gd::reset_wading(r);
  for (int k = 0; k <= 80; ++k) step(r, law, at(1 + k * 0.03125), k * 0.0625);  // 2.5 m in 5 s
  CHECK(quads(r, law).size() == 6);
  gd::reset_wading(r);
  for (int k = 0; k <= 80; ++k) step(r, law, at(1), k * 0.0625);  // 5 s in one place
  CHECK(quads(r, law).size() == 4);
}

TEST(a_left_ring_stays_where_it_was_made_grows_thins_out_and_goes) {
  const gd::WadeLaw law;
  gd::WadeRings r;
  gd::reset_wading(r);
  step(r, law, at(1), 0);
  double half = 0, cover = 1;
  for (int k = 1; 0.25 * k < law.left.life_s; ++k) {
    const double t = 0.25 * k;
    gd::step_wading(r, law, kPond, {}, t);
    const auto q = quads(r, law);
    CHECK(q.size() == 1);
    if (q.size() != 1) return;
    CHECK(q[0].at.x == 1 && q[0].half_m > half && q[0].cover < cover);
    half = q[0].half_m;
    cover = q[0].cover;
  }
  CHECK(cover < 0.01);
  gd::step_wading(r, law, kPond, {}, law.left.life_s);
  CHECK(quads(r, law).empty());
}

TEST(a_full_pool_gives_up_its_oldest_ring_and_one_of_no_size_holds_none) {
  gd::WadeLaw law;
  law.left.life_s = 100;
  gd::WadeRings r;
  gd::reset_wading(r, 3);
  for (int k = 0; k < 6; ++k) step(r, law, at(1 + k), k);
  auto q = quads(r, law);
  CHECK(q.size() == 3);
  for (const gd::WadeQuad& ring : q) CHECK(ring.at.x >= 4);
  gd::reset_wading(r, 0);
  step(r, law, at(1), 0);
  CHECK(quads(r, law).empty());
}

TEST(the_ring_that_stays_follows_its_body_swells_on_the_clock_and_is_held_to_the_laws_most) {
  gd::WadeLaw law;
  law.left.life_s = 0;
  law.with = {0.8, {1, 0.2, 5, 0}, {0.3, 0.3, 5, 0}, 0.9, 2};
  gd::WadeRings r;
  gd::reset_wading(r);
  const std::vector<gd::Wader> four{at(1, 0, 0, 1), at(-1, 0, 0, 2), at(2, 0, 0, 3),
                                    at(3, 0, 0, 4)};
  gd::step_wading(r, law, kPond, four, 1.25);
  const auto q = quads(r, law);
  CHECK(q.size() == 2);
  if (q.size() == 2) {
    CHECK(q[0].stays && q[0].at.x == 1 && q[1].at.x == 2);
    CHECK(close_to(q[0].picture, 1.2, 1e-9));
    CHECK(close_to(q[0].light, 0.6, 1e-9));
  }
  step(r, law, at(1.5), 2);
  CHECK(quads(r, law).size() == 1);
  CHECK(quads(r, law)[0].at.x == 1.5);
}

TEST(a_law_that_asks_for_neither_draws_nothing_and_a_clock_gone_back_starts_anew) {
  gd::WadeLaw none;
  none.left.life_s = 0;
  gd::WadeRings r;
  gd::reset_wading(r);
  step(r, none, at(1), 1);
  CHECK(quads(r, none).empty());
  const gd::WadeLaw law;
  gd::reset_wading(r);
  for (int k = 0; k < 4; ++k) step(r, law, at(1 + k), 50 + k * 0.1);
  step(r, law, at(1), 3);
  CHECK(quads(r, law).size() == 1);
}

TEST(a_rings_picture_is_nothing_at_its_squares_edge_and_its_middle_and_differs_by_variant) {
  double most = 0, apart = 0;
  for (int k = 0; k < 64; ++k) {
    const double a = k * ge::core::kTau / 64;
    const double x = ge::core::libm::cos(a), y = ge::core::libm::sin(a);
    CHECK_BITS(gd::ring_mask(1, 0.5 + 0.5 * x, 0.5 + 0.5 * y), 0.0);
    const double one = gd::ring_mask(1, 0.5 + 0.43 * x, 0.5 + 0.43 * y);
    most = std::max(most, one);
    apart = std::max(apart, std::fabs(one - gd::ring_mask(2, 0.5 + 0.43 * x, 0.5 + 0.43 * y)));
  }
  CHECK_BITS(gd::ring_mask(1, 0.5, 0.5), 0.0);
  CHECK(most > 0.6 && apart > 0.1);
}

TEST(a_zigzags_rings_hold_their_bits) {
  const gd::WadeLaw law;
  gd::WadeRings r;
  gd::reset_wading(r, 8);
  std::vector<std::vector<uint64_t>> got;
  for (int k = 0; k <= 240; ++k) {
    const double t = k / 60.0;
    step(r, law, at(0.2 + 1.1 * t, 0.6 * ge::core::libm::sin(3 * t)), t);
    if (k % 30 != 0) continue;
    ge::test::BitsHash h;
    const auto q = quads(r, law);
    for (const gd::WadeQuad& ring : q) {
      h.add(ring.at);
      h.add(ring.half_m);
      h.add(ring.cover);
      h.add(gd::ring_mask(ring.variant, 0.93, 0.5));
    }
    got.push_back({q.size(), h.h});
  }
  ge::test::check_golden("tests/golden/detail_wading.txt", got,
                         "every half second: rings, their squares' hash (detail_wading_test)",
                         "rewrite with GE_GOLDEN_WRITE=1 on the release build and say why in the "
                         "PR (skill: detail)");
}
