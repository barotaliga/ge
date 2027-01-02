// The neutral form of rooms and walls (kits/sectors/form.hpp): what is worked out of a level, the
// numbers of its pictures, where a wall's picture hangs as rooms move, and the height of a slope.
//
// ge:summary Tests the form of rooms and walls: lines, boxes, pictures, hanging, slopes
// ge:keywords test sectors form room line slant box middle hang picture-number slope height
// ge:skill sectors testing
#include "sectors/form.hpp"

#include <algorithm>

#include "check.hpp"
#include "sectors/sample.hpp"

namespace sc = ge::sectors;
namespace core = ge::core;
using sc::Edge;

namespace {

core::Fixed units(int n) { return core::fixed_of(n, core::Over::wrap); }

}  // namespace

TEST(what_is_worked_out) {
  const sc::Form form = sc::sample_form();
  CHECK(form.rooms.size() == 4 && form.room_groups.size() == 4);
  const sc::Line& west = form.lines[0];  // north along the hall's west wall
  CHECK(west.slant == sc::Slant::along_y && west.dx.raw == 0 && west.dy == units(384));
  CHECK(west.front_room == sc::kHall && west.back_room == sc::kNone);
  const auto door = sc::room_lines(form, sc::kDoor);
  CHECK(door.size() == 4 && std::is_sorted(door.begin(), door.end()));
  const sc::RoomLines& yard = form.room_groups[sc::kYard];
  CHECK(yard.box.left == units(544) && yard.box.right == units(928) && yard.box.top == units(384));
  CHECK(yard.middle.x == units(736) && yard.middle.y == units(192));
  CHECK(sc::is_sky(form, form.rooms[sc::kYard].ceiling));
  CHECK(!sc::is_sky(form, form.rooms[sc::kHall].ceiling));
}

TEST(a_room_with_no_lines_and_one_on_both_sides) {
  sc::Form form = sc::sample_form();
  form.rooms.emplace_back();
  form.sides[size_t(form.lines[3].back)].room = sc::kHall;
  sc::finish_form(&form);
  CHECK(sc::room_lines(form, 4).empty() && form.room_groups[4].middle.x.raw == 0);
  const auto hall = sc::room_lines(form, sc::kHall);
  CHECK(std::count(hall.begin(), hall.end(), 3) == 1);
}

TEST(pictures_are_numbers_by_name_and_kind) {
  sc::Form form;
  const int wall = sc::picture_number(&form, "STONE", sc::PictureKind::wall);
  const int floor = sc::picture_number(&form, "STONE", sc::PictureKind::floor);
  CHECK(wall == 1 && floor == 2);
  CHECK(sc::picture_number(&form, "STONE", sc::PictureKind::wall) == wall);
  CHECK(sc::picture_number(&form, "", sc::PictureKind::wall) == sc::kNoPicture);
  sc::Surface none;
  CHECK(!sc::is_sky(form, none));  // no picture is not the sky of a level without one
}

TEST(a_picture_hangs_by_its_edge_as_rooms_move) {
  sc::Room room, back;
  room.ceiling.height = units(128);
  back.floor.height = units(24);
  back.ceiling.height = units(96);
  const core::Fixed tall = units(64);
  const auto top = [&](Edge edge, bool stands) {
    return sc::picture_top({edge, stands}, room, back, tall);
  };
  CHECK(top(Edge::ceiling, false) == units(128) && top(Edge::floor, true) == units(64));
  CHECK(top(Edge::back_ceiling, true) == units(160) && top(Edge::back_floor, false) == units(24));
  CHECK(top(Edge::lower_ceiling, false) == units(96) && top(Edge::higher_floor, true) == units(88));
  back.ceiling.height = units(100);  // a door rising carries its picture
  CHECK(top(Edge::back_ceiling, true) == units(164) && top(Edge::ceiling, false) == units(128));
}

TEST(a_slope_rises_from_its_place) {
  sc::Surface s;
  s.height = units(16);
  CHECK(sc::height_at(s, {units(9000), units(-9000)}) == units(16));
  s.slope = {{core::kFixedOne.raw / 2}, {-core::kFixedOne.raw}, {units(100), units(0)}};
  CHECK(sc::height_at(s, {units(100), {}}) == units(16));
  CHECK(sc::height_at(s, {units(164), units(8)}) == units(40));
  sc::Room room;
  CHECK(sc::is_plain(room));
  room.floor = s;
  CHECK(!sc::is_plain(room));
  room = {};
  room.above = 1;
  CHECK(!sc::is_plain(room));
}
