// engine/detail/shades.hpp: a shade pales with height under its cap and with distance; a figure's
// near and far blots cross over with no gap; on the test hall's floor a blot is its whole square,
// on its steps each step is darkened by its own height and nothing is laid twice, on a wall or
// under a step; a jump past the reach leaves none; the nearest bodies are laid first and what does
// not fit is left out whole; one ground can hold for a whole body. A walk up the steps is held bit
// for bit by tests/golden/detail_shades.txt.
//
// ge:summary Test: shades pale by height and distance, lie on steps once, keep a budget; golden
// ge:keywords test detail shade shadow blob stairs height distance crossfade budget golden
// ge:skill detail testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "core/math.hpp"
#include "detail/shades.hpp"
#include "detail/solid.hpp"
#include "detail/test_hall.hpp"
#include "detail_support.hpp"

namespace {

namespace gd = ge::detail;

bool close_to(double got, double want, double off) { return std::fabs(got - want) <= off; }

struct Hall {
  gd::TriMesh mesh;
  gd::Receivers receivers;
  gd::ShadeReceivers under;
  gd::ShadeWorld world;
  Hall() {
    for (const gd::Solid& s : gd::test_hall().solids) gd::triangulate(s, gd::polygons_of(s), mesh);
    receivers = gd::bin_receivers(mesh);
    under.receivers = &receivers;
    world = gd::receivers_world(under);
  }
};
Hall& hall() {
  static Hall h;
  return h;
}

// A law of one round kind seen at any distance.
gd::ShadeLaw one_kind(double half_m) {
  gd::ShadeLaw law;
  law.kinds = {{half_m, 0.5, 0.1, 1.0, {}, false}};
  return law;
}

gd::Shades laid(const gd::ShadeLaw& law, std::vector<gd::ShadePart> parts, bool one_ground = false,
                gd::Vec3 eye = {0, 1.6, 0}) {
  gd::Shades out;
  const gd::ShadeBody body{parts[0].at, parts, one_ground};
  gd::lay_shades(out, law, hall().world, eye, {&body, 1});
  return out;
}

double plan_area(const gd::Shades& s) {
  double sum = 0;
  for (size_t k = 0; k + 2 < s.verts.size(); k += 3) {
    const gd::Vec3 a = gd::sub(s.verts[k + 1].pos, s.verts[k].pos);
    const gd::Vec3 b = gd::sub(s.verts[k + 2].pos, s.verts[k].pos);
    sum += std::fabs(a.x * b.z - a.z * b.x) / 2;
  }
  return sum;
}

}  // namespace

TEST(a_shade_keeps_its_cap_for_a_while_then_pales_in_a_straight_line_with_height_to_nothing) {
  const gd::ShadeKind k{0.4, 0.5, 0.1, 1.0, {}, false};
  CHECK_BITS(gd::shade_strength(k, 0, 3), 0.5);
  CHECK_BITS(gd::shade_strength(k, 0.6, 3), 0.5);
  CHECK(close_to(gd::shade_strength(k, 0.85, 3), 0.25, 1e-12));
  CHECK_BITS(gd::shade_strength(k, 1.2, 3), 0.0);
}

TEST(a_figures_near_and_far_shades_cross_over_one_or_the_other_is_always_seen_until_far_off) {
  const gd::ShadeLaw law = gd::figure_shades();
  double before = -1;
  for (int k = 0; k < 104; ++k) {
    const double away = 0.25 * k;
    const double both = gd::shade_strength(law.kinds[gd::kTrunkShade], 0, away) / 0.4 +
                        gd::shade_strength(law.kinds[gd::kFarShade], 0, away) / 0.5;
    CHECK(close_to(both, 1, 1e-9));
    if (before >= 0) CHECK(std::fabs(both - before) < 0.05);
    before = both;
  }
  CHECK_BITS(gd::shade_strength(law.kinds[gd::kFarShade], 0, 40), 0.0);
}

TEST(on_a_flat_floor_the_whole_square_is_laid_evenly_dark_its_mask_across_it) {
  const gd::Shades s = laid(one_kind(0.5), {{{1, 0.3, 3}, 0.6, 0, 1, 1}});
  CHECK(s.laid.size() == 1);
  CHECK(close_to(plan_area(s), 1.0, 1e-9));
  double lo = 1, hi = 0;
  for (const gd::ShadeVertex& v : s.verts) {
    CHECK(close_to(v.pos.y, 0.001, 1e-12));
    CHECK(close_to(v.dark, 0.5, 1e-12));
    lo = std::min({lo, v.u, v.v});
    hi = std::max({hi, v.u, v.v});
  }
  CHECK(close_to(lo, 0, 1e-9));
  CHECK(close_to(hi, 1, 1e-9));
}

TEST(the_mask_turns_with_its_part_v_runs_from_its_front_to_its_back) {
  // Turned a quarter clockwise, ahead is +x.
  const gd::Shades s = laid(one_kind(0.5), {{{1, 0.3, 3}, ge::core::kPi / 2, 0, 1, 1}});
  for (const gd::ShadeVertex& v : s.verts) CHECK(close_to(v.v, 0.5 - (v.pos.x - 1), 1e-9));
}

TEST(on_the_steps_each_step_is_laid_once_the_lower_ones_paler_and_no_wall_is_climbed) {
  // Over the second step's nose, so on two steps and the floor before them.
  const gd::Vec3 from{3.84, 0.9, 9};
  const gd::Shades s = laid(one_kind(0.35), {{from, 0, 0, 1, 1}});
  const double dark[3] = {0.2, 0.4, 0.5};  // floor, first step, second
  for (const gd::ShadeVertex& v : s.verts) {
    const int step = static_cast<int>(std::lround((v.pos.y - 0.001) / 0.2));
    CHECK(step >= 0 && step <= 2 && close_to(v.pos.y, step * 0.2 + 0.001, 1e-9));
    if (step >= 0 && step <= 2) CHECK(close_to(v.dark, dark[step], 1e-9));
  }
  // Every open spot under the blot carries one triangle at its own height.
  gd::ReceiverScratch scratch;
  for (int i = 0; i < 20; ++i) {
    for (int j = 0; j < 20; ++j) {
      const gd::Vec3 p{from.x - 0.33 + i * 0.03377, 0.9, from.z - 0.31 + j * 0.03411};
      const gd::Hit h = gd::raycast(hall().receivers, p, {0, -1, 0}, 2, scratch);
      int over = 0;
      for (size_t k = 0; k + 2 < s.verts.size(); k += 3) {
        if (!close_to(s.verts[k].pos.y, h.at.y + 0.001, 1e-6)) continue;
        int left = 0;
        for (size_t c = 0; c < 3; ++c) {
          const gd::Vec3& a = s.verts[k + c].pos;
          const gd::Vec3& b = s.verts[k + (c + 1) % 3].pos;
          left += (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x) > 0 ? 1 : 0;
        }
        over += left == 0 || left == 3 ? 1 : 0;
      }
      CHECK(over == 1);
    }
  }
}

TEST(a_body_too_high_over_its_ground_or_over_none_has_no_shade) {
  CHECK(laid(one_kind(0.4), {{{1, 1.2, 3}, 0, 0, 1, 1}}).verts.empty());
  CHECK(laid(one_kind(0.4), {{{1, 3.5, 3}, 0, 0, 1, 1}}).verts.empty());
  CHECK(laid(one_kind(0.4), {{{50, 0.1, 3}, 0, 0, 1, 1}}).verts.empty());
}

TEST(one_ground_for_the_body_holds_for_a_part_that_stands_over_another) {
  // The trunk over the floor, a foot out over the first step.
  const std::vector<gd::ShadePart> parts{{{3.3, 0.1, 9}, 0, 0, 1, 1},
                                         {{3.75, 1.25, 9}, 0, 0, 1, 1}};
  CHECK(laid(one_kind(0.1), parts, false).laid.size() == 2);  // 1.05 over its own step
  CHECK(laid(one_kind(0.1), parts, true).laid.size() == 1);   // 1.25 over the floor: gone
}

TEST(the_nearest_bodies_are_laid_first_and_what_does_not_fit_is_left_out_whole) {
  gd::ShadeLaw law = one_kind(0.3);
  std::vector<gd::ShadePart> parts;
  std::vector<gd::ShadeBody> bodies;
  parts.reserve(6);
  bodies.reserve(6);
  for (int k = 0; k < 6; ++k) parts.push_back({{1, 0.1, 6.0 - k}, 0, 0, 1, 1});
  for (const gd::ShadePart& p : parts) bodies.push_back({p.at, {&p, 1}, false});
  gd::Shades all, some;
  gd::lay_shades(all, law, hall().world, {1, 1, 0}, bodies);
  CHECK(all.laid.size() == 6);
  CHECK(all.laid[0].body == 5 && all.laid[5].body == 0);
  law.most_verts = all.laid[3].start + 1;
  gd::lay_shades(some, law, hall().world, {1, 1, 0}, bodies);
  CHECK(some.laid.size() + some.left_out == 6);
  CHECK(some.laid.size() >= 3 && some.left_out >= 1);
  CHECK(some.verts.size() <= law.most_verts);
  for (size_t k = 0; k < 3; ++k) CHECK(some.laid[k].body == all.laid[k].body);
}

TEST(a_blot_fades_to_nothing_at_its_squares_edge_a_foots_is_longer_than_wide) {
  for (const bool foot : {false, true}) {
    CHECK_BITS(gd::shade_mask(foot, 0.5, 0.5), 1.0);
    for (int k = 0; k <= 8; ++k) {
      const double t = 0.125 * k;
      CHECK_BITS(gd::shade_mask(foot, t, 0), 0.0);
      CHECK_BITS(gd::shade_mask(foot, 0, t), 0.0);
    }
  }
  CHECK(gd::shade_mask(true, 0.5, 0.8) > gd::shade_mask(true, 0.8, 0.5));
}

TEST(a_walk_up_the_steps_holds_its_bits) {
  const gd::ShadeLaw law = gd::figure_shades();
  std::vector<std::vector<uint64_t>> got;
  for (int k = 0; k < 8; ++k) {
    const double x = 3.0 + 0.3 * k, up = x < 3.6 ? 0 : x < 3.9 ? 0.2 : x < 4.2 ? 0.4 : 0.6;
    const std::vector<gd::ShadePart> parts{{{x + 0.15, up + 0.1, 8.9}, 1.4, gd::kFootShade, 1, 1},
                                           {{x - 0.15, up + 0.12, 9.1}, 1.7, gd::kFootShade, 1, 1},
                                           {{x, up + 1.0, 9}, 1.5, gd::kTrunkShade, 1, 1},
                                           {{x, up + 0.6, 9}, 1.5, gd::kFarShade, 1, 1}};
    const gd::Shades s = laid(law, parts, false, {x - 2 - k, 1.6, 5});
    ge::test::BitsHash h;
    for (const gd::ShadeVertex& v : s.verts) {
      h.add(v.pos);
      h.add(v.u);
      h.add(v.v);
      h.add(v.dark);
    }
    got.push_back({s.laid.size(), s.verts.size(), h.h});
  }
  ge::test::check_golden("tests/golden/detail_shades.txt", got,
                         "per place on the steps: blots, vertices, their hash (detail_shades_test)",
                         "rewrite with GE_GOLDEN_WRITE=1 on the release build and say why in the "
                         "PR (skill: detail)");
}
