// What a level blows out (rtcw_hits.hpp): its columns of smoke, steam and gas, puffs of dust, what
// runs from a pipe that was shot, and oil spread on a floor.
//
// ge:summary Smoke columns, steam, dust, leaking pipes and oil slicks of a Wolfenstein level
// ge:keywords rtcw rtcw_hits smoke-column target_smoke steam dust props_dust leak func_leaky
// ge:keywords oil-slick oil-drop flamebarrel client
// ge:skill render
// ge:test tests/rtcw_blown_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "shooters_edge/games/rtcw/client/rtcw_hit_scene.hpp"

namespace shooters_edge::client {

namespace {

using hit_scene::along;
using hit_scene::of;
using hit_scene::Scene;
using hit_scene::V3;
using Puff = RtcwPuffKind;

constexpr V3 kUp{0, 0, 1};
constexpr float kSpins = 48;  // degrees a second, at most

// A wisp blown along `way`, the faster the longer it has flown.
void wisp(Scene& s, const V3& at, const V3& way, float force) {
  constexpr float kSpeed = 8;
  const V3 drift{way[0] * kSpeed, way[1] * kSpeed, way[2] * kSpeed};
  RtcwPuff& p = s.puff(Puff::kHaze, at, drift, 1000);
  p.size = 8 + static_cast<float>(s.whole(3)), p.across = 8 + static_cast<float>(s.whole(3));
  p.grown = 2 * p.size, p.spread = 2 * p.across;
  p.spin = s.aside(120);
  for (size_t i = 0; i < 3; ++i) p.gains[i] = way[i] * force;
  p.colour[3] = 63;
}

// A drop of what runs out of a pipe. A pipe loses its force as the level grows old.
void drop(Scene& s, const RtcwLeaking& l) {
  constexpr float kForce = 16, kHalfAfter = 10000;
  const float force = l.force * kForce * kHalfAfter / (static_cast<float>(s.now) + kHalfAfter);
  RtcwPuff& p = s.puff(Puff::kOil, of(l.at), along({}, of(l.way), force), 2000);
  p.size = p.grown = 2;
  p.pull = 20;
  p.holds_ms = p.for_ms;
  p.colour[0] = 56, p.colour[1] = p.colour[2] = 0, p.colour[3] = 127;
}

}  // namespace

void hit_scene::smoke(Scene& s, const RtcwSceneHit& hit) {
  constexpr int32_t kDrifts = 1, kWisp = 2, kGun = 3, kWhite = 4, kGas = 5, kSteam = 7;
  const V3 at = of(hit.at), way = of(hit.way);
  const RtcwBlown& b = hit.blown;
  if (hit.stuff == kSteam) return wisp(s, at, kUp, 20);
  RtcwPuff& p = s.puff(Puff::kColumn, at, {}, b.for_ms);
  p.size = b.size, p.grown = b.grown;
  p.holds_ms = b.holds_ms;
  p.spin = s.aside(kSpins);
  const auto blow = [&](float ahead, float stray, float rise) {
    for (size_t i = 0; i < 2; ++i) p.drift[i] = way[i] * ahead + s.aside(stray);
    p.drift[2] = b.falls ? -rise : rise;
  };
  constexpr float kSlow = 5;
  switch (hit.stuff) {
    case kDrifts:
      p.size = p.grown = 8, p.spin = 0;
      return blow(0, 0, kSlow);
    case kWisp:
      p.size = 4, p.grown = 8;
      return blow(0, 0, kSlow);
    case kGun:
      p.kind = Puff::kDirty;
      p.size = p.grown = 40 + s.aside(8), p.spin = 0;
      return blow(128, 64, 15 + s.aside(16));
    case kGas:
      p.colour[0] = 107, p.colour[1] = 84, p.colour[2] = 48, p.colour[3] = 191;
      return blow(32, 16, 4 + s.aside(2));
    case kWhite:
      std::fill_n(p.colour, 3, uint8_t{127});
      return blow(1, p.size, b.rise);
    default:
      // The last of the soot's pictures comes twice as often as the others.
      p.kind = Puff::kSoot;
      p.choice = std::min(4, s.whole(5));
      return blow(1, p.size, b.rise);
  }
}

void hit_scene::dust(Scene& s, const RtcwSceneHit& hit) {
  const bool great = hit.stuff != 0;
  const float size = great ? 32.0f : 16.0f;
  V3 way = of(hit.way);
  const float far = unit(way);
  const auto count = std::max(1, static_cast<int32_t>(std::ceil(far / size)));
  for (int32_t n = 1; n <= count; ++n) {
    const float turn = s.up_to(6000);
    const int32_t for_ms = far > 0 ? 4500 + s.whole(7000) - 3500 : 750 + s.whole(1000) - 500;
    RtcwPuff& p = s.puff(Puff::kGrave, along(of(hit.at), way, -size * static_cast<float>(n)),
                         {s.aside(6), s.aside(6), s.up_to(20)}, for_ms);
    p.size = p.grown = far > 0 ? size : size * 0.2f;
    p.turn = turn;
    if (great)
      std::fill_n(p.colour, 3, uint8_t{127});
    else
      p.colour[0] = 107, p.colour[1] = 84, p.colour[2] = 48;
    p.colour[3] = 191;
  }
}

void hit_scene::leak(Scene& s, const RtcwSceneHit& hit) {
  constexpr size_t kMost = 64;
  if (s.hits.leaks.size() >= kMost) s.hits.leaks.erase(s.hits.leaks.begin());
  RtcwLeaking& l = s.hits.leaks.emplace_back();
  std::copy_n(hit.at, 3, l.at);
  std::copy_n(hit.way, 3, l.way);
  l.stuff = hit.stuff;
  l.force = static_cast<float>(hit.mass);
  l.next_ms = s.now;
  l.until_ms = s.now + hit.blown.for_ms;
}

void hit_scene::slick(Scene& s, const RtcwSceneHit& hit) {
  constexpr size_t kMost = 32;
  if (s.hits.slicks.size() >= kMost) s.hits.slicks.erase(s.hits.slicks.begin());
  RtcwSlick& k = s.hits.slicks.emplace_back();
  std::copy_n(hit.at, 3, k.at);
  k.at[2] += 0.55f + s.aside(0.5f);
  k.of = hit.mass;
  k.size = 8, k.grown = 16;
  if (hit.blown.size > 0 || hit.blown.grown > 0) k.size = hit.blown.size, k.grown = hit.blown.grown;
  k.turn = s.up_to(179);
  k.since_ms = s.now;
  k.for_ms = hit.blown.for_ms > 0 ? hit.blown.for_ms : 60000;
}

void hit_scene::step_leaks(Scene& s) {
  constexpr int32_t kOil = 1, kWater = 2, kWine = 4, kSteam = 3;
  std::erase_if(s.hits.leaks, [&s](const RtcwLeaking& l) { return s.now > l.until_ms; });
  for (RtcwLeaking& l : s.hits.leaks) {
    if (s.now < l.next_ms) continue;
    const bool runs = l.stuff == kOil || l.stuff == kWater || l.stuff == kWine;
    l.next_ms = s.now + (runs ? 50 : 100);
    if (runs)
      drop(s, l);
    else
      wisp(s, of(l.at), l.stuff == kSteam ? of(l.way) : kUp, l.stuff == kSteam ? l.force : 20);
  }
}

void rtcw_slick_corners(const RtcwSlick& slick, int32_t now_ms, float (&out)[4][3]) {
  const float part = std::clamp(
      static_cast<float>(now_ms - slick.since_ms) / static_cast<float>(slick.for_ms), 0.0f, 1.0f);
  const float half = slick.size + (slick.grown - slick.size) * part;
  const float angles[3] = {0, slick.turn, 0};
  const ge::gen3::FigureAxes axes = ge::gen3::figure_axes(angles);
  constexpr float kSides[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
  for (size_t n = 0; n < 4; ++n)
    for (size_t i = 0; i < 3; ++i)
      out[n][i] = slick.at[i] + (axes[0][i] * kSides[n][0] + axes[1][i] * kSides[n][1]) * half;
}

}  // namespace shooters_edge::client
