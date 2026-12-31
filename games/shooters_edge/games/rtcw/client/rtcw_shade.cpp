// This game's shades and ripples as the engine's laws (rtcw_shade.hpp).
//
// ge:summary The numbers of a body's shades and a wader's ripple, and which of its parts have one
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow foot-shadow ripple
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_shade.hpp"

#include "core/libm/libm.hpp"
#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace gd = ge::detail;
using V3 = std::array<float, 3>;

// How much of the round shade a viewer with a glass at his eye sees: that ahead of him alone.
double through_glass(const V3& body, const RtcwShadeEye& eye) {
  const gd::Vec3 off = gd::sub(rtcw_to_engine(body), rtcw_to_engine(eye.at));
  const double straight = gd::dot(gd::normalized(off), rtcw_to_engine(eye.ahead));
  if (straight < 0.96) return 0;
  return straight < 0.98 ? (straight - 0.94) / 0.03 : 1;
}

}  // namespace

gd::ShadeLaw rtcw_shade_law(gc::RtcwRelease release) {
  const bool single = release == gc::RtcwRelease::kSingle;
  constexpr double kNear = 250, kFar = 512;
  constexpr double kLift = 1;          // of the floor, where a shade is pressed from
  constexpr double kFull = kLift + 6;  // a foot and the middle pale from here up
  constexpr gd::ShadeSpan kClose{.come = 0, .whole = 0, .wane = kNear, .gone = kFar};
  gd::ShadeLaw law;
  law.kinds.resize(kRtcwShadeKinds);
  law.kinds[kRtcwFootShade] = {10, single ? 0.5 : 1, kFull, 4, kClose, true};
  law.kinds[kRtcwMiddleShade] = {18, single ? 0.4 : 0.8, kFull, 96, kClose, false};
  law.reach_m = 64;
  law.kinds[kRtcwRoundShade] = {single ? 18.0 : 16.0,          1,    0, law.reach_m,
                                {kNear, kFar, kFar, 2 * kFar}, false};
  law.lift_m = kLift;
  law.most_verts = 24576;  // more than a full match's bodies come to
  return law;
}

size_t shade_rtcw_body(const RtcwShadeBody& body, const RtcwShadeEye& eye,
                       std::array<gd::ShadePart, kRtcwShadeParts>* out) {
  const bool single = body.release == gc::RtcwRelease::kSingle;
  if (body.dead) return 0;
  double girth = 1, seen = 1;
  if (single) {
    constexpr float kSunk = -26;
    if (body.middle && body.middle->at[2] - body.at[2] < kSunk) return 0;
    if (!body.own) girth = static_cast<double>(body.girth);
    if (eye.looking) seen = through_glass(body.at, eye);
    if (girth <= 0 || seen <= 0) return 0;
  }
  size_t count = 0;
  if (single || !body.looking)
    (*out)[count++] = {
        .at = rtcw_to_engine(body.at), .kind = kRtcwRoundShade, .times = seen, .scale = girth};
  const auto part = [&](const RtcwShadeJoint& joint, RtcwShadeKind kind) {
    constexpr float kAhead = 4;
    V3 at = joint.at;
    if (single)
      for (size_t i = 0; i < 3; ++i) at[i] += kAhead * joint.axes[0][i];
    const gd::Vec3 ahead = rtcw_to_engine({joint.axes[0][0], joint.axes[0][1], 0});
    (*out)[count++] = {.at = rtcw_to_engine(at),
                       .turn_rad = ge::core::libm::atan2(ahead.x, ahead.z),
                       .kind = kind,
                       .scale = girth};
  };
  for (const std::optional<RtcwShadeJoint>& foot : body.feet)
    if (foot) part(*foot, kRtcwFootShade);
  if (body.middle) part(*body.middle, kRtcwMiddleShade);
  return count;
}

gd::WadeLaw rtcw_wade_law() {
  gd::WadeLaw law;
  law.with.half_m = 32;
  law.left.life_s = 0;
  return law;
}

gd::Wader rtcw_wader(int32_t entity, const V3& at) {
  constexpr float kFeet = 24, kHead = 32;
  return {.key = static_cast<uint64_t>(entity),
          .soles = rtcw_to_engine({at[0], at[1], at[2] - kFeet}),
          .head = rtcw_to_engine({at[0], at[1], at[2] + kHead})};
}

gd::WadeWater rtcw_wade_water(const RtcwHitWorld& world) {
  const auto surface = [](const void* ctx, const gd::Vec3& head, const gd::Vec3& soles, double* y) {
    const RtcwHitWorld& in = *static_cast<const RtcwHitWorld*>(ctx);
    const V3 top = rtcw_of_engine(head), feet = rtcw_of_engine(soles);
    const float from[3] = {top[0], top[1], top[2]}, to[3] = {feet[0], feet[1], feet[2]};
    if (!in.wet(to) || in.wet(from)) return false;
    const RtcwHitTrace met = in.trace(from, to, true);
    if (met.fraction >= 1 || met.inside) return false;
    *y = static_cast<double>(met.end[2]);
    return true;
  };
  return {.ctx = &world, .surface = surface};
}

}  // namespace shooters_edge::client
