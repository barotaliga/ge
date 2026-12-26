// THE WAY OUT OF THE WATER: a pool beside a ledge whose top is a node the field leads to. Every
// wet cell of the pool has a way out; following `swim_next` from the pool's far deep corner ends
// on the ledge's node; a point in the solid ground or in the dry air
// above the ledge is in no wet cell; and the field is the same twice. A Quake II swimmer climbs a
// bank 16 over the water (it floats higher, and rises to the surface first); read at Quake's water
// heights, it never does. Water that runs up a well is no way down it.
//
// ge:summary Tests: the swim field over a pool: every wet cell leads out, the way ends at the exit
// ge:keywords test swim water pool build_swim swim_next swim_wet flow-field exit current well
// ge:skill shooter testing
#include <algorithm>
#include <string>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/swim.hpp"
#include "bot/runs/pilot_run.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/brush_hull.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace pr = shooters_edge::bots;

namespace {

sh::Brush box(int contents, sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b;
  b.contents = contents;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

// The ground (x < 200, its top at z 0), the pool's floor (x >= 200, at z -256) and the water in
// the pool up to 8 under the ground's top: low enough a swimmer's water jump takes him over the
// edge (an exit is proven by the move; 40 under, no one climbs out).
struct Pool {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  explicit Pool(float lip = 8) {
    const std::vector<sh::Brush> brushes = {
        box(sh::kContentsSolid, {-512, -512, -320}, {200, 512, 0}),
        box(sh::kContentsSolid, {200, -512, -320}, {1024, 512, -256}),
        box(sh::kContentsWater, {200, -512, -256}, {1024, 512, -lip})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.count = 1;
    g.lo = {-512, -512, -320};
    g.hi = {1024, 512, 256};
    sb::NavNode ledge;
    ledge.origin = {170, 0, 24};  // standing on the ground at its edge
    g.nodes.push_back(ledge);
  }
};

const Pool& pool() {
  static const Pool p;
  return p;
}

}  // namespace

TEST(every_wet_cell_of_a_pool_has_a_way_out) {
  sb::SwimField f;
  const uint8_t exits[1] = {1};
  sb::build_swim(pool().world, pool().g, exits, sb::SwimSettings{}, f);
  CHECK(f.wet > 100);
  CHECK_MSG(f.leading == f.wet, "a wet cell of an open pool has no way out");
  CHECK(sb::swim_wet(f, {600, 0, -150}));
  CHECK(!sb::swim_wet(f, {0, 0, -150}));  // inside the ground
  CHECK(!sb::swim_wet(f, {0, 0, 100}));   // the air over it
}

TEST(the_way_out_ends_on_the_exit) {
  sb::SwimField f;
  const uint8_t exits[1] = {1};
  sb::build_swim(pool().world, pool().g, exits, sb::SwimSettings{}, f);
  sh::Vec3f p{1000, 480, -230}, to;
  bool out = false;
  for (int step = 0; step < 200 && !out; step++) {
    CHECK_MSG(sb::swim_next(f, pool().g, p, to), "lost the way at step " + std::to_string(step));
    out = to == pool().g.nodes[0].origin;
    p = to;
  }
  CHECK_MSG(out, "the way never reached the ledge");
}

TEST(no_exit_no_way) {
  sb::SwimField f;
  const uint8_t exits[1] = {0};
  sb::build_swim(pool().world, pool().g, exits, sb::SwimSettings{}, f);
  sh::Vec3f to;
  CHECK(f.wet > 100 && f.leading == 0);
  CHECK(!sb::swim_next(f, pool().g, {600, 0, -150}, to));
}

// A box of more cells than are worth looking through gets no field at once, and an empty field is
// dry everywhere.
TEST(a_map_past_the_most_cells_gets_no_field) {
  sb::NavGraph g = pool().g;
  g.lo = {-10000, -10000, -2200};
  g.hi = {10000, 10000, 2200};
  sb::SwimField f;
  const uint8_t exits[1] = {1};
  sb::build_swim(pool().world, g, exits, sb::SwimSettings{}, f);
  CHECK(f.wet == 0 && f.next.empty() && f.wet_cells.empty());
  CHECK(!sb::swim_wet(f, {600, 0, -150}));
  sh::Vec3f to;
  CHECK(!sb::swim_next(f, g, {600, 0, -150}, to));
}

TEST(a_field_is_built_the_same_twice) {
  sb::SwimField a, b;
  const uint8_t exits[1] = {1};
  sb::build_swim(pool().world, pool().g, exits, sb::SwimSettings{}, a);
  sb::build_swim(pool().world, pool().g, exits, sb::SwimSettings{}, b);
  CHECK(a.next == b.next && a.exit_node == b.exit_node && a.steps == b.steps);
}

TEST(the_water_is_part_of_the_graph) {
  const Pool& p = pool();
  sb::NavGraph g = p.g;
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  const sb::SwimNavCounts c = sb::nav_add_swim(p.world, g, wet_floor);
  CHECK_MSG(c.cells > 100, "the pool has " + std::to_string(c.cells) + " swim nodes");
  CHECK_MSG(c.exits == 1, "the ledge has " + std::to_string(c.exits) + " climbs out, not one");
  // From the pool's far deep corner to the ledge: swum, then climbed out.
  const int32_t deep = sb::nav_nearest(g, {900, 400, -150});
  CHECK(deep >= g.swim_first);
  ge::ai::Search search;
  const sb::NavRoute r = sb::nav_route(g, deep, 0, search);
  CHECK_MSG(!r.nodes.empty(), "no route out of the pool's far corner onto the ledge");
  for (size_t k = 0; k + 1 < r.nodes.size(); k++) {
    const sb::NavNode& n = g.nodes[static_cast<size_t>(r.nodes[k])];
    bool swim = false;
    for (int32_t q = 0; q < n.links; q++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(q)];
      swim = swim || (l.to == r.nodes[k + 1] && l.kind == sb::NavKind::swim);
    }
    CHECK_MSG(swim, "a link of the way out of the water is not a swim");
  }
  // And back in off the ledge.
  CHECK_MSG(!sb::nav_route(g, 0, deep, search).nodes.empty(), "no way off the ledge into the pool");
}

TEST(deep_water_beside_a_shallow_floor_is_climbed_out_of_onto_it) {
  // The ledge under 4 of water: too shallow to swim in, so it is the deep pool's edge as dry
  // ground is.
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -320}, {200, 512, 0}),
      box(sh::kContentsSolid, {200, -512, -320}, {1024, 512, -256}),
      box(sh::kContentsWater, {200, -512, -256}, {1024, 512, 4}),
      box(sh::kContentsWater, {-512, -512, 0}, {200, 512, 4})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g = pool().g;
  const sb::SwimNavCounts c = sb::nav_add_swim(world, g, std::vector<uint8_t>(g.nodes.size(), 1));
  CHECK_MSG(c.exits == 1,
            "the shallow floor has " + std::to_string(c.exits) + " climbs out, not one");
  const int32_t deep = sb::nav_nearest(g, {900, 400, -150});
  CHECK(deep >= g.swim_first);
  ge::ai::Search search;
  CHECK_MSG(!sb::nav_route(g, deep, 0, search).nodes.empty(),
            "no route out of the deep water onto the shallow floor beside it");
}

// A swimmer floating at the top of the water, far from the bank: his own cell's centre is out of
// the water (no swim node), and no node lies within reach up or down, yet the swim node under him
// is where he plans from (e2m1's courtyard pool: 13 minutes at its top with no plan, the way out
// under water).
TEST(a_swimmer_at_the_top_of_the_water_plans_from_the_swim_node_under_him) {
  const Pool p(20);  // the water's top at z -20: the cells' centres at -16 lie out of it
  sb::NavGraph g = p.g;
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  sb::nav_add_swim(p.world, g, wet_floor);
  for (const float z : {-30.f, -24.f, -18.f, -12.f}) {
    const int32_t at = sb::nav_nearest(g, {900, 400, z});
    CHECK_MSG(at >= g.swim_first,
              "a swimmer floating at z " + std::to_string(z) +
                  " found no node to plan from (nav_nearest's cells under him)");
    if (at < 0) continue;
    ge::ai::Search search;
    CHECK_MSG(!sb::nav_route(g, at, 0, search).nodes.empty(),
              "no route out of the pool from the top of the water at z " + std::to_string(z));
  }
}

// A bank 20 over the water: Quake's water jump (24 ahead, solid 8 up, open 32 up) climbs it,
// Quake II's (30 ahead, solid 4 up, open 20 up, 350 up) cannot, so a swim under Quake II's move
// proves no climb out there and plans its way out elsewhere (base1's river: he jumped at such a
// bank for minutes).
// A bank 20 over the water: Quake's water jump (24 ahead, solid 8 up, open 32 up) climbs it,
// Quake II's (30 ahead, solid 4 up, open 20 up, 350 up) cannot, so a swim under Quake II's move
// proves no climb out there and plans its way out elsewhere (base1's river: he jumped at such a
// bank for minutes).
TEST(a_bank_too_high_for_the_games_water_jump_is_no_way_out) {
  const Pool high(20);
  sb::NavGraph quake = high.g, quake2 = high.g;
  const std::vector<uint8_t> wet_floor(high.g.nodes.size(), 0);
  sb::SwimNavSettings q2;
  q2.move.swimscale = 0.5;
  q2.move.waterjump = 350;
  q2.move.waterjump_reach = 30;
  q2.move.waterjump_lip = 4;
  q2.move.waterjump_open = 20;
  const sb::SwimNavCounts a = sb::nav_add_swim(high.world, quake, wet_floor);
  const sb::SwimNavCounts b = sb::nav_add_swim(high.world, quake2, wet_floor, q2);
  CHECK_MSG(a.exits == 1,
            "Quake's move climbs " + std::to_string(a.exits) + " times out, not once");
  CHECK_MSG(b.exits == 0,
            "Quake II's move climbs " + std::to_string(b.exits) + " times out, not never");
  // The same lip a little lower is one Quake II's water jump does clear.
  const Pool low(12);
  sb::NavGraph g = low.g;
  CHECK_MSG(sb::nav_add_swim(low.world, g, wet_floor, q2).exits == 1,
            "Quake II's move should climb a bank 12 over the water");
}

// hangar2's sewer: water to the waist, too shallow for a swim cell, under a bank no step or jump
// from its floor gets up. The floor's own node is where the climb out starts.
TEST(a_shallow_is_climbed_out_of_from_its_floor) {
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -320}, {200, 512, 0}),
      box(sh::kContentsSolid, {200, -512, -320}, {1024, 512, -64}),
      box(sh::kContentsWater, {200, -512, -64}, {1024, 512, -12})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g = pool().g;
  g.lo.z = -316;  // the cells' centres at -44 (in the floor) and -12 (out of the water)
  sb::NavNode floor;
  floor.origin = {224, 0, -40};
  g.nodes.push_back(floor);
  sb::SwimNavSettings q2;
  q2.move.swimscale = 0.5;
  q2.move.waterjump = 350;
  q2.move.waterjump_reach = 30;
  q2.move.waterjump_lip = 4;
  q2.move.waterjump_open = 20;
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  sb::nav_add_swim(world, g, wet_floor, q2);
  ge::ai::Search search;
  CHECK_MSG(!sb::nav_route(g, 1, 0, search).nodes.empty(),
            "no way up out of the shallow from its floor");
}

// A graph over a sham box (a map that gives its world 99999 every way) gets no swim grid rather
// than one past memory.
TEST(a_sham_world_box_gets_no_swim_grid) {
  sb::NavGraph g = pool().g;
  g.lo = {-99999, -99999, -99999};
  g.hi = {99999, 99999, 99999};
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  const sb::SwimNavCounts c = sb::nav_add_swim(pool().world, g, wet_floor);
  CHECK(c.cells == 0);
}

// A ledge at the top of a water shaft narrower than a cell and between two columns of them (e1m4's
// secret over the flooded hall): in by the shaft all the same, down into the hall under it.
TEST(a_shaft_narrower_than_a_cell_is_dropped_down) {
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -320}, {512, 512, -256}),
      box(sh::kContentsSolid, {-256, -512, -160}, {0, 512, 0}),  // open to the air west of it
      box(sh::kContentsSolid, {0, -512, -160}, {512, -28, 256}),
      box(sh::kContentsSolid, {0, 28, -160}, {512, 512, 256}),
      box(sh::kContentsSolid, {64, -28, -160}, {512, 28, 256}),
      box(sh::kContentsWater, {-512, -512, -256}, {512, 512, -92})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g;
  g.lo = {-512, -512, -320};
  g.hi = {512, 512, 256};
  sb::NavNode ledge;
  ledge.origin = {-20, 0, 24};
  g.nodes.push_back(ledge);
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  const sb::SwimNavCounts c = sb::nav_add_swim(world, g, wet_floor);
  CHECK_MSG(c.falls > 0, "nothing leads off the ledge down the shaft: exits " +
                             std::to_string(c.exits) + ", proofs " + std::to_string(c.proofs));
}

// Water hanging over a room (a well whose water stops over the room under it, r2m3's way to its
// lower floor): its bottom cells sink out of it onto the floor under them, so the floor is on a
// route from the water.
TEST(water_over_open_air_is_left_by_sinking_out_of_its_bottom) {
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -320}, {512, 512, -256}),
      box(sh::kContentsWater, {-96, -96, -64}, {96, 96, 128})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g;
  g.lo = {-512, -512, -320};
  g.hi = {512, 512, 256};
  g.cols = g.rows = 32;  // 32 units a column
  g.col_first.assign(size_t{32} * 32, 0);
  g.col_n.assign(size_t{32} * 32, 0);
  sb::NavNode floor;
  floor.origin = {0, 0, -232};  // standing on the room's floor under the water's middle
  floor.col = floor.row = 16;
  g.nodes.push_back(floor);
  g.col_n[16 * 32 + 16] = 1;
  const std::vector<uint8_t> wet_floor(g.nodes.size(), 0);
  const sb::SwimNavCounts c = sb::nav_add_swim(world, g, wet_floor);
  CHECK_MSG(c.sinks > 0, "no bottom cell of the hanging water sinks out onto the floor");
  const int32_t wet = sb::nav_nearest(g, {0, 0, 64});
  CHECK(wet >= g.swim_first);
  ge::ai::Search search;
  CHECK_MSG(!sb::nav_route(g, wet, 0, search).nodes.empty(),
            "no route out of the hanging water down onto the floor under it");
}

TEST(a_well_is_swum_down_to_its_floor) {
  // A water well 96 across and 192 deep in the ground, the way to its floor straight down from
  // the dry edge: the run's sense tells the pilot it is in the water (unset, it walked "into the
  // water" for 20 s, sinking), and it swims down to the floor in about a second.
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -256}, {512, 512, -192}),
      box(sh::kContentsSolid, {-512, -512, -192}, {-48, 512, 0}),
      box(sh::kContentsSolid, {48, -512, -192}, {512, 512, 0}),
      box(sh::kContentsSolid, {-48, -512, -192}, {48, -48, 0}),
      box(sh::kContentsSolid, {-48, 48, -192}, {48, 512, 0}),
      box(sh::kContentsWater, {-48, -48, -192}, {48, 48, -8})};
  sh::HullData point = sh::build_point_hull(brushes);
  sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -256};
  world.solids[0].maxs = {512, 512, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  std::vector<uint8_t> wet(g.nodes.size(), 0);  // the well's floor under its water
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    wet[n] = sh::water_contents(world, {o.x, o.y, o.z - 10}) == sh::kContentsWater ? 1 : 0;
  }
  sb::nav_add_swim(world, g, wet);
  const pr::RunResult r =
      pr::run_route(world, g, {-112, 0, 24}, {0, 0, -168}, sb::PilotHands::none, 1);
  CHECK_MSG(r.arrived, "the well's floor was not reached (" + std::to_string(r.time_s) +
                           " s, a route of " + std::to_string(r.route.size()) + " nodes)");
  CHECK_MSG(r.time_s < 4, "the well took " + std::to_string(r.time_s) + " s to swim down");
}

// Quake II's bank (q2dm1's railgun pool: the water 16 under the floor it climbs onto). Its water
// levels read at its own heights, a swimmer rising to the surface jumps out within two seconds;
// read at Quake's, it floats five units too low for its water jump and stays in.
TEST(a_quake_ii_swimmer_climbs_out_onto_a_bank_over_the_water) {
  const Pool p(16);
  const auto climbs = [&](float waist) {
    sh::MoveSettings set = sb::q2_nav_move(0);
    set.water_waist = waist;
    sh::MoveState s;
    s.origin = {260, 0, -60};
    const sh::Vec3f bank{170, 0, 24};
    for (int i = 0; i < 160; i++) {
      sh::run_command(s, sb::swim_out(s, bank, 13, &set), set, p.world);
      if (s.origin.x < 200 && s.origin.z > 20 && s.waterlevel == 0) return true;
    }
    return false;
  };
  CHECK_MSG(climbs(-1), "a Quake II swimmer stayed in the pool under a bank 16 over the water");
  CHECK_MSG(!climbs(4), "read at Quake's water heights, the swimmer climbed out all the same");
}

TEST(a_fall_into_water_reaches_the_cell_it_is_linked_to) {
  // A high ledge over a deep pool with a shelf just under the surface beside it: the column
  // under the shelf has its top wet cell far down. A walk off the ledge lands on the shelf,
  // waist deep, over that cell but 200 units above it; linked as "in" (it was), the swim from
  // the surface down cost more than climbing out and dropping in again, and bots went round.
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -512, -384}, {512, 512, -320}),
      box(sh::kContentsSolid, {-512, -512, -320}, {-48, 512, 128}),
      box(sh::kContentsSolid, {48, -512, -320}, {512, 512, 128}),
      box(sh::kContentsSolid, {-48, -512, -320}, {48, -48, 128}),
      box(sh::kContentsSolid, {-48, 48, -320}, {48, 512, 128}),
      box(sh::kContentsSolid, {0, -48, -160}, {48, 48, -32}),
      box(sh::kContentsWater, {-48, -48, -320}, {48, 48, 8})};
  sh::HullData point = sh::build_point_hull(brushes);
  sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -384};
  world.solids[0].maxs = {512, 512, 256};
  world.count = 1;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  std::vector<uint8_t> wet(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    wet[n] = sh::water_contents(world, {o.x, o.y, o.z - 10}) == sh::kContentsWater ? 1 : 0;
  }
  const sb::SwimNavCounts c = sb::nav_add_swim(world, g, wet);
  CHECK_MSG(c.falls > 0, "no walk off the ledge into the pool was proven");
  int deep = 0;
  for (int32_t a = 0; a < g.swim_first; a++) {
    const sb::NavNode& n = g.nodes[static_cast<size_t>(a)];
    if (n.wet) continue;  // the pool's floor, under the water
    for (int32_t l = n.first_link; l < n.first_link + n.links; l++) {
      const sb::NavLink& k = g.links[static_cast<size_t>(l)];
      if (k.to >= g.swim_first && g.nodes[static_cast<size_t>(k.to)].origin.z < -100) deep++;
    }
  }
  CHECK_MSG(deep == 0,
            std::to_string(deep) +
                " links off the dry ground land in cells far under where the fall stops");
}

// Two shafts of water, open to the air at their tops, joined at the bottom by a flooded way
// `length` long: a way a breath swims (up to twice `breath_reach`) is on the graph, a longer one
// (ctf1's between the bases, 2500 under, drowned the bots) is not.
bool flooded_way_swum(float length, sb::SwimNavCounts& c) {
  const float h = length * 0.5f;
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-h - 512, -256, -384}, {h + 512, 256, -320}),
      box(sh::kContentsSolid, {-h - 512, -256, -320}, {-h - 96, 256, 256}),
      box(sh::kContentsSolid, {h + 96, -256, -320}, {h + 512, 256, 256}),
      box(sh::kContentsSolid, {-h - 96, -256, -320}, {h + 96, -48, 256}),
      box(sh::kContentsSolid, {-h - 96, 48, -320}, {h + 96, 256, 256}),
      box(sh::kContentsSolid, {-h, -48, -192}, {h, 48, 256}),
      box(sh::kContentsWater, {-h - 96, -48, -320}, {-h, 48, 0}),
      box(sh::kContentsWater, {h, -48, -320}, {h + 96, 48, 0}),
      box(sh::kContentsWater, {-h, -48, -320}, {h, 48, -192})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g;
  g.lo = {-h - 512, -256, -384};
  g.hi = {h + 512, 256, 256};
  c = sb::nav_add_swim(world, g, {});
  const int32_t a = sb::nav_nearest(g, {-h - 48, 0, -24});
  const int32_t b = sb::nav_nearest(g, {h + 48, 0, -24});
  ge::ai::Search search;
  return a >= 0 && b >= 0 && a != b && !sb::nav_route(g, a, b, search).nodes.empty();
}

TEST(no_way_under_water_is_longer_than_a_breath) {
  sb::SwimNavCounts c;
  CHECK_MSG(flooded_way_swum(200, c), "a flooded way of 200 is not swum");
  CHECK(c.breathless == 0);
  // 1200 across under shafts 320 deep: its middle too far from air for a breath.
  CHECK_MSG(!flooded_way_swum(1200, c), "a flooded way of 1200 (no air on it) is on the graph");
  CHECK(c.breathless > 0);
}

TEST(a_tunnel_mouth_lower_than_a_cell_is_swum_through) {
  // A pool open to the air and a sunk room beside it with none, joined by a way whose floor and
  // ceiling both fall between the grid's cells: a box fits it, a cell's middle never does.
  const std::vector<sh::Brush> brushes = {
      box(sh::kContentsSolid, {-512, -256, -384}, {512, 256, -256}),
      box(sh::kContentsSolid, {-512, -256, -256}, {-256, 256, 256}),
      box(sh::kContentsSolid, {256, -256, -256}, {512, 256, 256}),
      box(sh::kContentsSolid, {-256, -256, -256}, {256, -96, 256}),
      box(sh::kContentsSolid, {-256, 96, -256}, {256, 256, 256}),
      box(sh::kContentsSolid, {-24, -96, -256}, {24, 96, -167}),  // the way's floor
      box(sh::kContentsSolid, {-24, -96, -102}, {24, 96, 256}),   // its ceiling, 65 over it
      box(sh::kContentsSolid, {24, -96, -64}, {256, 96, 256}),    // the sunk room's lid
      box(sh::kContentsWater, {-256, -96, -256}, {-24, 96, 0}),
      box(sh::kContentsWater, {-24, -96, -167}, {24, 96, -102}),
      box(sh::kContentsWater, {24, -96, -256}, {256, 96, -64})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.count = 1;
  sb::NavGraph g;
  g.lo = {-512, -256, -384};
  g.hi = {512, 256, 256};
  const sb::SwimNavCounts c = sb::nav_add_swim(world, g, {});
  CHECK_MSG(c.slots > 0, "no cell in the low way between the pool and the room");
  const int32_t open = sb::nav_nearest(g, {-150, 0, -100});
  const int32_t sunk = sb::nav_nearest(g, {150, 0, -140});
  ge::ai::Search search;
  CHECK_MSG(open >= 0 && sunk >= 0 && !sb::nav_route(g, open, sunk, search).nodes.empty(),
            "no swim from the pool into the sunk room");
}

TEST(a_climb_out_shut_by_a_railing_that_sinks_is_one_in_the_world_with_it_down) {
  const Pool& p = pool();
  // A railing along the pool's edge, standing: no climb out onto the ledge.
  const std::vector<sh::Brush> rail = {box(sh::kContentsSolid, {180, -512, -8}, {199, 512, 120})};
  const sh::HullData rail_point = sh::build_point_hull(rail);
  const sh::HullData rail_clip = sh::build_box_hull(rail, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld up = p.world;
  up.solids[1].point_hull = rail_point.hull();
  up.solids[1].clip_hull = rail_clip.hull();
  up.solids[1].mins = {180, -512, -8};
  up.solids[1].maxs = {199, 512, 120};
  up.count = 2;
  const std::vector<uint8_t> wet_floor(p.g.nodes.size(), 0);
  sb::NavGraph g = p.g;
  CHECK(sb::nav_add_swim(up, g, wet_floor).exits == 0);
  sb::SwimNavSettings set;
  set.down = &p.world;
  g = p.g;
  CHECK(sb::nav_add_swim(up, g, wet_floor, set).exits == 1);
}

// A bank whose rim slopes down into the water, too high to climb: a swimmer bobbing under it comes
// as near the node over him as an arrival is let be, and is still in the water. No way out there.
TEST(a_bobbing_swimmer_under_a_bank_is_not_out_of_the_water) {
  const Pool p(40);
  sh::MoveSettings set = sb::q2_nav_move(0);
  const sh::Vec3f from{260, 0, -100};
  // The node hangs over the water beside the bank, 20 over where a swimmer floats.
  sh::MoveState s;
  s.origin = from;
  const sh::Vec3f over{236, 0, 0};
  float top = -1000;
  for (int i = 0; i < 160; i++) {
    sh::run_command(s, sb::swim_out(s, over, 13, &set), set, p.world);
    top = std::max(top, s.origin.z);
  }
  CHECK_MSG(sb::swim_out_time(p.world, set, from, {236, 0, top + 20}, 2) < 0,
            "bobbing under a node counts as standing on it (swim.cpp stands_out)");
  const Pool low(8);
  CHECK(sb::swim_out_time(low.world, set, {260, 0, -60}, {170, 0, 24}, 3) > 0);
}

TEST(a_well_that_runs_up_is_swum_up_and_across_but_not_down) {
  // city1's: he swam at its top with the down key held till the map's time was out.
  namespace br = ge::brush;
  const auto solid = [](float x0, float x1, float z0, float z1, int32_t contents) {
    const float lo[3] = {x0, -48, z0}, hi[3] = {x1, 48, z1};
    return br::box_brush(lo, hi, contents, "world/floor");
  };
  const auto links = [&](int32_t runs) {
    br::BrushWorld w;
    w.models.resize(1);
    w.models[0].push_back(solid(-64, 64, -272, -256, sh::kSqSolid));
    w.models[0].push_back(solid(-64, 64, -256, 0, sh::kSqWater | runs));
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map map;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    br::BrushTracer tracer(map);
    sh::MoveWorld world;
    world.solids[0] = sh::brushes_solid(tracer, 0, {}, {-64, -48, -272}, {64, 48, 0});
    world.count = 1;
    sb::NavGraph g;
    g.lo = {-64, -48, -272};
    g.hi = {64, 48, 64};
    sb::nav_add_swim(world, g, {});
    struct {
      int up = 0, down = 0, level = 0;
    } n;
    for (const sb::NavNode& a : g.nodes)
      for (int32_t k = a.first_link; k < a.first_link + a.links; k++) {
        const size_t to = static_cast<size_t>(g.links[static_cast<size_t>(k)].to);
        const float z = g.nodes[to].origin.z - a.origin.z;
        (z > 0 ? n.up : z < 0 ? n.down : n.level)++;
      }
    return n;
  };
  const auto still = links(0), rising = links(sh::kSqCurrentUp);
  CHECK(still.up > 0 && still.down == still.up && still.level > 0);
  CHECK(rising.down == 0 && rising.up == still.up && rising.level == still.level);
}

TEST(a_current_off_a_bank_keeps_a_swimmer_from_climbing_out_and_walking_the_floor_to_it) {
  // cool1's stepped pool: he swam at its bank for the rest of the map.
  namespace br = ge::brush;
  const auto solid = [](float x0, float x1, float z0, float z1, int32_t contents) {
    const float lo[3] = {x0, -48, z0}, hi[3] = {x1, 48, z1};
    return br::box_brush(lo, hi, contents, "world/floor");
  };
  struct Ways {
    int64_t exits = 0;
    int32_t to_bank = 0, from_bank = 0;  // the floor's walk links left
  };
  const auto ways = [&](int32_t runs) {
    br::BrushWorld w;
    w.models.resize(1);
    w.models[0].push_back(solid(-192, 96, -144, -128, sh::kSqSolid));
    w.models[0].push_back(solid(-192, -64, -128, 0, sh::kSqSolid));
    w.models[0].push_back(solid(-64, 96, -128, 0, sh::kSqWater | runs));
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map map;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    br::BrushTracer tracer(map);
    sh::MoveWorld world;
    world.solids[0] = sh::brushes_solid(tracer, 0, {}, {-192, -48, -144}, {96, 48, 0});
    world.count = 1;
    sb::NavGraph g;
    g.lo = {-192, -48, -144};
    g.hi = {96, 48, 96};
    // The bank's node, and two on the pool's floor walked both ways.
    const auto node = [&](sh::Vec3f at, int32_t to) {
      sb::NavNode n;
      n.origin = at;
      n.first_link = static_cast<int32_t>(g.links.size());
      if (to >= 0) {
        sb::NavLink l;
        l.to = to;
        l.time_s = 1;
        g.links.push_back(l);
        n.links = 1;
      }
      g.nodes.push_back(n);
    };
    node({-88, 0, 24}, -1);
    node({-32, 0, -104}, 2);
    node({32, 0, -104}, 1);
    const std::vector<uint8_t> wet_floor = {0, 1, 1};
    Ways out;
    out.exits = sb::nav_add_swim(world, g, wet_floor).exits;
    const auto walks = [&](const sb::NavNode& n) {
      int32_t of = 0;
      for (int32_t k = n.first_link; k < n.first_link + n.links; k++)
        of += g.links[static_cast<size_t>(k)].kind == sb::NavKind::walk;
      return of;
    };
    out.from_bank = walks(g.nodes[1]);
    out.to_bank = walks(g.nodes[2]);
    return out;
  };
  const Ways still = ways(0), off = ways(sh::kSqCurrent0);
  CHECK_MSG(still.exits == 1 && still.to_bank == 1 && still.from_bank == 1, "still water's ways");
  CHECK_MSG(off.exits == 0 && off.to_bank == 0 && off.from_bank == 1, "the current's ways");
}
