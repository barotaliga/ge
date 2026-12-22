// Out of the way of what crushes: rules and declarations in mover_dodge.hpp.
//
// ge:summary The courses of the map's crushers against his own, and the keys clear of them
// ge:keywords mover_dodge meets_in crusher train swept-box
// ge:skill shooterbots bots
// ge:test tests/shooterbots_mover_dodge_test.cpp
#include "bot/brain/mover_dodge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "bot/brain/dodge.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kAhead_s = 0.8f;  // its course is looked at this far on
constexpr int kFirst = 2;         // the first step looked at: one already against him is left
constexpr float kStep_s = 0.05f;
float at_step(int i) { return static_cast<float>(i) * kStep_s; }
// One coming down or up is on a course he can see to its end: looked at this far on, his own run
// taken to end within the second (e1m4's crusher, called and then walked in under: 2 s to come).
constexpr float kAheadUpright_s = 3;
constexpr float kRunFor_s = 1;
constexpr float kNever = 1000;
constexpr float kRun = 320;       // his run on the keys, units/s
constexpr float kUnderfoot = 18;  // a top this far over his feet lifts him
constexpr float kRoom = 4;        // the room he keeps to it, units
constexpr double kDeg = 180.0 / ge::core::kPi;

// Whether the box of `e` and his at `me` overlap on axis `k`, its own moved by `by`.
bool on_axis(const sh::Edict& e, int k, float me, float by) {
  return me + sh::kPlayerMaxs[k] + kRoom >= e.absmin[k] + by &&
         me + sh::kPlayerMins[k] - kRoom <= e.absmax[k] + by;
}

// When the box of `e` on its course first meets his at `at` running at `run` for `runs_s` (then
// something stops him); kNever: not yet.
float meets_in(const sh::Edict& e, sh::Vec3f at, sh::Vec3f run, float runs_s) {
  if (e.velocity.x == 0 && e.velocity.y == 0) {
    // Up or down: when it comes to his height, if he is under it then. One he only now runs in
    // under is met whether or not he would be out at the far side by then: there may be a wall.
    const auto under = [&](float t) {
      return on_axis(e, 0, at.x + run.x * std::min(t, runs_s), 0) &&
             on_axis(e, 1, at.y + run.y * std::min(t, runs_s), 0);
    };
    bool in = false;
    for (int i = 0; !under(0) && !in && at_step(i) < kRunFor_s; i++) in = under(at_step(i));
    for (int i = kFirst; at_step(i) < kAheadUpright_s; i++) {
      const float t = at_step(i);
      if (on_axis(e, 2, at.z, e.velocity.z * t))
        return in || under(std::min(t, kRunFor_s)) ? t : kNever;
    }
    return kNever;
  }
  for (int i = kFirst; at_step(i) < kAhead_s; i++) {
    const float t = at_step(i);
    bool met = true;
    for (int k = 0; k < 3; k++)
      met = met && on_axis(e, k, at[k] + run[k] * std::min(t, runs_s), e.velocity[k] * t);
    if (met) return t;
  }
  return kNever;
}

sh::Vec3f along(double degrees) {
  const double r = degrees / kDeg;
  return {static_cast<float>(ge::core::libm::cos(r)) * kRun,
          static_cast<float>(ge::core::libm::sin(r)) * kRun, 0};
}

}  // namespace

bool mover_dodge(const Fighter& f, const BotView& s, int me, sh::MoveCmd& cmd) {
  const Pilot& p = f.bot.pilot.pilot;
  if (!f.features[Feature::moverdodge] || p.g == nullptr || p.crushing) return false;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  if ((self.flags & sh::kFlagOnGround) == 0 || self.waterlevel > 1 || p.mode == PilotMode::ride ||
      p.mode == PilotMode::jump || p.mode == PilotMode::air)
    return false;
  // How long he runs before something stops him, a monster too (e1m6: the slab came up behind him
  // while he pressed on into an ogre in the passage, and it crushed him from 72 health).
  const auto runs = [&](sh::Vec3f run) {
    if (run.x == 0 && run.y == 0) return 0.f;
    const sh::Vec3f from{self.origin.x, self.origin.y, self.origin.z + kUnderfoot};
    const sh::Vec3f to = from + run * kRunFor_s;
    return kRunFor_s *
           sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me)
               .fraction;
  };
  const auto first = [&](sh::Vec3f run) {
    float soonest = kNever, runs_s = -1;
    for (const int32_t ent : p.g->crushers) {
      if (ent <= 0 || ent >= s.sv.num_edicts || ent == self.groundentity) continue;
      const sh::Edict& e = s.sv.edicts[static_cast<size_t>(ent)];
      if (e.free || (e.velocity.x == 0 && e.velocity.y == 0 && e.velocity.z == 0) ||
          e.absmax.z < self.origin.z + sh::kPlayerMins.z + kUnderfoot)
        continue;
      if (runs_s < 0) runs_s = runs(run);
      soonest = std::min(soonest, meets_in(e, self.origin, run, runs_s));
    }
    return soonest;
  };
  const bool pressed = cmd.forward != 0 || cmd.side != 0;
  // The side key is to his right, the angles turn to his left.
  const double wish =
      cmd.angles.y + ge::core::libm::atan2(-static_cast<double>(cmd.side), cmd.forward) * kDeg;
  float best = first(pressed ? along(wish) : sh::Vec3f{});
  if (best >= kNever) return false;
  bool took = false;
  double best_off = 360;
  if (const float at = pressed ? first({}) : 0; at > best) {  // stood still, he is let be longer
    best = at;
    best_off = 90;
    took = true;
    cmd.forward = cmd.side = 0;
  }
  for (int k = 0; k < 8; k++) {
    const double way = cmd.angles.y + 45.0 * k;
    if (!dodge_clear(s.sv, self.origin, static_cast<float>(way + 90), 1, me)) continue;
    const float at = first(along(way));
    const double off = pressed ? std::fabs(std::remainder(way - wish, 360.0)) : 0;
    if (at < best || (at == best && (!took || off >= best_off))) continue;
    best = at;
    best_off = off;
    took = true;
    constexpr int8_t kF[8] = {1, 1, 0, -1, -1, -1, 0, 1}, kS[8] = {0, -1, -1, -1, 0, 1, 1, 1};
    cmd.forward = static_cast<int16_t>(kF[k] * 400);
    cmd.side = static_cast<int16_t>(kS[k] * 400);
  }
  return took;
}

}  // namespace ge::shooterbots
