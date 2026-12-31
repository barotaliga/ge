// A single player character's cover (rtcw_cast_cover.hpp): how far its place is, what makes a run
// to it a bad one, and the hunt from mark to mark of an enemy's trail.
//
// ge:summary Test: Return to Castle Wolfenstein's character cover and the hunt along a trail
// ge:keywords test rtcw cast cover hunt trail ambush
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_cast_cover.hpp"
#include "check.hpp"

namespace sv = shooters_edge::server;
using Step = sv::RtcwHuntStep;
using ge::shooter::Vec3f;

TEST(a_place_counts_its_height_a_fifth) {
  sv::RtcwCover c;
  c.place = {30, 0, 200};
  CHECK(sv::rtcw_cast_cover_left(c, {}) == 0);
  c.has_place = true;
  CHECK(sv::rtcw_cast_cover_left(c, {}) == 50);
}

TEST(a_run_nearer_a_near_enemy_is_a_bad_one) {
  CHECK(sv::rtcw_cast_closes_in({}, {10, 0, 0}, {100, 0, 0}));
  CHECK(!sv::rtcw_cast_closes_in({}, {-10, 0, 0}, {100, 0, 0}));
  CHECK(!sv::rtcw_cast_closes_in({}, {10, 0, 0}, {200, 0, 0}));
  CHECK(sv::rtcw_cast_runs_into({}, {100, 0, 0}, {200, 0, 0}));
  CHECK(!sv::rtcw_cast_runs_into({}, {0, 100, 0}, {200, 0, 0}));
  CHECK(!sv::rtcw_cast_runs_into({}, {10, 0, 300}, {200, 0, 0}));
  CHECK(!sv::rtcw_cast_runs_into({}, {100, 0, 0}, {300, 0, 0}));
}

TEST(a_hunt_goes_from_mark_to_mark_then_waits) {
  sv::RtcwCover c;
  sv::RtcwSeen enemy;
  enemy.seen_pos = {50, 0, 0};
  sv::rtcw_cast_hunt_start(c);
  Vec3f to;
  // no mark laid yet: by the last place seen
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {40, 0, 0}, 1000, to) == Step::kGo && to.x == 50);
  enemy.trail = {{{100, 0, 0}, {200, 0, 0}, {}}};
  enemy.trail_count = 2;
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {50, 0, 0}, 1000, to) == Step::kGo && to.x == 100);
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {90, 0, 0}, 1050, to) == Step::kGo && to.x == 200);
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {190, 0, 0}, 1100, to) == Step::kStay);
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {190, 0, 0}, 5100, to) == Step::kStay);
  CHECK(sv::rtcw_cast_hunt_step(c, enemy, {190, 0, 0}, 5101, to) == Step::kAmbush && to.x == 200);
}

TEST(a_hunter_looks_round) {
  sv::RtcwCover c;
  c.turn_at = 1000;
  ge::core::Rng rng = ge::core::make_rng(7);
  CHECK(sv::rtcw_cast_hunt_turn(c, 10, 1000, rng) == 10);
  float yaw = 10;
  for (int32_t now = 3000; now < 60000; now += 2000) {
    const float next = sv::rtcw_cast_hunt_turn(c, yaw, now, rng);
    float off = next - yaw;
    if (off < 0) off = -off;
    if (off > 180) off = 360 - off;
    CHECK_MSG(off >= 44.9F && off <= 90.1F, std::to_string(off));
    CHECK(next >= 0 && next < 360);
    CHECK(c.turn_at >= now + 700 && c.turn_at < now + 1700);
    yaw = next;
  }
}
