// ge:summary The searchlight's way, its cone laid out side by side, and the glare in an eye
// ge:keywords rtcw rtcw_beam_way rtcw_beam_of rtcw_beam_sheets rtcw_beam_dazzle cone client
// ge:skill render
// ge:test tests/rtcw_beams_test.cpp
#include "shooters_edge/rtcw/client/rtcw_beams.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "shooters_edge/rtcw/client/rtcw_hit_scene.hpp"

namespace shooters_edge::client {

namespace {

namespace lm = ge::core::libm;
using hit_scene::along;
using hit_scene::dot;
using hit_scene::of;
using hit_scene::put;
using hit_scene::unit;
using hit_scene::V3;

constexpr double kDegree = 0.017453292519943295;
constexpr float kGlassWide = 10;  // the beam's half width as it leaves the lamp
constexpr float kStrength = 0.1f;
constexpr size_t kSides = 19;

V3 cross(const V3& a, const V3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// The sides' edges about `middle`.
std::array<V3, kSides> ring(const V3& middle, const V3& left, const V3& up, float half) {
  std::array<V3, kSides> out;
  for (size_t n = 0; n < kSides; ++n) {
    const double turn = kDegree * 360 / double{kSides} * static_cast<double>(n);
    out[n] = along(along(middle, left, half * static_cast<float>(lm::cos(turn))), up,
                   half * static_cast<float>(lm::sin(turn)));
  }
  return out;
}

}  // namespace

RtcwBeamWay rtcw_beam_way(const RtcwSceneBeam& lamp, const ge::classic::RtcwCameraPath* path,
                          int32_t since_ms, int32_t now_ms) {
  RtcwBeamWay out;
  V3 aim = of(lamp.aim);
  if (path != nullptr) {
    const int32_t swept = std::max(0, (lamp.broken_ms >= 0 ? lamp.broken_ms : now_ms) - since_ms);
    const ge::classic::RtcwCameraView view =
        ge::classic::rtcw_camera_view(*path, path->ends_ms > 0 ? swept % path->ends_ms : 0);
    aim = {view.at.x, view.at.y, view.at.z};
    out.spread = view.fov;
  }
  out.way = along(aim, of(lamp.origin), -1);
  out.points = unit(out.way) > 0;
  return out;
}

RtcwBeam rtcw_beam_of(const RtcwSceneBeam& lamp, const RtcwBeamWay& aim, float struck) {
  RtcwBeam out;
  out.way = aim.way;
  out.from = along(of(lamp.origin), aim.way, kRtcwBeamGlass);
  // Its sides are as long as its middle, so their foot stands a little short of the end.
  const double turned = static_cast<double>(aim.spread) * kDegree;
  const float side = struck >= 0 ? struck : kRtcwBeamLong;
  out.length = side * static_cast<float>(lm::cos(turned));
  out.ends = kGlassWide + side * static_cast<float>(lm::sin(turned));
  if (struck < 0) return out;
  out.disc = 1.5f * out.ends;
  out.hit = along(of(lamp.origin), aim.way, struck);
  out.at = along(out.hit, aim.way, -0.5f * out.disc);
  return out;
}

void rtcw_beam_sheets(const RtcwBeam& beam, const RtcwGlowEye& eye,
                      std::vector<RtcwBeamSheet>* out) {
  constexpr auto kLit = static_cast<uint8_t>(kStrength * 255);
  const V3 foot = along(beam.from, beam.way, beam.length);

  // The middle, turned to face the eye all along.
  V3 side = cross(along(beam.from, of(eye.at), -1), beam.way);
  if (unit(side) > 0) {
    constexpr float kNarrow = 0.8f, kNarrower = 0.6f;
    RtcwBeamSheet& core = out->emplace_back();
    core.grey = 200;
    put(along(beam.from, side, kNarrow * kGlassWide), core.corners[0]);
    put(along(beam.from, side, -kNarrow * kGlassWide), core.corners[1]);
    put(along(foot, side, -kNarrower * beam.ends), core.corners[2]);
    put(along(foot, side, kNarrower * beam.ends), core.corners[3]);
    core.strength[0] = core.strength[1] = kLit;
  }

  const bool upright = std::abs(beam.way[2]) > 0.9f;
  V3 left = cross(upright ? V3{1, 0, 0} : V3{0, 0, 1}, beam.way);
  unit(left);
  const V3 up = cross(beam.way, left);
  const auto near = ring(beam.from, left, up, kGlassWide), far = ring(foot, left, up, beam.ends);
  for (size_t n = 0; n < kSides; ++n) {
    const size_t next = (n + 1) % kSides;
    RtcwBeamSheet& s = out->emplace_back();
    put(near[n], s.corners[0]), put(far[n], s.corners[1]);
    put(far[next], s.corners[2]), put(near[next], s.corners[3]);
    s.st[0][1] = s.st[3][1] = s.st[2][0] = s.st[3][0] = 1;
    s.strength[0] = s.strength[3] = kLit;
  }
  // The lid, two of its slices a sheet.
  for (size_t n = 1; n + 1 < kSides; n += 2) {
    RtcwBeamSheet& s = out->emplace_back();
    put(near[0], s.corners[0]), put(near[n], s.corners[1]);
    put(near[n + 1], s.corners[2]), put(near[std::min(n + 2, kSides - 1)], s.corners[3]);
    std::fill_n(s.strength, 4, kLit);
  }
}

float rtcw_beam_dazzle(const RtcwBeam& beam, const RtcwGlowEye& eye) {
  constexpr float kWithin = 35, kNear = 512;
  V3 out = along(of(eye.at), beam.from, -1);
  const float off = unit(out);
  if (off <= 0) return 0;
  const auto straight = static_cast<double>(std::clamp(dot(out, beam.way), -1.0f, 1.0f));
  const float aside = static_cast<float>(lm::acos(straight) / kDegree);
  if (aside > kWithin) return 0;
  return (1 - aside / kWithin) * std::max(1.0f, kNear / off);
}

}  // namespace shooters_edge::client
