// Return to Castle Wolfenstein's character sightings: the record, the trail, the sight events,
// taking enemies, a friend's calls and sharing.
//
// ge:summary Tests of Return to Castle Wolfenstein's character sightings
// ge:keywords rtcw cast sighting share-sight test
// ge:skill shooter
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_seen.hpp"

namespace {

namespace sv = shooters_edge::server;
using S = ge::classic::RtcwCastState;

}  // namespace

TEST(rtcw_cast_seen_record_and_trail) {
  sv::RtcwSeen s;
  sv::rtcw_seen_now(s, {10, 0, 0}, {1, 0, 0}, 50, 1000, false);
  CHECK(s.seen_at == 1000 && s.direct_at == 0 && s.health_seen == 49);
  CHECK((s.marks & sv::kRtcwSeenUnhandled) != 0);
  // Misses after the sighting: a trail mark each whole second past it, three at most.
  struct Miss {
    int32_t time;
    int trail_after;
  };
  const Miss misses[] = {{1500, 0}, {2001, 1}, {2500, 1}, {3001, 2}, {4001, 3}, {9000, 3}};
  for (const Miss& m : misses) {
    sv::rtcw_seen_missed(s, {20, 0, 0}, m.time, true);
    CHECK(s.trail_count == m.trail_after);
    CHECK(s.missed_at == m.time && s.direct_missed_at == m.time);
  }
  sv::rtcw_seen_now(s, {30, 0, 0}, {}, 10, 9500, true);
  CHECK(s.trail_count == 0 && s.direct_at == 9500 && s.direct_pos.x == 30);
}

TEST(rtcw_cast_seen_script_events) {
  struct Case {
    sv::RtcwSightOf of;
    bool said_before;
    sv::RtcwSightEvent event;
  };
  using E = sv::RtcwSightEvent;
  const Case cases[] = {
      {{0, 0, true, false, true}, false, E::kSight},   // a friend, first time
      {{0, 0, true, false, false}, false, E::kNone},   // a foe: enemysight comes later
      {{500, 0, true, false, true}, false, E::kNone},  // seen before
      {{0, 0, false, false, true}, false, E::kNone},   // no name
      {{500, 800, true, true, false}, false, E::kEnemyCorpse},
      {{900, 800, true, true, false}, false, E::kNone},  // already dead when last seen
      {{500, 800, true, true, true}, false, E::kFriendCorpse},
      {{500, 800, true, true, true}, true, E::kNone},  // once a level
  };
  for (const Case& c : cases) {
    bool said = c.said_before;
    CHECK(sv::rtcw_sight_event(c.of, said) == c.event);
    if (c.event == E::kFriendCorpse) CHECK(said);
  }
}

TEST(rtcw_cast_seen_enemies_and_friends) {
  sv::RtcwSeen s;
  CHECK(sv::rtcw_seen_takes_enemy(s, 100, 512, false, S::kRelaxed));
  CHECK(!sv::rtcw_seen_takes_enemy(s, 1000, 512, false, S::kRelaxed));
  CHECK(sv::rtcw_seen_takes_enemy(s, 1000, 512, true, S::kRelaxed));  // zoomed: ten times
  CHECK(sv::rtcw_seen_takes_enemy(s, 9000, 512, false, S::kAlert));
  s.marks |= sv::kRtcwSeenEnemy;
  CHECK(!sv::rtcw_seen_takes_enemy(s, 0, 512, false, S::kCombat));  // already one

  struct Call {
    sv::RtcwFriendSeen f;
    S mine;
    uint8_t marks_before;
    sv::RtcwFriendCall call;
  };
  using C = sv::RtcwFriendCall;
  const Call calls[] = {
      {{true, true, false, S::kRelaxed}, S::kRelaxed, 0, C::kInspect},  // dead
      {{true, true, false, S::kRelaxed}, S::kRelaxed, sv::kRtcwSeenInspected, C::kNone},
      {{false, true, true, S::kCombat}, S::kRelaxed, 0, C::kInspect},  // fighting
      {{false, true, true, S::kCombat}, S::kCombat, 0, C::kNone},      // so are we
      {{false, true, false, S::kAlert}, S::kRelaxed, 0, C::kGoAlert},
      {{false, false, false, S::kAlert}, S::kRelaxed, 0, C::kNone},  // the player
  };
  for (const Call& c : calls) {
    sv::RtcwSeen f;
    f.marks = c.marks_before;
    CHECK(sv::rtcw_seen_friend(f, c.f, c.mine) == c.call);
    if (c.call == C::kInspect) CHECK((f.marks & sv::kRtcwSeenInspect) != 0);
  }
}

TEST(rtcw_cast_seen_sharing_with_a_friend) {
  struct Case {
    int32_t mine_seen, mine_direct, theirs_seen, theirs_direct;
    bool they_hold, we_hold;
    bool shared, became_enemy, told;
    int32_t seen_after;
  };
  const Case cases[] = {
      {1000, 1000, 2000, 2000, false, false, true, false, false, 2000},   // fresher
      {3000, 3000, 2000, 2000, false, false, false, false, false, 3000},  // ours is fresher
      {9000, 0, 8000, 8000, true, false, true, true, true, 9000},  // a fresh enemy; told of it
      {9000, 9000, 1000, 1000, true, false, false, false, false, 9000},  // the enemy is stale
      {1000, 0, 2000, 2000, true, true, true, false, true, 2000},        // already ours, still told
  };
  for (const Case& c : cases) {
    sv::RtcwSeen mine, theirs;
    mine.seen_at = c.mine_seen;
    mine.direct_at = c.mine_direct;
    mine.marks = c.we_hold ? sv::kRtcwSeenEnemy : 0;
    theirs.seen_at = c.theirs_seen;
    theirs.direct_at = c.theirs_direct;
    theirs.marks =
        static_cast<uint8_t>((c.they_hold ? sv::kRtcwSeenEnemy : 0) | sv::kRtcwSeenInspected);
    const sv::RtcwShareResult r = sv::rtcw_seen_share(mine, theirs, 10000);
    CHECK(r.shared == c.shared && r.became_enemy == c.became_enemy && r.told == c.told);
    CHECK(mine.seen_at == c.seen_after);
    CHECK((mine.marks & sv::kRtcwSeenInspected) == 0);  // their marks are not ours
  }
  sv::RtcwSeen s;
  CHECK(sv::rtcw_seen_say_enemy(s));
  CHECK(!sv::rtcw_seen_say_enemy(s));
}
