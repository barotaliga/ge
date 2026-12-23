// The tester's footwork (rtcw_tester_feet.hpp).
//
// ge:summary The tester's footwork: strides, ladders faced, jumps waited for, edges and blades
// ge:keywords rtcw tester ladder jump leap gap edge deep-fall way_feet way_keys foothold
// ge:skill shooter bots
// ge:test tests/rtcw_tester_course_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_feet.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {
namespace {

constexpr float kStopsBy = 5, kCreeps = 40;  // before an edge: units a second, by each unit off it
constexpr float kStep = 18, kHangs = 4;
constexpr float kOverBumps = 40;   // no higher over the floor than this he still runs along it
constexpr float kFaces = 5;        // degrees off a ladder's face, and he takes hold of it
constexpr float kLooksAside = 30;  // so far off his way he swims by the keys alone
constexpr float kBrakes = 100;     // the speed he puts all his strength against
constexpr float kLookUp = -60, kLookDown = 60;
constexpr int8_t kFull = 127;
constexpr int32_t kNextJumpMs = 850;  // from one jump to the next

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

float half_turn(float degrees) { return std::remainder(degrees, 360.0f); }

// Against the way he moves.
sh::Vec3f brake(const gc::RtcwPlayerState& ps) {
  sh::Vec3f moves = vec(ps.velocity) * (-1 / kBrakes);
  moves.z = 0;
  return sh::length(moves) > 1 ? moves * (1 / sh::length(moves)) : moves;
}

// Whether the pace he goes at carries him off his way and over a deep edge, as when he turns onto
// a board at a run.
bool carried_off(const RtcwGameRules& r, const RtcwTester& t, const gc::RtcwPlayerState& ps,
                 int32_t slot) {
  constexpr float kAheadS = 0.2f, kTooDeep = 230, kBody = 16;
  for (size_t i = t.feet.next(); i < std::min(t.feet.next() + 3, t.way.steps.size()); i++) {
    const sb::WayGait gait = t.way.steps[i].gait;
    if (gait != sb::WayGait::walk && gait != sb::WayGait::stoop && gait != sb::WayGait::hop)
      return false;  // he means to go over
  }
  sh::Vec3f on = vec(ps.velocity) * kAheadS;
  on.z = 0;
  if (sh::length(on) < kStep) return false;
  const sh::Vec3f from = vec(ps.origin) + sh::Vec3f{0, 0, kStep};
  const auto sweep = [&](sh::Vec3f a, sh::Vec3f b) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), a, {-kBody, -kBody, -24},
                                         {kBody, kBody, 24}, b, slot, gc::kRtcwMaskPlayerSolid);
  };
  const RtcwTrace ahead = sweep(from, from + on);
  return ahead.fraction == 1 &&
         sweep(ahead.end, ahead.end - sh::Vec3f{0, 0, kTooDeep}).fraction == 1;
}

// Whether the pace he goes at, or falls with, carries him past what he means to come down on, as a
// ledge under a roof's edge, and there is no floor there.
bool falls_past(const RtcwGameRules& r, const RtcwTester& t, const gc::RtcwPlayerState& ps,
                int32_t slot) {
  constexpr float kAheadS = 0.2f, kSmall = 60, kBody = 16, kFallsBy = gc::kRtcwDefaultGravity;
  constexpr size_t kLegs = 4;
  const sh::Vec3f here = vec(ps.origin), moves{ps.velocity[0], ps.velocity[1], 0};
  const size_t next = t.feet.next();
  size_t i = next;
  while (i < std::min(next + kLegs, t.way.steps.size()) && t.way.steps[i].gait == sb::WayGait::walk)
    i++;
  if (i >= std::min(next + kLegs, t.way.steps.size()) || t.way.steps[i].gait != sb::WayGait::fall)
    return false;
  if (i > next) {
    const sh::Vec3f off = t.way.steps[i - 1].at - here;
    if (std::hypot(off.x, off.y) > sh::length(moves) * kAheadS) return false;  // not there yet
  }
  const float drop = here.z - t.way.steps[i].at.z, sinks = -ps.velocity[2];
  if (drop < kSmall) return false;
  const float falls = (std::sqrt(sinks * sinks + 2 * kFallsBy * drop) - sinks) / kFallsBy;
  const sh::Vec3f from = here + sh::Vec3f{0, 0, kStep}, lands = from + moves * falls;
  const RtcwTrace under =
      ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), here, {-kBody, -kBody, -24},
                                    {kBody, kBody, 24}, lands, slot, gc::kRtcwMaskPlayerSolid);
  if (under.fraction < 1) return false;  // a wall stops him
  return ge::gen3::space_trace_capsule(
             r.space, r.game.ents.data(), lands, {-kBody, -kBody, -24}, {kBody, kBody, 24},
             lands - sh::Vec3f{0, 0, drop + kStep + kSmall}, slot, gc::kRtcwMaskPlayerSolid)
             .fraction == 1;
}

}  // namespace

sh::Vec3f rtcw_tester_ladder(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot) {
  constexpr std::array<sh::Vec3f, 4> kWays = {{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}}};
  const sh::Vec3f here = vec(ps.origin);
  for (const sh::Vec3f way : kWays) {
    const RtcwTrace face =
        ge::gen3::space_trace(r.space, r.game.ents.data(), here, vec(ps.mins), vec(ps.maxs),
                              here + way * kHangs, slot, gc::kRtcwMaskPlayerSolid);
    if (face.fraction < 1 && (face.surface_flags & gc::kRtcwSurfLadder) != 0) return way;
  }
  return {};
}

bool rtcw_tester_deep_ahead(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot,
                            sh::Vec3f dir, const sh::Vec3f* next) {
  constexpr float kStepOn = 30, kTooDeep = 230, kSlim = 6, kBody = 18;
  if (ps.ground_entity == gc::kRtcwEntityNone || sh::length(dir) == 0) return false;
  sh::normalize(dir);
  const sh::Vec3f from = vec(ps.origin) + sh::Vec3f{0, 0, kStep};
  const auto sweep = [&](sh::Vec3f a, sh::Vec3f b, float half) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), a, {-half, -half, -24},
                                         {half, half, 24}, b, slot, gc::kRtcwMaskPlayerSolid);
  };
  // On a narrow way no further than where it turns.
  sh::Vec3f to = next != nullptr ? *next - vec(ps.origin) : sh::Vec3f{};
  to.z = 0;
  const float turns = sh::normalize(to);
  const bool there = sh::dot(to, dir) > 0.9f && turns < kStepOn;
  const RtcwTrace on = sweep(from, from + dir * (there ? turns : kStepOn), kSlim);
  // A place of his way, as a window's sill, may hold no more than the edge of him.
  const float half = there ? kBody : kSlim;
  return on.fraction == 1 && sweep(on.end, on.end - sh::Vec3f{0, 0, kTooDeep}, half).fraction == 1;
}

RtcwTesterStride rtcw_tester_strides(const RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool ground = ps.ground_entity != gc::kRtcwEntityNone;
  sb::WaySelf self{vec(ps.origin), vec(ps.velocity), ground, rtcw_way_swims(r, vec(ps.origin))};
  const size_t was = t.feet.next();
  const sb::WayGait gait = was < t.way.steps.size() ? t.way.steps[was].gait : sb::WayGait::start;
  if (!ground && !self.water && gait == sb::WayGait::walk) {
    // Off a bump at a run he is in the air a while: he is over the places he runs by all the same.
    const RtcwTrace under = ge::gen3::space_trace_capsule(
        r.space, r.game.ents.data(), self.at, vec(ps.mins), vec(ps.maxs),
        self.at - sh::Vec3f{0, 0, kOverBumps}, slot, gc::kRtcwMaskPlayerSolid);
    self.ground = !under.start_solid && under.fraction < 1;
    if (self.ground) self.at = under.end;
  }
  RtcwTesterStride out;
  out.want = t.view;
  // The next jump is a while off yet: he does not run at the edge before it.
  const bool jumps = r.game.level_time - r.seats[size_t(slot)].keep.jump_time >= kNextJumpMs;
  if (ground && !jumps && gait == sb::WayGait::leap) {
    out.dir = brake(ps);
    return out;
  }
  const sb::WayKeys keys =
      t.feet.step(self, float(r.game.level_time - r.game.previous_time) * 0.001f);
  if (t.feet.lost() || t.feet.there()) return out;
  const sb::WayPace& to = t.way.steps[t.feet.next()];
  const sh::ViewAxes faced = sh::angle_vectors({0, keys.yaw, 0});
  out.dir = faced.forward * keys.ahead + faced.right * keys.side;
  out.want = {keys.pitch, keys.yaw, 0};
  if (to.gait == sb::WayGait::leap) {
    // The speed asked for is one of a sprint's: he runs at what a run is enough for.
    const float asked = keys.ahead * rtcw_way_body().run;
    out.sprints = asked > kRtcwRun;
    if (!out.sprints) out.dir = out.dir * (rtcw_way_body().run / kRtcwRun);
  }
  if (!self.water && (carried_off(r, t, ps, slot) || falls_past(r, t, ps, slot)))
    out.dir = brake(ps);
  if (keys.low) out.up = -kFull;
  if (keys.jump) out.up = kFull;
  if (const size_t on = t.feet.next() + 1;
      ground && on < t.way.steps.size() && t.way.steps[on].gait == sb::WayGait::leap) {
    // Up to an edge he leaps from he comes no faster than he can stop.
    const sh::Vec3f off = to.at - self.at;
    const float slow = (std::hypot(off.x, off.y) * kStopsBy + kCreeps) / kRtcwRun;
    if (const float pace = sh::length(out.dir); pace > slow) out.dir = out.dir * (slow / pace);
  }
  if (to.gait == sb::WayGait::climb || to.gait == sb::WayGait::descend) {
    // His face to the rungs all the way, from before he has hold of them.
    const bool down = to.gait == sb::WayGait::descend;
    out.want = {down ? kLookDown : kLookUp, ge::gen3::to_angles({to.into_x, to.into_y, 0}).y, 0};
    const bool faces = std::fabs(half_turn(out.want.y - t.view.y)) < kFaces;
    if (down && ground && !faces) out.dir = brake(ps);
  } else if (self.water) {
    const float aside = std::max(std::fabs(half_turn(keys.yaw - t.view.y)),
                                 std::fabs(half_turn(keys.pitch - t.view.x)));
    if (aside > kLooksAside && std::fabs(keys.pitch) > kLooksAside)
      out.up = keys.pitch < 0 ? kFull : int8_t(-kFull);
  } else if (to.gait == sb::WayGait::hop && keys.low) {
    // Onto a ledge with room for him stooped alone he jumps standing, and stoops in the air.
    const bool under = ps.origin[2] < to.at.z - kStep * 0.5f;
    const bool held = (ps.move_flags & gc::kRtcwFlagJumpHeld) != 0;
    if (ground && under) out.up = jumps && !held ? kFull : int8_t(0);
  }
  return out;
}

bool rtcw_tester_holds_back(const RtcwGameRules& r, RtcwTester& t, sh::Vec3f here) {
  constexpr float kBodyHalf = 18, kBodyTall = 48, kBodyLow = 24;
  constexpr int32_t kStillsMs = 1200, kHoldsMs = 15'000;
  constexpr float kSeesHurt = 130;  // so far along his way
  const int32_t now = r.game.level_time;
  for (const RtcwSwitch& s : r.switches.all) {
    if (!s.on || r.game.sp[size_t(s.entity)].spawn != kRtcwSpawnTriggerHurt) continue;
    const auto known = std::ranges::find(t.hurts, s.entity, &RtcwTesterHurts::entity);
    if (known == t.hurts.end())
      t.hurts.push_back({s.entity, now});
    else
      known->at = now;
  }
  const auto within = [&](sh::Vec3f at, int32_t entity) {
    const RtcwShared& box = r.game.ents[size_t(entity)].r;
    return at.x + kBodyHalf > box.absmin.x && at.x - kBodyHalf < box.absmax.x &&
           at.y + kBodyHalf > box.absmin.y && at.y - kBodyHalf < box.absmax.y &&
           at.z + kBodyTall > box.absmin.z && at.z - kBodyLow < box.absmax.z;
  };
  bool holds = false;
  for (const RtcwTesterHurts& h : t.hurts) {
    if (now - h.at > kStillsMs) continue;
    if (within(here, h.entity)) return false;
    float on = 0;
    for (size_t i = t.feet.next(); i < t.way.steps.size() && on < kSeesHurt; ++i) {
      const sh::Vec3f at = t.way.steps[i].at;
      on += sh::length(at - (i > t.feet.next() ? t.way.steps[i - 1].at : here));
      holds |= within(at, h.entity);
    }
  }
  if (!holds) t.held_since = -1;
  if (holds && t.held_since < 0) t.held_since = now;
  return holds && now - t.held_since < kHoldsMs;  // one that never stops he runs through
}

}  // namespace shooters_edge::server
