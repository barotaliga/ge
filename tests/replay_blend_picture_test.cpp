// A recording's picture between its frames (engine/replay/blend_picture.hpp): players and things
// placed at the picture's time, the rules' snaps counted, the view, and the game's own scene.
//
// ge:summary Tests: the picture between frames, snaps, the view, the scene hooks
// ge:keywords test replay blend picture view scene hooks counts
// ge:skill replay testing
// ge:test tests/replay_blend_picture_test.cpp
#include <cmath>
#include <memory>

#include "check.hpp"
#include "replay/blend_picture.hpp"

namespace gr = ge::replay;

namespace {

gr::BlendFrame frame_at(double time, float x, float yaw = 0) {
  gr::BlendFrame f;
  f.time = time;
  f.level = 1;
  f.watched = 0;
  f.fov = 90;
  f.view_height = 22;
  gr::BlendPlayer p;
  p.present = true;
  p.place = {x, 0, 0};
  p.angles = {0, yaw, 0};
  f.players = {p};
  gr::BlendThing t;
  t.present = true;
  t.model = 2;
  t.place = {0, x, 0};
  f.things = {gr::BlendThing{}, t};
  f.view_angles = {0, yaw, 0};
  return f;
}

// Two frames 0.1 s apart, curve off unless asked.
struct Scene {
  gr::FrameRing ring;
  gr::ThingStrides strides;
  gr::BlendSettings settings;
  Scene(gr::BlendFrame a, gr::BlendFrame b) {
    settings.curve = false;
    settings.strides = false;
    ring.push(std::move(a), false);
    ring.push(std::move(b), false);
  }
  gr::BlendFrame at(double time, gr::BlendCounts* counts = nullptr,
                    const gr::SceneHooks& hooks = {}) const {
    return gr::picture_at(ring, strides, time, settings, hooks, counts);
  }
};

bool near(float a, float b) { return std::abs(a - b) < 1e-4f; }

}  // namespace

TEST(a_player_is_placed_between_the_frames) {
  const Scene s(frame_at(1.0, 0), frame_at(1.1, 40));
  CHECK(near(s.at(1.025).players[0].place[0], 10));
}

TEST(angles_meet_the_short_way) {
  const Scene s(frame_at(1.0, 0, 350), frame_at(1.1, 0, 10));
  CHECK(near(s.at(1.05).players[0].angles[1], 360));
}

TEST(a_view_the_server_set_keeps_the_newer_angles) {
  gr::BlendFrame b = frame_at(1.1, 0, 90);
  b.players[0].view_set = true;
  const Scene s(frame_at(1.0, 0, 0), b);
  CHECK(s.at(1.05).players[0].angles[1] == 90);
}

TEST(a_player_too_far_is_snapped_and_counted) {
  const Scene s(frame_at(1.0, 0), frame_at(1.1, 400));
  gr::BlendCounts counts;
  CHECK(s.at(1.05, &counts).players[0].place[0] == 400);
  CHECK(counts.players_snapped == 1);
  CHECK(counts.things_snapped == 1);
  CHECK(near(counts.fraction, 0.5f));
}

TEST(things_are_placed_between_the_frames) {
  const Scene s(frame_at(1.0, 0), frame_at(1.1, 40));
  CHECK(near(s.at(1.075).things[1].place[1], 30));
}

TEST(the_eye_follows_the_followed_player_and_the_fov_goes_straight) {
  gr::BlendFrame b = frame_at(1.1, 40);
  b.fov = 110;
  const Scene s(frame_at(1.0, 0), b);
  const gr::BlendFrame pic = s.at(1.05);
  CHECK(near(pic.eye[0], 20) && near(pic.eye[2], 22));
  CHECK(near(pic.fov, 100));
}

TEST(nothing_of_the_view_moves_at_an_intermission) {
  gr::BlendFrame b = frame_at(1.1, 40, 90);
  b.intermission = true;
  b.eye = {1, 2, 3};
  const Scene s(frame_at(1.0, 0), b);
  const gr::BlendFrame pic = s.at(1.05);
  CHECK(pic.eye[0] == 1 && pic.view_angles[1] == 90);
}

TEST(a_new_followed_player_cuts_the_view) {
  gr::BlendFrame b = frame_at(1.1, 40, 90);
  b.watched = 1;
  const Scene s(frame_at(1.0, 0), b);
  CHECK(s.at(1.05).view_angles[1] == 90);
}

TEST(the_curve_meets_the_frames_and_keeps_a_steady_line_straight) {
  Scene s(frame_at(1.0, 0), frame_at(1.1, 10));
  s.settings.curve = true;
  s.ring.push(frame_at(1.2, 20), false);
  s.ring.peek(frame_at(1.3, 30), true);
  CHECK(near(s.at(1.15).players[0].place[0], 15));
  CHECK(near(s.at(1.1).players[0].place[0], 10));
}

TEST(the_games_scene_is_drawn_between_and_carried_past) {
  gr::BlendFrame a = frame_at(1.0, 0), b = frame_at(1.1, 0);
  a.extra = std::make_shared<int>(1);
  b.extra = std::make_shared<int>(2);
  const Scene s(a, b);
  float seen_f = -1;
  double seen_past = -1;
  gr::SceneHooks hooks;
  hooks.between = [&](const gr::SceneSpan&, float f, std::shared_ptr<const void>&) { seen_f = f; };
  hooks.carry = [&](const gr::BlendFrame&, double past, std::shared_ptr<const void>&) {
    seen_past = past;
  };
  s.at(1.05, nullptr, hooks);
  CHECK(near(seen_f, 0.5f));
  s.at(1.15, nullptr, hooks);
  CHECK(std::abs(seen_past - 0.05) < 1e-9);
}

TEST(a_picture_is_a_copy_of_the_newer_frame) {
  const Scene s(frame_at(1.0, 0), frame_at(1.1, 40));
  s.at(1.05);
  CHECK(s.ring.newer()->players[0].place[0] == 40);
}
