// A WAY FELT OUT WITH NOTHING MADE READY (kits/shooterbots/way.hpp): over the nav course's hulls
// (Quake's family) and a brush map of version 38 (Quake II's) built here.
//
// ge:summary Tests: the way search's legs, goals, zones, bars, memory and breath on both map
// ge:summary families
// ge:keywords test way way-finding search leap gap ladder stoop swim dive bar zone carry forget
// ge:keywords hidden sight tight-gap spread version-38
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/way.hpp"
#include "shooterbots/way_world.hpp"
#include "shooterbots_way_halls.hpp"
#include "shooters_edge/sim/nav_course.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace se = shooters_edge::sim;
using ge::tests::Hall;

namespace {

int count(const sb::Way& w, sb::WayGait g) {
  int n = 0;
  for (const sb::WayPace& s : w.steps) n += s.gait == g ? 1 : 0;
  return n;
}

struct Course {
  se::NavCourse map;
  sh::MoveWorld world;
  sb::WayWorld way;
  Course() {
    se::build_nav_course(map);
    sb::map_world(map.world.model(), world);
    way.world = &world;
    way.body = sb::way_walker(sh::MoveSettings{});
  }
};

const Course& course() {
  static const Course c;
  return c;
}

}  // namespace

TEST(the_course_is_gone_by_stairs_hops_leaps_and_falls) {
  const Course& c = course();
  sb::WayMemory memory(c.way.body);
  sb::WaySearch search(memory);
  const sb::WayLevel level = c.way.level();
  const sb::Way over = search.find(level, c.map.platform, sb::way_to_spot(c.map.east_ledge));
  CHECK(over.found);
  CHECK(count(over, sb::WayGait::leap) == 1);  // the pit, 96 across
  CHECK(over.steps.front().at == c.map.platform);
  const sb::Way crate = search.find(level, c.map.east_floor, sb::way_to_spot(c.map.crate_top));
  CHECK(crate.found);
  CHECK(count(crate, sb::WayGait::hop) + count(crate, sb::WayGait::leap) >= 1);
  const sb::Way out = search.find(level, c.map.pit_floor, sb::way_to_spot(c.map.east_floor));
  CHECK(out.found);
  CHECK(count(out, sb::WayGait::leap) == 0);  // up the pit's steps
  // The ledge past the slope too steep to stand on: no way, and the second time it is known at
  // once.
  const sb::WayGoal steep = sb::way_to_spot(c.map.steep_top);
  CHECK(!search.find(level, c.map.platform, steep).found);
  CHECK(search.way().opened > 500);
  CHECK(!search.find(level, c.map.east_floor, steep).found);
  CHECK(search.way().opened == 0);
}

TEST(the_same_past_gives_the_same_way_and_pieces_give_the_whole) {
  const Course& c = course();
  const sb::WayLevel level = c.way.level();
  const sb::WayGoal goal = sb::way_to_spot(c.map.east_ledge);
  sb::WayMemory a(c.way.body), b(c.way.body);
  sb::WaySearch one(a), two(b);
  const sb::Way whole = one.find(level, c.map.platform, goal);
  two.begin(level, c.map.platform, goal);
  int calls = 0;
  while (!two.work(level, 50)) calls++;
  CHECK(calls > 5);
  const sb::Way& pieces = two.way();
  CHECK(pieces.steps.size() == whole.steps.size() && pieces.seconds == whole.seconds);
  for (size_t i = 0; i < whole.steps.size() && i < pieces.steps.size(); i++)
    CHECK(whole.steps[i].at == pieces.steps[i].at);
  // Asked again, nothing is felt out anew.
  const size_t looks = a.looks();
  one.find(level, c.map.platform, goal);
  CHECK(a.looks() == looks);
}

TEST(a_ladder_is_climbed_and_gone_down) {
  Hall h;
  h.room(-256, -128, 0, 256, 128, 512);
  h.solid(64, -128, 0, 256, 128, 300);  // a cliff
  h.ladder(60, -24, 0, 64, 24, 300);    // on its face
  h.build();
  const sb::WayLevel level = h.way.level();
  sb::WaySearch search(h.memory);
  const sb::Way up = search.find(level, {-128, 0, 24}, sb::way_to_spot({160, 0, 324}));
  CHECK(up.found && count(up, sb::WayGait::climb) == 1);
  // One who can't take the fall goes down the rungs.
  const sb::Way down = search.find(level, {160, 0, 324}, sb::way_to_spot({-128, 0, 24}), 6);
  CHECK(down.found && count(down, sb::WayGait::descend) == 1);
  CHECK(count(down, sb::WayGait::fall) == 0 && down.harm == 0);
  // A thing half way up the rungs is touched as he climbs past.
  const sb::Way by = search.find(level, {-128, 0, 24}, sb::way_to_box({30, -8, 150}, {50, 8, 170}));
  CHECK(by.found && by.steps.back().gait == sb::WayGait::climb);
}

TEST(he_stoops_under_a_beam_and_slips_through_a_narrow_gap) {
  Hall h;
  h.room(-256, -128, 0, 256, 128, 256);
  h.solid(-64, -128, 40, -32, 128, 256);  // a beam 40 over the floor
  // A wall with a gap 34 wide whose middle, y = 21, is on no column's middle.
  h.solid(64, -128, 0, 96, 4, 256);
  h.solid(64, 38, 0, 96, 128, 256);
  h.build();
  sb::WaySearch search(h.memory);
  const sb::Way w = search.find(h.way.level(), {-160, -64, 24}, sb::way_to_spot({200, -64, 24}));
  CHECK(w.found);
  CHECK(count(w, sb::WayGait::stoop) >= 2);
  bool tight = false;
  for (const sb::WayPace& s : w.steps) tight = tight || (s.marks & sb::kWayTight) != 0;
  CHECK(tight);
}

TEST(water_is_swum_dived_and_climbed_out_of_and_lava_is_not_gone_into) {
  Hall h;
  h.room(-256, -128, 0, 512, 128, 256);
  h.solid(-256, -128, 0, -64, 128, 100);  // two banks 100 high and a wall between, open at its foot
  h.solid(320, -128, 0, 512, 128, 100);
  h.solid(112, -128, 48 + 32, 144, 128, 256);
  h.water(-64, -128, 0, 320, 128, 96);
  h.build();
  sb::WaySearch search(h.memory);
  const sb::Way w = search.find(h.way.level(), {-160, 0, 124}, sb::way_to_spot({420, 0, 124}));
  CHECK(w.found);
  bool under = false;
  for (const sb::WayPace& s : w.steps)
    under = under || ((s.marks & sb::kWayWet) != 0 && (s.marks & sb::kWayBreath) == 0);
  CHECK(under && count(w, sb::WayGait::swim) > 4);
  // With hardly any breath there is no way.
  sb::WayWalker short_of_air = h.way.body;
  short_of_air.air_s = 0.3f;
  sb::WayMemory other(short_of_air);
  sb::WaySearch gasping(other);
  CHECK(!gasping.find(h.way.level(), {-160, 0, 124}, sb::way_to_spot({420, 0, 124})).found);

  Hall lava;
  lava.room(-256, -128, 0, 512, 128, 256);
  lava.solid(-256, -128, 0, -64, 128, 100);
  lava.solid(320, -128, 0, 512, 128, 100);
  lava.lava(-64, -128, 0, 320, 128, 96);
  lava.build();
  sb::WaySearch burnt(lava.memory);
  CHECK(!burnt.find(lava.way.level(), {-160, 0, 124}, sb::way_to_spot({420, 0, 124})).found);
}

TEST(a_door_is_named_on_the_way_and_a_bar_is_what_shuts_it_off) {
  Hall h;
  h.room(-256, -128, 0, 512, 128, 256);
  for (const float x : {0.f, 256.f}) {  // two walls, a doorway in each
    h.solid(x, -128, 0, x + 16, -32, 256);
    h.solid(x, 32, 0, x + 16, 128, 256);
    h.solid(x, -32, 96, x + 16, 32, 256);
  }
  h.barred(256, -32, 0, 272, 32, 96);  // the second one shut
  h.build();
  sb::WayLevel level = h.way.level();
  const sb::WayZone zones[] = {
      {{0, -32, 0}, {16, 32, 96}, 0.5f, 7, sb::WayZoneKind::open},
      {{256, -32, 0}, {272, 32, 96}, 0, 9, sb::WayZoneKind::bar},
  };
  level.zones = zones;
  sb::WaySearch search(h.memory);
  const sb::Way near = search.find(level, {-128, 0, 24}, sb::way_to_spot({128, 0, 24}));
  CHECK(near.found);
  int door = 0;
  for (const sb::WayPace& s : near.steps) door += s.thing == 7 ? 1 : 0;
  CHECK(door >= 1);
  const sb::WayGoal far = sb::way_to_spot({400, 0, 24});
  CHECK(!search.find(level, {-128, 0, 24}, far).found);
  const sb::WayBars bars = sb::way_barred(level, h.way.body, {-128, 0, 24}, far);
  CHECK(bars.reached && bars.things == std::vector<int32_t>{9});
  // A killing field across the first room is no way; beside it there is one round.
  const sb::WayZone field[] = {
      {{-64, -128, 0}, {-48, 64, 96}, sb::kWayNever, 3, sb::WayZoneKind::risk}};
  sb::WayMemory fresh(h.way.body);
  sb::WaySearch round(fresh);
  level.zones = field;
  const sb::Way by = round.find(level, {-128, 0, 24}, sb::way_to_spot({-24, 0, 24}));
  CHECK(by.found);
  for (const sb::WayPace& s : by.steps)
    CHECK(s.at.x + 16 <= -64 || s.at.x - 16 >= -48 || s.at.y - 16 >= 64);
}

TEST(a_moved_thing_is_felt_anew_and_nothing_else) {
  Hall h;
  h.room(-256, -128, 0, 512, 128, 256);
  h.solid(0, -128, 0, 16, -32, 256);
  h.solid(0, 32, 0, 16, 128, 256);
  h.barred(0, -32, 0, 16, 32, 256);
  h.build();
  sb::WayLevel level = h.way.level();
  sb::WayThing block{1, {0, -32, 0}, {16, 32, 256}, 0};
  level.things = {&block, 1};
  sb::WaySearch search(h.memory);
  const sb::WayGoal goal = sb::way_to_spot({300, 0, 24});
  CHECK(!search.find(level, {-128, 0, 24}, goal).found);
  const size_t before = h.memory.looks();
  h.way.world = h.way.unbarred;  // it is gone
  level.things = {};
  CHECK(search.find(level, {-128, 0, 24}, goal).found);
  CHECK(h.memory.known() > 100);
  // Put back: shut again, and only what lies about it was felt out anew.
  h.way.world = &h.world;
  level.things = {&block, 1};
  CHECK(!search.find(level, {-128, 0, 24}, goal).found);
  CHECK(h.memory.looks() > before);
}

TEST(the_weak_take_the_long_way_round_a_hurting_fall) {
  Hall h;
  h.room(-256, -256, 0, 768, 256, 640);
  h.solid(-256, -256, 0, 0, 256, 280);  // a cliff 280 high, a stair of 16s along its far side
  for (int i = 0; i < 17; i++)
    h.solid(static_cast<float>(i * 32), 192, 0, static_cast<float>(i * 32 + 32), 256,
            static_cast<float>(272 - i * 16));
  h.build();
  sb::WaySearch search(h.memory);
  const sb::WayLevel level = h.way.level();
  const sb::WayGoal foot = sb::way_to_spot({48, -160, 24});
  CHECK(search.find(level, {-64, -160, 304}, foot, 100).harm > 0);
  const sb::Way weak = search.find(level, {-64, -160, 304}, foot, 8);
  CHECK(weak.found && weak.harm == 0);
}

TEST(cover_is_where_no_eye_sees_him_and_a_shot_where_he_sees_the_mark) {
  Hall h;
  h.room(-256, -256, 0, 256, 256, 256);
  h.solid(0, -96, 0, 16, 96, 256);
  h.build();
  sb::WaySearch search(h.memory);
  const sb::WayLevel level = h.way.level();
  const sh::Vec3f eye{-200, 0, 46};
  sb::WayGoal cover;
  cover.aim = sb::WayAim::hidden;
  cover.eyes = {&eye, 1};
  const sb::Way w = search.find(level, {-100, 120, 24}, cover);
  CHECK(w.found && w.steps.back().at.x > 16);
  // With room to spare past each shoulder: a little to either side he is hidden still.
  const sh::Vec3f there = w.steps.back().at + sh::Vec3f{0, 0, 22};
  for (const float off : {-30.f, 30.f}) {
    const sh::Vec3f beside{there.x, there.y + off, there.z};
    CHECK(!level.sweep(level.ctx, eye, beside, sb::WayPose::point, false).free());
  }
  cover.most_s = 0.05f;
  CHECK(!search.find(level, {-100, 120, 24}, cover).found);
  sb::WayGoal shot;
  shot.aim = sb::WayAim::sight;
  shot.mark = eye;
  shot.nearest = 120;
  const sb::Way s = search.find(level, {100, 0, 24}, shot);
  CHECK(s.found && s.steps.size() > 4);
}

TEST(with_a_longest_way_only_what_lies_within_it_is_looked_at) {
  Hall h;
  h.room(-1024, -1024, 0, 1024, 1024, 256);
  h.solid(560, -80, 0, 720, 80, 256);  // the goal is shut in
  h.build();
  const sb::WayLevel level = h.way.level();
  sb::WaySearch search(h.memory);
  const sh::Vec3f from{-128, 0, 24};
  // Beside the block: the quickest way there is found with hardly more time than it takes.
  const sb::WayGoal beside = sb::way_to_spot({520, 0, 24});
  const sb::Way free = search.find(level, from, beside);
  CHECK(free.found);
  sb::WayGoal timed = beside;
  timed.most_s = static_cast<float>(free.seconds) + 0.01f;
  const sb::Way just = search.find(level, from, timed);
  CHECK(just.found && just.seconds == free.seconds);
  timed.most_s = static_cast<float>(free.seconds) * 0.8f;
  const sb::Way late = search.find(level, from, timed);
  CHECK(!late.found && late.opened < 10);
  // In the block: 3 s take him over 9951 places of the floor, but few are on a way so short.
  sb::WayGoal shut = sb::way_to_spot({640, 0, 24});
  shut.most_s = 3;
  const sb::Way none = search.find(level, from, shut);
  CHECK(!none.found);
  CHECK_MSG(none.opened < 2500, std::to_string(none.opened) + " opened");
}

TEST(a_carry_takes_him_where_no_leg_leads) {
  Hall h;
  h.room(-256, -128, 0, 0, 128, 256);
  h.room(256, -128, 0, 512, 128, 256);
  h.build();
  sb::WayLevel level = h.way.level();
  const sb::WayCarry pad{{-64, -16, 0}, {-32, 16, 64}, {400, 0, 30}, 0.1f, 5};
  level.carries = {&pad, 1};
  sb::WaySearch search(h.memory);
  const sb::Way w = search.find(level, {-200, 0, 24}, sb::way_to_spot({300, 0, 24}));
  CHECK(w.found && count(w, sb::WayGait::ride) == 1);
}
