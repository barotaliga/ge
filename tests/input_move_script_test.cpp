// Movement scripts (engine/input/move_script.hpp) and the play-back's log (controls_log.hpp), on a
// small walker: a floor, a pool of lava to jump across, gravity, a mouse of whole counts.
//
// ge:summary Tests: movement scripts read, steered by where the player is, failing with a reason
// ge:keywords test move-script read_moves move-runner controls-log lava-jump stuck landed
// ge:skill input testing
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include "check.hpp"
#include "input/controls_log.hpp"
#include "input/move_script.hpp"

namespace gi = ge::input;

#define NEAR(a, b, by) CHECK_MSG(std::fabs((a) - (b)) <= (by), std::to_string(a))

namespace {

constexpr uint16_t kW = 26, kSpace = 44;

// 320 units a second with W, a jump of 270 up under 800 of gravity; lava from x 200 to 380, a wall
// at x 600.
struct Walker {
  gi::ControlsSense s;
  gi::InputState in;
  bool jumped = false;
  Walker() {
    s.on_ground = true;
    s.health = 100;
    s.eye = 22;
    s.degrees_a_count = {0.066, 0.066};
  }
  void step(const gi::Queue& q, double dt) {
    gi::update(in, q);
    auto& p = s.place;
    p.angles[1] = std::remainder(p.angles[1] - in.mouse.dx * s.degrees_a_count[0], 360.0);
    p.angles[0] = std::clamp(p.angles[0] + in.mouse.dy * s.degrees_a_count[1], -80.0, 80.0);
    const double yaw = p.angles[1] * std::numbers::pi / 180;
    const double v = in.keys_held[kW] ? 320 : 0;
    p.velocity[0] = v * std::cos(yaw);
    p.velocity[1] = v * std::sin(yaw);
    if (s.on_ground && in.keys_pressed[kSpace]) {
      p.velocity[2] = 270;
      s.on_ground = false;
    }
    if (!s.on_ground) p.velocity[2] -= 800 * dt;
    for (size_t i = 0; i < 3; i++) p.at[i] += p.velocity[i] * dt;
    p.at[0] = std::min(p.at[0], 600.0);
    if (p.at[2] <= 0 && !s.on_ground) {
      p.at[2] = p.velocity[2] = 0;
      s.on_ground = true;
    }
    s.in = s.on_ground && p.at[0] > 200 && p.at[0] < 380 ? "lava" : "";
    if (!s.in.empty()) s.health -= 1000 * dt;
    s.dead = s.health <= 0;
  }
};

struct Run {
  Walker w;
  gi::MoveRunner r;
  std::string log;
  std::vector<std::string> commands;

  explicit Run(std::string_view text, const Walker& from = {}, double every = 0) : w(from) {
    gi::MoveScript script;
    std::string error;
    CHECK_MSG(gi::read_moves(text, script, error), error);
    gi::ControlsLog log_(every);
    r.begin(script, gi::ControlsPace::fast, {}, 1000, 0);
    uint64_t clock = 1000;
    for (int i = 0; i < 5000 && !r.done(); i++) {
      gi::Queue q;
      const uint64_t t = r.frame(1, q, w.s);
      for (const auto& b : r.began()) log_.say(r.seconds(), b);
      log_.frame(r.seconds(), w.s, r.holding());
      for (const auto& c : r.commands()) commands.push_back(c);
      w.step(q, static_cast<double>(t - clock) * 1e-9);
      clock = t;
    }
    CHECK(r.done());
    gi::Queue q;
    r.end(1, q);
    gi::update(w.in, q);
    CHECK(w.in.keys_held.none());
    for (const auto& l : log_.take()) log += l + "\n";
  }
  bool said(std::string_view what) const { return log.find(what) != std::string::npos; }
};

std::string error_of(std::string_view text) {
  gi::MoveScript s;
  std::string error;
  CHECK(!gi::read_moves(text, s, error));
  return error;
}

}  // namespace

TEST(a_script_jumps_across_the_lava_and_the_log_tells_it) {
  const Run run(
      "ge-moves 1\nmap: e1m3\nstart 0 0 0 look 0 0\n\nhold w\nuntil x > 175\ntap space\n"
      "until air\nuntil ground for 2\nsay over\nrelease w\ncheck x > 380 and health > 99\n");
  CHECK_MSG(run.r.failed().empty(), run.r.failed());
  CHECK(run.said("line 5: hold w"));
  CHECK(run.said("left the ground at 1"));
  CHECK(run.said("0.6"));
  CHECK(run.said("line 10: say over"));
  CHECK(!run.said("hurt"));
}

TEST(a_jump_missed_says_where_and_why) {
  const Run run(
      "ge-moves 1\nhold w\nuntil x > 100\ntap space\nuntil air\nuntil ground\nuntil x > 500\n");
  CHECK(run.said("entered lava at"));
  CHECK(run.said("hurt 10, health"));
  CHECK(run.said("died at"));
  CHECK_MSG(run.r.failed().starts_with("line 7: until x > 500: he died."), run.r.failed());
}

TEST(a_wall_is_told_as_stuck_and_a_wait_gives_up) {
  Walker w;
  w.s.place.at[0] = 590;
  const Run run("ge-moves 1\nhold w\nuntil x > 700 for 1.5\n", w, 0.25);
  CHECK(run.said("stuck at 600.0 0.0 0.0: no way made in 0.5 s, holding w"));
  CHECK(run.r.failed().find("not so after 1.5 seconds") != std::string::npos);
  CHECK(run.said("look 0.0 0.0 speed 320 up 0 ground health 100 holding w"));
}

TEST(turnings_end_within_a_count_of_where_they_should) {
  const auto near = [](const Walker& w, double pitch, double yaw) {
    NEAR(w.s.place.angles[0], pitch, 0.07);
    NEAR(std::remainder(w.s.place.angles[1] - yaw, 360.0), 0.0, 0.07);
  };
  near(Run("ge-moves 1\nturn 90 -10 over 400\n").w, -10, -90);
  near(Run("ge-moves 1\nrepeat 4\nturn 90\nnext\n").w, 0, 0);
  near(Run("ge-moves 1\nlook 20 170\nlook 0 -170 over 0\n").w, 0, -170);
  near(Run("ge-moves 1\nface 100 100 22\n").w, 0, 45);
  near(Run("ge-moves 1\nface 100 0 -78\n").w, 45, 0);
  // Looking farther up than he can still ends.
  const Run up("ge-moves 1\nlook -90 0\n");
  near(up.w, -80, 0);
  CHECK(up.said("the view ended"));
  Walker inverted;
  inverted.s.degrees_a_count[1] = -0.02;
  near(Run("ge-moves 1\nlook 30 5\n", inverted).w, 30, 5);
  // The next lines run while it turns.
  const Run while_("ge-moves 1\nturn 90 over 500 meanwhile\nhold w\nwait 300\nrelease w\n");
  near(while_.w, 0, -90);
  CHECK(while_.w.s.place.at[0] > 20 && while_.w.s.place.at[1] < -20);
}

TEST(a_tracked_point_is_walked_to) {
  const Run run("ge-moves 1\ntrack 50 150\nhold w\nuntil near 50 150 within 10 for 3\nrelease w\n");
  CHECK_MSG(run.r.failed().empty(), run.r.failed());
}

TEST(a_mouse_that_does_not_turn_the_view_is_told) {
  Walker w;
  w.s.degrees_a_count[0] = 0;
  CHECK(Run("ge-moves 1\nturn 90\n", w).r.failed().find("+strafe") != std::string::npos);
  CHECK(Run("ge-moves 1\nturn 0 5\n", w).r.failed().empty());
}

TEST(commands_run_and_taps_let_go) {
  const Run run("ge-moves 1\nrun screenshot over\ntap w 100\nwait 300\n");
  CHECK(run.commands == std::vector<std::string>{"screenshot over"});
  NEAR(run.w.s.place.at[0], 32, 3.3);
}

TEST(mistakes_name_their_line) {
  CHECK(gi::is_moves("# mine\n\nge-moves 1\n") && !gi::is_moves("ge-controls 1\n"));
  CHECK(error_of("ge-moves 1\nmap: dm3\nhold q w\nholt w\n").starts_with("line 4: \"holt\" is no"));
  CHECK(error_of("ge-moves 1\nhold forward\n").find("no key \"forward\"") != std::string::npos);
  CHECK(error_of("ge-moves 1\nuntil x 5\n").starts_with("line 2: it takes x"));
  CHECK(error_of("ge-moves 1\nrepeat 3\nwait 5\n").starts_with("line 2: this repeat"));
  CHECK(error_of("ge-moves 1\nnext\n").starts_with("line 2: next"));
  CHECK(error_of("ge-moves 1\nmap: dm3\n") == "it holds no steps.");
  CHECK(error_of("ge-moves 1\nlook 5\n").find("a pitch") != std::string::npos);
}
