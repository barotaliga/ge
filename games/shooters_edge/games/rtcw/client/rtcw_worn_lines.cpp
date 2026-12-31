// A worn beam and a worn streak laid out (rtcw_worn_lines.hpp).
//
// ge:summary Worn lines ended at the first wall or body, as pieces, ribbons and lights
// ge:keywords rtcw classic-remix worn-lines ray-box beam-pieces streak-fade
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_lines.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

using V3 = std::array<float, 3>;
namespace g3 = ge::gen3;

constexpr int32_t kStreakMs = 400;  // a streak is gone after this
constexpr int32_t kNewMs = 200;     // a shot older than this left its streak unseen
constexpr float kLit = 200;         // how far a beam's end lights

V3 toward(const V3& from, const V3& way, float far) {
  V3 to{};
  for (size_t i = 0; i < 3; ++i) to[i] = from[i] + way[i] * far;
  return to;
}

// The share of the way to `to` at which the line enters the box; 1: it misses, or starts inside.
float into_box(const V3& from, const V3& to, const RtcwSceneBox& box) {
  float enters = 0, leaves = 1;
  bool inside = true;
  for (size_t i = 0; i < 3; ++i) {
    const float way = to[i] - from[i];
    inside = inside && from[i] >= box.least[i] && from[i] <= box.most[i];
    if (std::fabs(way) < 1e-6f) {
      if (from[i] < box.least[i] || from[i] > box.most[i]) return 1;
      continue;
    }
    float near = (box.least[i] - from[i]) / way, far = (box.most[i] - from[i]) / way;
    if (near > far) std::swap(near, far);
    enters = std::max(enters, near);
    leaves = std::min(leaves, far);
  }
  return inside || enters >= leaves ? 1 : enters;
}

RtcwRibbon::Joint joint(const V3& at, int32_t made_ms, int32_t for_ms, float wide, float along) {
  RtcwRibbon::Joint j;
  std::ranges::copy(at, std::begin(j.at));
  j.made_ms = made_ms;
  j.for_ms = for_ms;
  j.wide = j.widened = wide;
  j.strength = 1;
  j.along = along;
  return j;
}

// `what` laid from `from` along `way`, a piece every `apart`, each turned about the line anew.
void lay_pieces(RtcwWornLines& lines, const RtcwWornPiece& what, const V3& from, const V3& way,
                int pieces, float apart, ge::core::Rng& dice) {
  // Any side of the line will do to start from.
  const V3 side = std::fabs(way[2]) < 0.9f ? V3{0, 0, 1} : V3{1, 0, 0};
  V3 left{side[1] * way[2] - side[2] * way[1], side[2] * way[0] - side[0] * way[2],
          side[0] * way[1] - side[1] * way[0]};
  const float wide = std::sqrt(left[0] * left[0] + left[1] * left[1] + left[2] * left[2]);
  for (float& c : left) c /= wide;
  const V3 up{way[1] * left[2] - way[2] * left[1], way[2] * left[0] - way[0] * left[2],
              way[0] * left[1] - way[1] * left[0]};
  for (int n = 0; n < pieces; ++n) {
    const double turn = ge::core::range(dice, 0, 6.283185307179586);
    const auto s = static_cast<float>(ge::core::libm::sin(turn));
    const auto c = static_cast<float>(ge::core::libm::cos(turn));
    RtcwWornPiece& p = lines.pieces.emplace_back(what);
    p.at = toward(from, way, static_cast<float>(n) * apart);
    for (size_t i = 0; i < 3; ++i) {
      p.axes[0][i] = way[i];
      p.axes[1][i] = left[i] * c + up[i] * s;
      p.axes[2][i] = up[i] * c - left[i] * s;
    }
  }
}

// Both games' are laid of pieces this long, pushed together so that the last ends where it should.
void lay_strand(RtcwWornLines& lines, const RtcwWornLines::Strand& s, ge::core::Rng& dice) {
  constexpr float kLong = 30;
  V3 way{};
  float far = 0;
  for (size_t i = 0; i < 3; ++i) way[i] = s.to[i] - s.from[i], far += way[i] * way[i];
  far = std::sqrt(far);
  if (far < 1) return;
  for (float& c : way) c /= far;
  const int pieces = static_cast<int>(std::ceil(far / kLong));
  const float apart = pieces > 1 ? (far - kLong) / static_cast<float>(pieces - 1) : 0;
  RtcwWornPiece what;
  what.strand = s.guest;
  lay_pieces(lines, what, s.from, way, pieces, apart, dice);
}

void lay_beam(RtcwWornLines& lines, const RtcwWornLineAsk& a, const V3& end, ge::core::Rng& dice) {
  V3 way{};
  float far = 0;
  for (size_t i = 0; i < 3; ++i) way[i] = end[i] - a.muzzle[i], far += way[i] * way[i];
  far = std::sqrt(far);
  if (far < 1) return;
  for (float& c : way) c /= far;
  if (a.has_piece && a.look->piece_long > 0) {
    RtcwWornPiece what;
    what.look = a.look;
    lay_pieces(lines, what, a.muzzle, way, static_cast<int>(std::ceil(far / a.look->piece_long)),
               a.look->piece_long, dice);
  } else {
    constexpr float kWide = 16, kPicture = 45, kRuns = 0.004f;
    const float run = -static_cast<float>(lines.now_ms % 1000) * kRuns;
    RtcwRibbon& r = lines.ribbons.emplace_back();
    r.look = RtcwRibbonLook::kBolt;
    r.joints = {joint(a.muzzle, lines.now_ms, 1, kWide, run),
                joint(end, lines.now_ms, 1, kWide, run + far / kPicture)};
    for (RtcwRibbon::Joint& j : r.joints) j.faded = j.strength;
  }
  RtcwTrailLight& l = lines.lights.emplace_back();
  std::ranges::copy(toward(end, way, -4), std::begin(l.at));
  std::ranges::copy(a.look->light, std::begin(l.colour));
  l.reach = kLit;
}

}  // namespace

V3 rtcw_worn_line_end(const RtcwWornLineAsk& a, std::span<const RtcwSceneBox> bodies,
                      const RtcwWornSweep& sweep) {
  const V3 far = toward(a.eye, g3::figure_axes(a.angles)[0], a.reach);
  float part = sweep(a.eye, far);
  for (const RtcwSceneBox& box : bodies) part = std::min(part, into_box(a.eye, far, box));
  V3 end{};
  for (size_t i = 0; i < 3; ++i) end[i] = a.eye[i] + (far[i] - a.eye[i]) * part;
  return end;
}

void step_rtcw_worn_lines(RtcwWornLines& lines, std::span<const RtcwSceneBox> bodies,
                          int32_t now_ms, ge::core::Rng& dice, const RtcwWornSweep& sweep) {
  if (now_ms < lines.now_ms) lines.streaks.clear(), lines.strands.clear(), lines.shown.clear();
  lines.now_ms = now_ms;
  lines.ribbons.clear();
  lines.pieces.clear();
  lines.lights.clear();
  for (const RtcwWornLineAsk& a : lines.asked) {
    if (a.look == nullptr || a.reach <= 0) continue;
    if (a.look->line == RtcwWornLine::kBeam && a.firing)
      lay_beam(lines, a, rtcw_worn_line_end(a, bodies, sweep), dice);
    if (a.look->line != RtcwWornLine::kRail || a.shot_ms < 0 || now_ms < a.shot_ms ||
        now_ms - a.shot_ms > kNewMs)
      continue;
    const auto [was, fresh] = lines.shown.try_emplace(a.entity, a.shot_ms);
    if (!fresh && std::exchange(was->second, a.shot_ms) == a.shot_ms) continue;
    lines.streaks.push_back(
        {a.muzzle, rtcw_worn_line_end(a, {}, sweep), now_ms});  // it goes through bodies
  }
  lines.asked.clear();
  std::erase_if(lines.streaks, [now_ms](const auto& s) { return now_ms - s.made_ms >= kStreakMs; });
  // Kept past its sight for as long as its event may still be told, or it would be laid again.
  constexpr int32_t kStrandMs = 200, kKeptMs = 1000;
  std::erase_if(lines.strands,
                [now_ms](const RtcwWornLines::Strand& s) { return now_ms - s.made_ms >= kKeptMs; });
  for (const RtcwWornLines::Strand& s : lines.strands)
    if (now_ms - s.made_ms < kStrandMs) lay_strand(lines, s, dice);
  for (const RtcwWornLines::Streak& s : lines.streaks) {
    constexpr float kWide = 6, kPicture = 60;
    float far = 0;
    for (size_t i = 0; i < 3; ++i) far += (s.to[i] - s.from[i]) * (s.to[i] - s.from[i]);
    RtcwRibbon& r = lines.ribbons.emplace_back();
    r.look = RtcwRibbonLook::kRail;
    r.joints = {joint(s.from, s.made_ms, kStreakMs, kWide, 0),
                joint(s.to, s.made_ms, kStreakMs, kWide, std::sqrt(far) / kPicture)};
  }
}

}  // namespace shooters_edge::client
