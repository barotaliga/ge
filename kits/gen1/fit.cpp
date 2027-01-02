// A place tried against bodies and lines, in the lists' order, and the step that follows (fit.hpp).
//
// ge:summary The try of a place: bodies first, then lines, then heights, then crossed lines
// ge:keywords fit try bodies lines blocks opening missile charge take remembered-lines
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#include "gen1/fit.hpp"

#include "gen1/sides.hpp"
#include "gen1/tree.hpp"

namespace ge::gen1 {

namespace {

struct Attempt {
  Level& level;
  Body& body;
  Fixed x, y;
  Box box;
  uint32_t flags;  // as the try began: taking and harming may change the body's
};

// Calls `ask(column, row)` for the blocks under a box, west to east and then south to north, until
// one answers false.
template <class Ask>
bool over_blocks(const Grid& grid, const Box& box, Fixed wider, Ask ask) {
  const int right = grid_block(box.right + wider, grid.left);
  const int top = grid_block(box.top + wider, grid.bottom);
  for (int column = grid_block(box.left - wider, grid.left); column <= right; ++column) {
    for (int row = grid_block(box.bottom - wider, grid.bottom); row <= top; ++row) {
      if (!ask(column, row)) return false;
    }
  }
  return true;
}

void end_charge_on(Attempt& at, Body& into) {
  const LevelHooks& hooks = at.level.hooks;
  if (hooks.charged != nullptr) hooks.charged(hooks.game, at.level, at.body, into);
  at.body.flags &= ~kCharging;
  at.body.vx = at.body.vy = at.body.vz = {};
  if (hooks.charge_ended != nullptr) hooks.charge_ended(hooks.game, at.level, at.body);
}

bool same_kind(const Level& level, const Body& a, const Body& b) {
  const LevelHooks& hooks = level.hooks;
  return hooks.same_kind != nullptr ? hooks.same_kind(hooks.game, a, b) : a.kind == b.kind;
}

// A missile flies over and under, spares its thrower, and stops at the thrower's kin unharming.
bool missile_passes(Attempt& at, Body& other) {
  const Body& missile = at.body;
  if (missile.z > other.head() || missile.head() < other.z) return true;
  if (missile.target != kNone) {
    const Body& thrower = at.level.bodies[size_t(missile.target)];
    if (same_kind(at.level, thrower, other)) {
      if (other.self == thrower.self) return true;
      if (other.player == kNone) return false;
    }
  }
  if (!other.is(kShootable)) return !other.is(kSolid);
  const LevelHooks& hooks = at.level.hooks;
  if (hooks.struck != nullptr) hooks.struck(hooks.game, at.level, at.body, other);
  return false;
}

bool passes(Attempt& at, Body& other) {
  if (!other.is(kSolid | kTakeable | kShootable)) return true;
  const Fixed reach = other.radius + at.body.radius;
  if (size_of(other.x - at.x) >= reach || size_of(other.y - at.y) >= reach) return true;
  if (other.self == at.body.self) return true;
  if (at.body.is(kCharging)) {
    end_charge_on(at, other);
    return false;
  }
  if (at.body.is(kMissile)) return missile_passes(at, other);
  const bool solid = other.is(kSolid);
  if (other.is(kTakeable) && (at.flags & kTakes) != 0) {
    const LevelHooks& hooks = at.level.hooks;
    if (hooks.take != nullptr) hooks.take(hooks.game, at.level, other, at.body);
  }
  return !solid;
}

bool passes(Attempt& at, int index) {
  Level& level = at.level;
  const Line& line = level.line(index);
  if (!box_crosses(level.map.form, line, at.box)) return true;
  if (line.back_room == kNone) return false;
  if (!at.body.is(kMissile)) {
    if ((line.flags & sectors::kBlocks) != 0) return false;
    if ((line.flags & sectors::kBlocksMonsters) != 0 && at.body.player == kNone) return false;
  }
  const Opening gap = opening_of(level, line);
  Tried& tried = level.tried;
  if (gap.top < tried.ceiling) {
    tried.ceiling = gap.top;
    tried.ceiling_line = index;
  }
  tried.floor = std::max(tried.floor, gap.bottom);
  tried.lowest = std::min(tried.lowest, gap.lowest);
  if (line.kind != 0) tried.lines.push_back(index);
  return true;
}

void start_try(Level& level, int room) {
  Tried& tried = level.tried;
  tried.floor = tried.lowest = level.room(room).floor.height;
  tried.ceiling = level.room(room).ceiling.height;
  tried.ceiling_line = kNone;
  tried.lines.clear();
  next_pass(level);
}

bool heights_allow(const Body& body, Tried& tried) {
  const Fixed gap = tried.ceiling - tried.floor;
  if (gap < body.height) return false;
  tried.height_fits = true;
  if (!body.is(kTeleporting)) {
    if (tried.ceiling - body.z < body.height) return false;
    if (tried.floor - body.z > kStepUp) return false;
  }
  return body.is(kFallsOff | kFloats) || tried.floor - tried.lowest <= kStepUp;
}

}  // namespace

bool fits_at(Level& level, Body& body, Fixed x, Fixed y) {
  Attempt at{
      level,     body, x, y, {x - body.radius, y - body.radius, x + body.radius, y + body.radius},
      body.flags};
  start_try(level, room_at(level.map, x, y));
  if ((at.flags & kGhost) != 0) return true;
  const Grid& grid = level.map.grid;
  const bool past_bodies = over_blocks(grid, at.box, kReach, [&](int column, int row) {
    for (int i = first_in_block(level, column, row); i != kNone;) {
      Body& other = level.bodies[size_t(i)];
      if (!passes(at, other)) return false;
      i = other.next;
    }
    return true;
  });
  return past_bodies && over_blocks(grid, at.box, {}, [&](int column, int row) {
           for (const int line : grid_lines(grid, column, row)) {
             if (first_ask(level, line) && !passes(at, line)) return false;
           }
           return true;
         });
}

bool move_to(Level& level, Body& body, Fixed x, Fixed y) {
  Tried& tried = level.tried;
  tried.height_fits = false;
  if (!fits_at(level, body, x, y)) return false;
  if (!body.is(kGhost) && !heights_allow(body, tried)) return false;

  const Fixed from_x = body.x, from_y = body.y;
  unlink_body(level, body);
  body.floor = tried.floor;
  body.ceiling = tried.ceiling;
  body.x = x;
  body.y = y;
  link_body(level, body);
  if (body.is(kTeleporting | kGhost)) return true;

  // What a line starts may try places itself, or carry the body off: the list is the last try's,
  // and the body is asked where it is now.
  while (!tried.lines.empty()) {
    const int index = tried.lines.back();
    tried.lines.pop_back();
    const Line& line = level.line(index);
    const Ray ray = ray_of(level.map.form, line);
    const bool behind = left_of(ray, body.x, body.y);
    const bool was_behind = left_of(ray, from_x, from_y);
    const LevelHooks& hooks = level.hooks;
    if (behind != was_behind && line.kind != 0 && hooks.crossed != nullptr) {
      hooks.crossed(hooks.game, level, index, was_behind, body);
    }
  }
  return true;
}

bool settle(Level& level, Body& body) {
  const bool stood = body.z == body.floor;
  fits_at(level, body, body.x, body.y);
  body.floor = level.tried.floor;
  body.ceiling = level.tried.ceiling;
  if (stood) {
    body.z = body.floor;
  } else if (body.head() > body.ceiling) {
    body.z = body.ceiling - body.height;
  }
  return body.ceiling - body.floor >= body.height;
}

}  // namespace ge::gen1
