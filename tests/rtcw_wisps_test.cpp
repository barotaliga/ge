// The wisps that rise from bodies (shooters_edge/games/rtcw/client/rtcw_wisps.cpp): by the clock at
// any frame rate, thinner as a barrel cools, and breath every few seconds.
//
// ge:summary Barrel smoke, cigarettes and breath: how many wisps, how strong, at any frame rate
// ge:keywords rtcw rtcw_wisps smoke barrel cigarette breath test
// ge:skill testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_wisps.hpp"

namespace {

namespace cl = shooters_edge::client;

// What `body` gives off in `for_ms` from `kStart`, a frame every `frame_ms`.
constexpr int32_t kStart = 5000;
std::vector<cl::RtcwPuff> given_off(const cl::RtcwWispBody& body, int32_t for_ms,
                                    int32_t frame_ms = 4) {
  cl::RtcwWisps wisps;
  cl::RtcwTrails trails;
  ge::core::Rng dice = ge::core::make_rng(3);
  for (int32_t t = 0; t <= for_ms; t += frame_ms)
    cl::step_rtcw_wisps(wisps, {&body, 1}, trails, kStart + t, dice);
  return trails.puffs;
}

}  // namespace

TEST(rtcw_a_tube_smokes_for_a_second_thinner_and_thinner) {
  const cl::RtcwWispBody body{
      .barrel = cl::RtcwBarrel::kTube, .muzzle = {1, 2, 3}, .shot_ms = kStart};
  const auto wisps = given_off(body, 4000);
  CHECK_MSG(wisps.size() >= 15 && wisps.size() <= 18, std::to_string(wisps.size()));
  CHECK(std::ranges::is_sorted(wisps, [](const cl::RtcwPuff& a, const cl::RtcwPuff& b) {
    return a.colour[3] > b.colour[3];
  }));
  CHECK(wisps.front().colour[3] > 50 && wisps.back().colour[3] < 10);
  CHECK(wisps.front().at[2] == 3);
}

TEST(rtcw_a_barrel_smokes_after_a_shot_and_longer_when_hot) {
  cl::RtcwWispBody body{.barrel = cl::RtcwBarrel::kSmokes, .shot_ms = kStart};
  const size_t shot = given_off(body, 4000).size();
  CHECK(shot >= 7 && shot <= 9);
  body.hot_ms = kStart;
  CHECK(given_off(body, 4000).size() > shot + 70);
  body.barrel = cl::RtcwBarrel::kCold;
  CHECK(given_off(body, 4000).empty());
}

TEST(rtcw_a_cigarette_smokes_alike_at_any_frame_rate) {
  const cl::RtcwWispBody body{.cigarette = std::array{0.0f, 0.0f, 60.0f}};
  const auto fast = given_off(body, 7000, 4), slow = given_off(body, 7000, 20);
  CHECK(std::abs(static_cast<int>(fast.size()) - static_cast<int>(slow.size())) < 4);
  CHECK(fast.size() > 190);
}

TEST(rtcw_a_broken_gun_smokes_thin_and_grey_and_comes_up_before_it_fades) {
  const cl::RtcwWispBody body{.broken = std::array{0.0f, 0.0f, 60.0f}};
  const auto puffs = given_off(body, 8000);
  CHECK(puffs.size() >= 79 && puffs.size() <= 81);
  bool light = false, dark = false;
  for (const cl::RtcwPuff& p : puffs) {
    CHECK(p.kind == cl::RtcwPuffKind::kDye && p.for_ms >= 1500 && p.for_ms < 2000);
    CHECK(p.colour[0] == p.colour[2] && p.colour[3] == 102);
    CHECK(p.size >= 15 && p.size <= 25 && p.drift[2] >= 10);
    light = light || p.colour[0] > 200;
    dark = dark || p.colour[0] < 50;
  }
  CHECK(light && dark);
  const cl::RtcwGlowEye eye{.at = {-300, 0, 60}, .axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}};
  const auto look = [&](int32_t age) {
    cl::RtcwPuffLook out;
    CHECK(cl::rtcw_puff_look(puffs[0], eye, puffs[0].from_ms + age, &out));
    return out;
  };
  CHECK(look(100).colour[3] < look(400).colour[3] && look(500).colour[3] > 100);
  CHECK(look(500).colour[3] > look(1000).colour[3]);
  const cl::RtcwPuffLook early = look(500), late = look(1400);
  const auto across = [](const cl::RtcwPuffLook& l) {
    const float y = l.corners[0][1] - l.corners[2][1], z = l.corners[0][2] - l.corners[2][2];
    return y * y + z * z;
  };
  CHECK(across(late) > 2 * across(early));
}

TEST(rtcw_a_burnt_barrel_smokes_black_and_thick) {
  const cl::RtcwWispBody body{.charred = std::array{0.0f, 0.0f, 0.0f}};
  const auto puffs = given_off(body, 7500);
  CHECK(puffs.size() >= 99 && puffs.size() <= 101);
  for (const cl::RtcwPuff& p : puffs) {
    CHECK(p.colour[0] <= 26 && p.colour[3] == 255);
    CHECK(p.size >= 40 && p.size <= 110 && p.drift[2] >= 50 && p.rises_ms == 0);
  }
}

TEST(rtcw_breath_comes_every_three_or_four_seconds) {
  const cl::RtcwWispBody body{.mouth = std::array{0.0f, 0.0f, 60.0f}, .breath = {5, 0, 8}};
  const auto puffs = given_off(body, 20000);
  CHECK_MSG(puffs.size() >= 5 && puffs.size() <= 7, std::to_string(puffs.size()));
  CHECK(std::ranges::all_of(
      puffs, [](const cl::RtcwPuff& p) { return p.kind == cl::RtcwPuffKind::kBreath; }));
  // It comes up before it fades.
  const cl::RtcwGlowEye eye{.at = {-100, 0, 60}, .axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}};
  const auto strength = [&](int32_t age) {
    cl::RtcwPuffLook look;
    return cl::rtcw_puff_look(puffs[0], eye, puffs[0].from_ms + age, &look) ? int(look.colour[3])
                                                                            : -1;
  };
  CHECK(strength(50) < strength(200) && strength(200) < strength(400));
  CHECK(strength(400) > strength(1200) && strength(1200) > strength(1900));
}
