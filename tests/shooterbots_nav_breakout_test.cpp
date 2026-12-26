// BOXED IN (bot/brain/nav_breakout.hpp): a balcony 512 over a pit, the floor beyond the
// pit 352 across from its edge; the graph's own jumps (224 across) never reach the far floor from
// the balcony, and `nav_break_out` proves the long jump out and says how near the nearest floor
// not reached was; `nav_append_links` adds it with every other link left at its index.
//
// ge:summary Tests: a balcony's long jump over a pit found when boxed in, added in place
// ge:keywords test boxed-in break-out long-jump nav_break_out nav_append_links low-gravity
// ge:keywords wanted e1m8
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "ai/path.hpp"
#include "bot/brain/nav_breakout.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/hull.hpp"
#include "shooter/pmove.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

sh::Brush box(sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

// The balcony (top 512, west of x 0), the pit (floor -1000, x 0 to 320), the far floor (top 0,
// east of x 320), walled round; its graph.
struct Hall {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  Hall() {
    const std::vector<sh::Brush> brushes = {
        box({-512, -128, 448}, {0, 128, 512}),      box({0, -128, -1064}, {320, 128, -1000}),
        box({320, -128, -64}, {1024, 128, 0}),      box({-544, -160, -1064}, {-512, 160, 800}),
        box({1024, -160, -1064}, {1056, 160, 800}), box({-544, -160, -1064}, {1056, -128, 800}),
        box({-544, 128, -1064}, {1056, 160, 800}),  box({-544, -160, 800}, {1056, 160, 832})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-544, -160, -1064};
    world.solids[0].maxs = {1056, 160, 832};
    world.count = 1;
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  }
  // What a player standing at `p` reaches.
  std::vector<uint8_t> reached_from(sh::Vec3f p) const {
    ge::ai::Search search;
    sb::nav_reach(g, sb::nav_nearest(g, p), search);
    std::vector<uint8_t> r(g.nodes.size(), 0);
    for (size_t n = 0; n < g.nodes.size(); n++) r[n] = search.reached(static_cast<int32_t>(n));
    return r;
  }
  bool reaches_far_floor(sh::Vec3f from) const {
    const std::vector<uint8_t> r = reached_from(from);
    for (size_t n = 0; n < g.nodes.size(); n++)
      if (r[n] && g.nodes[n].origin.x > 330 && g.nodes[n].origin.z > -100) return true;
    return false;
  }
};

}  // namespace

TEST(a_balcony_boxed_in_by_the_graph_gets_its_long_jump_out_and_no_link_moves) {
  Hall h;
  const sh::Vec3f balcony{-200, 0, 536};
  CHECK_MSG(!h.reaches_far_floor(balcony), "the graph's own jumps reach the far floor already");
  const std::vector<uint8_t> reached = h.reached_from(balcony);
  const sb::NavBreakout b = sb::nav_break_out(h.world, sh::MoveSettings{}, h.g, reached);
  CHECK_MSG(!b.links.empty(), "no way out proven: tried " + std::to_string(b.tried) + " in " +
                                  std::to_string(b.proofs) + " proofs, nearest " +
                                  std::to_string(b.nearest));
  CHECK_MSG(b.nearest > 224 && b.nearest < 400, "nearest " + std::to_string(b.nearest));
  for (const sb::NavExtraLink& l : b.links) {
    CHECK(reached[static_cast<size_t>(l.from)] && !reached[static_cast<size_t>(l.to)]);
    CHECK(h.g.nodes[static_cast<size_t>(l.to)].origin.x > 320);
  }
  // Added in place: every link keeps its index and its target.
  const std::vector<sb::NavLink> before = h.g.links;
  sb::nav_append_links(h.g, b.links);
  CHECK(h.g.links.size() >= before.size() + b.links.size());
  bool same = true;
  for (size_t i = 0; i < before.size(); i++)
    same = same && h.g.links[i].to == before[i].to && h.g.links[i].kind == before[i].kind;
  CHECK_MSG(same, "a link moved");
  CHECK_MSG(h.reaches_far_floor(balcony), "the long jump is not in the graph's reach");
}

// Marked as harm (mine1's beam half way down a shaft), the balcony is still where he is.
TEST(a_balcony_marked_as_harm_is_left_from_all_the_same) {
  Hall h;
  const std::vector<uint8_t> reached = h.reached_from({-200, 0, 536});
  h.g.harm.assign(h.g.nodes.size(), 0);
  for (size_t n = 0; n < reached.size(); n++) h.g.harm[n] = reached[n];
  const sb::NavBreakout b = sb::nav_break_out(h.world, sh::MoveSettings{}, h.g, reached);
  CHECK_MSG(!b.links.empty(), "no way out of a place marked as harm was looked for");
}

namespace {

// A ledge 200 over the floor (the floor's top 0 west of x 160, the ledge's top 200 east of it),
// walled round: no jump at the usual gravity climbs it, one at an eighth of it (e1m8's) does.
struct Ledge {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  // `hall`: a low hall before it, its roof 116 over the floor, open to the west through a doorway.
  explicit Ledge(bool hall = false) {
    std::vector<sh::Brush> brushes = {
        box({-512, -128, -64}, {160, 128, 0}),    box({160, -128, -64}, {512, 128, 200}),
        box({-544, -160, -64}, {-512, 160, 800}), box({512, -160, -64}, {544, 160, 800}),
        box({-544, -160, -64}, {544, -128, 800}), box({-544, 128, -64}, {544, 160, 800}),
        box({-544, -160, 800}, {544, 160, 832})};
    if (hall) {
      brushes.push_back(box({0, -128, 100}, {160, 128, 116}));
      brushes.push_back(box({0, -128, -64}, {16, -40, 116}));
      brushes.push_back(box({0, 40, -64}, {16, 128, 116}));
    }
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-544, -160, -64};
    world.solids[0].maxs = {544, 160, 832};
    world.count = 1;
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  }
};

}  // namespace

TEST(a_ledge_only_a_low_gravity_jump_climbs_is_proven_at_that_gravity_and_tried_first) {
  Ledge h;
  ge::ai::Search search;
  const int32_t start = sb::nav_nearest(h.g, {-200, 0, 24});
  sb::nav_reach(h.g, start, search);
  std::vector<uint8_t> reached(h.g.nodes.size(), 0);
  int32_t ledge = -1;
  for (size_t n = 0; n < h.g.nodes.size(); n++) {
    reached[n] = search.reached(static_cast<int32_t>(n));
    const sh::Vec3f o = h.g.nodes[n].origin;
    if (o.z > 200 && o.x > 300 && ledge < 0) ledge = static_cast<int32_t>(n);
  }
  CHECK_MSG(ledge >= 0 && !reached[static_cast<size_t>(ledge)],
            "the graph climbs the ledge already, or has no node on it");
  const std::vector<int32_t> wanted{ledge};
  sb::NavBreakoutSettings set;
  set.up = 291;  // what a jump rises at an eighth of the gravity, a margin under (way_break_out)
  set.wanted = wanted;
  const sb::NavBreakout usual =
      sb::nav_break_out(h.world, sh::MoveSettings{}, h.g, reached, {}, {}, set);
  CHECK_MSG(usual.links.empty(), "a jump at the usual gravity climbed a ledge 200 high");
  CHECK(usual.wanted_tried > 0);
  sh::MoveSettings low;
  low.gravity = 100;
  const sb::NavBreakout light = sb::nav_break_out(h.world, low, h.g, reached, {}, {}, set);
  CHECK_MSG(!light.links.empty(),
            "no jump at an eighth of the gravity proven up the ledge: tried " +
                std::to_string(light.tried) + " (" + std::to_string(light.wanted_tried) +
                " toward the wanted node) in " + std::to_string(light.proofs) +
                " proofs (nav_break_out in nav_breakout.cpp)");
  for (const sb::NavExtraLink& l : light.links)
    CHECK(h.g.nodes[static_cast<size_t>(l.to)].origin.z > 200);
}

// e1m8's last button stands on the roof of its halls: the floors nearest it are the ones under that
// roof, and every try was a jump into it.
TEST(a_low_gravity_jump_onto_a_roof_starts_outside_and_not_under_it) {
  Ledge h(true);
  ge::ai::Search search;
  const int32_t start = sb::nav_nearest(h.g, {-300, 0, 24});
  sb::nav_reach(h.g, start, search);
  std::vector<uint8_t> reached(h.g.nodes.size(), 0);
  int32_t roof = -1;
  bool inside = false;
  for (size_t n = 0; n < h.g.nodes.size(); n++) {
    reached[n] = search.reached(static_cast<int32_t>(n));
    const sh::Vec3f o = h.g.nodes[n].origin;
    if (o.z > 130 && o.x > 100 && o.x < 160 && roof < 0) roof = static_cast<int32_t>(n);
    inside = inside || (reached[n] && o.x > 100 && o.z < 40);
  }
  CHECK_MSG(inside && roof >= 0 && !reached[static_cast<size_t>(roof)],
            "the hall is shut, or its roof has no node or is reached already");
  const std::vector<int32_t> wanted{roof};
  sb::NavBreakoutSettings set;
  set.up = 291;
  set.wanted = wanted;
  set.tries = 0;  // the wanted roof's own tries alone
  sh::MoveSettings low;
  low.gravity = 100;
  const sb::NavBreakout b = sb::nav_break_out(h.world, low, h.g, reached, {}, {}, set);
  CHECK_MSG(!b.links.empty(), "no jump onto the roof in " + std::to_string(b.proofs) + " proofs");
  for (const sb::NavExtraLink& l : b.links)
    CHECK(h.g.nodes[static_cast<size_t>(l.from)].origin.x < 0);
}

// Out of a pool every jump is refused before it is flown (Quake II's lab): no way out, and never
// one to the floor that happens to lie at the map's origin, where an unflown proof ends.
TEST(a_jump_refused_in_deep_water_is_no_way_out_to_the_maps_origin) {
  sh::Brush water = box({-512, -128, -200}, {-64, 128, 0});
  water.contents = sh::kContentsWater;
  const std::vector<sh::Brush> brushes = {
      box({-544, -160, -264}, {288, 160, -200}),  // the pool's floor, and the cellar's past a wall
      box({-64, -128, -200}, {-32, 128, 400}),    // the wall
      box({-32, -128, -40}, {256, 128, -24}),     // the hall over the cellar, the origin in it
      box({-544, -160, -264}, {-512, 160, 400}), box({256, -160, -264}, {288, 160, 400}),
      box({-544, -160, -264}, {288, -128, 400}), box({-544, 128, -264}, {288, 160, 400}),
      box({-544, -160, 400}, {288, 160, 432}),   water};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-544, -160, -264};
  world.solids[0].maxs = {288, 160, 432};
  world.count = 1;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  const int32_t hall = sb::nav_nearest(g, {0, 0, 0});
  CHECK_MSG(hall >= 0 && g.nodes[static_cast<size_t>(hall)].origin.z > -10, "no floor at 0 0 0");
  std::vector<uint8_t> reached(g.nodes.size(), 0);
  size_t pool = 0;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    reached[n] = g.nodes[n].origin.x < -64 ? 1 : 0;
    pool += reached[n];
  }
  CHECK(pool > 0);
  const sb::NavBreakout b = sb::nav_break_out(world, sh::MoveSettings{}, g, reached);
  CHECK_MSG(b.tried > 0, "nothing was tried");
  CHECK_MSG(b.links.empty(), std::to_string(b.links.size()) + " ways out of a walled pool");
}
