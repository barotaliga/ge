// A player's recorded controls as an actor's movement (engine/movie/motion.hpp,
// motion_controls.hpp).
//
// ge:summary Tests: a jump and a turn found in a recording, a movement read, turned and performed
// ge:keywords test movie motion controls-to-film acts jump parabola refire placed
// ge:skill movie testing
#include "movie/motion.hpp"

#include <cmath>
#include <functional>
#include <string>

#include "check.hpp"
#include "core/math.hpp"
#include "input/controls_file.hpp"
#include "movie/moment.hpp"
#include "movie/motion_controls.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;
namespace in = ge::input;

namespace {

constexpr double kFrame = 1.0 / 64, kUp = 270, kFall = 800;
constexpr double kOff = 0.6, kAir = 2 * kUp / kFall;  // leaves the floor, and how long it is up

// Runs along +y at 320, jumps once, turns 90 degrees to the left by the mouse from 1.5 to 2 s and
// holds fire from 0.1 to 1.1.
struct Run {
  double yaw(double t) const { return 90 + 90 * ge::core::clamp((t - 1.5) / 0.5, 0, 1); }
  double high(double t) const {
    const double s = t - kOff;
    return s > 0 && s < kAir ? kUp * s - kFall * s * s / 2 : 0;
  }
  in::ControlsFile file() const {
    in::ControlsFile f;
    f.start.facts = {{"map", "hall"}};
    f.start.binds = {{"game", "mouse1", "+attack"}};
    f.complete = true;
    const auto place = [&](double t) {
      in::ControlsPlace p;
      const double s = t - kOff;
      p.at = {100, 320 * t, 24 + high(t)};
      p.angles = {0, yaw(t), 0};
      p.velocity = {0, 320, s > 0 && s < kAir ? kUp - kFall * s : 0};
      return p;
    };
    f.start.place = place(0);
    for (int i = 1; i <= 160; i++) {
      in::ControlsFrame fr;
      const double t = i * kFrame;
      fr.t_ns = uint64_t(t * 1e9);
      if (i % 16 == 1) fr.place = place(t - kFrame);  // as the picture before left it
      const auto add = [&](in::EventType type, uint16_t code, double x) {
        in::Event e;
        e.type = type, e.code = code, e.t_ns = fr.t_ns;
        e.v[0] = static_cast<float>(x);
        fr.q.events.push_back(e);
      };
      if (const double by = yaw(t) - yaw(t - kFrame); by != 0)
        add(in::EventType::mouse_motion, 0, -by * 40);
      if (i == 6 || i == 70) add(in::EventType::mouse_button, 0, i == 6);
      f.frames.push_back(std::move(fr));
    }
    return f;
  }
};

mv::Motion run_motion() {
  mv::Motion m;
  std::string error;
  CHECK(mv::motion_of(Run{}.file(), {}, m, error));
  return m;
}

bool planned(const std::string& lines, mv::Plan& plan, std::string& says,
             const std::string& map = "hall") {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const std::string text = "map " + map +
                           "\nmark far 500 120 0 facing 180\nactor r figure guard at 120 200 0\n"
                           "camera c at 40 40 90 looks at r\nscene \"s\"\n  cut to c\n" +
                           lines;
  const bool ok = mv::read_script(text, script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  says = mv::problem_text(problems);
  return ok;
}

}  // namespace

TEST(the_jump_the_turn_and_the_shots_are_found_between_the_places) {
  const mv::Motion m = run_motion();
  const Run run;
  CHECK(m.map == "hall" && m.seconds() > 2.2);
  double up = -1, down = -1, off = 0, turned = 0;
  int shots = 0;
  for (size_t i = 0; i < m.rows.size(); i++) {
    const mv::MotionRow& r = m.rows[i];
    if (r.air && up < 0) up = r.at_s;
    if (!r.air && up >= 0 && down < 0) down = r.at_s;
    off = std::max(
        {off, std::fabs(r.pos.y - 320 * r.at_s), std::fabs(r.pos.z - 24 - run.high(r.at_s))});
    turned = std::max(turned, std::fabs(r.yaw - run.yaw(r.at_s)));
    shots += r.fires;
  }
  CHECK(std::fabs(up - kOff) < 0.005 && std::fabs(down - kOff - kAir) < 0.005);
  CHECK(off < 0.5);
  CHECK(turned < 3.5);  // a picture's worth of the turn
  CHECK(shots == 2);    // at once, and 0.8 s on
}

TEST(a_stair_is_no_jump_and_a_teleporter_is_a_leap) {
  in::ControlsFile f;
  const auto at = [&](double t, double y, double z) {
    in::ControlsFrame fr, next;
    next.t_ns = uint64_t((t + kFrame) * 1e9), fr.t_ns = uint64_t(t * 1e9);
    next.place = in::ControlsPlace{};
    next.place->at = {0, y, z}, next.place->velocity = {0, 320, 0};
    f.frames.push_back(fr), f.frames.push_back(next);
  };
  f.start.place = in::ControlsPlace{};
  f.start.place->velocity = {0, 320, 0};
  at(0.25, 80, 8), at(0.5, 160, 24), at(0.75, 2000, 24);
  mv::Motion m;
  std::string error;
  CHECK(mv::motion_of(f, {}, m, error));
  int leaps = 0;
  for (const mv::MotionRow& r : m.rows) {
    CHECK(!r.air);
    leaps += r.leaps;
  }
  CHECK(leaps == 1);
}

TEST(a_movement_is_text_that_reads_back) {
  const mv::Motion m = run_motion();
  const std::string text = mv::write_motion(m, "a test");
  mv::Motion again;
  std::string error;
  CHECK(mv::read_motion(text, again, error));
  CHECK(again.rows.size() == m.rows.size() && mv::write_motion(again, "a test") == text);
  CHECK(!mv::read_motion("ge-motion 1\n0 1 2 3 0 0\n0 1 2 3 0 0\n", again, error));
  CHECK(error.starts_with("line 3: "));
  CHECK(!mv::read_motion("ge-motion 1\n0 1 2 3 0 0 flies\n", again, error));
  CHECK(!mv::read_motion("ge-controls 1\n", again, error) &&
        error.find("controls film") != error.npos);
}

// A running jump: one with no jump of its own runs on through it, at most at its own pace.
TEST(legs_run_on_through_the_air) {
  mv::Figure f;
  f.clips = {{.name = "stand", .seconds = 1}, {.name = "run", .seconds = 0.6}};
  f.idle = "stand";
  f.walk = {.clip = "run", .stride = 100, .speed = 100};
  f.run = {.clip = "run", .stride = 150, .speed = 300};
  const auto made = [&](double speed) {
    std::vector<mv::Step> steps;
    for (int i = 0; i <= 20; i++) {
      mv::Step s;
      s.at_s = i * 0.1;
      s.pos = {0, 0, i * 0.1 * speed};
      s.air = i >= 5 && i < 15;
      steps.push_back(s);
    }
    mv::find_legs(steps, &f);
    return steps;
  };
  std::vector<mv::Step> steps = made(300);
  for (const mv::Step& s : steps) CHECK(s.legs == mv::Step::Legs::run);
  CHECK(std::fabs(steps[15].rounds - steps[5].rounds - 2) < 1e-6);
  steps = made(600);  // twice as fast, and the legs go no faster up there
  CHECK(std::fabs(steps[15].rounds - steps[5].rounds - 2) < 1e-6);
  steps = made(0);  // straight up
  CHECK(steps[10].legs == mv::Step::Legs::stand);
  f.clips.push_back({.name = "jump", .seconds = 0.5});
  f.air = "jump";
  steps = made(300);
  CHECK(steps[10].legs == mv::Step::Legs::air && steps[2].legs == mv::Step::Legs::run);
}

TEST(an_actor_does_it_where_it_was_made) {
  mv::Plan p;
  std::string says;
  CHECK(planned("  r acts run.motion\n  wait 0.5\n", p, says));
  CHECK(says.empty());
  CHECK(std::fabs(p.seconds - 3.8) < 1e-6);
  const mv::Moment a = mv::moment_at(p, 0.9), b = mv::moment_at(p, 1.85), c = mv::moment_at(p, 3);
  const mv::Figure& f = *p.actors[0].figure;
  CHECK(std::fabs(a.actors[0].pos.x - 300) < 1 && a.actors[0].moving);
  CHECK(f.clips[size_t(a.actors[0].legs.clip)].name == "run");
  CHECK(std::fabs(a.actors[0].vel.x - 200) < 2);
  CHECK(b.actors[0].pos.y > 25);  // over the floor in the jump
  CHECK(std::fabs(b.actors[0].look_pitch - 10 * ge::core::kPi / 180) < 1e-6);
  CHECK(f.clips[size_t(c.actors[0].legs.clip)].name == "stand");
  CHECK(p.happenings.size() == 1 && std::fabs(p.happenings[0].from_s - 2.5) < 1e-6);
}

TEST(and_somewhere_else_turned_over_another_time) {
  mv::Plan p;
  std::string says;
  CHECK(planned("  r acts run.motion at far facing 90 over 6.6\n", p, says));
  const mv::Vec3 at = mv::moment_at(p, 0).actors[0].pos, on = mv::moment_at(p, 1.8).actors[0].pos;
  CHECK(std::fabs(at.x - 500) < 1e-6 && std::fabs(at.z - 120) < 1e-6);
  CHECK(std::fabs(on.x - 500) < 1 && std::fabs(on.z - 300) < 1);  // what went along x goes along y
  CHECK(std::fabs(p.seconds - 6.6) < 1e-6);
  // From here, the way they face; and a wall in that way is named.
  mv::Plan q;
  CHECK(planned("  r turns to 30\n  r acts run.motion here\n", q, says));
  CHECK(says.find("through a wall") != says.npos);
  mv::Plan elsewhere;
  CHECK(planned("  r acts run.motion\n", elsewhere, says, "cellar"));
  CHECK(says.find("made on hall") != says.npos);
  mv::Plan none;
  CHECK(!planned("  r acts gone.motion\n", none, says) && says.find("gone.motion") != says.npos);
}
