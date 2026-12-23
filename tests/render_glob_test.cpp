// What creatures throw (render/glob.hpp, render/splat.hpp) and what it is made of (render/goo.hpp):
// every look named once and made of a known substance; bodies staged from the eye, far ones first,
// one landed kept only while its drops fall; a landing folded into its record; the ring's clock.
//
// ge:summary Tests of the globs and the splats: looks, staging, a landing's record, its life
// ge:keywords test render glob splat goo looks staging record life on-body
// ge:skill render
#include "render/glob.hpp"

#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/splat.hpp"

namespace r = ge::render;

TEST(every_glob_and_splat_is_made_of_a_known_substance) {
  for (const r::GlobLook& l : r::glob_looks()) {
    CHECK(r::glob_look(l.id) == &l);
    CHECK(r::goo_kind(l.goo) != nullptr);
    CHECK(l.radius_m > 0 && l.grow_s > 0 && l.cools_s > 0);
    // Never more drops in the air than a body has cards for.
    CHECK(l.drops_hz * l.drop_s <= static_cast<float>(r::kGlobDrops) * 1.8f);
  }
  for (const r::SplatLook& l : r::splat_looks()) {
    CHECK(r::splat_look(l.id) == &l);
    CHECK(r::goo_kind(l.goo) != nullptr);
    CHECK(l.radius_m > 0 && l.wet_s > 0 && l.stays_s > 0 && l.cools_s > 0 && l.glow_s > 0);
    CHECK(l.drops <= static_cast<float>(r::kSplatDrops));
  }
  CHECK(r::glob_look("glob.none") == nullptr && r::splat_look("splat.none") == nullptr);
  CHECK(r::goo_index(nullptr) == 0);
}

TEST(a_light_comes_from_where_it_was_told_or_from_over_the_face) {
  const double wall[3] = {0, 0, -1};
  const float none[3] = {0, 0, 0}, side[3] = {0.3f, 0, 0.4f};
  float to[4];
  r::goo_light(none, wall, to);
  CHECK(to[1] > 0.6f && to[2] < 0 && to[3] == 0.55f);
  CHECK(std::abs(to[0] * to[0] + to[1] * to[1] + to[2] * to[2] - 1) < 1e-5f);
  r::goo_light(side, wall, to);
  CHECK(std::abs(to[0] - 0.6f) < 1e-6f && std::abs(to[2] - 0.8f) < 1e-6f && to[3] == 0.5f);
}

TEST(globs_are_staged_from_the_eye_far_ones_first) {
  r::Globs g;
  g.capacity = 3;
  g.staged.reserve(3);
  r::FrameView view;
  view.eye[0] = 100, view.eye[1] = 2, view.eye[2] = -50;
  std::vector<r::Glob> all(5);
  for (size_t i = 0; i < all.size(); ++i) {
    all[i].look = r::glob_look("glob.acid");
    all[i].at[0] = 100;
    all[i].at[1] = 2;
    all[i].at[2] = -50 + 2.0 * static_cast<double>(i);
    all[i].age_s = 0.5f;
  }
  all[0].look = nullptr;
  all[1].gone_s = r::glob_after_s(*all[1].look) + 0.01f;  // its last drop is down
  all[2].gone_s = 0.1f;
  r::stage_globs(g, all, view);
  CHECK(g.count == 3 && g.dropped == 0);
  CHECK(g.staged[0].at[2] == 8 && g.staged[2].at[2] == 4);
  CHECK(g.staged[2].gone == 0.1f);
  g.capacity = 2;
  r::stage_globs(g, all, view);
  CHECK(g.count == 2 && g.dropped == 1);
}

TEST(a_landing_is_one_record_and_none_is_left_standing_on_a_body) {
  r::Splat s;
  s.look = r::splat_look("splat.lava");
  s.scale = 0.5f;
  s.at[0] = 3;
  const r::GpuSplat g = r::splat_record(s);
  CHECK(g.at[0] == 3 && g.flags == 0);
  CHECK(g.radius == s.look->radius_m * 0.5f);
  CHECK(g.life == static_cast<float>(r::splat_life(*s.look)));
  // Nobody said where the light is: from above.
  CHECK(g.to[1] > 0.5f &&
        std::abs(g.to[0] * g.to[0] + g.to[1] * g.to[1] + g.to[2] * g.to[2] - 1) < 1e-5f);
  s.on_body = true;
  const r::GpuSplat b = r::splat_record(s);
  CHECK(b.flags == r::kSplatOnBody && b.life < 2);
}
