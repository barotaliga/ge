// What is shot in a film: its way through marks, after someone, out of a recording; the camera
// behind it, and lines said by when it lands.
//
// ge:summary Movie projectiles: bent and homing ways, before/when it lands, the lively camera
// ge:keywords movie projectile rocket homing via lands lively camera test
// ge:skill movie
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/math.hpp"
#include "movie/flights.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"
#include "movie/trace.hpp"

using namespace ge;
using namespace ge::movie;

namespace {

#define NEAR(a, b, by) CHECK(std::fabs((a) - (b)) <= (by))

const std::string kHead =
    "map hall\nmark left 80 60 0\nmark bend 200 340 60\nmark far 600 60 0\n"
    "actor rook figure guard at 60 200 0 facing 0\n"
    "actor knox figure guard at 300 60 0\n"
    "camera wide at 300 390 200 looks at rook lens 20\n"
    "camera ride behind shell 90 up 16 lively 0.7 lens 24\n"
    "camera calm behind shell 90 up 16 lens 24\n"
    "camera blast at 200 100 60 looks at knox\n";

std::vector<double> times(double from, double to, double step) {
  std::vector<double> all;
  for (int i = 0; from + i * step < to; i++) all.push_back(from + i * step);
  return all;
}

bool plan_of(const std::string& lines, Plan& plan, std::vector<Problem>& problems,
             const std::string& head = kHead, const Stage& stage = practice_stage()) {
  Script script;
  return read_script(head + lines, script, problems) &&
         make_plan(std::move(script), stage, plan, problems);
}
double far(const Vec3& a, const Vec3& b) { return core::hypot3(a.x - b.x, a.y - b.y, a.z - b.z); }
const Under* shell(const Moment& m) {
  const auto it = std::ranges::find_if(m.under, [](const Under& u) { return u.what->flies; });
  return it == m.under.end() ? nullptr : &*it;
}
// The most a camera's place changes its pace by, units a second a second, over a stretch.
double jolt(const Plan& plan, int camera, double from, double to) {
  constexpr double kD = 1.0 / 60;
  double most = 0;
  for (const double t : times(from + 2 * kD, to, kD)) {
    const Vec3 a = camera_pose(plan, camera, t - 2 * kD).eye,
               b = camera_pose(plan, camera, t - kD).eye, c = camera_pose(plan, camera, t).eye;
    most =
        std::max(most, core::hypot3(c.x - 2 * b.x + a.x, c.y - 2 * b.y + a.y, c.z - 2 * b.z + a.z) /
                           kD / kD);
  }
  return most;
}

TEST(bends) {
  Plan plan;
  std::vector<Problem> problems;
  CHECK(
      plan_of("scene \"s\"\n  cut to wide\n"
              "  effect rocket from left to far via bend at speed 400 as shell\n  wait 1\n",
              plan, problems));
  CHECK(problems.empty());
  const Happening& h = plan.happenings[0];
  // Through the mark, at one speed, its nose along the way it goes.
  double near = 1e9;
  for (const double s : times(0, h.flight.seconds, 0.005))
    near = std::min(near, far(h.flight.at(s), {200, 60, 340}));
  CHECK(near < 2);
  CHECK(far(h.flight.way.front(), {80, 0, 60}) < 1e-9);
  CHECK(far(h.flight.way.back(), {600, 0, 60}) < 1e-9);
  NEAR(h.flight.length() / h.flight.seconds, 400, 1e-6);
  NEAR(h.to_s - h.from_s, h.flight.seconds, 1e-9);
  for (const double t : times(0.05, h.to_s - 0.05, 0.05)) {
    const Moment m = moment_at(plan, t);
    const Under* u = shell(m);
    CHECK(u != nullptr);
    if (!u) return;
    const Vec3 on = h.flight.at(u->age_s + 0.01), dir = h.flight.heading(u->age_s);
    CHECK(far(u->pos, h.flight.at(t)) < 1e-9);
    NEAR(far(u->vel, {0, 0, 0}), 400, 8);
    CHECK(((on.x - u->pos.x) * dir.x + (on.y - u->pos.y) * dir.y + (on.z - u->pos.z) * dir.z) / 4 >
          0.97);
  }
}

TEST(homes) {
  Plan plan;
  std::vector<Problem> problems;
  CHECK(
      plan_of("scene \"s\"\n  cut to wide\n  knox runs to 300 340 0 at speed 150 meanwhile\n"
              "  wait 0.2\n  effect rocket from rook to knox homing at speed 300 as shell\n",
              plan, problems));
  CHECK(problems.empty());
  const Happening& h = plan.happenings[0];
  // It is where he is by then, not where he was.
  Vec3 knox = actor_place(plan, 1, h.to_s);
  knox.y += 26;
  CHECK(far(h.flight.way.back(), knox) < 4);  // inside him
  CHECK(far(h.flight.way.back(), {300, 26, 60}) > 60);
  for (const double s : times(0.05, h.flight.seconds, 0.02)) {
    const Vec3 a = h.flight.heading(s - 0.02), b = h.flight.heading(s);
    CHECK(a.x * b.x + a.y * b.y + a.z * b.z > 0.97);  // it turns, it never snaps round
  }

  // Shot away from him through a mark, it comes round.
  Plan back;
  CHECK(
      plan_of("scene \"s\"\n  cut to wide\n"
              "  effect rocket from knox to rook via far homing at speed 300 as shell\n",
              back, problems));
  CHECK(far(back.happenings[0].flight.way.back(), {60, 26, 200}) < 1);
  CHECK(back.happenings[0].flight.seconds < 6);
}

TEST(lands) {
  Plan plan;
  std::vector<Problem> problems;
  CHECK(
      plan_of("scene \"s\"\n  cut to ride\n"
              "  effect rocket from rook to knox at speed 200 as shell\n"
              "  0.2 before shell lands cut to blast\n"
              "  0.2 before shell lands speed to 0.1\n"
              "  when shell lands knox dies gibbed from shell force 900\n"
              "  0.3 after shell lands speed to 1\n  wait 1\n",
              plan, problems));
  CHECK(problems.empty());
  const Flight& f = plan.happenings[0].flight;
  CHECK(plan.shots.size() == 2);
  NEAR(plan.shots[1].from_s, f.seconds - 0.2, 1e-9);
  // Slowed ten times, the last fifth of a second is two; what happens as it lands waits for it.
  const double lands = f.seconds - 0.2 + 2;
  NEAR(plan.happenings[0].to_s, lands, 1e-6);
  const Death* d = plan.actors[1].dead(lands + 1e-6);
  CHECK(d != nullptr);
  if (!d) return;
  NEAR(d->from_s, lands, 1e-6);
  const Vec3 dir = f.heading(f.seconds);  // thrown on the way it went
  CHECK((d->push.x * dir.x + d->push.z * dir.z) / core::hypot(d->push.x, d->push.z) > 0.999);
  NEAR(plan.clock.speed(lands + 2.9), 0.1, 1e-9);
  NEAR(plan.clock.speed(lands + 3.1), 1, 1e-9);
}

void none_looks_wrong(const Plan& plan) {
  Trace trace(plan, 0, plan.seconds);
  while (!trace.finished()) trace.next();
  for (const Fault& x : trace.faults()) CHECK_MSG(false, x.who + " " + x.says);
}

TEST(rides_through_a_door) {
  // The hall's wall stands across its way: the camera comes through the door with it.
  for (const char* lively : {"0", "0.5", "1"}) {
    Plan plan;
    std::vector<Problem> problems;
    CHECK(plan_of("mark near 80 200 50\nmark beyond 600 200 50\nscene \"s\"\n  ride lively " +
                      std::string(lively) +
                      "\n  cut to ride\n  effect rocket from near to beyond at speed 500 as shell\n"
                      "  wait 0.5\n",
                  plan, problems));
    if (!problems.empty()) CHECK_MSG(false, problem_text(problems));
    const Flight& f = plan.happenings[0].flight;
    for (const double t : times(0, f.seconds - 0.2, 0.02))
      CHECK(plan.stage.clear(f.at(t), camera_pose(plan, 1, t).eye, nullptr) >= 1);
    none_looks_wrong(plan);
  }
}

TEST(rides) {
  Plan plan;
  std::vector<Problem> problems;
  Stage open = practice_stage();
  open.clear = nullptr;
  CHECK(
      plan_of("scene \"s\"\n  cut to ride\n"
              "  effect rocket from left to far at speed 300 as shell\n  wait 1\n",
              plan, problems, kHead, open));
  const Flight& f = plan.happenings[0].flight;
  double round = 0, calm_round = 0;
  const double mid = f.seconds * 0.6;
  for (const double t : times(0.4, f.seconds - 0.2, 0.02)) {
    const Vec3 is = f.at(t), ride = camera_pose(plan, 1, t).eye, calm = camera_pose(plan, 2, t).eye;
    const double off = far(ride, is);
    CHECK(off > 55 && off < 130);
    CHECK(ride.x < is.x);  // behind it all the way
    round = std::max(round, std::fabs(ride.z - is.z));
    calm_round = std::max(calm_round, std::fabs(calm.z - is.z));
  }
  CHECK(round > 20);
  CHECK(calm_round < 1e-6);
  CHECK(far(camera_pose(plan, 2, 0).eye, f.way[0]) < 30);  // it sets out from the muzzle
  // Alive, not shaking: no harder to follow than a hand could swing it.
  CHECK(jolt(plan, 1, 0, f.seconds + 1) < 6000);
  CHECK(jolt(plan, 1, mid, mid + 0.3) < 900);
  // And the same whichever way the moment was come to.
  const camera::Pose a = camera_pose(plan, 1, 0.7), b = camera_pose(plan, 1, 0.7);
  CHECK_BITS(a.eye.x, b.eye.x);
  none_looks_wrong(plan);
}

TEST(recorded) {
  const std::string head =
      "demo first round.demo\nplayer ada \"Ada\"\nplayer bo \"Bo\"\n"
      "camera wide at 300 390 200 looks at ada\ncamera ride behind shell 70 up 12 lively 0.5\n"
      "camera blast at 560 100 60 looks at shell\n";
  Plan plan;
  std::vector<Problem> problems;
  CHECK(
      plan_of("scene \"s\" from first 0:12 to 0:15\n  cut to wide\n"
              "  shot rocket by ada on 0:13.4 as shell\n  on 0:13 cut to ride\n"
              "  0.2 before shell lands cut to blast\n"
              "  0.2 before shell lands speed to 0.25\n  when shell lands wide shakes 0.5\n",
              plan, problems, head));
  CHECK(problems.empty());
  CHECK(plan.shots.size() == 3);
  NEAR(plan.shots[2].from_s, 1.6, 1e-9);
  NEAR(plan.cameras[0].moves[0].from_s, 1.6 + 0.8, 1e-9);
  const Vec3 eye = camera_pose(plan, 1, 1.4).eye;
  CHECK(eye.x < 120 + 600 * 0.4 && eye.x > 120 + 600 * 0.4 - 110);

  // Another of his, by its time alone; and one that is not there says what is.
  Plan other;
  CHECK(plan_of("scene \"s\" from first 0:16 to 0:19\n  cut to ride\n  shot on 0:17 as shell\n",
                other, problems, head));
  CHECK(problems.empty());
  NEAR(other.actors[2].flight.start, 17, 1e-9);
  Plan none;
  plan_of(
      "scene \"s\" from first 0:02 to 0:09\n  cut to wide\n  shot rocket by ada on 0:05 as shell\n",
      none, problems, head);
  CHECK(!problems.empty() &&
        problems[0].what.find("rocket at 0:13.00 by Ada") != std::string::npos);
}

TEST(refused) {
  const auto says = [](const std::string& lines, const char* what) {
    Plan plan;
    std::vector<Problem> problems;
    plan_of("scene \"s\"\n  cut to wide\n" + lines, plan, problems);
    const bool found = std::ranges::any_of(
        problems, [&](const Problem& p) { return p.what.find(what) != std::string::npos; });
    if (!found) CHECK_MSG(false, std::string(what) + " in: " + problem_text(problems));
  };
  const std::string shoot = "  effect rocket from left to far as shell\n";
  says("  when ball lands wait 1\n", "nothing shot above is called");
  says("  effect explosion at left as shell\n", "only what flies");
  says(shoot + "  shell runs to left\n", "something shot");
  says(shoot + "  cut to eyes of shell\n", "has no eyes");
  says(shoot + "  shot rocket on 0:01 as ball\n", "plays none");
  says(shoot + "  ride lively 5\n", "0 (keeps its place) to 1");
  says("  effect rocket from left to far homing as shell\n", "homing is for someone who moves");
  says("  ride follows nobody behind 20\n" + shoot, "is none of them");
}

}  // namespace
