// The pilot on ledges and over harm: a run about to slide off a dry ledge is stopped short of it
// when his way keeps its height (brink.hpp `BrinkHand::drop`, pilot_rim.hpp `kept_ledge`), the
// walk's aim is moved off a beam's rim over lava (`mid_floor`), and a platform that rises through
// a floor lifts whoever stands over it (nav.hpp `nav_add_lifted`).
//
// ge:summary Tests: the stop at a dry ledge, the aim off a beam's rim, a lift from under
// ge:keywords test ledge ledgestop kept_ledge brink brink-hand mid_floor beam nav_add_lifted lifted
// ge:keywords platform rises ledge_ahead ledge_beside walkway side-step bank
// ge:skill shooterbots testing
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/brink.hpp"
#include "bot/brain/footwork.hpp"
#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/hull.hpp"
#include "shooter/pmove.hpp"
#include "shooter/usercmd.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/nav.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
using ge::test::loop::Bench;
using ge::test::loop::box;

namespace {

// Three nodes 64 apart east from the origin, the last `down` under the others.
sb::NavGraph steps(float down) {
  sb::NavGraph g;
  for (int i = 0; i < 3; i++) {
    sb::NavNode n;
    n.origin = {64.f * static_cast<float>(i), 0, i == 2 ? 24 - down : 24};
    g.nodes.push_back(n);
  }
  return g;
}

// A floor west of x 0 and a beam `half` wide each side of y 0 east of it, over a pit of lava.
struct Beam {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  // `field`: a dry pit with a killing trigger's box on its floor, not a pool of lava.
  explicit Beam(float half, bool field = false) {
    sh::Brush lava = box({0, -256, -192}, {512, 256, -64});
    lava.contents = field ? sh::kContentsEmpty : sh::kContentsLava;
    const std::vector<sh::Brush> brushes = {
        box({-512, -256, -64}, {0, 256, 0}),       box({0, -half, -32}, {512, half, 0}),
        box({-512, -256, -256}, {512, 256, -192}), lava,
        box({-544, -288, -256}, {-512, 288, 256}), box({512, -288, -256}, {544, 288, 256}),
        box({-544, -288, -256}, {544, -256, 256}), box({-544, 256, -256}, {544, 288, 256})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-544, -288, -256};
    world.solids[0].maxs = {544, 288, 256};
    world.count = 1;
    sb::build_nav(world, {}, sh::MoveSettings{}, {}, g);
    std::vector<uint8_t> harm;
    harm.reserve(g.nodes.size());
    for (const sb::NavNode& n : g.nodes) harm.push_back(!field && n.origin.z < -64 ? 1 : 0);
    sb::nav_mark_harm(g, harm);
    if (field) g.hurt_boxes.push_back({{0, -256, -192}, {512, 256, -180}});
  }
};

}  // namespace

TEST(a_run_off_a_dry_ledge_is_stopped_when_his_way_keeps_its_height) {
  // A ledge 200 over a dry floor, him running at its lip with nothing pressed toward it.
  Bench b;
  b.start({box({-1024, -1024, -264}, {0, 1024, 0}), box({-1024, -1024, -264}, {1024, 1024, -200})});
  sb::NavGraph g = steps(0);
  const sh::Vec3f lip{-10, 0, 24}, run{320, 0, 0};
  sh::MoveCmd none;
  sh::MoveCmd c = none;
  sb::BrinkGuard guard = sb::brink_guard(b.sv, g, -1, lip, run, c);
  CHECK_MSG(!guard.changed, "a dry drop was kept off with no ledge to keep");
  c = none;
  guard = sb::brink_guard(b.sv, g, -1, lip, run, c, false, {}, {.late_s = 0.07f, .drop = 48});
  CHECK_MSG(guard.changed && c.forward < 0, "the run off the ledge was not braked");
  // The same run well back from the lip: his keys are his.
  c = none;
  guard =
      sb::brink_guard(b.sv, g, -1, {-400, 0, 24}, run, c, false, {}, {.late_s = 0.07f, .drop = 48});
  CHECK(!guard.changed);
}

TEST(a_hop_that_would_come_down_past_a_ledge_is_not_pressed) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {0, 1024, 0}), box({-1024, -1024, -256}, {1024, 1024, -192})});
  const sb::NavGraph g = steps(0);
  const auto hops = [&](float x, float run, float forward) {
    sh::MoveCmd c;
    c.forward = sh::quantize_axis(forward);
    c.buttons = sh::kButtonJump;
    static_cast<void>(sb::brink_guard(b.sv, g, -1, {x, 0, 24}, {run, 0, 0}, c, false, {},
                                      {.late_s = 0.07f, .drop = 48}));
    return (c.buttons & sh::kButtonJump) != 0;
  };
  CHECK_MSG(!hops(-60, 0, 320), "hopped off the ledge from a stand, the key toward it");
  CHECK_MSG(!hops(-120, 200, 0), "hopped off the ledge at a run");
  CHECK_MSG(hops(-60, 0, -320), "a hop away from the ledge was not pressed");
  CHECK_MSG(hops(-500, 320, 320), "a hop far from the ledge was not pressed");
}

TEST(a_ledge_is_kept_only_as_far_down_as_the_way_goes) {
  const auto kept = [](const sb::NavGraph& g, sb::PilotMode mode, bool airborne) {
    sb::Pilot p;
    p.g = &g;
    p.route = {0, 1, 2};
    p.k = 0;
    p.mode = mode;
    p.airborne = airborne;
    return sb::pilot_parts::kept_ledge(p, {0, 0, 24});
  };
  const sb::NavGraph level = steps(0), down = steps(200);
  const float flat = kept(level, sb::PilotMode::walk, false);
  CHECK(flat > 18);  // a step down is no ledge
  CHECK_MSG(kept(down, sb::PilotMode::walk, false) == flat + 200,
            "the drop his way takes would be braked before");
  CHECK(kept(level, sb::PilotMode::walk, true) == 0);
  CHECK(kept(level, sb::PilotMode::jump, false) == 0);
}

TEST(the_lip_before_a_platform_that_goes_down_is_kept) {
  // He walks onto the middle spot, a platform's, and it takes him 200 down: nothing to step off
  // for.
  sb::NavGraph g = steps(200);
  g.nodes[1].first_link = 1;
  g.nodes[0].links = g.nodes[1].links = 1;
  g.links.resize(2);
  g.links[0].to = 1;
  g.links[1].to = 2;
  g.links[1].kind = sb::NavKind::ride;
  g.links[1].mover = 7;
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2};
  p.k = 0;
  p.mode = sb::PilotMode::walk;
  CHECK(sb::pilot_parts::kept_ledge(p, {0, 0, 24}) < 100);
}

TEST(a_run_up_a_stair_off_its_open_top_is_braked) {
  // Sixteen steps up to a lip 328 over the floor: swept level from the stair, the next steps' faces
  // stop his box, and the fall past the top is never seen.
  Bench b;
  std::vector<sh::Brush> brushes = {box({-1024, -1024, -264}, {1024, 1024, -200})};
  for (int i = 0; i < 16; i++) {
    const float x = -256 + 16.f * static_cast<float>(i);
    brushes.push_back(box({x, -128, -200}, {x + 16, 128, 8.f * static_cast<float>(i + 1)}));
  }
  b.start(brushes);
  const sb::NavGraph g = steps(0);
  const sh::Vec3f by_the_top{-33, 0, 24 + 8 * 15 + 1}, run{400, 0, 200};
  sh::MoveCmd c;
  const sb::BrinkGuard guard =
      sb::brink_guard(b.sv, g, -1, by_the_top, run, c, false, {}, {.late_s = 0.12f, .drop = 48});
  CHECK_MSG(guard.changed && c.forward < 0, "the fall at the head of a climb was not seen");
}

TEST(beside_a_deep_fall_he_walks_where_the_game_asks_for_it) {
  const Beam beam(64);  // a walkway 128 wide, 192 over the pit's floor
  sb::Pilot p;
  p.g = &beam.g;
  const auto pace = [&](sh::Vec3f from, sh::Vec3f to, sh::Vec3f velocity) {
    const int a = sb::nav_nearest(beam.g, from), b = sb::nav_nearest(beam.g, to);
    sb::NavLink l;
    l.to = b;
    p.route = {a, b};
    p.k = 0;
    sb::PilotSense s;
    s.origin = from;
    s.velocity = velocity;
    s.onground = true;
    s.world = &beam.world;
    return sb::pilot_parts::eased_pace(p, s, l, nullptr);
  };
  CHECK(pace({200, 32, 24}, {264, 32, 24}, {320, 0, 0}) == 1);  // asked for nothing
  p.set.fall_walk = 0.6f;
  CHECK(pace({200, 32, 24}, {264, 32, 24}, {320, 0, 0}) == 0.6f);    // the fall at his side
  CHECK(pace({-300, 0, 24}, {-236, 0, 24}, {320, 0, 0}) == 1);       // the floor all round him
  CHECK(pace({-60, 200, 24}, {-60, 136, 24}, {320, 0, 0}) == 0.6f);  // and running at it
}

TEST(a_ledge_he_fell_off_is_walked_slowly_the_next_time) {
  const Beam beam(64);
  sb::Pilot p;
  p.g = &beam.g;
  p.set.fall_walk = 0.6f;
  sb::PilotSense s;
  s.world = &beam.world;
  s.onground = true;
  sb::NavLink l;
  l.to = sb::nav_nearest(beam.g, {264, 32, 24});
  p.route = {sb::nav_nearest(beam.g, {200, 32, 24}), l.to};
  const auto at = [&](sh::Vec3f o) {
    s.origin = o;
    sb::pilot_parts::note_fall(p, s, l, nullptr);
    return sb::pilot_parts::eased_pace(p, s, l, nullptr);
  };
  CHECK(at({200, 32, 24}) == 0.6f);
  at({210, 90, -168});  // down in the pit: he fell
  CHECK(p.falls == 1);
  CHECK(at({200, 32, 24}) < 0.5f);
  l.kind = sb::NavKind::drop;  // his way goes down: no fall
  at({200, 32, 24});
  at({210, 90, -168});
  CHECK(p.falls == 1);
  // Quake's campaign walks there too, and nowhere else; a match's bot never does.
  for (const float lip : {0.5f, 0.f}) {
    p.falls = 0;
    p.set.fall_walk = 0;
    p.set.lip_walk = lip;
    p.route = {sb::nav_nearest(beam.g, {200, 32, 24}), l.to};
    l.kind = sb::NavKind::walk;
    CHECK(at({200, 32, 24}) == 1);
    at({210, 90, -168});
    CHECK((at({200, 32, 24}) < 0.5f) == (lip > 0));
  }
}

TEST(a_pocket_a_little_too_deep_to_step_out_of_is_jumped_out_of) {
  const auto hops = [](float under, float stood_s) {
    sb::NavGraph g = steps(0);
    sb::Pilot p;
    p.g = &g;
    p.route = {0, 1, 2};
    p.k = 0;
    p.mode = sb::PilotMode::walk;
    p.best_s = 10;
    sb::PilotSense s;
    s.origin = {-20, 0, 24 - under};
    s.onground = true;
    sb::pilot_parts::Want w;
    return sb::pilot_parts::hop_out(p, s, 10 + stood_s, w) && w.jump && w.forward == 1;
  };
  CHECK_MSG(hops(24, 1), "he stands in a pocket 24 deep for good");
  CHECK(!hops(24, 0.1f));  // no nearer for a moment first
  CHECK(!hops(16, 1));     // a stair's step is walked
  CHECK(!hops(60, 1));     // no jump rises so far
}

TEST(a_pocket_with_one_side_too_high_is_left_by_the_other) {
  // A slot between two floors: 32 under the one behind him, 48 (more than a jump) under his way's.
  sb::NavGraph g = steps(0);
  g.nodes[0].origin = {0, 16, 40};
  g.nodes[1].origin = {0, -16, 56};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2};
  p.k = 0;
  p.mode = sb::PilotMode::walk;
  p.best_s = 10;
  sb::PilotSense s;
  s.origin = {0, 0, 8};
  s.onground = true;
  sb::pilot_parts::Want w;
  CHECK(sb::pilot_parts::hop_out(p, s, 11, w));
  CHECK_MSG(std::abs(w.yaw - 90) < 1, "he jumps toward yaw " + std::to_string(w.yaw));
  // In the air his way goes on to the next node; the keys stay on the rim he jumped for.
  s.onground = false;
  s.origin = {0, 0, 45};
  p.k = 1;
  w = {};
  CHECK(sb::pilot_parts::hop_on(p, s, w) && std::abs(w.yaw - 90) < 1 && w.forward == 1);
  s.origin = {0, 16, 40};  // over it: his way again
  CHECK(!sb::pilot_parts::hop_on(p, s, w));
}

TEST(a_beam_jumped_onto_is_landed_on_short_of_its_far_side) {
  sb::PilotSense s;
  s.velocity = {0, 300, 0};
  const auto lands = [&](const Beam& beam, sh::Vec3f node) {
    s.world = &beam.world;
    return sb::pilot_parts::mid_landing(s, node);
  };
  // 32 wide, the node at its far side: moved back over the middle, still on the beam.
  const sh::Vec3f at = lands(Beam(16), {200, 14, 24});
  CHECK_MSG(at.x == 200 && at.y < 0 && at.y > -24, "he lands at y " + std::to_string(at.y));
  CHECK(lands(Beam(128), {200, 14, 24}).y == 14);  // floor enough past it
}

TEST(a_beam_whose_node_stands_on_its_near_rim_is_landed_on_past_it) {
  // The node a unit in over the near rim: come down on short of it his feet are at the beam's side.
  const Beam beam(8);
  sb::PilotSense s;
  s.velocity = {0, 300, 0};
  s.world = &beam.world;
  const sh::Vec3f at = sb::pilot_parts::mid_landing(s, {200, -22, 24});
  CHECK_MSG(at.y > -18 && at.y < 12, "he lands at y " + std::to_string(at.y));
}

TEST(the_step_into_a_hop_starts_far_enough_behind_its_lip) {
  // The beam's top ends at y 128 and -128: a hop off it across, from near its lip and from far.
  const Beam beam(128);
  const auto from = [&](float y) {
    return sb::pilot_parts::step_from(beam.world, {200, y, 24}, {0, 1, 0}).y;
  };
  const float near = from(136);  // his box's back edge holds him up to 144
  CHECK_MSG(near < 128 && near > 112, "near the lip he starts at y " + std::to_string(near));
  CHECK(from(90) == 90);
  // On a beam as narrow as he is there is no room behind: from as far back as it goes.
  const float narrow = sb::pilot_parts::step_from(Beam(4).world, {200, 0, 24}, {0, 1, 0}).y;
  CHECK_MSG(narrow <= 0 && narrow > -20, "on a narrow beam at y " + std::to_string(narrow));
}

TEST(a_narrow_top_over_a_pit_is_jumped_onto_no_faster_than_it_can_be_landed_on) {
  sh::MoveSettings carries;
  carries.air_accel = 1;  // Quake II's air: what he leaves at he lands at
  carries.air_wish_cap = 0;
  sb::PilotSense s;
  s.onground = true;
  const auto pace = [&](const Beam& beam, float across) {
    s.world = &beam.world;
    s.origin = {200, -across, 24};
    return sb::pilot_parts::narrow_pace(carries, s, {200, 0, 24});
  };
  const float near = pace(Beam(8), 100), far = pace(Beam(8), 180);
  CHECK_MSG(near > 140 && near < 260, "100 units to a beam at " + std::to_string(near));
  CHECK_MSG(far > near + 60, "180 units to a beam at " + std::to_string(far));
  // 48 of floor past it stops no short jump at a run (ware1's rail over its live track).
  const float rail = pace(Beam(32), 115);
  CHECK_MSG(rail > 200 && rail < 290, "115 units to a rail at " + std::to_string(rail));
  CHECK(pace(Beam(128), 100) > 1000);  // floor enough past it for any run
}

TEST(a_jump_over_a_killing_field_is_a_jump_over_harm) {
  Beam beam(8, true);
  CHECK(sb::pilot_parts::over_kill(beam.g, beam.world, {200, 100, 24}));
  CHECK(!sb::pilot_parts::over_kill(beam.g, beam.world, {-200, 0, 24}));
  beam.g.hurt_off = std::make_shared<std::vector<std::atomic<uint8_t>>>(1);
  (*beam.g.hurt_off)[0].store(1);
  CHECK(!sb::pilot_parts::over_kill(beam.g, beam.world, {200, 100, 24}));
}

TEST(the_aim_along_a_beam_over_lava_is_moved_off_its_rim) {
  // Eight units of floor each side of the middle for the feet: the aim goes to the middle.
  const Beam beam(8);
  sb::Pilot p;
  p.g = &beam.g;
  const sh::Vec3f edge = sb::pilot_parts::mid_floor(p, beam.world, {100, 16, 24}, {200, 16, 24});
  CHECK_MSG(edge.y > -9 && edge.y < 9, "aimed at y " + std::to_string(edge.y));
  CHECK(edge.x == 200 && edge.z == 24);
  // On the wide floor, far from the lava, the aim is let be.
  const sh::Vec3f wide = sb::pilot_parts::mid_floor(p, beam.world, {-400, 20, 24}, {-300, 20, 24});
  CHECK(wide.x == -300 && wide.y == 20);
}

TEST(the_aim_along_a_beam_over_a_killing_field_is_moved_off_its_rim) {
  // The same beam over a dry floor that a killing trigger lies on (ware1's tracks).
  Beam beam(8, true);
  sb::Pilot p;
  p.g = &beam.g;
  const sh::Vec3f edge = sb::pilot_parts::mid_floor(p, beam.world, {100, 16, 24}, {200, 16, 24});
  CHECK_MSG(edge.y > -9 && edge.y < 9, "aimed at y " + std::to_string(edge.y));
  // Turned off, the floor under it is a floor.
  beam.g.hurt_off = std::make_shared<std::vector<std::atomic<uint8_t>>>(1);
  (*beam.g.hurt_off)[0].store(1);
  CHECK(sb::pilot_parts::mid_floor(p, beam.world, {100, 16, 24}, {200, 16, 24}).y == 16);
}

TEST(a_platform_that_rises_through_the_floor_lifts_who_stands_over_it) {
  // It runs from under the floor (its top at -40) up to 160; one node on the floor over it, one
  // beside its way, one on its top at the upper stop.
  sb::NavGraph g;
  g.lo = {-256, -256, -256};
  g.hi = {256, 256, 256};
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {3};
  const sh::Vec3f at[3] = {{0, 0, 24}, {120, 0, 24}, {0, 0, 184}};
  for (int i = 0; i < 3; i++) {
    sb::NavNode n;
    n.origin = at[i];
    if (i == 2) {
      n.mover = 7;
      n.stop = 1;
    }
    g.nodes.push_back(n);
  }
  sb::NavMover m;
  const sb::BrushModel top;
  m.ent = 7;
  m.model = &top;  // it carries who stands on it
  m.absmin = {-48, -48, -56};
  m.absmax = {48, 48, -40};
  m.rest = {0, 0, 0};
  m.stops = {{0, 0, 0}, {0, 0, 200}};
  m.stop_wait_s = {1, 1};
  m.speed = 100;
  g.movers = {m};
  CHECK(sb::nav_add_lifted(g) == 1);
  CHECK(g.nodes[0].links == 1 && g.nodes[1].links == 0);
  const sb::NavLink& l = g.links[static_cast<size_t>(g.nodes[0].first_link)];
  CHECK(l.to == 2 && l.kind == sb::NavKind::ride && l.mover == 7 && l.stop == 1);
}

TEST(a_player_hung_on_a_ladder_under_his_way_goes_up_it) {
  sb::PilotSense s;
  s.origin = {0, 0, 40};
  s.onground = false;
  CHECK(sb::pilot_parts::hangs_on_ladder(s, {8, 0, 64}));
  CHECK(!sb::pilot_parts::hangs_on_ladder(s, {8, 0, 24}));  // his way goes down: he lets go
  s.velocity = {0, 0, -80};
  CHECK(!sb::pilot_parts::hangs_on_ladder(s, {8, 0, 64}));  // falling past
  s.velocity = {};
  s.waterlevel = 2;
  CHECK(!sb::pilot_parts::hangs_on_ladder(s, {8, 0, 64}));  // afloat
}

// A ladder climbed, fallen from near its top and climbed again: the second climb is not held
// against the height of the first (let go of two thirds up, climbing as fast as ever), and a way
// planned halfway up starts from the ladder's foot.
TEST(a_ladder_climbed_again_after_a_fall_is_a_new_climb) {
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {40, 0, 424};
  sb::NavLink l;
  l.to = 1;
  l.ladder = true;
  l.kind = sb::NavKind::walk;
  l.time_s = 3;
  g.links = {l};
  g.nodes[0].links = 1;
  g.lo = {-64, -64, 0};
  g.hi = {64, 64, 512};
  sb::Pilot p;
  sb::pilot_init(p, g, {}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.maxspeed = 300;
  s.onground = true;
  s.origin = g.nodes[0].origin;
  p.goal = 1;
  p.route = {0, 1};
  p.mode = sb::PilotMode::walk;
  const auto climb = [&](float to) {
    for (int up = 0; 24 + 2 * up < static_cast<int>(to); up++) {
      const auto z = static_cast<float>(24 + 2 * up);
      s.origin = {16, 0, z};
      s.velocity = {0, 0, 154};
      s.onground = z < 25;
      sb::pilot_step(p, s, 13);
      if (p.route.empty()) return z;
    }
    return to;
  };
  CHECK(climb(350) == 350);
  const float let_go = climb(400);
  CHECK_MSG(let_go == 400, "let go of the ladder at " + std::to_string(let_go));
  CHECK(p.climbing && sb::pilot_parts::plan_from(p, s) == 0);
}

// A ladder that stands higher than the floor it leads to (ware1's, slid up out of the pit): hung
// still on it level with that floor, he climbs on; one he is still rising on is walked over.
TEST(a_ladder_higher_than_its_floor_is_climbed_over_its_top) {
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {40, 0, 248};
  sb::NavLink l;
  l.to = 1;
  l.ladder = true;
  l.kind = sb::NavKind::walk;
  l.time_s = 2;
  g.links = {l};
  g.nodes[0].links = 1;
  g.lo = {-64, -64, 0};
  g.hi = {64, 64, 512};
  sb::Pilot p;
  sb::pilot_init(p, g, {}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.maxspeed = 300;
  s.onground = true;
  s.origin = g.nodes[0].origin;
  p.goal = 1;
  p.route = {0, 1};
  p.mode = sb::PilotMode::walk;
  float z = 24;
  for (int k = 0; k < 112; k++, z += 2) {
    s.origin = {16, 0, z};
    s.velocity = {0, 0, 154};
    s.onground = z < 25;
    sb::pilot_step(p, s, 13);
  }
  CHECK(!p.climbing);  // level with the floor: over onto it
  // Quake II's rule: on a ladder he rises only with his view up, else he hangs where he is.
  for (int k = 0; k < 60 && z < 300; k++) {
    s.origin = {16, 0, z};
    s.velocity = {0, 0, p.climbing ? 154.f : 0.f};
    sb::pilot_step(p, s, 13);
    if (p.climbing) z += 2;
  }
  CHECK_MSG(z >= 300, "he hung on the ladder at " + std::to_string(z) + ", level with its floor");
}

// A ladder left sideways onto a floor beside it under its top (cool1's, out of its shaft): he
// climbs past that floor to the height it is let go of, then goes across and stays with it in the
// fall.
TEST(a_ladder_left_sideways_is_let_go_of_over_the_floor_beside_it) {
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {0, 40, 212};
  sb::NavLink l;
  l.to = 1;
  l.ladder = true;
  l.kind = sb::NavKind::walk;
  l.time_s = 2;
  l.leave_z = 256;
  g.links = {l};
  g.nodes[0].links = 1;
  g.lo = {-64, -64, 0};
  g.hi = {64, 64, 512};
  sb::Pilot p;
  sb::pilot_init(p, g, {}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.maxspeed = 300;
  p.goal = 1;
  p.route = {0, 1};
  p.mode = sb::PilotMode::walk;
  float let_go = 0;
  for (float z = 24; z < 300 && let_go == 0; z += 2) {
    s.origin = {0, 0, z};
    s.velocity = {0, 0, 154};
    s.onground = z < 25;
    sb::pilot_step(p, s, 13);
    if (!p.climbing) let_go = z;
  }
  CHECK_MSG(let_go == 256, "he let go of the ladder at " + std::to_string(let_go));
  s.origin = {0, 12, 230};  // falling, not over the floor yet
  s.velocity = {0, 90, -120};
  sb::pilot_step(p, s, 13);
  CHECK_MSG(!p.climbing, "back at the ladder in the fall onto the floor beside it");
  s.origin = {0, 10, 190};  // past it: up the ladder again
  sb::pilot_step(p, s, 13);
  CHECK(p.climbing);
}

TEST(a_run_across_a_beam_s_mouth_is_braked_before_its_edge) {
  const Beam beam(16);
  sb::Pilot p;
  sb::pilot_init(p, beam.g, {}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.world = &beam.world;
  s.maxspeed = 320;
  s.onground = true;
  s.origin = {-40, 128, 24};
  CHECK(sb::pilot_go(p, sb::nav_nearest(beam.g, {480, 0, 24}), s));
  p.mode = sb::PilotMode::walk;
  const float floor = sb::pilot_parts::way_floor(p, s.origin, 96);
  CHECK_MSG(floor > -64 && floor < 24, "his way's floor " + std::to_string(floor));
  sb::WalkStart st;
  st.origin = s.origin;
  st.velocity = {320, 0, 0};
  st.pressed = {0, 1, 0};
  st.delay = 0.05f;
  st.horizon = 0.3f;
  sb::WalkKeys keys;
  sb::WalkSeen seen[sb::kWalkWays];
  bool flown = false;
  const sh::Vec3f aim{60, 128, 24};  // across the pit's corner
  CHECK(sb::foresee_walk(beam.world, st, aim, aim, keys, seen, flown) == sb::WalkWay::pursue);
  st.pit_z = floor;
  CHECK(sb::foresee_walk(beam.world, st, aim, aim, keys, seen, flown) != sb::WalkWay::pursue);
  CHECK(seen[0].falls);
  // Along the wide floor there is nothing to brake for.
  st.origin = {-400, 128, 24};
  CHECK(sb::foresee_walk(beam.world, st, {-300, 128, 24}, {-300, 128, 24}, keys, seen, flown) ==
        sb::WalkWay::pursue);
}

// A bank 30 over a strip of floor 128 wide, and a shaft 300 deep past the strip.
TEST(a_run_off_a_low_bank_sees_the_shaft_past_where_he_lands) {
  auto b = std::make_unique<Bench>();
  b->start({box({-512, -256, -64}, {0, 256, 30}), box({0, -256, -64}, {128, 256, 0}),
            box({128, -256, -400}, {1024, 256, -336})});
  const sh::Vec3f on{-40, 0, 54.1f};
  // From a stand the strip under the bank holds him; at a run he comes down by its far side.
  CHECK(!sb::ledge_ahead(b->sv, on, 0, 60, -1, 0, 0));
  CHECK(sb::ledge_ahead(b->sv, on, 0, 60, -1, 0, 320));
  // Back over the bank there is only floor.
  CHECK(!sb::ledge_ahead(b->sv, on, 180, 60, -1, 0, 320));
}

TEST(a_walkway_has_a_ledge_beside_it_and_a_floor_has_none) {
  auto b = std::make_unique<Bench>();
  b->start({box({-512, -256, -64}, {0, 256, 0}), box({0, -32, -16}, {512, 32, 0}),
            box({0, -256, -400}, {512, 256, -336})});
  CHECK(sb::ledge_beside(b->sv, {256, 0, 24.1f}, -1));
  CHECK(!sb::ledge_beside(b->sv, {-256, 0, 24.1f}, -1));
}

// base1's ledge over its first hall: over the landing of his drop, the place after it back the way
// he came, he pressed into the wall toward that one for nine seconds.
TEST(a_corner_below_him_is_come_down_to_before_it_is_turned) {
  sb::PilotSense s;
  const sh::Vec3f landing{0, 0, 24}, after{-64, 0, 24};
  s.origin = {-30, 0, 24};
  CHECK(ge::shooterbots::pilot_parts::corner_target(s, landing, after).x ==
        after.x);  // past it on its floor: turned
  s.origin.z = 160;
  CHECK(ge::shooterbots::pilot_parts::corner_target(s, landing, after).x == landing.x);
}
