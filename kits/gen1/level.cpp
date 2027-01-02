// Bodies put into a level, taken out, and kept on their blocks' lists (level.hpp).
//
// ge:summary Adds, links and removes bodies, marks lines a walk has asked, and measures openings
// ge:keywords body link unlink block front-of-list free-list pass opening
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#include "gen1/level.hpp"

#include <algorithm>
#include <utility>

#include "gen1/tree.hpp"

namespace ge::gen1 {

Level make_level(Map map) {
  Level level;
  level.map = std::move(map);
  level.block_first.assign(level.map.grid.blocks.size(), kNone);
  level.asked.assign(level.map.form.lines.size(), 0);
  level.tried.lines.reserve(32);
  level.path_room.reserve(256);
  return level;
}

Body& add_body(Level& level, const Body& body) {
  int place = int(level.bodies.size());
  if (level.spare.empty()) {
    level.bodies.push_back(body);
  } else {
    place = level.spare.back();
    level.spare.pop_back();
    level.bodies[size_t(place)] = body;
  }
  Body& added = level.bodies[size_t(place)];
  added.self = place;
  added.live = true;
  added.block = kNone;
  link_body(level, added);
  added.floor = level.room(added.room).floor.height;
  added.ceiling = level.room(added.room).ceiling.height;
  return added;
}

void remove_body(Level& level, Body& body) {
  unlink_body(level, body);
  body.live = false;
}

void release_body(Level& level, int body) { level.spare.push_back(body); }

int first_in_block(const Level& level, int column, int row) {
  const Grid& grid = level.map.grid;
  if (column < 0 || row < 0 || column >= grid.columns || row >= grid.rows) return kNone;
  return level.block_first[size_t(row) * size_t(grid.columns) + size_t(column)];
}

void link_body(Level& level, Body& body) {
  const Grid& grid = level.map.grid;
  body.room = room_at(level.map, body.x, body.y);
  const int column = grid_block(body.x, grid.left), row = grid_block(body.y, grid.bottom);
  const bool inside = column >= 0 && row >= 0 && column < grid.columns && row < grid.rows;
  if (body.is(kOffGrid) || !inside) return;
  body.block = row * grid.columns + column;
  int& first = level.block_first[size_t(body.block)];
  body.previous = kNone;
  body.next = first;
  if (first != kNone) level.bodies[size_t(first)].previous = body.self;
  first = body.self;
}

// `next` is left as it was: whoever walks the list may stand on this body.
void unlink_body(Level& level, Body& body) {
  if (body.block == kNone) return;
  if (body.next != kNone) level.bodies[size_t(body.next)].previous = body.previous;
  if (body.previous != kNone) {
    level.bodies[size_t(body.previous)].next = body.next;
  } else {
    level.block_first[size_t(body.block)] = body.next;
  }
  body.block = kNone;
}

void next_pass(Level& level) {
  if (++level.pass != 0) return;
  std::fill(level.asked.begin(), level.asked.end(), 0u);
  level.pass = 1;
}

bool first_ask(Level& level, int line) {
  uint32_t& asked = level.asked[size_t(line)];
  if (asked == level.pass) return false;
  asked = level.pass;
  return true;
}

Opening opening_of(const Level& level, const Line& line) {
  if (line.back_room == kNone) return {};
  const Room& front = level.room(line.front_room);
  const Room& back = level.room(line.back_room);
  return {std::min(front.ceiling.height, back.ceiling.height),
          std::max(front.floor.height, back.floor.height),
          std::min(front.floor.height, back.floor.height)};
}

}  // namespace ge::gen1
