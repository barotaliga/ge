// A demo drawn between its frames (games/shooters_edge/client/demos/demo_lerp.hpp): angles the
// shortest way round, each rule that draws a player or an entity at the newer frame (a teleport, a
// respawn, the first gibbed frame, another model, a gap), and a written multiview match played in
// the window's paced run: the walker drawn on his straight line at the clock's time, evenly spaced
// between the recording's frames, the teleporter not dragged across the map, the eye riding the
// tracked player's drawn origin, `demo_lerp 0` drawing each frame as read, and a single-player
// recording's walking monster gliding over its strides; the player's velocity drawn between; a
// client's recording's coarse stamps evened by the steady clock and its players drawn on their
// own clocks.
//
// ge:summary Tests: a demo drawn between its frames, the snapping rules, the paced run smooth
// ge:keywords test demo lerp interpolation smooth teleport respawn gib shortest-angle playdemo
// ge:skill shooter testing
// ge:test tests/shooters_edge_demo_lerp_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

namespace {

bool near(float a, float b, float tol = 1e-3f) { return std::fabs(a - b) <= tol; }

cl::DemoEntity body(sh::Vec3f at) {
  cl::DemoEntity e;
  e.origin = at;
  e.model = 1;
  e.present = true;
  return e;
}

// Four players for 2 s at 20 frames a second: slot 0 walks +x 16 units a frame (320 u/s), slot 1
// stands, slot 2 walks and is teleported 1000 units at frame 20, slot 3 dies at frame 10 and comes
// back 400 units away at frame 30.
cl::MatchScript walk_match() {
  cl::MatchScript m;
  m.frame_s = 0.05f;
  m.frames = 40;
  m.players.resize(4);
  const char* names[] = {"walker", "stander", "porter", "dier"};
  for (int k = 0; k < 4; k++) m.players[static_cast<size_t>(k)].name = names[k];
  for (int f = 0; f < m.frames; f++) {
    const float x = static_cast<float>(f) * 16;
    m.players[0].origins.push_back({x, 0, 24});
    m.players[1].origins.push_back({0, 256, 24});
    m.players[2].origins.push_back({f < 20 ? x : 1000 + x, -256, 24});
    m.players[3].origins.push_back({f < 30 ? 64.0f : 464.0f, 512, 24});
    m.players[3].health.push_back(f >= 10 && f < 30 ? 0 : 100);
  }
  return m;
}

cl::Timedemo opened(bool smooth) {
  cl::Timedemo t;
  std::string error;
  const bool ok = cl::open_demo(cl::write_multiview_match(walk_match()), t.demo, error);
  CHECK_MSG(ok, error.c_str());
  t.start = t.demo;
  t.active = true;
  t.paced = true;
  t.smooth = smooth;
  t.demo.track = 0;
  return t;
}

}  // namespace

TEST(angles_turn_the_shortest_way_round) {
  CHECK(near(cl::lerp_angle(350, 10, 0.5f), 360));
  CHECK(near(cl::lerp_angle(10, 350, 0.5f), 0));
  CHECK(near(cl::lerp_angle(0, 90, 0.25f), 22.5f));
  CHECK(near(cl::lerp_angle(-170, 170, 0.5f), -180));
  CHECK(near(cl::lerp_angle(0, 720 + 30, 1), 30));  // whole turns are not turned through
  CHECK(near(cl::lerp_angle(0, 180, 0.5f), -90));   // exactly opposite: the other way round
}

TEST(a_player_is_drawn_between_unless_a_rule_snaps_him) {
  cl::DemoEntity out;
  cl::DemoEntity a = body({0, 0, 0}), b = body({100, 0, 0});
  a.angles = {0, 350, 0};
  b.angles = {0, 10, 0};
  CHECK(cl::lerp_player(a, b, 0.25f, true, out));
  CHECK(near(out.origin.x, 25) && near(out.angles.y, 355));
  CHECK(cl::lerp_player(a, b, 0.25f, false, out));  // his view was set: the angles jump
  CHECK(near(out.origin.x, 25) && near(out.angles.y, 10));
  b.origin = {151, 0, 0};  // a teleport
  CHECK(!cl::lerp_player(a, b, 0.5f, true, out) && near(out.origin.x, 151));
  b.origin = {10, 0, 0};
  a.dead = true;  // a respawn
  CHECK(!cl::lerp_player(a, b, 0.5f, true, out) && near(out.origin.x, 10));
  a.dead = false;
  b.gib = true;  // the first gibbed frame
  CHECK(!cl::lerp_player(a, b, 0.5f, true, out));
  a.dead = true;  // gibbed as a corpse: drawn between
  b.dead = true;
  CHECK(cl::lerp_player(a, b, 0.5f, true, out) && near(out.origin.x, 5));
  a.present = false;  // missing from the older frame
  CHECK(!cl::lerp_player(a, b, 0.5f, true, out) && near(out.origin.x, 10));
}

TEST(an_entity_is_drawn_between_unless_a_rule_snaps_it) {
  cl::DemoEntity out;
  cl::DemoEntity a = body({0, 0, 0}), b = body({0, 0, 200});
  CHECK(cl::lerp_entity(a, b, 0.5f, out) && near(out.origin.z, 100));
  b.origin.z = 201;
  CHECK(!cl::lerp_entity(a, b, 0.5f, out) && near(out.origin.z, 201));
  b.origin.z = 50;
  b.model = 2;  // another model: a new entity in the old one's number
  CHECK(!cl::lerp_entity(a, b, 0.5f, out) && near(out.origin.z, 50));
}

TEST(the_fraction_holds_to_the_two_frames_and_stops_at_a_gap) {
  cl::DemoLerp l;
  cl::DemoState s;
  s.frames = 2;
  s.time = 1.0;
  cl::lerp_frame(l, s);
  s.time = 1.05;
  cl::lerp_frame(l, s);
  CHECK(std::fabs(cl::lerp_fraction(l, 1.0125) - 0.25) < 1e-9);
  CHECK(cl::lerp_fraction(l, 0.5) == 0 && cl::lerp_fraction(l, 2) == 1);
  s.time = 1.5;  // a stall: not drawn across
  cl::lerp_frame(l, s);
  CHECK(cl::lerp_fraction(l, 1.2) == 1);
  s.time = 1.55;
  cl::lerp_frame(l, s, true);  // a seek
  CHECK(cl::lerp_fraction(l, 1.52) == 1);
}

TEST(a_paced_match_is_drawn_smoothly_between_its_frames) {
  cl::Timedemo t = opened(true);
  std::string error;
  int pictures = 0, between = 0;
  float last_x = -1;
  double last_clock = -1;
  float most_step = 0, least_step = 1e9f;
  for (int i = 0; i < 2000; i++) {
    // 80 pictures a second against the recording's 20 frames: four a frame.
    const cl::TimedemoStep st = cl::playdemo_step(t, 0.0125, 1, error);
    if (st == cl::TimedemoStep::end) break;
    CHECK_MSG(st != cl::TimedemoStep::error, error.c_str());
    const cl::DemoState& d = cl::demo_drawn(t);
    if (d.players.size() < 4 || !d.players[0].present) continue;
    pictures++;
    if (t.lerp.f < 1) between++;
    const float x = d.players[0].origin.x;
    // The walker stands on his line at the clock's time (320 u/s from the match's first frame).
    const double want = t.lerp.to.players[0].origin.x - 320.0 * (t.lerp.to.time - t.clock);
    CHECK_MSG(
        std::fabs(want - x) < 0.6 || t.lerp.f >= 1,
        ("the walker at x " + std::to_string(x) + " clock " + std::to_string(t.clock)).c_str());
    // The eye rides his drawn origin.
    CHECK(near(d.eye.x, x) && near(d.eye.z, d.players[0].origin.z + d.view_height));
    if (last_x >= 0 && t.clock > last_clock && x > last_x) {
      most_step = std::max(most_step, x - last_x);
      least_step = std::min(least_step, x - last_x);
    }
    last_x = x;
    last_clock = t.clock;
    // The teleporter is never drawn halfway across the map, nor the dier between his body and
    // where he comes back.
    const float px = d.players[2].origin.x;
    CHECK_MSG(px < 320 || px >= 1300, ("the teleporter at x " + std::to_string(px)).c_str());
    const float dx = d.players[3].origin.x;
    CHECK_MSG(near(dx, 64) || near(dx, 464), ("the dier at x " + std::to_string(dx)).c_str());
  }
  CHECK(pictures > 100);
  CHECK(between > pictures / 2);
  // Even steps: every picture moves the walker a quarter of a frame's 16 units.
  CHECK_MSG(
      most_step - least_step < 0.6f,
      ("steps from " + std::to_string(least_step) + " to " + std::to_string(most_step)).c_str());
}

TEST(demo_lerp_off_draws_each_frame_as_read) {
  cl::Timedemo t = opened(false);
  std::string error;
  for (int i = 0; i < 60; i++) {
    const cl::TimedemoStep st = cl::playdemo_step(t, 0.0125, 1, error);
    CHECK(st != cl::TimedemoStep::error);
    const cl::DemoState& d = cl::demo_drawn(t);
    CHECK(&d == &t.demo.state);
    if (!d.players.empty() && d.players[0].present)
      CHECK(std::fmod(d.players[0].origin.x, 16.0f) == 0);  // on a frame's place
  }
}

// A single-player recording at 72 frames a second of a monster the program moves 8 units every
// tenth of a second (every 7 or 8 frames, the rest still), drawn at 60 pictures a second: every
// picture a little further, never standing then jumping; with `strides` off it hops.
TEST(a_monsters_strides_glide_in_a_single_player_demo) {
  for (const bool strides : {true, false}) {
    cl::DemoLerp l;
    l.strides = strides;
    cl::DemoState s;
    s.format = cl::DemoFormat::single;
    s.max_clients = 1;
    s.entities.resize(6);
    s.entities[5] = body({0, 0, 24});
    const double tic = 1.0 / 72, pic = 1.0 / 60;
    double next_stride = 0.1, read_s = 0;
    float last = 0, most = 0;
    int still = 0;
    for (int k = 0; k < 120; k++) {
      const double clock = k * pic;
      while (read_s + tic <= clock + tic) {  // the reader one frame ahead of the clock
        read_s += tic;
        s.time = read_s;
        s.frames++;
        if (read_s >= next_stride) {
          s.entities[5].origin.x += 8;
          next_stride += 0.1;
        }
        cl::lerp_frame(l, s);
      }
      const float x = cl::lerp_at(l, s, clock).entities[5].origin.x;
      if (k > 12) {
        most = std::max(most, x - last);
        if (x - last < 1e-4f) still++;
      }
      last = x;
    }
    if (strides) {
      CHECK_MSG(most < 3, std::to_string(most).c_str());
      CHECK_MSG(still < 5, std::to_string(still).c_str());
    } else {
      CHECK(still > 30);  // as recorded: standing, then a stride
    }
  }
}

// Quake II's teleport toggle (the extended protocol's view bit, else the movement flag 128): a flip
// since the frame before draws the view as the new frame has it, its eye, angles and field of view
// not eased; the player's body is still drawn between, and with no flip the view is eased too.
TEST(a_flipped_teleport_bit_snaps_the_view_for_one_frame) {
  for (const bool flip : {false, true}) {
    cl::DemoLerp l;
    cl::DemoState s;
    s.format = cl::DemoFormat::q2;
    s.frames = 2;
    s.player = 0;
    s.view_height = 22;
    s.players = {body({0, 0, 24})};
    s.fov = 90;
    s.angles = {0, 10, 0};
    s.time = 1.0;
    cl::lerp_frame(l, s);
    s.players = {body({16, 0, 24})};
    s.fov = 110;
    s.angles = {0, 30, 0};
    s.eye = {16, 0, 46};
    s.teleport_bit = flip;
    s.time = 1.1;
    cl::lerp_frame(l, s);
    const cl::DemoState& d = cl::lerp_at(l, s, 1.05);
    CHECK(near(d.players[0].origin.x, 8));  // the body between either way
    CHECK(near(d.fov, flip ? 110.0f : 100.0f));
    CHECK(near(d.angles.y, flip ? 30.0f : 20.0f));
    CHECK(near(d.eye.x, flip ? 16.0f : 8.0f));
  }
}

// The player's velocity is drawn between the frames as his eye is: the view's bob and strafe roll
// ride it, and stepped at the recording's rate they twitch.
TEST(the_players_velocity_is_drawn_between_the_frames) {
  cl::DemoLerp l;
  cl::DemoState s;
  s.format = cl::DemoFormat::client;
  s.frames = 2;
  s.player = 0;
  s.view_height = 22;
  s.players = {body({0, 0, 24})};
  s.velocity = {0, 0, 0};
  s.velocity_read = true;
  s.time = 1.0;
  cl::lerp_frame(l, s);
  s.players = {body({16, 0, 24})};
  s.velocity = {320, -160, 0};
  s.time = 1.1;
  cl::lerp_frame(l, s);
  const cl::DemoState& d = cl::lerp_at(l, s, 1.05);
  CHECK(near(d.velocity.x, 160));
  CHECK(near(d.velocity.y, -80));
}

// A STEADY CLOCK: frames 13 ms apart stamped on a grid of 4 ms come 12 and 16 ms apart by turns;
// the steady clock gives them back their even pace, never runs back, takes a stall as read, and a
// look ahead leaves it where it stood.
TEST(a_steady_clock_evens_out_coarse_stamps) {
  cl::SteadyClock c;
  const double grid = 1.0 / 256, base = 33000;
  double last = -1, worst_read = 0, worst = 0;
  for (int k = 0; k < 400; k++) {
    const double read = base + std::floor(k * 0.013 / grid) * grid;
    const double before = c.time;
    CHECK(cl::steady_peek(c, read) == cl::steady_peek(c, read) && c.time == before);
    const double at = cl::steady_step(c, read);
    CHECK(at > last);
    if (k > 200) {
      worst = std::max(worst, std::fabs(at - last - 0.013));
      worst_read = std::max(worst_read, std::fabs(at - read));
    }
    last = at;
  }
  CHECK(worst < 0.0006);                            // the stamps' own spans are 1.3 and 2.6 ms off
  CHECK(worst_read < 0.006);                        // and it stays with them
  CHECK(cl::steady_step(c, last + 1) == last + 1);  // a stall: as read
  CHECK(cl::steady_step(c, last) == last);          // a seek back: as read
}

// A PLAYER'S OWN CLOCK: a client's recording's player runs 320 units a second on his own
// commands, 13 ms each, and a frame holds one of them, two or none. Drawn by the frames' clock he
// races and stands by turns; on his own clock (the curve's) his pace holds far better. The
// straight line (`demo_lerp 1`) draws him by the frames' clock, as read.
TEST(a_player_is_drawn_on_his_own_clock) {
  const int pattern[] = {1, 1, 2, 0, 1, 1, 1, 2, 0, 1};
  const auto frame = [&](int i) {
    int commands = 0;
    for (int k = 1; k <= i; k++) commands += pattern[k % 10];
    cl::DemoState s;
    s.format = cl::DemoFormat::client;
    s.frames = i + 1;
    s.map = "x";
    s.players = {body({static_cast<float>(commands) * 320 * 0.013f, 0, 24})};
    s.player_velocity[0] = {320, 0, 0};
    s.player_velocity_read = 1;
    s.time = 1 + i * 0.013;
    return s;
  };
  double worst[2] = {0, 0};
  for (const bool curve : {false, true}) {
    cl::DemoLerp l;
    l.curve = curve;
    float last = 0;
    int64_t picture = 0;
    for (int i = 0; i < 200; i++) {
      const cl::DemoState s = frame(i);
      cl::lerp_frame(l, s);
      if (curve) cl::lerp_ahead(l, frame(i + 1));
      for (;; picture++) {  // 240 pictures a second, each in the span before the frame read
        const double at = 1 + static_cast<double>(picture) / 240;
        if (at >= s.time) break;
        const float x = cl::lerp_at(l, s, at).players[0].origin.x;
        if (i > 20)
          worst[curve ? 1 : 0] =
              std::max<double>(worst[curve ? 1 : 0], std::fabs(x - last - 320.0f / 240));
        CHECK(x >= last);  // never back
        last = x;
      }
    }
  }
  CHECK(worst[0] > 1.3);  // by the frames' clock: a picture's whole step missing or doubled
  CHECK(worst[1] < 0.5 * worst[0]);
}

// THE CURVE: a frame's pace is the mean of the spans either side, never one that runs back.
TEST(a_frames_pace_is_the_spans_mean_and_never_runs_back) {
  CHECK(near(cl::lerp_knot(10, 10, 1), 10));        // a steady move: its own pace
  CHECK(near(cl::lerp_knot(10, 20, 1), 15));        // speeding up: between the two
  CHECK(near(cl::lerp_knot(5, 20, 2), 40.0f / 3));  // a span twice as long after: weighed by it
  CHECK(cl::lerp_knot(10, 0, 1) == 0);              // a stop is sharp
  CHECK(cl::lerp_knot(0, 10, 1) == 0);              // and a start
  CHECK(cl::lerp_knot(10, -10, 1) == 0);            // and a turn back
  CHECK(near(cl::lerp_knot(1, 100, 1), 3));         // held under three times the smaller
  // The curve passes both places and is the straight line where the paces agree.
  CHECK(near(cl::lerp_curve(0, 3, 10, 7), 0) && near(cl::lerp_curve(1, 3, 10, 7), 10));
  for (int i = 0; i <= 8; i++) {
    const float f = static_cast<float>(i) / 8;
    CHECK(near(cl::lerp_curve(f, 10, 10, 10), 10 * f));
  }
  // Never past a place nor back, at the steepest paces a knot gives.
  float last = 0;
  for (int i = 1; i <= 100; i++) {
    const float at = cl::lerp_curve(static_cast<float>(i) / 100, 30, 10, 30);
    CHECK(at >= last - 1e-4f && at <= 10 + 1e-4f);
    last = at;
  }
}

// A runner speeding up over four frames: on the curve his speed runs on across the frames, where
// the straight line changes it at each one.
TEST(the_curve_carries_the_speed_across_a_frame) {
  const float xs[] = {0, 8, 24, 48, 80};  // 80, 160, 240, 320 units a second at ten frames
  for (const bool curve : {false, true}) {
    cl::DemoLerp l;
    l.curve = curve;
    cl::DemoState s;
    s.format = cl::DemoFormat::client;
    s.map = "halls";
    s.frames = 2;
    s.player = 0;
    s.players = {body({xs[0], 0, 24})};
    s.time = 1.0;
    cl::lerp_frame(l, s);
    s.players = {body({xs[1], 0, 24})};
    s.time = 1.1;
    cl::lerp_frame(l, s);
    float worst = 0;  // the largest change of step between two pictures
    float last = xs[1], step = -1;
    for (int k = 2; k <= 3; k++) {
      s.players = {body({xs[k], 0, 24})};
      s.time = 1.0 + 0.1 * k;
      cl::lerp_frame(l, s);
      cl::DemoState ahead = s;  // the frame after, read ahead
      ahead.players = {body({xs[k + 1], 0, 24})};
      ahead.time = s.time + 0.1;
      if (curve) cl::lerp_ahead(l, ahead);
      for (int i = 1; i <= 10; i++) {
        const float x = cl::lerp_at(l, s, s.time - 0.1 + 0.01 * i).players[0].origin.x;
        CHECK(x >= last - 1e-3f);  // never back
        if (step >= 0) worst = std::max(worst, std::fabs((x - last) - step));
        step = x - last;
        last = x;
      }
      CHECK(near(last, xs[k]));  // through the frame's own place
    }
    // Straight: 1.6 to 2.4 units a picture in one go at the frame. Curved: a tenth of that.
    CHECK_MSG(curve ? worst < 0.2f : worst > 0.7f, ("worst " + std::to_string(worst)).c_str());
  }
}

// A format whose module keeps its own scene has no player of the frame's list under the view: the
// eye itself is drawn between the frames', and at the newer one over a teleport.
TEST(a_view_with_no_player_entry_is_drawn_between_too) {
  cl::DemoLerp l;
  cl::DemoState s;
  s.format = cl::DemoFormat::q3;
  s.frames = 2;
  s.player = 3;
  s.eye = {0, 0, 50};
  s.angles = {0, 350, 0};
  s.time = 1.0;
  cl::lerp_frame(l, s);
  s.eye = {16, 0, 50};
  s.angles = {0, 10, 0};
  s.time = 1.05;
  cl::lerp_frame(l, s);
  const cl::DemoState& d = cl::lerp_at(l, s, 1.025);
  CHECK(near(d.eye.x, 8) && near(d.angles.y, 360));
  s.eye = {1016, 0, 50};
  s.teleport_bit = true;
  s.time = 1.1;
  cl::lerp_frame(l, s);
  CHECK(near(cl::lerp_at(l, s, 1.075).eye.x, 1016));
}

// A recording whose clock starts hours on (a server long up, its first messages without a time)
// is taken up there: the playback does not stand still until the clock comes.
TEST(a_frame_far_ahead_of_the_clock_is_not_waited_for) {
  cl::Timedemo t = opened(true);
  std::string error;
  CHECK(cl::playdemo_step(t, 0.0125, 1, error) != cl::TimedemoStep::error);
  t.clock = t.demo.state.time - 5000;  // as if the first frame had carried no time
  CHECK(cl::playdemo_step(t, 0.0125, 1, error) != cl::TimedemoStep::error);
  CHECK(std::fabs(t.clock - t.demo.state.time) < 1e-9);
  CHECK(t.lerp.f >= 1 || !t.lerp.between);
}

// The frame read ahead leaves the reader where it stood: the playback reads the same frames.
TEST(reading_ahead_does_not_move_the_reader) {
  cl::Timedemo a = opened(true), b = opened(true);
  b.lerp.curve = false;  // no frame read ahead
  std::string error;
  for (int i = 0; i < 60; i++) {
    const cl::TimedemoStep sa = cl::timedemo_step(a, error), sb = cl::timedemo_step(b, error);
    CHECK(sa == sb);
    if (sa == cl::TimedemoStep::end) break;
    CHECK(a.demo.pos == b.demo.pos && a.demo.state.time == b.demo.state.time);
    CHECK(a.demo.state.players[0].origin.x == b.demo.state.players[0].origin.x);
    if (a.lerp.ahead) CHECK(a.lerp.next.time > a.demo.state.time);
  }
}
