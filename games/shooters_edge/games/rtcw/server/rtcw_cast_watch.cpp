// Return to Castle Wolfenstein's sight pass (rtcw_cast_watch.hpp).
//
// ge:summary Return to Castle Wolfenstein's sight pass: pairs due, checks, sightings and sharing
// ge:keywords rtcw sight-pass round-robin share-sight
// ge:skill shooter
// ge:test tests/rtcw_cast_watch_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_watch.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
using State = gc::RtcwCastState;

constexpr int32_t kChecksPerSecond = 50;
constexpr int32_t kCoveredMostMs = 100;
constexpr int32_t kChecksLeast = 5;
constexpr int32_t kPairs = kRtcwWatchSlots * kRtcwWatchSlots;
constexpr int32_t kRecheckMs = 200;  // the round's least gap between two checks of one pair

// How long a friend seen unhurt at the last check goes unchecked: a base and a random spread.
struct Gap {
  int32_t base, spread;
};
constexpr Gap kPlayerGap = {40, 40};
constexpr Gap kCalmFriendGap = {2000, 1000};
constexpr Gap kFightingFriendGap = {500, 500};

bool shares_side(int32_t team) {
  return team == static_cast<int32_t>(gc::RtcwCastTeam::kAllies) ||
         team == static_cast<int32_t>(gc::RtcwCastTeam::kNazi);
}

class Pass {
 public:
  Pass(const RtcwSightWorld& world, std::span<const RtcwWatchBody> bodies,
       std::span<RtcwWatchMind> minds, ge::core::Rng& rng, const RtcwWatchFrame& frame,
       const RtcwWatchHost& host)
      : world_(world), bodies_(bodies), minds_(minds), rng_(rng), f_(frame), host_(host) {}

  // The player-first checks: every awake character at the living player.
  void player_first() {
    const RtcwWatchBody& player = bodies_[0];
    if (!player.in_use || player.thinks || player.health <= 0) return;
    for (int32_t v = 1; v < kRtcwWatchSlots; ++v) {
      if (!awake(v) || !body(v).thinks) continue;
      const RtcwSeen& seen = mind(v).seen[0];
      if (seen.checked_at == seen.direct_at) continue;  // saw them at the last check
      if (seen.checked_at >= f_.time - drawn(kPlayerGap)) continue;
      look(v, 0);
    }
  }

  // A sighting out of the pass.
  void sees(int32_t v, int32_t t) { sighted(v, t); }

  // The round from `cursor`, which is left where the next frame goes on.
  void round(RtcwWatchCursor& cursor, int32_t budget) {
    int32_t made = 0;
    for (int32_t pair = cursor.next; pair < kPairs; ++pair) {
      const int32_t v = pair / kRtcwWatchSlots, t = pair % kRtcwWatchSlots;
      if (!due(v, t)) continue;
      look(v, t);
      if (++made > budget) {
        cursor.next = pair + 1 < kPairs ? pair + 1 : 0;
        return;
      }
    }
    cursor.next = 0;
  }

 private:
  const RtcwWatchBody& body(int32_t slot) const { return bodies_[static_cast<size_t>(slot)]; }
  RtcwWatchMind& mind(int32_t slot) { return minds_[static_cast<size_t>(slot)]; }

  int32_t drawn(Gap g) { return g.base + ge::core::int_in(rng_, 0, g.spread - 1); }

  bool awake(int32_t v) const {
    const RtcwWatchBody& b = body(v);
    return b.in_use && !b.inactive && b.health > 0 && b.blind_until < f_.time;
  }

  // Viewer `v`'s side and `t`'s are one (a neutral is a friend until held as an enemy).
  bool friends(int32_t v, int32_t t) {
    const int32_t a = body(v).team, b = body(t).team;
    if (a == b) return true;
    const int32_t neutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
    if (a != neutral && b != neutral) return false;
    return (mind(v).seen[static_cast<size_t>(t)].marks & kRtcwSeenEnemy) == 0;
  }

  bool due(int32_t v, int32_t t) {
    if (v == t || !awake(v)) return false;
    const RtcwWatchBody& other = body(t);
    if (!other.in_use || other.inactive) return false;
    const RtcwSeen& seen = mind(v).seen[static_cast<size_t>(t)];
    if (seen.checked_at > f_.time - kRecheckMs) return false;
    if (other.health <= 0 && seen.health_seen < 0) return false;  // already seen dead
    if (seen.checked_at > f_.time) return false;                  // a load settling
    const bool unchanged_friend =
        friends(v, t) && seen.checked_at == seen.seen_at && other.health == seen.health_seen + 1;
    if (!unchanged_friend) return true;
    const Gap gap = mind(t).state < State::kCombat ? kCalmFriendGap : kFightingFriendGap;
    return seen.checked_at <= f_.time - drawn(gap);
  }

  void look(int32_t v, int32_t t) {
    const RtcwWatchBody& viewer = body(v);
    const RtcwWatchBody& other = body(t);
    RtcwSeen& seen = mind(v).seen[static_cast<size_t>(t)];
    RtcwSightLook l;
    l.mood.fov = viewer.fov;
    l.mood.state = mind(v).state;
    l.mood.zooming = viewer.zooming;
    l.mood.fought = viewer.fought;
    l.mood.saw_last = seen.seen_at == seen.checked_at;
    l.eye = viewer.eye;
    l.view = viewer.view;
    l.target_is_player = !other.thinks;
    l.target_ever_seen = seen.seen_at != 0;
    l.since_load_ms = f_.since_load_ms;
    // A character sees no farther than its alertness, which a character without one makes none.
    l.alertness = viewer.thinks ? viewer.alertness : 0;
    const bool blind = viewer.thinks && viewer.alertness <= 0;
    if (!blind && rtcw_sight_check(world_, l, viewer.body, other.body)) {
      sighted(v, t);
    } else {
      rtcw_seen_missed(seen, other.body.origin, f_.time, true);
    }
  }

  void call(RtcwWatchCallKind kind, int32_t slot, int32_t about) {
    host_.call(host_.ctx, RtcwWatchCall{kind, slot, about});
  }

  void say_enemy(int32_t v, int32_t about) {
    if (rtcw_seen_say_enemy(mind(v).seen[static_cast<size_t>(about)])) {
      call(RtcwWatchCallKind::kEnemySight, v, about);
    }
  }

  void sighted(int32_t v, int32_t t) {
    const RtcwWatchBody& viewer = body(v);
    const RtcwWatchBody& other = body(t);
    if (other.body.not_target || viewer.blind_until >= f_.time) return;
    RtcwSeen& seen = mind(v).seen[static_cast<size_t>(t)];
    RtcwSightOf of;
    of.last_seen = seen.seen_at;
    of.died_at = other.died_at;
    of.named = other.named;
    of.dead = other.health <= 0;
    of.friend_side = friends(v, t);
    switch (rtcw_sight_event(of, mind(v).corpse_said)) {
      case RtcwSightEvent::kSight:
        call(RtcwWatchCallKind::kSight, v, t);
        break;
      case RtcwSightEvent::kEnemyCorpse:
        call(RtcwWatchCallKind::kEnemySightCorpse, v, t);
        break;
      case RtcwSightEvent::kFriendCorpse:
        call(RtcwWatchCallKind::kFriendSightCorpse, v, t);
        break;
      case RtcwSightEvent::kNone:
        break;
    }
    rtcw_seen_now(seen, other.body.origin, other.velocity, other.health, f_.time, true);
    if (!friends(v, t)) {
      const float apart = sh::length(seen.seen_pos - viewer.body.origin);
      if (rtcw_seen_takes_enemy(seen, apart, viewer.inner_radius, viewer.zooming, mind(v).state)) {
        seen.marks |= kRtcwSeenEnemy;
      }
    }
    if (friends(v, t) && shares_side(viewer.team)) {
      RtcwFriendSeen f;
      f.dead = other.health <= 0;
      f.thinks = other.thinks;
      f.fighting_an_enemy = other.has_enemy;
      f.state = mind(t).state;
      if (rtcw_seen_friend(seen, f, mind(v).state) == RtcwFriendCall::kGoAlert) {
        call(RtcwWatchCallKind::kGoAlert, v, t);
      }
    }
    const int32_t neutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
    if (other.health > 0 && viewer.team == other.team && viewer.team != neutral) share(v, t);
  }

  // Viewer `v` beside living friend `t`: what `t` knows of every other slot.
  void share(int32_t v, int32_t t) {
    const bool near = sh::length(body(v).body.origin - body(t).body.origin) < kRtcwShareRange;
    for (int32_t o = 0; o < kRtcwWatchSlots; ++o) {
      if (o == v || o == t || !body(o).in_use) continue;
      RtcwSeen& mine = mind(v).seen[static_cast<size_t>(o)];
      const RtcwSeen& theirs = mind(t).seen[static_cast<size_t>(o)];
      if (near) {
        const RtcwShareResult r = rtcw_seen_share(mine, theirs, f_.time);
        if (r.told) call(RtcwWatchCallKind::kTellFriend, t, o);
        if (r.became_enemy) say_enemy(v, o);
      } else if (mine.seen_at == 0 || theirs.seen_at == 0) {
        continue;
      }
      const bool they_hold = (theirs.marks & kRtcwSeenEnemy) != 0;
      const bool we_hold = (mine.marks & kRtcwSeenEnemy) != 0;
      if (mind(v).state == State::kCombat && they_hold && !we_hold) {
        say_enemy(v, o);
        mine.marks |= kRtcwSeenEnemy;
      }
    }
  }

  const RtcwSightWorld& world_;
  std::span<const RtcwWatchBody> bodies_;
  std::span<RtcwWatchMind> minds_;
  ge::core::Rng& rng_;
  const RtcwWatchFrame& f_;
  const RtcwWatchHost& host_;
};

}  // namespace

int32_t rtcw_watch_budget(int32_t elapsed_ms) {
  if (elapsed_ms <= 0) return 0;
  const int32_t covered = elapsed_ms < kCoveredMostMs ? elapsed_ms : kCoveredMostMs;
  const auto made = static_cast<int32_t>(static_cast<float>(kChecksPerSecond) *
                                         (static_cast<float>(covered) / 1000.0f));
  return made < kChecksLeast ? kChecksLeast : made;
}

void rtcw_watch_frame(const RtcwSightWorld& world, std::span<const RtcwWatchBody> bodies,
                      std::span<RtcwWatchMind> minds, RtcwWatchCursor& cursor, ge::core::Rng& rng,
                      const RtcwWatchFrame& frame, const RtcwWatchHost& host) {
  const int32_t budget = rtcw_watch_budget(frame.elapsed_ms);
  if (budget == 0 || frame.loading) return;
  Pass pass(world, bodies, minds, rng, frame, host);
  pass.player_first();
  pass.round(cursor, budget);
}

void rtcw_watch_sees(std::span<const RtcwWatchBody> bodies, std::span<RtcwWatchMind> minds,
                     int32_t viewer, int32_t seen, ge::core::Rng& rng, const RtcwWatchFrame& frame,
                     const RtcwWatchHost& host) {
  const RtcwSightWorld none;
  Pass(none, bodies, minds, rng, frame, host).sees(viewer, seen);
}

}  // namespace shooters_edge::server
