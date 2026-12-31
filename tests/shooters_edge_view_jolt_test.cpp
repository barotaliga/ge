// WHAT A FIGHT DOES TO THE VIEW (games/shooters_edge/client/view/view_jolt.hpp, v_jolt) as the
// games tell it: a blast is felt by how near it is and by its kind; a blow tips a watched player's
// head AWAY from where it came from, a fall's or slime's harm (from the middle of the map) not at
// all, and at a strength of 0 the view is the game's own, bit for bit; dead or cut, all is still.
// Quake II's own kick, taken out of its view: tests/shooters_edge_q2_own_kick_test.cpp.
//
// ge:summary Tests: blasts, blows and landings on a game's view
// ge:keywords test v_jolt view-jolt blast blow landing head-knocks damage-kick
// ge:skill shooter camera testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/effects/told_shots.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace cam = ge::camera;

namespace {

constexpr double kDeg = 3.14159265358979323846 / 180;

// The furthest the view turns off its rest in the second after a blast `units` away.
double blast_turn(float units, cl::BlastFeel feel) {
  cl::ViewJolt j;
  j.scale = 1;
  cam::Pose rest;
  cl::jolt_view(j, true, false, 1.0 / 60, rest);
  cl::blast_on(j, cl::engine_point({units, 0, 0}), feel);
  double most = 0;
  for (int i = 0; i < 60; i++) {
    cam::Pose p;
    cl::jolt_view(j, true, false, 1.0 / 60, p);
    most = std::max(most, std::fabs(p.pitch) + std::fabs(p.roll) + std::fabs(p.yaw));
  }
  return most;
}

// A client recording's player at (0, 0, 24) looking along +x.
cl::DemoState standing(double time, int64_t frame) {
  cl::DemoState s;
  s.format = cl::DemoFormat::client;
  s.protocol = 28;
  s.levels = 1;
  s.player = 0;
  s.time = time;
  s.frames = frame;
  s.players.resize(32);
  s.players[0].origin = {0, 0, 24};
  s.players[0].present = true;
  s.eye = {0, 0, 24 + s.view_height};
  s.stats[cl::kStatHealth] = 100;
  return s;
}

struct Seen {
  double pitch = 0, roll = 0;  // the furthest off rest, signed
};

// He takes `blow` a frame in, watched for a second at strength `scale`.
Seen struck(const cl::DemoBlow& blow, double scale) {
  cl::DemoEyes e;
  e.jolt.scale = scale;
  Seen most;
  for (int i = 0; i < 72; i++) {
    cl::DemoState s = standing(i / 72.0, i + 1);
    if (i >= 5) cl::take_blow(s, blow);
    const ge::render::FrameView v = cl::demo_eyes_view(s, s, e, cam::classic_first_person(0.025),
                                                       nullptr, {}, 1.5, s.time, s.time);
    if (std::fabs(v.pitch) > std::fabs(most.pitch)) most.pitch = v.pitch;
    if (std::fabs(v.roll) > std::fabs(most.roll)) most.roll = v.roll;
  }
  return most;
}

}  // namespace

TEST(a_third_generation_game_s_view_feels_blasts_blows_and_landings) {
  // Its state lists no player where the eye is: the view is the reader's own.
  const auto most = [](int health, bool blast) {
    cl::DemoEyes e;
    e.jolt.scale = 1;
    cl::DemoState s = standing(0, 1);
    s.format = cl::DemoFormat::q3;
    s.players[0].present = false;
    s.stats[cl::kStatHealth] = health;
    double turned = 0;
    for (int i = 0; i < 72; i++) {
      s.time = i / 72.0;
      s.frames = i + 1;
      if (i == 5 && blast) cl::blast_on(e.jolt, cl::engine_point(s.eye), cl::BlastFeel::common);
      if (i == 5 && !blast) cl::knock_blow(s.knocks, {0, 1, 0}, 40);  // from his right
      const ge::render::FrameView v = cl::demo_eyes_view(s, s, e, cam::classic_first_person(0.025),
                                                         nullptr, {}, 1.5, s.time, s.time);
      CHECK(v.fov_y == 1.5);  // the player's lens, jolted or not
      if (std::fabs(v.roll) > std::fabs(turned)) turned = v.roll;
    }
    return turned;
  };
  CHECK_MSG(most(100, false) < -1 * kDeg, std::to_string(most(100, false) / kDeg));
  CHECK(std::fabs(most(100, true)) > 0.3 * kDeg);
  CHECK(most(0, false) == 0 && most(0, true) == 0);  // dead: still
}

TEST(a_blast_is_felt_by_how_near_it_is_and_by_its_kind) {
  const double near = blast_turn(80, cl::BlastFeel::common),
               mid = blast_turn(240, cl::BlastFeel::common);
  CHECK_MSG(near > 2 * mid && mid > 0, std::to_string(near) + " " + std::to_string(mid));
  CHECK(blast_turn(500, cl::BlastFeel::common) == 0);  // past 12 m
  CHECK(blast_turn(500, cl::BlastFeel::great) > 0);
  CHECK(blast_turn(80, cl::BlastFeel::none) == 0);
}

#if SE_BUILT_Q3
TEST(quake_iii_s_rapid_bolts_do_not_shake_the_view) {
  ge::classic::ToldShot shot;
  shot.game = "q3";
  shot.end = ge::classic::ShotEnd::wall;
  shot.weapon = 8;
  CHECK(cl::told_word(shot, {}).feel == cl::BlastFeel::none);
  shot.weapon = 9;
  CHECK(cl::told_word(shot, {}).feel == cl::BlastFeel::common);
  shot.weapon = 5;
  CHECK(!cl::told_word(shot, {}).feel.has_value());
}
#endif

TEST(a_blow_tips_the_head_away_from_it_and_the_game_s_own_kick_stands_aside) {
  // From his right (-y): his head goes left, left side down; the game's own rolls the other way.
  const cl::DemoBlow right{0, 40, {0, -200, 24}}, front{0, 40, {200, 0, 24}};
  const Seen r = struck(right, 1), own = struck(right, 0), f = struck(front, 1);
  CHECK_MSG(r.roll < -1 * kDeg && r.roll > -5.5 * kDeg, std::to_string(r.roll / kDeg));
  CHECK_MSG(own.roll > 1 * kDeg, std::to_string(own.roll / kDeg));
  CHECK_MSG(f.pitch > 0.5 * kDeg && f.pitch < 2.6 * kDeg, std::to_string(f.pitch / kDeg));
  CHECK(std::fabs(f.roll) < 0.1 * kDeg);
  // Harm with no place of its own tips it nowhere.
  const Seen slime = struck({0, 40, {0, 0, 0}}, 1);
  CHECK(slime.pitch == 0 && slime.roll == 0);
  const sh::BrushModel* none = nullptr;
  CHECK(cl::blow_has_place({1, 0, 0}, none) && !cl::blow_has_place({0, 0, 0}, none));
  sh::BrushModel world{};
  world.mins = {-100, -100, 0};
  world.maxs = {300, 100, 200};
  CHECK(!cl::blow_has_place({100, 0, 100}, &world) && cl::blow_has_place({100, 0, 150}, &world));
}

TEST(knocks_are_read_once_a_kick_turned_off_feels_no_blow_and_the_dead_are_still) {
  cl::HeadKnocks k;
  cl::ViewJolt j;
  j.scale = 1;
  cam::Pose p;
  cl::jolt_view(j, true, false, 1.0 / 60, p);
  const auto turn = [&](bool alive) {
    cam::Pose q;
    for (int i = 0; i < 6; i++) q = {}, cl::jolt_view(j, alive, false, 1.0 / 60, q);
    return std::fabs(q.roll) + std::fabs(q.pitch) + std::fabs(q.eye.y);
  };
  cl::knock_blow(k, {0, 1, 0}, 40);
  cl::knocks_on(j, k, 0);
  CHECK(turn(true) > 0);
  CHECK(turn(false) == 0);
  CHECK(turn(true) == 0);  // living again: at rest
  cl::knocks_on(j, k, 0);
  CHECK(turn(true) == 0);  // the same blow is not felt again
  j.blows = false;
  cl::knock_blow(k, {0, 1, 0}, 40);
  cl::knocks_on(j, k, 0);
  CHECK(turn(true) == 0);
  cl::knock_landing(k, 600);  // 15 m/s
  cl::knocks_on(j, k, 0);
  CHECK(turn(true) > 0.02);
}
