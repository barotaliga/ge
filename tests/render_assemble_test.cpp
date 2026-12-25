// A figure built from pieces (engine/render/assemble.hpp): nothing of him at age 0 and the plain
// draw once his time is out, his feet before his head and a weapon's grip before its muzzle, only
// ever more of him as he ages, chip by chip; his light up at once and gone when he is whole; the
// triangles his flakes land on taken by their area; and fewer flakes the farther he stands. The
// warp's chips and flakes go to the shaders in one number.
//
// ge:summary Tests for a figure's assembly: its timing, its order, its landing triangles, the count
// ge:keywords test assemble flakes picks chips warp_field warp_cut pack_warp arrival
// ge:skill render testing
#include "render/assemble.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"

namespace {

using namespace ge::render;

// The share of points strewn through a man's box, those `lo` to `hi` m up, drawn at `w`.
double drawn(const MorphWarp& w, double lo, double hi) {
  using ge::core::range;
  ge::core::Rng rng{7};
  int n = 0;
  const int all = 2000;
  for (int i = 0; i < all; ++i) {
    const float p[3] = {static_cast<float>(range(rng, -0.3, 0.3)),
                        static_cast<float>(range(rng, lo, hi)),
                        static_cast<float>(range(rng, -0.3, 0.3))};
    float edge = 0;
    n += warp_cut(w, p, p[0] * w.axis[0] + p[1] * w.axis[1] + p[2] * w.axis[2], &edge);
  }
  return static_cast<double>(n) / all;
}

TEST(a_body_comes_feet_first_and_is_the_plain_draw_when_its_time_is_out) {
  const AssembleLook look;
  CHECK(drawn(assemble_body(look, 0, -0.6f, 0.6f, 3), -0.6, 0.6) == 0);
  CHECK(drawn(assemble_body(look, -1, -0.6f, 0.6f, 3), -0.6, 0.6) == 0);
  double last = 0;
  for (int k = 1; k < 8; ++k) {
    const MorphWarp w = assemble_body(look, look.body_s * k / 8, -0.6f, 0.6f, 3);
    const double all = drawn(w, -0.6, 0.6);
    CHECK_MSG(all >= last, "less of him at " + std::to_string(k) + "/8");
    last = all;
    CHECK(drawn(w, -0.6, -0.3) >= drawn(w, 0.3, 0.6));
  }
  const MorphWarp half = assemble_body(look, look.body_s / 2, -0.6f, 0.6f, 3);
  CHECK(drawn(half, -0.6, -0.3) > 0.8 && drawn(half, 0.3, 0.6) < 0.5);
  const MorphWarp whole = assemble_body(look, look.body_s, -0.6f, 0.6f, 3);
  CHECK(whole.shown == 1 && whole.flakes == 0);
}

TEST(a_weapon_comes_grip_first_in_finer_chips) {
  const AssembleLook look;
  const MorphWarp w = assemble_held(look, look.held_s / 2, -0.2f, 0.6f, 5);
  int back = 0, front = 0;
  for (int i = 0; i < 400; ++i) {
    const float x = 0.001f * static_cast<float>(i);
    const float a[3] = {x, 0, -0.18f}, b[3] = {x, 0, 0.58f};
    float edge = 0;
    back += warp_cut(w, a, -a[2], &edge);
    front += warp_cut(w, b, -b[2], &edge);
  }
  CHECK_MSG(back > front + 100, std::to_string(back) + " at the grip, " + std::to_string(front));
  CHECK(w.chips > assemble_body(look, 0.1, -0.6f, 0.6f, 5).chips);
}

TEST(a_chip_lands_whole) {
  // Points a fraction of a chip apart share their chip's number nearly always.
  const MorphWarp w = assemble_body({}, 0.4, -0.6f, 0.6f, 3);
  int same = 0;
  for (int i = 0; i < 500; ++i) {
    const float x = 0.0011f * static_cast<float>(i);
    const float a[3] = {x, 0, 0}, b[3] = {x + 0.001f, 0, 0};
    same += std::fabs(warp_field(w, a, 0) - warp_field(w, b, 0)) < 1e-6f;
  }
  CHECK_MSG(same > 440 && same < 500, std::to_string(same) + " of 500 pairs in one chip");
}

TEST(the_shaders_get_the_chips_and_the_share_of_flakes_in_one_number) {
  MorphWarp w;
  float out[16];
  pack_warp(w, out);
  CHECK(out[15] == 0);
  w.flakes = 0.5f;
  w.chips = 90;
  pack_warp(w, out);
  CHECK(std::fabs(out[15] - 90.495f) < 1e-4f);
  w.flakes = 1;
  pack_warp(w, out);
  CHECK(std::floor(out[15]) == 90);
}

TEST(his_light_is_up_at_once_and_gone_when_he_is_whole) {
  const AssembleLook look;
  CHECK(assemble_glow(look, 0) == 0 && assemble_glow(look, look.body_s) == 0);
  CHECK(assemble_glow(look, 0.1 * look.body_s) > 0.9f);
  CHECK(assemble_glow(look, 0.9 * look.body_s) < 0.25f);
}

TEST(flakes_land_on_triangles_by_their_area) {
  // One triangle of three times the other's area, and one of none.
  const std::vector<float> p = {0, 0, 0, 3, 0, 0, 0, 1, 0, 1, 0, 0};
  const std::vector<uint32_t> tris = {0, 3, 2, 0, 0, 0, 0, 1, 2};
  std::vector<uint32_t> picks = {77};
  CHECK(flake_picks(p, tris, picks));
  CHECK(picks.size() == kFlakePicks + 1 && picks[0] == 77);
  int small = 0, none = 0;
  for (size_t i = 1; i < picks.size(); ++i) {
    small += picks[i] == 0;
    none += picks[i] == 1;
  }
  CHECK(small == static_cast<int>(kFlakePicks) / 4 && none == 0);
  std::vector<uint32_t> flat;
  CHECK(!flake_picks(p, std::vector<uint32_t>{0, 0, 0}, flat) && flat.empty());
}

TEST(fewer_flakes_the_farther_he_stands_and_none_when_whole) {
  const MorphWarp w = assemble_body({}, 0.4, -0.6f, 0.6f, 3);
  const uint32_t near = flake_count(w, 1, 1.2, kBodyFlakes),
                 far = flake_count(w, 30, 1.2, kBodyFlakes);
  CHECK(near == kBodyFlakes && far < near / 5 && far > 0);
  CHECK(flake_count(MorphWarp{}, 1, 1.2, kBodyFlakes) == 0);
  CHECK(flake_count(assemble_body({}, 0, -0.6f, 0.6f, 3), 1, 1.2, kBodyFlakes) == 0);
}

}  // namespace
