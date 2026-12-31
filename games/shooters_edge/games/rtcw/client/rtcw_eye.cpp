// The player's eye in Return to Castle Wolfenstein (rtcw_eye.hpp).
//
// ge:summary Return to Castle Wolfenstein's first-person view worked out from what moves it
// ge:keywords rtcw rtcw_eye first-person view view-kick recoil damage-kick landing-dip step
// ge:keywords camera-shake rumble dead-view view-blood
// ge:skill camera classic shooter
// ge:test tests/rtcw_eye_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_eye.hpp"

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace gen3 = ge::gen3;
namespace libm = ge::core::libm;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int32_t kStepMs = 200, kCrouchMs = 100, kLandDownMs = 150, kLandBackMs = 300;

float even(ge::core::Rng& rng) { return float(ge::core::next(rng) * 2.0 - 1.0); }

void go(float (&at)[3], const std::array<float, 3>& way, float far) {
  for (size_t k = 0; k < 3; ++k) at[k] += way[k] * far;
}

// What is left at `now_ms` of a height made up evenly over `span_ms`.
float left_of(float height, int32_t from_ms, int32_t span_ms, int32_t now_ms) {
  const int32_t gone = now_ms - from_ms;
  if (gone < 0 || gone >= span_ms) return 0;
  return height * float(span_ms - gone) / float(span_ms);
}

// Kicks --------------------------------------------------------------------------------------

struct Spring {
  float pull = 2400;        // degrees a second, each second
  float home_share = .06f;  // of the speed, on the way back
  float most = 10;
};

void settle(float& angle, float& speed, float seconds, const Spring& spring) {
  if (angle == 0 && speed == 0) return;
  if (angle != 0) speed += (angle > 0 ? -spring.pull : spring.pull) * seconds;
  float turn = speed * seconds;
  const bool below = angle < 0;
  if (angle != 0 && below != (turn < 0)) turn *= spring.home_share;
  const float to = angle + turn;
  const bool crossed = angle != 0 && (to < 0) != below;
  angle = crossed ? 0 : std::clamp(to, -spring.most, spring.most);
  if (angle == 0 || angle != to) speed = 0;
}

void settle_kick(RtcwEye& eye, int32_t frame_ms) {
  constexpr int32_t kSliceMs = 20;  // the spring's own step, however long the frame
  for (int32_t left = frame_ms; left > 0; left -= kSliceMs)
    for (size_t k = 0; k < 3; ++k)
      settle(eye.kick[k], eye.kick_speed[k], float(std::min(left, kSliceMs)) * 0.001f, {});
}

void kick_with(RtcwEye& eye, float pitch, float yaw) {
  eye.kick_speed[0] = pitch;
  eye.kick_speed[1] = yaw;
  eye.kick_speed[2] = -yaw;
}

// A shot's kick, degrees a second: up by `rise` and up to `more` whole steps of it further, to a
// side by up to `side`.
struct ShotKick {
  int32_t weapon;
  float rise, step;
  int32_t steps;
  float side;
};
constexpr ShotKick kShotKicks[] = {
    {gc::kRtcwWeaponLuger, 0, 0, 1, 0},         {gc::kRtcwWeaponSilencer, 0, 0, 1, 0},
    {gc::kRtcwWeaponColt, 0, 0, 1, 0},          {gc::kRtcwWeaponAkimbo, 0, 0, 1, 0},
    {gc::kRtcwWeaponPanzerfaust, 0, 0, 1, 0},   {gc::kRtcwWeaponMauser, 60, 0, 1, 30},
    {gc::kRtcwWeaponGarand, 60, 0, 1, 30},      {gc::kRtcwWeaponSniperrifle, 18, 0, 1, 0},
    {gc::kRtcwWeaponSnooperscope, 18, 0, 1, 0}, {gc::kRtcwWeaponMp40, 9, 9, 3, 18},
    {gc::kRtcwWeaponThompson, 9, 9, 3, 18},     {gc::kRtcwWeaponSten, 9, 9, 3, 18},
    {gc::kRtcwWeaponFg42, 9, 9, 3, 18},         {gc::kRtcwWeaponFg42scope, 9, 9, 3, 18},
    {gc::kRtcwWeaponVenom, -30, 15, 5, 30},
};

// Blows --------------------------------------------------------------------------------------

float dot(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void take_blow(RtcwEye& eye, const gc::RtcwPlayerState& ps, int32_t now_ms, ge::core::Rng& rng) {
  const auto free = std::find_if(eye.splats.begin(), eye.splats.end(), [&](const RtcwSplat& s) {
    return s.from_ms + s.for_ms < now_ms || s.size == 0;
  });
  if (free == eye.splats.end()) return;
  // Under 40 health a blow is felt whole.
  const float health = float(std::max(ps.stats[gc::kRtcwStatHealth], 40));
  const float kick = std::clamp(float(ps.damage_count) * 40.0f / health, 5.0f, 10.0f);

  RtcwSplat splat{.from_ms = now_ms, .size = kick};
  float front = 1, left = 0;
  float way[3];
  const bool placed = rtcw_blow_way(ps, way);
  if (placed) {
    const std::array<float, 3> from = {-way[0], -way[1], -way[2]};
    front = dot(from, eye.axes[0]);
    left = dot(from, eye.axes[1]);
    const float level = std::max(std::sqrt(front * front + left * left), 0.1f);
    constexpr float kScatter = 0.3f;
    splat.right = std::clamp(even(rng) * kScatter - left / std::max(front, 0.1f), -1.0f, 1.0f);
    splat.up = std::clamp(even(rng) * kScatter + dot(from, eye.axes[2]) / level, -1.0f, 1.0f);
  }
  splat.for_ms = int32_t(kick * (placed ? 50.0f : 150.0f));
  *free = splat;
  eye.blow_pitch = -kick * front;
  eye.blow_roll = kick * left;
  eye.blow_ms = now_ms;
}

// How much of a blow shows: all of it a tenth of a second in, none after half a second.
float blow_share(const RtcwEye& eye, int32_t now_ms) {
  constexpr int32_t kUpMs = 100, kDownMs = 400;
  if (eye.blow_ms < 0) return 0;
  const int32_t gone = now_ms - eye.blow_ms;
  if (gone < kUpMs) return float(gone) / float(kUpMs);
  return std::max(0.0f, 1.0f - float(gone - kUpMs) / float(kDownMs));
}

void compare(RtcwEye& eye, const gc::RtcwPlayerState& ps, int32_t now_ms, ge::core::Rng& rng) {
  if (eye.seen && ps.damage_event != eye.damage_event && ps.damage_count != 0)
    take_blow(eye, ps, now_ms, rng);
  if (eye.seen && ps.view_height != eye.view_height) {
    eye.crouch = float(ps.view_height - eye.view_height);
    eye.crouched_ms = now_ms;
  }
  eye.seen = true;
  eye.damage_event = ps.damage_event;
  eye.view_height = ps.view_height;
}

// Shakes ------------------------------------------------------------------------------------

float apart(const float (&a)[3], const float (&b)[3]) {
  const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  return std::sqrt(x * x + y * y + z * z);
}

void shake_view(RtcwEye& eye, float rumble, int32_t now_ms, ge::core::Rng& rng, RtcwEyeView* v) {
  float strongest = 0, left = 0;
  for (const RtcwShake& s : eye.shakes) {
    const int32_t gone = now_ms - s.from_ms;
    if (gone < 0 || gone >= s.for_ms) continue;
    const float fade = 1.0f - float(gone) / float(s.for_ms);
    const float here = s.strength * (1.0f - apart(s.at, v->origin) / s.radius) * fade;
    if (here <= strongest) continue;
    strongest = here;
    left = fade;
  }
  if (rumble > strongest) strongest = left = rumble;
  if (strongest <= 0) {
    eye.shake_phase = float(double(even(rng)) * kPi);
    return;
  }
  // Pitch, yaw, roll: swings in 1.2 s, and degrees at the strongest.
  constexpr int kSwings[3] = {8, 15, 12};
  constexpr float kMost[3] = {18, 16, 10};
  const double turn = kPi * double(now_ms) / 600.0;
  const float size = left * std::min(strongest, 1.0f);
  for (size_t k = 0; k < 3; ++k)
    v->angles[k] += kMost[k] * size * float(libm::sin(turn * kSwings[k] + double(eye.shake_phase)));
}

// A match's: four swings up and down and seven and a half to the sides, whatever its length.
void rock_view(const RtcwRocking& rocking, int32_t now_ms, RtcwEyeView* v) {
  const float lasts = 1000.0f * rocking.strength * rocking.strength;
  const float gone = float(now_ms - rocking.from_ms);
  if (gone < 0 || gone >= lasts) return;
  const float left = 1.0f - gone / lasts;
  const float size = left * rocking.strength;
  const auto swing = [&](double halves) {
    return float(libm::sin(kPi * halves * double(left) + double(rocking.phase)));
  };
  v->angles[0] += 18.0f * size * swing(8);
  v->angles[1] += 16.0f * size * swing(15);
}

// The view -----------------------------------------------------------------------------------

float landing_now(const RtcwEye& eye, int32_t now_ms) {
  const int32_t gone = now_ms - eye.landed_ms;
  if (gone >= 0 && gone < kLandDownMs) return eye.landing * float(gone) / float(kLandDownMs);
  return left_of(eye.landing, eye.landed_ms + kLandDownMs, kLandBackMs, now_ms);
}

void lie_dead(const gc::RtcwPlayerState& ps, RtcwEyeView* v) {
  v->angles[0] = -15;
  v->angles[1] = float(ps.stats[gc::kRtcwStatDeadYaw]);
  v->angles[2] = 40;
  v->origin[2] += float(ps.view_height);
}

void stand(RtcwEye& eye, const gc::StrideFeel& feel, const RtcwEyeNow& now, RtcwEyeView* v) {
  const gc::RtcwPlayerState& ps = *now.ps;
  settle_kick(eye, now.frame_ms);
  const float blow = now.jolted ? 0 : blow_share(eye, now.now_ms);
  const float landing = now.jolted ? 0 : landing_now(eye, now.now_ms);
  gc::StrideMotion moved;
  moved.angles = {eye.kick[0] + blow * eye.blow_pitch, eye.kick[1],
                  eye.kick[2] + blow * eye.blow_roll};
  moved = gc::stride_motion({.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]},
                             .view_angles = {v->angles[0], v->angles[1], v->angles[2]},
                             .cycle = ps.bob_cycle,
                             .crouched = (ps.move_flags & gc::kRtcwFlagDucked) != 0},
                            feel, moved);
  v->angles[0] += moved.angles.x + now.sway_pitch;
  v->angles[1] += moved.angles.y + now.sway_yaw;
  v->angles[2] += moved.angles.z;
  v->origin[2] += float(ps.view_height) + moved.lift + landing -
                  left_of(eye.crouch, eye.crouched_ms, kCrouchMs, now.now_ms) -
                  left_of(eye.step, eye.stepped_ms, kStepMs, now.now_ms);
  if (ps.lean == 0) return;
  v->angles[2] += ps.lean / 2.0f;
  go(v->origin, gen3::figure_axes(v->angles)[1], -ps.lean);
}

// The gun that holds the view: `view_locked` 4 has the eye ahead of it, any other behind, level.
void hold(int32_t locked, const float* at, RtcwEyeView* v) {
  constexpr int32_t kAhead = 4;
  const std::array<float, 3> ahead = gen3::figure_axes(v->angles)[0];
  const float height = v->origin[2];
  std::copy_n(at, 3, v->origin);
  go(v->origin, ahead, locked == kAhead ? 16.0f : -34.0f);
  if (locked != kAhead) v->origin[2] = height;
}

RtcwHeldSway sway_of(const RtcwEye& eye, const RtcwEyeNow& now, const RtcwEyeView& v) {
  const gc::RtcwPlayerState& ps = *now.ps;
  RtcwHeldSway s;
  std::copy_n(v.origin, 3, s.eye);
  std::copy_n(v.angles, 3, s.angles);
  std::copy_n(eye.kick, 3, s.kick);
  s.lean = ps.lean;
  s.speed = std::sqrt(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]);
  s.bob = std::fabs(float(libm::sin(double(ps.bob_cycle & 127) / 127.0 * kPi)));
  s.odd_step = (ps.bob_cycle & 128) != 0;
  s.landing = eye.landing;
  s.landed_ms = now.now_ms - eye.landed_ms;
  s.now_ms = now.now_ms;
  return s;
}

}  // namespace

void rtcw_eye_land(RtcwEye& eye, RtcwFall fall, const float (&at)[3], int32_t now_ms, bool shakes) {
  struct Hit {
    float dip, shake;
  };
  constexpr Hit kHits[] = {{-8, 0}, {-16, .03f}, {-16, .04f}, {-24, .05f}, {-24, .08f}};
  const Hit& hit = kHits[size_t(fall)];
  eye.landing = hit.dip;
  eye.landed_ms = now_ms;
  if (shakes && hit.shake > 0) rtcw_eye_shake(eye, hit.shake, 200, at, 200, now_ms);
}

bool rtcw_blow_way(const gc::RtcwPlayerState& ps, float (&way)[3]) {
  constexpr int32_t kNowhere = 255;  // both directions
  if (ps.damage_yaw == kNowhere && ps.damage_pitch == kNowhere) return false;
  constexpr float kByte = 360.0f / 255.0f;
  const float angles[3] = {float(ps.damage_pitch) * kByte, float(ps.damage_yaw) * kByte, 0};
  std::ranges::copy(gen3::figure_axes(angles)[0], way);
  return true;
}

void rtcw_eye_step(RtcwEye& eye, float height, int32_t now_ms) {
  constexpr float kMostStep = 32;
  eye.step = std::min(height + left_of(eye.step, eye.stepped_ms, kStepMs, now_ms), kMostStep);
  eye.stepped_ms = now_ms;
}

void rtcw_eye_shot(RtcwEye& eye, int32_t weapon, const float (&at)[3], ge::core::Rng& rng,
                   int32_t now_ms, bool rocks) {
  for (const ShotKick& k : kShotKicks) {
    if (k.weapon != weapon) continue;
    const float steps = float(int32_t(ge::core::next(rng) * double(k.steps)));
    kick_with(eye, -(k.rise + k.step * steps), even(rng) * k.side);
  }
  if (rocks && weapon == gc::kRtcwWeaponPanzerfaust)
    rtcw_eye_shake(eye, .05f, 700, at, 100, now_ms);
}

void rtcw_eye_blast(RtcwEye& eye, float distance, ge::core::Rng& rng) {
  constexpr float kReach = 1024, kPush = 32 * 64 * 30;
  if (distance > kReach) return;
  const float push = kPush / std::max(distance, 1.0f);
  kick_with(eye, -push, ge::core::next(rng) > 0.5 ? -push : push);
}

void rtcw_eye_rattle(RtcwEye& eye, float pitch, float yaw, ge::core::Rng& rng) {
  constexpr float kPush = 15;
  const float most = std::max(pitch, 1.0f);
  const float jump = float(int32_t(ge::core::next(rng) * double(int32_t(most)))) - most / 2;
  kick_with(eye, -jump * kPush, even(rng) * yaw * kPush);
}

void rtcw_eye_shake(RtcwEye& eye, float strength, int32_t for_ms, const float (&at)[3],
                    float radius, int32_t now_ms) {
  for (RtcwShake& s : eye.shakes) {
    if (s.from_ms <= now_ms && s.from_ms + s.for_ms > now_ms) continue;
    s = {.strength = strength, .from_ms = now_ms, .for_ms = for_ms, .radius = radius};
    std::copy_n(at, 3, s.at);
    return;
  }
}

void rtcw_eye_rock(RtcwEye& eye, float strength, ge::core::Rng& rng, int32_t now_ms) {
  eye.rocking = {.strength = std::clamp(strength, 0.0f, 1.0f),
                 .phase = float(double(even(rng)) * kPi),
                 .from_ms = now_ms};
}

RtcwEyeView rtcw_eye_view(RtcwEye& eye, const gc::StrideFeel& feel, const RtcwEyeNow& now,
                          ge::core::Rng& rng) {
  constexpr int32_t kTrembles = 2;  // `view_locked`: the gun that shakes as it holds
  const gc::RtcwPlayerState& ps = *now.ps;
  compare(eye, ps, now.now_ms, rng);
  RtcwEyeView v;
  for (size_t k = 0; k < 3; ++k) {
    v.origin[k] = ps.origin[k];
    v.angles[k] = ps.view_angles[k];
  }
  if (ps.move_type != gc::kRtcwMoveIntermission) {
    const bool held = ps.view_locked != 0 && now.holder_at != nullptr && now.holder_angles;
    for (size_t k = 0; k < 3; ++k) v.origin[k] += now.slip[k];
    if (held) std::copy_n(now.holder_angles, 3, v.angles);
    if (held && ps.view_locked == kTrembles) {
      v.angles[0] += even(rng);
      v.angles[1] += even(rng);
    }
    if (ps.stats[gc::kRtcwStatHealth] <= 0)
      lie_dead(ps, &v);
    else
      stand(eye, feel, now, &v);
    if (held) hold(ps.view_locked, now.holder_at, &v);
  }
  shake_view(eye, now.rumble, now.now_ms, rng, &v);
  rock_view(eye.rocking, now.now_ms, &v);
  v.axes = gen3::figure_axes(v.angles);
  eye.axes = v.axes;
  v.weapon = sway_of(eye, now, v);
  return v;
}

std::vector<RtcwBlood> rtcw_eye_blood(const RtcwEye& eye, const RtcwEyeView& view, int32_t now_ms) {
  constexpr float kAhead = 8, kPictures = 4.9f;
  std::vector<RtcwBlood> out;
  for (const RtcwSplat& s : eye.splats) {
    const int32_t gone = now_ms - s.from_ms;
    if (s.size == 0 || gone <= 0 || gone >= s.for_ms || (s.right == 0 && s.up == 0)) continue;
    const float part = float(gone) / float(s.for_ms);
    // It spreads to twice as wide, and no two blows leave the same amount.
    const float amount = 0.75f + 0.5f * std::fabs(float(libm::sin(double(s.from_ms))));
    RtcwBlood b;
    std::copy_n(view.origin, 3, b.at);
    go(b.at, view.axes[0], kAhead);
    go(b.at, view.axes[1], -kAhead * s.right);
    go(b.at, view.axes[2], kAhead * s.up);
    b.radius = s.size * 0.2f * (1.0f + part) * amount;
    b.picture = int32_t(part * kPictures);
    out.push_back(b);
  }
  return out;
}

}  // namespace shooters_edge::client
