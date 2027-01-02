// A body's move over a map (kits/gen1/fit.hpp, step.hpp, order.hpp) on the two rooms of write.hpp:
// walls, steps, drops, other bodies, what the game is told and when, the slide, falling, missiles
// and charges, rooms that move, and the order of turns.
//
// ge:summary Tests a body's move: walls, steps, drops, touch, slide, fall, missile, charge, rooms
// ge:keywords test gen1 move walk wall step drop slide gravity missile charge float hook order
// ge:skill gen1 testing
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen1/fit.hpp"
#include "gen1/order.hpp"
#include "gen1/step.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
using g1::Body;
using g1::Fixed;
using g1::from_units;
using g1::Level;

namespace {

constexpr int kWest = 0, kEast = 1;  // rooms: floors at 0 and 16, joined at x 256 by line 6

// The two rooms, with what the game is told written down a word at a time.
struct Scene {
  Level level;
  std::string told;

  Scene() {
    g1::Map map;
    std::string error;
    CHECK_MSG(
        g1::read_map(g1::map_lumps(g1::write_map(g1::sample_map())), "TEST", "SKY", &map, &error),
        error);
    level = g1::make_level(std::move(map));
    g1::LevelHooks& on = level.hooks;
    on.game = this;
    on.take = [](void* g, Level&, Body& item, Body&) { tell(g, "take", item.kind); };
    on.charged = [](void* g, Level&, Body&, Body& into) { tell(g, "charged", into.kind); };
    on.charge_ended = [](void* g, Level&, Body&) { tell(g, "ended", 0); };
    on.struck = [](void* g, Level&, Body&, Body& into) { tell(g, "struck", into.kind); };
    on.burst = [](void* g, Level&, Body&) { tell(g, "burst", 0); };
    on.crossed = [](void* g, Level&, int line, bool from_back, Body&) {
      tell(g, from_back ? "from_back" : "from_front", line);
    };
    on.stepped_up = [](void* g, Level&, Body&, Fixed rise) { tell(g, "up", units(rise)); };
    on.landed = [](void* g, Level&, Body&, Fixed speed) { tell(g, "landed", units(speed)); };
  }
  Scene(const Scene&) = delete;  // the hooks point here

  static int units(Fixed a) { return ge::core::floor_of(a); }
  static void tell(void* game, const char* what, int number) {
    std::string& told = static_cast<Scene*>(game)->told;
    told += (told.empty() ? "" : " ") + std::string(what) + ":" + std::to_string(number);
  }
  std::string heard() { return std::exchange(told, {}); }

  // A body on the floor at (x, y), 32 wide and 56 high unless the caller says.
  Body& put(int x, int y, uint32_t flags, int kind = 0, int radius = 16) {
    Body body;
    body.x = from_units(x);
    body.y = from_units(y);
    body.radius = from_units(radius);
    body.height = from_units(56);
    body.flags = flags;
    body.kind = kind;
    Body& added = g1::add_body(level, body);
    added.z = added.floor;
    return added;
  }
  bool move(Body& body, int x, int y) {
    return g1::move_to(level, body, from_units(x), from_units(y));
  }
  Fixed& floor(int room) { return level.map.form.rooms[size_t(room)].floor.height; }
};

bool at(const Body& b, int x, int y) { return b.x == from_units(x) && b.y == from_units(y); }

}  // namespace

TEST(a_wall_stops_a_body_past_touching) {
  Scene s;
  Body& b = s.put(64, 64, g1::kSolid);
  CHECK(s.move(b, 16, 64) && at(b, 16, 64));
  CHECK(!g1::move_to(s.level, b, from_units(16) - Fixed{1}, b.y) && at(b, 16, 64));
  b.flags |= g1::kGhost;
  CHECK(s.move(b, 4, 64));
}

TEST(a_step_of_24_is_taken_and_a_deeper_drop_only_by_who_may) {
  Scene s;
  Body& b = s.put(200, 64, g1::kSolid);
  s.floor(kEast) = from_units(24);
  CHECK(s.move(b, 250, 64) && b.floor == from_units(24) && b.z.raw == 0);
  CHECK(s.move(b, 200, 64));
  s.floor(kEast) = from_units(25);
  CHECK(!s.move(b, 250, 64) && s.level.tried.height_fits);
  b.z = from_units(25);        // off its floor: high enough
  CHECK(!s.move(b, 250, 64));  // but over a drop of 25
  b.flags |= g1::kFallsOff;
  CHECK(s.move(b, 250, 64) && s.move(b, 300, 64) && s.move(b, 250, 64));
}

TEST(a_gap_too_low_stops_a_body) {
  Scene s;
  Body& b = s.put(200, 64, g1::kSolid);
  b.height = from_units(96);
  CHECK(!s.move(b, 250, 64) || b.ceiling - b.floor >= b.height);  // 16 to 112: exactly enough
  CHECK(s.move(b, 200, 64));
  b.height = from_units(97);
  CHECK(!s.move(b, 250, 64) && !s.level.tried.height_fits);
}

TEST(bodies_are_squares_as_tall_as_the_world) {
  Scene s;
  s.put(100, 100, g1::kSolid, 1);
  Body& b = s.put(200, 100, g1::kSolid);
  CHECK(s.move(b, 132, 131) && s.move(b, 132, 100));  // sides touching
  CHECK(!s.move(b, 131, 131));                        // a corner's overlap is enough
  b.z = from_units(70);
  CHECK(!s.move(b, 131, 131));
}

TEST(what_may_be_taken_is_taken_even_by_who_is_refused) {
  Scene s;
  s.put(100, 100, g1::kTakeable, 7);
  Body& b = s.put(200, 100, g1::kSolid);
  CHECK(s.move(b, 110, 100) && s.heard().empty());  // it takes nothing
  CHECK(s.move(b, 200, 100));
  b.flags |= g1::kTakes;
  CHECK(s.move(b, 110, 100) && s.heard() == "take:7");
  CHECK(s.move(b, 200, 100));
  s.put(70, 100, g1::kSolid, 8);  // arrives later, so it is met first and hides the item
  CHECK(!s.move(b, 100, 100) && s.heard().empty());
  s.put(104, 100, g1::kTakeable, 9);
  CHECK(!s.move(b, 100, 100) && s.heard() == "take:9");
}

TEST(a_line_with_a_kind_tells_who_crossed_it) {
  Scene s;
  Body& b = s.put(200, 64, g1::kSolid);
  CHECK(s.move(b, 250, 64) && s.heard().empty());  // over it, its middle not past it
  CHECK(s.move(b, 260, 64) && s.heard() == "from_back:6");
  CHECK(s.move(b, 250, 64) && s.heard() == "from_front:6");
  b.flags |= g1::kTeleporting;
  CHECK(s.move(b, 260, 64) && s.heard().empty());
}

TEST(a_long_step_is_halved_going_east_and_not_going_west) {
  Scene s;
  s.put(110, 100, g1::kSolid, 0, 1);
  Body& b = s.put(100, 100, g1::kSolid, 0, 1);
  b.vx = from_units(20);
  g1::move_sideways(s.level, b);
  CHECK(at(b, 100, 100) && b.vx.raw == 0);  // met it half way
  CHECK(s.move(b, 120, 100));
  b.vx = from_units(-20);
  g1::move_sideways(s.level, b);
  CHECK(at(b, 100, 100) && b.vx == from_units(-20));  // went over it
  b.vx = from_units(-50);
  g1::move_sideways(s.level, b);
  CHECK(at(b, 70, 100) && b.vx == from_units(-30));
}

TEST(a_player_slides_along_a_wall_and_others_stop) {
  Scene s;
  Body& b = s.put(20, 100, g1::kSolid);
  b.vx = from_units(-8);
  b.vy = from_units(8);
  g1::move_sideways(s.level, b);
  CHECK(at(b, 20, 100) && b.vx.raw == 0 && b.vy.raw == 0);
  b.player = 0;
  b.vx = from_units(-8);
  b.vy = from_units(8);
  g1::move_sideways(s.level, b);
  CHECK(b.x >= from_units(16) && b.x < from_units(17));  // up to the wall, a hair short
  CHECK(b.y > from_units(107) && b.y <= from_units(108));
  CHECK(g1::size_of(b.vx) < from_units(1) && b.vy > from_units(3));
}

TEST(falling_starts_twice_as_hard) {
  Scene s;
  Body& b = s.put(100, 100, g1::kSolid);
  b.player = 0;
  b.z = from_units(10);
  std::vector<int> heights;
  for (int i = 0; i < 6; ++i) {
    g1::move_up_down(s.level, b);
    heights.push_back(Scene::units(b.z));
  }
  CHECK(heights == std::vector<int>({10, 8, 5, 1, 0, 0}));
  CHECK(s.heard() == "landed:-5" && b.vz.raw == 0);
  b.floor = from_units(16);
  g1::move_up_down(s.level, b);
  CHECK(s.heard() == "up:16" && b.z == from_units(16));
  b.z = from_units(100);  // its head through the ceiling
  b.vz = from_units(3);
  g1::move_up_down(s.level, b);
  CHECK(b.z == b.ceiling - b.height && b.vz.raw == 0);
}

TEST(a_floating_body_seeks_its_targets_middle) {
  Scene s;
  Body& prey = s.put(100, 100, g1::kSolid);
  Body& b = s.put(140, 100, g1::kSolid | g1::kFloats | g1::kWeightless);
  b.target = prey.self;
  b.z = from_units(40);
  g1::move_up_down(s.level, b);
  CHECK(b.z == from_units(40));  // 12 over it, and 36 is not more than the 40 between them
  b.z = from_units(60);
  g1::move_up_down(s.level, b);
  CHECK(b.z == from_units(56));
  b.flags |= g1::kSteering;
  g1::move_up_down(s.level, b);
  CHECK(b.z == from_units(56));
}

TEST(a_missile_bursts_on_what_it_meets_and_is_lost_in_the_sky) {
  Scene s;
  Body& thrower = s.put(40, 100, g1::kSolid | g1::kShootable, 1);
  s.put(150, 100, g1::kSolid | g1::kShootable, 1);  // the thrower's kin
  s.put(150, 200, g1::kSolid | g1::kShootable, 2);
  const auto fly = [&](int x, int y, int z) -> Body& {
    Body& m = s.put(x, y, g1::kMissile | g1::kWeightless | g1::kOffGrid, 3, 6);
    m.height = from_units(8);
    m.target = thrower.self;
    m.z = from_units(z);
    m.vx = from_units(10);
    for (int i = 0; i < 60 && m.live && m.is(g1::kMissile); ++i) g1::move_sideways(s.level, m);
    return m;
  };
  CHECK(fly(40, 100, 30).x == from_units(120) && s.heard() == "burst:0");  // kin is not harmed
  CHECK(fly(40, 200, 30).x == from_units(120) && s.heard() == "struck:2 burst:0");
  CHECK(fly(40, 200, 57).x > from_units(300));  // over their heads, to the far wall
  CHECK(s.heard() == "from_back:6 burst:0");
  // At the lintel: the room past it is the west one, seen from the line's front.
  CHECK(fly(165, 30, 110).x == from_units(245) && s.heard() == "burst:0");
  s.level.map.form.rooms[kWest].ceiling.picture = s.level.map.form.sky;
  CHECK(!fly(165, 30, 110).live && s.heard().empty());
  // A try whose middle is past the lintel is under the low ceiling itself: no edge, so no sky.
  CHECK(fly(160, 30, 110).live && s.heard() == "burst:0");
}

TEST(a_charge_ends_on_a_body_and_when_it_is_still) {
  Scene s;
  s.put(100, 100, g1::kSolid | g1::kShootable, 5);
  Body& b = s.put(140, 100, g1::kSolid | g1::kCharging | g1::kWeightless);
  b.vx = from_units(-10);
  g1::move_sideways(s.level, b);
  CHECK(s.heard() == "charged:5 ended:0" && !b.is(g1::kCharging) && at(b, 140, 100));
  b.flags |= g1::kCharging;
  g1::move_sideways(s.level, b);
  CHECK(s.heard() == "ended:0" && !b.is(g1::kCharging));
  b.flags |= g1::kCharging;
  b.vz = from_units(-4);
  g1::move_up_down(s.level, b);
  CHECK(b.z.raw == 0 && b.vz == from_units(4));
  s.level.charge_bounces = false;
  b.vz = from_units(-4);
  g1::move_up_down(s.level, b);
  CHECK(b.z.raw == 0 && b.vz.raw == 0);
}

TEST(a_room_that_moves_takes_its_bodies_along) {
  Scene s;
  Body& stands = s.put(300, 64, g1::kSolid);
  Body& leaps = s.put(340, 200, g1::kSolid);
  leaps.z = from_units(50);
  Body& edge = s.put(244, 200, g1::kSolid);  // in the west, its square over the line
  CHECK(s.move(edge, 245, 200));
  edge.z = edge.floor;
  int squeezed = 0;
  const auto count = [&](Body&) { ++squeezed; };
  s.floor(kEast) = from_units(20);
  g1::room_moved(s.level, kEast, count);
  CHECK(stands.z == from_units(20) && leaps.z == from_units(50) && edge.z == from_units(20));
  CHECK(squeezed == 0);
  s.level.map.form.rooms[kEast].ceiling.height = from_units(75);
  g1::room_moved(s.level, kEast, count);
  CHECK(squeezed == 3 && leaps.z == from_units(19));  // pushed down under the floor, as it was
}

TEST(the_newest_body_of_a_block_is_met_first) {
  Scene s;
  Body& first = s.put(60, 60, 0);
  Body& second = s.put(64, 64, 0);
  CHECK(g1::first_in_block(s.level, 0, 0) == second.self && second.next == first.self);
  CHECK(s.move(first, 61, 60));  // within the block, and to the front again
  CHECK(g1::first_in_block(s.level, 0, 0) == first.self && first.next == second.self);
  g1::remove_body(s.level, first);
  CHECK(first.next == second.self);  // whoever stood on it goes on
  CHECK(g1::first_in_block(s.level, 0, 0) == second.self && !first.live);
  const int place = first.self;
  CHECK(s.put(70, 70, 0).self != place);
  g1::release_body(s.level, place);
  CHECK(s.put(70, 70, 0).self == place);
  CHECK(g1::first_in_block(s.level, -1, 0) == g1::kNone);
  s.put(-500, 60, 0);  // off the grid: on no list, and no harm
}

TEST(what_is_made_in_a_tic_acts_in_it) {
  std::vector<g1::Actor> actors = {{0, 1}, {0, 2}, {0, 3}};
  std::vector<int> acted;
  const auto act = [&](const g1::Actor& a) {
    acted.push_back(a.index);
    if (a.index == 1) actors.push_back({0, 4});
    return a.index != 2;
  };
  g1::take_turns(actors, act);
  CHECK(acted == std::vector<int>({1, 2, 3, 4}));
  acted.clear();
  g1::take_turns(actors, [&](const g1::Actor& a) {
    acted.push_back(a.index);
    return true;
  });
  CHECK(acted == std::vector<int>({1, 3, 4}));
}
