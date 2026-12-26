// THE BRINK: beside a pit of lava, a forward key over the lip is let go of, a run into it is
// braked and its jump let go of, a key along the lip or away from it is kept, and far from any
// harm nothing changes; the nav marks the walks along a lip and no other, and a walk whose side
// step falls into lava far below; a run off a stair's step whose flight lands in the lava is
// braked in the air (`fall`), and one that lands on a wide step left alone; a moving platform's
// top over the pit, passed in as it stands, is a floor to step onto.
//
// ge:summary Tests: the brink guard's keys by a lava pit, and the nav's brink links
// ge:keywords test brink brink_guard over_harm nav_mark_harm nav_harm_near lava-lip lava pit
// ge:keywords nav_close_harm stranded-lift hole steer_off_harm
// ge:keywords fall_into_harm stair-fall nav_hurt_at hurt_boxes dry-pit trigger_hurt
// ge:keywords nav_on_mover_top ferry moving-platform-floor nav_mark_beams beam way_round_lip
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "bot/brain/brink.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/client.hpp"
#include "shooter/hull.hpp"
#include "shooter/predict.hpp"
#include "shooter/usercmd.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
using ge::test::loop::Bench;
using ge::test::loop::box;

namespace {

// A floor at z 0 west of x 0 and east of x 512; between, a pit floored at -128 and lava to -64.
void pit(Bench& b) {
  sh::Brush lava = box({0, -1024, -128}, {512, 1024, -64});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({512, -1024, -64}, {1024, 1024, 0}),
           box({-1024, -1024, -192}, {1024, 1024, -128}), lava});
}

// A graph on a 32-unit grid over the bench's world holding `nodes` (each in its own column, in
// column order), those under the lava marked harm, and `links` (from, to) walks.
sb::NavGraph graph(std::vector<sh::Vec3f> nodes, const std::vector<std::pair<int, int>>& links) {
  sb::NavGraph g;
  g.lo = {-1024, -1024, -256};
  g.hi = {1024, 1024, 256};
  g.cols = g.rows = 64;
  const auto col = [&](sh::Vec3f o) {
    return static_cast<int32_t>((o.x - g.lo.x) / 32) * g.rows +
           static_cast<int32_t>((o.y - g.lo.y) / 32);
  };
  std::sort(nodes.begin(), nodes.end(), [&](sh::Vec3f a, sh::Vec3f c) { return col(a) < col(c); });
  const size_t columns = static_cast<size_t>(g.cols) * static_cast<size_t>(g.rows);
  g.col_first.assign(columns, 0);
  g.col_n.assign(columns, 0);
  for (const sh::Vec3f o : nodes) g.col_n[static_cast<size_t>(col(o))]++;
  int32_t at = 0;
  for (size_t c = 0; c < g.col_first.size(); c++) {
    g.col_first[c] = at;
    at += g.col_n[c];
  }
  std::vector<uint8_t> harm;
  for (const sh::Vec3f o : nodes) {
    sb::NavNode n;
    n.origin = o;
    n.first_link = static_cast<int32_t>(g.links.size());
    for (const auto& [a, to] : links)
      if (a == static_cast<int>(g.nodes.size())) {
        sb::NavLink l;
        l.to = to;
        g.links.push_back(l);
        n.links++;
      }
    g.nodes.push_back(n);
    harm.push_back(o.z < -64 ? 1 : 0);
  }
  sb::nav_mark_harm(g, harm);
  return g;
}

sh::MoveCmd keys(float yaw, float forward, float side) {
  sh::MoveCmd c;
  c.angles = {0, yaw, 0};
  c.forward = sh::quantize_axis(forward);
  c.side = sh::quantize_axis(side);
  c.buttons = sh::kButtonJump;
  return c;
}

}  // namespace

TEST(a_lift_that_stands_in_the_lava_keeps_its_steps_back_down_and_no_other_way_leads_in) {
  // Column order: 0 the clean floor, 1 the lava beside it, 2 the lava the lift rises from, 3 the
  // lift's top. Off the top, only the lava (e4m5's lift in the slime pool).
  sb::NavGraph g = graph({{-600, 0, 24}, {16, 0, -104}, {48, 0, -104}, {80, 0, 24}},
                         {{0, 1}, {1, 0}, {2, 3}, {3, 2}});
  const std::vector<uint8_t> harm{0, 1, 1, 0};
  g.nodes[3].ride = 7;
  sb::NavGraph lone = g;
  CHECK(sb::nav_close_harm(lone, harm) == 1);  // the clean floor's step in
  CHECK(lone.nodes[0].links == 0);
  CHECK_MSG(
      lone.nodes[3].links == 1,
      "the top of a lift out of the lava has no way off: read nav_close_harm in nav_harm.cpp");
  // Ridden from a clean floor as well, the top is a floor like any other: no way in.
  sb::NavLink up;
  up.to = 3;
  g.links[0] = up;
  CHECK(sb::nav_close_harm(g, harm) == 1);
  CHECK(g.nodes[3].links == 0);
}

TEST(a_key_over_the_lip_is_let_go_of_and_a_key_along_it_kept) {
  Bench b;
  pit(b);
  // Nodes in column order: the lip's two (x -16), the pit's floor (x 16, 48), one far west.
  const sb::NavGraph g =
      graph({{-16, -64, 24}, {-16, 64, 24}, {16, 0, -104}, {48, 0, -104}, {-600, 0, 24}}, {});
  const sh::Vec3f lip{-24, 0, 24};
  // Facing the pit (yaw 0, +x), forward full: let go of, and the jump too.
  sh::MoveCmd c = keys(0, 320, 0);
  const sb::BrinkGuard in = sb::brink_guard(b.sv, g, -1, lip, {}, c);
  CHECK(in.ways >= 1);
  CHECK(in.changed);
  CHECK(c.forward <= 0);
  CHECK((c.buttons & sh::kButtonJump) == 0);
  // The spot his way turns at, short of the pit, is stepped to with care; one over it is not.
  const sh::Vec3f corner{12, 0, 24}, over{36, 0, 24};
  c = keys(0, 320, 0);
  sb::brink_guard(b.sv, g, -1, {-16, 0, 24}, {}, c, false, {}, {.step_to = &corner});
  CHECK(c.forward > 0 && c.forward < 200);
  c = keys(0, 320, 0);
  sb::brink_guard(b.sv, g, -1, {0, 0, 24}, {}, c, false, {}, {.step_to = &over});
  CHECK(c.forward <= 0);
  // Along the lip (yaw 90, +y): the forward key kept, a side key into the pit (right is +x) let go.
  c = keys(90, 320, 320);
  sb::brink_guard(b.sv, g, -1, lip, {}, c);
  CHECK(c.forward == sh::quantize_axis(320));
  CHECK(c.side <= 0);
  // Away from it (yaw 180): kept.
  c = keys(180, 320, 0);
  sb::brink_guard(b.sv, g, -1, lip, {}, c);
  CHECK(c.forward == sh::quantize_axis(320));
}

TEST(a_hop_that_comes_down_in_the_pit_is_let_go_of_and_one_that_lands_dry_is_not) {
  // lab's button over the slime: a hop in a fight, 90 units from the lip, the keys toward it.
  Bench b;
  pit(b);
  const sb::NavGraph g =
      graph({{-48, 0, 24}, {-16, 0, 24}, {16, 0, -104}, {48, 0, -104}, {-600, 0, 24}}, {});
  const sh::Vec3f at{-60, 0, 24};
  const auto hops = [&](float yaw, sh::Vec3f velocity, bool hop) {
    sh::MoveCmd c = keys(yaw, 320, 0);
    c.buttons = sh::kButtonJump;
    sb::brink_guard(b.sv, g, -1, at, velocity, c, false, {}, {.hop = hop});
    return (c.buttons & sh::kButtonJump) != 0;
  };
  CHECK_MSG(!hops(0, {}, true),
            "a hop carried by the keys into the lava was pressed (hop_off_ledge in brink.cpp)");
  CHECK(hops(0, {}, false));  // a match's bot, whose hops nothing else holds here
  CHECK(hops(180, {}, true));
  CHECK(!hops(180, {200, 0, 0}, true));  // the run carries him in, whatever he presses
}

TEST(a_hop_that_slides_along_a_wall_into_the_pit_is_known_for_one) {
  // lab's button stands in a bay a stride wide, open over the slime: a hop across it meets the
  // bay's side and slides along it, out over the lip.
  Bench b;
  sh::Brush lava = box({0, -1024, -128}, {512, 1024, -64});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({-1024, -1024, -192}, {1024, 1024, -128}),
           lava, box({-1024, 24, 0}, {0, 1024, 256}), box({-1024, -1024, 0}, {0, -24, 256})});
  const sb::NavGraph g =
      graph({{-48, 0, 24}, {-16, 0, 24}, {16, 0, -104}, {48, 0, -104}, {-600, 0, 24}}, {});
  const sh::MoveCmd away = keys(180, 320, 0);
  CHECK_MSG(sb::hop_into_harm(b.sv, g, -1, {-60, 0, 24}, {200, 80, 0}, away),
            "a hop that slides along a wall into the lava was called dry (flies_over_harm in "
            "brink.cpp)");
  CHECK(!sb::hop_into_harm(b.sv, g, -1, {-60, 0, 24}, {-200, 80, 0}, away));
}

TEST(a_crack_his_way_leads_over_is_run_across_with_room_and_stepped_back_from_without) {
  // Two floors that meet at a corner over lava: 14 units of it on the line between them (yaw 45),
  // twice that a step beside it.
  Bench b;
  sh::Brush lava = box({-1024, -1024, -128}, {1024, 1024, -64});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 0, 0}), box({42, 42, -64}, {1024, 1024, 0}),
           box({-1024, -1024, -192}, {1024, 1024, -128}), lava});
  const sb::NavGraph g =
      graph({{-4, -4, 24}, {24, -8, -104}, {-8, 24, -104}, {24, 24, -104}, {40, 40, 24}}, {});
  const sh::Vec3f from{-4, -4, 24}, to{32, 32, 24};
  const sb::BrinkHand way{.way = {&from, &to, nullptr}};
  // Room for the speed before it: the forward key held over it.
  sh::MoveCmd c = keys(45, 320, 0);
  const sb::BrinkGuard run = sb::brink_guard(b.sv, g, -1, from, {}, c, false, {}, way);
  CHECK(run.crossing);
  CHECK(c.forward > 200);
  // Stood at its lip: back to where the way starts.
  c = keys(45, 320, 0);
  const sb::BrinkGuard lip = sb::brink_guard(b.sv, g, -1, {12, 12, 24}, {}, c, false, {}, way);
  CHECK(!lip.crossing);
  CHECK(c.forward < 0);
  // No way of his over it: a pit like any other.
  c = keys(45, 320, 0);
  CHECK(!sb::brink_guard(b.sv, g, -1, {12, 12, 24}, {}, c).crossing);
  CHECK(c.forward <= 0);
}

TEST(a_run_into_the_pit_is_braked_and_far_from_harm_nothing_changes) {
  Bench b;
  pit(b);
  const sb::NavGraph g = graph({{16, 0, -104}, {-600, 0, 24}}, {});
  // Running east at 320 from x -40, facing north and pressing nothing toward the pit: braked.
  sh::MoveCmd c = keys(90, 0, 0);
  const sb::BrinkGuard run = sb::brink_guard(b.sv, g, -1, {-40, 0, 24}, {320, 0, 0}, c);
  CHECK(run.run_in);
  CHECK(c.side < 0);  // the back of the run: west, the view's left
  // Far from the pit: no change at all, the jump kept.
  c = keys(0, 320, 0);
  const sb::BrinkGuard far = sb::brink_guard(b.sv, g, -1, {-600, 0, 24}, {320, 0, 0}, c);
  CHECK(!far.changed && far.ways == 0);
  CHECK(c.forward == sh::quantize_axis(320) && (c.buttons & sh::kButtonJump) != 0);
}

TEST(the_nav_marks_the_walks_along_a_lip_and_no_other) {
  Bench b;
  pit(b);
  // Column order: (-600,-64) 0, (-600,64) 1, (-16,-64) 2, (-16,64) 3, the pit's (16,0) 4.
  const sb::NavGraph g =
      graph({{-600, -64, 24}, {-600, 64, 24}, {-16, -64, 24}, {-16, 64, 24}, {16, 0, -104}},
            {{0, 1}, {2, 3}, {4, 2}});
  CHECK(g.harm.size() == g.nodes.size());
  CHECK(!g.links[0].brink);  // the far walk
  CHECK(g.links[1].brink);   // along the lip
  CHECK(!g.links[2].brink);  // out of the pit: a harm node's own link
  CHECK(sb::nav_harm_near(g, {-16, 0, 24}, 40));
  CHECK(!sb::nav_harm_near(g, {-600, 0, 24}, 40));
  CHECK(!sb::nav_harm_near(g, {16, 0, -104}, 40));  // the pit's own floor: not under it
  CHECK(sb::nav_harm_near(g, {16, 30, -88}, 40));   // a floor one step over it: lava to walk into
}

TEST(a_walk_whose_side_step_falls_into_lava_far_below_is_marked_and_one_further_in_not) {
  // A ledge (y 0..400, its top at z 0) high over a pit (y < 0) whose lava lies 150 down: the
  // pit's floor nodes are far across from any walk on the ledge, so no walk is a `brink`.
  const auto brush = [](int contents, sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b = box(lo, hi);
    b.contents = contents;
    return b;
  };
  const std::vector<sh::Brush> brushes = {
      brush(sh::kContentsSolid, {-512, 0, -256}, {512, 400, 0}),
      brush(sh::kContentsSolid, {-512, -512, -256}, {512, 0, -200}),
      brush(sh::kContentsLava, {-512, -512, -200}, {512, 0, -150})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -256};
  world.solids[0].maxs = {512, 400, 0};
  world.count = 1;
  // Column order: the pit's floor (0,-160) 0, the edge walk's (-64,24) 1 and (64,24) 3, the
  // middle walk's (-64,120) 2 and (64,120) 4.
  sb::NavGraph g =
      graph({{0, -160, -176}, {-64, 24, 24}, {-64, 120, 24}, {64, 24, 24}, {64, 120, 24}},
            {{1, 3}, {2, 4}});
  CHECK(!g.links[0].brink && !g.links[1].brink);  // nothing harms within a lip's reach
  CHECK(sb::nav_mark_side_harm(g, world) == 1);
  CHECK(g.links[0].brink_side);   // 24 from the edge: a side step off it falls in
  CHECK(!g.links[1].brink_side);  // 120 in: a side step lands on the ledge
}

TEST(a_bridge_over_slime_is_one_floor_and_the_pool_beside_it_is_not) {
  // lab's broken walk 180 over its pool: a jump that lands along on it has crossed.
  std::vector<sh::Brush> brushes = {box({-512, -512, -256}, {512, 512, -200}),
                                    box({-256, -32, -16}, {256, 32, 0}),
                                    box({-512, -512, -200}, {512, 512, -150})};
  brushes[2].contents = sh::kContentsSlime;
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -256};
  world.solids[0].maxs = {512, 512, 0};
  world.count = 1;
  const sb::NavGraph g;
  CHECK(sb::pilot_parts::one_floor(g, world, {-200, 0, 24}, {200, 0, 24}));
  CHECK(!sb::pilot_parts::one_floor(g, world, {200, 0, 24}, {400, 0, 24}));        // off its end
  CHECK(!sb::pilot_parts::one_floor(g, world, {0, 200, -176}, {100, 200, -176}));  // in the slime
}

TEST(a_walk_along_a_beam_over_a_deep_pit_is_a_lip_and_one_on_a_wide_floor_or_by_a_wall_is_not) {
  // e1m6's spike pit: a beam 16 wide (x -8..8, its top at 0) over a pit 200 deep, a wide floor
  // west of x -256 (top at 0), and a ledge 16 wide along a wall (x 248..264, the wall east of it).
  const std::vector<sh::Brush> brushes = {
      box({-512, -512, -256}, {512, 512, -200}),  // the pit's floor
      box({-8, -256, -200}, {8, 256, 0}),         // the beam
      box({-512, -512, -200}, {-256, 512, 0}),    // the wide floor
      box({248, -256, -200}, {264, 256, 0}),      // the ledge
      box({264, -256, -200}, {512, 256, 200})};   // its wall
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -256};
  world.solids[0].maxs = {512, 512, 200};
  world.count = 1;
  // Column order: the wide floor's (-320,-64) 0 and (-320,64) 1, the beam's (0,-64) 2 and (0,64)
  // 3, the ledge's (256,-64) 4 and (256,64) 5; each a walk to the next along y.
  sb::NavGraph g = graph(
      {{-320, -64, 24}, {-320, 64, 24}, {0, -64, 24}, {0, 64, 24}, {256, -64, 24}, {256, 64, 24}},
      {{0, 1}, {2, 3}, {4, 5}});
  CHECK(sb::nav_mark_beams(g, world) == 1);
  CHECK(!g.links[0].brink_side);  // the wide floor
  CHECK(g.links[1].brink_side);   // the beam: a fall on both sides
  CHECK(!g.links[2].brink_side);  // the ledge: its wall on one side

  // A jump come down on the beam's edge (4 units of it under the box) costs more than one down on
  // its middle (e4m2's hall of beams, slid off).
  sb::NavGraph j = graph({{-320, -64, 24}, {0, -64, 24}, {20, -64, 24}}, {{0, 1}, {0, 2}});
  for (sb::NavLink& l : j.links) l.kind = sb::NavKind::jump;
  sb::nav_mark_beams(j, world);
  CHECK(j.links[0].time_s < 5);
  CHECK(j.links[1].time_s > j.links[0].time_s + 5);
}

namespace {

// A stair down east: the top step (z 0) west of x 0, a lower step (z -64) from x 0 to `lower_to`,
// and past it a pit floored at -192 with lava to -128; with `wall`, a wall north of y 64.
void stair(Bench& b, float lower_to, bool wall = false) {
  sh::Brush lava = box({lower_to, -1024, -192}, {1024, 1024, -128});
  lava.contents = sh::kContentsLava;
  std::vector<sh::Brush> brushes = {box({-1024, -1024, -64}, {0, 1024, 0}),
                                    box({0, -1024, -128}, {lower_to, 1024, -64}),
                                    box({-1024, -1024, -256}, {1024, 1024, -192}), lava};
  if (wall) brushes.push_back(box({-1024, 64, -256}, {1024, 128, 128}));
  b.start(brushes);
}

}  // namespace

TEST(a_run_off_a_step_whose_flight_lands_in_the_lava_is_braked_in_time) {
  // A narrow lower step (96 across): off the top at 360 the box flies ~140 and lands in the lava.
  Bench b;
  stair(b, 96);
  const sb::NavGraph g = graph({{160, 0, -152}, {-600, 0, 24}}, {});
  const sh::Vec3f top{-8, 0, 24};
  // Without the flight looked along: too far from the pit to run, nothing changes.
  sh::MoveCmd c = keys(0, 320, 0);
  sb::BrinkGuard bg = sb::brink_guard(b.sv, g, -1, top, {360, 0, 0}, c);
  CHECK(!bg.changed);
  // With it: the flight lands in, the forward key turned back and the jump let go of.
  c = keys(0, 320, 0);
  bg = sb::brink_guard(b.sv, g, -1, top, {360, 0, 0}, c, true);
  CHECK(bg.ran && bg.run_in && bg.fall_in && bg.changed);
  CHECK(c.forward < 0);
  CHECK((c.buttons & sh::kButtonJump) == 0);
  // Already in the air over the lower step, falling: braked too.
  c = keys(0, 0, 0);
  bg = sb::brink_guard(b.sv, g, -1, {30, 0, 10}, {360, 0, -200}, c, true);
  CHECK(bg.fall_in && c.forward < 0);
  CHECK(sb::fall_into_harm(b.sv, top, {360, 0, 0}, 80, -1));
}

TEST(lava_far_down_a_pit_is_seen_from_the_lip) {
  // Lava 400 under the walkway and its bed 700 (mintro's): a run at the lip is braked all the same.
  Bench b;
  sh::Brush lava = box({0, -1024, -700}, {512, 1024, -400});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({-1024, -1024, -764}, {1024, 1024, -700}),
           lava});
  const sb::NavGraph g = graph({{16, 0, -676}, {-600, 0, 24}}, {});
  sh::MoveCmd c = keys(90, 0, 0);
  const sb::BrinkGuard run = sb::brink_guard(b.sv, g, -1, {-40, 0, 24}, {320, 0, 0}, c, true);
  CHECK_MSG(run.changed && c.side < 0,
            "a run at a lip over lava 400 down was not braked (kDeep in brink.cpp)");
}

TEST(a_run_off_a_step_that_lands_on_a_wide_one_is_left_alone) {
  // A wide lower step (256 across): the flight lands at ~150 and its run on stops short of the lip.
  Bench b;
  stair(b, 256);
  const sb::NavGraph g = graph({{300, 0, -152}, {-600, 0, 24}}, {});
  sh::MoveCmd c = keys(0, 320, 0);
  const sb::BrinkGuard bg = sb::brink_guard(b.sv, g, -1, {-8, 0, 24}, {360, 0, 0}, c, true);
  CHECK(bg.ran && !bg.run_in && !bg.changed);
  CHECK(c.forward == sh::quantize_axis(320) && (c.buttons & sh::kButtonJump) != 0);
  CHECK(!sb::fall_into_harm(b.sv, {-8, 0, 24}, {360, 0, 0}, 80, -1));
}

TEST(a_run_into_a_wall_that_slides_it_off_the_lip_is_braked) {
  // On the wide lower step 36 from its lip, running north-east into a wall: the move slides it
  // east along the wall's face and off the lip; a box stopped dead at the wall would see no fall.
  Bench b;
  stair(b, 256, true);
  const sb::NavGraph g = graph({{300, 0, -152}, {-600, 0, 24}}, {});
  const sh::Vec3f at{220, 40, -40};
  const sh::Vec3f run{200, 300, 0};
  CHECK(sb::fall_into_harm(b.sv, at, run, 80, -1));
  sh::MoveCmd c = keys(90, 320, 0);
  const sb::BrinkGuard bg = sb::brink_guard(b.sv, g, -1, at, run, c, true);
  CHECK(bg.fall_in && bg.changed);
}

// The void round q3dm17's platforms: no floor in it, and the trigger that kills lies 1,750 units
// down, deeper than any pit's floor is looked for.
TEST(a_void_with_its_killing_trigger_far_below_is_kept_off) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0})});
  sb::NavGraph g = graph({{-16, -64, 24}, {-16, 64, 24}, {-600, 0, 24}}, {});
  const sh::Vec3f lip{-24, 0, 24}, out{16, 0, 24};
  CHECK(!sb::over_harm(b.sv, lip, out, -1, &g));  // no trigger: nothing is known to be there
  g.hurt_boxes = {{{-2048, -2048, -2400}, {2048, 2048, -1730}}};
  CHECK(sb::over_harm(b.sv, lip, out, -1, &g));
  CHECK(!sb::over_harm(b.sv, {-600, 0, 24}, {-560, 0, 24}, -1, &g));  // the platform's floor
  CHECK(sb::fall_into_harm(b.sv, {-40, 0, 24}, {320, 0, 0}, 80, -1, &g));
  g.hurt_boxes = {{{1500, -2048, -2400}, {2048, 2048, -1730}}};  // not under him
  CHECK(!sb::over_harm(b.sv, lip, out, -1, &g));
}

// A pit with no lava in it, its floor a trigger that kills (Ground Zero's rboss): the contents
// show nothing, so only the nav's `hurt` nodes on its floor keep him off the lip.
TEST(a_dry_pit_a_killing_trigger_fills_is_kept_off_by_its_box) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({512, -1024, -64}, {1024, 1024, 0}),
           box({-1024, -1024, -192}, {1024, 1024, -128})});
  sb::NavGraph g =
      graph({{-16, -64, 24}, {-16, 64, 24}, {16, 0, -104}, {48, 0, -104}, {-600, 0, 24}}, {});
  const sh::Vec3f lip{-24, 0, 24};
  sh::MoveCmd c = keys(0, 320, 0);
  const std::vector<uint8_t> marked = g.harm;
  g.harm.assign(marked.size(), 0);
  CHECK(!sb::brink_guard(b.sv, g, -1, lip, {}, c).changed);  // no box: the dry floor is walked to
  CHECK(!sb::over_harm(b.sv, lip, {lip.x + 40, lip.y, lip.z}, -1, &g));
  // Its floor's nodes marked (waste3's slime tank, drained before he came: no way out of it).
  g.harm = marked;
  CHECK(sb::over_harm(b.sv, lip, {lip.x + 40, lip.y, lip.z}, -1, &g));
  g.harm.assign(marked.size(), 0);
  // The killing strip on the pit's floor, its west half (to x 256); a ring past it stands clear.
  g.hurt_boxes = {{{0, -1024, -128}, {256, 1024, -112}}};
  CHECK(sb::nav_hurt_at(g, {16, 0, -104}));
  CHECK(!sb::nav_hurt_at(g, lip));
  CHECK(sb::over_harm(b.sv, lip, {lip.x + 40, lip.y, lip.z}, -1, &g));
  c = keys(0, 320, 0);
  const sb::BrinkGuard in = sb::brink_guard(b.sv, g, -1, lip, {}, c);
  CHECK(in.changed);
  CHECK(c.forward <= 0);
  // Down on the floor past the strip (x 300), among the nodes marked harm round it: the way on is
  // walked (the marks, not the box, held him still in rboss's grinder pit for 600 s).
  c = keys(0, 320, 0);
  CHECK(!sb::brink_guard(b.sv, g, -1, {300, 0, -104}, {}, c).changed);
}

// mine4's shafts: a pit's floor the walk knows nothing of, by one it knows for a dead pit's.
TEST(a_fall_to_no_floor_the_walk_knows_beside_a_known_pit_is_into_a_hole) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({512, -1024, -64}, {1024, 1024, 0}),
           box({-1024, -1024, -320}, {1024, 1024, -256})});
  sb::NavGraph g = graph({{-16, 0, 24}, {16, 130, -232}, {-600, 0, 24}}, {});
  const sh::Vec3f lip{-24, 0, 24}, out{16, 0, 24};
  CHECK(!sb::over_harm(b.sv, lip, out, -1, &g));  // a match's: the fall is his own affair
  g.hole = 128;
  CHECK(sb::over_harm(b.sv, lip, out, -1, &g));
  sh::MoveCmd c = keys(0, 320, 0);
  CHECK(sb::brink_guard(b.sv, g, -1, lip, {}, c).changed && c.forward <= 0);
  g.hole = 400;  // not so deep
  CHECK(!sb::over_harm(b.sv, lip, out, -1, &g));
  g.hole = 128;
  g.harm.assign(g.harm.size(), 0);  // no pit known near: only a gap in what the walk knows
  CHECK(!sb::over_harm(b.sv, lip, out, -1, &g));
}

// mine4's first ramp, run onto aslant: in Quake II's air the keys brake what carries him off it.
TEST(a_walks_flight_beside_harm_is_steered_back_where_the_airs_keys_push) {
  sb::NavGraph g = graph({{0, 100, -104}, {200, 0, 24}}, {});
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.origin = {0, 0, 24};
  s.velocity = {300, 200, 0};  // off to the left, over the pit
  const sh::Vec3f on{200, 0, 24};
  sb::pilot_parts::Want w;
  w.forward = 1;
  sb::pilot_parts::steer_off_harm(p, s, on, w);
  CHECK(w.forward == 1 && w.side == 0);  // Quake's air: the walk's own keys
  g.move.air_wish_cap = 0;
  g.move.air_accel = 1;
  sb::pilot_parts::steer_off_harm(p, s, on, w);
  CHECK(w.side > 0.8f);  // to the right
  g.harm.assign(g.harm.size(), 0);
  w = {};
  w.forward = 1;
  sb::pilot_parts::steer_off_harm(p, s, on, w);
  CHECK(w.forward == 1 && w.side == 0);
}

TEST(a_step_onto_a_ferry_over_the_pit_is_a_floor_and_one_past_it_is_not) {
  Bench b;
  pit(b);
  const sb::NavGraph g = graph({{16, 0, -104}, {-600, 0, 24}}, {});
  // A moving platform's top level with the floor, over the lava from the lip to x 96 (boss1's
  // ferry: no part of the world the guard traces, so its box as it stands now is passed in).
  static const sb::BrushModel model{};
  sb::NavMover ferry;
  ferry.model = &model;
  ferry.absmin = {0, -32, -16};
  ferry.absmax = {96, 32, 0};
  const std::vector<sb::NavMover> now{ferry};
  CHECK(sb::nav_on_mover_top(now, {24, 0, 24}));
  CHECK(!sb::nav_on_mover_top(now, {24, 96, 24}));  // beside it
  CHECK(!sb::nav_on_mover_top(now, {24, 0, 104}));  // far over it
  // Facing it at the lip, forward full: kept with the ferry there, let go of without it.
  sh::MoveCmd c = keys(0, 320, 0);
  sb::brink_guard(b.sv, g, -1, {-24, 0, 24}, {}, c, false, now);
  CHECK(c.forward == sh::quantize_axis(320));
  c = keys(0, 320, 0);
  sb::brink_guard(b.sv, g, -1, {-24, 0, 24}, {}, c);
  CHECK(c.forward <= 0);
  // On it, at its east end: a step on east (past its end, into the lava) is let go of.
  c = keys(0, 320, 0);
  sb::brink_guard(b.sv, g, -1, {88, 0, 24}, {}, c, false, now);
  CHECK(c.forward <= 0);
}

TEST(a_platform_that_only_passes_is_no_floor_to_run_onto_and_one_at_its_last_stop_is) {
  Bench b;
  pit(b);
  sb::NavGraph g = graph({{-600, 0, 24}}, {});
  // Its top level with the floor beside it (bunk1's bridge, run out once by a button for good).
  static const sb::BrushModel model{};
  sb::NavMover bridge;
  bridge.ent = 5;
  bridge.model = &model;
  bridge.absmin = {-200, -32, -16};
  bridge.absmax = {-100, 32, 0};
  bridge.stops = {{0, 0, 0}, {-200, 0, 0}};
  const std::vector<sb::NavMover> now{bridge};
  const sb::BrinkHand hand{.late_s = 0.07f, .drop = 64};
  const sh::Vec3f at{-230, 0, 24}, run{200, 0, 0};
  g.movers = {bridge};
  sh::MoveCmd c = keys(0, 320, 0);
  CHECK(sb::brink_guard(b.sv, g, -1, at, run, c, false, now, hand).run_in);
  g.movers[0].end_stop = 0;
  c = keys(0, 320, 0);
  CHECK(!sb::brink_guard(b.sv, g, -1, at, run, c, false, now, hand).run_in);
  CHECK(c.forward == sh::quantize_axis(320));
}

TEST(a_bank_too_steep_to_stand_on_that_ends_in_a_killing_box_is_a_fall_into_it) {
  // ware1's subway: beside the platform's edge a bank slides whoever steps off down to the tracks.
  Bench b;
  sh::Brush bank = box({0, -1024, -192}, {96, 1024, 0});
  // The bank's top cut by a plane from the edge (0, 0) down to (96, -192): normal (2, 0, 1).
  bank.planes.push_back({{0.8944272f, 0, 0.4472136f}, 0});
  b.start(
      {box({-1024, -1024, -256}, {0, 1024, 0}), box({0, -1024, -256}, {1024, 1024, -192}), bank});
  sb::NavGraph g = graph({{200, 0, -168}, {-600, 0, 24}}, {});
  g.hurt_boxes.push_back({{90, -1024, -192}, {1024, 1024, -150}});
  CHECK_MSG(sb::over_harm(b.sv, {-10, 0, 24}, {40, 0, 24}, -1, &g),
            "the bank is taken for the end of the fall: read comes_down in brink.cpp");
  CHECK(!sb::over_harm(b.sv, {-200, 0, 24}, {-150, 0, 24}, -1, &g));
}

// e4m5's lift in a pool of slime at the ankles: a proved walk to its dry plate, and the guard held
// him at the pool's edge for eight minutes. The same walk over lava is not waded.
TEST(a_proved_walk_through_slime_at_the_ankles_is_waded_and_one_through_lava_is_not) {
  for (const int32_t liquid : {sh::kContentsSlime, sh::kContentsLava}) {
    sh::Brush pool = box({0, -1024, -16}, {512, 1024, -8});
    pool.contents = liquid;
    sh::ModelData data = sh::build_brush_model(
        {box({-1024, -1024, -64}, {0, 1024, 0}), box({0, -1024, -64}, {512, 1024, -16}), pool});
    sh::BrushModel model = data.model();
    sh::MoveWorld world;
    sh::client_world(model, nullptr, 0, nullptr, 0, world);
    const sb::NavGraph g = graph({{0, 0, 24}, {64, 0, 8}}, {});
    sb::Pilot p;
    p.g = &g;
    sb::PilotSense s;
    s.world = &world;
    sb::NavLink walk;
    walk.kind = sb::NavKind::walk;
    CHECK(sb::pilot_parts::wades_over(p, s, walk, {-16, 0, 24}, {64, 0, 8}) ==
          (liquid == sh::kContentsSlime));
    CHECK(!sb::pilot_parts::wades_over(p, s, walk, {-80, 0, 24}, {-16, 0, 24}));  // dry
    walk.kind = sb::NavKind::jump;
    CHECK(!sb::pilot_parts::wades_over(p, s, walk, {-16, 0, 24}, {64, 0, 8}));
  }
}

// e2m7's trap doors shut over the zombies' trench: on their tops the node nearest him is the
// trench's floor, and planned from there he had no way anywhere. The floor beside the lid is where
// he starts; on a ledge with the fall open before him the node below stays his.
TEST(on_a_lid_over_a_trench_the_way_starts_at_the_floor_beside_it) {
  sb::NavGraph g = graph({{0, -96, 24}, {0, 0, -96}, {0, 96, 32}}, {{0, 1}, {1, 0}, {2, 1}});
  const auto open = [](sh::Vec3f, sh::Vec3f) { return true; };
  // A lid at z 0, 64 to each side: nothing passes through it.
  const auto lid = [](sh::Vec3f a, sh::Vec3f b) { return (a.z < 24) == (b.z < 24); };
  CHECK(sb::pilot_parts::off_lid(g, 1, {8, -8, 24}, lid) == 0);
  CHECK(sb::pilot_parts::off_lid(g, 1, {8, -8, 24}, open) == 1);
  CHECK(sb::pilot_parts::off_lid(g, 0, {8, -90, 24}, lid) == 0);
  // A thin lid (cool1's floor grate, 32 over the shaft's node and 240 to its side).
  g.nodes[1].origin.z = -7.9f;
  g.nodes[0].origin.y = -240;
  g.nodes[2].origin.y = 400;
  CHECK(sb::pilot_parts::off_lid(g, 1, {8, -8, 24}, lid) == 1);
  CHECK(sb::pilot_parts::off_lid(g, 1, {8, -8, 24}, open, true) == 0);
  g.nodes[0].origin.z = g.nodes[2].origin.z = 100;  // no floor at his height
  CHECK(sb::pilot_parts::off_lid(g, 1, {8, -8, 24}, lid) == 1);
}

TEST(on_a_slab_sunk_under_him_the_way_starts_at_the_floor_beside_it) {
  // e2m7's stair of slabs a button raises: the node nearest him is on the raised one, 40 over him.
  const sb::NavGraph g = graph({{0, -64, 16}, {0, 0, 64}, {0, 90, -80}, {48, 0, 16}}, {{1, 3}});
  const auto open = [](sh::Vec3f, sh::Vec3f) { return true; };
  CHECK(sb::pilot_parts::off_ledge(g, 1, {0, 0, 24}, open) == 3);
  // A wall on that side: the floor on the other.
  const auto walled = [](sh::Vec3f, sh::Vec3f b) { return b.x < 24; };
  CHECK(sb::pilot_parts::off_ledge(g, 1, {0, 0, 24}, walled) == 0);
  // Raised, he stands at the node's own height; and with no way off it none is made up.
  CHECK(sb::pilot_parts::off_ledge(g, 1, {0, 0, 64}, open) == -1);
  const auto shut = [](sh::Vec3f, sh::Vec3f) { return false; };
  CHECK(sb::pilot_parts::off_ledge(g, 1, {0, 0, 24}, shut) == -1);
}

TEST(in_a_pit_a_step_deep_with_no_node_the_way_starts_on_the_floor_beside_it) {
  // e1m4's, under its train: floored in the nav by the train's top, he stood on its bed for good.
  const sb::NavGraph g = graph({{0, 0, 64}, {48, 0, 34}}, {});
  const auto open = [](sh::Vec3f, sh::Vec3f) { return true; };
  CHECK(sb::pilot_parts::off_ledge(g, 0, {0, 0, 24}, open) == -1);
  CHECK(sb::pilot_parts::off_ledge(g, 0, {0, 0, 24}, open, 18, 18) == 1);
  CHECK(sb::pilot_parts::off_ledge(g, 0, {0, 0, 10}, open, 18, 18) == -1);  // too deep to step out
}

TEST(a_wheel_that_turns_under_a_floor_hurts_nobody_on_it) {
  // hangar2's fan under the grate at the bottom of its shaft: 12 units below the feet.
  Bench b;
  b.start(
      {box({-1024, -1024, -8}, {1024, 1024, 0}), box({-1024, -1024, -512}, {1024, 1024, -500})});
  std::vector<sb::HurtBox> boxes(3);
  boxes[0] = {{-64, -64, -40}, {64, 64, -2}, false, true};  // under the floor, flush with it
  boxes[1] = {{-64, -64, 0}, {64, 64, 40}, false, true};    // standing on it: its top in the open
  boxes[2] = {{-64, -64, -40}, {64, 64, -2}, true, false};  // no wheel: a trigger may reach up
  sh::MoveWorld world;
  int ents[sh::kMaxSolids];
  sh::build_player_world(b.sv, 1, {0, 0, 24}, world, ents);
  CHECK(sb::drop_covered_wheels(boxes, world) == 1);
  CHECK(boxes.size() == 2 && boxes[0].maxs.z == 40 && !boxes[1].wheel);
}

TEST(the_dry_way_round_the_corner_of_a_lip_is_felt_out_and_none_is_made_up) {
  // The pit south of y 40 only: a ledge runs on beyond it, round the corner from where he stands.
  Bench b;
  sh::Brush lava = box({0, -1024, -128}, {512, 40, -64});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({0, 40, -64}, {512, 1024, 0}),
           box({-1024, -1024, -192}, {1024, 1024, -128}), lava});
  const sb::NavGraph g = graph({{-16, 0, 24}, {48, 72, 24}}, {{0, 1}});
  const sh::Vec3f from{-17, 0, 24}, to{48, 72, 24};
  const std::vector<sh::Vec3f> way = sb::way_round_lip(b.sv, g, 1, from, to);
  CHECK(!way.empty());
  sh::Vec3f was = from;
  for (const sh::Vec3f& p : way) {
    CHECK_MSG(p.x < 16 || p.y > 24, "a spot over the pit: read way_round_lip in brink.cpp");
    CHECK(std::fabs(p.x - was.x) <= 8 && std::fabs(p.y - was.y) <= 8);
    was = p;
  }
  CHECK(std::fabs(was.x - to.x) <= 8 && std::fabs(was.y - to.y) <= 8);
  // With no ledge there is no way, nor to a place further than a few steps.
  Bench gap;
  pit(gap);
  CHECK(sb::way_round_lip(gap.sv, g, 1, from, to).empty());
  CHECK(sb::way_round_lip(b.sv, g, 1, from, {400, 72, 24}).empty());
}

// e3m3's stair over its lava: standing still on it he crept down the slope until he burnt.
TEST(on_a_ramp_over_lava_with_no_key_held_he_walks_up_it) {
  Bench b;
  sh::Brush lava = box({0, -1024, -128}, {512, 1024, -64});
  lava.contents = sh::kContentsLava;
  sh::Brush ramp;  // 45 degrees, down from the west floor's edge to the pit's own
  const auto plane = [&](sh::Vec3f n, float d) {
    sh::Plane p;
    p.normal = n;
    p.dist = d;
    ramp.planes.push_back(p);
  };
  constexpr float kHalf = 0.70710678f;
  plane({kHalf, 0, kHalf}, 0), plane({-1, 0, 0}, 0), plane({0, 0, -1}, 192);
  plane({0, 1, 0}, 128), plane({0, -1, 0}, 128);
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({-1024, -1024, -192}, {1024, 1024, -128}),
           ramp, lava});
  const sb::NavGraph g = graph({{-40, 0, 24}, {80, 0, -104}}, {});
  const sh::Vec3f on{48, 0, -8 + 0.1f};  // its box's west foot on the slope at x 32
  sh::MoveCmd c = keys(180, 0, 0);
  CHECK(sb::ramp_held(b.sv, g, 1, on, c));
  CHECK(c.forward > 100 && std::abs(c.side) < 10);  // facing west, up it
  c = keys(0, 0, 0);
  CHECK(sb::ramp_held(b.sv, g, 1, on, c) && c.forward < -100);
  c = keys(0, 200, 0);
  CHECK(!sb::ramp_held(b.sv, g, 1, on, c) && c.forward > 0);  // a key of his own stays
  c = keys(0, 0, 0);
  CHECK(!sb::ramp_held(b.sv, g, 1, {-40, 0, 24}, c) && c.forward == 0);  // level floor
}

// boss1's ferry over its lava: boarded from diagonally beside its corner he slid off it.
TEST(a_step_onto_a_ferry_past_its_corner_costs_more_than_one_onto_its_side) {
  Bench b;
  pit(b);
  const auto price = [&](sh::Vec3f from, uint8_t harm) {
    sb::NavGraph g = graph({from, {32, 0, -104}, {64, 0, 24}}, {{0, 2}});
    g.links[0].mover = 40;
    g.links[0].stop = 0;
    sb::NavMover ferry;
    ferry.ent = 40;
    const sh::BrushModel car{};
    ferry.model = &car;
    ferry.rest = {0, 0, 0};
    ferry.absmin = {32, -32, -16};
    ferry.absmax = {96, 32, 0};
    ferry.stops = {{0, 0, 0}, {300, 0, 0}};
    ferry.stop_wait_s = {1, 1};
    sh::MoveWorld world;
    int ents[sh::kMaxSolids];
    sh::build_player_world(b.sv, 1, from, world, ents);
    const std::vector<uint8_t> marks{0, harm, 0};
    sb::nav_harden_jumps(world, b.sv.set.move, g, marks, 0.9f, 2, 64, 0, {&ferry, 1});
    return g.links.empty() ? -1.0f : g.links[0].time_s;
  };
  const float square = price({0, 0, 24}, 1);
  CHECK_MSG(price({0, 40, 24}, 1) == square + 2, "read over_corner in nav_harden.cpp");
  CHECK(price({0, 40, 24}, 0) == square);  // nothing below to fall in
}

// Two jumps over lava onto one platform, one to its middle, one to its very side: both are marked
// as leaps a miss of which kills, and the one to the side costs more.
TEST(a_leap_over_lava_to_a_platforms_very_side_costs_more_than_to_its_middle) {
  Bench b;
  sh::Brush lava = box({0, -1024, -128}, {512, 1024, -64});
  lava.contents = sh::kContentsLava;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({48, -128, -64}, {512, 128, 0}),
           box({-1024, -1024, -192}, {1024, 1024, -128}), lava});
  const auto risk = [&](float y, uint8_t harm) {
    sb::NavGraph g = graph({{-16, y, 24}, {32, y, -104}, {80, y, 24}}, {{0, 2}});
    CHECK(g.links.size() == 1);
    sb::NavLink& l = g.links[0];
    l.kind = sb::NavKind::jump;
    l.speed = 320;
    sh::MoveWorld world;
    int ents[sh::kMaxSolids];
    sh::build_player_world(b.sv, 1, {-16, y, 24}, world, ents);
    const std::vector<uint8_t> marks{0, harm, 0};
    sb::nav_harden_jumps(world, b.sv.set.move, g, marks, 0.9f, 2);
    CHECK_MSG(g.links.size() == 1, "the jump was cut: read nav_harden_jumps in nav_harden.cpp");
    if (g.links.empty()) return 0.0f;
    CHECK(g.links[0].deadly == (harm == sb::kNavDeadly));
    return g.links[0].time_s;
  };
  CHECK(risk(0, sb::kNavDeadly) == 2);
  CHECK(risk(136, sb::kNavDeadly) == 6);
  CHECK(risk(0, 1) == 2);  // over a mere trap: dearer, not deadly
}
