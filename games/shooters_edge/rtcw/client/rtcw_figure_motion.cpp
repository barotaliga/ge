// A character's clips and turns from frame to frame (rtcw_figure_motion.hpp).
//
// ge:summary A character's clip clocks, clip speed and the swing of its legs, torso and head
// ge:keywords rtcw return-to-castle-wolfenstein figure motion step_rtcw_motion swing clip-speed
// ge:skill assets
// ge:test tests/rtcw_figure_motion_test.cpp
#include "shooters_edge/rtcw/client/rtcw_figure_motion.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "shooters_edge/rtcw/defs/rtcw_anim_play.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

constexpr int32_t kLastFrame = 0x2;  // it lies on its clip's last frame
constexpr int32_t kFires = 0x100, kFired = 0x40000000;
constexpr int32_t kTurnsWhole = 0x800000, kForcedTurn = 0x200000;
constexpr uint32_t kIdle = 1U << 1U, kIdleCrouched = 1U << 2U;  // the script's movetypes
constexpr float kSwing = 0.1f;                                  // degrees a ms at 20 degrees off
constexpr int32_t kForgotten = 1000;

const gc::RtcwClip* clip_of(const gc::RtcwFigure& look, int32_t playing) {
  const auto n = static_cast<size_t>(playing & (gc::kRtcwAnimToggle - 1));
  return look.has_table && n < look.table.clips.size() ? &look.table.clips[n] : nullptr;
}

// The clip its feet play as the legs turn under it, or what the game says they do.
int32_t feet_of(const RtcwFigureMotion& m, const RtcwSceneFigure& told,
                const gc::RtcwFigure& look) {
  constexpr int32_t kNoShuffle = 0x100000, kCrouched = 0x20, kGunned = 0x40;
  if (m.legs_way == 0 || told.dead || (told.flags & kNoShuffle) != 0 || look.script.items.empty())
    return told.legs_anim;
  gc::RtcwAnimNow now;
  const auto bit = [&now](size_t cond, int32_t n) {
    now.value[cond][static_cast<size_t>(n / 32)] = 1U << static_cast<uint32_t>(n % 32);
  };
  bit(gc::kRtcwCondWeapons, std::clamp(told.weapon, 0, 63));
  // A multiplayer server tells no movetype: what its legs' clip is played for stands in.
  const gc::RtcwClip* legs = clip_of(look, told.legs_anim);
  if (look.script.release == gc::RtcwRelease::kSingle)
    bit(gc::kRtcwCondMovetype, std::clamp(told.moves, 0, gc::kRtcwMostMovetypes - 1));
  else if (legs != nullptr)
    now.value[gc::kRtcwCondMovetype][0] = legs->movetypes;
  now.value[gc::kRtcwCondMounted][0] = (told.flags & kGunned) != 0 ? 1 : 0;
  now.value[gc::kRtcwCondUnderhand][0] = told.angles[0] > 0 ? 1 : 0;
  now.value[gc::kRtcwCondCrouching][0] = (told.flags & kCrouched) != 0 ? 1 : 0;
  now.value[gc::kRtcwCondFiring][0] = (told.flags & kFires) != 0 ? 1 : 0;
  const int item =
      gc::rtcw_move_item(look.script, std::clamp(told.mood, 0, gc::kRtcwAnimStates - 1),
                         m.legs_way > 0 ? gc::kRtcwMoveTurnLeft : gc::kRtcwMoveTurnRight, now);
  if (item < 0) return told.legs_anim;
  // Each body keeps to one of the clips there are.
  const auto& ways = look.script.items[static_cast<size_t>(item)].commands;
  if (ways.empty()) return told.legs_anim;
  const gc::RtcwAnimCommand& way = ways[static_cast<size_t>(told.entity) % ways.size()];
  return way.part[0] > gc::kRtcwPartNone ? way.clip[0] : told.legs_anim;
}

// Flames point away from where the body went in the last twentieth of a second, two units up
// against that, and lean over to it by three parts in ten each such time.
void lean_flames(RtcwFigureMotion& m, const RtcwSceneFigure& told, int32_t ms) {
  using Lean = std::array<float, 3>;
  constexpr Lean kStraight{0, 0, 1};
  constexpr float kDraught = 2, kBeatMs = 50, kGives = 0.3f;
  if (told.alight <= 0) std::ranges::copy(kStraight, std::begin(m.rise));
  if (told.alight <= 0 || ms <= 0) return;
  const auto whole = [kStraight](const Lean& v) {
    const float size = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return size < 0.1f ? kStraight : Lean{v[0] / size, v[1] / size, v[2] / size};
  };
  const float beats = static_cast<float>(ms) / kBeatMs;
  Lean wake{};
  for (size_t axis = 0; axis < 3; ++axis) wake[axis] = (m.at[axis] - told.origin[axis]) / beats;
  wake[2] += kDraught;
  wake = whole(wake);
  const float share = kGives * std::min(beats, 4.0f);
  for (size_t axis = 0; axis < 3; ++axis) wake[axis] = m.rise[axis] + share * wake[axis];
  std::ranges::copy(whole(wake), std::begin(m.rise));
}

// How far a player hurt a moment ago is thrown aside, degrees.
float flinch(const RtcwFigureMotion& m, int32_t now) {
  constexpr float kThrown = 20, kForMs = 200;
  if (m.hurt_ms < 0) return 0;
  const float left = std::max(1 - static_cast<float>(now - m.hurt_ms) / kForMs, 0.0f);
  return (m.hurt_left ? -kThrown : kThrown) * left;
}

struct Follow {
  float slack = 0;  // how far off it lets itself be before it turns
  float limit = 0;  // how far off it is ever
  float rate = 0;
};

// Turns `s` toward `to`: quicker the further off, never slower than ten degrees off would be.
void follow(float to, const Follow& how, int32_t ms, g3::Swing& s) {
  float off = g3::angle_apart(to, s.angle);
  if (!s.turning && std::fabs(off) <= how.slack) return;
  const float step = static_cast<float>(ms) * how.rate * std::max(0.5f, std::fabs(off) * 0.05f);
  s.turning = step < std::fabs(off);
  s.angle += s.turning ? std::copysign(step, off) : off;
  off = g3::angle_apart(to, s.angle);
  if (std::fabs(off) > how.limit) s.angle = to - std::copysign(how.limit - 1, off);
  s.angle = static_cast<float>(static_cast<double>(s.angle) -
                               360.0 * std::floor(static_cast<double>(s.angle) / 360.0));
}

// How fast a clip plays on a body that covers `speed` units a second.
float clip_speed(const gc::RtcwClip& clip, float speed) {
  if (clip.move_speed <= 0) return 1;
  // A slow clip may be hurried more than a fast one.
  constexpr float kCrawl = 20, kRun = 100, kCrawlMost = 1.6f, kRunMost = 1.1f;
  const auto made_for = static_cast<float>(clip.move_speed);
  const float share = std::clamp((made_for - kCrawl) / (kRun - kCrawl), 0.0f, 1.0f);
  return std::clamp(speed / made_for, 0.25f, kCrawlMost - (kCrawlMost - kRunMost) * share);
}

ge::morph::FramePair run(g3::PartClock& part, const gc::RtcwClip* clip, int32_t playing,
                         int32_t now, float speed, bool fresh, bool last) {
  ge::morph::FramePair out;
  if (clip == nullptr || clip->frames <= 0) return out;
  if (last) {
    out.from = out.to = clip->first + clip->frames - 1;
    part.playing = -1;
    return out;
  }
  const g3::FigureClip kit = gc::rtcw_kit_clip(*clip);
  if (fresh || part.playing < 0) g3::reset_part(kit, part, playing, now);
  g3::run_part(kit, part, playing, now, clip_speed(*clip, speed));
  out.from = part.before;
  out.to = part.frame;
  out.part = 1.0f - part.back;
  return out;
}

struct Turns {
  float legs = 0, torso = 0, pitch = 0;
};

Turns turn(RtcwFigureMotion& m, const RtcwSceneFigure& told, const gc::RtcwClip* legs, int32_t ms,
           bool fresh) {
  const float view = told.angles[1];
  const float tilt = g3::angle_apart(told.angles[0], 0) * 0.75f;
  if (told.dead) return {view, view, tilt};
  const bool fires = (told.flags & (kFires | kFired)) != 0;
  const bool whole = (told.flags & kTurnsWhole) != 0;
  const uint32_t ways = legs != nullptr ? legs->movetypes : 0;
  const bool idle = (ways & (kIdle | kIdleCrouched)) != 0;
  const bool aside = legs != nullptr && legs->name.find("strafe") != std::string::npos;
  const float legs_to = whole || aside ? view : view + told.heading;
  const float torso_to = whole || fires ? view : view + 0.35f * told.heading;
  if (fresh) {
    m.legs_yaw = {legs_to, false};
    m.torso_yaw = {torso_to, false};
    m.torso_pitch = {tilt, false};
    return {legs_to, torso_to, tilt};
  }
  if (!idle || fires) m.torso_yaw.turning = m.torso_pitch.turning = true;
  if (!idle) m.legs_yaw.turning = true;
  follow(torso_to, {30, whole || fires ? 40.0f : 60.0f, kSwing * (fires ? 4.0f : 0.5f)}, ms,
         m.torso_yaw);
  const bool stands = (ways & kIdle) != 0;
  follow(legs_to, {aside ? 0.0f : 50.0f, 90, kSwing * (stands ? 0.75f : 1.0f)}, ms, m.legs_yaw);
  follow(tilt, {15, 30, kSwing}, ms, m.torso_pitch);
  return {m.legs_yaw.angle, m.torso_yaw.angle, g3::angle_apart(m.torso_pitch.angle, 0)};
}

}  // namespace

void step_rtcw_motion(RtcwFigureMotion& m, const RtcwSceneFigure& told, const gc::RtcwFigure& look,
                      int32_t now_ms, const std::function<int32_t()>& draw,
                      gc::RtcwFigurePose* pose) {
  const int32_t ms = now_ms - m.seen_ms;
  const bool fresh = m.seen_ms < 0 || ms < 0 || ms > kForgotten;
  if (fresh) {
    m = {};
  } else if (ms > 0) {
    const double dx = static_cast<double>(told.origin[0] - m.at[0]);
    const double dy = static_cast<double>(told.origin[1] - m.at[1]);
    m.speed = static_cast<float>(std::sqrt(dx * dx + dy * dy) * 1000.0 / static_cast<double>(ms));
  }
  m.seen_ms = now_ms;
  // Those told since the last frame, no more than the ring holds. One met anew tells of nothing.
  const int32_t since = fresh ? 0 : std::min((told.events - m.events) & 0xff, gc::kRtcwMaxEvents);
  for (int32_t n = 1; n <= since; ++n) {
    const int32_t place = (told.events - n) & (gc::kRtcwMaxEvents - 1);
    if ((told.shots >> place & 1) != 0) m.shot_ms = now_ms;
    if ((told.overheats >> place & 1) != 0) m.hot_ms = now_ms;
    constexpr int32_t kApart = 500;
    const bool rested = m.hurt_ms < 0 || now_ms - m.hurt_ms >= kApart;
    if ((told.pains >> place & 1) != 0 && told.character == 0 && rested)
      m.hurt_ms = now_ms, m.hurt_left = !m.hurt_left;
  }
  m.events = told.events;
  lean_flames(m, told, fresh ? 0 : ms);
  std::copy_n(told.origin, 3, m.at);

  const int32_t feet = feet_of(m, told, look);
  const gc::RtcwClip* legs = clip_of(look, told.legs_anim);
  const gc::RtcwClip* torso = clip_of(look, told.torso_anim);
  const bool last = (told.flags & kLastFrame) != 0;
  pose->timed = true;
  pose->legs_frames = run(m.legs, clip_of(look, feet), feet, now_ms, m.speed, fresh, last);
  pose->torso_frames = run(m.torso, torso, told.torso_anim, now_ms, m.speed, fresh, last);
  if (legs == torso && feet == told.legs_anim) pose->torso_frames = pose->legs_frames;

  if ((told.flags & kForcedTurn) != 0) {
    pose->legs_axes = g3::figure_axes(told.angles);
  } else {
    const float legs_were = m.legs_yaw.angle;
    const Turns t = turn(m, told, legs, fresh ? 0 : ms, fresh);
    const float turned = g3::angle_apart(m.legs_yaw.angle, legs_were);
    if (fresh || !m.legs_yaw.turning || told.dead)
      m.legs_way = 0;
    else if (turned != 0)
      m.legs_way = turned > 0 ? 1 : -1;
    const float legs_turn[3] = {0, t.legs, 0};
    pose->legs_axes = g3::figure_axes(legs_turn);
    // The loper's upper body only holds its parts together: it never turns on the legs.
    if (look.spinner.levels.empty()) {
      const float torso_turn[3] = {t.pitch, g3::angle_apart(t.torso, t.legs),
                                   told.dead ? 0 : flinch(m, now_ms)};
      pose->torso_axes = g3::figure_axes(torso_turn);
    }
    const float head_turn[3] = {g3::angle_apart(told.angles[0], t.pitch),
                                g3::angle_apart(told.angles[1], t.torso), 0};
    pose->head_axes = g3::figure_axes(head_turn);
  }

  gc::RtcwHeadStep step;
  step.now = now_ms;
  step.dead = told.dead;
  step.blink_ms = m.shuts_ms;
  step.first =
      look.has_table && look.table.head_clip_count > 0 ? look.table.head_clips[0].first : 0;
  step.wide_mouth =
      !look.spinner.levels.empty() || look.files.model.find("zombie") != std::string::npos;
  const gc::RtcwHeadNow face = gc::step_rtcw_head(m.head, step, draw);
  pose->head_frames = face.frames;
  pose->blink = face.blink;
  if (!look.spinner.levels.empty()) pose->spinner_yaw = gc::rtcw_spinner_yaw(now_ms, told.dead);
}

}  // namespace shooters_edge::client
