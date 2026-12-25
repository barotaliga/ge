// WHICH WATER GETS PICTURES (render/water_views.hpp), on the CPU: the share of the screen a surface
// covers, and the choice between frames. A flooded tunnel's roof, whose box is nearest the eye and
// which never shows, takes nothing from the pool ahead; a level keeps its pictures until another is
// clearly larger; two levels in view have one set each; a picture that comes to a surface already
// on the screen fades in, and one that enters with it is whole at once; bodies of one level that
// lie together read one view up. And the water an eye looks through (render/underwater.hpp's
// `under_waters`) changes smoothly from a dark tunnel into the bright pool it opens into.
//
// ge:summary Tests of the choice of a frame's water views: area on screen, sets, fades, hidden tops
// ge:keywords test render water under_waters water-views choose_water_views water_on_screen
// ge:keywords fade tunnel joined
// ge:skill render water
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "render/water_views.hpp"

namespace r = ge::render;

namespace {

double share_at(const r::WaterChoice& c, double level) {
  for (const auto& s : c.sets)
    if (s.pick.body >= 0 && std::fabs(s.level - level) < 0.01) return s.pick.share;
  return 0;
}

}  // namespace

TEST(a_surface_covers_the_share_of_the_screen_it_is_drawn_on) {
  r::FrameView view;
  view.eye[1] = 2;
  view.pitch = -1.5707;  // straight down: 90 degrees across at 2 m is 4 m
  view.fov_y = 1.5707963;
  const r::CameraMatrices cam = r::camera_matrices(view, 1.0);
  const double all[4] = {-50, -50, 50, 50}, quarter[4] = {-1, -1, 1, 1}, off[4] = {20, 20, 22, 22};
  CHECK(std::fabs(r::water_on_screen(cam, view.eye, all, 0) - 1) < 1e-3);
  CHECK(std::fabs(r::water_on_screen(cam, view.eye, quarter, 0) - 0.25) < 1e-3);
  CHECK(r::water_on_screen(cam, view.eye, off, 0) == 0);
  view.pitch = 1.5;  // behind the eye
  const r::CameraMatrices up = r::camera_matrices(view, 1.0);
  CHECK(r::water_on_screen(up, view.eye, quarter, 0) < 1e-6);
}

TEST(a_roof_that_never_shows_takes_no_picture_from_the_pool_ahead) {
  r::WaterChoice c;
  // The tunnel's roof fills half the screen and shows no pixel; the pool grows as it is neared.
  for (int step = 0; step < 60; ++step) {
    const std::vector<r::WaterFace> faces = {{-10.75, 0.5, false, 3, true},
                                             {-10.5, 0.02 + 0.005 * step, true, 7, true}};
    r::choose_water_views(c, faces, 1.0 / 60, step == 0);
    CHECK(share_at(c, -10.5) == 1);
    CHECK(share_at(c, -10.75) == 0);
    CHECK(c.sets[1].pick.body == -1);
  }
}

TEST(two_levels_in_view_have_a_set_each_and_a_third_waits_for_a_clear_lead) {
  r::WaterChoice c;
  std::vector<r::WaterFace> faces = {{0, 0.3, true, 0, false}, {1, 0.2, true, 1, false}};
  r::choose_water_views(c, faces, 0, true);
  CHECK(share_at(c, 0) == 1);
  CHECK(share_at(c, 1) == 1);
  faces.push_back({2, 0.22, true, 2, false});  // a little larger than the second: not enough
  for (int i = 0; i < 30; ++i) r::choose_water_views(c, faces, 1.0 / 60, false);
  CHECK(share_at(c, 1) == 1);
  CHECK(share_at(c, 2) == 0);
  faces[2].area = 0.5;  // clearly: the smallest goes, a frame's share at a time, then it comes
  double was[2] = {1, 0};
  for (int i = 0; i < 60; ++i) {
    r::choose_water_views(c, faces, 1.0 / 60, false);
    const double now[2] = {share_at(c, 1), share_at(c, 2)};
    for (int k = 0; k < 2; ++k) CHECK(std::fabs(now[k] - was[k]) < 0.06);
    CHECK(now[0] == 0 || now[1] == 0);  // one set between them
    was[0] = now[0];
    was[1] = now[1];
  }
  CHECK(share_at(c, 0) == 1);
  CHECK(share_at(c, 1) == 0);
  CHECK(share_at(c, 2) == 1);
}

TEST(a_picture_fades_in_only_on_a_surface_that_was_seen_without_it) {
  r::WaterChoice c;
  std::vector<r::WaterFace> faces = {{0, 0.3, true, 0, false}, {1, 0.004, true, 1, false}};
  r::choose_water_views(c, faces, 0, true);
  for (int i = 0; i < 30; ++i) r::choose_water_views(c, faces, 1.0 / 60, false);
  CHECK(share_at(c, 1) == 0);  // too small to be worth a second pass
  faces[1].area = 0.05;
  r::choose_water_views(c, faces, 1.0 / 60, false);
  CHECK(share_at(c, 1) > 0);
  CHECK(share_at(c, 1) < 0.1);
  // Out of view and back with a turn of the head: it enters whole.
  r::choose_water_views(c, std::vector<r::WaterFace>{faces[0]}, 1.0 / 60, false);
  CHECK(share_at(c, 1) == 0);
  r::choose_water_views(c, faces, 1.0 / 60, false);
  CHECK(share_at(c, 1) == 1);
}

namespace {

r::Water::Slot top(double level, float x0, float x1, float room) {
  r::Water::Slot s;
  s.staged.info[0] = static_cast<float>(level);
  const float box[4] = {x0, 0, x1, 10};
  std::copy(box, box + 4, s.staged.box);
  s.staged.emission[3] = room;
  s.under = true;
  return s;
}

}  // namespace

TEST(bodies_of_a_level_that_lie_together_share_its_pictures) {
  r::Water water;
  water.bodies = {top(0, 0, 5, 0), top(0, 5, 9, 0), top(0, 40, 50, 0), top(1, 0, 5, 0)};
  for (int k = 0; k < 2; ++k) {
    r::WaterViews& v = water.views[static_cast<size_t>(k)];
    v.body = 3 * k;
    v.level = k;
    v.below = v.has_mirror = v.has_up = true;
  }
  for (const int body : {0, 1, 2}) CHECK(r::water_view_set(water, body, false) == 0);
  CHECK(r::water_view_set(water, 1, true) == 0);
  CHECK(r::water_view_set(water, 2, true) == -1);  // another room's: the world over it is not this
  CHECK(r::water_view_set(water, 3, false) == 1);
}

TEST(the_water_round_an_eye_changes_smoothly_from_one_body_into_the_next) {
  r::Water water;
  water.bodies = {top(-0.25, 0, 10, 0.1f), top(0, 9.9f, 20, 1)};
  double last = 0;
  for (int step = 0; step <= 200; ++step) {
    const double eye[3] = {0.1 * step, -1, 5};
    water.eye_under = eye[0] < 10 ? 0 : 1;
    const double room = r::under_waters(water, eye).room[0];
    if (step > 0) CHECK(room >= last - 1e-9 && room - last < 0.06);
    last = room;
  }
  CHECK(last > 0.95);
}

TEST(a_shaft_past_a_lower_pools_level_takes_its_water_in_softly) {
  r::Water water;
  water.bodies = {top(10, 0, 4, 0.1f), top(0, 4.5f, 20, 1)};
  double last = 0;
  for (int step = 0; step <= 300; ++step) {
    const double eye[3] = {3.9, 3 - 0.02 * step, 5};
    water.eye_under = 0;
    water.bodies[0].under = true;
    water.bodies[1].under = eye[1] < 0;
    const double room = r::under_waters(water, eye).room[0];
    if (step > 0) CHECK(room >= last - 1e-9 && room - last < 0.03);
    last = room;
  }
  CHECK(last > 0.4);
}

TEST(a_drowned_passage_with_no_surface_of_its_own_is_in_the_nearest_water) {
  r::Water water;
  water.bodies = {top(10, 0, 4, 0.1f), top(0, 6, 20, 1), top(-5, 4, 6, 1)};
  const double passage[3] = {5.2, -1, 5}, air[3] = {5.2, 11, 5};
  CHECK(r::water_body_round(water, passage, r::kEyeInWater) == 1);
  CHECK(r::water_body_round(water, passage, -1) == -1);
  CHECK(r::water_body_round(water, air, r::kEyeInWater) == -1);
  water.bodies[1].floor = 8;  // its water ends far over the passage
  CHECK(r::water_body_round(water, passage, r::kEyeInWater) == 0);
}

TEST(the_depth_the_light_came_through_changes_softly_where_a_high_pool_meets_a_low_one) {
  r::Water water;
  // The high pool's box covers the passage; the low pool begins at 14.
  water.bodies = {top(21, 0, 28, 1), top(12, 14, 21, 1)};
  double last = 0;
  for (int step = 0; step <= 100; ++step) {
    const double eye[3] = {9 + 0.1 * step, 10, 5};
    water.eye_under = eye[0] < 14 ? 0 : 1;
    const double depth = r::under_waters(water, eye).depth;
    if (step > 0) CHECK(depth <= last + 1e-6 && last - depth < 0.35);
    last = depth;
  }
  CHECK(std::fabs(last - 6.5) < 1e-6);  // in both boxes: midway
}
