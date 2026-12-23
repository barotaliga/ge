// HALLS FOR THE WAY SEARCH'S TESTS: a version 38 map of boxes (rooms, blocks, ladders, liquids, one
// that can be taken away) read back and answered as a level.
//
// ge:summary Test levels of boxes in the version 38 family for the way search, with a
// ge:summary removable bar
// ge:keywords test fixture hall way level version-38 ladder water lava bar box brush
// ge:skill shooterbots testing brush
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/pmove.hpp"
#include "shooter/world.hpp"
#include "shooterbots/way_memory.hpp"
#include "shooterbots/way_world.hpp"

namespace ge::tests {

// The move the halls are felt out for when a test names none: the classic one in a body that
// stoops.
inline shooter::MoveSettings hall_move() {
  shooter::MoveSettings set;
  set.body = &shooter::kQ2Body;
  return set;
}

struct Hall {
  brush::BrushWorld w;
  brush::Map map;
  std::unique_ptr<brush::BrushTracer> tracer;
  shooter::MoveWorld world, open;
  shooterbots::WayWorld way;
  shooter::MoveSettings move;
  shooterbots::WayMemory memory;
  bool has_bar = false;
  shooter::Vec3f bar_lo, bar_hi;

  explicit Hall(const shooter::MoveSettings& set = hall_move())
      : move(set), memory(shooterbots::way_walker(set)) {
    w.models.resize(1);
  }
  Hall(const Hall&) = delete;
  Hall& operator=(const Hall&) = delete;

  void add(float x0, float y0, float z0, float x1, float y1, float z1, int32_t contents) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    w.models[0].push_back(brush::box_brush(lo, hi, contents, "world/wall"));
  }
  void solid(float x0, float y0, float z0, float x1, float y1, float z1) {
    add(x0, y0, z0, x1, y1, z1, shooter::kSqSolid);
  }
  void ladder(float x0, float y0, float z0, float x1, float y1, float z1) {
    add(x0, y0, z0, x1, y1, z1, shooter::kSqSolid | shooter::kSqLadder);
  }
  // A block along x whose one side slopes: from `y1` at its top down and out to `low_y` at its
  // foot.
  void bank(float x0, float y0, float z0, float x1, float y1, float z1, float low_y) {
    solid(x0, std::min(y0, low_y), z0, x1, std::max(y0, low_y), z1);
    const float over = low_y > y0 ? 1.f : -1.f, up = std::fabs(low_y - y1) / (z1 - z0);
    const float n[3] = {0, over, up};
    brush::add_side(&w.models[0].back(), n, (over * low_y + up * z0) / std::sqrt(1 + up * up),
                    "world/wall");
  }
  // Rungs up a block's side toward -x that leans back: `back` further on for each unit up.
  void leaning_ladder(float x0, float y0, float z0, float x1, float y1, float z1, float back) {
    ladder(x0, y0, z0, x1, y1, z1);
    const float n[3] = {-1, 0, back};
    brush::add_side(&w.models[0].back(), n, (back * z0 - x0) / std::sqrt(1 + back * back),
                    "world/wall");
  }
  void water(float x0, float y0, float z0, float x1, float y1, float z1) {
    add(x0, y0, z0, x1, y1, z1, shooter::kSqWater);
  }
  void lava(float x0, float y0, float z0, float x1, float y1, float z1) {
    add(x0, y0, z0, x1, y1, z1, shooter::kSqLava);
  }
  // A block that stands only while the bars do.
  void barred(float x0, float y0, float z0, float x1, float y1, float z1) {
    has_bar = true;
    bar_lo = {x0, y0, z0};
    bar_hi = {x1, y1, z1};
  }
  // Floor, roof and four walls round the space given.
  void room(float x0, float y0, float z0, float x1, float y1, float z1) {
    constexpr float t = 16;
    solid(x0 - t, y0 - t, z0 - t, x1 + t, y1 + t, z0);
    solid(x0 - t, y0 - t, z1, x1 + t, y1 + t, z1 + t);
    solid(x0 - t, y0 - t, z0, x0, y1 + t, z1);
    solid(x1, y0 - t, z0, x1 + t, y1 + t, z1);
    solid(x0, y0 - t, z0, x1, y0, z1);
    solid(x0, y1, z0, x1, y1 + t, z1);
  }
  void build() {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(brush::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(brush::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<brush::BrushTracer>(map);
    world.count = 1;
    world.solids[0] =
        shooter::brushes_solid(*tracer, 0, {}, {-4096, -4096, -4096}, {4096, 4096, 4096});
    open = world;
    if (has_bar) {
      shooter::Solid& s = world.solids[world.count++];
      s.kind = shooter::SolidKind::box;
      s.mins = bar_lo;
      s.maxs = bar_hi;
    }
    way.world = &world;
    way.unbarred = &open;
    way.body = memory.body();
  }
};

}  // namespace ge::tests
