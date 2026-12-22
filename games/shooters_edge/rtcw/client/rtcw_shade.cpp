// The shade under a body (rtcw_shade.hpp).
//
// ge:summary How dark a body's shade is by its height and distance, and where a wader's ripple is
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow foot-shadow ripple
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#include "shooters_edge/rtcw/client/rtcw_shade.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "core/libm/libm.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace libm = ge::core::libm;
using V3 = std::array<float, 3>;

constexpr float kNear = 250, kFar = 512;
constexpr float kAbove = 1;  // of the floor, where a shade is pressed from

// How a part's shade fades as it rises: full up to `kFull`, gone `fades` units above that.
constexpr float kFull = 6;
struct Part {
  RtcwShadeKind kind;
  float half, fades, darkest;  // `darkest` in a match
};
constexpr Part kFoot{RtcwShadeKind::kFoot, 10, 4, 1};
constexpr Part kMiddle{RtcwShadeKind::kBody, 18, 96, 0.8f};
constexpr float kRoundHalf[2] = {18, 16};  // the campaign's, a match's

float apart(const V3& a, const V3& b) {
  const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  return std::sqrt(x * x + y * y + z * z);
}

// How much of the round shade a viewer with a glass at his eye sees: that ahead of him alone.
float through_glass(const V3& body, const RtcwShadeEye& eye) {
  const float far = apart(body, eye.at);
  if (far <= 0) return 0;
  float straight = 0;
  for (size_t i = 0; i < 3; ++i) straight += (body[i] - eye.at[i]) / far * eye.ahead[i];
  if (straight < 0.96f) return 0;
  return straight < 0.98f ? (straight - 0.94f) / 0.03f : 1;
}

struct Under {
  const RtcwShadeGround& ground;
  float girth = 1, strength = 1;
  bool single = true;
};

void shade_part(const Part& part, const RtcwShadeJoint& joint, const Under& under,
                std::vector<RtcwShade>* out) {
  const float floor = under.ground.at[2] + kAbove;
  RtcwShade s{.kind = part.kind, .at = joint.at, .way = under.ground.way};
  constexpr float kAhead = 4;
  if (under.single)
    for (size_t i = 0; i < 3; ++i) s.at[i] += kAhead * joint.axes[0][i];
  const float dark = 1 - (std::max(s.at[2] - floor, 0.0f) - kFull) / part.fades;
  if (dark <= 0) return;
  s.at[2] = floor;
  s.dark = std::min(dark, under.single ? part.darkest / 2 : part.darkest) * under.strength;
  s.half = part.half * under.girth;
  constexpr double kDegrees = 180 / 3.14159265358979323846;
  const auto x = static_cast<double>(joint.axes[0][0]), y = static_cast<double>(joint.axes[0][1]);
  s.turn = static_cast<float>(libm::atan2(y, x) * kDegrees);
  if (s.dark > 0) out->push_back(s);
}

}  // namespace

void shade_rtcw_body(const RtcwShadeBody& body, const RtcwShadeGround& ground,
                     const RtcwShadeEye& eye, std::vector<RtcwShade>* out) {
  const bool single = body.release == gc::RtcwRelease::kSingle;
  if (body.dead || ground.share >= 1 || (!single && ground.share <= 0)) return;
  Under under{.ground = ground, .single = single};
  float dark = 1 - ground.share;
  if (single) {
    constexpr float kSunk = -26;
    if (body.middle && body.middle->at[2] - body.at[2] < kSunk) return;
    under.girth = body.own ? 1 : body.girth;
    if (under.girth <= 0) return;
    if (eye.looking) dark *= through_glass(body.at, eye);
    if (dark <= 0) return;
  }
  const float far = apart(body.at, eye.at);
  if (far > kFar * 2) return;
  float round = 0;  // how much the one round shade has taken over
  if (far > kNear && (single || !body.looking)) {
    round = far < kFar ? (far - kNear) / (kFar - kNear) : 1 - (far - kFar) / kFar;
    RtcwShade& s = out->emplace_back();
    s.kind = RtcwShadeKind::kBody;
    s.at = ground.at, s.way = ground.way;
    s.half = kRoundHalf[single ? 0 : 1] * under.girth;
    s.dark = dark * round;
  }
  if (far >= kFar) return;
  under.strength = 1 - round;
  for (const std::optional<RtcwShadeJoint>& foot : body.feet)
    if (foot) shade_part(kFoot, *foot, under, out);
  if (body.middle) shade_part(kMiddle, *body.middle, under, out);
}

std::optional<V3> ripple_rtcw_body(const V3& at, const RtcwHitWorld& world) {
  constexpr float kFeet = 24, kHead = 32;
  const float feet[3] = {at[0], at[1], at[2] - kFeet}, head[3] = {at[0], at[1], at[2] + kHead};
  if (!world.wet(feet) || world.wet(head)) return std::nullopt;
  const RtcwHitTrace met = world.trace(head, feet, true);
  if (met.fraction >= 1 || met.inside) return std::nullopt;
  return V3{met.end[0], met.end[1], met.end[2]};
}

}  // namespace shooters_edge::client
