// The step off a shot's line: its declarations and rules in shot_dodge.hpp.
//
// ge:summary The watch kept on shots in view, where each passes him, and the step off its line
// ge:keywords shot_dodge shot_pass sidestep incoming projectile barrel explobox
// ge:skill shooterbots bots
// ge:test tests/shooterbots_shot_dodge_test.cpp
#include "bot/brain/shot_dodge.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "bot/brain/dodge.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::shooterbots {

using fighter_parts::clear_line;

namespace {

constexpr double kReact_s = 0.25;   // watched this long before he moves, a person's choice of side
constexpr double kAhead_s = 1.2;    // one that arrives later is not his worry yet
constexpr double kForget_s = 0.3;   // not seen this long: gone, burst or out of view
constexpr double kCourse_s = 0.02;  // its course is known once it is watched this long
constexpr float kSeen = 50;         // in view: this far off the view's axis, degrees
constexpr float kHeard = 320;       // a grenade this near is heard bouncing, units
constexpr float kNail = 32;         // a shot no wider than this is a nail, units
constexpr double kStruck_s = 3;     // struck this lately, he knows he stands in a line of fire, s
constexpr float kFar = 1200;        // a shot farther off is not watched, units
constexpr float kOver = 120;        // one that passes this far over or under him is let go by
constexpr float kSlow = 150;        // slower than this it has come to rest, units/s
constexpr float kLying = 100;       // one that hurts from this far blasts, and lies till it does
constexpr float kLip = 32;          // over the lip of a stair it lies behind, units
constexpr double kFuse_s = 2.5;     // a grenade lies this long at most, s
constexpr float kLeave = 82;  // he runs until he is this much past its room: a blast's edge is
                              // felt at 160 (18 runs: two thirds of his own burst there)
constexpr double kOnward_s =
    0.35;                         // and none is run on into: where he is this long from now counts
constexpr double kAway_s = 0.4;   // his own is this long in getting clear of him, s
constexpr float kOwn = 64;        // first seen this near his eye, it is one he threw himself, units
constexpr float kAcross = 0.38f;  // an axis is pressed with this much of the way along it
constexpr float kBurstStep = 64;  // off barrels he looks for a place this far from him, units
constexpr float kBurstRim = 48;   // he keeps so much further off than a blast reaches: his
                                  // footwork carried him back in as it went off (power1)
constexpr float kBurstEdge = 16;  // and holds his shot till so far past it, units
constexpr float kBurstLess = 8;   // that lies so much less deep in their blasts, units
constexpr int kBurstWays = 8;     // of so many ways
constexpr float kBurstFar = 320;  // past its blast's reach, one before what he shoots at counts yet
constexpr double kFaced_s = 1;    // a monster out of sight for less than this still fights him, s
constexpr double kLeft_s = 0.15;  // so long after a step out of a barrel's blast he is leaving it
constexpr float kBurstBeside = 48;  // a shot passing this near a barrel may meet it, units
constexpr float kStepRun = 240;     // a step aside gains this much a second, its start counted
constexpr float kSpare = 16;        // and gets him this much past the shot's room, units
constexpr double kDeg = 180.0 / ge::core::kPi;

float flat(sh::Vec3f v) { return std::sqrt(v.x * v.x + v.y * v.y); }

// The watch on entity `ent` (a new one takes the place of the longest unseen).
SeenShot& watch_of(Fighter& f, int ent, double t) {
  SeenShot* old = &f.shots[0];
  for (SeenShot& w : f.shots) {
    if (w.ent == ent && t - w.last_t < (w.own ? kFuse_s : kForget_s)) return w;
    if (w.last_t < old->last_t) old = &w;
  }
  *old = {};
  old->ent = ent;
  return *old;
}

bool in_view(const Fighter& f, sh::Vec3f eye, sh::Vec3f at) {
  const sh::Vec3f d = at - eye;
  const double yaw = ge::core::libm::atan2(d.y, d.x) * kDeg;
  const double pitch = -ge::core::libm::atan2(d.z, flat(d)) * kDeg;
  return std::fabs(std::remainder(yaw - f.bot.yaw, 360.0)) < kSeen &&
         std::fabs(pitch - f.bot.pitch) < kSeen;
}

// Every shot in view taken in: where it is now, and its course off where it was.
void watch_shots(Fighter& f, const BotView& s, sh::Vec3f eye, double t) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const ge::shooter::WorldEntity& w = s.world.entities[static_cast<size_t>(e)];
    if (w.free || w.modelindex <= 0 || static_cast<size_t>(w.modelindex) >= s.models.size())
      continue;
    const sh::Vec3f d = w.origin - eye;
    if (d.x * d.x + d.y * d.y > kFar * kFar) continue;
    const float room = f.arsenal->shot_room(s.models[static_cast<size_t>(w.modelindex)]);
    // (A nail is stepped out of in a campaign alone, where a trap in a wall throws them down one
    // line; a player's stream follows him, and is the fight's own weaving.)
    if (room <= 0 || (room < kNail && !f.range_fall)) continue;
    // A grenade near him is heard bouncing, his back turned or not; and so is the next shot down
    // a line one has just struck him from.
    const bool heard = (room >= kLying || (f.range_fall && t - f.blow_from_t < kStruck_s)) &&
                       flat(d) < kHeard && std::fabs(d.z) < kOver;
    if (!heard && !in_view(f, eye, w.origin)) continue;
    // (One that lies behind the lip of a stair is heard there all the same: e2m2, his own thrown
    // down the steps before him and walked onto as it burst, the quad just picked up.)
    if (!clear_line(s, eye, w.origin) &&
        (!heard || room < kLying || !clear_line(s, eye, w.origin + sh::Vec3f{0, 0, kLip})))
      continue;
    SeenShot& shot = watch_of(f, e, t);
    if (shot.first_t < 0) {
      shot.first_t = t, shot.from = w.origin, shot.from_t = t;
      shot.own = flat(d) < kOwn;
    }
    shot.last_t = t;
    shot.at = w.origin;
    shot.room = room;
    // A bounce or a lob bends its course: worked out anew a few times a second.
    if (t - shot.from_t >= kCourse_s && (flat(w.origin - shot.from) > 1 || t - shot.from_t > 0.1)) {
      shot.course = (w.origin - shot.from) * static_cast<float>(1.0 / (t - shot.from_t));
      if (t - shot.from_t > 0.1) shot.from = w.origin, shot.from_t = t;
    }
  }
}

// Whether a grenade seen come to rest may still lie there: it bursts when its fuse is out. One he
// threw himself he knows of from the throw, and once it has left his hand he does not run on after
// it, still bouncing or not: the monster he threw it at sets it off with him beside it.
bool lies(const SeenShot& w, double t) {
  const double age = t - w.first_t;
  if (w.ent < 0 || w.room < kLying || age >= kFuse_s) return false;
  return w.own ? age >= kAway_s : age >= kReact_s && flat(w.course) < kSlow;
}

// The run along `way` (degrees) on `cmd`'s keys, the view left where it is.
void run_along(sh::MoveCmd& cmd, double way) {
  const double rel = (way - cmd.angles.y) / kDeg;
  const auto ahead = static_cast<float>(ge::core::libm::cos(rel));
  const auto left = static_cast<float>(ge::core::libm::sin(rel));
  cmd.forward = static_cast<int16_t>(std::fabs(ahead) < kAcross ? 0 : ahead > 0 ? 400 : -400);
  cmd.side = static_cast<int16_t>(std::fabs(left) < kAcross ? 0 : left > 0 ? -400 : 400);
}

// The way (degrees) he steps out of `next`'s room: of those with floor on them that get him clear
// before it passes, the one nearest the way his keys go already (e1m7's Chthon throws at him as
// long as he is in sight: each ball stepped back from square to its line, he went to and fro on one
// ledge until two met him); when none does in time, square off its line on the side it passes him,
// else the other. False when he is walled in.
bool step_way(const BotView& s, int me, const SeenShot& next, const ShotPass& pass,
              const sh::MoveCmd& cmd, float& way) {
  constexpr int kWays = 16;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  const auto clear = [&](double w) {
    return dodge_clear(s.sv, self, static_cast<float>(w + 90), 1, me);
  };
  const double line = ge::core::libm::atan2(next.course.y, next.course.x) * kDeg;
  const double side = next.course.x * pass.off.y - next.course.y * pass.off.x < 0 ? -90 : 90;
  if (cmd.forward != 0 || cmd.side != 0) {
    const double go = cmd.angles.y - ge::core::libm::atan2(static_cast<double>(cmd.side),
                                                           static_cast<double>(cmd.forward)) *
                                         kDeg;
    // From his own way outward, a step to each side in turn.
    for (int i = 0; i < kWays; i++) {
      const int turn = i % 2 == 0 ? i / 2 : -(i + 1) / 2;
      const double w = go + turn * (360.0 / kWays);
      const sh::Vec3f run{static_cast<float>(ge::core::libm::cos(w / kDeg)) * kStepRun,
                          static_cast<float>(ge::core::libm::sin(w / kDeg)) * kStepRun, 0};
      const ShotPass p = shot_pass(next.at, next.course, self, run);
      if (p.in_s >= 0 && flat(p.off) < next.room + kSpare) continue;
      if (!clear(w)) continue;
      way = static_cast<float>(w);
      return true;
    }
  }
  for (const double w : {line + side, line - side})
    if (clear(w)) {
      way = static_cast<float>(w);
      return true;
    }
  return false;
}

// THE GRENADE AT HIS FEET: one come to rest within its blast of him is run from, his own as much
// as an ogre's: straight away from it, else past it to the side that is clear.
bool leave_lying(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const ge::shooter::WorldEntity& him = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f self = him.origin;
  const sh::Vec3f onward = self + him.velocity * static_cast<float>(kOnward_s);
  for (SeenShot& w : f.shots) {
    if (!lies(w, t) || s.world.entities[static_cast<size_t>(w.ent)].free) continue;
    const sh::Vec3f off = self - w.at;
    // (In a campaign from as far as he keeps his own blasts: with the quad on, or low on health,
    // the edge of one is enough: e2m2, 120 health at 117 units.)
    const float leave = std::fmax(w.room + kLeave, f.range_fall ? f.blast_near : 0);
    if (std::fmin(flat(off), flat(onward - w.at)) > leave || std::fabs(off.z) > kOver) continue;
    const double out = ge::core::libm::atan2(off.y, off.x) * kDeg;
    for (const double turn : {0.0, 45.0, -45.0, 90.0, -90.0}) {
      if (!dodge_clear(s.sv, self, static_cast<float>(out + turn + 90), 1, me)) continue;
      run_along(cmd, out + turn);
      f.stats.shots_dodged += !w.stepped;
      w.stepped = true;
      return true;
    }
  }
  return false;
}

// What in the world bursts when it is shot with him inside its blast, in plain line of him:
// `visit(middle, room, far)` for each, its middle, its blast's reach and how far off he is. Those
// up to `more` past their blast's reach too.
template <class Visit>
void bursts_round(const Fighter& f, const BotView& s, sh::Vec3f self, const Visit& visit,
                  float more = 0) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const ge::shooter::WorldEntity& w = s.world.entities[static_cast<size_t>(e)];
    if (w.free || w.modelindex <= 0 || static_cast<size_t>(w.modelindex) >= s.models.size())
      continue;
    const float room = f.arsenal->burst_room(s.models[static_cast<size_t>(w.modelindex)]);
    if (room <= 0) continue;
    const sh::Vec3f middle = w.origin + (w.mins + w.maxs) * 0.5f;
    const sh::Vec3f off = self - middle;
    const float far = std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z);
    if (far < room + more && far >= 1 && clear_line(s, self, middle)) visit(middle, room, far);
  }
}

// WHAT BURSTS WHEN IT IS SHOT, STOOD BESIDE IN A FIGHT: a barrel or an exploding box within its
// blast of him while a monster has him in sight, or had a moment ago, is stepped away from, off all
// of them at once (one sets off the next; power1: 97 health lost among four barrels in half a
// second). In a campaign alone, and only while the fight lasts: his way may lead between them.
bool leave_burst(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  if (!f.range_fall || f.arsenal->burst_room == nullptr) return false;
  bool faced = false;
  for (const Contact& k : f.bot.senses.contacts)
    faced |= k.ent == f.bot.target && (k.visible || t - k.seen.at < kFaced_s);
  if (!faced || !step_off_bursts(f, s, me, cmd)) return false;
  f.burst_left = t;
  return true;
}

}  // namespace

ShotPass shot_pass(sh::Vec3f at, sh::Vec3f v, sh::Vec3f self, sh::Vec3f run) {
  const sh::Vec3f rel = self - at, closing = v - run;
  const double cc = closing.x * closing.x + closing.y * closing.y;
  if (cc < 1) return {};
  ShotPass p;
  p.in_s = (rel.x * closing.x + rel.y * closing.y) / cc;
  p.off = rel - closing * static_cast<float>(p.in_s);
  return p;
}

bool near_shot(sh::Vec3f eye, sh::Vec3f target, sh::Vec3f at, float within) {
  const sh::Vec3f line = target - eye, to = at - eye;
  const float len2 = line.x * line.x + line.y * line.y + line.z * line.z;
  if (len2 < 1) return false;
  const float u = (to.x * line.x + to.y * line.y + to.z * line.z) / len2;
  if (u <= 0) return false;  // (one behind the target is met by the shots that miss him)
  const sh::Vec3f off = to - line * u;
  return off.x * off.x + off.y * off.y + off.z * off.z < within * within;
}

bool step_off_bursts(const Fighter& f, const BotView& s, int me, sh::MoveCmd& cmd) {
  if (f.arsenal->burst_room == nullptr) return false;
  struct Burst {
    sh::Vec3f at;
    float room;
  };
  std::vector<Burst> round;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  bursts_round(
      f, s, self,
      [&](sh::Vec3f middle, float room, float) { round.push_back({middle, room + kBurstRim}); },
      kBurstStep);
  // What all of them would do to him at `spot`, in units deep in their blasts.
  const auto deep = [&](sh::Vec3f spot) {
    float sum = 0;
    for (const Burst& b : round) sum += std::max(0.0f, b.room - sh::length(spot - b.at));
    return sum;
  };
  float least = deep(self) - kBurstLess;
  double best = 0;
  bool found = false;
  for (int k = 0; k < kBurstWays; k++) {
    const double out = k * (360.0 / kBurstWays);
    const sh::ViewAxes ax = sh::angle_vectors({0, static_cast<float>(out), 0});
    const float there = deep(self + ax.forward * kBurstStep);
    if (there >= least || !dodge_clear(s.sv, self, static_cast<float>(out + 90), 1, me)) continue;
    least = there;
    best = out;
    found = true;
  }
  if (found) run_along(cmd, best);
  return found;
}

bool burst_before(const Fighter& f, const BotView& s, int me, sh::Vec3f eye, sh::Vec3f target,
                  bool& near) {
  near = false;
  if (f.arsenal->burst_room == nullptr) return false;
  bool met = false;
  bursts_round(
      f, s, s.world.entities[static_cast<size_t>(me)].origin,
      [&](sh::Vec3f middle, float room, float far) {
        if (!near_shot(eye, target, middle, kBurstBeside)) return;
        met = true;
        near = near || far < room + kBurstEdge;
      },
      kBurstFar);
  return met;
}

bool burst_on_line(const Fighter& f, const BotView& s, int me, double t, sh::Vec3f eye,
                   sh::Vec3f target) {
  if (!f.range_fall) return false;
  bool near = false;
  if (!burst_before(f, s, me, eye, target, near) || !near) return false;
  sh::MoveCmd out;
  return t - f.burst_left <= kLeft_s || step_off_bursts(f, s, me, out);
}

bool shot_dodge(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  if (!f.features[Feature::shotdodge] || f.arsenal->shot_room == nullptr) return false;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + f.bot.senses.set.view_height};
  watch_shots(f, s, eye, t);
  const PilotMode mode = f.bot.pilot.pilot.mode;
  if ((self.flags & sh::kFlagOnGround) == 0 || self.waterlevel > 1 || mode == PilotMode::run_up ||
      mode == PilotMode::jump || mode == PilotMode::air || mode == PilotMode::grenade ||
      mode == PilotMode::ride)
    return false;
  SeenShot* next = nullptr;
  ShotPass pass;
  for (SeenShot& w : f.shots) {
    if (w.ent < 0 || t - w.last_t > kForget_s || t - w.first_t < kReact_s || flat(w.course) < kSlow)
      continue;
    // Where he is going without it: once he steps aside the step is held until it has gone by.
    const ShotPass p =
        shot_pass(w.at, w.course, self.origin, w.aside ? sh::Vec3f{} : self.velocity);
    const double over = w.at.z + w.course.z * p.in_s - self.origin.z;
    if (p.in_s < 0 || p.in_s > kAhead_s || flat(p.off) > w.room || std::fabs(over) > kOver)
      continue;
    if (next == nullptr || p.in_s < pass.in_s) next = &w, pass = p;
  }
  if (next == nullptr) return leave_lying(f, s, me, t, cmd) || leave_burst(f, s, me, t, cmd);
  if ((!next->aside || !dodge_clear(s.sv, self.origin, next->way + 90, 1, me)) &&
      !step_way(s, me, *next, pass, cmd, next->way))
    return false;
  next->aside = true;
  run_along(cmd, next->way);
  f.stats.shots_dodged += !next->stepped;
  next->stepped = true;
  return true;
}

}  // namespace ge::shooterbots
