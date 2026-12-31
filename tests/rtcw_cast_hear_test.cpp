// Return to Castle Wolfenstein's character hearing: a bullet heard near its strike or along its
// line, a noise in range in sight and out of it, the reaction delays, the look into a bullet frame
// by frame, the look into a noise (the way there, the arrival, the look round, the route look).
//
// ge:summary Tests of Return to Castle Wolfenstein's character hearing and looking into it
// ge:keywords rtcw cast hearing bullet-impact audible-event test
// ge:skill shooter
#include <array>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hear.hpp"

namespace {

namespace sv = shooters_edge::server;
using ge::shooter::Vec3f;

}  // namespace

TEST(rtcw_cast_hear_bullet_near_or_along) {
  struct Step {
    Vec3f origin, start, end;
    bool joined, heard;
  };
  // A listener with an inner radius of 100.
  const std::array<Step, 6> steps{{
      {{0, 0, 0}, {-500, 0, 0}, {90, 0, 0}, true, true},       // struck within the radius
      {{0, 0, 0}, {-500, 0, 0}, {90, 0, 0}, false, false},     // but not in sight of it
      {{0, 40, 0}, {-500, 0, 0}, {-300, 0, 0}, false, true},   // the line taken on passes by
      {{0, 60, 0}, {-500, 0, 0}, {-300, 0, 0}, false, false},  // more than half the radius off
      {{0, 10, 0}, {500, 0, 0}, {800, 0, 0}, false, false},    // fired away from it
      {{0, 0, 0}, {300, 0, 0}, {300, 0, 0}, false, false},     // no line at all
  }};
  for (const Step& st : steps) {
    const sv::RtcwBulletEar ear{st.origin, 100};
    CHECK(sv::rtcw_cast_hears_bullet(ear, st.start, st.end, st.joined) == st.heard);
  }
}

TEST(rtcw_cast_hear_noise_in_range_and_out_of_sight) {
  struct Step {
    float x;
    bool joined, heard;
  };
  // Range 256, hearing scale 2 (512), out of sight a quarter of that (128).
  const std::array<Step, 5> steps{{
      {500, true, true},
      {520, true, false},
      {500, false, false},
      {120, false, true},
      {130, false, false},
  }};
  for (const Step& st : steps) {
    const sv::RtcwNoiseEar ear{{0, 0, 0}, 2, 0.25f};
    CHECK_MSG(sv::rtcw_cast_hears_noise(ear, {st.x, 0, 0}, 256, st.joined) == st.heard,
              std::to_string(st.x));
  }
  ge::core::Rng rng = ge::core::make_rng(3);
  for (int i = 0; i < 200; ++i) {
    const int32_t b = sv::rtcw_cast_hear_delay(sv::RtcwHeard::kBullet, rng);
    const int32_t n = sv::rtcw_cast_hear_delay(sv::RtcwHeard::kNoise, rng);
    CHECK(b >= 100 && b <= 299);
    CHECK(n >= 200 && n <= 499);
  }
}

TEST(rtcw_cast_hear_impact_turn_look_back_watch) {
  using S = sv::RtcwImpactStep;
  sv::RtcwHearing h;
  sv::rtcw_cast_impact_start(h, 1000);
  CHECK(h.impact_ignore_until == 6000 && h.wait_until == 2000 && h.turning && h.look_back);
  struct Step {
    int32_t now;
    bool facing;
    S step;
    int32_t wait_until;
  };
  const std::array<Step, 6> steps{{
      {1050, false, S::kTurn, 2050},
      {1100, true, S::kTurn, 2100},
      {1150, false, S::kLookBack, 4650},
      {1200, false, S::kWatch, 4650},
      {4650, false, S::kWatch, 4650},
      {4700, false, S::kDone, 4650},
  }};
  for (const Step& st : steps) {
    CHECK_MSG(sv::rtcw_cast_impact_step(h, st.facing, st.now) == st.step, std::to_string(st.now));
    CHECK(h.wait_until == st.wait_until);
    CHECK(h.impact_ignore_until == st.now + 800);
  }
}

TEST(rtcw_cast_hear_noise_way_there_and_look_round) {
  using S = sv::RtcwNoiseStep;
  sv::RtcwHearing h;
  h.wait_until = 3000;
  ge::core::Rng rng = ge::core::make_rng(5);
  float yaw = 90;
  struct Step {
    float distance;
    int32_t now;
    bool settled, enemy;
    S step;
  };
  const std::array<Step, 6> steps{{
      {300, 1000, true, false, S::kMove},
      {60, 1050, false, false, S::kMove},  // within reach in the air
      {60, 1100, true, false, S::kArrived},
      {60, 1150, true, false, S::kLook},
      {60, 3050, true, false, S::kDone},
      {60, 3100, true, true, S::kFight},
  }};
  for (const Step& st : steps) {
    sv::RtcwNoiseNow now;
    now.now = st.now;
    now.distance = st.distance;
    now.settled = st.settled;
    now.has_enemy = st.enemy;
    CHECK_MSG(sv::rtcw_cast_noise_step(h, now, yaw, rng) == st.step, std::to_string(st.now));
  }
  // The last look round (at 3050) holds 0.7 to 1.7 s.
  CHECK(h.hunt_look_at >= 3050 + 700 && h.hunt_look_at <= 3050 + 1699);
  sv::RtcwHearing look;
  float y = 90;
  sv::rtcw_cast_hunt_look(look, y, 10, rng);
  const float turn = y < 90 ? 90 - y : y - 90;
  CHECK_MSG(turn >= 44.9f && turn <= 90.1f, std::to_string(y));
  const float held = y;
  sv::rtcw_cast_hunt_look(look, y, 20, rng);  // held until its next look
  CHECK(y == held);
  // Only looking at the route: no look round, done once its wait is over (that very ms).
  sv::RtcwHearing route;
  route.looking = true;
  route.wait_until = 500;
  sv::RtcwNoiseNow at;
  at.distance = 900;
  at.now = 400;
  CHECK(sv::rtcw_cast_noise_step(route, at, y, rng) == S::kLook && y == held);
  at.now = 500;
  CHECK(sv::rtcw_cast_noise_step(route, at, y, rng) == S::kDone);
}
