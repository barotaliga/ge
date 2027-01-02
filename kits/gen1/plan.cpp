// A line's rooms, run, slant and box, and each room's lines (plan.hpp).
//
// ge:summary Works out a plan's lines and the lines round each room
// ge:keywords plan line slant box room-lines middle finish
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#include "gen1/plan.hpp"

#include <algorithm>

namespace ge::gen1 {

namespace {

void measure(Line& line, const Corner& a, const Corner& b) {
  line.dx = b.x - a.x;
  line.dy = b.y - a.y;
  line.box = {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
  if (line.dx == Fixed{}) {
    line.slant = Slant::along_y;
  } else if (line.dy == Fixed{}) {
    line.slant = Slant::along_x;
  } else {
    line.slant = (line.dx > Fixed{}) == (line.dy > Fixed{}) ? Slant::rising : Slant::falling;
  }
}

void group_lines(Plan& plan) {
  std::vector<std::vector<int>> lists(plan.rooms.size());
  for (size_t i = 0; i < plan.lines.size(); i++) {
    const Line& line = plan.lines[i];
    lists[size_t(line.front_room)].push_back(int(i));
    if (line.back_room != kNone && line.back_room != line.front_room)
      lists[size_t(line.back_room)].push_back(int(i));
  }
  for (const std::vector<int>& list : lists) {
    RoomLines g;
    g.first = uint32_t(plan.room_line_list.size());
    g.count = uint32_t(list.size());
    for (size_t i = 0; i < list.size(); i++) {
      const Box& b = plan.lines[size_t(list[i])].box;
      if (i == 0) g.box = b;
      g.box = {std::min(g.box.left, b.left), std::min(g.box.bottom, b.bottom),
               std::max(g.box.right, b.right), std::max(g.box.top, b.top)};
    }
    g.middle_x = {(g.box.left + g.box.right).raw / 2};
    g.middle_y = {(g.box.bottom + g.box.top).raw / 2};
    plan.room_line_list.insert(plan.room_line_list.end(), list.begin(), list.end());
    plan.room_groups.push_back(g);
  }
}

}  // namespace

void finish_plan(Plan* plan) {
  for (Line& line : plan->lines) {
    line.front_room = plan->sides[size_t(line.front)].room;
    line.back_room = line.back != kNone ? plan->sides[size_t(line.back)].room : kNone;
    measure(line, plan->corners[size_t(line.from)], plan->corners[size_t(line.to)]);
  }
  plan->room_groups.clear();
  plan->room_line_list.clear();
  group_lines(*plan);
}

}  // namespace ge::gen1
