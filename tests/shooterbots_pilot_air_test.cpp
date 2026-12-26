// The pilot's air strafe (bot/brain/pilot.hpp `air_strafe`): a flight off the line to its
// target turns on the side key with its wish never past 90 degrees off the velocity, so the turn
// takes nothing off the speed. Led into the turn instead (the view 45 degrees ahead of the velocity
// with the side key alone), the wish lay 135 off and braked: on e1m4 a jump over the slime fell
// from 302 units/s to a stop in a tenth of a second and dropped into the pit.
//
// ge:summary Tests for the air strafe: the side key's wish within 90 of the velocity, no brake
// ge:keywords test pilot air air_strafe strafe side-key wish brake jump flight slime e1m4
// ge:skill shooterbots testing
#include <cmath>
#include <string>

#include "bot/brain/pilot.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "check.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/predict.hpp"
#include "shooter_loop_bench.hpp"

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lm = ge::core::libm;
using ge::test::loop::box;

constexpr double kDeg = 180 / ge::core::kPi;

float heading_of(sh::Vec3f v) { return static_cast<float>(lm::atan2(v.y, v.x) * kDeg); }
float speed_of(sh::Vec3f v) { return std::sqrt(v.x * v.x + v.y * v.y); }
float wrap180(float a) {
  while (a > 180) a -= 360;
  while (a <= -180) a += 360;
  return a;
}

// A floor far under the flight: open air for the commands flown.
struct OpenAir {
  sh::ModelData data = sh::build_brush_model({box({-4096, -4096, -64}, {4096, 4096, 0})});
  sh::BrushModel model = data.model();
  sh::MoveWorld world;
  OpenAir() { sh::client_world(model, nullptr, 0, nullptr, 0, world); }
};

// The side key's wish under the view `st`: 90 degrees off it toward the key.
float wish_heading(const sb::AirStrafe& st) { return wrap180(st.yaw - st.side * 90); }

// A flight at 302 units/s heading 90 toward an aim `aim_off` degrees off, its keys from `keys`
// each command; the speed across and the heading after `n` commands.
template <typename Keys>
void fly(const OpenAir& air, float aim_off, int n, Keys keys, float& speed, float& heading) {
  sh::MoveSettings set;
  sh::MoveState s;
  s.origin = {0, 0, 2000};
  s.velocity = {0, 302, 180};
  const float aim = 90 + aim_off;
  for (int i = 0; i < n; i++) {
    const float vh = heading_of(s.velocity);
    const sb::AirStrafe st = keys(vh, wrap180(aim - vh), speed_of(s.velocity));
    sh::MoveCmd c;
    c.msec = 14;
    c.angles = {0, st.yaw, 0};
    c.side = static_cast<int16_t>(st.side * 400);
    sh::run_command(s, c, set, air.world);
  }
  speed = speed_of(s.velocity);
  heading = heading_of(s.velocity);
}

}  // namespace

TEST(the_side_keys_wish_lies_within_90_of_the_velocity_toward_the_turn) {
  for (const float speed : {120.f, 302.f, 450.f, 700.f}) {
    for (const float err : {-120.f, -40.f, -12.f, -5.f, -1.f, 1.f, 5.f, 12.f, 40.f, 120.f}) {
      for (const float cap : {30.f, 0.f}) {
        const sb::AirStrafe st = sb::air_strafe(20, err, speed, cap);
        const float off = wrap180(wish_heading(st) - 20);
        const std::string at = "speed " + std::to_string(speed) + " err " + std::to_string(err) +
                               " cap " + std::to_string(cap);
        CHECK_MSG((off > 0) == (err > 0), at + ": the wish turns away from the aim");
        CHECK_MSG(off <= 90.01f && off >= -90.01f,
                  at + ": the wish lies " + std::to_string(off) +
                      " off the velocity, past 90: it brakes (air_strafe's across)");
      }
    }
  }
}

TEST(a_flight_turned_onto_its_target_keeps_its_speed) {
  const OpenAir air;
  float speed = 0, heading = 0;
  fly(
      air, -25, 24, [](float vh, float err, float v) { return sb::air_strafe(vh, err, v, 30); },
      speed, heading);
  CHECK_MSG(speed >= 302 * 0.98f, "the strafe took the flight from 302 to " +
                                      std::to_string(speed) +
                                      " units/s: its wish lay past 90 off the velocity");
  CHECK_MSG(heading < 90 - 10, "the flight turned only to " + std::to_string(heading) +
                                   " toward an aim at 65: the side key's wish lay too near it");
  // The view led 45 degrees into the turn with the side key alone (as before): it brakes.
  float led_speed = 0, led_heading = 0;
  fly(
      air, -25, 24,
      [](float vh, float err, float) {
        sb::AirStrafe st;
        st.side = err > 0 ? -1.f : 1.f;
        st.yaw = vh - st.side * 45;
        return st;
      },
      led_speed, led_heading);
  CHECK_MSG(led_speed < speed * 0.5f, "the led view kept " + std::to_string(led_speed) +
                                          " units/s: the test no longer "
                                          "shows the brake it guards against");
}

TEST(a_landing_before_a_jump_that_turns_off_is_braked_as_he_comes_down) {
  sb::NavGraph g;
  g.nodes.resize(1);
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.origin = {90, 0, 26};
  s.velocity = {300, 0, -250};
  const sh::Vec3f land{100, 0, 24}, ahead{300, 0, 24}, aside{100, 200, 24};
  sb::pilot_parts::Want w;
  CHECK(!sb::pilot_parts::lands_to_turn(p, s, land, ahead, 13, w));  // straight on: keeps his run
  CHECK(sb::pilot_parts::lands_to_turn(p, s, land, aside, 13, w));
  // The keys push against his flight, whatever way he looks.
  const double yaw = p.yaw / kDeg;
  CHECK(w.forward * lm::cos(yaw) + w.side * lm::sin(yaw) < -0.9);
  s.velocity.z = 200;  // rising
  CHECK(!sb::pilot_parts::lands_to_turn(p, s, land, aside, 13, w));
}

TEST(a_jump_flown_beside_its_line_steers_back_onto_it_before_a_pillar) {
  sh::ModelData data = sh::build_brush_model(
      {box({-512, -512, -64}, {1024, 512, 0}), box({180, 20, 0}, {220, 512, 256})});
  sh::BrushModel model = data.model();
  sh::MoveWorld world;
  sh::client_world(model, nullptr, 0, nullptr, 0, world);
  sb::PilotSense s;
  s.world = &world;
  s.origin = {60, 12, 80};
  const sh::Vec3f from{0, 0, 24}, to{300, 0, 24};
  sh::Vec3f aim{300, 0, 24};
  CHECK(sb::pilot_parts::round_the_wall(s, from, to, aim));
  CHECK(aim.y == 0 && aim.x > 60 && aim.x < 180);
  s.origin.y = -12;  // the open side
  CHECK(!sb::pilot_parts::round_the_wall(s, from, to, aim));
}

TEST(a_jump_over_a_pit_is_steered_to_come_down_on_its_target_where_the_air_lets_it) {
  sb::NavGraph g;
  g.nodes.resize(1);
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sh::MoveSettings q2;
  q2.air_wish_cap = 0;  // no cap on the air's wish
  q2.air_accel = 1;
  const sh::Vec3f home{200, 0, 24};
  sb::PilotSense s;
  s.origin = {0, 0, 60};
  s.velocity = {300, 0, 200};  // 0.62 s to come down: 186 on by then, well enough
  const auto push = [&](sb::pilot_parts::Want& w) {
    const double yaw = w.yaw / kDeg;
    return sh::Vec3f{static_cast<float>(w.forward * lm::cos(yaw) + w.side * lm::sin(yaw)),
                     static_cast<float>(w.forward * lm::sin(yaw) - w.side * lm::cos(yaw)), 0};
  };
  sb::pilot_parts::Want w;
  s.velocity.x = 450;  // long
  CHECK(sb::pilot_parts::fly_home(q2, p, s, home, w));
  CHECK(push(w).x < -0.3);
  s.velocity.x = 150;  // short
  CHECK(sb::pilot_parts::fly_home(q2, p, s, home, w));
  CHECK(push(w).x > 0.3);
  s.velocity = {330, 120, 200};  // beside it
  CHECK(sb::pilot_parts::fly_home(q2, p, s, home, w));
  CHECK(push(w).y < -0.3);
  s.origin.z = 0;  // under it, and not to rise so far
  s.velocity.z = 0;
  CHECK(!sb::pilot_parts::fly_home(q2, p, s, home, w));
}

// Where only a climb back is at stake, a floor a little under the ledge holds him too (e2m5's
// second jump round its hall, braked at its start for a floor 32 lower and dropped into the hall);
// over lava it does not.
TEST(a_landing_on_a_floor_a_little_lower_is_braked_for_over_lava_alone) {
  sh::ModelData data = sh::build_brush_model({box({-512, -512, -320}, {1024, 512, -256}),
                                              box({160, -64, -256}, {240, 64, 0}),
                                              box({240, -64, -256}, {900, 64, -40})});
  sh::BrushModel model = data.model();
  sh::MoveWorld world;
  sh::client_world(model, nullptr, 0, nullptr, 0, world);
  sb::NavGraph g;
  g.nodes.resize(1);
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  const sh::MoveSettings quake;
  sb::PilotSense s;
  s.world = &world;
  s.origin = {0, 0, 60};
  s.velocity = {480, 0, 200};
  sb::pilot_parts::Want w;
  p.drop_jump = true;
  CHECK(!sb::pilot_parts::fly_back(quake, p, s, {200, 0, 24}, 13, w));
  p.harm_far = true;
  CHECK(sb::pilot_parts::fly_back(quake, p, s, {200, 0, 24}, 13, w));
}

// Quake's air adds no speed and takes it off: a jump too long for the ledge is braked, one that
// comes down on it, or against the wall behind it, is left alone.
TEST(a_jump_that_would_land_past_its_ledge_in_quakes_air_is_braked) {
  for (const bool wall : {false, true}) {
    sh::ModelData data = sh::build_brush_model(
        {box({-512, -512, -320}, {1024, 512, -256}), box({160, -64, -256}, {240, 64, 0}),
         box({wall ? 240.f : 900.f, -64, -256}, {1000, 64, 256})});
    sh::BrushModel model = data.model();
    sh::MoveWorld world;
    sh::client_world(model, nullptr, 0, nullptr, 0, world);
    sb::NavGraph g;
    g.nodes.resize(1);
    sb::Pilot p;
    sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
    const sh::MoveSettings quake;
    const sh::Vec3f ledge{200, 0, 24};
    sb::PilotSense s;
    s.world = &world;
    s.origin = {0, 0, 60};
    s.velocity = {300, 0, 200};  // 0.62 s to come down: 186 on, on the ledge
    sb::pilot_parts::Want w;
    CHECK(!sb::pilot_parts::fly_back(quake, p, s, ledge, 13, w));
    s.velocity.x = 480;  // 300 on: past it, or into the wall
    CHECK(sb::pilot_parts::fly_back(quake, p, s, ledge, 13, w) == !wall);
    if (!wall) {
      const double yaw = w.yaw / kDeg;
      CHECK(w.forward * lm::cos(yaw) + w.side * lm::sin(yaw) < -0.9);
    }
    sh::MoveSettings free_air;
    free_air.air_wish_cap = 0;  // `fly_home`'s
    CHECK(!sb::pilot_parts::fly_back(free_air, p, s, ledge, 13, w));
  }
}

// bunk1's gate beam over the lava, 330 under the walk above: come down on it with the walk's speed
// on him he slid off.
TEST(a_drop_onto_a_beam_over_a_killing_box_is_told_from_one_onto_a_floor) {
  sh::ModelData data = sh::build_brush_model({box({-512, -512, -320}, {1024, 512, -256}),
                                              box({-512, -16, -256}, {200, 16, 0}),
                                              box({400, -512, -256}, {1024, 512, 0})});
  sh::BrushModel model = data.model();
  sh::MoveWorld world;
  sh::client_world(model, nullptr, 0, nullptr, 0, world);
  sb::NavGraph g;
  g.nodes.resize(1);
  g.harm = {0};
  g.set.spacing = 32;
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {1};
  g.hurt_boxes.push_back({{-512, -512, -256}, {400, 512, -200}});
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.world = &world;
  CHECK(sb::pilot_parts::drops_by_harm(p, s, {0, 0, 24}));
  CHECK(!sb::pilot_parts::drops_by_harm(p, s, {700, 0, 24}));
}
