// What a gun throws out as it fires (rtcw_spent.hpp).
//
// ge:summary Spent cases and the panzerfaust's tube: where they leave, how fast, how long they lie
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_spent brass shell-casing eject client
// ge:skill render
// ge:test tests/rtcw_spent_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_spent.hpp"

#include <algorithm>

#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hit_scene.hpp"

namespace shooters_edge::client {

namespace {

using hit_scene::Scene;
using hit_scene::V3;
namespace g3 = ge::gen3;

constexpr float kInWater = 0.1f;  // of its speed
constexpr float kBounces = 0.4f;  // of its speed

// `v`, told as forward, left and up of whoever faces along `axes`, in the world.
V3 turned(const g3::FigureAxes& axes, const V3& v) {
  V3 out{};
  for (size_t i = 0; i < 3; ++i) out[i] = axes[0][i] * v[0] + axes[1][i] * v[1] + axes[2][i] * v[2];
  return out;
}

// Each lies up to a quarter longer than `lies_ms`, a tube far longer than any case.
void spend(Scene& s, const RtcwShooter& from, int32_t lies_ms) {
  const bool tube = from.throws == RtcwSpent::kTube;
  const V3 beside = tube ? V3{-24, -4, 24} : from.mounted ? V3{32, -4, 0} : V3{20, -4, 24};
  const V3 thrown = tube ? V3{16, -200, 0} : V3{16, -50 + s.aside(40), 100 + s.aside(50)};
  const g3::FigureAxes axes = g3::figure_axes(from.angles);
  const V3 out = turned(axes, beside), rate = turned(axes, thrown);
  RtcwHits::Piece& p = s.hits.pieces.emplace_back();
  const bool small = from.breech.has_value() && !tube && !from.mounted;
  for (size_t i = 0; i < 3; ++i) p.at[i] = small ? (*from.breech)[i] : from.at[i] + out[i];
  p.path.kind = g3::PathKind::gravity;
  p.path.time = s.now - s.whole(15);
  p.path.base = {p.at[0], p.at[1], p.at[2]};
  const float slowed = s.world.wet(p.at) ? kInWater : 1;
  p.path.delta = {rate[0] * slowed, rate[1] * slowed, rate[2] * slowed};
  p.keeps = kBounces * slowed;
  p.from_ms = p.laid_ms = s.now;
  if (tube) {
    p.model = static_cast<int32_t>(kRtcwSpentTube);
    p.size = 3;
    p.turned[1] = from.angles[1];
    p.smokes = true;
    p.thins.over_s = 5;
    p.until_ms = s.now + 8 * lies_ms + s.whole(lies_ms);
    return;
  }
  p.model = static_cast<int32_t>(small ? kRtcwSpentSmallCase : kRtcwSpentCase);
  for (float& turn : p.turned) turn = static_cast<float>(s.whole(31));
  p.until_ms = s.now + lies_ms + s.whole(lies_ms / 4);
}

// The less, the longer it has lain.
void smoke_on(Scene& s, const RtcwHits::Piece& p, float passed) {
  constexpr float kApartMs = 55;   // between two puffs, as a rule
  constexpr V3 kMouth{27, -3, 2};  // of the tube, from its middle
  if (s.up_to(kApartMs) >= passed) return;
  const auto left = static_cast<float>(p.until_ms - s.now);
  const auto whole = static_cast<float>(std::max(1, p.until_ms - p.from_ms));
  const auto strength = static_cast<uint8_t>(63 * std::clamp(left / whole, 0.0f, 1.0f));
  const V3 mouth = turned(g3::figure_axes(p.turned), kMouth);
  const V3 at{p.at[0] + mouth[0], p.at[1] + mouth[1], p.at[2] + mouth[2]};
  hit_scene::haze(s, at, 8, 1000, 20, strength);
}

}  // namespace

void spend_rtcw_cases(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwShooter> shooters,
                      const std::function<bool(const float (&at)[3])>& wet, int32_t now_ms,
                      ge::core::Rng& dice) {
  RtcwHitWorld world;
  world.wet = wet;
  Scene s{.hits = hits, .trails = trails, .world = world, .dice = dice, .now = now_ms};
  const float passed =
      hits.smoked_ms < 0 ? 0 : static_cast<float>(std::max(0, now_ms - hits.smoked_ms));
  hits.smoked_ms = now_ms;
  for (const RtcwHits::Piece& p : hits.pieces)
    if (p.smokes) smoke_on(s, p, passed);
  const int32_t lies_ms = rtcw_case_ms(hits.effects, hits.release);
  if (lies_ms <= 0) return;
  for (const RtcwShooter& from : shooters)
    if (from.throws != RtcwSpent::kCase || !hits.effects.shared.shells) spend(s, from, lies_ms);
}

}  // namespace shooters_edge::client
