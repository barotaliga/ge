// Who a single player character has seen (rtcw_cast_seen.hpp).
//
// ge:summary Return to Castle Wolfenstein's character sightings: record, events, enemies, sharing
// ge:keywords rtcw cast sighting visibility-list share-sight
// ge:skill shooter
// ge:test tests/rtcw_cast_seen_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_seen.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;

constexpr int32_t kTrailStepMs = 1000;
constexpr int32_t kFreshEnemyMs = 5000;  // a friend's enemy this recent is shared
constexpr float kZoomReach = 10;

}  // namespace

void rtcw_seen_now(RtcwSeen& s, ge::shooter::Vec3f pos, ge::shooter::Vec3f vel, int32_t health,
                   int32_t time, bool direct) {
  s.trail_count = 0;
  s.checked_at = s.seen_at = time;
  s.seen_pos = pos;
  s.seen_vel = vel;
  s.health_seen = health - 1;
  s.marks |= kRtcwSeenUnhandled;
  if (!direct) return;
  s.direct_at = s.direct_checked_at = time;
  s.direct_pos = pos;
}

void rtcw_seen_missed(RtcwSeen& s, ge::shooter::Vec3f pos, int32_t time, bool direct) {
  s.checked_at = s.missed_at = time;
  if (direct) s.direct_checked_at = s.direct_missed_at = time;
  if (s.trail_count >= kRtcwTrailMarks) return;
  const int32_t due = (s.trail_count + 1) * kTrailStepMs;
  if (time - s.seen_at > due) s.trail[s.trail_count++] = pos;
}

RtcwSightEvent rtcw_sight_event(const RtcwSightOf& of, bool& corpse_said) {
  if (!of.named) return RtcwSightEvent::kNone;
  if (of.dead) {
    if (of.died_at <= of.last_seen) return RtcwSightEvent::kNone;  // dead when last seen
    if (!of.friend_side) return RtcwSightEvent::kEnemyCorpse;
    if (corpse_said) return RtcwSightEvent::kNone;
    corpse_said = true;
    return RtcwSightEvent::kFriendCorpse;
  }
  const bool first = of.last_seen == 0;
  return first && of.friend_side ? RtcwSightEvent::kSight : RtcwSightEvent::kNone;
}

bool rtcw_seen_takes_enemy(const RtcwSeen& s, float apart, float inner_radius, bool zooming,
                           gc::RtcwCastState state) {
  if ((s.marks & kRtcwSeenEnemy) != 0) return false;
  const float reach = zooming ? inner_radius * kZoomReach : inner_radius;
  return apart < reach || state >= gc::RtcwCastState::kAlert;
}

RtcwFriendCall rtcw_seen_friend(RtcwSeen& s, const RtcwFriendSeen& f, gc::RtcwCastState mine) {
  using S = gc::RtcwCastState;
  const bool wants_help =
      f.dead || (mine < S::kCombat && f.state >= S::kCombat && f.thinks && f.fighting_an_enemy);
  if (wants_help) {
    if ((s.marks & kRtcwSeenInspected) != 0) return RtcwFriendCall::kNone;
    s.marks |= kRtcwSeenInspect;
    return RtcwFriendCall::kInspect;
  }
  const bool alarmed = mine < S::kAlert && f.state == S::kAlert && f.thinks;
  return alarmed ? RtcwFriendCall::kGoAlert : RtcwFriendCall::kNone;
}

RtcwShareResult rtcw_seen_share(RtcwSeen& mine, const RtcwSeen& theirs, int32_t time) {
  RtcwShareResult r;
  const bool they_hold = (theirs.marks & kRtcwSeenEnemy) != 0;
  const bool we_hold = (mine.marks & kRtcwSeenEnemy) != 0;
  const bool fresher = theirs.seen_at > mine.seen_at;
  const bool fresh_enemy = theirs.seen_at > time - kFreshEnemyMs && they_hold && !we_hold;
  if (!fresher && !fresh_enemy) return r;
  r.shared = true;
  r.told = mine.direct_at == 0 && theirs.direct_at != 0 && they_hold;
  const RtcwSeen before = mine;
  mine = theirs;
  mine.marks = before.marks;  // our own marks stay as they were
  if (before.seen_at > theirs.seen_at) mine.seen_at = before.seen_at;
  if (they_hold && !we_hold) {
    mine.marks |= kRtcwSeenEnemy;
    r.became_enemy = true;
  }
  return r;
}

bool rtcw_seen_say_enemy(RtcwSeen& s) {
  if ((s.marks & kRtcwSeenEnemySaid) != 0) return false;
  s.marks |= kRtcwSeenEnemySaid;
  return true;
}

}  // namespace shooters_edge::server
