// What missiles leave behind: smoke by the clock, a grenade's ribbon, a charge's light, a puff's
// picture and size.
//
// ge:summary Tests: trails laid alike at any frame rate, ribbons fading, puffs' pictures, lights
// ge:keywords rtcw rtcw_trails rtcw_puff rocket grenade ribbon smoke dye dynamite light
// ge:skill render testing

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_puff.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"

namespace cl = shooters_edge::client;

namespace {

constexpr int32_t kStart = 1000;

cl::RtcwSceneFlight flight(cl::RtcwTrailKind trail) {
  cl::RtcwSceneFlight f;
  f.entity = 70;
  f.trail = trail;
  f.path.kind = ge::gen3::PathKind::linear;
  f.path.time = kStart;
  f.path.delta = {1000, 0, 0};
  return f;
}

// The trail of `f` after `ms` of flight, told every `step` ms.
cl::RtcwTrails flown(const cl::RtcwSceneFlight& f, int32_t ms, int32_t step, bool wet = false) {
  cl::RtcwTrails out;
  ge::core::Rng dice = ge::core::make_rng(3);
  const auto water = [wet](const float(&)[3]) { return wet; };
  for (int32_t now = kStart; now <= kStart + ms; now += step)
    cl::step_rtcw_trails(out, std::span(&f, 1), now, dice, water);
  return out;
}

cl::RtcwGlowEye eye_at(float x, float y) {
  cl::RtcwGlowEye eye;
  eye.at[0] = x, eye.at[1] = y;
  eye.axes = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};  // looks along +y
  return eye;
}

}  // namespace

TEST(rtcw_a_rocket_smokes_alike_at_any_frame_rate) {
  const cl::RtcwSceneFlight rocket = flight(cl::RtcwTrailKind::kSmoke);
  const cl::RtcwTrails fine = flown(rocket, 200, 10), coarse = flown(rocket, 200, 50);
  CHECK(fine.puffs.size() == 20);
  CHECK(coarse.puffs.size() == 20);
  for (size_t n = 0; n < fine.puffs.size(); ++n)
    CHECK(fine.puffs[n].at[0] == coarse.puffs[n].at[0]);
  CHECK(std::abs(fine.puffs[4].at[0] - 50) < 0.01f);
}

TEST(rtcw_nothing_smokes_at_rest_or_under_water_but_dye) {
  cl::RtcwSceneFlight still = flight(cl::RtcwTrailKind::kSmoke);
  still.path.kind = ge::gen3::PathKind::still;
  CHECK(flown(still, 200, 50).puffs.empty());
  CHECK(flown(flight(cl::RtcwTrailKind::kSmoke), 200, 50, true).puffs.empty());
  cl::RtcwSceneFlight marker = flight(cl::RtcwTrailKind::kDye);
  marker.path.kind = ge::gen3::PathKind::still;
  marker.blue = true;
  const cl::RtcwTrails dyed = flown(marker, 300, 50, true);
  CHECK(!dyed.puffs.empty());
  for (const cl::RtcwPuff& p : dyed.puffs) CHECK(p.colour[2] == 255 && p.colour[0] < 255);
}

TEST(rtcw_a_ribbon_fades_with_its_joints_and_outlives_its_grenade) {
  cl::RtcwTrails trails = flown(flight(cl::RtcwTrailKind::kRibbon), 300, 50);
  CHECK(trails.ribbons.size() == 1);
  std::vector<cl::RtcwRibbonPiece> strip;
  cl::rtcw_ribbon_strip(trails.ribbons[0], eye_at(150, -400), kStart + 300, &strip);
  CHECK(strip.size() + 1 == trails.ribbons[0].joints.size());
  CHECK(strip.front().strength[0] == 0);  // clear at the grenade
  CHECK(strip.front().strength[1] > 60);
  CHECK(strip.back().strength[1] == 0);  // and at its first joint
  CHECK(strip.back().along[0] > 0);
  // Close by it is not seen.
  strip.clear();
  cl::rtcw_ribbon_strip(trails.ribbons[0], eye_at(150, -40), kStart + 300, &strip);
  for (const cl::RtcwRibbonPiece& p : strip) CHECK(p.strength[0] == 0 && p.strength[1] == 0);

  ge::core::Rng dice = ge::core::make_rng(3);
  const auto dry = [](const float(&)[3]) { return false; };
  cl::step_rtcw_trails(trails, {}, kStart + 600, dice, dry);
  CHECK(!trails.ribbons[0].joints.empty());
  CHECK(trails.laid.empty());
  cl::step_rtcw_trails(trails, {}, kStart + 1400, dice, dry);
  CHECK(trails.ribbons[0].joints.empty());
}

TEST(rtcw_a_charge_glows_yellow_then_beats_red) {
  cl::RtcwSceneFlight charge = flight(cl::RtcwTrailKind::kNone);
  charge.charge = true;
  const cl::RtcwTrails loose = flown(charge, 100, 50);
  CHECK(loose.lights.size() == 1);
  CHECK(loose.lights[0].colour[1] == 1);
  CHECK(loose.lights[0].reach > 300 && loose.lights[0].reach < 310);
  charge.armed_ms = kStart;
  const cl::RtcwTrails armed = flown(charge, 2000, 50);
  CHECK(armed.lights[0].colour[0] == 1 && armed.lights[0].colour[1] == 0);
  CHECK(armed.lights[0].reach >= 200 && armed.lights[0].reach <= 500);
}

TEST(rtcw_a_puff_plays_its_pictures_and_grows) {
  const std::vector<std::string> pictures = cl::rtcw_puff_pictures();
  const auto shows = [&](const cl::RtcwPuffLook& l, std::string_view name) {
    return pictures[static_cast<size_t>(l.picture)] == name;
  };
  cl::RtcwPuff puff;
  puff.kind = cl::RtcwPuffKind::kFlame;
  puff.at[1] = 100;
  puff.for_ms = 450;
  puff.size = 5, puff.grown = 15;
  cl::RtcwPuffLook look;
  CHECK(cl::rtcw_puff_look(puff, eye_at(0, 0), 0, &look));
  CHECK(shows(look, "twiltb21"));
  CHECK(cl::rtcw_puff_look(puff, eye_at(0, 0), 225, &look));
  CHECK(shows(look, "twiltb223"));
  CHECK(std::abs(look.corners[2][2] - look.corners[1][2] - 20) < 0.01f);
  CHECK(!cl::rtcw_puff_look(puff, eye_at(0, 0), 451, &look));
  CHECK(!cl::rtcw_puff_look(puff, eye_at(0, 95), 225, &look));  // the eye is in it
  puff.kind = cl::RtcwPuffKind::kDye;
  CHECK(cl::rtcw_puff_look(puff, eye_at(0, 0), 225, &look));
  CHECK(shows(look, "smokePuff"));
  CHECK(look.colour[3] == 127);
}

TEST(rtcw_a_matchs_missile_leaves_bubbles_under_water_only) {
  cl::RtcwSceneFlight f = flight(cl::RtcwTrailKind::kRibbon);
  CHECK(flown(f, 0, 50, true).puffs.empty());
  f.bubble = 2;
  f.origin[0] = 50;  // where it is 50 ms on
  const cl::RtcwTrails under = flown(f, 50, 50, true);
  CHECK(under.puffs.size() == 6 || under.puffs.size() == 7);  // one every 8 units
  for (const cl::RtcwPuff& p : under.puffs) {
    CHECK(p.kind == cl::RtcwPuffKind::kBubble && p.size == 2 && p.grown == 2);
    CHECK(p.drift[2] >= 15 && p.drift[2] <= 25);
    CHECK(p.for_ms >= 1000 && p.for_ms <= 1250);
  }
  CHECK(flown(f, 50, 50).puffs.empty());
}
