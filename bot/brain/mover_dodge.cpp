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
// One coming along the floor whose lane he stands in, and who is not running out of it, is seen
// coming this far off, and two legs are looked for that leave its lane (mine4's driller fills its
// hall from wall to wall: up the hall ahead of it, then out by the passage at the side).
constexpr int kLaneSteps = 40;     // of kStep_s
constexpr int kTurns = 8;          // the first leg may turn after each of these,
constexpr float kTurn_s = 0.125f;  // this far apart, s
// How far his run carries him on past a turn of the keys, as seconds of it: the ground's friction
// takes it off by 6 a second (mine4: turned for the passage as he came level with it, he slid 50
// past, into the wall beside its mouth, and the driller had him).
constexpr float kSwing_s = 0.15f;
constexpr float kKeepWay_s = 0.15f;  // another way must be out this much sooner, s
constexpr double kHop_s = 0.1;       // a hop's key, down and up again, s
constexpr double kOnIt_s = 0.25;     // the way he took last is his this long
constexpr float kNever = 1000;
constexpr float kRun = 320;       // his run on the keys, units/s
constexpr float kDeepLook = 96;   // a step clear is looked at this far on for a pit
constexpr float kDeep = 256;      // this deep
constexpr float kUnderfoot = 18;  // a top this far over his feet lifts him
constexpr float kRoom = 4;        // the room he keeps to it, units
// A car held up by him (`car_boarded`).
constexpr float kHeldUp = 14;      // this far from his box across: a tick of its run short of him
constexpr double kHeldUp_s = 0.5;  // for this long, he standing still
// One that stands before him (`crusher_back`).
constexpr float kPushing = 60;     // slower than this against it he is stopped by it, units/s
constexpr float kTouch = 12;       // it is this near his box on the way he presses, units
constexpr float kBackOff = 96;     // backed off its face this far, off the plate before it, units
constexpr float kRoomAt = 48;      // a fight's steps toward it stop short of the plate by this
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

// Two legs at a run: `a` until `turn_s`, then `b`; each stopped after its own seconds. His run
// swings round to `a` over `kSwing_s` and carries him `carry` on the old way meanwhile; at the turn
// to `b` it does the same, so the keys are turned that long before the corner.
struct Legs {
  sh::Vec3f carry{}, a{}, b{};
  float a_s = 0, turn_s = 0, b_s = 0;
  sh::Vec3f at(float real_s) const {
    const float t = std::max(0.f, real_s - kSwing_s);
    return carry * (std::min(real_s, kSwing_s) / kSwing_s) + a * std::min({t, turn_s, a_s}) +
           b * std::clamp(t - turn_s, 0.f, b_s);
  }
};

// Whether the course of `e` along the floor, carried on for ever, meets his box at `at`.
bool in_lane(const sh::Edict& e, sh::Vec3f at) {
  if (!on_axis(e, 2, at.z, 0)) return false;
  // The overlap in time on each axis, and in common.
  float from = 0, to = kNever;
  for (int k = 0; k < 2; k++) {
    const float near = at[k] + sh::kPlayerMins[k] - kRoom - e.absmax[k];
    const float far = at[k] + sh::kPlayerMaxs[k] + kRoom - e.absmin[k];
    const float v = e.velocity[k];
    if (v == 0) {
      if (near > 0 || far < 0) return false;
      continue;
    }
    from = std::max(from, std::min(near / v, far / v));
    to = std::min(to, std::max(near / v, far / v));
  }
  return from <= to;
}

// Whether `e` meets him on the way of `legs` from `at` within kLaneSteps.
bool meets_on(const sh::Edict& e, sh::Vec3f at, const Legs& legs) {
  for (int i = kFirst; i < kLaneSteps; i++) {
    const float t = at_step(i);
    const sh::Vec3f there = at + legs.at(t);
    bool met = true;
    for (int k = 0; k < 3; k++) met = met && on_axis(e, k, there[k], e.velocity[k] * t);
    if (met) return true;
  }
  return false;
}

// Whether `e` comes along the floor (its climb slight beside its way across) too fast to be left
// behind on his own way: at half his run or more. One slower he outruns, as a person does (e4m6's
// wall, 100 a second behind him down its hall: turned out of its lane he circled at the door until
// it had passed, and it shut him in for the rest of the map).
bool along_floor(const sh::Edict& e) {
  constexpr float kSlight = 1.f / 64;  // the square of 1 in 8
  const sh::Vec3f& v = e.velocity;
  const float across = v.x * v.x + v.y * v.y;
  return v.z * v.z < across * kSlight && across >= kRun * kRun * 0.25f;
}

constexpr int8_t kForward[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int8_t kSide[8] = {0, -1, -1, -1, 0, 1, 1, 1};

void press(sh::MoveCmd& cmd, int k) {
  cmd.forward = static_cast<int16_t>(kForward[k] * 400);
  cmd.side = static_cast<int16_t>(kSide[k] * 400);
}

// Whether a sill no higher than a step lies just ahead of him along `way` (a unit long) that the
// step does not take: one with a sloped face, too wide for a command's move to clear (mine4's
// drill's hall: the alcove's curb threw a run at it up and stopped it, the passage out's, 5 high,
// held him on the hall's moving floor till he was past it; the drill had him both times). It is
// jumped.
bool sill_ahead(const BotView& s, const sh::Edict& self, int me, sh::Vec3f way) {
  constexpr float kNear = 4, kLead_s = 0.2f;  // it is this near, and his run's this long, units
  constexpr float kPast = 24;                 // and free so far past it
  constexpr float kSheer = 0.05f, kFloor = 0.7f;
  const float run = std::max(0.f, self.velocity.x * way.x + self.velocity.y * way.y);
  const float far = kNear + run * kLead_s;
  const auto reach = [&](float lift, float by) {
    const sh::Vec3f from{self.origin.x, self.origin.y, self.origin.z + lift};
    return sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, from + way * by,
                          sh::kTraceNoMonsters, me);
  };
  const sh::HullTrace low = reach(0.25f, far), high = reach(kUnderfoot, far + kPast);
  return !low.startsolid && low.fraction < 1 && low.plane.normal.z > kSheer &&
         low.plane.normal.z < kFloor && !high.startsolid && high.fraction >= 1;
}

// Out of the lane of what comes along the floor at him (`e`): the first of the two legs that leave
// it soonest before it is there, on `cmd`: along the map's own axes, as halls run. The way he took
// last is kept while it still leaves it and no other does so clearly sooner. False when he is not
// in its way, or nothing leaves it.
bool leave_lane(Fighter& f, const BotView& s, const sh::Edict& self, int me, const sh::Edict& e,
                double t, sh::MoveCmd& cmd) {
  constexpr float kAll_s = kStep_s * kLaneSteps;
  const auto runs = [&](sh::Vec3f from, sh::Vec3f run, float for_s) {
    const sh::Vec3f up{from.x, from.y, from.z + kUnderfoot};
    return for_s * sh::trace_move(s.sv, up, sh::kPlayerMins, sh::kPlayerMaxs, up + run * for_s,
                                  sh::kTraceNormal, me)
                       .fraction;
  };
  if (!in_lane(e, self.origin)) return false;
  const sh::Vec3f slide{self.velocity.x, self.velocity.y, 0};  // a second of it
  const sh::Vec3f carry = slide * runs(self.origin, slide, kSwing_s);
  const sh::Vec3f from = self.origin + carry;
  const bool on_it = t < f.lane_until;
  if (!on_it) {
    Legs own;  // what he presses now
    own.carry = carry;
    if (cmd.forward != 0 || cmd.side != 0) {
      own.a = along(cmd.angles.y +
                    ge::core::libm::atan2(-static_cast<double>(cmd.side), cmd.forward) * kDeg);
      own.a_s = runs(from, own.a, kAll_s);
      own.turn_s = kAll_s;
    }
    if (!meets_on(e, self.origin, own)) return false;
  }
  // How soon the best second leg (`turn_s`, `next`) after a first along `way` is out of the lane
  // for good; kNever: none is before `under_s`.
  float turn_s = 0;
  double next = 0;
  const auto out_by = [&](double way, float under_s) {
    float best_s = kNever;
    // Over a sill as his feet go, too (mine4's passage out has one: read as a wall, he ran past
    // it).
    const auto clear = [&](float lift) {
      return dodge_clear(s.sv, {from.x, from.y, from.z + lift}, static_cast<float>(way + 90), 1,
                         me);
    };
    if (!clear(0) && !clear(kUnderfoot)) return best_s;
    Legs legs;
    legs.carry = carry;
    legs.a = along(way);
    legs.a_s = runs(from, legs.a, kAll_s);
    for (int turn = 1; turn <= kTurns; turn++) {
      legs.turn_s = kTurn_s * static_cast<float>(turn);
      if (legs.turn_s >= std::min(best_s, under_s)) break;
      const sh::Vec3f corner = self.origin + legs.at(kSwing_s + legs.turn_s);
      for (int j = 0; j < 8; j++) {
        legs.b = along(45.0 * j);
        legs.b_s = runs(corner, legs.b, kAll_s - legs.turn_s);
        float out_s = kNever;
        for (int i = 1; i < kLaneSteps && out_s >= kNever; i++)
          if (!in_lane(e, self.origin + legs.at(at_step(i)))) out_s = at_step(i);
        if (out_s < std::min(best_s, under_s) && !in_lane(e, self.origin + legs.at(kAll_s)) &&
            !meets_on(e, self.origin, legs)) {
          best_s = out_s;
          turn_s = legs.turn_s;
          next = 45.0 * j;
        }
      }
      if (legs.a_s < legs.turn_s) break;  // stopped before this turn: a later one is the same
    }
    return best_s;
  };
  // The corner of the way he is on is turned when he said he would, not put off.
  if (on_it && t >= f.lane_turn_at) {
    f.lane_way = f.lane_next;
    f.lane_turn_at = t + kAll_s;
  }
  float best_s = on_it ? out_by(f.lane_way, kNever) : kNever;
  bool found = best_s < kNever;
  if (found) {
    best_s -= kKeepWay_s;
    if (t + turn_s < f.lane_turn_at) {
      f.lane_turn_at = t + turn_s;
      f.lane_next = next;
    }
  }
  for (int k = 0; k < 8; k++) {
    const double way = 45.0 * k;
    const float out_s = out_by(way, best_s);
    if (out_s >= best_s) continue;
    best_s = out_s;
    f.lane_way = way;
    f.lane_next = next;
    f.lane_turn_at = t + turn_s;
    found = true;
  }
  // Nothing found for a moment on his way out, he keeps to it: over the sill at the alcove's mouth
  // his head met the lintel, and his own way took him back down into the lane.
  if (!found && !on_it) return false;
  if (found) f.lane_until = t + kOnIt_s;
  // Along it under whatever view he has: the fingers steer (keyboard.hpp).
  const double off = (f.lane_way - cmd.angles.y) / kDeg;
  cmd.forward = static_cast<int16_t>(400 * ge::core::libm::cos(off));
  cmd.side = static_cast<int16_t>(-400 * ge::core::libm::sin(off));
  if (sill_ahead(s, self, me, along(f.lane_way) * (1 / kRun)) &&
      static_cast<int64_t>(t / kHop_s) % 2 == 0)
    cmd.buttons |= sh::kButtonJump;
  return true;
}

// The floor a lever tips down onto: from its hinge `at` along `to` (a unit long) as far as it
// reaches, his own half width round it.
struct Tips {
  sh::Vec3f at{}, to{};
  float far = 0, half = 0;
  bool over(sh::Vec3f p) const {
    const float x = p.x - at.x, y = p.y - at.y;
    const float on = x * to.x + y * to.y, off = std::fabs(x * to.y - y * to.x);
    return on > -half && on < far && off < half;
  }
};

// A lever or a pole hinged at its foot that is tipping over beside him: out from where it comes
// down, by the heading that is out of there soonest, his own way let be when it is clear of it
// (fact1's valve: the plate beside it tips it, he lined up a jump on the spot it came down on, and
// it held him by the head till the water had him). True when the keys are taken.
bool tipping_left(const BotView& s, const sh::Edict& self, int me, sh::MoveCmd& cmd) {
  constexpr float kLever = 128;               // one longer than this is a bridge or a gate, units
  constexpr float kPole = 24;                 // and shorter than this a stone or a gib
  constexpr float kSlow = 1;                  // degrees/s: hanging still
  constexpr float kThick = 8;                 // half of what it is across
  constexpr float kStride = 16;               // each heading looked at so far apart, units
  constexpr int kStrides = 7;                 // and so many times
  constexpr float kMargin = kStride + kRoom;  // his half width and the room he keeps
  const bool pressed = cmd.forward != 0 || cmd.side != 0;
  const double wish =
      cmd.angles.y + ge::core::libm::atan2(-static_cast<double>(cmd.side), cmd.forward) * kDeg;
  for (int32_t ent = 1; ent < s.sv.num_edicts; ent++) {
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(ent)];
    if (e.free || ent == me || ent == self.groundentity || e.solid == sh::kSolidSlidebox ||
        std::fabs(e.avelocity.x) + std::fabs(e.avelocity.z) < kSlow)
      continue;
    const float tall = e.absmax.z - e.origin.z, deep = e.origin.z - e.absmin.z;
    const float feet = self.origin.z + sh::kPlayerMins.z;
    if (tall <= deep || tall > kLever || tall < kPole ||
        e.origin.z > self.origin.z + sh::kPlayerMaxs.z || e.origin.z + tall < feet)
      continue;
    // Where its top goes: a pitch takes it along its own heading, a roll to the right of that.
    const double yaw = e.angles.y / kDeg;
    const float c = static_cast<float>(ge::core::libm::cos(yaw));
    const float n = static_cast<float>(ge::core::libm::sin(yaw));
    const float across = std::sqrt(e.avelocity.x * e.avelocity.x + e.avelocity.z * e.avelocity.z);
    const sh::Vec3f to{(e.avelocity.x * c + e.avelocity.z * n) / across,
                       (e.avelocity.x * n - e.avelocity.z * c) / across, 0};
    const Tips lane{e.origin, to, tall + kMargin, kThick + kMargin};
    const auto strides_in = [&](double way) {
      const sh::Vec3f step = along(way) * (kStride / kRun);
      int in = 0;
      for (int i = 0; i <= kStrides; i++)
        if (lane.over(self.origin + step * static_cast<float>(i))) in++;
      return in;
    };
    const bool stands_in = lane.over(self.origin);
    int least = pressed ? strides_in(wish) : stands_in ? kStrides + 2 : 0;
    if (least == 0) continue;
    int best = -1;
    double best_off = 360;
    for (int k = 0; k < 8; k++) {
      const double way = cmd.angles.y + 45.0 * k;
      const double off = pressed ? std::fabs(std::remainder(way - wish, 360.0)) : 0;
      const int in = strides_in(way);
      if (in > least || (in == least && off >= best_off) ||
          !dodge_clear(s.sv, self.origin, static_cast<float>(way + 90), 1, me))
        continue;
      least = in;
      best = k;
      best_off = off;
    }
    if (best < 0) {
      if (stands_in) return false;
      cmd.forward = cmd.side = 0;  // nothing better than to wait outside
      return true;
    }
    press(cmd, best);
    return true;
  }
  return false;
}

// A step that way goes over the edge of a deep pit (mine4's ledge under its crusher: the step clear
// of it was one down a shaft no way leads out of).
bool deep_beside(const sh::Server& sv, sh::Vec3f from, sh::Vec3f run, int me) {
  const sh::Vec3f over = from + run * (kDeepLook / std::max(sh::length(run), 1.f));
  const sh::HullTrace there =
      sh::trace_move(sv, from, sh::kPlayerMins, sh::kPlayerMaxs, over, sh::kTraceNoMonsters, me);
  const sh::Vec3f lip = there.endpos;
  const sh::HullTrace down =
      sh::trace_move(sv, lip, sh::kPlayerMins, sh::kPlayerMaxs, {lip.x, lip.y, lip.z - kDeep},
                     sh::kTraceNoMonsters, me);
  return !there.startsolid && !down.startsolid && down.fraction >= 1;
}

}  // namespace

bool mover_dodge(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const Pilot& p = f.bot.pilot.pilot;
  if (!f.features[Feature::moverdodge] || p.g == nullptr || p.crushing) return false;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  if (self.waterlevel > 1 || p.mode == PilotMode::ride) return false;
  // Off his feet he is let fly, unless he is on his way out of a lane: a dip or a sill in it lifts
  // him for a moment (mine4's passage, half in it he was turned back up the hall by his own way
  // and the driller had him).
  if (((self.flags & sh::kFlagOnGround) == 0 || p.mode == PilotMode::jump ||
       p.mode == PilotMode::air) &&
      t >= f.lane_until)
    return false;
  if ((self.flags & sh::kFlagOnGround) != 0 && tipping_left(s, self, me, cmd)) return true;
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
  for (const int32_t ent : p.g->crushers) {
    if (ent <= 0 || ent >= s.sv.num_edicts || ent == self.groundentity) continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(ent)];
    if (!e.free && along_floor(e) && e.absmax.z >= self.origin.z + sh::kPlayerMins.z + kUnderfoot &&
        leave_lane(f, s, self, me, e, t, cmd))
      return true;
  }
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
    if (p.set.lip_walk > 0 && deep_beside(s.sv, self.origin, along(way), me)) continue;
    const float at = first(along(way));
    const double off = pressed ? std::fabs(std::remainder(way - wish, 360.0)) : 0;
    if (at < best || (at == best && (!took || off >= best_off))) continue;
    best = at;
    best_off = off;
    took = true;
    press(cmd, k);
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
  const sh::Vec3f off = across_from(e);
  const bool on_x = off.x >= off.y;
  if (std::max(off.x, off.y) >= kBackOff) {  // off its plate: watched till it is up
    // In a fight his feet are the fight's, but not back onto the plate (jail1's gate: he stood
    // before it five seconds, an infantryman's gun on him).
    if (f.range_fall && f.bot.aiming && (cmd.forward != 0 || cmd.side != 0)) {
      const sh::Vec3f to = along(
          cmd.angles.y + ge::core::libm::atan2(-static_cast<double>(cmd.side), cmd.forward) * kDeg);
      const float in = on_x ? (self.origin.x < e.absmin.x ? to.x : -to.x)
                            : (self.origin.y < e.absmin.y ? to.y : -to.y);
      if (in <= 0 || std::max(off.x, off.y) >= kBackOff + kRoomAt) return false;
    }
    cmd.forward = cmd.side = 0;
    return true;
  }
  cmd.forward = cmd.side = 0;
  // Straight away from its face.
  const double away = on_x ? (self.origin.x < e.absmin.x ? 180.0 : 0.0)
                           : (self.origin.y < e.absmin.y ? -90.0 : 90.0);
  const int k = static_cast<int>(std::lround(std::remainder(away - cmd.angles.y, 360.0) / 45)) & 7;
  press(cmd, k);
  return true;
}

bool car_boarded(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const Pilot& p = f.bot.pilot.pilot;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  const float speed2 = self.velocity.x * self.velocity.x + self.velocity.y * self.velocity.y;
  const sh::Edict* car = nullptr;
  if (f.ledge_guard && p.g != nullptr && (self.flags & sh::kFlagOnGround) != 0 &&
      (f.held_car != 0 || speed2 < kPushing * kPushing))
    for (const NavMover& m : p.g->movers) {
      if (!moving_platform(m) || !m.calls.empty() || m.ent <= 0 || m.ent >= s.sv.num_edicts ||
          m.ent == self.groundentity)
        continue;
      const sh::Edict& e = s.sv.edicts[static_cast<size_t>(m.ent)];
      const float up = e.absmax.z - (self.origin.z + sh::kPlayerMins.z);
      if (e.free || up < 2 || up > kUnderfoot + 1) continue;  // its box is a unit larger
      const float x = std::max(e.absmin.x - self.origin.x, self.origin.x - e.absmax.x);
      const float y = std::max(e.absmin.y - self.origin.y, self.origin.y - e.absmax.y);
      // (Within it by more than half his box he is aboard: the floor of fact2's cars lies under
      // their rim, and he was kept from running off one as it passed his floor.)
      if (std::max(x, y) > 0 && std::max(x, y) < sh::kPlayerMaxs.x + kHeldUp) car = &e;
      if (car != nullptr) break;
    }
  if (car == nullptr) {
    f.held_car = 0;
    return false;
  }
  if (f.held_car == 0) f.held_car = t;
  if (t < f.held_car + kHeldUp_s) return false;
  const sh::Vec3f to = (car->absmin + car->absmax) * 0.5f - self.origin;
  const double way = ge::core::libm::atan2(static_cast<double>(to.y), to.x) * kDeg;
  press(cmd, static_cast<int>(std::lround(std::remainder(way - cmd.angles.y, 360.0) / 45)) & 7);
  return true;
}

}  // namespace ge::shooterbots
