// NAVIGATION PROVEN BY THE MOVE: the nav graph on the nav course (games/shooters_edge/sim/
// nav_course.hpp) has a node on every floor, reaches the crate only by a jump and across the pit
// only by a jump on the move, leaves the pit only up its steps, never reaches the ledge past the
// steep ramp; a route's links prove again when replayed; the test arena's doorway is tagged with
// the door; and the graph's bits are held by tests/golden/shooterbots_nav.txt, which this test
// writes itself under GE_GOLDEN_WRITE=1 (a deliberate change to the move or the graph rewrites it,
// and the PR says why).
//
// ge:summary Tests: the nav graph's nodes, link kinds, reach, routes, mover tags and bits
// ge:keywords test nav nav-graph prove_link build_nav nav_route nav_nearest nav_reach golden
// ge:keywords pocket column_floors escape-pod boss2 elevator make_elevator
// ge:skill shooter bots testing
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/nav_script.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooter/brush_hull.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/nav_columns.hpp"
#include "shooters_edge/sim/arena.hpp"
#include "shooters_edge/sim/nav_course.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace se = shooters_edge::sim;

namespace {

constexpr const char* kGolden = "tests/golden/shooterbots_nav.txt";

struct Course {
  se::NavCourse map;
  sh::MoveWorld world;
  sb::NavGraph graph;
  Course() {
    se::build_nav_course(map);
    sb::map_world(map.world.model(), world);
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, graph);
  }
};

const Course& course() {
  static const Course c;
  return c;
}

const sb::NavNode& node(const sb::NavGraph& g, int32_t n) {
  return g.nodes[static_cast<size_t>(n)];
}

std::span<const sb::NavLink> links_of(const sb::NavGraph& g, int32_t n) {
  const sb::NavNode& a = node(g, n);
  return {g.links.data() + a.first_link, static_cast<size_t>(a.links)};
}

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr && v[0] != '\0' && v[0] != '0';
}

}  // namespace

TEST(every_floor_of_the_course_has_a_node) {
  const Course& c = course();
  const sh::Vec3f spots[] = {c.map.platform,   c.map.crate_top,  c.map.pit_floor,
                             c.map.east_floor, c.map.east_ledge, c.map.steep_top};
  for (const sh::Vec3f& p : spots) {
    const int32_t n = sb::nav_nearest(c.graph, p);
    CHECK_MSG(n >= 0,
              "no node near a standing spot of the course: read column_floors in "
              "kits/shooterbots/nav.cpp");
    if (n < 0) continue;
    const float dz = node(c.graph, n).origin.z - p.z;
    CHECK_MSG(dz >= 0 && dz <= 0.05f, "a node stands off its floor by " + std::to_string(dz) +
                                          " (expected the 1/32 the trace leaves)");
  }
}

TEST(the_crate_is_reached_only_by_a_jump) {
  const Course& c = course();
  const sb::NavGraph& g = c.graph;
  int into = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const bool from_floor = g.nodes[a].origin.z < 30;
    for (const sb::NavLink& l : links_of(g, static_cast<int32_t>(a))) {
      if (!from_floor || node(g, l.to).origin.z < 59) continue;
      if (node(g, l.to).origin.z > 61) continue;  // the crate's top is at z 60
      into++;
      CHECK_MSG(l.kind == sb::NavKind::jump,
                std::string("a floor node reaches the crate by ") + sb::nav_kind_name(l.kind));
    }
  }
  CHECK_MSG(into > 0, "nothing jumps onto the 36-unit crate: a jump's apex is 45.6 units");
}

TEST(the_pit_is_crossed_by_a_jump_and_left_up_its_steps) {
  const Course& c = course();
  const sb::NavGraph& g = c.graph;
  int across = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const sb::NavNode& na = g.nodes[a];
    for (const sb::NavLink& l : links_of(g, static_cast<int32_t>(a))) {
      const sb::NavNode& nb = node(g, l.to);
      // The columns on the rims stand at x 0 and 96, their boxes over the edge.
      const bool west_to_east = na.origin.x <= 0 && nb.origin.x >= 96;
      const bool east_to_west = na.origin.x >= 96 && nb.origin.x <= 0;
      const bool floors = na.origin.z > 0 && nb.origin.z > 0;
      if ((west_to_east || east_to_west) && floors) {
        across++;
        CHECK_MSG(l.kind == sb::NavKind::jump, std::string("the pit is crossed by a ") +
                                                   sb::nav_kind_name(l.kind) +
                                                   ": only a jump on the move clears 96 units");
      }
      // Out of the pit (z -72) onto a floor: only off its top steps.
      if (na.origin.z < -40 && nb.origin.z > 0)
        CHECK_MSG(na.origin.y > 96, "a link climbs out of the pit away from its steps");
    }
  }
  CHECK_MSG(across > 0, "no jump crosses the 96-unit pit");
  sb::NavRoute r;
  ge::ai::Search search;
  r = sb::nav_route(g, sb::nav_nearest(g, c.map.pit_floor), sb::nav_nearest(g, c.map.east_floor),
                    search);
  CHECK_MSG(!r.nodes.empty(), "no way out of the pit to the east floor");
}

TEST(a_step_down_he_runs_out_over_is_walked_back_to_where_he_lands) {
  // Off a stair's tread 16 units up, a runner passes over the node just past its edge and comes
  // down some 50 units on, on the same floor: he turns and walks back to it.
  const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes = {box({-256, -128, -64}, {256, 128, 0}),
                                          box({-256, -128, 0}, {-8, 128, 16})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.count = 1;
  sh::Solid& s = world.solids[0];
  s = sh::Solid{};
  s.kind = sh::SolidKind::brush;
  s.point_hull = point.hull();
  s.clip_hull = clip.hull();
  s.mins = {-256, -128, -64};
  s.maxs = {256, 128, 16};
  const sh::Vec3f up{-24, 0, 40}, down{8, 0, 24};
  const sb::NavSettings set;
  const sh::MoveSettings move = sb::q2_nav_move(0);
  std::vector<sh::Vec3f> path;
  const sb::NavProof there =
      sb::prove_link(world, move, up, down, sb::NavKind::walk, 0, set, &path);
  float far = 0;
  for (const sh::Vec3f& p : path) far = std::max(far, p.x);
  CHECK(there.reached);
  CHECK(far > 40);  // it did run out past the node
  CHECK(sb::prove_link(world, move, down, up, sb::NavKind::walk, 0, set).reached);
}

TEST(stairs_too_steep_to_walk_and_too_short_to_run_up_are_hopped) {
  // A floor, then three steps 30 high and 32 deep (no tread to run up on), then a landing: each
  // step is a standing jump against its riser, landing on the tread short of its node and walked.
  const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes = {
      box({-256, -128, -64}, {0, 128, 0}), box({0, -128, -64}, {32, 128, 30}),
      box({32, -128, -64}, {64, 128, 60}), box({64, -128, -64}, {96, 128, 90}),
      box({96, -128, -64}, {256, 128, 90})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-256, -128, -64};
  world.solids[0].maxs = {256, 128, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  const int32_t from = sb::nav_nearest(g, {-112, 0, 24});
  const int32_t to = sb::nav_nearest(g, {176, 0, 114});
  CHECK(from >= 0 && to >= 0);
  ge::ai::Search search;
  const sb::NavRoute r = sb::nav_route(g, from, to, search);
  CHECK_MSG(!r.nodes.empty(),
            "no way up stairs a person hops up: read the standing jump in nav.cpp");
  int standing = 0;
  for (size_t k = 0; k + 1 < r.nodes.size(); k++)
    for (const sb::NavLink& l : links_of(g, r.nodes[k]))
      if (l.to == r.nodes[k + 1] && l.kind == sb::NavKind::jump && l.speed == 0) standing++;
  CHECK_MSG(standing >= 1, "the way up took " + std::to_string(standing) +
                               " standing jumps: the treads leave no room to run up");
}

// Stairs with treads 16 deep (half the grid), as e1m2's yellow armour has: a floor, steps of 28
// and 32, a landing at 88. The grid's columns miss the first tread.
struct NarrowStairs {
  sh::HullData point, clip;
  sh::MoveWorld world;
  NarrowStairs() {
    const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
      sh::Brush b;
      b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                  {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
      return b;
    };
    const std::vector<sh::Brush> brushes = {
        box({-256, -128, -64}, {0, 128, 0}), box({0, -128, -64}, {16, 128, 28}),
        box({16, -128, -64}, {32, 128, 60}), box({32, -128, -64}, {256, 128, 88})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-256, -128, -64};
    world.solids[0].maxs = {256, 128, 256};
    world.count = 1;
  }
};

TEST(a_tread_between_two_columns_gets_a_node_only_when_asked) {
  const NarrowStairs st;
  sb::NavGraph g;
  sb::build_nav(st.world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  const auto on_tread = [](const sb::NavGraph& gr) {
    int n = 0;
    for (const sb::NavNode& nd : gr.nodes) n += nd.origin.z > 51 && nd.origin.z < 53 ? 1 : 0;
    return n;
  };
  CHECK_MSG(on_tread(g) == 0,
            "the grid found the first tread by itself: the fixture no longer "
            "has a tread narrower than a column; read NarrowStairs");
  sb::NavSettings with;
  with.treads = true;
  sb::build_nav(st.world, {}, sh::MoveSettings{}, with, g);
  CHECK_MSG(on_tread(g) > 0 && g.counts.treads > 0,
            "treads on, still no node on the 16-deep tread at feet 28: read the TREADS pass in "
            "nav.cpp's build_nav");
}

// A slot 44 wide between two walls 64 high, its middle at x 0 and the grid's columns at x -16 and
// 16 (boss2's escape pods): no column's box fits in it, only one slid 16 to its middle.
TEST(a_slot_narrower_than_the_grids_offset_gets_a_node_on_its_floor) {
  const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes = {box({-256, -128, -64}, {256, 128, 0}),
                                          box({-256, -128, 0}, {-22, 128, 64}),
                                          box({22, -128, 0}, {256, 128, 64})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-256, -128, -64};
  world.solids[0].maxs = {256, 128, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::NavSettings with;
  with.pockets = true;  // the campaign's navs
  sb::build_nav(world, {}, sh::MoveSettings{}, with, g);
  int in_slot = 0;
  for (const sb::NavNode& nd : g.nodes)
    in_slot += nd.origin.z < 30 && nd.origin.x > -7 && nd.origin.x < 7 ? 1 : 0;
  CHECK_MSG(in_slot > 0,
            "no node on the floor of a slot 44 wide: read the pocket in nav_columns.cpp's "
            "column_floors (a column's box slid off the grid into it)");
}

// A slot 64 wide, its walls 16 off the middle of the columns beside them (jail1's way to its lift):
// a column's box touches the wall, one slid 8 off it stands. A node in every column down it, so
// each walks on to the next, not one in every second column.
TEST(a_corridor_of_slots_gets_a_node_in_each_column_so_its_nodes_join_up) {
  const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  // 58 wide: the columns at x -16 and 16 would need 64.
  const std::vector<sh::Brush> brushes = {box({-256, -128, -64}, {256, 128, 0}),
                                          box({-256, -128, 0}, {-29, 128, 64}),
                                          box({29, -128, 0}, {256, 128, 64})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-256, -128, -64};
  world.solids[0].maxs = {256, 128, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::NavSettings set;
  set.pockets = true;
  sb::build_nav(world, {}, sh::MoveSettings{}, set, g);
  int in_slot = 0, walks = 0;
  for (const sb::NavNode& nd : g.nodes) {
    if (nd.origin.z >= 30 || nd.origin.x <= -13 || nd.origin.x >= 13) continue;
    in_slot++;
    for (int32_t k = 0; k < nd.links; k++)
      walks += g.links[static_cast<size_t>(nd.first_link) + static_cast<size_t>(k)].kind ==
                       sb::NavKind::walk
                   ? 1
                   : 0;
  }
  CHECK_MSG(in_slot >= 8 && walks >= 2 * (in_slot - 2),
            "a corridor's slot nodes stand too far apart to walk between: " +
                std::to_string(in_slot) + " nodes, " + std::to_string(walks) +
                " walks (nav_columns.cpp's nav_merge_pockets, `chain`)");
}

// Two rooms joined by a corridor 56 wide: the player's box has 24 units of room in it, all of it
// between two rows of the grid's columns (their middles at y 16 and 48), as hip2m3's ways out of
// its start arena are.
struct NarrowCorridor {
  sh::HullData point, clip;
  sh::MoveWorld world;
  NarrowCorridor() {
    const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
      sh::Brush b;
      b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                  {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
      return b;
    };
    const std::vector<sh::Brush> brushes = {box({-256, -128, -64}, {256, 128, 0}),
                                            box({-64, -128, 0}, {64, 4, 256}),
                                            box({-64, 60, 0}, {64, 128, 256})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-256, -128, -64};
    world.solids[0].maxs = {256, 128, 256};
    world.count = 1;
  }
};

TEST(a_corridor_narrower_than_the_grid_gets_nodes_only_when_asked) {
  const NarrowCorridor nc;
  const auto crosses = [&](const sb::NavSettings& set, sb::NavGraph& g) {
    sb::build_nav(nc.world, {}, sh::MoveSettings{}, set, g);
    const int32_t west = sb::nav_nearest(g, {-200, 0, 24});
    const int32_t east = sb::nav_nearest(g, {200, 0, 24});
    if (west < 0 || east < 0) return false;
    ge::ai::Search search;
    sb::nav_reach(g, west, search);
    return search.reached(east);
  };
  sb::NavGraph g;
  CHECK_MSG(!crosses(sb::NavSettings{}, g),
            "the grid found the narrow corridor by itself: the fixture no longer leaves the box "
            "less room than a column; read NarrowCorridor");
  sb::NavSettings with;
  with.squeeze = true;
  CHECK_MSG(crosses(with, g) && g.counts.squeezes > 0,
            "squeeze on, the west room still does not reach the east one through the corridor: "
            "read kits/shooterbots/nav_squeeze.cpp");
}

// A climb along a wall: three steps 16 deep and 32 high in turn, then a wide floor at 128. The
// player's box stands on a step in a strip 16 deep, between two of the grid's columns (x 8 and 40),
// as on the way up out of e2m6's flooded tunnel.
struct LedgeClimb {
  sh::HullData point, clip;
  sh::MoveWorld world;
  LedgeClimb() {
    const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
      sh::Brush b;
      b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                  {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
      return b;
    };
    const std::vector<sh::Brush> brushes = {
        box({-40, -32, -64}, {288, 416, 0}), box({-40, -32, 0}, {0, 416, 320}),
        box({256, -32, 0}, {288, 416, 320}), box({0, -32, 0}, {256, 0, 320}),
        box({0, 384, 0}, {256, 416, 320}),   box({0, 64, 0}, {16, 128, 32}),
        box({0, 128, 0}, {16, 192, 64}),     box({0, 192, 0}, {16, 256, 96}),
        box({0, 256, 0}, {256, 384, 128})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-40, -32, -64};
    world.solids[0].maxs = {288, 416, 320};
    world.count = 1;
  }
};

TEST(a_climb_of_ledges_between_two_columns_is_a_way_up_when_squeezes_are_asked) {
  const LedgeClimb lc;
  const auto climbs = [&](const sb::NavSettings& set) {
    sb::NavGraph g;
    sb::build_nav(lc.world, {}, sh::MoveSettings{}, set, g);
    const int32_t foot = sb::nav_nearest(g, {128, 96, 24});
    const int32_t top = sb::nav_nearest(g, {128, 320, 152});
    if (foot < 0 || top < 0) return false;
    ge::ai::Search search;
    sb::nav_reach(g, foot, search);
    return search.reached(top);
  };
  CHECK_MSG(!climbs(sb::NavSettings{}),
            "the grid found the ledges by itself: the fixture's strips no longer fall between two "
            "columns; read LedgeClimb");
  sb::NavSettings with;
  with.squeeze = true;
  CHECK_MSG(climbs(with),
            "squeeze on, the wide floor is not reached up the ledges: read add_ledges in "
            "kits/shooterbots/nav_squeeze.cpp");
}

TEST(a_scripted_way_hops_up_narrow_stairs_in_one_flow) {
  const NarrowStairs st;
  sb::NavScript sc;
  sc.steps = {{{-64, 0, 24}, false},
              {{8, 0, 52}, true},
              {{24, 0, 84}, true},
              {{48, 0, 112}, true},
              {{96, 0, 112}, false}};
  const sb::NavProof pr =
      sb::prove_script(st.world, sh::MoveSettings{}, {-160, 0, 24}, sc, sb::NavSettings{});
  CHECK_MSG(pr.reached, "the script up the stairs did not hold (ended at " +
                            std::to_string(pr.end.x) + " " + std::to_string(pr.end.z) + " after " +
                            std::to_string(pr.time_s) +
                            " s): read script_keys in shooter/nav_script.cpp");
  // A run of 160 from standing, then three hops of about half a second each (each lands against
  // the next riser and drops onto its tread): about 2.2 s, where a standing jump costs a second.
  CHECK_MSG(pr.time_s < 2.5f, "the script took " + std::to_string(pr.time_s) +
                                  " s: a run and three hops should take under 2.5");
  // The same keys from the same place, step by step, end where the proof did: one rule for both.
  size_t i = 0;
  const sb::ScriptKeys k0 = sb::script_keys(sc, i, {-160, 0, 24}, {}, true, 8);
  CHECK(!k0.done && i == 0 && !k0.jump && k0.forward == 1);
  // Carried onto the entry from the side at a hop's speed: braked there, not hopped on.
  i = 0;
  const sb::ScriptKeys k1 = sb::script_keys(sc, i, {-64, 0, 24}, {0, 380, 0}, true, 8);
  CHECK_MSG(i == 0 && k1.forward == 0 && !k1.jump,
            "a player at the entry moving 380 across the script was let on: read lined_up in "
            "shooter/nav_script.cpp");
}

TEST(the_ledge_past_the_steep_ramp_is_out_of_reach) {
  const Course& c = course();
  const sb::NavGraph& g = c.graph;
  const int32_t top = sb::nav_nearest(g, c.map.steep_top);
  const int32_t start = sb::nav_nearest(g, c.map.platform);
  CHECK(top >= 0 && start >= 0);
  if (top < 0 || start < 0) return;
  // A drop off it is allowed; no link climbs onto it.
  for (size_t a = 0; a < g.nodes.size(); a++) {
    if (g.nodes[a].origin.z > 150) continue;
    for (const sb::NavLink& l : links_of(g, static_cast<int32_t>(a)))
      CHECK_MSG(node(g, l.to).origin.z < 150,
                "a link climbs onto the ledge past the 51 degree ramp, which slides a player off");
  }
  ge::ai::Search search;
  CHECK(sb::nav_route(g, start, top, search).nodes.empty());
  const int32_t reached = sb::nav_reach(g, start, search);
  CHECK(!search.reached(top));
  CHECK_MSG(reached > static_cast<int32_t>(g.nodes.size()) * 9 / 10,
            "less than nine tenths of the course is reached from the west platform");
}

TEST(a_route_proves_again_link_by_link) {
  const Course& c = course();
  const sb::NavGraph& g = c.graph;
  ge::ai::Search search;
  const sb::NavRoute r = sb::nav_route(g, sb::nav_nearest(g, c.map.platform),
                                       sb::nav_nearest(g, c.map.east_ledge), search);
  CHECK_MSG(r.nodes.size() > 2, "no route from the west platform to the east ledge");
  bool ran = false;
  for (size_t i = 0; i + 1 < r.nodes.size(); i++) {
    for (const sb::NavLink& l : links_of(g, r.nodes[i])) {
      if (l.to != r.nodes[i + 1]) continue;
      const sb::NavProof p = sb::prove_link(c.world, sh::MoveSettings{}, node(g, r.nodes[i]).origin,
                                            node(g, l.to).origin, l.kind, l.speed, g.set);
      CHECK_MSG(p.reached && p.time_s == l.time_s,
                "a route's link does not prove again to the same time: the proof reads state "
                "from outside its arguments (load the determinism skill)");
      if (l.kind == sb::NavKind::jump) ran = true;
      break;
    }
  }
  CHECK_MSG(ran, "the quickest way east does not jump the pit");
}

TEST(a_shut_link_with_no_mover_is_kept_off_the_route_a_cut_one_is_not) {
  // A bridge the nav holds as a solid carries no mover: its links shut while it is in are kept off
  // only as `shut` (`bridgeseen`); `cut` is read on links through a mover and gap tricks.
  const Course& c = course();
  const sb::NavGraph& g = c.graph;
  ge::ai::Search search;
  const int32_t from = sb::nav_nearest(g, c.map.platform),
                to = sb::nav_nearest(g, c.map.east_ledge);
  const sb::NavRoute r = sb::nav_route(g, from, to, search);
  CHECK_MSG(r.nodes.size() > 2, "no route from the west platform to the east ledge");
  int32_t a = -1, b = -1;
  for (size_t i = 0; i + 1 < r.nodes.size() && a < 0; i++)
    for (const sb::NavLink& l : links_of(g, r.nodes[i]))
      if (l.to == r.nodes[i + 1] && l.mover < 0 && !l.gap) a = r.nodes[i], b = l.to;
  CHECK_MSG(a >= 0, "the route has no plain link to cut");
  const sb::NavExtraLink cut[1] = {{a, b, sb::NavKind::walk, 0}};
  auto uses = [&](const sb::NavRoute& x) {
    for (size_t i = 0; i + 1 < x.nodes.size(); i++)
      if (x.nodes[i] == a && x.nodes[i + 1] == b) return true;
    return false;
  };
  CHECK_MSG(uses(sb::nav_route(g, from, to, search, 1, {}, cut)),
            "a cut plain link is kept off the route: the pilot's failed jumps now cut (they halved "
            "dm2's jumps): read nav_route's cut filter");
  CHECK_MSG(!uses(sb::nav_route(g, from, to, search, 1, {}, {}, {}, cut)),
            "a shut plain link is still taken: nav_route's shut filter is wrong");
}

TEST(the_arena_doorway_is_tagged_with_its_door) {
  se::Arena arena;
  se::build_arena(arena);
  sh::MoveWorld world;
  sb::map_world(arena.world.model(), world);
  const int kDoorEnt = 40;
  sb::NavMover door;
  door.ent = kDoorEnt;
  door.absmin = arena.door.mins;
  door.absmax = arena.door.maxs;
  sb::NavGraph g;
  sb::build_nav(world, std::span<const sb::NavMover>(&door, 1), sh::MoveSettings{},
                sb::NavSettings{}, g);
  ge::ai::Search search;
  const sb::NavRoute r = sb::nav_route(g, sb::nav_nearest(g, arena.spawn[0]),
                                       sb::nav_nearest(g, {400, 0, 24}), search);
  CHECK_MSG(!r.nodes.empty(), "no way from the west room to the east room through the doorway");
  int tagged = 0;
  for (size_t i = 0; i + 1 < r.nodes.size(); i++)
    for (const sb::NavLink& l : links_of(g, r.nodes[i]))
      if (l.to == r.nodes[i + 1] && l.mover == kDoorEnt) tagged++;
  CHECK_MSG(tagged > 0, "the route through the doorway crosses no link tagged with the door");
}

TEST(the_graph_matches_its_own_bits) {
  const Course& c = course();
  sb::NavGraph again;
  sb::build_nav(c.world, {}, sh::MoveSettings{}, sb::NavSettings{}, again);
  const uint64_t h = sb::nav_hash(c.graph);
  CHECK_MSG(h == sb::nav_hash(again),
            "two builds of the nav course differ: the build reads "
            "state from outside its arguments (load determinism)");
  const unsigned long long row[4] = {c.graph.nodes.size(), c.graph.links.size(),
                                     static_cast<unsigned long long>(c.graph.counts.proofs), h};
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# kits/shooterbots/nav.hpp on the nav course: nodes, links, proofs, nav_hash "
           "(tests/shooterbots_nav_test.cpp)\n";
    char line[96];
    std::snprintf(line, sizeof line, "%llx %llx %llx %016llx\n", row[0], row[1], row[2], row[3]);
    out << line;
    std::printf("wrote %s\n", kGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == 1 && rows[0].size() == 4,
            std::string(kGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() != 1 || rows[0].size() != 4) return;
  for (int i = 0; i < 4; i++)
    CHECK_MSG(rows[0][static_cast<size_t>(i)] == row[i],
              "the nav course's graph moved off its golden bits: if the move or the graph changed "
              "on purpose, rewrite with GE_GOLDEN_WRITE=1 and say why in the PR");
}

namespace {

// A floor (its top at z 0) and a block 160 high beside it, too high for any jump (the apex is 46)
// and in reach of a rocket jump's push (about 300 up): the block's top is a pocket a drop leaves.
struct Block {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  Block() {
    const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
      sh::Brush b;
      b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                  {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
      return b;
    };
    const std::vector<sh::Brush> brushes = {box({-384, -128, -64}, {384, 128, 0}),
                                            box({96, -128, 0}, {384, 128, 160})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-384, -128, -64};
    world.solids[0].maxs = {384, 128, 512};
    world.count = 1;
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  }
};

}  // namespace

TEST(a_rocket_jump_climbs_what_no_jump_does) {
  const Block b;
  const sh::Vec3f from{-64, 0, 24}, to{160, 0, 184};
  const sb::NavProof jump =
      sb::prove_link(b.world, sh::MoveSettings{}, from, to, sb::NavKind::jump, 320, b.g.set);
  CHECK_MSG(!jump.reached, "a jump climbed 160 units: the apex is 46");
  float health = 0;
  const sb::NavProof rj =
      sb::prove_rocket_jump(b.world, sh::MoveSettings{}, from, to, 320, b.g.set, {}, &health);
  CHECK_MSG(rj.end.z > 160 + 20,
            "the rocket jump did not land on the block: ended at z " + std::to_string(rj.end.z));
  CHECK_MSG(health > 30 && health < 60, "the blast took " + std::to_string(health) +
                                            " of the jumper's health: half of 120 less "
                                            "half the distance");
}

TEST(a_pocket_only_a_rocket_jump_reaches_is_bridged_by_one) {
  Block b;
  const int32_t floor = sb::nav_nearest(b.g, {-256, 0, 24});
  const int32_t top = sb::nav_nearest(b.g, {320, 0, 184});
  CHECK(floor >= 0 && top >= 0);
  if (floor < 0 || top < 0) return;
  ge::ai::Search search;
  sb::nav_reach(b.g, floor, search);
  CHECK_MSG(!search.reached(top), "the block's top is reached before the bridge: no pocket");
  std::vector<uint8_t> main(b.g.nodes.size());
  for (size_t n = 0; n < main.size(); n++) main[n] = search.reached(static_cast<int32_t>(n));
  const sb::NavBridgeCounts c = sb::nav_bridge_pockets(b.world, sh::MoveSettings{}, b.g, main);
  CHECK_MSG(c.by_rocket >= 1, "no rocket jump bridged the block's top");
  CHECK_MSG(c.by_flip >= 1,
            "the block's top was bridged by the shot at the feet, not the flip "
            "(tried first: the skilled jump)");
  CHECK_MSG(sb::nav_route(b.g, floor, top, search).nodes.empty(),
            "a route without rocket jumps reached the block's top");
  const sb::NavRoute r = sb::nav_route(b.g, floor, top, search, 1, {}, {}, {.rockets = true});
  CHECK_MSG(!r.nodes.empty(), "no route with rocket jumps reaches the block's top");
  int rockets = 0;
  for (size_t k = 0; k + 1 < r.nodes.size(); k++)
    for (const sb::NavLink& l : links_of(b.g, r.nodes[k]))
      rockets += l.to == r.nodes[k + 1] && l.kind == sb::NavKind::rocket;
  CHECK_MSG(rockets == 1, "the way up took " + std::to_string(rockets) + " rocket jumps, not one");
  sb::nav_reach(b.g, top, search);
  CHECK_MSG(search.reached(floor), "no way back down off the block's top");
}

TEST(the_flip_flies_flatter_farther_and_quicker_than_the_shot_at_the_feet) {
  const auto box = [](sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes = {box({-512, -256, -64}, {2048, 256, 0})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -256, -64};
  world.solids[0].maxs = {2048, 256, 1024};
  world.count = 1;
  sb::NavSettings set;
  set.limit_s = 4;
  sb::RocketJumpSpec flip;
  flip.back = true;
  const sb::NavProof down =
      sb::prove_rocket_jump(world, sh::MoveSettings{}, {0, 0, 24}, {1900, 0, 24}, 320, set, {});
  const sb::NavProof back =
      sb::prove_rocket_jump(world, sh::MoveSettings{}, {0, 0, 24}, {1900, 0, 24}, 320, set, flip);
  const float down_v = down.end.x / down.time_s, back_v = back.end.x / back.time_s;
  CHECK_MSG(back_v > down_v * 1.3f, "the flip crossed " + std::to_string(back_v) +
                                        " units/s against the shot at the feet's " +
                                        std::to_string(down_v) + ": its push is not forward");
  CHECK_MSG(back.hi.z < down.hi.z - 80, "the flip's apex " + std::to_string(back.hi.z) +
                                            " is not well under the shot at the feet's " +
                                            std::to_string(down.hi.z));
  CHECK_MSG(back.end.x > down.end.x, "the flip landed at x " + std::to_string(back.end.x) +
                                         ", short of the shot at the feet's " +
                                         std::to_string(down.end.x));
}

TEST(a_pocket_a_drop_leads_into_is_outside_the_core_and_a_trap) {
  // Nodes 0-1-2 walked both ways, a drop 2 -> 3 and 3-4 both ways below it with nothing back up;
  // node 5 a rocket jump's landing from 0 that walks back to 0. Every node is marked, as a start
  // reaches them all. The core is 0, 1, 2 (a blast link joins no core, so 5 is outside it), 5 walks
  // back into it, and only the pocket 3, 4 cannot get back: the trap.
  sb::NavGraph g;
  const auto link = [](int32_t to, sb::NavKind k) {
    sb::NavLink l;
    l.to = to;
    l.kind = k;
    l.time_s = 1;
    return l;
  };
  const std::vector<std::vector<sb::NavLink>> out = {
      {link(1, sb::NavKind::walk), link(5, sb::NavKind::rocket)},
      {link(0, sb::NavKind::walk), link(2, sb::NavKind::walk)},
      {link(1, sb::NavKind::walk), link(3, sb::NavKind::drop)},
      {link(4, sb::NavKind::walk)},
      {link(3, sb::NavKind::walk)},
      {link(0, sb::NavKind::walk)}};
  for (const auto& ls : out) {
    sb::NavNode nd;
    nd.first_link = static_cast<int32_t>(g.links.size());
    for (const sb::NavLink& l : ls) g.links.push_back(l);
    nd.links = static_cast<int32_t>(ls.size());
    g.nodes.push_back(nd);
  }
  const std::vector<uint8_t> all(g.nodes.size(), 1);
  const std::vector<uint8_t> core = sb::nav_core(g, all);
  CHECK(core == (std::vector<uint8_t>{1, 1, 1, 0, 0, 0}));
  const std::vector<uint8_t> back = sb::nav_back(g, core);
  CHECK(back == (std::vector<uint8_t>{1, 1, 1, 0, 0, 1}));
  // The marked nodes alone: with 1 unmarked, 0 and 2 are parts of one node each.
  std::vector<uint8_t> some = all;
  some[1] = 0;
  const std::vector<uint8_t> split = sb::nav_core(g, some);
  int n = 0;
  for (const uint8_t c : split) n += c;
  CHECK(n == 2);  // the pocket 3, 4: the largest part left
  CHECK(split[3] == 1 && split[4] == 1);
}

TEST(an_elevator_has_a_stop_a_floor_and_each_button_sends_it_from_its_own_floor) {
  // Three floors 200 apart, the car built at the bottom (its box -135..-121, as r1m7's): an up
  // button beside its top at the bottom floor, a down and an up one at the middle floor, a down
  // one at the top, and an up one at the top that can send it nowhere.
  ge::shooterbots::NavMover m;
  m.rest = {0, 0, 0};
  const ge::shooterbots::ElevatorButton buttons[] = {{{-15, 229, -103}, {15, 231, -73}, false},
                                                     {{57, 289, 97}, {59, 319, 127}, true},
                                                     {{-59, 289, 97}, {-57, 319, 127}, false},
                                                     {{-15, 229, 297}, {15, 231, 327}, true},
                                                     {{-15, 229, 297}, {15, 231, 327}, false}};
  CHECK(ge::shooterbots::make_elevator(m, 3, 200, false, 0, -128, buttons));
  CHECK(m.stops.size() == 3 && m.stops[0].z == 0 && m.stops[1].z == 200 && m.stops[2].z == 400);
  CHECK(m.speed == 150);
  CHECK(m.calls.size() == 4);
  CHECK(m.calls[0].stop == 0 && m.calls[0].up);
  CHECK(m.calls[1].stop == 1 && !m.calls[1].up);
  CHECK(m.calls[2].stop == 1 && m.calls[2].up);
  CHECK(m.calls[3].stop == 2 && !m.calls[3].up);
  // Built at its top floor: the stops run down from where it stands.
  ge::shooterbots::NavMover top;
  top.rest = {0, 0, 400};
  CHECK(ge::shooterbots::make_elevator(top, 3, 200, true, 300, 272, buttons));
  CHECK(top.stops[0].z == 0 && top.stops[2].z == 400 && top.speed == 300);
  CHECK(top.calls.size() == 4);
  // No button: no elevator (a car nothing sends is an obstacle).
  ge::shooterbots::NavMover none;
  CHECK(!ge::shooterbots::make_elevator(none, 3, 200, false, 0, -128, {}));
  CHECK(none.stops.empty() && !ge::shooterbots::elevator(none));
}

TEST(a_crusher_that_rests_for_good_is_a_floor_there_shut_till_it_comes) {
  // r2m2's boulder: fired once, rolled down a ramp and into a pit, where it stays (its last
  // corner's wait -1) as the floor across the pit. A lift beside it (no `dmg`) stays a mover.
  sh::BrushModel bm;
  sb::NavMover boulder;
  boulder.ent = 7;
  boulder.model = &bm;
  boulder.rest = {0, 0, 0};
  boulder.stops = {{0, 0, 0}, {0, -400, -240}, {0, -580, -340}};
  boulder.end_stop = 2;
  boulder.dmg = 200;
  sb::NavMover lift = boulder;
  lift.ent = 8;
  lift.dmg = 0;
  std::vector<sb::NavMover> movers = {boulder, lift};
  sh::MoveWorld world;
  world.count = 1;
  std::vector<sb::NavBridge> bridges;
  CHECK(sb::nav_trap_floors(movers, world, bridges) == 1);
  CHECK(movers.size() == 1 && movers[0].ent == 8);              // the lift still rides
  CHECK(world.count == 2 && world.solids[1].origin.z == -340);  // the floor where it rests
  CHECK(bridges.size() == 1 && bridges[0].ent == 7 && bridges[0].out_at.y == -580 &&
        bridges[0].spawn.z == 0 && bridges[0].wait == 0);  // shut till it is there, for good
}

namespace {

sh::Brush solid_box(sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b;
  b.contents = sh::kContentsSolid;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

}  // namespace

TEST(a_stepping_stone_no_floor_walks_onto_is_jumped_onto_and_off) {
  // r1m2's raft in the lava: a floor south and one north, a pit 240 wide between them, and a raft
  // in its middle that bobs between level with the floors and sunk 200 under them. No floor walks
  // onto it at either stop, so the only way north is a jump onto it and a jump off.
  const std::vector<sh::Brush> brushes = {solid_box({-256, -512, -64}, {256, -120, 0}),
                                          solid_box({-256, 120, -64}, {256, 512, 0}),
                                          solid_box({-256, -120, -512}, {256, 120, -448}),
                                          solid_box({-256, -512, 256}, {256, 512, 320})};  // roof
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel world_model = map.model();
  sh::MoveWorld world;
  sb::map_world(world_model, world);
  const sh::ModelData raft_data = sh::build_brush_model({solid_box({-40, -40, -16}, {40, 40, 0})});
  const sh::BrushModel raft_model = raft_data.model();
  sb::NavMover raft;
  raft.ent = 9;
  raft.model = &raft_model;
  raft.absmin = raft_model.mins;
  raft.absmax = raft_model.maxs;
  raft.stops = {{0, 0, 0}, {0, 0, -200}};
  raft.stop_wait_s = {3, 0};
  raft.speed = 70;
  sb::NavGraph g;
  sb::build_nav(world, std::span<const sb::NavMover>(&raft, 1), sh::MoveSettings{},
                sb::NavSettings{}, g);
  ge::ai::Search search;
  const sb::NavRoute r =
      sb::nav_route(g, sb::nav_nearest(g, {0, -200, 24}), sb::nav_nearest(g, {0, 200, 24}), search);
  CHECK_MSG(!r.nodes.empty(), "no way north across the pit by the raft");
  int jumps_by_raft = 0;
  for (size_t i = 0; i + 1 < r.nodes.size(); i++)
    for (const sb::NavLink& l : links_of(g, r.nodes[i]))
      if (l.to == r.nodes[i + 1] && l.mover == raft.ent && l.kind == sb::NavKind::jump)
        jumps_by_raft++;
  CHECK_MSG(jumps_by_raft == 2,
            "the way north jumps " + std::to_string(jumps_by_raft) + " times by the raft, not 2");
}

TEST(a_platform_with_a_button_at_its_top_alone_is_ridden_down_and_never_up) {
  // ware1's lift to the yard: sent down by the button beside its top up there, nothing at the
  // bottom within reach of its rider sends it back up.
  const std::vector<sh::Brush> brushes = {
      solid_box({-256, -512, -264}, {256, 512, -200}),  // the yard
      solid_box({-256, -512, -200}, {256, -64, 0}),     // the floor over it
      solid_box({-256, -512, 256}, {256, 512, 320})};   // roof
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel world_model = map.model();
  sh::MoveWorld world;
  sb::map_world(world_model, world);
  const sh::ModelData car_data = sh::build_brush_model({solid_box({-64, -64, -16}, {64, 64, 0})});
  const sh::BrushModel car_model = car_data.model();
  const auto rides = [&](std::span<const sb::ElevatorButton> buttons, bool up) {
    sb::NavMover car;
    car.ent = 9;
    car.model = &car_model;
    car.absmin = car_model.mins;
    car.absmax = car_model.maxs;
    CHECK(sb::make_elevator(car, 2, 184, true, 100, -8, buttons));
    sb::NavGraph g;
    sb::build_nav(world, std::span<const sb::NavMover>(&car, 1), sh::MoveSettings{},
                  sb::NavSettings{}, g);
    int n = 0;
    for (size_t a = 0; a < g.nodes.size(); a++)
      for (const sb::NavLink& l : links_of(g, static_cast<int32_t>(a)))
        n += l.kind == sb::NavKind::ride && l.mover == car.ent && (l.stop == 1) == up ? 1 : 0;
    return n;
  };
  const sb::ElevatorButton top{{64, -16, 16}, {72, 16, 48}, true};
  const sb::ElevatorButton low{{64, -16, -168}, {72, 16, -136}, false};
  CHECK(rides(std::vector<sb::ElevatorButton>{top}, false) > 0);
  CHECK(rides(std::vector<sb::ElevatorButton>{top}, true) == 0);
  CHECK(rides(std::vector<sb::ElevatorButton>{top, low}, true) > 0);  // one at the bottom too
}

TEST(a_top_no_column_stands_well_on_is_ridden_from_its_edge_moved_in) {
  // e2m2's plat, 62 across, with its one column 10 from its edge.
  sb::NavGraph g;
  g.nodes.resize(1);
  g.nodes[0].origin = {10, 31, 24};
  g.nodes[0].mover = 3;
  sb::NavMover plat;
  plat.ent = 3;
  plat.absmin = {0, 0, -16};
  plat.absmax = {62, 62, 0};
  float x = 10, y = 31;
  CHECK(sb::ride_column(g, plat, 1, x, y));
  CHECK(x >= 16 && x <= 46 && y == 31);
  // Another column stands whole on it: that one is ridden, the edge's is not.
  g.nodes.push_back(g.nodes[0]);
  g.nodes[1].origin = {31, 31, 24};
  x = 10, y = 31;
  CHECK(!sb::ride_column(g, plat, 2, x, y));
  x = 31, y = 31;
  CHECK(sb::ride_column(g, plat, 2, x, y) && x == 31 && y == 31);
}

TEST(a_plat_wider_than_its_hole_is_ridden_only_where_his_head_goes_through) {
  // e1m4's plat: the floor it rises through reaches in over its south edge. A ride stood there ends
  // at that floor's underside, and the plat goes back down with him.
  const std::vector<sh::Brush> brushes = {
      solid_box({-256, -256, -64}, {256, 256, 0}), solid_box({-256, -256, 200}, {256, -20, 216}),
      solid_box({-256, 64, 200}, {256, 256, 216}), solid_box({-256, -20, 200}, {-64, 64, 216}),
      solid_box({64, -20, 200}, {256, 64, 216}),   solid_box({-256, -256, 512}, {256, 256, 576})};
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel world_model = map.model();
  sh::MoveWorld world;
  sb::map_world(world_model, world);
  const sh::ModelData plat_data = sh::build_brush_model({solid_box({-64, -64, 0}, {64, 64, 8})});
  const sh::BrushModel plat_model = plat_data.model();
  sb::NavMover plat;
  plat.ent = 7;
  plat.model = &plat_model;
  plat.absmin = plat_model.mins;
  plat.absmax = plat_model.maxs;
  plat.travel = {0, 0, 208};
  plat.ride_s = 3;
  sb::NavGraph g;
  sb::build_nav(world, std::span<const sb::NavMover>(&plat, 1), sh::MoveSettings{},
                sb::NavSettings{}, g);
  int rides = 0;
  for (const sb::NavNode& n : g.nodes) {
    if (n.ride != plat.ent) continue;
    rides++;
    CHECK_MSG(n.origin.y - 16 >= -20,
              "a ride stands at y " + std::to_string(n.origin.y) + ", under the floor over it");
  }
  CHECK_MSG(rides > 0, "no ride up through the hole");
}

TEST(a_train_whose_stops_fall_between_the_columns_is_ridden) {
  // Two floors with a gap 400 wide and a slab that goes between them, its stops 269 apart: no
  // multiple of the columns' spacing, so no spot on its top at one stop is one at the other.
  const std::vector<sh::Brush> brushes = {solid_box({-256, -600, -64}, {256, -200, 0}),
                                          solid_box({-256, 200, -64}, {256, 600, 0}),
                                          solid_box({-256, -200, -512}, {256, 200, -448}),
                                          solid_box({-256, -600, 256}, {256, 600, 320})};
  const sh::ModelData map = sh::build_brush_model(brushes);
  sh::MoveWorld world;
  const sh::BrushModel world_model = map.model();
  sb::map_world(world_model, world);
  const sh::ModelData slab_data =
      sh::build_brush_model({solid_box({-64, -200, -16}, {64, -72, 0})});
  const sh::BrushModel slab_model = slab_data.model();
  sb::NavMover slab;
  slab.ent = 4;
  slab.model = &slab_model;
  slab.absmin = slab_model.mins;
  slab.absmax = slab_model.maxs;
  slab.stops = {{0, 0, 0}, {0, 269, 0}};
  slab.stop_wait_s = {3, 3};
  slab.speed = 100;
  sb::NavGraph g;
  sb::build_nav(world, std::span<const sb::NavMover>(&slab, 1), sh::MoveSettings{},
                sb::NavSettings{}, g);
  int rides = 0;
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (g.nodes[n].mover == slab.ent)
      for (const sb::NavLink& l : links_of(g, static_cast<int32_t>(n)))
        if (l.kind == sb::NavKind::ride) {
          rides++;
          CHECK(std::fabs(node(g, l.to).origin.x - g.nodes[n].origin.x) < 24);
        }
  CHECK_MSG(rides > 0, "no ride between the train's two stops");
}

TEST(a_plate_as_wide_as_he_is_has_its_middle_to_stand_on) {
  // fact1's plates between two floors: 34 across, so no column of the grid stands clear of both
  // its sides, and it was no floor at all.
  const std::vector<sh::Brush> brushes = {solid_box({-256, -600, -64}, {256, -200, 0}),
                                          solid_box({-256, 200, -64}, {256, 600, 0}),
                                          solid_box({-256, -200, -512}, {256, 200, -448}),
                                          solid_box({-256, -600, 256}, {256, 600, 320})};
  const sh::ModelData map = sh::build_brush_model(brushes);
  sh::MoveWorld world;
  const sh::BrushModel world_model = map.model();
  sb::map_world(world_model, world);
  const sh::ModelData plate_data =
      sh::build_brush_model({solid_box({-13, -199, -16}, {21, 199, 0})});
  const sh::BrushModel plate_model = plate_data.model();
  sb::NavMover plate;
  plate.ent = 4;
  plate.model = &plate_model;
  plate.absmin = plate_model.mins;
  plate.absmax = plate_model.maxs;
  plate.stops = {{0, 0, 0}, {0, 0, 128}};
  plate.stop_wait_s = {3, 3};
  plate.speed = 100;
  sb::NavGraph g;
  sb::build_nav(world, std::span<const sb::NavMover>(&plate, 1), sh::MoveSettings{},
                sb::NavSettings{}, g);
  const auto on = std::find_if(g.nodes.begin(), g.nodes.end(),
                               [&](const sb::NavNode& n) { return n.mover == plate.ent; });
  CHECK_MSG(on != g.nodes.end(), "read `middle` in nav.cpp: no node on the narrow plate");
  if (on != g.nodes.end()) CHECK(std::fabs(on->origin.x - 4) <= 1.5f);
}

namespace {

// Two floors and a pit 200 deep between them, `gap` across, with `more` in it.
struct Pit {
  sh::ModelData data;
  sh::BrushModel model;
  sh::MoveWorld world;
  Pit(float gap, const std::vector<sh::Brush>& more) {
    std::vector<sh::Brush> all = {solid_box({-512, -160, -264}, {0, 160, 0}),
                                  solid_box({gap, -160, -264}, {gap + 512, 160, 0}),
                                  solid_box({-512, -160, -264}, {gap + 512, 160, -200}),
                                  solid_box({-512, -160, 256}, {gap + 512, 160, 320})};
    all.insert(all.end(), more.begin(), more.end());
    data = sh::build_brush_model(all);
    model = data.model();
    sb::map_world(model, world);
  }
};

// A jump link east over the pit from its west rim, on the line y = `y`.
sb::NavGraph leap(float gap, float y) {
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {-16, y, 24};
  g.nodes[1].origin = {gap + 48, y, 24};
  g.nodes[0].links = 1;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::jump;
  l.time_s = 1;
  g.links.push_back(l);
  return g;
}

}  // namespace

TEST(a_jump_over_a_pit_with_a_wall_a_few_units_from_its_way_is_tight) {
  const Pit pit(128, {solid_box({40, 20, -200}, {88, 160, 256})});  // a pillar beside the way
  sb::NavGraph by = leap(128, 0), clear = leap(128, -60);
  CHECK(sb::nav_mark_tight_jumps(pit.world, by) == 1 && by.links[0].tight);
  CHECK(sb::nav_mark_tight_jumps(pit.world, clear) == 0 && !clear.links[0].tight);
  // Its time stays; who minds it pays for it.
  sb::NavJumper jumper;
  jumper.tight_s = 1.5f;
  CHECK(jumper.cost_s(by.links[0]) == jumper.cost_s(clear.links[0]) + 1.5f);
}

// waste3's slime tank, drained before he comes: its floor is still the slime's, and only its nodes
// say so.
TEST(the_floor_of_a_drained_tank_is_known_for_harm_by_the_node_nearest) {
  sb::NavGraph g;
  g.set.spacing = 32;
  g.lo = {0, 0, 0};
  g.cols = 2;
  g.rows = 1;
  g.nodes.resize(2);
  g.nodes[0].origin = {16, 16, 24};
  g.nodes[1].origin = {48, 16, 24};
  g.col_first = {0, 1};
  g.col_n = {1, 1};
  g.harm = {1, 0};
  CHECK(sb::nav_harm_floor(g, {18, 16, 20}));
  CHECK(!sb::nav_harm_floor(g, {46, 16, 20}));  // the dry floor beside it
  CHECK(!sb::nav_harm_floor(g, {18, 16, 90}));  // a ledge over it
  g.harm.clear();                               // no harm marked on the map
  CHECK(!sb::nav_harm_floor(g, {18, 16, 20}));
}

// fact2's two plates, round and round a shaft past a hall: neither end of the round is a floor.
TEST(a_platform_that_never_waits_stops_for_the_nav_at_the_floors_it_passes) {
  const sh::ModelData plate_data = sh::build_brush_model({solid_box({-40, -40, -16}, {40, 40, 0})});
  const sh::BrushModel plate_model = plate_data.model();
  sb::NavMover plate;
  plate.ent = 9;
  plate.model = &plate_model;
  plate.absmin = plate_model.mins;
  plate.absmax = plate_model.maxs;
  plate.stops = {{0, 0, 0}, {0, 0, 200}, {200, 0, 200}, {200, 0, 0}};
  plate.stop_wait_s = {0, 0, 0, 0};
  plate.speed = 70;
  // The hall's floor at 100 beside the way up, one node of it on a slope a little higher, and a
  // floor too far off to step from.
  std::vector<sb::NavNode> nodes(4);
  nodes[0].origin = {-64, 0, 124};
  nodes[1].origin = {-64, 32, 124};
  nodes[2].origin = {-64, -32, 136};
  nodes[3].origin = {-200, 0, 60};
  sb::NavMover waits = plate;
  sb::nav_pass_floors(plate, nodes);
  CHECK(plate.stops.size() == 5);
  CHECK(plate.stops[1].z == 100 && plate.stops[1].x == 0);  // where most of the hall lies
  CHECK(plate.stop_wait_s.size() == 5);
  waits.stop_wait_s[1] = 3;  // one that waits somewhere is ridden from there
  sb::nav_pass_floors(waits, nodes);
  CHECK(waits.stops.size() == 4);
}

TEST(a_lift_flush_with_its_hall_is_ridden_off_its_top_and_not_from_under_it) {
  // e3m4's last: its slab 18 thick, nine units clear of the bed of a pit 48 deep.
  const sh::BrushModel slab;
  std::vector<sb::NavMover> movers(2);
  sb::NavMover& lift = movers[0];
  lift.ent = 157;
  lift.model = &slab;
  lift.absmin = {128, -1792, -273};
  lift.absmax = {320, -1632, -255};
  CHECK(!sb::ride_under(movers, lift, {208, -1680, -232}));  // on its top
  CHECK(!sb::ride_under(movers, lift, {208, -1680, -280}));  // the pit's bed: no room under it
  CHECK(sb::ride_under(movers, lift, {208, -1680, -320}));   // clear under it
  movers[1] = lift;  // another lift in the shaft below it: that one's top is stood on there
  movers[1].ent = 158;
  movers[1].absmin.z -= 40;
  movers[1].absmax.z -= 40;
  CHECK(sb::ride_under(movers, lift, {208, -1680, -280}));
  // In from the edge his box reaches over, off the shaft's wall; left where he stands clear.
  float x = 208, y = -1648;
  CHECK(sb::ride_inward(lift, x, y));
  CHECK(x == 208 && y == -1652);
  CHECK(!sb::ride_inward(lift, x, y));
}
