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
#include "bot/brain/pilot_parts.hpp"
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
// One that stands before him (`crusher_back`).
constexpr float kPushing = 60;     // slower than this against it he is stopped by it, units/s
constexpr float kTouch = 12;       // it is this near his box on the way he presses, units
constexpr float kBackOff = 96;     // backed off its face this far, off the plate before it, units
constexpr double kBackMost_s = 6;  // for this long at most,
constexpr double kBackAgain_s = 1.5;  // and then this long to run on under it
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

bool crusher_back(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const Pilot& p = f.bot.pilot.pilot;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  if (!f.features[Feature::moverdodge] || p.g == nullptr || (self.flags & sh::kFlagOnGround) == 0 ||
      self.waterlevel > 1)
    return false;
  // It stands at his height, his way under it shut.
  const auto down = [&](const sh::Edict& e) {
    return !e.free && self.origin.z + sh::kPlayerMaxs.z > e.absmin.z &&
           self.origin.z + sh::kPlayerMins.z + kUnderfoot < e.absmax.z;
  };
  const auto across_from = [&](const sh::Edict& e) {  // from its box to his middle, across
    const float x = std::max({e.absmin.x - self.origin.x, self.origin.x - e.absmax.x, 0.f});
    const float y = std::max({e.absmin.y - self.origin.y, self.origin.y - e.absmax.y, 0.f});
    return sh::Vec3f{x, y, 0};
  };
  // Waited for right before it, he stands on the plate that calls it (e4m2's gate: it fell again
  // each time it came up, to the end of the map).
  if (f.crusher == 0 && t >= f.crusher_again && p.mode == PilotMode::wait &&
      p.k + 1 < p.route.size()) {
    const NavLink* l = pilot_parts::link_of(*p.g, p.route[p.k], p.route[p.k + 1]);
    if (l != nullptr && l->mover > 0 && l->mover < s.sv.num_edicts &&
        std::find(p.g->crushers.begin(), p.g->crushers.end(), l->mover) != p.g->crushers.end()) {
      const sh::Edict& e = s.sv.edicts[static_cast<size_t>(l->mover)];
      const sh::Vec3f off = across_from(e);
      if (down(e) && std::max(off.x, off.y) < kBackOff) {
        f.crusher = l->mover;
        f.crusher_until = t + kBackMost_s;
      }
    }
  }
  if (f.crusher == 0) {
    if (t < f.crusher_again || (cmd.forward == 0 && cmd.side == 0) ||
        self.velocity.x * self.velocity.x + self.velocity.y * self.velocity.y > kPushing * kPushing)
      return false;
    const double wish =
        cmd.angles.y + ge::core::libm::atan2(-static_cast<double>(cmd.side), cmd.forward) * kDeg;
    const sh::Vec3f to = self.origin + along(wish) * (kTouch / kRun);
    const sh::HullTrace hit = sh::trace_move(s.sv, self.origin, sh::kPlayerMins, sh::kPlayerMaxs,
                                             to, sh::kTraceNoMonsters, me);
    if (hit.fraction >= 1) return false;
    for (const int32_t ent : p.g->crushers)
      if (ent == hit.ent && ent > 0) f.crusher = ent;
    if (f.crusher == 0) return false;
    f.crusher_until = t + kBackMost_s;
  }
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(f.crusher)];
  if (!down(e) || t > f.crusher_until) {
    f.crusher = 0;
    f.crusher_again = t + kBackAgain_s;
    return false;
  }
  cmd.forward = cmd.side = 0;
  const sh::Vec3f off = across_from(e);
  if (std::max(off.x, off.y) >= kBackOff) return true;  // off its plate: watched till it is up
  // Straight away from its face.
  const bool on_x = off.x >= off.y;
  const double away = on_x ? (self.origin.x < e.absmin.x ? 180.0 : 0.0)
                           : (self.origin.y < e.absmin.y ? -90.0 : 90.0);
  const int k = static_cast<int>(std::lround(std::remainder(away - cmd.angles.y, 360.0) / 45)) & 7;
  constexpr int8_t kF[8] = {1, 1, 0, -1, -1, -1, 0, 1}, kS[8] = {0, -1, -1, -1, 0, 1, 1, 1};
  cmd.forward = static_cast<int16_t>(kF[k] * 400);
  cmd.side = static_cast<int16_t>(kS[k] * 400);
  return true;
}

}  // namespace ge::shooterbots
