// ge:summary The bot's aim: the skill profiles, the angles to a point, the axes turned under a view
// ge:keywords aim aim_profile aim_angles turn_axes skill
// ge:skill shooterbots bots
// ge:test tests/shooterbots_senses_test.cpp
#include "shooterbots/aim.hpp"

#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooterbots/traits.hpp"

namespace ge::shooterbots {

const char* aim_skill_name(AimSkill s) {
  switch (s) {
    case AimSkill::perfect:
      return "perfect";
    case AimSkill::novice:
      return "novice";
    case AimSkill::average:
      return "average";
    case AimSkill::expert:
      return "expert";
  }
  return "?";
}

namespace {

// The mouse hand of an aim trait `aim` and a reaction trait `reaction` (1 to 10; 2, 5 and 8 the
// novice, the average and the expert): a 180-degree flip in about 0.5, 0.32 and 0.22 s, landing
// within about 45, 15 and 5 degrees; the expert on a lower sensitivity and a wider reach.
void mouse_of(AimProfile& p, uint8_t aim, uint8_t reaction) {
  const auto at = [](uint8_t v, double a, double b, double c, double d) {
    return scale(v, {a, b, c, d});
  };
  ai::MouseHand& h = p.hand;
  p.mouse = true;
  h.cm_per_360 = at(aim, 34, 30, 26, 24);
  h.reach_cm = at(aim, 9, 11, 13, 14);
  h.lift_s = at(aim, 0.24, 0.17, 0.13, 0.11);
  h.fitts_a = at(aim, 0.10, 0.08, 0.06, 0.05);
  h.fitts_b = at(aim, 0.07, 0.04, 0.027, 0.022);
  h.gain = at(aim, 0.9, 0.97, 0.99, 0.995);
  h.gain_sd = at(aim, 0.17, 0.056, 0.019, 0.012);
  h.dir_sd_deg = at(aim, 9, 3.2, 1.2, 0.8);
  h.setdown_cm = at(aim, 0.15, 0.1, 0.06, 0.05);
  h.look_s = at(reaction, 0.17, 0.13, 0.10, 0.09);
  ai::FingerSpec& f = p.finger;
  f.gap_calm_s = at(reaction, 0.24, 0.2, 0.17, 0.16);
  f.gap_stress_s = at(reaction, 0.13, 0.11, 0.1, 0.095);
  f.sync = at(aim, 0.25, 0.5, 0.8, 0.9);
}

// THE AIM'S NUMBERS, each at the traits 2, 5, 8 and 10: a novice's, an average player's, an
// expert's, and the best a person does. `delay_s` is the hands' tracking lag; a new sighting
// waits the reaction drawn round `react_med` (a top player about 160 ms, an average one 230, a
// novice 300); then the wander, the hand's settling and overshoot, the fastest turn, the lead.
using Curve = std::array<double, 4>;
constexpr uint8_t kCurveTraits[4] = {2, 5, 8, 10};
struct AimCurves {
  Curve delay_s, react_lo, react_med, react_hi;              // by the reaction
  Curve wander, wander_hz, settle_s, damping, slew, lead_s;  // by the aim
};
constexpr AimCurves kAim = {
    .delay_s = {0.20, 0.15, 0.12, 0.10},
    .react_lo = {0.24f, 0.18f, 0.14f, 0.12f},
    .react_med = {0.30f, 0.23f, 0.16f, 0.14f},
    .react_hi = {0.42f, 0.30f, 0.22f, 0.19f},
    .wander = {3.0, 1.5, 0.6, 0.3},
    .wander_hz = {0.5, 0.6, 0.7, 0.8},
    .settle_s = {0.15, 0.10, 0.07, 0.05},
    .damping = {0.7, 0.8, 0.9, 0.95},
    .slew = {360, 600, 1000, 1400},
    .lead_s = {0.0, 0.1, 0.14, 0.17},
};
// The pitch hand wanders and turns half as much as the yaw hand, and stops short of straight up
// and down.
constexpr double kPitchShare = 0.5, kPitchLeast = -70, kPitchMost = 80;

// The profile whose numbers `by_aim` and `by_reaction` read off the curves.
template <typename Read>
AimProfile profile_off_curves(const Read& by_aim, const Read& by_reaction) {
  ai::AxisHands yaw{false,
                    by_reaction(kAim.delay_s),
                    by_aim(kAim.wander),
                    by_aim(kAim.wander_hz),
                    by_aim(kAim.settle_s),
                    by_aim(kAim.damping),
                    by_aim(kAim.slew),
                    -1e9,
                    1e9,
                    0};
  ai::AxisHands pitch = yaw;
  pitch.wander *= kPitchShare;
  pitch.slew *= kPitchShare;
  pitch.lo = kPitchLeast;
  pitch.hi = kPitchMost;
  AimProfile p;
  p.hands = {yaw, pitch};
  p.lead_s = static_cast<float>(by_aim(kAim.lead_s));
  p.react_lo = static_cast<float>(by_reaction(kAim.react_lo));
  p.react_med = static_cast<float>(by_reaction(kAim.react_med));
  p.react_hi = static_cast<float>(by_reaction(kAim.react_hi));
  return p;
}

}  // namespace

AimProfile aim_profile(AimSkill s) {
  if (s == AimSkill::perfect) {
    AimProfile exact;
    exact.hands.resize(2);
    for (ai::AxisHands& hand : exact.hands) hand.pass = true;
    return exact;
  }
  // The skill's own column of the curves.
  const auto column = static_cast<size_t>(s) - 1;
  const auto at_column = [column](const Curve& curve) { return curve[column]; };
  AimProfile p = profile_off_curves(at_column, at_column);
  mouse_of(p, kCurveTraits[column], kCurveTraits[column]);
  return p;
}

AimProfile aim_profile(uint8_t aim, uint8_t reaction) {
  // traits.hpp's `scale` draws straight lines between the curves' four values.
  const auto scaled = [](uint8_t trait) {
    return [trait](const Curve& curve) { return scale(trait, curve); };
  };
  AimProfile p = profile_off_curves(scaled(aim), scaled(reaction));
  mouse_of(p, aim, reaction);
  return p;
}
double draw_reaction(const AimProfile& p, double u) {
  if (u < 0.5) return p.react_lo + (p.react_med - p.react_lo) * (u * 2);
  const double v = (u - 0.5) * 2;
  return p.react_med + (p.react_hi - p.react_med) * v * v;
}

void turn_axes(int16_t& forward, int16_t& side, float from_yaw, float to_yaw) {
  // The wish f * fwd(from) + s * right(from), read on fwd(to) and right(to): with d = from - to,
  // forward' = f cos d + s sin d, side' = s cos d - f sin d.
  const Vec3f cs = angle_vectors({0, from_yaw - to_yaw, 0}).forward;  // cos d, sin d
  const float f = forward, s = side;
  // Rounded first: a right angle's cosine is a few units of float off zero, and the grid rounds
  // down, so -1e-5 would press -4.
  forward = quantize_axis(std::round(f * cs.x + s * cs.y));
  side = quantize_axis(std::round(s * cs.x - f * cs.y));
}

void turn_axes_swim(int16_t& forward, int16_t& side, int16_t& up, Vec3f from, Vec3f to) {
  const ViewAxes a = angle_vectors({from.x, from.y, 0}), b = angle_vectors({to.x, to.y, 0});
  const float f = forward, s = side;
  const Vec3f wish = a.forward * f + a.right * s + Vec3f{0, 0, static_cast<float>(up)};
  const float nf = dot(wish, b.forward), ns = dot(wish, b.right);
  forward = quantize_axis(std::round(nf));
  side = quantize_axis(std::round(ns));
  up = quantize_axis(std::round(wish.z - nf * b.forward.z - ns * b.right.z));
}

}  // namespace ge::shooterbots
