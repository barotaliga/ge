// Return to Castle Wolfenstein's sight pass: the budget, the round and where it stops, the
// player-first checks, sightings with their script events, going alert, and sharing a friend's
// record behind a wall.
//
// ge:summary Tests of Return to Castle Wolfenstein's sight pass
// ge:keywords rtcw cast sight-pass round-robin share-sight test
// ge:skill shooter
#include <array>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_watch.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using ge::shooter::Vec3f;
using Kind = sv::RtcwWatchCallKind;

constexpr int32_t kNazi = static_cast<int32_t>(gc::RtcwCastTeam::kNazi);
constexpr int32_t kAllies = static_cast<int32_t>(gc::RtcwCastTeam::kAllies);

// An open level, or one with a wall at x = `wall` that no line crossing it gets past.
struct Level {
  float wall = 1e9f;
};

sv::RtcwSightWorld world_of(const Level& level) {
  sv::RtcwSightWorld w;
  w.ctx = &level;
  w.trace = [](const void* ctx, Vec3f a, Vec3f b, int32_t, int32_t) {
    const float wall = static_cast<const Level*>(ctx)->wall;
    sv::RtcwTrace t;
    t.end = b;
    if ((a.x - wall) * (b.x - wall) < 0) {
      t.fraction = 0.5f;
      t.contents = gc::kRtcwSolid;
      t.entity = gc::kRtcwEntityWorld;
    }
    return t;
  };
  w.contents = [](const void*, Vec3f, int32_t) { return 0; };
  w.joined = [](const void*, Vec3f, Vec3f) { return true; };
  return w;
}

struct Slots {
  std::array<sv::RtcwWatchBody, sv::kRtcwWatchSlots> bodies{};
  std::array<sv::RtcwWatchMind, sv::kRtcwWatchSlots> minds{};
  std::vector<sv::RtcwWatchCall> calls;
  sv::RtcwWatchCursor cursor;
  ge::core::Rng rng = ge::core::make_rng(7);

  // Slot `n` stands at `origin` looking along `yaw`; slot 0 is the player.
  void stand(int32_t n, Vec3f origin, float yaw, int32_t team) {
    sv::RtcwWatchBody& b = bodies[static_cast<size_t>(n)];
    b.in_use = true;
    b.thinks = n != 0;
    b.named = true;
    b.health = 100;
    b.team = team;
    b.body.number = n;
    b.body.origin = origin;
    b.body.mins = {-18, -18, -24};
    b.body.maxs = {18, 18, 48};
    b.body.view_height = 40;
    b.eye = origin + Vec3f{0, 0, 40};
    b.view = {0, yaw, 0};
    if (b.thinks) {
      b.fov = 180;
      b.alertness = 2000;
      b.inner_radius = 512;
    }
  }

  void frame(const Level& level, int32_t time, int32_t elapsed) {
    sv::RtcwWatchHost host;
    host.ctx = &calls;
    host.call = [](void* ctx, const sv::RtcwWatchCall& c) {
      static_cast<std::vector<sv::RtcwWatchCall>*>(ctx)->push_back(c);
    };
    sv::RtcwWatchFrame f;
    f.time = time;
    f.elapsed_ms = elapsed;
    sv::rtcw_watch_frame(world_of(level), bodies, minds, cursor, rng, f, host);
  }

  sv::RtcwSeen& seen(int32_t viewer, int32_t other) {
    return minds[static_cast<size_t>(viewer)].seen[static_cast<size_t>(other)];
  }

  bool called(Kind kind, int32_t slot, int32_t about) const {
    for (const sv::RtcwWatchCall& c : calls) {
      if (c.kind == kind && c.slot == slot && c.about == about) return true;
    }
    return false;
  }
};

}  // namespace

TEST(rtcw_cast_watch_budget_is_five_for_any_frame_that_covers_time) {
  struct Case {
    int32_t elapsed, budget;
  };
  const Case cases[] = {{0, 0}, {-5, 0}, {10, 5}, {50, 5}, {100, 5}, {1000, 5}};
  for (const Case& c : cases) CHECK(sv::rtcw_watch_budget(c.elapsed) == c.budget);
}

TEST(rtcw_cast_watch_foes_face_to_face_see_each_other_and_the_round_wraps) {
  Slots s;
  s.stand(0, {200, 0, 0}, 180, kAllies);
  s.stand(1, {0, 0, 0}, 0, kNazi);
  s.frame(Level{}, 1000, 50);
  CHECK(s.seen(1, 0).seen_at == 1000);
  CHECK(s.seen(1, 0).direct_at == 1000);
  CHECK((s.seen(1, 0).marks & sv::kRtcwSeenEnemy) != 0);  // inside the inner radius
  CHECK(s.seen(0, 1).seen_at == 1000);
  CHECK(s.calls.empty());  // a foe's first sighting calls nothing
  CHECK(s.cursor.next == 0);
  // No time covered: no pass.
  s.frame(Level{}, 1300, 0);
  CHECK(s.seen(1, 0).checked_at == 1000);
}

TEST(rtcw_cast_watch_round_stops_one_check_past_the_budget) {
  Slots s;
  s.stand(0, {-400, 0, 0}, 0, kAllies);
  for (int32_t n = 1; n <= 8; ++n) s.stand(n, {static_cast<float>(n) * 40, 0, 0}, 0, kNazi);
  s.frame(Level{}, 1000, 50);
  // The player's row goes first: six checks, the sixth of slot 6.
  int32_t checked = 0;
  for (int32_t v = 0; v < sv::kRtcwWatchSlots; ++v) {
    for (int32_t t = 0; t < sv::kRtcwWatchSlots; ++t) checked += s.seen(v, t).checked_at == 1000;
  }
  CHECK(checked == 6);
  CHECK(s.seen(0, 6).checked_at == 1000);
  CHECK(s.seen(0, 7).checked_at == 0);
  CHECK(s.cursor.next == 7);
}

TEST(rtcw_cast_watch_a_missed_player_is_checked_again_outside_the_round) {
  Slots s;
  s.stand(0, {200, 0, 0}, 180, kAllies);
  s.stand(1, {0, 0, 0}, 0, kNazi);
  const Level walled{100};
  s.frame(walled, 1000, 50);
  CHECK(s.seen(1, 0).checked_at == 1000);
  CHECK(s.seen(1, 0).seen_at == 0);
  // 100 ms on: the round's 200 ms gap holds the pair, the player-first check does not.
  s.frame(walled, 1100, 100);
  CHECK(s.seen(1, 0).checked_at == 1100);
  CHECK(s.seen(0, 1).checked_at == 1000);
  // The wall gone, the player is seen.
  s.frame(Level{}, 1200, 100);
  CHECK(s.seen(1, 0).seen_at == 1200);
}

TEST(rtcw_cast_watch_friends_call_sight_and_an_alert_friend_alarms) {
  Slots s;
  s.stand(0, {-900, 0, 0}, 180, kAllies);  // looking away
  s.stand(1, {0, 0, 0}, 0, kNazi);
  s.stand(2, {100, 0, 0}, 180, kNazi);
  s.minds[2].state = gc::RtcwCastState::kAlert;
  s.frame(Level{}, 1000, 50);
  CHECK(s.called(Kind::kSight, 1, 2));
  CHECK(s.called(Kind::kSight, 2, 1));
  CHECK(s.called(Kind::kGoAlert, 1, 2));
  CHECK(!s.called(Kind::kGoAlert, 2, 1));  // already alert
}

TEST(rtcw_cast_watch_a_near_friend_shares_a_foe_seen_behind_a_wall) {
  Slots s;
  s.stand(0, {400, 0, 0}, 180, kAllies);
  s.stand(1, {0, 0, 0}, 0, kNazi);
  s.stand(2, {100, 0, 0}, 0, kNazi);
  sv::RtcwSeen& theirs = s.seen(2, 0);  // slot 2 saw the player 100 ms ago, as an enemy
  theirs.seen_at = theirs.checked_at = theirs.direct_at = theirs.direct_checked_at = 900;
  theirs.seen_pos = theirs.direct_pos = {400, 0, 0};
  theirs.health_seen = 99;
  theirs.marks = sv::kRtcwSeenEnemy;
  s.frame(Level{250}, 1000, 50);
  CHECK(s.seen(1, 0).seen_at == 900);  // the friend's record
  CHECK((s.seen(1, 0).marks & sv::kRtcwSeenEnemy) != 0);
  CHECK(s.seen(1, 0).checked_at == 900);  // copied whole, over our own miss
  CHECK(s.called(Kind::kEnemySight, 1, 0));
  CHECK(s.called(Kind::kTellFriend, 2, 0));
  CHECK((s.seen(1, 0).marks & sv::kRtcwSeenEnemySaid) != 0);
}
