// What a single player character sees (rtcw_cast_sight.hpp).
//
// ge:summary Return to Castle Wolfenstein's character sight: the view's width, the view, the lines
// ge:keywords rtcw cast sight field-of-view line-of-sight
// ge:skill shooter
// ge:test tests/rtcw_cast_sight_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

#include "gen3/angles.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"

#include <array>

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;

constexpr std::array<float, 4> kMoodWidth = {1.0f, 1.5f, 1.5f, 2.0f};  // by RtcwCastState
constexpr float kPlayerWidth = 180, kFoughtWidth = 270, kAllRound = 360;
constexpr float kZoomWidth = 0.8f;
constexpr int32_t kLoadGraceMs = 2000;
constexpr float kSideInset = 0.5f;  // the side lines start this far inside the body's half width
constexpr int32_t kLiquids = gc::kRtcwMaskWater;

// The lines tried, in order: the share of the body's height the end point sits above its middle,
// and how many half widths the eye moves sideways.
struct SightLine {
  float rise;
  float side;
  bool gated;  // asks the map's potential visibility first
};
constexpr std::array<SightLine, 5> kLines = {{
    {0.0f, 0.0f, true},
    {-0.5f, 0.0f, true},
    {0.5f, 0.0f, true},
    {0.0f, 1.0f, false},
    {0.0f, -1.0f, false},
}};

sh::Vec3f middle_of(const RtcwSightBody& b) { return b.origin + (b.mins + b.maxs) * 0.5f; }

// One line from the eye to the point: through liquids as described, true when it gets there or
// meets the target first.
bool line_through(const RtcwSightWorld& w, sh::Vec3f eye, sh::Vec3f point, int32_t viewer,
                  int32_t target) {
  int32_t mask = gc::kRtcwMaskAiSight;
  if ((w.contents(w.ctx, point, target) & kLiquids) != 0) mask |= kLiquids;
  sh::Vec3f from = eye, to = point;
  int32_t pass = viewer, goal = target;
  if ((w.contents(w.ctx, eye, viewer) & kLiquids) != 0) {
    if ((mask & kLiquids) == 0) {
      from = point;
      to = eye;
      pass = target;
      goal = viewer;
    }
    mask ^= kLiquids;
  }
  RtcwTrace t = w.trace(w.ctx, from, to, gc::kRtcwEntityNone, mask);
  if ((t.contents & kLiquids) != 0) t = w.trace(w.ctx, t.end, to, pass, mask & ~kLiquids);
  return t.fraction >= 1 || t.entity == goal;
}

}  // namespace

float rtcw_sight_width(const RtcwSightMood& mood) {
  float width = mood.fov * kMoodWidth[static_cast<size_t>(mood.state) & 3];
  if (width == 0) width = kPlayerWidth;
  if (mood.zooming) {
    width *= kZoomWidth;
  } else if (mood.fought && width < kFoughtWidth) {
    width = kFoughtWidth;
  }
  if (mood.state >= gc::RtcwCastState::kAlert && mood.saw_last) width = kAllRound;
  return width;
}

bool rtcw_sight_in_view(sh::Vec3f view, float width, sh::Vec3f toward) {
  const float half = width * 0.5f;
  const std::array<float, 2> looks = {view.x, view.y}, wants = {toward.x, toward.y};
  for (size_t i = 0; i < looks.size(); ++i) {
    float off = ge::gen3::on_angle_steps(wants[i]) - ge::gen3::on_angle_steps(looks[i]);
    if (off > ge::gen3::kTurn / 2) {
      off -= ge::gen3::kTurn;
    } else if (off < -ge::gen3::kTurn / 2) {
      off += ge::gen3::kTurn;
    }
    if (off > half || off < -half) return false;
  }
  return true;
}

bool rtcw_sight_lines(const RtcwSightWorld& w, const RtcwSightBody& viewer,
                      const RtcwSightBody& target, bool gate) {
  if (target.not_target) return false;
  const sh::Vec3f eye = viewer.origin + sh::Vec3f{0, 0, viewer.view_height};
  const sh::Vec3f middle = middle_of(target);
  sh::Vec3f ahead = middle - eye;
  sh::normalize(ahead);
  const sh::Vec3f side = {ahead.y, ahead.x, 0};  // the sideways step, as the game takes it
  const float height = target.maxs.z - target.mins.z;
  const float half_width = target.maxs.x - kSideInset;
  bool any_joined = !gate;
  for (const SightLine& line : kLines) {
    const sh::Vec3f from = eye + side * (half_width * line.side);
    const sh::Vec3f to = middle + sh::Vec3f{0, 0, height * line.rise};
    if (gate && line.gated) {
      if (!w.joined(w.ctx, from, to)) continue;
      any_joined = true;
    }
    if (!any_joined) return false;
    if (line_through(w, from, to, viewer.number, target.number)) return true;
  }
  return false;
}

bool rtcw_sight_check(const RtcwSightWorld& w, const RtcwSightLook& look,
                      const RtcwSightBody& viewer, const RtcwSightBody& target) {
  if (target.not_target) return false;
  const bool just_loaded = look.since_load_ms >= 0 && look.since_load_ms < kLoadGraceMs;
  if (look.target_is_player && just_loaded && !look.target_ever_seen) return false;
  const sh::Vec3f toward = middle_of(target) - look.eye;
  if (look.alertness > 0 && sh::length(toward) > look.alertness) return false;
  if (!rtcw_sight_in_view(look.view, rtcw_sight_width(look.mood), ge::gen3::to_angles(toward))) {
    return false;
  }
  return rtcw_sight_lines(w, viewer, target, true);
}

}  // namespace shooters_edge::server
