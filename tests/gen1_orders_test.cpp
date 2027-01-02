// What a line starts (kits/gen1/orders.hpp) and a level that plays (play.hpp), on rows of rooms
// (row_map.hpp): goals, tags, busy rooms, stairs, the ring, what a floor takes over, and bodies
// carried and pressed. Whole runs of a game's own line kinds are told beside the original's in the
// game's tests.
//
// ge:summary Tests orders: goals, tags, stairs, ring, taken pictures; row_map read back; a
// ge:summary play copied
// ge:keywords test gen1 orders play goal tag stairs ring door lift crusher row_map fixture
// ge:skill gen1 testing
#include "gen1/orders.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "gen1/read_map.hpp"
#include "gen1/row_map.hpp"
#include "gen1/tree.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
namespace sc = ge::sectors;
using g1::From;
using g1::from_units;
using g1::MoveOrder;
using g1::Play;
using sc::AtEnd;
using sc::Plane;
using sc::Way;

namespace {

Play play_of(const g1::Row& row) { return g1::make_play(g1::make_level(g1::row_map(row))); }

void run(Play& play, int tics) {
  for (int i = 0; i < tics; i++) {
    ge::gen1::take_turns(play.turns, [&](const g1::Actor& actor) {
      return actor.kind == g1::kBodyTurn || g1::act_room(play, actor);
    });
    play.clock++;
  }
}

bool start(Play& play, const MoveOrder& order, int tag, int line = g1::kNone) {
  return g1::start_tagged(play, order, 0, {line, tag}, [](const sc::Mover&) {});
}

int floor_of(const Play& play, int room) {
  return play.level.map.form.rooms[size_t(room)].floor.height.raw >> 16;
}
int ceiling_of(const Play& play, int room) {
  return play.level.map.form.rooms[size_t(room)].ceiling.height.raw >> 16;
}

const MoveOrder kDoor{.plane = Plane::ceiling,
                      .way = Way::up,
                      .speed = from_units(2),
                      .low = {.from = From::own_floor},
                      .high = {.from = From::lowest_ceiling, .more = from_units(-4)},
                      .at_high = AtEnd::wait,
                      .wait = 10};
const MoveOrder kLift{.way = Way::down,
                      .speed = from_units(4),
                      .low = {.from = From::lowest_floor},
                      .high = {.from = From::own_floor},
                      .at_low = AtEnd::wait,
                      .wait = 5};

}  // namespace

TEST(a_row_is_a_whole_map) {
  g1::Row row;
  row.rooms = {{}, {.floor = 8, .tag = 3, .joint = {{1, 0}, {2, 0}}}, {.front_is_before = false}};
  row.south = {{48, 7}};
  row.things = {{from_units(64), from_units(64), 90, 1, g1::kMedium}};
  const g1::Map made = g1::row_map(row);
  CHECK(g1::joint_lines(row) == 3 && made.form.lines[1].kind == 2 && made.form.lines[3].tag == 7);
  const g1::MapFixture bytes = g1::write_map(made);
  g1::Map read;
  std::string error;
  CHECK_MSG(g1::read_map(g1::map_lumps(bytes), "row", "SKY", &read, &error), error);
  CHECK(read.form.rooms.size() == 3 && read.form.lines.size() == made.form.lines.size());
  CHECK(read.form.lines[2].front_room == 2 && read.form.lines[2].back_room == 1);
  for (int i = 0; i < 3; i++)
    CHECK(g1::room_at(read, from_units(64 + 128 * i), from_units(100)) == i);
}

TEST(a_thing_looks_one_of_eight_ways) {
  CHECK(g1::thing_turn({{}, {}, 250, 0, 0}).raw == 5u << 29);
  CHECK(g1::thing_turn({{}, {}, 90, 0, 0}).raw == 1u << 30);
}

TEST(every_tagged_room_starts_and_a_busy_one_is_left) {
  g1::Row row;
  row.rooms = {
      {.ceiling = 128}, {.ceiling = 0, .tag = 1}, {.ceiling = 96}, {.ceiling = 0, .tag = 1}};
  Play play = play_of(row);
  CHECK(!start(play, kDoor, 2) && start(play, kDoor, 1) && !start(play, kDoor, 1));
  run(play, 1);
  CHECK(ceiling_of(play, 1) == 2 && ceiling_of(play, 3) == 2 && ceiling_of(play, 2) == 96);
  run(play, 46);
  CHECK(ceiling_of(play, 1) == 92);  // 4 under the lowest beside
  run(play, 10 + 46 + 1);
  CHECK(ceiling_of(play, 1) == 0 && !sc::is_moving(play.movers, 1));
  CHECK(play.turns.empty() && start(play, kDoor, 1));
}

TEST(a_lift_carries_who_stands_on_it_and_goes_back) {
  g1::Row row;
  row.rooms = {{}, {.floor = 64, .tag = 1}};
  Play play = play_of(row);
  g1::Body body;
  body.x = from_units(192);
  body.y = from_units(128);
  body.radius = from_units(16);
  body.height = from_units(56);
  body.flags = g1::kSolid | g1::kShootable;
  const int self = g1::add_body(play.level, body).self;
  play.level.bodies[size_t(self)].z = from_units(64);
  CHECK(start(play, kLift, 1));
  run(play, 10);
  CHECK(floor_of(play, 1) == 24 && play.level.bodies[size_t(self)].z == from_units(24));
  const Play kept = play;  // and the whole level can be set back
  run(play, 40);
  CHECK(floor_of(play, 1) == 64 && play.level.bodies[size_t(self)].z == from_units(64));
  CHECK(play.turns.empty());
  play = kept;
  CHECK(floor_of(play, 1) == 24 && play.turns.size() == 1);
  run(play, 1);
  CHECK(floor_of(play, 1) == 20);
}

TEST(goals_are_cut_and_the_own_floor_can_stay_level) {
  g1::Row row;
  row.rooms = {{.floor = 0, .ceiling = 200}, {.floor = 0, .ceiling = 100}, {.floor = -40}};
  const Play play = play_of(row);
  const auto goal = [&](const g1::Goal& g) { return g1::goal_of(play, 1, g).raw >> 16; };
  CHECK(goal({.from = From::lowest_ceiling, .more = from_units(-8)}) == 120);
  CHECK(goal({.from = From::lowest_ceiling,
              .more = from_units(-8),
              .cut = g1::Cut::at_own_ceiling}) == 92);
  CHECK(goal({.from = From::highest_floor, .more = from_units(8)}) == 8);
  CHECK(goal({.from = From::highest_floor, .more = from_units(8), .keeps_level = true}) == 0);
  CHECK(goal({.from = From::lowest_floor}) == -40);
}

TEST(a_floor_takes_the_picture_and_kind_in_front) {
  g1::Row row;
  row.rooms = {{.kind = 9, .floor_picture = "FRONT"}, {.kind = 5, .tag = 1, .joint = {{30, 1}}}};
  Play play = play_of(row);
  MoveOrder up;
  up.speed = from_units(1);
  up.high = {.from = From::own_floor, .more = from_units(4)};
  up.takes = g1::Takes::front_picture_and_kind;
  CHECK(start(play, up, 1, 0));
  const auto& rooms = play.level.map.form.rooms;
  CHECK(rooms[1].kind == 9 && rooms[1].floor.picture == rooms[0].floor.picture);
  run(play, 5);
  CHECK(floor_of(play, 1) == 4 && !sc::is_moving(play.movers, 1));
}

TEST(stairs_go_on_while_the_floor_looks_the_same) {
  g1::Row row;
  row.rooms = {{.floor_picture = "HALL"}, {.tag = 5}, {}, {}, {.floor_picture = "HALL"}, {}};
  Play play = play_of(row);
  MoveOrder step;
  step.speed = from_units(1);
  CHECK(g1::start_stairs(play, step, 0, from_units(8), 5));
  CHECK(!g1::start_stairs(play, step, 0, from_units(8), 5));
  run(play, 30);
  const std::vector<int> heights = {0, 8, 16, 24, 0, 0};
  for (int i = 0; i < 6; i++) CHECK(floor_of(play, i) == heights[size_t(i)]);
}

TEST(a_ring_rises_as_its_middle_sinks) {
  g1::Row row;  // outside, ring, middle; the joint of outside and ring has the ring in front
  row.rooms = {{.floor = 48, .floor_picture = "OUT"},
               {.floor = -16, .kind = 7, .floor_picture = "SLIME", .front_is_before = false},
               {.floor = 60, .tag = 4}};
  Play play = play_of(row);
  MoveOrder rises, sinks;
  rises.speed = sinks.speed = from_units(1);
  sinks.way = Way::down;
  CHECK(g1::start_ring(play, rises, sinks, 0, 4));
  run(play, 70);
  CHECK(floor_of(play, 1) == 48 && floor_of(play, 2) == 48 && floor_of(play, 0) == 48);
  const auto& rooms = play.level.map.form.rooms;
  CHECK(rooms[1].kind == 0 && rooms[1].floor.picture == rooms[0].floor.picture);
}
