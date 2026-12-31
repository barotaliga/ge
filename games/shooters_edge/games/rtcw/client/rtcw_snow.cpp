// Columns of snow and bubbles (rtcw_snow.hpp).
//
// ge:summary Reads a level's columns of snow and bubbles, moves their flakes, turns them to the eye
// ge:keywords rtcw rtcw_snow snow bubble column flake
// ge:skill render
// ge:test tests/rtcw_snow_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_snow.hpp"

#include <algorithm>
#include <array>
#include <sstream>

namespace shooters_edge::client {

namespace {

float up_to(ge::core::Rng& dice, float most) {
  return static_cast<float>(ge::core::range(dice, 0, 1)) * most;
}
float aside(ge::core::Rng& dice, float most) {
  return static_cast<float>(ge::core::range(dice, -1, 1)) * most;
}

void stray(RtcwSnow::Flake& f, const RtcwColumn& c, ge::core::Rng& dice) {
  if (!c.stirred) return;
  const float most = c.bubbles ? 4.0f : 16.0f;
  f.rate[0] = aside(dice, most), f.rate[1] = aside(dice, most);
}

void fill(RtcwSnow& snow, ge::core::Rng& dice) {
  constexpr float kSpeed = 50, kStirred = 65;
  snow.flakes.clear();
  for (size_t n = 0; n < snow.columns.size(); ++n) {
    const RtcwColumn& c = snow.columns[n];
    for (int32_t k = 0; k < c.count; ++k) {
      RtcwSnow::Flake& f = snow.flakes.emplace_back();
      f.column = n, f.bubble = c.bubbles;
      f.at[0] = c.at[0] + aside(dice, c.half), f.at[1] = c.at[1] + aside(dice, c.half);
      f.at[2] = c.at[2] + (c.to - c.at[2]) * up_to(dice, 1);
      const float speed = c.stirred ? kStirred : kSpeed;
      f.rate[2] = c.bubbles ? speed + (c.stirred ? 0 : aside(dice, 10)) : -speed;
      if (c.bubbles) f.half = 1 + aside(dice, 0.5f);
      stray(f, c, dice);
    }
  }
}

}  // namespace

RtcwColumn rtcw_column(const std::string& text) {
  constexpr std::array<float, 8> kHalves = {256, 128, 64, 32, 8, 16, 32, 64};
  constexpr size_t kBubbles = 4;
  constexpr int32_t kMost = 1024;
  std::istringstream words(text);
  RtcwColumn c;
  size_t kind = kHalves.size();
  float x = 0, y = 0;
  int32_t count = 0, stirred = 0;
  if (!(words >> kind >> c.at[0] >> c.at[1] >> c.at[2] >> x >> y >> c.to >> count >> stirred))
    return {};
  if (kind >= kHalves.size()) return {};
  c.bubbles = kind >= kBubbles;
  c.stirred = stirred != 0;
  c.half = kHalves[kind];
  // One that goes the wrong way, or nowhere, holds nothing.
  if (c.bubbles ? c.to <= c.at[2] : c.to >= c.at[2]) return {};
  c.count = std::clamp(count, 0, kMost);
  return c;
}

void step_rtcw_snow(RtcwSnow& snow, std::span<const RtcwColumn> columns, int32_t now_ms,
                    ge::core::Rng& dice) {
  if (now_ms < snow.now_ms || !std::ranges::equal(snow.columns, columns)) {
    snow.columns.assign(columns.begin(), columns.end());
    snow.now_ms = now_ms;
    fill(snow, dice);
    return;
  }
  const float seconds = static_cast<float>(now_ms - snow.now_ms) * 0.001f;
  snow.now_ms = now_ms;
  for (RtcwSnow::Flake& f : snow.flakes) {
    const RtcwColumn& c = snow.columns[f.column];
    for (size_t i = 0; i < 3; ++i) f.at[i] += f.rate[i] * seconds;
    const bool through = c.bubbles ? f.at[2] > c.to : f.at[2] < c.to;
    if (!through) continue;
    if (c.bubbles)
      f.at[2] = c.at[2] + aside(dice, 4);
    else
      while (f.at[2] < c.to) f.at[2] += c.at[2] - c.to;
    stray(f, c, dice);
  }
}

bool rtcw_flake_look(const RtcwSnow::Flake& flake, const RtcwGlowEye& eye, RtcwPuffLook* out,
                     float reach) {
  float off = 0, ahead = 0;
  for (size_t i = 0; i < 3; ++i) {
    const float way = flake.at[i] - eye.at[i];
    off += way * way;
    ahead += way * eye.axes[0][i];
  }
  if (off > reach * reach || ahead <= 0) return false;
  constexpr float kSides[4][2] = {{1, -1}, {-1, -1}, {-1, 1}, {1, 1}};  // left, up
  for (size_t n = 0; n < 4; ++n)
    for (size_t i = 0; i < 3; ++i)
      out->corners[n][i] =
          flake.at[i] +
          (kSides[n][0] * eye.axes[1][i] + kSides[n][1] * eye.axes[2][i]) * flake.half;
  std::fill_n(out->colour, 4, uint8_t{255});
  return true;
}

}  // namespace shooters_edge::client
