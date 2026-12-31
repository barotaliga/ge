// A single player character's hands (rtcw_cast_hands.hpp).
//
// ge:summary Return to Castle Wolfenstein's character hands: turning, pace, the command
// ge:keywords rtcw cast hands usercmd view-turn
// ge:skill shooter
// ge:test tests/rtcw_cast_hands_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_hands.hpp"

#include <algorithm>

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace act = ge::gen3::botact;
using ge::shooter::Vec3f;

constexpr float kBotScale = ge::gen3::kBotMostSpeed;
constexpr float kPlayerSpeed = 300;  // a player's run: no character outpaces it
constexpr int32_t kFull = 127, kWalkKey = 70;
constexpr float kFireCone = 20, kMoveCone = 60, kHeldCone = 10;
constexpr float kShuffle = 50;
constexpr uint32_t kOneHanded = (1u << gc::kRtcwWeaponKnife) | (1u << gc::kRtcwWeaponLuger) |
                                (1u << gc::kRtcwWeaponColt) | (1u << gc::kRtcwWeaponSilencer) |
                                (1u << gc::kRtcwWeaponGrenadeLauncher) |
                                (1u << gc::kRtcwWeaponGrenadePineapple);

constexpr float kFullTurn = ge::gen3::kTurn, kHalfTurn = kFullTurn / 2;

// On the 16-bit grid, as an angle in 0..360.
float wrapped(float a) {
  constexpr float kGrid = kFullTurn / (1 << 16);
  return kGrid * static_cast<float>(gc::rtcw_angle_to_short(a));
}

// b - a's way round, in -180..180.
float apart(float a, float b) {
  float d = a - b;
  while (d > kHalfTurn) d -= kFullTurn;
  while (d < -kHalfTurn) d += kFullTurn;
  return d;
}

float magnitude(float x) { return x < 0 ? -x : x; }

// One axis turned towards `to` by at most `step`.
float toward(float from, float to, float step) {
  const float a = wrapped(from), b = wrapped(to);
  if (a == b) return a;
  const float go = std::clamp(apart(b, a), -step, step);
  return wrapped(a + go);
}

// How a view turns: a share of the distance off a second, at least some times the yaw speed,
// capped at some times the yaw speed.
struct Rates {
  float of_distance, least_times, cap_times;
};
constexpr Rates kCalmTurn{0.7f, 0, 1};
constexpr Rates kCombatTurn{2, 1, 2};
constexpr float kNoCap = 9999;  // a frame time that turns without a cap

float signed_pitch(float p) { return p > kHalfTurn ? p - kFullTurn : p; }

float& axis(Vec3f& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
float axis(const Vec3f& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

// A move as the command's signed byte holds it.
int32_t as_byte(float x) { return ((static_cast<int32_t>(x) + 128) & 255) - 128; }

}  // namespace

void rtcw_cast_turn_view(Vec3f& view, Vec3f ideal, const RtcwTurnOf& of) {
  const Rates& r = of.combat ? kCombatTurn : kCalmTurn;
  ideal.x = signed_pitch(ideal.x);
  if (!of.held) {
    const bool capped = of.think_s != kNoCap;
    const float cap = of.yaw_speed * r.cap_times * of.think_s;
    for (int i = 0; i < 3; ++i) {
      const float off = magnitude(apart(axis(view, i), axis(ideal, i)));
      const float wanted = std::max(off * r.of_distance, of.yaw_speed * r.least_times);
      axis(view, i) =
          toward(axis(view, i), axis(ideal, i), capped ? std::min(wanted, cap) : wanted);
    }
  }
  view.x = signed_pitch(view.x);
}

void rtcw_cast_pace(RtcwPace& pace, float bot_speed, bool crouching, float run, float walk_speed) {
  if (crouching) pace.scale = std::max(pace.scale, 1.0f);
  if (pace.walk) pace.scale = std::min(pace.scale, walk_speed / run);
  pace.scale = std::clamp(pace.scale, 0.25f, 1.2f);
  const float speed = pace.scale * run;
  if (speed <= walk_speed) pace.walk = true;
  pace.speed = bot_speed;
  if (bot_speed / kBotScale > speed / kPlayerSpeed)
    pace.speed = std::min(kBotScale * (speed / kPlayerSpeed), kBotScale);
  const float shuffle = walk_speed + (walk_speed + kShuffle < run ? kShuffle : -1);
  if (pace.speed <= (kBotScale / kPlayerSpeed) * shuffle) pace.walk = true;
}

gc::RtcwCommand rtcw_cast_command(const ge::gen3::BotHands& h, const RtcwHandsOf& of) {
  gc::RtcwCommand c;
  c.server_time = of.now;
  const auto has = [&](int32_t bit) { return (h.actions & bit) != 0; };
  int32_t up = 0;
  if (of.can_crouch && of.on_ground && has(act::kCrouch)) up -= kFull;
  if (of.zooming) c.weapon_buttons |= gc::kRtcwWeaponZoom;
  const float facing = magnitude(apart(of.ideal.y, of.view.y));
  if (has(act::kAttack)) {
    const bool aimed = of.lock_turned || facing < kFireCone;
    if (of.trigger_free_at < of.now && aimed && !of.pistol_skilled_hold)
      c.buttons |= gc::kRtcwButtonAttack;
  }
  for (int i = 0; i < 3; ++i) {
    const int32_t turn = gc::rtcw_angle_to_short(axis(h.view, i)) - of.delta_angles[i];
    c.angles[i] = static_cast<int16_t>(turn);
  }
  c.weapon = static_cast<uint8_t>(h.weapon);
  if (of.state <= gc::RtcwCastState::kQuery && ((kOneHanded >> c.weapon) & 1u) != 0) c.weapon = 0;
  if (has(act::kGesture)) c.buttons |= gc::kRtcwButtonGesture;
  if (of.reload) c.weapon_buttons |= gc::kRtcwWeaponReload;
  const auto finish = [&] {
    c.up_move = static_cast<int8_t>(up);
    if (of.walk) c.buttons |= gc::kRtcwButtonWalking;
    return c;
  };
  if (of.pause_until > of.now || of.hold_move_until > of.now) return finish();
  if (of.view_held && facing > kHeldCone) return finish();
  const bool jump = has(act::kJump) || has(act::kDelayedJump) || has(act::kUp);
  int32_t forward = 0, right = 0;
  const bool may_go =
      (!of.walk_forward && of.has_enemy) || magnitude(apart(of.ideal.y, of.view.y)) < kMoveCone;
  if (h.speed != 0 && may_go) {
    const Vec3f look{h.dir.z != 0 ? h.view.x : 0, h.view.y, 0};
    const ge::shooter::ViewAxes ax = ge::shooter::angle_vectors(look);
    const float speed = h.speed * kFull / kBotScale;
    forward = as_byte(dot(ax.forward, h.dir) * speed);
    right = as_byte(dot(ax.right, h.dir) * speed);
    if (up == 0) up = as_byte(dot(ax.up, h.dir) * speed);
  }
  const int32_t key = of.walk ? kWalkKey : kFull;
  if (has(act::kForward)) forward = key;
  if (!of.walk_forward || !of.on_ground) {
    if (has(act::kBack)) forward = -key;
    if (has(act::kLeft)) right = -key;
    if (has(act::kRight)) right = key;
  }
  if (of.walk_forward) forward = std::max(forward, 0);
  // a crouch and a down key are one key here, and a jump wins over it
  if (has(act::kDown) || has(act::kCrouch)) up = -kFull;
  if (jump) up = kFull;
  c.forward_move = static_cast<int8_t>(forward);
  c.right_move = static_cast<int8_t>(right);
  return finish();
}

}  // namespace shooters_edge::server
