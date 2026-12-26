// The pilot at a door (bot/brain/pilot_movers.hpp): whether a door's leaf stands across
// a way. A door sunk to within a step of the floor is walked over; one standing in the doorway is
// in the way; a jump down off a ledge over a door sunk level with the ledge (e1m4's trap room, its
// door lowered into the slime pit the bot jumps across) is not held by it, while a jump up past a
// door standing over the take-off still is. A platform that rises is waited for clear of its
// whole way; a ferry on the level is not. The route on or onto a mover is known (its floor unseen
// by the guards that read the static world), but not while it is waited for. A walk onto a moving
// platform from off it boards it (`board_free`); a walk across its top, a jump, or a plat does not.
// A lift parked up over the pool floor it is boarded from is in a swimmer's way (`swim_waits`).
// One waiting at a raised lift's foot steps back for a player under it (`let_out`). Under a lift in
// its pit he goes over the rim where a jump clears it (`over_pit_rim`, `leave_pit`), and a pillar
// raised in a fall's way is told (`stands_in_fall`).
// A swimmer whose way rides a plat waits beside its shaft while it is up (`swum_under`).
//
// A door that stands open with its leaf across one link is gone round by another
// (`round_open_leaf`); a plat that carries him through his goal is not stepped off
// (`carried_to_goal`); a floor sliding away is run along the side it goes to (`slid_with`).
//
// ge:summary Tests for the pilot's door check: sunk doors walked over and jumped from
// ge:keywords test pilot door leaf sunk jump drop take-off leaf_in_way mover_in_way trap lift rises
// ge:keywords route_on_mover ferry boards_platform board_free swim_waits pool swimmer parked-lift
// ge:keywords round_open_leaf carried_to_goal slid_with
// ge:keywords pilot_cars_away runs_out end-stop
// ge:keywords over_pit_rim leave_pit pit stands_in_fall pillar drop_pace
// ge:skill shooterbots testing
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"

#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/predict.hpp"
#include "shooter_loop_bench.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace pp = sb::pilot_parts;
using sb::Vec3f;

// e1m4's south door, lowered into the pit: its top 9 units over the trap room's floor (928).
constexpr Vec3f kSunkLo{641, -831, 795}, kSunkHi{895, -817, 937};
// The same door shut.
constexpr Vec3f kShutLo{641, -831, 929}, kShutHi{895, -817, 1071};

TEST(a_door_sunk_to_a_step_over_the_floor_is_walked_over) {
  const Vec3f a{680, -872, 952}, b{680, -840, 952};
  CHECK(!pp::leaf_in_way(a, b, false, kSunkLo, kSunkHi));
  CHECK(pp::leaf_in_way(a, b, false, kShutLo, kShutHi));
}

TEST(a_jump_down_off_the_ledge_over_a_sunk_door_is_not_held_by_it) {
  const Vec3f ledge{680, -840, 952}, far_floor{712, -648, 840};
  CHECK(!pp::leaf_in_way(ledge, far_floor, true, kSunkLo, kSunkHi));
  // Walked down instead, the way's floor is the lower end's: the leaf stands over it.
  CHECK(pp::leaf_in_way(ledge, far_floor, false, kSunkLo, kSunkHi));
  CHECK(pp::leaf_in_way(ledge, far_floor, true, kShutLo, kShutHi));
}

TEST(the_slot_between_a_shut_door_and_the_wall_beside_it_is_no_way_by) {
  // e4m2's gate: the door's leaf is short of the post by a hair more than a player is wide.
  constexpr Vec3f kDoorLo{17, -4, 0}, kDoorHi{80, 4, 128};
  const auto box = [](Vec3f lo, Vec3f hi) {
    ge::shooter::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const auto slot = [&](float wall) {  // the wall's face at -`wall` across from the way (x 0)
    const std::vector<ge::shooter::Brush> brushes = {box({-256, -256, -64}, {256, 256, 0}),
                                                     box({-256, -16, 0}, {-wall, 16, 128})};
    const auto point = ge::shooter::build_point_hull(brushes);
    const auto clip =
        ge::shooter::build_box_hull(brushes, ge::shooter::kPlayerMins, ge::shooter::kPlayerMaxs);
    ge::shooter::MoveWorld world;
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-256, -256, -64};
    world.solids[0].maxs = {256, 256, 128};
    world.count = 1;
    return pp::slot_beside(world, {0, -48, 24}, {0, 48, 24}, kDoorLo - Vec3f{2, 0, 0}, kDoorHi);
  };
  CHECK(slot(17));   // the wall a hair off him on the other side
  CHECK(!slot(64));  // room to step away from the door
}

TEST(a_walk_over_a_door_sunk_open_runs_on_into_the_jump_after_it) {
  // e1m4's ledge over the lava: the jump down starts at the lip, the sunk door under the walk to
  // it.
  sb::NavGraph g;
  sb::NavMover door;
  door.ent = 5;
  door.absmin = kShutLo;
  door.absmax = kShutHi;
  g.movers.push_back(door);
  sb::Pilot p;
  p.g = &g;
  sb::NavMover now = door;
  sb::PilotSense s;
  s.origin = {680, -872, 961};
  s.movers = {&now, 1};
  CHECK(!pp::runs_past(p, s, 5));  // shut
  now.absmin = kSunkLo;
  now.absmax = kSunkHi;
  CHECK(pp::runs_past(p, s, 5));   // sunk under his feet
  CHECK(pp::runs_past(p, s, -1));  // no mover at all
}

TEST(a_walk_a_step_down_off_a_plat_over_a_gate_sunk_beside_it_is_not_held_by_it) {
  // e3m2's gate beside the plat (lip 24): open, its top stands 25 over the floor beyond and 9
  // over the plat's top.
  constexpr Vec3f lo{417, 577, -85}, hi{543, 607, 25};
  const Vec3f plat{499, 638, 40}, beyond{520, 584, 24};
  CHECK(!pp::leaf_in_way(plat, beyond, false, lo, hi));
  // From the floor beyond, its top is more than a step up.
  CHECK(pp::leaf_in_way(beyond, plat, false, lo, hi));
}

TEST(a_walk_up_a_step_to_a_bar_sunk_past_its_head_is_not_held_by_it) {
  // e1m7's bar before the way out: sunk open, its top 9 over the step's head and 25 over its foot.
  constexpr Vec3f lo{775, 55, -87}, hi{793, 73, 9};
  const Vec3f foot{736, 64, 8}, head{768, 64, 24};
  CHECK(!pp::leaf_in_way(foot, head, false, lo, hi));
  // Standing up, it is in the way of the same walk.
  CHECK(pp::leaf_in_way(foot, head, false, {775, 55, -1}, {793, 73, 97}));
  // At the step's foot, its top is more than a step up.
  CHECK(pp::leaf_in_way(foot, head, false, {740, 55, -87}, {758, 73, 9}));
}

TEST(a_fall_down_a_shaft_past_a_bar_sunk_at_its_lip_is_not_held_by_it) {
  constexpr Vec3f lo{775, 55, -87}, hi{793, 73, 9};
  const Vec3f lip{800, 64, 24}, floor{832, 64, -1064};
  CHECK(pp::from_take_off(sb::NavKind::drop, floor, lo, hi));
  CHECK(!pp::leaf_in_way(lip, floor, true, lo, hi));
  // A hatch over the shaft itself is met by the fall, and a walk is never read from its start.
  CHECK(!pp::from_take_off(sb::NavKind::drop, floor, {800, 32, -16}, {864, 96, 0}));
  CHECK(!pp::from_take_off(sb::NavKind::walk, floor, lo, hi));
}

TEST(a_jump_up_past_a_door_standing_over_the_take_off_is_held) {
  const Vec3f low{712, -648, 840}, ledge{680, -840, 952};
  CHECK(pp::leaf_in_way(low, ledge, true, kSunkLo, kSunkHi));
}

TEST(a_platform_that_rises_is_waited_for_clear_of_its_whole_way_and_a_ferry_is_not) {
  // boss1's pillar up to the boss: built at its top stop, down 484 to its bottom one.
  sb::NavMover pillar;
  pillar.absmin = {-1128, -132, 1128};
  pillar.absmax = {-992, 4, 1624};
  pillar.rest = {1720, 832, 0};
  pillar.stops = {{1720, 832, 0}, {1720, 832, -484}};
  Vec3f lo, hi;
  CHECK(pp::rises(pillar, {-1060, -64, 700}, lo, hi));
  CHECK(lo.x == -1128 && hi.x == -992 && lo.z == 644 && hi.z == 1624);
  // A ferry between its stops on the level (boss1's to the button ledges) does not.
  sb::NavMover ferry;
  ferry.absmin = {-1156, 180, 1104};
  ferry.absmax = {-928, 246, 1120};
  ferry.stops = {{0, 0, 0}, {192, 0, 0}};
  CHECK(!pp::rises(ferry, {-1040, 210, 1150}, lo, hi));
}

TEST(a_raised_slab_over_his_way_down_is_waited_for_by_who_stands_on_it) {
  // e1m1's slab, called down by the button beside it: the way on is the floor it sinks to.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 43;
  rest.model = &kModel;
  rest.absmin = {-63, 513, -469};
  rest.absmax = {63, 639, -231};
  sb::NavMover now = rest;
  now.absmin.z += 230;
  now.absmax.z += 230;
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {48, 608, 24};  // on it raised
  g.nodes[1].origin = {16, 640, -216};
  g.nodes[1].mover = 43;
  g.nodes[2].origin = {80, 608, 24};  // off its side
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.origin = {16, 624, 24};
  s.onground = true;
  std::vector<sb::NavMover> movers = {now};
  s.movers = movers;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::drop;
  l.mover = 43;
  CHECK(pp::mover_in_way(p, s, l, 0, 1));
  l.to = 2;
  CHECK(!pp::mover_in_way(p, s, l, 0, 2));
}

TEST(a_ride_whose_plat_stands_raised_over_its_rider_is_waited_for_off_its_shaft_unless_it_sinks) {
  // e1m3's named plat t82: raised until fired, and a walker standing at its foot in the shaft
  // holds it up for good. The ride waits (and the wait takes him off the shaft) with
  // `ride_out_from_under`, without the rest of `under_plat`.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 38;
  rest.model = &kModel;
  rest.absmin = {421, -823, -351};
  rest.absmax = {619, -681, -341};
  sb::NavMover now = rest;
  now.absmin.z += 196;
  now.absmax.z += 196;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {520, -744, -317};  // on its top at its rest
  g.nodes[0].mover = 38;
  g.nodes[1].origin = {520, -744, -121};  // on its top raised
  g.nodes[1].ride = 38;
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.origin = {520, -744, -327};  // at the shaft's foot, under it
  s.onground = true;
  const std::vector<sb::NavMover> movers = {now};
  s.movers = movers;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::ride;
  l.mover = 38;
  p.set.ride_out_from_under = false;
  CHECK(!pp::mover_in_way(p, s, l, 0, 1));  // ridden as it stands: he never rises
  p.set.ride_out_from_under = true;
  CHECK(pp::mover_in_way(p, s, l, 0, 1));
  CHECK(pp::under_raised(p, s, 38));
  // Back at its rest it is boarded and ridden.
  const std::vector<sb::NavMover> down = {rest};
  s.movers = down;
  CHECK(!pp::mover_in_way(p, s, l, 0, 1));
  // A floor that sinks only when its button is pressed (e1m1's start lift) stands raised whoever
  // waits under it: not waited for off its shaft, so his way goes on to its button.
  g.movers[0].sinks = true;
  s.movers = movers;
  CHECK(!pp::mover_in_way(p, s, l, 0, 1));
  // One only a trigger in its car at the top calls (e3m2's lift): nothing brings it down to him,
  // so the ride waits, and the wait bars it.
  g.movers[0].top_called = true;
  CHECK(pp::mover_in_way(p, s, l, 0, 1));
}

}  // namespace

TEST(the_route_on_or_onto_a_mover_is_known_and_a_wait_for_it_is_not) {
  // Three nodes: the ledge, a ferry's top, the ledge beyond (boss1's ferries over the lava).
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[1].mover = 368;
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2};
  p.mode = sb::PilotMode::walk;
  p.k = 0;
  CHECK(sb::route_on_mover(p));  // onto it
  p.k = 1;
  CHECK(sb::route_on_mover(p));  // off it
  p.route = {0, 2};
  p.k = 0;
  CHECK(!sb::route_on_mover(p));  // no mover on the way
  p.route = {0, 1, 2};
  p.mode = sb::PilotMode::wait;  // waited for: the guards keep him on the ledge
  CHECK(!sb::route_on_mover(p));
}

TEST(a_rider_waits_at_the_rim_of_a_raft_that_is_nearest_the_floor_he_steps_off_onto) {
  // e3m6's raft, 128 a side, to and fro along y; the floor (node 1) lies off its south-east corner
  // at the south stop. Carried north, he waits over that corner, not where the route's node is.
  static const sb::BrushModel model{};
  sb::NavMover raft;
  raft.ent = 41;
  raft.model = &model;
  raft.absmin = {0, 0, -14};
  raft.absmax = {128, 128, 0};
  raft.stops = {{0, 0, 0}, {0, -352, 0}};
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {48, -256, 24};
  g.nodes[0].mover = 41;
  g.nodes[0].stop = 1;
  g.nodes[0].links = 1;
  g.nodes[1].origin = {144, -350, 24};
  g.movers = {raft};
  sb::NavLink off;
  off.to = 1;
  off.kind = sb::NavKind::walk;
  off.mover = 41;
  g.links = {off};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1};
  sb::PilotSense s;
  s.movers = g.movers;  // at the north stop
  s.onground = true;
  s.origin = {48, 96, 24};  // the node's place as the raft stands now
  pp::Want w;
  pp::wait_afloat(p, s, 41, 0, w);
  CHECK(w.forward > 0.1f && w.side > 0.1f);  // facing east: ahead, and to his right
  s.origin = {110, 20, 24};                  // there: he stands
  w = {};
  pp::wait_afloat(p, s, 41, 0, w);
  CHECK(w.forward == 0 && w.side == 0);
  // A jump off it starts at its node.
  g.links[0].kind = sb::NavKind::jump;
  s.origin = {48, 96, 24};
  pp::wait_afloat(p, s, 41, 0, w);
  CHECK(w.forward == 0 && w.side == 0);
}

TEST(a_rider_borne_past_his_stop_plans_again_where_the_train_stands_and_not_while_it_runs) {
  // e3m4's train over the well: he lined up for a jump off its first stop, and it had gone on to
  // the next, a step from where he was going.
  static const sb::BrushModel model{};
  sb::NavMover train;
  train.ent = 41;
  train.model = &model;
  train.absmin = {-64, -64, -16};
  train.absmax = {64, 64, 0};
  train.stops = {{0, 0, 0}, {192, 0, 0}};
  train.stop_wait_s = {4, 4};
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[0].mover = 41;
  g.nodes[1].origin = {288, 0, 24};
  g.movers = {train};
  sb::NavLink off;
  off.to = 1;
  off.kind = sb::NavKind::jump;
  off.mover = 41;
  off.stop = 0;
  sb::Pilot p;
  p.g = &g;
  p.clock_s = 10;
  p.mode = sb::PilotMode::wait;
  p.set.lip_walk = 1;
  const auto borne = [&](float at, double still_s) {
    sb::NavMover now = train;
    now.absmin.x += at;
    now.absmax.x += at;
    const std::vector<sb::NavMover> movers = {now};
    sb::Pilot::MoverSeen seen;
    seen.ent = 41;
    seen.at_s = p.clock_s - still_s;
    p.movers_seen[0] = seen;
    sb::PilotSense s;
    s.origin = {at, 0, 24};
    s.onground = true;
    s.movers = movers;
    return pp::borne_past(p, s, off, 0, 1);
  };
  CHECK(borne(192, 2));
  CHECK(!borne(192, 0));  // it only passes
  CHECK(!borne(0, 2));    // at the stop he steps off at
  CHECK(!borne(96, 2));   // held up between them
  p.set.lip_walk = 0;     // a match
  CHECK(!borne(192, 2));
  p.set.lip_walk = 1;
  g.movers[0].stop_wait_s = {4, 0};  // a corner it goes round
  CHECK(!borne(192, 2));
}

TEST(who_waits_at_a_lip_steps_back_from_it_and_goes_aside_only_along_the_floor) {
  const auto box = [](Vec3f lo, Vec3f hi) {
    ge::shooter::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const ge::shooter::ModelData floor =
      ge::shooter::build_brush_model({box({-256, -256, -64}, {0, 256, 0})});
  const ge::shooter::BrushModel map = floor.model();
  ge::shooter::MoveWorld world;
  sb::map_world(map, world);
  sb::Pilot p;
  p.mode = sb::PilotMode::wait;
  p.set.lip_walk = 1;
  sb::PilotSense s;
  s.world = &world;
  s.onground = true;
  s.origin = {8, 0, 24};  // facing east, his middle past the edge
  pp::Want w;
  CHECK(pp::wait_off_lip(p, s, w));
  CHECK(w.forward < 0);
  s.origin = {-100, 0, 24};
  w = {};
  CHECK(!pp::wait_off_lip(p, s, w));
  p.set.lip_walk = 0;
  s.origin = {8, 0, 24};
  CHECK(!pp::wait_off_lip(p, s, w));
  // Out of a lift's way: along the floor, and not over its edge.
  p.set.lip_walk = 1;
  s.origin = {-8, 0, 24};
  w.forward = 1;
  pp::clear_on_floor(p, s, {-1, 0, 0}, w);
  CHECK(w.forward < -0.9f);
  w.forward = 1;
  pp::clear_on_floor(p, s, {1, 0, 0}, w);
  CHECK(w.forward == 0 && w.side == 0);
  s.origin.z = 24 + 40;  // up on a plat over the hall's floor: down beside it
  s.origin.x = -100;
  w.forward = 1;
  pp::clear_on_floor(p, s, {-1, 0, 0}, w);
  CHECK(w.forward < -0.9f);
}

TEST(a_walk_onto_a_moving_platform_from_off_it_boards_it_and_one_across_its_top_does_not) {
  // boss1's train between its two stops over the lava, the ledge (node 0), its top (1, 2).
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[1].mover = g.nodes[2].mover = 368;
  sb::NavMover train;
  train.ent = 368;
  train.stops = {{-192, -2, 0}, {0, -2, 0}};
  static const sb::BrushModel model{};
  train.model = &model;
  g.movers = {train};
  sb::NavLink onto;
  onto.kind = sb::NavKind::walk;
  onto.mover = 368;
  onto.stop = 1;
  CHECK(pp::boards_platform(g, onto, 0, 1));
  CHECK(!pp::boards_platform(g, onto, 1, 2));  // across its top
  sb::NavLink jump = onto;
  jump.kind = sb::NavKind::jump;
  CHECK(!pp::boards_platform(g, jump, 0, 1));  // a jump is the gap's to guard
  g.movers[0].stops.resize(1);                 // one stop: a plat, not a moving platform
  CHECK(!pp::boards_platform(g, onto, 0, 1));
}

TEST(a_run_off_a_moving_platforms_top_is_free_of_the_guard_till_it_has_sunk) {
  // ware2's: off its highest stop, 88 up, over a slit to the floor at 24.
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {720, -644, 88};
  g.nodes[0].mover = 372;
  g.nodes[1].origin = {736, -768, 24};
  sb::NavMover train;
  train.ent = 372;
  train.stops = {{0, 0, 252}, {0, -128, 252}};
  static const sb::BrushModel model{};
  train.model = &model;
  g.movers = {train};
  sb::NavLink off;
  off.kind = sb::NavKind::walk;
  off.mover = 372;
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.origin = {726, -650, 80};
  CHECK(pp::leaves_platform(p, s, off, 0, 1));
  CHECK(!pp::leaves_platform(p, s, off, 1, 0));  // onto it
  s.origin.z = 30;
  CHECK(!pp::leaves_platform(p, s, off, 0, 1));  // gone down with it
  s.origin.z = 80;
  g.nodes[1].mover = 372;
  CHECK(!pp::leaves_platform(p, s, off, 0, 1));  // across its top
}

TEST(a_step_off_a_platform_waits_for_nothing_once_he_is_past_its_edge) {
  // ware2's platform gone on from the stop while he is in the air beside it, and on the ledge.
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {720, -644, 88};
  g.nodes[0].mover = 372;
  g.nodes[1].origin = {736, -768, 24};
  static const sb::BrushModel model{};
  sb::NavMover rest;
  rest.ent = 372;
  rest.model = &model;
  rest.absmin = {688, -708, 40};
  rest.absmax = {752, -580, 64};
  rest.stops = {{0, 0, 0}, {0, 512, 0}};
  g.movers = {rest};
  sb::NavMover gone = rest;
  gone.absmin.y += 64;
  gone.absmax.y += 64;
  const std::vector<sb::NavMover> movers = {gone};
  sb::NavLink off;
  off.to = 1;
  off.mover = 372;
  off.stop = 0;
  sb::Pilot p;
  p.g = &g;
  p.set.board_free = true;
  sb::PilotSense s;
  s.movers = movers;
  s.origin = {730, -640, 88};
  s.onground = true;
  CHECK(pp::mover_in_way(p, s, off, 0, 1));  // on it still: it left the stop with him
  s.origin = {730, -720, 70};
  s.onground = false;
  CHECK(!pp::mover_in_way(p, s, off, 0, 1));  // in the air past its edge
  s.origin = {736, -760, 24};
  s.onground = true;
  CHECK(!pp::mover_in_way(p, s, off, 0, 1));  // down there
}

TEST(a_lift_that_never_stands_still_is_left_as_it_passes_the_floor) {
  // fact2's car up its shaft, the floor (its top at 0) to the east, its lintel at 128.
  const auto box = [](Vec3f lo, Vec3f hi) {
    ge::shooter::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const ge::shooter::ModelData shaft = ge::shooter::build_brush_model(
      {box({48, -64, -512}, {256, 64, 0}), box({48, -64, 128}, {256, 64, 512})});
  const ge::shooter::BrushModel map = shaft.model();
  ge::shooter::MoveWorld world;
  sb::map_world(map, world);
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[0].mover = 119;
  g.nodes[1].origin = {96, 0, 24};
  static const sb::BrushModel model{};
  sb::NavMover rest;
  rest.ent = 119;
  rest.model = &model;
  rest.speed = 100;
  rest.absmin = {-48, -48, -16};
  rest.absmax = {48, 48, 0};
  rest.stops = {{0, 0, 0}, {0, 0, 512}};
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  const auto off = [&](float up) {
    sb::NavMover now = rest;
    now.absmin.z += up;
    now.absmax.z += up;
    const std::vector<sb::NavMover> movers = {now};
    sb::PilotSense s;
    s.world = &world;
    s.movers = movers;
    s.onground = true;
    s.origin = {0, 0, 24 + up};
    return pp::steps_off_now(p, s, rest, g.nodes[1]);
  };
  CHECK(!off(-120));  // far under it yet
  CHECK(off(-30));    // run at: a step up by the time he is at the edge
  CHECK(off(0));
  CHECK(off(60));    // past it, and dropped onto it
  CHECK(!off(80));   // his head at the lintel
  CHECK(!off(200));  // gone by
}

TEST(a_node_under_a_belts_slab_is_reached_on_the_slab) {
  // ware2's ramp: the nodes on the ramp, small trains with their tops 14 over it.
  sb::NavGraph g;
  g.nodes.resize(1);
  g.nodes[0].origin = {1216, -800, 101};
  static const sb::BrushModel model{};
  sb::NavMover slab;
  slab.ent = 379;
  slab.model = &model;
  slab.absmin = {1184, -824, 67};
  slab.absmax = {1248, -776, 91};
  slab.stops = {{0, 0, 0}, {64, 0, 16}};
  g.movers = {slab};
  sb::Pilot p;
  p.g = &g;
  p.route = {0};
  p.set.board_free = true;
  sb::PilotSense s;
  s.movers = g.movers;
  s.origin = {1214, -797, 115};
  s.onground = true;
  CHECK(pp::reached(p, s, 0));
  s.origin.z = 125;
  CHECK(!pp::reached(p, s, 0));  // over it, on something else
  s.origin.z = 115;
  g.movers.clear();
  s.movers = {};
  CHECK(!pp::reached(p, s, 0));  // on no belt
}

TEST(a_jump_onto_a_pump_is_flown_to_land_while_it_is_down) {
  // cool1's pump: half a second at the bottom, 68 up at 70 units/s and straight back down.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover pump;
  pump.ent = 38;
  pump.model = &kModel;
  pump.absmin = {-44, -44, -108};
  pump.absmax = {44, 44, 0};
  pump.stops = {{0, 0, 0}, {0, 0, 68}};
  pump.stop_wait_s = {0.5f, 0};
  pump.speed = 70;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, -186, 12};
  g.nodes[1].origin = {0, 0, 24};
  g.nodes[1].mover = 38;
  g.movers = {pump};
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::jump;
  l.mover = 38;
  l.stop = 0;
  l.speed = 300;
  sb::Pilot p;
  p.g = &g;
  p.clock_s = 10;
  sb::PilotSense s;  // at the run-up's start, 64 behind: 0.93 s from landing
  s.origin = {0, -250, 12};
  s.onground = true;
  const auto waits = [&](float over, double moved_s, bool up) {
    sb::NavMover now = pump;
    now.absmin.z += over;
    now.absmax.z += over;
    const std::vector<sb::NavMover> movers = {now};
    s.movers = movers;
    sb::Pilot::MoverSeen seen;
    seen.ent = 38;
    seen.z = now.absmin.z;
    seen.moved_at = p.clock_s - moved_s;
    seen.up = up;
    p.movers_seen[0] = seen;
    CHECK(!pp::mover_in_way(p, s, l, 0, 1));  // held at the start, not sent aside
    return pp::jump_out_of_step(p, s, l, 0, 1);
  };
  CHECK(!waits(40, 0, false));  // on its way down, there in 0.57 s for half a second
  CHECK(waits(0, 0.2, false));  // down there, and gone again as he lands
  CHECK(waits(20, 0, true));    // on its way up, over his feet as he comes
  CHECK(!waits(66, 0, false));  // turned: down as he lands
  // A pump that waits as long as any platform is caught as it stands there.
  pump.stop_wait_s = {3, 0};
  g.movers = {pump};
  s.movers = g.movers;
  CHECK(!pp::jump_out_of_step(p, s, l, 0, 1));
}

TEST(a_swimmer_stood_on_a_barrel_over_his_way_down_walks_off_its_nearest_side) {
  sb::NavMover barrel;
  barrel.ent = 105;
  barrel.absmin = {-720, 1283, -91};
  barrel.absmax = {-646, 1357, -27};
  const std::vector<sb::NavMover> movers = {barrel};
  sb::Pilot p;
  sb::PilotSense s;
  s.movers = movers;
  s.origin = {-683, 1340, -3};
  s.onground = true;
  pp::Want w;
  const Vec3f down{-683, 1336, -120};
  CHECK(pp::off_what_floats(p, s, down, w));
  CHECK(w.yaw == 90 && w.forward == 1 && p.brink_free);  // the side 33 off, not the one 90 off
  s.origin.z = 40;                                       // over it, not on it
  sb::Pilot q;
  CHECK(!pp::off_what_floats(q, s, down, w) && !q.brink_free);
  // A way down far from under it is not barred by it.
  s.origin.z = -3;
  CHECK(!pp::off_what_floats(q, s, {-300, 1336, -120}, w) && !q.brink_free);
}

TEST(a_lift_parked_over_the_pool_floor_it_is_boarded_from_is_in_a_swimmers_way) {
  // e1m2's pool under the middle lift: the lift is boarded from the pool's floor, its rest down
  // there (the nav's box), and it stands raised now, its box over the floor node swum to.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 189;
  rest.model = &kModel;
  rest.absmin = {1200, 0, -120};
  rest.absmax = {1330, 130, 82};
  sb::NavMover now = rest;
  now.absmin.z += 192;
  now.absmax.z += 192;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {1360, 64, 104};  // a swim node beside the shaft
  g.nodes[0].swim = g.nodes[0].wet = true;
  g.nodes[1].origin = {1264, 64, 92};  // the floor node on the lift's top at its rest
  g.nodes[1].wet = true;
  g.nodes[1].mover = 189;
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.origin = {1360, 64, 120};
  s.waterlevel = 3;
  const std::vector<sb::NavMover> movers = {now};
  s.movers = movers;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::swim;
  CHECK(pp::mover_in_way(p, s, l, 0, 1, true));    // the swimmer's look: the lift is in the way
  CHECK(!pp::mover_in_way(p, s, l, 0, 1, false));  // without it (Quake's walkers) it is not
  CHECK(!pp::mover_in_way(p, s, l, 0, 1));         // the settings' own (under_plat off)
  // Back at its rest, the floor is free to swim down onto.
  const std::vector<sb::NavMover> down = {rest};
  s.movers = down;
  CHECK(!pp::mover_in_way(p, s, l, 0, 1, true));
}

TEST(a_swimmer_whose_route_rides_a_plat_waits_out_of_the_way_under_it_while_it_is_up) {
  // train's flooded shaft: the plat rests at the bottom and stands 684 up; a touch in its field
  // under it holds it there.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 219;
  rest.model = &kModel;
  rest.absmin = {-68, -56, -1044};
  rest.absmax = {68, 56, -1004};
  rest.travel = {0, 0, 684};
  sb::NavMover up = rest;
  up.absmin.z += 684;
  up.absmax.z += 684;
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {0, 200, -980};  // beside it
  g.nodes[1].origin = {0, 0, -980};    // over its top at its rest
  g.nodes[2].origin = {0, 0, -296};    // up there
  g.nodes[3].origin = {200, 200, -980};
  g.nodes[0].swim = g.nodes[1].swim = g.nodes[3].swim = true;
  const auto link = [&](int32_t from, int32_t to, sb::NavKind kind, int32_t mover) {
    sb::NavLink l;
    l.to = to;
    l.kind = kind;
    l.mover = mover;
    g.nodes[static_cast<size_t>(from)].first_link = static_cast<int32_t>(g.links.size());
    g.nodes[static_cast<size_t>(from)].links = 1;
    g.links.push_back(l);
  };
  link(0, 1, sb::NavKind::swim, -1);
  link(1, 2, sb::NavKind::ride, 219);
  link(3, 0, sb::NavKind::swim, -1);
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  p.route = {3, 0, 1, 2};
  p.k = 1;
  sb::PilotSense s;
  s.origin = g.nodes[0].origin;
  s.waterlevel = 3;
  const std::vector<sb::NavMover> raised = {up}, down = {rest};
  s.movers = raised;
  CHECK(pp::swum_under(p, s, 1) == -1);  // only when the pilot is told to wait (`swim_waits`)
  p.set.swim_waits = true;
  CHECK(pp::swum_under(p, s, 1) == 219);  // the next node lies under it
  p.k = 0;
  CHECK(pp::swum_under(p, s, 0) == -1);  // on his way there, still well beside it: swum on
  s.origin = {0, 0, -900};
  CHECK(pp::swum_under(p, s, 0) == 219);  // under it himself: out of its way
  s.movers = down;
  CHECK(pp::swum_under(p, s, 1) == -1);  // down at its rest: boarded
  p.route = {3, 0};
  s.movers = raised;
  CHECK(pp::swum_under(p, s, 0) == -1);  // a way that never rides it passes under it
}

TEST(a_rider_with_his_box_over_the_plats_edge_steps_in_and_one_well_on_it_does_not) {
  sb::NavMover plat;
  plat.ent = 5;
  plat.absmin = {-49, -49, -17};
  plat.absmax = {49, 49, 1};
  sb::Pilot p;
  p.set.whole_ride = true;
  sb::PilotSense s;
  s.movers = std::span<const sb::NavMover>(&plat, 1);
  s.onground = true;
  s.origin = {40, 0, 24};
  Vec3f spot{40, 0, 24};
  CHECK(pp::over_plat_edge(p, s, 5, spot));
  // The place he steps to has his whole box on the top, with a little to spare.
  CHECK(spot.x + 16 < 48 && spot.y == 0);
  s.origin = {20, 0, 24};
  CHECK(!pp::over_plat_edge(p, s, 5, spot));
  s.origin = {80, 0, 24};  // not on it yet
  CHECK(!pp::over_plat_edge(p, s, 5, spot));
  s.origin = {40, 0, 24};
  p.set.whole_ride = false;
  CHECK(!pp::over_plat_edge(p, s, 5, spot));
}

TEST(before_a_shut_door_he_starts_from_the_floor_on_his_own_side_of_it) {
  // A floor south, the doorway's node (y 32) and the floor north, 32 apart; door 7 across the
  // doorway, on both its links. South goes on, away from it.
  sb::NavGraph g;
  const auto add = [&](float y, std::initializer_list<std::pair<int32_t, int32_t>> links) {
    sb::NavNode n;
    n.origin = {0, y, 24};
    n.first_link = static_cast<int32_t>(g.links.size());
    n.links = static_cast<int32_t>(links.size());
    for (const auto& [to, mover] : links) {
      sb::NavLink l;
      l.to = to;
      l.kind = sb::NavKind::walk;
      l.mover = mover;
      g.links.push_back(l);
    }
    g.nodes.push_back(n);
  };
  add(0, {{1, 7}, {3, -1}});
  add(32, {{0, 7}, {2, 7}});
  add(64, {{1, 7}, {4, -1}});
  add(-32, {{0, -1}});
  add(96, {{2, -1}});
  const int32_t shut[1] = {7};
  CHECK(pp::beside_shut(g, 1, {0, 23, 24}, shut) == 0);  // he stands south of the leaf
  CHECK(pp::beside_shut(g, 1, {0, 41, 24}, shut) == 2);  // and north of it
  CHECK(pp::beside_shut(g, 1, {0, 23, 24}, {}) == 1);    // open: the doorway's own node
  CHECK(pp::beside_shut(g, 0, {0, 10, 24}, shut) == 0);  // a way off left: as it was
  // The doorway a sill 20 over the floor north of it: he steps down off it, and off no ledge.
  g.links[3].kind = sb::NavKind::drop;
  g.nodes[2].origin.z = 4;
  CHECK(pp::beside_shut(g, 1, {0, 41, 24}, shut) == 2);
  g.nodes[2].origin.z = -40;
  CHECK(pp::beside_shut(g, 1, {0, 41, 24}, shut) != 2);
}

TEST(a_swimmer_pressed_to_a_shut_gate_starts_from_the_water_on_his_side) {
  // train's: the water's cells 32 apart through a gate, the one in it his nearest.
  sb::NavGraph g;
  g.nodes.resize(3);
  std::vector<sb::NavExtraLink> links;
  for (int32_t i = 0; i < 3; i++) {
    g.nodes[static_cast<size_t>(i)].origin = {0, static_cast<float>(32 * i), -100};
    g.nodes[static_cast<size_t>(i)].swim = true;
  }
  for (const auto& [a, b] : {std::pair{0, 1}, {1, 0}, {1, 2}, {2, 1}})
    links.push_back({a, b, sb::NavKind::swim, 1});
  sb::nav_add_links(g, links);
  for (sb::NavLink& l : g.links) l.mover = 7;
  sb::NavNode off;  // on south, away from the gate
  off.origin = {0, -32, -100};
  off.swim = true;
  g.nodes.push_back(off);
  const sb::NavExtraLink on[] = {{0, 3, sb::NavKind::swim, 1}, {3, 0, sb::NavKind::swim, 1}};
  sb::nav_add_links(g, on);
  const int32_t shut[1] = {7};
  CHECK(pp::beside_shut(g, 1, {0, 20, -100}, shut, {}, true) == 0);
  CHECK(pp::beside_shut(g, 1, {0, 20, -100}, shut) == 1);  // on his feet no water is a start
}

TEST(a_step_the_guard_never_lets_him_take_is_missed_and_so_are_those_beside_it) {
  // A walk, then a drop: given up on, the drop is off his ways and the walk is not.
  sb::NavGraph g;
  g.nodes.resize(4);
  for (int32_t i = 0; i < 4; i++)
    g.nodes[static_cast<size_t>(i)].origin = {static_cast<float>(200 * i), 0, i < 2 ? 280.f : 24.f};
  const sb::NavExtraLink links[] = {
      {0, 1, sb::NavKind::walk, 1}, {1, 2, sb::NavKind::drop, 1}, {2, 3, sb::NavKind::walk, 1}};
  sb::nav_add_links(g, links);
  sb::Pilot p;
  p.g = &g;
  p.set.give_up = p.set.jumper.cuts_all = true;  // as a campaign's bot has it
  p.route = {0, 1, 2, 3};
  p.mode = sb::PilotMode::walk;
  CHECK(!sb::pilot_way(p, 0, 3).nodes.empty());
  sb::pilot_give_up_step(p);
  CHECK(p.route.empty() && p.mode == sb::PilotMode::idle);
  CHECK(!sb::pilot_way(p, 0, 1).nodes.empty());
  CHECK(sb::pilot_way(p, 0, 3).nodes.empty());
  // Forgiven only where nothing else leads on: it is the last one missed, and the only way.
  sb::pilot_forgive(p, 0, 1);
  CHECK(sb::pilot_way(p, 0, 3).nodes.empty());
  sb::pilot_forgive(p, 0, 3);
  CHECK(!sb::pilot_way(p, 0, 3).nodes.empty());
}

TEST(of_a_lift_that_goes_on_level_only_the_straight_leg_by_him_is_in_the_way) {
  // e3m4's well: up it, level over the wall, and down on the far side.
  sb::NavMover m;
  m.absmin = {-32, -32, 0};
  m.absmax = {32, 32, 16};
  m.stops = {{0, 0, 0}, {0, 0, 400}, {600, 0, 400}, {600, 0, 100}};
  Vec3f lo, hi;
  CHECK(pp::rises(m, {50, 0, 0}, lo, hi));
  CHECK(lo.x == -32 && hi.x == 32 && lo.z == 0 && hi.z == 416);
  CHECK(pp::rises(m, {580, 0, 0}, lo, hi));
  CHECK(lo.x == 568 && lo.z == 100);
  m.stops = {{0, 0, 0}, {600, 0, 0}};
  CHECK(!pp::rises(m, {0, 0, 0}, lo, hi));  // a ferry on the level
}

TEST(a_teleporter_that_has_just_sent_him_is_behind_him_on_the_route) {
  sb::NavGraph g;
  for (const Vec3f at : {Vec3f{0, 0, 24}, Vec3f{1000, 0, 24}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1};
  sb::PilotSense s;
  s.origin = {1010, 0, 24};
  CHECK(pp::sent_there(p, s, 0));
  s.origin = {40, 0, 24};
  CHECK(!pp::sent_there(p, s, 0));
}

namespace {

// A walk east through a doorway: three nodes 32 apart, the door the mover of the first link.
struct Doorway {
  sb::NavGraph g;
  sb::Pilot p;
  sb::PilotSense s;
  Doorway() {
    g.nodes.resize(3);
    for (int32_t i = 0; i < 3; i++) {
      g.nodes[static_cast<size_t>(i)].origin = {static_cast<float>(32 * i), 0, 24};
      g.nodes[static_cast<size_t>(i)].first_link = i;
      g.nodes[static_cast<size_t>(i)].links = i < 2 ? 1 : 0;
    }
    for (int32_t i = 0; i < 2; i++) {
      sb::NavLink l;
      l.to = i + 1;
      l.mover = i == 0 ? 7 : -1;
      g.links.push_back(l);
    }
    p.g = &g;
    p.route = {0, 1, 2};
    s.onground = true;
  }
};

}  // namespace

TEST(past_the_node_in_an_open_doorway_he_is_on_the_next_link) {
  Doorway d;
  d.s.origin = {44, 0, 24};
  CHECK(pp::nearer_on(d.p, d.s));
  d.s.origin = {20, 0, 24};  // not through it yet
  CHECK(!pp::nearer_on(d.p, d.s));
  d.g.nodes[1].ride = 0;  // a lift's: ridden, not walked through
  d.s.origin = {44, 0, 24};
  CHECK(!pp::nearer_on(d.p, d.s));
}

// ware1's plat, 56 by 64: keys held until he stood at its middle, his run took him off it.
TEST(a_riders_run_at_the_middle_carries_him_there_with_the_keys_let_go) {
  sb::PilotSense s;
  s.origin = {0, 0, 24};
  s.velocity = {200, 0, 0};
  CHECK(pp::coasts_to(s, {30, 0, 24}, 30));
  CHECK(!pp::coasts_to(s, {60, 0, 24}, 60));   // too far to coast
  CHECK(!pp::coasts_to(s, {-30, 0, 24}, 30));  // running away from it
  s.velocity = {};
  CHECK(!pp::coasts_to(s, {30, 0, 24}, 30));
  CHECK(pp::coasts_to(s, {0, 0, 24}, 0));
}

TEST(an_open_door_whose_leaf_stands_across_one_way_is_gone_round_by_the_other) {
  // A door slid along its wall: open, its leaf is across the first of two links through it.
  sb::NavMover door;
  door.ent = 7;
  door.absmin = {-64, -8, 0};
  door.absmax = {0, 8, 96};
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {-32, -40, 24}, g.nodes[1].origin = {-32, 40, 24};
  g.nodes[2].origin = {64, -40, 24}, g.nodes[3].origin = {64, 40, 24};
  g.links.resize(2);
  g.links[0].to = 1, g.links[1].to = 3;
  g.links[0].mover = g.links[1].mover = 7;
  g.nodes[0].first_link = 0, g.nodes[0].links = 1;
  g.nodes[2].first_link = 1, g.nodes[2].links = 1;
  g.movers = {door};
  sb::Pilot p;
  p.g = &g;
  CHECK(!pp::round_open_leaf(p, door, 0.1f));  // only just seen
  CHECK(!pp::round_open_leaf(p, door, 0.1f));
  CHECK(pp::round_open_leaf(p, door, 0.1f) || pp::round_open_leaf(p, door, 0.1f));
  CHECK(p.cut.size() == 1 && p.cut[0].from == 0 && p.cut[0].to == 1);
  // Across both, there is no other way yet: it is waited for.
  p.cut.clear();
  door.absmax.x = 128;
  for (int i = 0; i < 4; i++) CHECK(!pp::round_open_leaf(p, door, 0.2f));
  CHECK(p.cut.empty());
}

TEST(carried_through_his_goal_by_a_lift_his_touch_called_he_keeps_still) {
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 9;
  rest.model = &kModel;
  rest.absmin = {-64, -64, -200}, rest.absmax = {64, 64, -192};
  rest.travel = {0, 0, 200};
  rest.by_touch = true;
  sb::NavGraph g;
  g.nodes.resize(1);
  g.nodes[0].origin = {0, 0, -168};
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  p.goal = 0;
  sb::NavMover now = rest;
  sb::PilotSense s;
  s.origin = {20, 0, -168};
  s.movers = {&now, 1};
  CHECK(!pp::carried_to_goal(p, s));  // at rest
  now.absmin.z += 40, now.absmax.z += 40, s.origin.z += 40;
  CHECK(pp::carried_to_goal(p, s));
  s.origin.x = 200;  // beside it
  CHECK(!pp::carried_to_goal(p, s));
}

TEST(on_a_floor_that_slides_away_he_runs_on_along_the_side_it_goes_to) {
  sb::NavGraph g;
  g.nodes.resize(4);
  for (int i = 0; i < 4; i++)
    g.nodes[static_cast<size_t>(i)].origin = {static_cast<float>(i) * 100, 0, 24};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2, 3};
  CHECK(pp::slid_with(p, {0, 0, 24}, {50, 0, 24}).x == 50);  // a floor that stays
  p.floor_goes = {0, -75, 0};
  const Vec3f to = pp::slid_with(p, {0, 0, 24}, {50, 0, 24});
  CHECK(to.x == 300 && to.y < -16);
  CHECK(pp::slid_with(p, {0, -60, 24}, {50, 0, 24}).y == -60);  // by the wall: never back from it
}

TEST(a_floor_hung_half_way_on_the_one_under_it_is_over_him_and_one_at_rest_is_not) {
  // bunk1's crusher floor over the pit it fills: raised at rest, 120 down. Come down on a partner
  // in the pit it stops on him; standing still there it is no lift at rest, and he gets out.
  static const ge::shooter::BrushModel kModel{};
  sb::NavMover rest;
  rest.ent = 9;
  rest.model = &kModel;
  rest.absmin = {264, -1016, -128};
  rest.absmax = {376, -904, 0};
  rest.travel = {0, 0, -120};
  sb::NavGraph g;
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  p.set.under_plat = true;
  sb::PilotSense s;
  s.origin = {368, -1008, -112};
  s.onground = true;
  sb::NavMover now = rest;
  s.movers = {&now, 1};
  CHECK(pp::over_him(p, s, 0) == nullptr);  // raised: nothing on its way
  now.absmin.z -= 60;
  now.absmax.z -= 60;
  CHECK(pp::over_him(p, s, 0) == g.movers.data());  // held on him, never seen to move since
}

TEST(afloat_under_a_rim_too_high_to_climb_his_plan_starts_in_the_water) {
  // e1m4's well: the water's top 50 under the floor round it, the nearest node that floor's.
  namespace sh = ge::shooter;
  sh::Brush rim;
  rim.planes = {{{1, 0, 0}, 128},  {{-1, 0, 0}, 128}, {{0, 1, 0}, 0},
                {{0, -1, 0}, 128}, {{0, 0, 1}, 0},    {{0, 0, -1}, 256}};
  const std::vector<sh::Brush> brushes{rim};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-128, -128, -256};
  world.solids[0].maxs = {128, 0, 0};
  world.count = 1;

  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, -18, 24};  // on the rim
  g.nodes[1].origin = {0, 40, -56};  // in the well
  g.nodes[2].origin = {0, 50, -36};  // nearer, but no way leaves it
  g.nodes[1].swim = g.nodes[2].swim = true;
  g.nodes[0].links = g.nodes[1].links = 1;
  g.set.spacing = 512;
  g.lo = {-256, -256, 0};
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {2};
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.world = &world;
  s.origin = {0, 20, -26};
  s.waterlevel = 2;
  CHECK(pp::from_the_water(p, s, 0) == 1);
  s.origin.z = -10;  // the rim in reach of a jump out
  CHECK(pp::from_the_water(p, s, 0) == 0);
  s.origin.z = -26;
  s.waterlevel = 0;  // falling past it, no water
  CHECK(pp::from_the_water(p, s, 0) == 0);
}

TEST(waiting_at_a_raised_lift_he_steps_back_for_a_player_under_it) {
  // command's lift: the leader stood in the pit's one way out, and his helpers under the lift held
  // it up for good.
  namespace sh = ge::shooter;
  sh::Brush floor;
  floor.planes = {{{1, 0, 0}, 512},  {{-1, 0, 0}, 512}, {{0, 1, 0}, 512},
                  {{0, -1, 0}, 512}, {{0, 0, 1}, 0},    {{0, 0, -1}, 64}};
  const std::vector<sh::Brush> brushes{floor};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-512, -512, -64};
  world.solids[0].maxs = {512, 512, 0};
  world.count = 1;

  sb::NavGraph g;
  sb::NavMover lift;
  lift.ent = 5;
  static const sh::BrushModel kModel{};
  lift.model = &kModel;
  lift.absmin = {-64, -64, 0};
  lift.absmax = {64, 64, 8};
  lift.stops.resize(1);
  g.movers.push_back(lift);
  sb::Pilot p;
  p.g = &g;
  sb::NavMover now = lift;
  now.absmin.z += 256;
  now.absmax.z += 256;
  sb::PilotSense s;
  s.world = &world;
  s.movers = {&now, 1};
  s.onground = true;
  s.origin = {96, 0, 24};
  const sb::OtherBox under[1] = {{{40, 0, 24}, {}}};
  pp::Want w;
  CHECK(!pp::let_out(p, s, 5, w));  // no one under it
  s.others = under;
  p.yaw = 180;  // facing the lift
  CHECK(pp::let_out(p, s, 5, w) && w.forward < -0.9f);
  // A hollow one, its frame down to the floor while it is up (e3m7's): he is under its top.
  now.absmin.z = 1;
  now.absmax.z = 160;
  sb::NavMover& at_rest = g.movers[0];
  at_rest.absmin.z = -159;
  at_rest.absmax.z = 0;
  CHECK(pp::let_out(p, s, 5, w));
  at_rest = lift;
  now.absmin.z = 256;
  now.absmax.z = 264;
  s.origin.x = 140;  // clear already
  CHECK(!pp::let_out(p, s, 5, w));
  s.origin.x = 96;
  now = lift;  // down: they ride it
  CHECK(!pp::let_out(p, s, 5, w));
}

// jail1's flooded corridor: out of the water onto the floor beside the node, he is past it; turned
// back for its point he ran into the water again.
TEST(climbed_out_of_the_water_beside_the_node_he_is_past_it) {
  Doorway d;
  d.g.links[0].mover = -1;
  d.g.nodes[0].swim = true;
  d.s.origin = {32, 26, 24};
  CHECK(pp::passed(d.p, d.s, 0));
  d.s.waterlevel = 1;  // still in it
  CHECK(!pp::passed(d.p, d.s, 0));
  d.s.waterlevel = 0;
  d.g.nodes[0].swim = false;  // a walk along the floor goes to its point as ever
  CHECK(!pp::passed(d.p, d.s, 0));
}

// jail4's hole to its cell: a new goal back the way he came, given him lying in it, found no node
// and no way, and he lay there for the rest of the map.
TEST(a_new_goal_given_in_a_crawlway_is_planned_from_its_ends) {
  const auto box = [](Vec3f lo, Vec3f hi) {
    ge::shooter::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  ge::shooter::ModelData data = ge::shooter::build_brush_model(
      {box({-512, -512, -64}, {512, 512, 0}), box({32, -256, 32}, {224, 256, 264})});
  ge::shooter::BrushModel model = data.model();
  ge::shooter::MoveWorld world;
  ge::shooter::client_world(model, nullptr, 0, nullptr, 0, world);
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {256, 0, 24};
  g.links.resize(2);
  g.scripts.resize(2);
  for (int32_t a = 0; a < 2; a++) {
    const auto i = static_cast<size_t>(a);
    g.nodes[i].first_link = a;
    g.nodes[i].links = 1;
    g.links[i].to = 1 - a;
    g.links[i].kind = sb::NavKind::script;
    g.links[i].time_s = 2;
    g.links[i].script = a;
    for (int x = 0; x <= 256; x += 16)
      g.scripts[i].steps.push_back(
          {{static_cast<float>(a == 0 ? x : 256 - x), 0, 24}, false, true});
  }
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.world = &world;
  s.onground = true;
  s.origin = {130, 2, 24};
  CHECK(sb::pilot_go(p, 0, s));
  CHECK(p.route.size() == 2 && p.route[0] == 1 && p.route[1] == 0);
  CHECK(p.script_from == 1 && p.script_step == 9);  // the step past the one beside him
}

TEST(come_down_on_a_ledge_below_his_floor_his_plan_starts_on_the_floor_under_it) {
  // bunk1's shaft: a ledge 40 under the floor beside it and 40 over the shaft's.
  namespace sh = ge::shooter;
  const auto box = [](Vec3f lo, Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const std::vector<sh::Brush> brushes{box({-256, -128, -256}, {-32, 128, 40}),
                                       box({-32, -128, -256}, {32, 128, 0}),
                                       box({32, -128, -256}, {256, 128, -40})};
  const sh::HullData point = sh::build_point_hull(brushes);
  const sh::HullData clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].point_hull = point.hull();
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-256, -128, -256};
  world.solids[0].maxs = {256, 128, 40};
  world.count = 1;

  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {-50, 0, 64};  // the floor he fell from, the nearer
  g.nodes[1].origin = {80, 0, -16};
  g.nodes[0].links = g.nodes[1].links = 1;
  g.set.spacing = 512;
  g.lo = {-256, -256, 0};
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {2};
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.world = &world;
  s.origin = {0, 0, 24};
  s.onground = true;
  CHECK(pp::plan_from(p, s) == 1);
  g.nodes[1].origin.x = 140;  // too far aside to drop to
  CHECK(pp::plan_from(p, s) == 0);
}

TEST(the_lift_he_stands_on_is_no_lip_in_the_middle_of_it) {
  // e4m8's shaft: up on the lift, the floor to jump to past a gap, and a thousand units of nothing
  // under them in the map he flies in. Its top read as a lip: he jumped from its middle at a walk.
  namespace sh = ge::shooter;
  const auto box = [](Vec3f lo, Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const sh::ModelData ground = sh::build_brush_model(
      {box({-400, -400, -1064}, {400, 400, -1000}), box({144, -400, -1000}, {400, 400, 0})});
  const sh::ModelData car = sh::build_brush_model({box({-64, -64, -64}, {64, 64, 0})});
  const sh::BrushModel map = ground.model(), slab = car.model();
  sh::MoveWorld world;
  sb::map_world(map, world);
  sb::NavMover lift;
  lift.ent = 9;
  lift.model = &slab;
  lift.rest = {0, 0, -1000};
  lift.absmin = {-64, -64, -1064};
  lift.absmax = {64, 64, -1000};
  sb::NavMover up = lift;  // raised
  up.absmin.z += 1000;
  up.absmax.z += 1000;
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {48, 0, 24};
  g.nodes[2].origin = {176, 0, 24};
  g.nodes[0].mover = g.nodes[1].mover = 9;
  g.movers = {lift};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2};
  p.set.lip_jump = p.set.lava_lip = p.set.backstep = true;
  sb::PilotSense s;
  s.world = &world;
  s.origin = {0, 0, 24};
  s.velocity = {60, 70, 0};
  s.onground = true;
  s.movers = {&up, 1};
  const auto lip = [&] {
    sb::Pilot q = p;
    pp::Want w;
    Vec3f target;
    const char* because = "";
    pp::approach_jump(q, s, g.nodes[1].origin, g.nodes[2].origin, 320, w, target, because, false,
                      14, true);
    return std::string_view(because).find("at a lip") != std::string_view::npos;
  };
  CHECK(!lip());
  s.movers = {};  // (the lift not seen: nothing under him)
  CHECK(lip());
  s.movers = {&up, 1};
  // At its edge, on his way off it, there is one.
  s.origin = {76, 0, 24};
  s.velocity = {320, 0, 0};
  CHECK(lip());
}

// jail5's ladder: a beam four units over his shoulder, the ladder's own line clear of it. Pressed
// on up against it he hung there for minutes.
TEST(a_climber_under_a_beam_beside_the_ladder_drops_back_into_its_line) {
  const auto box = [](Vec3f lo, Vec3f hi) {
    ge::shooter::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  ge::shooter::ModelData data = ge::shooter::build_brush_model(
      {box({-512, -512, -64}, {512, 512, 0}), box({20, -256, 200}, {256, 256, 264})});
  ge::shooter::BrushModel model = data.model();
  ge::shooter::MoveWorld world;
  ge::shooter::client_world(model, nullptr, 0, nullptr, 0, world);
  sb::PilotSense s;
  s.world = &world;
  s.origin = {8, 0, 150};  // his right side under the beam
  pp::Want w;
  w.forward = 1;
  w.jump = true;
  pp::ladder_line(s, {0, 0, 24}, 90, w);  // facing +y: his left is -x, where the line is
  CHECK(w.forward == 0 && w.side == -1 && w.duck && !w.jump);
  s.origin.x = 0;  // in line: on up
  w = {};
  w.forward = 1;
  pp::ladder_line(s, {0, 0, 24}, 90, w);
  CHECK(w.forward == 1 && !w.duck);
}

// bunk1's ladder stands free in its shaft: he came down in the corner behind it, 40 beside it and
// 56 past its foot, and pressed south and east at it there for seven minutes.
TEST(behind_a_ladder_or_beside_it_he_goes_to_its_foot_first) {
  sb::PilotSense s;
  s.onground = true;
  const auto asked = [&](Vec3f at) {
    s.origin = at;
    pp::Want w;
    w.yaw = 270;
    w.forward = 1;
    w.jump = true;
    pp::ladder_line(s, {0, 8, 24}, 270, w);
    return w;
  };
  pp::Want w = asked({0, -48, 24});  // behind it
  CHECK(!w.jump && w.forward == 1 && std::fabs(std::remainder(w.yaw - 90, 360.f)) < 1);
  w = asked({-40, 8, 24});  // beside it
  CHECK(!w.jump && w.forward == 1 && std::fabs(std::remainder(w.yaw, 360.f)) < 1);
  w = asked({0, -4, 24});  // before it: up
  CHECK(w.jump && w.forward == 1 && w.yaw == 270);
  s.onground = false;
  CHECK(asked({-40, 8, 60}).jump);  // on it, or flying at it: as before
}

// fact2's conveyor belt, faster than half his run: he feels it pull and hops.
TEST(ground_that_carries_him_back_is_felt_and_ground_that_does_not_is_not) {
  constexpr float kDt = 0.0125f;
  sb::Pilot p;
  p.set.belt_hop = true;
  sb::PilotSense s;
  s.onground = true;
  s.velocity = {300, 0, 0};
  const auto run = [&](float belt) {
    bool felt = false;
    for (int k = 0; k < 40; k++) {
      s.origin.x += (s.velocity.x + belt) * kDt;
      felt = pp::belt_drags(p, s, kDt);
    }
    return felt;
  };
  CHECK(!run(0));
  CHECK(run(-280));
  CHECK(!run(280));  // carried along the way he runs
  s.onground = false;
  CHECK(!run(-280));  // it has no hold on him in the air
}

// jail5's doorway: running back onto the route's line before it he overran it, back and forth.
TEST(a_step_back_onto_the_line_is_told_from_the_way_on_along_it) {
  Doorway d;
  d.p.route = {0, 1};
  const Vec3f a = d.g.nodes[0].origin, b = d.g.nodes[1].origin;
  const Vec3f mid = (a + b) * 0.5f;
  const Vec3f aside = mid + Vec3f{(b.y - a.y) * 0.25f, (b.x - a.x) * 0.25f, 0};
  CHECK(pp::onto_line(d.p, aside, aside, {mid.x, mid.y, b.z}));
  CHECK(!pp::onto_line(d.p, aside, aside, b));
  CHECK(!pp::onto_line(d.p, mid, mid, {mid.x, mid.y, b.z}));  // on it already
}

// A pit 128 across, its floor at 0: walls 200 high but the one toward +x, whose top is at `rim`
// within `gate` of the middle.
struct Pit {
  std::vector<ge::shooter::Brush> brushes;
  ge::shooter::HullData point, clip;
  ge::shooter::MoveWorld world;

  Pit(float rim, float gate) {
    namespace sh = ge::shooter;
    const auto box = [&](Vec3f lo, Vec3f hi) {
      sh::Brush b;
      b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                  {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
      brushes.push_back(b);
    };
    box({-256, -256, -64}, {256, 256, 0});
    box({-256, -256, 0}, {-64, 256, 200});
    box({-64, -256, 0}, {256, -64, 200});
    box({-64, 64, 0}, {256, 256, 200});
    box({64, -64, 0}, {256, 64, rim});
    if (gate < 64) {
      box({64, -64, 0}, {256, -gate, 200});
      box({64, gate, 0}, {256, 64, 200});
    }
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-256, -256, -64};
    world.solids[0].maxs = {256, 256, 200};
    world.count = 1;
  }
};

constexpr Vec3f kPitLo{-64, -64, 100}, kPitHi{64, 64, 116};  // the lift up over it

TEST(out_from_under_a_lift_he_goes_over_the_rim_where_a_jump_clears_it) {
  sb::PilotSense s;
  s.onground = true;
  s.origin = {0, 40, 24.03125f};
  Vec3f away{};
  const Pit wide(40, 64);
  s.world = &wide.world;
  CHECK(pp::over_pit_rim(s, kPitLo, kPitHi, away) == pp::PitRim::jump && away.x == 1);
  const Pit step(16, 64);  // a step up: walked out of
  s.world = &step.world;
  CHECK(pp::over_pit_rim(s, kPitLo, kPitHi, away) == pp::PitRim::none);
  const Pit deep(60, 64);  // no jump clears it
  s.world = &deep.world;
  CHECK(pp::over_pit_rim(s, kPitLo, kPitHi, away) == pp::PitRim::none);

  // jail4's: the way out narrower than the pit. Beside it he goes along to it, then over.
  const Pit narrow(40, 20);
  s.world = &narrow.world;
  sb::Pilot p;
  p.yaw = -90;
  pp::Want w;
  pp::leave_pit(p, s, kPitLo, kPitHi, w);
  CHECK(p.rim_s == 0 && w.forward > 0 && p.rim_away.y < 0 && p.rim_away.x == 0);
  CHECK(w.yaw > -91 && w.yaw < -89);
  s.origin.y = 0;
  pp::leave_pit(p, s, kPitLo, kPitHi, w);
  CHECK(p.rim_s > 0 && p.rim_away.x == 1);
}

TEST(a_pillar_raised_in_a_falls_way_is_told_and_one_beside_it_or_sunk_is_not) {
  const Vec3f top{0, 0, 280}, foot{100, 0, 24};
  CHECK(pp::stands_in_fall(top, foot, {68, -32, 0}, {132, 32, 128}));
  CHECK(!pp::stands_in_fall(top, foot, {68, 40, 0}, {132, 104, 128}));   // beside it
  CHECK(!pp::stands_in_fall(top, foot, {68, -32, -128}, {132, 32, 0}));  // sunk to the floor
  CHECK(!pp::stands_in_fall(top, foot, {68, -32, 0}, {132, 32, 2}));     // a network box's skin
}

// jail4: come down beside the landing and lower than it, the pace was the root of a height under
// zero; not a number, it stayed in the hands and he stood there for the rest of the map.
TEST(a_fall_already_below_its_landing_is_paced_no_more) {
  sb::NavGraph g;
  for (const Vec3f at : {Vec3f{0, 0, 280}, Vec3f{100, 0, 24}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  const sb::NavExtraLink links[] = {{0, 1, sb::NavKind::drop, 1}};
  sb::nav_add_links(g, links);
  // A killing box under the landing: the fall is paced.
  g.set.spacing = 32;
  g.cols = g.rows = 1;
  g.harm.assign(2, 0);
  g.hurt_boxes.push_back({{-200, -200, -200}, {200, 200, -120}});
  sb::Pilot p;
  p.g = &g;
  sb::PilotSense s;
  s.onground = true;
  s.maxspeed = 300;
  s.origin = {0, 0, 280};
  const float paced = pp::drop_pace(p, s, 0, 1);
  CHECK(paced > 0 && paced < 1);
  // Next on his way (fact1's): the run let go in time before its edge, and held far off.
  s.origin = {-30, 0, 280};
  s.velocity = {240, 0, 0};
  CHECK(pp::drop_ahead(p, s, 0, 1) == 0);
  s.origin = {-90, 0, 280};
  CHECK(pp::drop_ahead(p, s, 0, 1) == 1 && pp::drop_ahead(p, s, 0, -1) == 1);
  s.velocity = {};
  s.origin = {60, 0, 8};
  CHECK(pp::drop_pace(p, s, 0, 1) == 1);
}

// space's slit under a ledge 130 up, a hop in its low gravity: against the wall he pressed on for
// the run the hop is laid with, which the wall gave him none of.
TEST(a_hop_up_a_wall_he_stands_against_waits_for_no_run) {
  namespace sh = ge::shooter;
  const auto box = [](Vec3f lo, Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  };
  const auto why_waits = [&](float wall) {
    const sh::ModelData data = sh::build_brush_model(
        {box({-256, -256, -64}, {256, 256, 0}), box({wall, -256, 0}, {wall + 64, 256, 40})});
    const sh::BrushModel model = data.model();
    sh::MoveWorld world;
    sh::client_world(model, nullptr, 0, nullptr, 0, world);
    sb::NavGraph g;
    sb::Pilot p;
    p.g = &g;
    sb::PilotSense s;
    s.world = &world;
    s.onground = true;
    s.maxspeed = 320;
    s.origin = {0, 0, 24.03125F};
    pp::Want w;
    Vec3f target;
    const char* because = "";
    const bool jumps = pp::approach_jump(p, s, s.origin, {40, 0, 64}, 60, w, target, because);
    CHECK(jumps == w.jump);
    return std::string(because);
  };
  CHECK_MSG(why_waits(16.5F) == "a standing jump up", why_waits(16.5F));
  CHECK_MSG(why_waits(64) == "a step into a hop", why_waits(64));
}

// e4m8's shaft: under the raised lift the new plan stepped off it and straight back onto it, and
// he planned again at every command for minutes. Such a plan is walked for a while.
TEST(a_plan_off_a_lift_that_steps_straight_back_leads_back) {
  using sb::pilot_parts::leads_back;
  CHECK(leads_back(std::vector<int32_t>{7, 8, 9}, 7));
  CHECK(leads_back(std::vector<int32_t>{5, 7, 9}, 7));
  CHECK(!leads_back(std::vector<int32_t>{5, 6, 7}, 7));
  CHECK(!leads_back(std::vector<int32_t>{5}, 7));
  CHECK(!leads_back({}, 7));
}

TEST(up_on_a_raised_lift_he_steps_off_its_open_side_to_the_floor_his_route_follows) {
  // e4m8's third lift: a drop onto it sends it up under him, and the way on lies under it.
  static const ge::shooter::BrushModel kModel{};
  using ge::test::loop::box;
  const ge::shooter::HullData walls = ge::shooter::build_box_hull(
      {box({-512, -512, -16}, {512, 512, 0})}, ge::shooter::kPlayerMins, ge::shooter::kPlayerMaxs);
  ge::shooter::MoveWorld world;
  world.solids[0].clip_hull = walls.hull();
  world.solids[0].mins = {-512, -512, -16};
  world.solids[0].maxs = {512, 512, 0};
  world.count = 1;
  sb::NavMover rest;
  rest.ent = 37;
  rest.model = &kModel;
  rest.absmin = {-64, -64, -8};
  rest.absmax = {64, 64, 0};
  sb::NavMover up = rest;
  up.absmin.z += 128;
  up.absmax.z += 128;
  sb::NavGraph g;
  g.nodes.resize(5);
  for (int32_t n = 0; n < 5; n++) {
    g.nodes[static_cast<size_t>(n)].origin = {static_cast<float>(n * 32), 0, 24};
    if (n == 4) continue;
    g.nodes[static_cast<size_t>(n)].first_link = n;
    g.nodes[static_cast<size_t>(n)].links = 1;
    sb::NavLink l;
    l.to = n + 1;
    g.links.push_back(l);
  }
  g.movers = {rest};
  sb::Pilot p;
  p.g = &g;
  p.route = {0, 1, 2, 3, 4};
  sb::PilotSense s;
  s.world = &world;
  s.origin = {0, 0, 152};
  s.onground = true;
  std::vector<sb::NavMover> movers = {up};
  s.movers = movers;
  // mine4's, 244 up: still going up, he stands where he is. Not on a low one (e4m8's stair).
  p.set.lip_walk = 0.5f;
  p.mode = sb::PilotMode::walk;
  p.belt_from = {0, 0, 150};
  g.movers[0].travel.z = 128;
  CHECK(!pp::lifted_off_his_way(p, s, 1.f / 72));
  g.movers[0].travel.z = 244;
  CHECK(pp::lifted_off_his_way(p, s, 1.f / 72));
  p.belt_from = s.origin;  // it has stopped
  CHECK(!pp::lifted_off_his_way(p, s, 1.f / 72));
  CHECK(pp::off_raised_lift(p, s) == 2);  // node 3 is the first clear of its side
  g.links[1].kind = sb::NavKind::ride;    // the route rides it: he stays
  CHECK(pp::off_raised_lift(p, s) == 0);
  g.links[1].kind = sb::NavKind::walk;
  g.harm = {0, 0, 0, 1, 0};  // nor into lava
  CHECK(pp::off_raised_lift(p, s) == 0);
  g.harm.clear();
  movers = {rest};  // down at its rest he walks as ever
  s.movers = movers;
  s.origin.z = 24;
  CHECK(pp::off_raised_lift(p, s) == 0);
}

TEST(a_jump_knocked_back_by_a_gate_that_slams_is_not_given_up) {
  // e4m2's *28: open till he is under it, then down on him; two misses shut the only way for good.
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {160, 0, 24};
  g.nodes[0].links = 1;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::jump;
  l.mover = 5;
  g.links = {l};
  sb::NavMover gate;
  gate.ent = 5;
  gate.absmin = {70, -64, 128};
  gate.absmax = {90, 64, 256};
  g.movers = {gate};
  const auto cut_after_two = [&](float down, float lip) {
    sb::Pilot p;
    p.g = &g;
    p.set.lip_walk = lip;
    p.clock_s = 10;
    sb::NavMover now = gate;
    now.absmin.z -= down;
    now.absmax.z -= down;
    std::vector<sb::NavMover> movers = {now};
    sb::PilotSense s;
    s.movers = movers;
    pp::watch_gate(p, s, l, 0, 1);
    for (int i = 0; i < 2; i++) pp::missed_jump(p, {0, 1, l.kind, 1});
    return !p.cut.empty();
  };
  CHECK(!cut_after_two(128, 0.5f));
  CHECK(cut_after_two(0, 0.5f));  // at its rest, open: his own miss
  CHECK(cut_after_two(128, 0));   // a match's bot gives it up as ever
}

TEST(a_jump_a_monster_on_its_landing_kept_him_from_is_no_miss) {
  // e4m8's lift: a knight across the shaft, and the only way off its top cut for four minutes.
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {128, 0, 24};
  g.nodes[0].links = 1;
  sb::NavLink l;
  l.to = 1;
  l.kind = sb::NavKind::jump;
  g.links = {l};
  const sb::OtherBox knight[] = {{{130, 10, 24}, {}}};
  for (const bool there : {true, false}) {
    sb::Pilot p;
    p.g = &g;
    p.set.lip_walk = 0.5f;
    p.deep_jump = true;
    p.clock_s = 10;
    sb::PilotSense s;
    if (there) s.monsters = knight;
    bool now = true;
    pp::Want w;
    CHECK((pp::landing_held(p, s, g.nodes[1].origin, 0.01f, now, w) != nullptr) == there);
    CHECK(now == !there);
    p.clock_s = 11;
    for (int i = 0; i < 2; i++) pp::missed_jump(p, {0, 1, l.kind, 1});
    CHECK(p.cut.empty() == there);
  }
}

TEST(off_a_platform_onto_a_floor_nothing_further_on_is_braked_for) {
  // e3m6's two rafts: he braked on the first for the second and was carried to and fro.
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {80, 0, 24};
  g.nodes[2].origin = {40, 0, 24};
  g.nodes[0].mover = g.nodes[2].mover = 7;
  sb::NavMover raft;
  raft.ent = 7;
  raft.absmin = {-64, -64, -16};
  raft.absmax = {64, 64, 0};
  raft.travel = {0, 300, 0};
  raft.stops = {{0, 0, 24}, {0, 300, 24}};
  static const sb::BrushModel model{};
  raft.model = &model;
  g.movers = {raft};
  sb::Pilot p;
  p.g = &g;
  p.set.lip_walk = 0.5f;
  sb::PilotSense s;
  s.movers = g.movers;
  s.origin = {0, 0, 24};
  s.onground = true;
  CHECK(pp::leaves_platform(p, s, 0, 1));
  CHECK(!pp::leaves_platform(p, s, 0, 2));  // across its own top
  CHECK(!pp::leaves_platform(p, s, 1, 0));  // from the floor onto it
  p.set.lip_walk = 0;
  CHECK(!pp::leaves_platform(p, s, 0, 1));  // a match's bot brakes as ever
}

TEST(a_platform_that_stays_at_its_last_stop_is_boarded_nowhere_else_once_there) {
  // ware2's crane, called once: he waited where it had started for the rest of the map.
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {-96, 0, 24};  // the floor by its first stop, and its top there
  g.nodes[1].origin = {0, 0, 24};
  g.nodes[2].origin = {300, 0, 24};  // its top at the last, and the floor by it
  g.nodes[3].origin = {396, 0, 24};
  g.nodes[1].mover = g.nodes[2].mover = 7;
  g.nodes[1].stop = 0;
  g.nodes[2].stop = 1;
  g.links.resize(2);
  g.links[0].to = 1;
  g.links[1].to = 2;
  g.nodes[0].links = g.nodes[3].links = 1;
  g.nodes[3].first_link = 1;
  sb::NavMover crane;
  crane.ent = 7;
  crane.absmin = {-64, -64, -16};
  crane.absmax = {64, 64, 0};
  crane.travel = {300, 0, 0};
  crane.stops = {{0, 0, 0}, {300, 0, 0}};
  crane.end_stop = 1;
  static const sb::BrushModel model{};
  crane.model = &model;
  CHECK(sb::runs_out(crane));
  g.movers = {crane};
  sb::Pilot p;
  p.g = &g;
  sb::Pilot::MoverSeen seen;
  seen.ent = 7;
  const auto cut = [&](float x) {
    seen.at = crane.absmin + Vec3f{x, 0, 0};
    seen.z = seen.at.z;
    p.movers_seen[0] = seen;
    std::vector<int32_t> links;
    sb::pilot_cars_away(p, nullptr, &links);
    return links;
  };
  CHECK(cut(0).empty());    // still to go: both are waited at
  CHECK(cut(150).empty());  // on its way
  CHECK_MSG(cut(300) == std::vector<int32_t>{0},
            "gone for good, it is still boarded where it started (cars_away in pilot_plan.cpp)");
  g.movers[0].end_stop = -1;  // one that goes to and fro comes round again
  CHECK(cut(300).empty());
}
