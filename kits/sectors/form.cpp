// A form's pictures, its worked-out parts and its heights (form.hpp).
//
// ge:summary Works out a form's lines and the lines round each room; heights and hanging pictures
// ge:keywords form line slant box room-lines middle finish picture-number slope height hang
// ge:skill sectors
// ge:test tests/sectors_form_test.cpp
#include "sectors/form.hpp"

#include <algorithm>

namespace ge::sectors {

namespace {

constexpr auto kWrap = core::Over::wrap;

bool is_level(const Slope& s) { return s.rise_x.raw == 0 && s.rise_y.raw == 0; }

void measure(Line& line, const Corner& a, const Corner& b) {
  line.dx = b.x - a.x;
  line.dy = b.y - a.y;
  line.box = {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
  if (line.dx.raw == 0) {
    line.slant = Slant::along_y;
  } else if (line.dy.raw == 0) {
    line.slant = Slant::along_x;
  } else {
    line.slant = (line.dx.raw > 0) == (line.dy.raw > 0) ? Slant::rising : Slant::falling;
  }
}

Box round_both(const Box& a, const Box& b) {
  return {std::min(a.left, b.left), std::min(a.bottom, b.bottom), std::max(a.right, b.right),
          std::max(a.top, b.top)};
}

// The sum wraps and the half is cut toward zero, which is where the older games' sounds are.
Fixed half_way(Fixed a, Fixed b) { return {(a + b).raw / 2}; }

void group_lines(Form& form) {
  std::vector<std::vector<int>> lists(form.rooms.size());
  for (size_t i = 0; i < form.lines.size(); i++) {
    const Line& line = form.lines[i];
    lists[size_t(line.front_room)].push_back(int(i));
    if (line.back_room != kNone && line.back_room != line.front_room)
      lists[size_t(line.back_room)].push_back(int(i));
  }
  for (const std::vector<int>& list : lists) {
    RoomLines g;
    g.first = uint32_t(form.room_line_list.size());
    g.count = uint32_t(list.size());
    if (!list.empty()) g.box = form.lines[size_t(list[0])].box;
    for (const int i : list) g.box = round_both(g.box, form.lines[size_t(i)].box);
    g.middle = {half_way(g.box.left, g.box.right), half_way(g.box.bottom, g.box.top)};
    form.room_line_list.insert(form.room_line_list.end(), list.begin(), list.end());
    form.room_groups.push_back(g);
  }
}

Fixed edge_height(Edge edge, const Room& room, const Room& back) {
  switch (edge) {
    case Edge::ceiling:
      return room.ceiling.height;
    case Edge::floor:
      return room.floor.height;
    case Edge::back_ceiling:
      return back.ceiling.height;
    case Edge::back_floor:
      return back.floor.height;
    case Edge::lower_ceiling:
      return std::min(room.ceiling.height, back.ceiling.height);
    case Edge::higher_floor:
      return std::max(room.floor.height, back.floor.height);
  }
  return {};
}

}  // namespace

int picture_number(Form* form, std::string_view name, PictureKind kind) {
  if (name.empty()) return kNoPicture;
  for (size_t i = 1; i < form->pictures.size(); i++)
    if (form->pictures[i].kind == kind && form->pictures[i].name == name) return int(i);
  form->pictures.push_back({std::string(name), kind});
  return int(form->pictures.size()) - 1;
}

void finish_form(Form* form) {
  for (Line& line : form->lines) {
    line.front_room = form->sides[size_t(line.front)].room;
    line.back_room = line.back != kNone ? form->sides[size_t(line.back)].room : kNone;
    measure(line, form->corners[size_t(line.from)], form->corners[size_t(line.to)]);
  }
  form->room_groups.clear();
  form->room_line_list.clear();
  group_lines(*form);
}

Fixed height_at(const Surface& s, Corner place) {
  if (is_level(s.slope)) return s.height;
  return s.height + core::mul(s.slope.rise_x, place.x - s.slope.from.x, kWrap) +
         core::mul(s.slope.rise_y, place.y - s.slope.from.y, kWrap);
}

Fixed picture_top(Hang hang, const Room& room, const Room& back, Fixed picture_height) {
  const Fixed edge = edge_height(hang.edge, room, back);
  return hang.stands ? edge + picture_height : edge;
}

bool is_plain(const Room& room) {
  return is_level(room.floor.slope) && is_level(room.ceiling.slope) && room.below == kNone &&
         room.above == kNone;
}

}  // namespace ge::sectors
