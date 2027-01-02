// Lines that answer (kits/gen1/lines.hpp) and bodies carried away (teleport.hpp): the line a use
// finds, a switch pressed and back after 35 tics, walls that slide, and the mark a teleport leads
// to.
//
// ge:summary Tests using a line, switches and their return, sliding walls, teleport marks
// ge:keywords test gen1 lines use switch pressed return slide scroll teleport mark put_down
// ge:skill gen1 testing
#include "gen1/lines.hpp"

#include <vector>

#include "check.hpp"
#include "gen1/row_map.hpp"
#include "gen1/teleport.hpp"

namespace g1 = ge::gen1;
namespace sc = ge::sectors;
using g1::from_units;
using g1::Play;
using What = g1::Used::What;

namespace {

Play play_of(const g1::Row& row) { return g1::make_play(g1::make_level(g1::row_map(row))); }

g1::Body body_at(int x, int y, int degrees, int kind = 1) {
  g1::Body body;
  body.x = from_units(x);
  body.y = from_units(y);
  body.radius = from_units(16);
  body.height = from_units(56);
  body.facing = ge::core::turn_of_degrees(degrees);
  body.flags = g1::kSolid | g1::kShootable;
  body.kind = kind;
  return body;
}

}  // namespace

TEST(a_use_finds_the_nearest_line_with_a_kind) {
  g1::Row row;
  row.rooms = {{}, {.width = 32, .joint = {{}}}, {.joint = {{31, 0}}}, {.ceiling = 0}};
  Play play = play_of(row);
  const auto used = [&](int x, int degrees) {
    return g1::use_ahead(play.level, body_at(x, 128, degrees));
  };
  const g1::Used ahead = used(108, 0);  // through an open joint without a kind
  CHECK(ahead.what == What::line && ahead.line == 1 && !ahead.from_back);
  CHECK(used(90, 0).what == What::nothing);  // 70 away
  const g1::Used behind = used(190, 180);
  CHECK(behind.what == What::line && behind.line == 1 && behind.from_back);
  CHECK(used(260, 0).what == What::wall);  // the shut room
}

TEST(a_switch_goes_in_and_back_out) {
  g1::Row row;
  row.rooms = {{}};
  row.switch_wall = "SW_OUT";
  row.south = {{62, 1}, {62, 1}};
  Play play = play_of(row);
  static int clicks;
  clicks = 0;
  play.hooks.clicked = [](void*, Play&, const g1::SoundPlace&) { clicks++; };
  sc::Form& form = play.level.map.form;
  const int out = sc::picture_number(&form, "SW_OUT", sc::PictureKind::wall);
  const int in = sc::picture_number(&form, "SW_IN", sc::PictureKind::wall);
  play.switches = {{out, in}};
  const auto shown = [&](int line) {
    return form.sides[size_t(form.lines[size_t(line)].front)].middle;
  };
  CHECK(g1::press_switch(play, 0, true) && g1::press_switch(play, 1, false));
  CHECK(shown(0) == in && shown(1) == in && clicks == 2);
  CHECK(!g1::press_switch(play, 2, true));  // a plain wall
  for (int i = 1; i < g1::kPressedTics; i++) g1::return_switches(play);
  CHECK(shown(0) == in);
  g1::return_switches(play);
  CHECK(shown(0) == out && shown(1) == in && clicks == 3);
}

TEST(a_wall_slides_while_its_line_has_the_kind) {
  g1::Row row;
  row.rooms = {{}};
  row.south = {{48, 0}};
  Play play = play_of(row);
  play.sliding = {0};
  sc::Form& form = play.level.map.form;
  for (int i = 0; i < 3; i++) g1::slide_walls(play, 48);
  CHECK(form.sides[0].shift_x == from_units(3));
  form.lines[0].kind = 0;
  g1::slide_walls(play, 48);
  CHECK(form.sides[0].shift_x == from_units(3));
}

TEST(a_teleport_leads_to_the_mark_in_the_first_tagged_room) {
  constexpr int kMark = 14;
  g1::Row row;
  row.rooms = {{}, {.tag = 2}, {.floor = 24, .tag = 2}, {.tag = 2}};
  Play play = play_of(row);
  const auto add = [&](int x, int kind) {
    const int self = g1::add_body(play.level, body_at(x, 128, 0, kind)).self;
    play.turns.push_back({g1::kBodyTurn, self});
    return self;
  };
  const int mover = add(64, 1), far = add(448, kMark), near = add(320, kMark);
  play.level.bodies[size_t(far)].flags = play.level.bodies[size_t(near)].flags = 0;
  CHECK(g1::teleport_goal(play, 2, kMark) == near);
  CHECK(g1::teleport_goal(play, 3, kMark) == g1::kNone);
  const auto refuses = [](void*, Play&, g1::Body&, g1::Body&) { return false; };
  g1::Body& body = play.level.bodies[size_t(mover)];
  CHECK(g1::put_down(play, body, from_units(320), from_units(128), refuses, nullptr));
  CHECK(body.room == 2 && body.z == from_units(24) && body.x == from_units(320));
  add(64, 1);
  CHECK(!g1::put_down(play, body, from_units(70), from_units(128), refuses, nullptr));
  CHECK(body.room == 2);
}
