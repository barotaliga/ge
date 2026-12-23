// The tester's footwork (rtcw_tester_feet.hpp), felt out by moving his own box through the level.
//
// ge:summary The tester's footwork: his box felt along ladders, onto crates, over gaps and edges
// ge:keywords rtcw tester ladder jump leap gap edge deep-fall run-up foothold
// ge:skill shooter bots
// ge:test tests/rtcw_tester_course_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_feet.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {
namespace {

constexpr float kStep = 18, kHangs = 4;
constexpr float kStepSeconds = 0.05f;  // from one command to the next
constexpr float kLeapSpeed = 200, kLeapEdge = -6;
constexpr float kLeapAside = 8, kLeapDrift = 40, kLeapBack = 56, kLeapThere = 12, kHalf = 0.5f;
constexpr int32_t kBackMs = 1500;

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// Whether his next step still has the floor under it that he stands on, as he moves now. His foot
// is round, so the floor lets go of him before he is past its edge; off a low sill he flies as
// well.
bool footed(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot) {
  constexpr float kSill = 4;
  const auto floor = [&](sh::Vec3f at, float deep) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), at, vec(ps.mins),
                                         vec(ps.maxs), at - sh::Vec3f{0, 0, deep}, slot,
                                         gc::kRtcwMaskPlayerSolid);
  };
  const sh::Vec3f here = vec(ps.origin), step = vec(ps.velocity) * kStepSeconds;
  const RtcwTrace on = floor(here, kSill);
  if (on.fraction == 1 || on.normal.z <= 0) return false;
  const float falls = (on.normal.x * step.x + on.normal.y * step.y) / on.normal.z;
  return floor({here.x + step.x, here.y + step.y, here.z}, std::max(falls, 0.0f) + kSill).fraction <
         1;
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

bool rtcw_tester_springs(const RtcwGameRules& r, int32_t slot, sh::Vec3f to, sh::Vec3f& dir) {
  constexpr float kSlow = 60, kBesideIt = 20, kSpeedPerUnit = 6, kStepOn = 6, kSinks = 2;
  constexpr int32_t kAgainMs = 550;  // so long he stands before he can jump once more
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.ground_entity == gc::kRtcwEntityNone) return false;
  sh::Vec3f moves = vec(ps.velocity), on = to - vec(ps.origin);
  moves.z = on.z = 0;
  const float speed = std::max(sh::normalize(on) - kBesideIt, 0.0f) * kSpeedPerUnit;
  const float along = sh::dot(moves, on);
  if (sh::length(moves - on * std::min(along, speed)) > kSlow) {
    dir = moves * -1;
    sh::normalize(dir);
    return false;
  }
  if (r.game.level_time - r.seats[size_t(slot)].keep.jump_time < kAgainMs) {
    dir = moves * (-1 / kSlow);
    return false;
  }
  // Where the floor falls away before it he jumps from as high as he stands.
  const sh::Vec3f stepped = vec(ps.origin) + on * kStepOn;
  const float floor = ge::gen3::space_trace_capsule(
                          r.space, r.game.ents.data(), stepped, vec(ps.mins), vec(ps.maxs),
                          stepped - sh::Vec3f{0, 0, kStepOn}, slot, gc::kRtcwMaskPlayerSolid)
                          .end.z;
  const bool sinks = floor < ps.origin[2] - kSinks;
  if (along < speed && !sinks && footed(r, ps, slot)) {
    dir = on;
    return false;
  }
  return (ps.move_flags & gc::kRtcwFlagJumpHeld) == 0;
}

bool rtcw_tester_deep_ahead(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot,
                            sh::Vec3f dir, const RtcwWayPoint* next) {
  constexpr float kStepOn = 30, kTooDeep = 230, kSlim = 6, kBody = 18;
  if (ps.ground_entity == gc::kRtcwEntityNone || sh::length(dir) == 0) return false;
  sh::normalize(dir);
  const sh::Vec3f from = vec(ps.origin) + sh::Vec3f{0, 0, kStep};
  const auto sweep = [&](sh::Vec3f a, sh::Vec3f b, float half) {
    return ge::gen3::space_trace_capsule(r.space, r.game.ents.data(), a, {-half, -half, -24},
                                         {half, half, 24}, b, slot, gc::kRtcwMaskPlayerSolid);
  };
  // On a narrow way no further than where it turns.
  sh::Vec3f to = next != nullptr ? next->at - vec(ps.origin) : sh::Vec3f{};
  to.z = 0;
  const float turns = sh::normalize(to);
  const bool there = sh::dot(to, dir) > 0.9f && turns < kStepOn;
  const RtcwTrace on = sweep(from, from + dir * (there ? turns : kStepOn), kSlim);
  // A place of his way, as a window's sill, may hold no more than the edge of him.
  const float half = there ? kBody : kSlim;
  return on.fraction == 1 && sweep(on.end, on.end - sh::Vec3f{0, 0, kTooDeep}, half).fraction == 1;
}

bool rtcw_tester_leaps(const RtcwGameRules& r, RtcwTester& t, int32_t slot,
                       const RtcwWayPoint& next, sh::Vec3f& dir) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (ps.ground_entity == gc::kRtcwEntityNone) return false;
  const sh::Vec3f edge = t.way[t.way_at > 0 ? t.way_at - 1 : 0].at, moves = vec(ps.velocity);
  sh::Vec3f over = next.at - edge;
  over.z = 0;
  sh::normalize(over);
  const sh::Vec3f side{over.y, -over.x, 0}, off = vec(ps.origin) - edge;
  const float past = sh::dot(off, over), aside = sh::dot(off, side), drift = sh::dot(moves, side);
  const bool lined = std::fabs(aside) < kLeapAside && std::fabs(drift) < kLeapDrift;
  if (t.backs_since < 0) t.backs_since = now;
  // Far down he is in the air for long enough to get there without a run.
  if (edge.z - next.at.z > kRtcwLeapDeep) {
    // Carried aside he stops himself first: pushing on he would only slip off it.
    const bool there = sh::length({off.x, off.y, 0}) < kLeapThere;
    const bool steady = std::fabs(drift) < kLeapDrift;
    dir = there ? (steady ? over : moves * -1.0f) : off * -1.0f;
    dir.z = 0;
    sh::normalize(dir);
    return there && steady;
  }
  if (!t.runs) {
    dir = over * (-kLeapBack - past) - side * aside - moves * kRtcwBrake * kRtcwBrake;
    t.runs = lined && (past < kLeapThere - kLeapBack || sh::dot(moves, over) > kLeapSpeed);
    t.runs |= now - t.backs_since > kBackMs;
    dir.z = 0;
    sh::normalize(dir);
  }
  if (!t.runs) return false;
  dir = over - side * std::clamp((aside + drift * kRtcwBrake) / kLeapAside, -kHalf, kHalf);
  sh::normalize(dir);
  return past > kLeapEdge || (sh::dot(moves, over) > 0 && !footed(r, ps, slot));
}

bool rtcw_tester_holds_back(const RtcwGameRules& r, RtcwTester& t, sh::Vec3f here) {
  constexpr float kBodyHalf = 18, kBodyTall = 48, kBodyLow = 24;
  constexpr int32_t kStillsMs = 1200, kHoldsMs = 15'000;
  constexpr size_t kSeesHurt = 8;  // points of his way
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
    for (size_t i = t.way_at; i < std::min(t.way_at + kSeesHurt, t.way.size()); ++i)
      holds |= within(t.way[i].at, h.entity);
  }
  if (!holds) t.held_since = -1;
  if (holds && t.held_since < 0) t.held_since = now;
  return holds && now - t.held_since < kHoldsMs;  // one that never stops he runs through
}

}  // namespace shooters_edge::server
