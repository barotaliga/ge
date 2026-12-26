// WHAT A FIGHT DOES TO THE VIEW (games/shooters_edge/client/view_jolt.hpp, v_jolt) as the games
// tell it: a blast is felt by how near it is and by its kind; a blow tips a watched player's head
// AWAY from where it came from, a fall's or slime's harm (from the middle of the map) not at all,
// and at a strength of 0 the view is the game's own, bit for bit; dead or cut, all is still.
// Quake II's own hit kick and landing dip are found in the view its server sends
// (q2_own_kick.hpp): what is left once they are taken off is the view of the same walk with no
// blow and no fall in it, and running, strafing and shooting alone are never taken for either.
//
// ge:summary Tests: blasts, blows and landings on a game's view; Quake II's own kick taken off
// ge:keywords test v_jolt view-jolt blast blow landing HeadKnocks q2-own-kick damage-kick
// ge:skill shooter camera testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demo_eyes.hpp"
#include "shooters_edge/client/told_shots.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/view_jolt.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/q2/client/q2_own_kick.hpp"
#include "shooters_edge/q2/defs/q2_view.hpp"
#endif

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
      if (i == 5 && blast)
        cl::blast_on(e.jolt, cl::engine_point(s.eye), cl::BlastFeel::common);
      if (i == 5 && !blast) cl::knock_blow(s.knocks, {0, 1, 0}, 40);  // from his right
      const ge::render::FrameView v = cl::demo_eyes_view(s, s, e, cam::classic_first_person(0.025),
                                                         nullptr, {}, 1.5, s.time, s.time);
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

#if SE_BUILT_Q2
namespace {

// Quake II's view of three seconds of running at `velocity`, a rules frame at a time; a blow of 40
// from his right at frame 8 and a fall at frame 18 when `struck`.
struct Walk {
  std::vector<ge::classic::Q2View> views;
  std::vector<cl::Q2OwnShare> own;
  cl::HeadKnocks knocks;
};
Walk walk(sh::Vec3f velocity, bool struck) {
  Walk w;
  ge::classic::Q2ViewState st;
  cl::Q2OwnKick k;
  int stock = 100;
  for (int i = 0; i < 30; i++) {
    ge::classic::Q2ViewIn in;
    in.velocity = velocity;
    in.view_angles = {0, 90, 0};  // looking along +y: his right is +x
    const bool blow = struck && i == 8, falling = struck && (i == 16 || i == 17),
               land = struck && i == 18;
    if (blow) ge::classic::q2_view_blow(st, 40, 60, {100, 0, 0}), stock -= 40;
    if (falling) in.on_ground = false, in.velocity.z = -600;
    if (land) ge::classic::q2_view_fall(st, 36);
    in.health = static_cast<float>(stock);
    w.views.push_back(ge::classic::step_q2_view(st, {}, in));
    w.own.push_back(cl::step_q2_own_kick(k,
                                         {.time = 5 + i * 0.1,
                                          .kick = w.views.back().kick,
                                          .view_angles = in.view_angles,
                                          .velocity = in.velocity,
                                          .on_ground = in.on_ground,
                                          .hurt = blow,
                                          .stock = stock},
                                         w.knocks));
  }
  return w;
}

}  // namespace

TEST(a_recording_copied_to_read_ahead_leaves_the_first_its_own_blow) {
  std::shared_ptr<void> slot;
  cl::q2_own_kick_in(slot).pitch = 3;
  std::shared_ptr<void> ahead = slot;
  cl::q2_own_kick_in(ahead).pitch = 7;
  CHECK(cl::q2_own_kick_in(slot).pitch == 3 && cl::q2_own_kick_in(ahead).pitch == 7);
}

TEST(quake_ii_s_own_kick_and_dip_are_found_in_its_view_and_nothing_else_is) {
  for (const sh::Vec3f velocity :
       {sh::Vec3f{0, 0, 0}, sh::Vec3f{0, 300, 0}, sh::Vec3f{300, 0, 0}, sh::Vec3f{-200, 220, 0}}) {
    const Walk calm = walk(velocity, false), hit = walk(velocity, true);
    CHECK(calm.knocks.taken == 0);
    for (const cl::Q2OwnShare& o : calm.own) CHECK(o.kick.x == 0 && o.kick.z == 0 && o.eye == 0);
    if (hit.knocks.taken != 2) {
      CHECK_MSG(false, std::to_string(hit.knocks.taken) + " knocks told");
      continue;
    }
    const cl::HeadKnock &blow = hit.knocks.last[0], &land = hit.knocks.last[1];
    CHECK(blow.kind == cl::HeadKnock::Kind::blow && blow.amount == 40);
    CHECK_MSG(blow.way.x < 0 && std::fabs(blow.way.y) < 0.35f * std::fabs(blow.way.x),
              std::to_string(blow.way.x) + " " + std::to_string(blow.way.y));  // to his left
    CHECK(land.kind == cl::HeadKnock::Kind::landing && land.amount == 600);
    double worst = 0, eye = 0;
    for (size_t i = 0; i < hit.views.size(); i++) {
      const sh::Vec3f left = hit.views[i].kick - hit.own[i].kick - calm.views[i].kick;
      worst = std::max({worst, std::fabs(double(left.x)), std::fabs(double(left.z))});
      eye = std::max(
          eye, std::fabs(double(hit.views[i].offset.z - hit.own[i].eye - calm.views[i].offset.z)));
    }
    // The stride's own step in the frame of the blow or the landing goes with them: a degree.
    CHECK_MSG(worst < 1.5, std::to_string(worst) + " degrees left");
    CHECK_MSG(eye < 1.5, std::to_string(eye) + " units left");
  }
}
#endif
