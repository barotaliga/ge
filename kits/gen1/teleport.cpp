// The search for a teleport's mark and the placing of a body (teleport.hpp).
//
// ge:summary Finds a teleport's mark by tag and turn, and links a body at its new place
// ge:keywords teleport mark turns overlap in-the-way link
// ge:skill gen1
// ge:test tests/gen1_lines_test.cpp
#include "gen1/teleport.hpp"

#include <algorithm>

#include "gen1/fit.hpp"
#include "gen1/tree.hpp"

namespace ge::gen1 {

int teleport_goal(const Play& play, int tag, int kind) {
  const auto& rooms = play.level.map.form.rooms;
  int best = kNone;
  size_t best_room = rooms.size();
  for (const Actor& actor : play.turns) {
    if (actor.kind != kBodyTurn) continue;
    const Body& body = play.level.bodies[size_t(actor.index)];
    const size_t room = size_t(body.room);
    if (!body.live || body.kind != kind || rooms[room].tag != tag || room >= best_room) continue;
    best = actor.index;
    best_room = room;
  }
  return best;
}

bool put_down(Play& play, Body& body, Fixed x, Fixed y,
              bool (*meets)(void* game, Play& play, Body& body, Body& other), void* game) {
  Level& level = play.level;
  const Grid& grid = level.map.grid;
  level.tried.lines.clear();
  const Fixed reach = body.radius + kReach;
  const int right = grid_block(x + reach, grid.left), top = grid_block(y + reach, grid.bottom);
  for (int column = grid_block(x - reach, grid.left); column <= right; column++) {
    for (int row = grid_block(y - reach, grid.bottom); row <= top; row++) {
      for (int i = first_in_block(level, column, row); i != kNone;) {
        Body& other = level.bodies[size_t(i)];
        const Fixed near = other.radius + body.radius;
        const bool in_the_way = &other != &body && other.is(kShootable) &&
                                size_of(other.x - x) < near && size_of(other.y - y) < near;
        if (in_the_way && !meets(game, play, body, other)) return false;
        i = other.next;
      }
    }
  }
  unlink_body(level, body);
  const sectors::Room& room = level.room(room_at(level.map, x, y));
  body.floor = room.floor.height;
  body.ceiling = room.ceiling.height;
  body.x = x;
  body.y = y;
  body.z = body.floor;
  link_body(level, body);
  return true;
}

}  // namespace ge::gen1
