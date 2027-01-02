// The line and room kinds beside the original's (kits/gen1/stock/rooms.hpp). The course
// (stock/rooms_course.hpp) has a line of every kind; each was set off in the original game too,
// with the player out of the way, under the moving ceiling and in a doorway, twice, and with
// another after it. tests/golden/gen1_stock_rooms.txt keeps how many changes it told, and a digest
// of them: every height, light, kind, picture, sound and random number, with its tic.
//
// A line that differs: `make lab LAB=sector-machine ARGS="--kind=<n>"` tells its changes.
//
// ge:summary Tests every line kind and room kind, tic by tic, against the original's digests
// ge:keywords test rooms lines golden original digest keys messages damage secret added-rows
// ge:skill gen1 testing
#include "gen1/stock/rooms.hpp"

#include <array>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen1/stock/rooms_course.hpp"

using namespace ge::gen1;
namespace g1 = ge::gen1;

namespace {

constexpr const char* kGolden = "tests/golden/gen1_stock_rooms.txt";
constexpr std::array<std::string_view, 4> kCourses = {"aside", "under_ceiling", "in_doorway",
                                                      "room_kinds"};

g1::Map course_of(std::string_view name) {
  for (size_t i = 0; i < size_t(kCourseStarts); i++)
    if (kCourses[i] == name) return rooms_course(CourseStart(i));
  CHECK_MSG(name == kCourses.back(), std::string(name) + " in " + kGolden + " is no course");
  return room_kinds_course();
}

// The rows of one course; each is played and its digest compared.
int play_rows(std::string_view course) {
  std::ifstream in(ge::test::root_path(kGolden));
  CHECK_MSG(in.good(), std::string(kGolden) + " is missing: take it from the repository");
  const g1::Map map = course_of(course);
  int rows = 0;
  for (std::string text; std::getline(in, text);) {
    std::istringstream row(text);
    std::string name;
    int tics = 0;
    CourseDigest wants;
    row >> name >> tics >> wants.lines >> std::hex >> wants.digest >> std::dec;
    if (name != course) continue;
    std::vector<CourseAct> acts;
    for (std::string act; row >> act;) {
      const size_t at = act.find('@');
      acts.push_back({std::stoi(act.substr(at + 1)), course_line(map, std::stoi(act))});
    }
    const CourseDigest told = digest_of(run_rooms_course(map, acts, tics));
    CHECK_MSG(told == wants, "differs from the original: " + text + " (ours told " +
                                 std::to_string(told.lines) + " changes)");
    rows++;
  }
  return rows;
}

// A level of two rooms with one line between them, and the player in the first.
struct Small {
  g1::Play play;
  StockRooms rooms;
  std::vector<std::string> heard;
  int keys = 0, harmed = 0, secrets = 0;
  bool suit = false;
  int self = 0;

  Small(int line_kind, int room_kind) {
    const g1::Map course = rooms_course(CourseStart::aside);
    play = g1::make_play(g1::make_level(course));
    auto& form = play.level.map.form;
    form.rooms[0].kind = room_kind;
    form.lines[0].kind = line_kind;
    form.lines[0].tag = 1;
    g1::Body player;
    player.x = g1::from_units(600);
    player.y = g1::from_units(128);
    player.radius = g1::from_units(16);
    player.height = g1::from_units(56);
    player.player = 0;
    player.flags = g1::kSolid | g1::kShootable;
    self = g1::add_body(play.level, player).self;
    rooms.play = &play;
    RoomHooks& on = rooms.hooks;
    on.game = this;
    on.sound = [](void* game, std::string_view name, const g1::SoundPlace&) {
      static_cast<Small*>(game)->heard.emplace_back(name);
    };
    on.message = [](void* game, const g1::Body&, std::string_view text) {
      static_cast<Small*>(game)->heard.emplace_back(text);
    };
    on.has_key = [](void* game, const g1::Body&, Key key) {
      return (static_cast<Small*>(game)->keys & 1 << int(key)) != 0;
    };
    on.has_suit = [](void* game, const g1::Body&) { return static_cast<Small*>(game)->suit; };
    on.hurt = [](void* game, g1::Body&, int amount) {
      static_cast<Small*>(game)->harmed += amount;
    };
    on.secret = [](void* game, const g1::Body&) { static_cast<Small*>(game)->secrets++; };
    start_rooms(rooms);
  }
  g1::Body& player() { return play.level.bodies[size_t(self)]; }
  int line_kind() const { return play.level.map.form.lines[0].kind; }
};

}  // namespace

TEST(every_line_kind_as_in_the_original) { CHECK(play_rows("aside") == 312); }
TEST(with_the_player_under_the_ceiling) { CHECK(play_rows("under_ceiling") == 135); }
TEST(with_the_player_in_the_doorway) { CHECK(play_rows("in_doorway") == 135); }
TEST(room_kinds_for_five_minutes) { CHECK(play_rows("room_kinds") == 1); }

TEST(a_locked_door_asks_for_its_key) {
  Small small(26, 0);
  CHECK(!is_moving(small.play.movers, 1));
  use_line(small.rooms, 0, false, small.player());
  CHECK(!is_moving(small.play.movers, 1) && small.heard.size() == 2);
  CHECK(small.heard[0] == "You need a blue key to open this door" && small.heard[1] == "DSOOF");
  small.keys = 1 << int(Key::blue);
  use_line(small.rooms, 0, false, small.player());
  CHECK(is_moving(small.play.movers, 1) && small.heard.back() == "DSDOROPN");
}

TEST(who_may_set_a_line_off) {
  Small small(97, 0);
  g1::Body monster = small.player();
  monster.player = g1::kNone;
  const g1::Body& added = g1::add_body(small.play.level, monster);
  g1::Body& body = small.play.level.bodies[size_t(added.self)];
  small.play.level.map.form.lines[0].kind = 2;  // a door only a player opens by walking
  cross_line(small.rooms, 0, false, body);
  CHECK(small.line_kind() == 2);
  small.play.level.map.form.lines[0].kind = 4;  // and one that lets anyone
  cross_line(small.rooms, 0, false, body);
  CHECK(small.line_kind() == 0);
}

TEST(what_a_room_does_to_who_stands_in_it) {
  for (const auto& [kind, harm] : {std::pair{7, 5}, {5, 10}, {16, 20}, {4, 20}}) {
    Small small(0, kind);
    for (small.play.clock = 1; small.play.clock <= 64; small.play.clock++)
      room_hurts(small.rooms, small.player());
    CHECK_MSG(small.harmed == 2 * harm, "room kind " + std::to_string(kind));
  }
  Small high(0, 7);
  high.player().z = g1::from_units(8);
  room_hurts(high.rooms, high.player());
  Small suited(0, 7);
  suited.suit = true;
  room_hurts(suited.rooms, suited.player());
  CHECK(high.harmed == 0 && suited.harmed == 0);
  Small secret(0, 9);
  for (int i = 0; i < 3; i++) room_hurts(secret.rooms, secret.player());
  CHECK(secret.secrets == 1);
}

TEST(a_game_adds_kinds_of_its_own) {
  Small small(300, 0);
  const std::array<LineRow, 1> lines = {
      {{.kind = 300, .set_off = SetOff::crossed, .does = Does::move, .order = StockOrder::count}}};
  std::array<OrderRow, 1> orders = {order_row(StockOrder::door_open)};
  orders[0].move.speed = g1::from_units(3);
  small.rooms.more = {lines, orders, {}};
  cross_line(small.rooms, 0, false, small.player());
  const auto& movers = small.play.movers;
  CHECK(small.line_kind() == 0 && small.heard.size() == 3);
  CHECK(movers.movers[size_t(movers.of_room[3])].speed == g1::from_units(3));
}
