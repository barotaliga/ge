// THE PILOT: on the nav course (games/shooters_edge/sim/nav_course.hpp) it plays routes through the
// player move, its commands on the protocol's grid: across the pit by a jump, onto the crate by a
// jump at the link's speed, up the stairs, each in about the graph's proven time; a run replays to
// the bit; human hands arrive too; the strafe jump runs a long straight faster than a walk. On the
// server's arena (games/shooters_edge/server/host.hpp) a pilot filling a bot slot waits for the
// door and goes through it, rides the plat up to the ledge, and bars the door from the east
// side, where nothing opens it. The pilot's bits on the course are held by
// tests/golden/shooterbots_pilot.txt (GE_GOLDEN_WRITE=1 rewrites it; the PR says why).
//
// ge:summary Tests: the pilot's routes on the nav course and the arena, hands, strafe, bits
// ge:keywords test pilot route jump run-up ride plat door wait barred strafe-jump hands golden
// ge:keywords rocket-jump flip standing-flip look-ahead foresee other-players
// ge:skill shooter bots testing
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>

#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "bot/runs/pilot_run.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooter/brush_hull.hpp"
#include "shooterbots/nav.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace pr = shooters_edge::bots;

namespace {

constexpr const char* kGolden = "tests/golden/shooterbots_pilot.txt";

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr && v[0] != '\0' && v[0] != '0';
}

const pr::Course& course() {
  static const std::unique_ptr<pr::Course> c = pr::make_course();
  return *c;
}

}  // namespace

TEST(the_pilot_plays_the_course_routes_in_about_their_proven_time) {
  const pr::Course& c = course();
  for (const pr::CourseRoute& r : pr::course_routes(c)) {
    const pr::RunResult run = pr::run_course(c, r.from, r.to, sb::PilotHands::none, 1);
    CHECK_MSG(run.arrived, std::string("the pilot did not arrive on ") + r.name +
                               ": read pilot_step's mode for the link it ended on");
    CHECK_MSG(run.time_s <= run.proven_s * 1.6 + 0.5,
              std::string(r.name) + " took " + std::to_string(run.time_s) + " s against " +
                  std::to_string(run.proven_s) + " s proven");
  }
}

TEST(the_pit_is_crossed_by_a_jump_and_the_crate_climbed_by_one) {
  const pr::Course& c = course();
  const pr::RunResult east =
      pr::run_course(c, c.map.platform, c.map.east_ledge, sb::PilotHands::none, 1);
  CHECK(east.arrived);
  CHECK_MSG(east.stats.jumps >= 1, "the way east crosses the pit with no jump");
  const pr::RunResult crate =
      pr::run_course(c, c.map.pit_floor, c.map.crate_top, sb::PilotHands::none, 1);
  CHECK(crate.arrived);
  CHECK_MSG(crate.stats.jumps >= 1, "the crate is climbed with no jump");
}

TEST(human_hands_arrive_too) {
  const pr::Course& c = course();
  int arrived = 0, runs = 0;
  std::string missed;
  for (const pr::CourseRoute& r : pr::course_routes(c)) {
    for (uint32_t seed = 1; seed <= 3; seed++) {
      runs++;
      if (pr::run_course(c, r.from, r.to, sb::PilotHands::human, seed).arrived)
        arrived++;
      else
        missed += std::string(" ") + r.name + " seed " + std::to_string(seed) + ";";
    }
  }
  CHECK_MSG(arrived == runs, "human hands arrived on " + std::to_string(arrived) + " of " +
                                 std::to_string(runs) + " runs; missed:" + missed +
                                 " (the se-pilot lab draws each run)");
}

TEST(a_run_replays_to_the_bit_and_matches_its_golden) {
  const pr::Course& c = course();
  uint64_t h = 1469598103934665603ull;
  for (const pr::CourseRoute& r : pr::course_routes(c)) {
    const pr::RunResult a = pr::run_course(c, r.from, r.to, sb::PilotHands::human, 7);
    const pr::RunResult b = pr::run_course(c, r.from, r.to, sb::PilotHands::human, 7);
    CHECK_MSG(a.hash == b.hash, std::string("two runs of ") + r.name + " differ");
    h = (h ^ a.hash) * 1099511628211ull;
  }
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# bot/brain/pilot.hpp on the nav course's routes, human hands seed 7: every "
           "command's origin and velocity folded (tests/shooterbots_pilot_test.cpp)\n";
    char line[32];
    std::snprintf(line, sizeof line, "%016llx\n", static_cast<unsigned long long>(h));
    out << line;
    std::printf("wrote %s\n", kGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == 1 && rows[0].size() == 1,
            std::string(kGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() == 1 && rows[0].size() == 1)
    CHECK_MSG(rows[0][0] == h,
              "the pilot's runs moved off their golden bits: if the pilot, the graph or the move "
              "changed on purpose, rewrite with GE_GOLDEN_WRITE=1 and say why in the PR");
}

TEST(the_strafe_jump_runs_a_long_straight_faster_than_a_walk) {
  const pr::Course& c = course();
  const pr::CourseRoute r = pr::course_long_straight(c);
  sb::PilotSettings walk = pr::course_strafe_settings();
  walk.strafe = false;
  const pr::RunResult a = pr::run_course(c, r.from, r.to, sb::PilotHands::none, 1, walk);
  const pr::RunResult b =
      pr::run_course(c, r.from, r.to, sb::PilotHands::none, 1, pr::course_strafe_settings());
  CHECK(a.arrived && b.arrived);
  CHECK_MSG(b.stats.strafes >= 1, "the long straight was not strafed");
  CHECK_MSG(b.top_speed > a.top_speed + 20, "strafing reached " + std::to_string(b.top_speed) +
                                                " u/s against walking's " +
                                                std::to_string(a.top_speed));
}

TEST(on_the_server_the_pilot_opens_the_door_rides_the_plat_and_bars_a_shut_door) {
  pr::Arena run;
  CHECK(pr::make_arena(run));
  const pr::ArenaResult res = pr::run_arena(run, 2400);
  CHECK_MSG(res.through_door, "the pilot never went east through the doorway");
  CHECK_MSG(res.on_ledge, "the pilot never stood on the ledge the plat rides up to");
  CHECK_MSG(res.stats.rides >= 1, "the pilot never rode the plat");
  CHECK_MSG(res.stats.waits >= 1, "the pilot never waited for a mover");
  CHECK_MSG(res.stats.barred >= 1, "the door shut from the east was never barred");
  CHECK_MSG(res.arrivals >= 3, "the pilot reached " + std::to_string(res.arrivals) + " goals");
}

TEST(human_hands_ride_to_the_ledge_too) {
  for (uint32_t seed = 1; seed <= 3; seed++) {
    pr::Arena run;
    CHECK(pr::make_arena(run, sb::PilotHands::human, seed));
    const pr::ArenaResult res = pr::run_arena(run, 2400);
    CHECK_MSG(res.through_door && res.on_ledge,
              "human hands (seed " + std::to_string(seed) +
                  ") missed the door or the ledge: draw it with make lab LAB=se-pilot");
    CHECK_MSG(res.arrivals >= 3, "human hands (seed " + std::to_string(seed) + ") reached " +
                                     std::to_string(res.arrivals) + " goals");
  }
}

namespace {

// A room of box brushes, walled round as a map's room is (a late hand's circle does not walk off
// into the void), its graph built and its pockets bridged with rocket jumps from `from`'s part.
struct FlipRoom {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  sb::NavBridgeCounts bridged;
  std::vector<sb::NavLink> rockets;  // the rocket links the bridge made
  FlipRoom(std::vector<sh::Brush> brushes, sh::Vec3f lo, sh::Vec3f hi, sh::Vec3f from) {
    brushes.push_back(box({lo.x - 32, lo.y - 32, lo.z}, {lo.x, hi.y + 32, hi.z}));
    brushes.push_back(box({hi.x, lo.y - 32, lo.z}, {hi.x + 32, hi.y + 32, hi.z}));
    brushes.push_back(box({lo.x - 32, lo.y - 32, lo.z}, {hi.x + 32, lo.y, hi.z}));
    brushes.push_back(box({lo.x - 32, hi.y, lo.z}, {hi.x + 32, hi.y + 32, hi.z}));
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {lo.x - 32, lo.y - 32, lo.z};
    world.solids[0].maxs = {hi.x + 32, hi.y + 32, hi.z};
    world.count = 1;
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
    ge::ai::Search search;
    sb::nav_reach(g, sb::nav_nearest(g, from), search);
    std::vector<uint8_t> main(g.nodes.size());
    for (size_t n = 0; n < main.size(); n++) main[n] = search.reached(static_cast<int32_t>(n));
    bridged = sb::nav_bridge_pockets(world, sh::MoveSettings{}, g, main);
    for (const sb::NavLink& l : g.links)
      if (l.kind == sb::NavKind::rocket) rockets.push_back(l);
  }
  static sh::Brush box(sh::Vec3f lo, sh::Vec3f hi) {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
                {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
    return b;
  }
};

// The pilot from `from` to `to` with rocket jumps, with no hands and a human's: arrives, by a
// flip, its rocket bursting by the jumper.
void flies_the_flip(const FlipRoom& room, sh::Vec3f from, sh::Vec3f to, const std::string& what) {
  sb::PilotSettings set;
  set.jumper.rockets = true;
  for (const sb::PilotHands hands : {sb::PilotHands::none, sb::PilotHands::human}) {
    const pr::RunResult r = pr::run_route(room.world, room.g, from, to, hands, 1, set);
    const std::string who = what + (hands == sb::PilotHands::none ? ", no hands" : ", human hands");
    CHECK_MSG(r.arrived, who + ": the pilot did not arrive (" + std::to_string(r.stats.flips) +
                             " flips, " + std::to_string(r.shots) + " shots, " +
                             std::to_string(r.stats.run_ups) + " run-ups)");
    CHECK_MSG(r.stats.flips >= 1, who + ": climbed with no flip");
    CHECK_MSG(r.shots >= 1 && r.blast > 0, who + ": no rocket burst near the jumper");
  }
}

}  // namespace

TEST(the_pilot_lands_a_flip_onto_the_block_no_jump_climbs) {
  // A floor and a block 160 high on it: only a rocket jump climbs it, and the bridge makes it a
  // running flip; the pilot turns into it strafing, fires behind with the jump and lands on top.
  const FlipRoom room({FlipRoom::box({-384, -128, -64}, {384, 128, 0}),
                       FlipRoom::box({96, -128, 0}, {384, 128, 160})},
                      {-384, -128, -64}, {384, 128, 512}, {-256, 0, 24});
  CHECK_MSG(room.bridged.by_flip >= 1, "the block's top was not bridged by a flip");
  CHECK_MSG(!room.rockets.empty() && room.rockets[0].speed > 0,
            "the flip onto the block is not run at: the floor before it has room");
  flies_the_flip(room, {-256, 0, 24}, {320, 0, 184}, "the running flip");
}

TEST(a_standing_flip_climbs_a_block_with_no_room_to_run_at_it) {
  // The floor before a block 128 high is 64 deep: room for no run and turn into a flip, so the
  // bridge makes it a standing one; the pilot turns round on the spot, fires behind and lands.
  const FlipRoom room(
      {FlipRoom::box({0, -64, -64}, {384, 64, 0}), FlipRoom::box({64, -64, 0}, {384, 64, 128})},
      {0, -64, -64}, {384, 64, 512}, {32, 0, 24});
  CHECK_MSG(room.bridged.by_flip >= 1, "the block's top was not bridged by a flip");
  CHECK_MSG(!room.rockets.empty() && room.rockets[0].back && room.rockets[0].speed == 0,
            "the flip onto the block is not a standing one");
  flies_the_flip(room, {32, 0, 24}, {320, 0, 152}, "the standing flip");
}

TEST(a_grenade_jump_climbs_a_block_for_a_player_with_no_rocket_launcher) {
  // A block 112 high: no jump climbs it. Proven as a grenade jump (the grenade at the feet, a
  // walk to past where it lies, the jump as its fuse runs out), the pilot with the grenade
  // launcher alone plays it: fires, waits out the fuse and lands on top.
  FlipRoom room({FlipRoom::box({-384, -128, -64}, {384, 128, 0}),
                 FlipRoom::box({96, -128, 0}, {384, 128, 112})},
                {-384, -128, -64}, {384, 128, 512}, {-256, 0, 24});
  sb::NavTrick up;
  up.from = {32, 0, 24};
  up.to = {160, 0, 136};
  sb::NavTrickSettings ts;
  ts.rockets = false;
  ts.grenades = true;
  const sb::NavTrickCounts made = sb::nav_add_tricks(room.world, sh::MoveSettings{}, room.g,
                                                     std::span<const sb::NavTrick>(&up, 1), {}, ts);
  CHECK_MSG(made.grenades == 1, "no grenade jump onto the block was proven (" +
                                    std::to_string(made.proofs) + " proofs)");
  sb::PilotSettings set;
  set.jumper.grenades = true;
  for (const sb::PilotHands hands : {sb::PilotHands::none, sb::PilotHands::human}) {
    const pr::RunResult r =
        pr::run_route(room.world, room.g, {-256, 0, 24}, {288, 0, 136}, hands, 1, set);
    const std::string who = hands == sb::PilotHands::none ? "no hands" : "human hands";
    CHECK_MSG(r.arrived, who + ": the pilot did not arrive on the block (" +
                             std::to_string(r.stats.grenade_jumps) + " grenades, " +
                             std::to_string(r.shots) + " shots)");
    CHECK_MSG(r.stats.grenade_jumps >= 1 && r.blast > 0, who + ": no grenade burst by the jumper");
  }
}

TEST(the_walk_foreseen_flies_round_a_player_standing_on_its_line) {
  // An open floor: running east at 320 u/s toward a point 600 on, nothing in the way. A player
  // standing 100 units ahead on the line: the pursuit's flight runs into his box, and a way that
  // bumps less (or not at all) is pressed instead; without him in the flight nothing is flown.
  FlipRoom room({FlipRoom::box({-512, -512, -64}, {1024, 512, 0})}, {-512, -512, -64},
                {1024, 512, 256}, {0, 0, 24});
  sb::WalkStart st;
  st.origin = {0, 0, 24};
  st.velocity = {320, 0, 0};
  st.pressed = {0, 1, 0};
  st.delay = 0.1f;
  st.horizon = 0.35f;
  const sh::Vec3f aim{600, 0, 24}, near{300, 160, 24};
  sb::WalkKeys keys;
  sb::WalkSeen seen[sb::kWalkWays];
  bool flown = true;
  sb::WalkWay way = sb::foresee_walk(room.world, st, aim, near, keys, seen, flown);
  CHECK_MSG(!flown && way == sb::WalkWay::pursue,
            "an open floor was flown: the walk foresaw a bump with nobody in the way");
  const sb::OtherBox him{{100, 0, 24}, {0, 0, 0}};
  st.others = std::span<const sb::OtherBox>(&him, 1);
  way = sb::foresee_walk(room.world, st, aim, near, keys, seen, flown);
  CHECK_MSG(flown && seen[0].bump > 0,
            "the pursuit's flight did not meet the player standing on its line (bump " +
                std::to_string(seen[0].bump) + ")");
  CHECK_MSG(way != sb::WalkWay::pursue && seen[static_cast<int>(way)].bump < seen[0].bump,
            std::string("the walk pressed ") + sb::walk_way_name(way) +
                " into the player: a way that bumps less was not chosen");
}

TEST(the_walk_foreseen_brakes_off_a_lava_edge_a_turn_would_slide_over) {
  // A ledge (y 0 up, its top at z 0) over a pit of lava (y under 0, 150 down). Running south at
  // 320 u/s 50 units from the edge, the hands still pressing south (the walk's turn not yet in
  // them), the aim turned west along the edge: the pursuit's flight slides on over the edge into
  // the lava. With the harm foreseen a way that does not fall is pressed (the brake); without it
  // nothing is even flown (no wall ahead).
  sh::Brush lava = FlipRoom::box({-512, -512, -200}, {512, 0, -150});
  lava.contents = sh::kContentsLava;
  FlipRoom room({FlipRoom::box({-512, 0, -256}, {512, 512, 0}),
                 FlipRoom::box({-512, -512, -256}, {512, 0, -200}), lava},
                {-512, -512, -256}, {512, 512, 256}, {0, 200, 24});
  sb::WalkStart st;
  st.origin = {0, 50, 24};
  st.velocity = {0, -320, 0};
  st.pressed = {-90, 1, 0};  // forward, south, while the hands catch up
  st.delay = 0.1f;
  st.horizon = 0.35f;
  const sh::Vec3f aim{-400, 40, 24}, near{-100, 200, 24};
  sb::WalkKeys keys;
  sb::WalkSeen seen[sb::kWalkWays];
  bool flown = true;
  sb::WalkWay way = sb::foresee_walk(room.world, st, aim, near, keys, seen, flown);
  CHECK_MSG(!flown && way == sb::WalkWay::pursue,
            "with no harm looked for, a floor with no wall ahead was flown");
  st.harm = true;
  way = sb::foresee_walk(room.world, st, aim, near, keys, seen, flown);
  CHECK_MSG(flown && seen[0].falls,
            "the pursuit's flight was not seen to slide over the edge into the lava");
  CHECK_MSG(way != sb::WalkWay::pursue && !seen[static_cast<int>(way)].falls,
            std::string("the walk pressed ") + sb::walk_way_name(way) +
                " over the edge: a way that does not fall was not chosen");
}

TEST(a_player_standing_on_the_way_is_walked_round_or_waited_for) {
  // A player standing 100 units along the walk's line on an open floor: the walk aims beside him
  // and just past him. In a corridor no wider than two boxes there is no room: it waits.
  FlipRoom open({FlipRoom::box({-512, -512, -64}, {1024, 512, 0})}, {-512, -512, -64},
                {1024, 512, 256}, {0, 0, 24});
  const sb::OtherBox him{{100, 4, 24}, {0, 0, 0}};
  const std::span<const sb::OtherBox> others(&him, 1);
  sh::Vec3f round;
  CHECK_MSG(sb::body_on_way(open.world, {0, 0, 24}, {400, 0, 24}, others, round),
            "a player standing on the line was not seen in the way");
  CHECK_MSG(round.x > 100 && round.y < -40,
            "the way round him is not beside and past him on the open side (" +
                std::to_string(round.x) + ", " + std::to_string(round.y) + ")");
  CHECK_MSG(!sb::body_on_way(open.world, {0, 0, 24}, {400, 0, 24}, std::span<const sb::OtherBox>(),
                             round),
            "nobody stands there, yet the way was put round someone");
  const sb::OtherBox runner{{100, 4, 24}, {300, 0, 0}};
  CHECK_MSG(!sb::body_on_way(open.world, {0, 0, 24}, {400, 0, 24},
                             std::span<const sb::OtherBox>(&runner, 1), round),
            "a player running on was taken for one standing in the way");
  FlipRoom corridor({FlipRoom::box({-512, -48, -64}, {1024, 48, 0})}, {-512, -48, -64},
                    {1024, 48, 256}, {0, 0, 24});
  CHECK_MSG(sb::body_on_way(corridor.world, {0, 0, 24}, {400, 0, 24}, others, round) &&
                round.x == 0 && round.y == 0,
            "no room round him in a corridor, yet the walk did not wait");
  // Waited for two seconds he is walked at for two, and waited for again.
  sb::Pilot p;
  int walked = 0;
  for (p.clock_s = 0; p.clock_s < 4; p.clock_s += 0.1) {
    const bool at_him = sb::pilot_parts::walks_at_body(p, true);
    CHECK_MSG(!at_him || p.clock_s > 1.9, "a player standing in the way was not waited for");
    walked += at_him ? 1 : 0;
  }
  CHECK_MSG(walked > 15, "a player who never moves was waited for for good (" +
                             std::to_string(walked) + " of 40 commands walked at him)");
}

TEST(a_goal_chained_past_a_pickup_is_run_through_not_stopped_at) {
  // An open floor: from the west to an item 384 east, and on past it 384 north (`pilot_chain`).
  // The route runs on through the item's node, the walk runs through the item itself (beside its
  // node) at a run, and arrives at the chain's goal; cut back (`pilot_unchain`), the goal is the
  // item again.
  FlipRoom room({FlipRoom::box({-512, -512, -64}, {1024, 1024, 0})}, {-512, -512, -64},
                {1024, 1024, 256}, {0, 0, 24});
  const sb::NavGraph& g = room.g;
  const int32_t start = sb::nav_nearest(g, {0, 0, 24}), item = sb::nav_nearest(g, {384, 0, 24});
  const int32_t then = sb::nav_nearest(g, {384, 384, 24});
  const sh::Vec3f item_at = g.nodes[static_cast<size_t>(item)].origin + sh::Vec3f{8, -12, -24};
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sh::MoveState st;
  st.origin = g.nodes[static_cast<size_t>(start)].origin;
  const sh::MoveSettings move;
  st.maxspeed = move.maxspeed;
  sh::MoveCmd still;
  still.msec = pr::kPilotMsec;
  sh::run_command(st, still, move, room.world);
  sb::PilotSense s;
  auto sense = [&] {
    s.origin = st.origin;
    s.velocity = st.velocity;
    s.onground = st.ground >= 0;
    s.maxspeed = st.maxspeed;
    s.world = &room.world;
  };
  sense();
  CHECK(sb::pilot_go(p, item, s));
  const size_t to_item = p.route.size();
  CHECK_MSG(sb::pilot_chain(p, then, item_at) && p.goal == then && p.route.back() == then &&
                p.via_k == static_cast<int32_t>(to_item) - 1,
            "the route was not chained on past the item to the next goal");
  sb::pilot_unchain(p);
  CHECK_MSG(p.goal == item && p.route.size() == to_item && p.via_k < 0,
            "cut back, the route does not end at the item");
  CHECK(sb::pilot_chain(p, then, item_at));
  bool arrived = false;
  for (int i = 0; i < 77 * 6 && !arrived; i++) {
    const sh::MoveCmd cmd = sb::pilot_step(p, s, pr::kPilotMsec);
    sh::run_command(st, cmd, move, room.world);
    sense();
    arrived = p.mode == sb::PilotMode::arrived;
  }
  CHECK_MSG(arrived, "the chain's goal was not reached: read pilot_step's mode on the way");
  CHECK_MSG(p.stats.via_touched == 1 && p.stats.via_missed == 0,
            "the item was not run through (" + std::to_string(p.stats.via_touched) + " through, " +
                std::to_string(p.stats.via_missed) + " missed)");
  CHECK_MSG(p.stats.via_speed > 200, "the item was run through at " +
                                         std::to_string(p.stats.via_speed) +
                                         " u/s: the walk slowed into it as into a goal");
}

// A route's every node passed in one command (a fast run over a dense stretch, a flight landing
// at the goal): the pass loop's guard ends on the route's last node, which is the goal, not a
// node to read past (the next node read past the route's end: a crash in a 4on4 on dm2).
TEST(a_route_passed_to_its_last_node_in_one_command_arrives) {
  FlipRoom room({FlipRoom::box({-512, -512, -64}, {1024, 1024, 0})}, {-512, -512, -64},
                {1024, 1024, 256}, {0, 0, 24});
  const sb::NavGraph& g = room.g;
  const int32_t start = sb::nav_nearest(g, {0, 0, 24});
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.origin = g.nodes[static_cast<size_t>(start)].origin;
  s.onground = true;
  s.world = &room.world;
  // A goal east whose route is nine nodes: eight links, the guard's eight passes.
  int32_t goal = -1;
  for (float x = 192; x <= 384 && goal < 0; x += 8) {
    const int32_t n = sb::nav_nearest(g, {x, 0, 24});
    CHECK(sb::pilot_go(p, n, s));
    if (p.route.size() == 9) goal = n;
  }
  CHECK_MSG(goal >= 0, "no goal east has a route of nine nodes: the floor's grid changed");
  if (goal < 0) return;
  s.origin = g.nodes[static_cast<size_t>(goal)].origin;  // already there: every node passed
  sb::pilot_step(p, s, pr::kPilotMsec);
  CHECK_MSG(p.mode == sb::PilotMode::arrived,
            "a route passed to its goal in one command did not arrive (pilot_step's pass loop)");
}

// Two ledges 128 apart over a pit 512 deep, and a route over it. Begun a stride from the lip beside
// the jump's line, he lines it up first; and standing still off the ground he is not in flight.
TEST(a_jump_over_a_deep_pit_begun_beside_its_line_is_lined_up_first) {
  FlipRoom room({FlipRoom::box({-512, -256, -576}, {640, 256, -512}),
                 FlipRoom::box({-512, -256, -512}, {0, 256, 0}),
                 FlipRoom::box({128, -256, -512}, {640, 256, 0})},
                {-512, -256, -576}, {640, 256, 256}, {-256, 0, 24});
  const sb::NavGraph& g = room.g;
  sb::PilotSettings set;
  set.backstep = true;
  set.lip_jump = true;
  sb::Pilot p;
  sb::pilot_init(p, g, set, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.origin = {-24, 0, 24};
  s.onground = true;
  s.world = &room.world;
  const int32_t far_side = sb::nav_nearest(g, {256, 0, 24});
  const auto begin = [&](sh::Vec3f from) {
    s.origin = from;
    CHECK(sb::pilot_go(p, far_side, s));
    p.mode = sb::PilotMode::walk;
    s.origin.y += 14;  // off the jump's line
    return sb::pilot_step(p, s, pr::kPilotMsec);
  };
  begin({-24, 0, 24});
  CHECK_MSG(p.deep_jump, "the pit under the jump was not seen to be deep");
  CHECK_MSG(p.mode == sb::PilotMode::run_up, "the jump was run at from beside its line");
  s.onground = false;  // held still off it, on what carries no weight
  begin({-24, 0, 24});
  CHECK(p.mode == sb::PilotMode::run_up || p.mode == sb::PilotMode::jump);
}

// Up onto a kerb with the floor right under the jump: the drop behind the kerb is seen in a
// campaign, where a flight over it is braked (e2m5's hall).
TEST(a_drop_behind_the_kerb_a_jump_lands_on_is_seen_in_a_campaign) {
  for (const float lip_walk : {0.f, 100.f}) {
    FlipRoom room({FlipRoom::box({-512, -256, -264}, {640, 256, -200}),
                   FlipRoom::box({-512, -256, -200}, {0, 256, 0}),
                   FlipRoom::box({0, -256, -200}, {64, 256, 32})},
                  {-512, -256, -264}, {640, 256, 256}, {-256, 0, 24});
    sb::PilotSettings set;
    set.backstep = true;
    set.lip_walk = lip_walk;
    sb::Pilot p;
    sb::pilot_init(p, room.g, set, sb::pilot_hands(sb::PilotHands::none), 77, 1);
    sb::PilotSense s;
    s.origin = {-48, 0, 24};
    s.onground = true;
    s.world = &room.world;
    CHECK(sb::pilot_go(p, sb::nav_nearest(room.g, {32, 0, 56}), s));
    for (int i = 0; i < 40 && !p.airborne; i++) {
      s.origin.x += 1;
      sb::pilot_step(p, s, pr::kPilotMsec);
    }
    CHECK(!p.deep_jump);
    CHECK(p.drop_jump == (lip_walk > 0));
  }
}

// Beside a pit in a campaign: the view is turned down the jump before a key is pressed, and one
// held off the run-up's start is run from where he stands, not pushed at for good.
TEST(a_run_up_he_is_held_short_of_is_run_from_where_he_stands) {
  FlipRoom room({FlipRoom::box({-512, -256, -576}, {640, 256, -512}),
                 FlipRoom::box({-512, -256, -512}, {0, 256, 0}),
                 FlipRoom::box({128, -256, -512}, {640, 256, 0})},
                {-512, -256, -576}, {640, 256, 256}, {-256, 0, 24});
  sb::PilotSettings set;
  set.backstep = true;
  set.lip_jump = true;
  set.lip_walk = 100;
  sb::Pilot p;
  sb::pilot_init(p, room.g, set, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.world = &room.world;
  s.onground = true;
  s.origin = {-24, 0, 24};
  CHECK(sb::pilot_go(p, sb::nav_nearest(room.g, {256, 0, 24}), s));
  p.mode = sb::PilotMode::walk;
  s.origin = {-40, 14, 24};
  sb::pilot_step(p, s, pr::kPilotMsec);  // to the walk's jump, which is lined up
  sh::Vec3f way = p.harm_to - p.harm_from;
  way.z = 0;
  sh::normalize(way);
  const sh::Vec3f aside = sh::Vec3f{-way.y, way.x, 0} * 14;
  s.origin = p.harm_from - way * 40 + aside;
  sb::pilot_face(p, 180);
  const sh::MoveCmd turn = sb::pilot_step(p, s, pr::kPilotMsec);
  CHECK(p.mode == sb::PilotMode::run_up);
  CHECK_MSG(turn.forward == 0 && turn.side == 0, "a key was held while the view swung round");
  // He never moves, whatever he presses: a lip beside him keeps him where he is, a stride short of
  // the start and beside the jump's line.
  s.origin = p.harm_from - way * 27 + aside;
  bool ran = false;
  for (int ms = 0; ms < 1500 && !ran; ms += pr::kPilotMsec) {
    sb::pilot_step(p, s, pr::kPilotMsec);
    ran = p.mode == sb::PilotMode::jump;
  }
  CHECK_MSG(ran, std::string("still lining up: ") + p.because);
}

// The longer run-up a campaign's jump over a drop is given (e2m5's ledge, a miss most of a minute's
// way round) is run from where it brings him to its speed, not from two strides short of there.
TEST(a_longer_run_up_over_a_drop_is_not_begun_short_of_its_speed) {
  FlipRoom room({FlipRoom::box({-512, -256, -576}, {640, 256, -512}),
                 FlipRoom::box({-512, -256, -512}, {0, 256, 0}),
                 FlipRoom::box({128, -256, -512}, {640, 256, 0})},
                {-512, -256, -576}, {640, 256, 256}, {-256, 0, 24});
  sb::PilotSettings set;
  set.backstep = true;
  set.lip_jump = true;
  set.lip_walk = 100;
  const auto begun = [&](float back) {  // whether he runs, standing `back` of the run-up behind it
    sb::Pilot p;
    sb::pilot_init(p, room.g, set, sb::pilot_hands(sb::PilotHands::none), 77, 1);
    sb::PilotSense s;
    s.world = &room.world;
    s.onground = true;
    s.origin = {-24, 0, 24};
    CHECK(sb::pilot_go(p, sb::nav_nearest(room.g, {256, 0, 24}), s));
    p.mode = sb::PilotMode::walk;
    s.origin = {-40, 0, 24};
    sb::pilot_step(p, s, pr::kPilotMsec);  // to the walk's jump, which is lined up
    CHECK_MSG(p.long_run > 0, "the jump over the pit was given no longer run-up");
    sh::Vec3f way = p.harm_to - p.harm_from;
    way.z = 0;
    sh::normalize(way);
    s.origin = p.harm_from - way * (back * p.long_run);
    p.mode = sb::PilotMode::run_up;
    sb::pilot_face(p, std::atan2(way.y, way.x) * 57.29578f);
    for (int ms = 0; ms < 200; ms += pr::kPilotMsec) {
      sb::pilot_step(p, s, pr::kPilotMsec);
      if (p.mode == sb::PilotMode::jump) return true;
    }
    return false;
  };
  CHECK_MSG(begun(1), "he does not run from the run-up's own point");
  CHECK_MSG(!begun(0.5f), "he runs from half the run-up, short of the jump's speed");
}

// A button let into the floor stands a few units proud: stepping down off it on a jump's run he
// runs on; well over the floor he is in flight, and lets go of the keys.
TEST(a_step_down_on_a_jumps_run_is_run_on_over) {
  FlipRoom room({FlipRoom::box({-512, -256, -576}, {640, 256, -512}),
                 FlipRoom::box({-512, -256, -512}, {0, 256, 0}),
                 FlipRoom::box({128, -256, -512}, {640, 256, 0})},
                {-512, -256, -576}, {640, 256, 256}, {-256, 0, 24});
  sb::PilotSettings set;
  set.lip_jump = true;
  sb::Pilot p;
  sb::pilot_init(p, room.g, set, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.world = &room.world;
  s.onground = true;
  s.origin = {-24, 0, 24};
  CHECK(sb::pilot_go(p, sb::nav_nearest(room.g, {256, 0, 24}), s));
  p.mode = sb::PilotMode::jump;
  p.airborne = false;
  s.onground = false;
  // Along the jump's own way, wherever on the lip it is laid.
  const sb::NavGraph& g = room.g;
  size_t j = 0;
  while (j + 2 < p.route.size() && g.nodes[static_cast<size_t>(p.route[j + 1])].origin.x < 128) j++;
  const sh::Vec3f from = g.nodes[static_cast<size_t>(p.route[j])].origin;
  const sh::Vec3f to = g.nodes[static_cast<size_t>(p.route[j + 1])].origin;
  p.k = j;
  sh::Vec3f way = to - from;
  way.z = 0;
  sh::normalize(way);
  s.origin = from - way * 12;
  s.velocity = way * 280;
  s.velocity.z = -20;
  s.origin.z = 25;
  sb::pilot_step(p, s, pr::kPilotMsec);
  CHECK_MSG(std::string(p.because) == "a step down on a jump's run",
            std::string("a step 1 unit high on the run was taken for flight: ") + p.because);
  s.origin.z = 60;
  sb::pilot_step(p, s, pr::kPilotMsec);
  CHECK(std::string(p.because) != "a step down on a jump's run");
}

// `jumpfly`: on human hands the run at the pit's jump reaches its start off the line or the speed,
// and a jump that lands from there is taken as it is (flown by the move first): no more run-ups
// than lining up again each time, and still across.
TEST(a_jump_that_lands_from_off_its_line_is_taken_not_lined_up_again) {
  const pr::Course& c = course();
  int32_t ups_off = 0, ups_on = 0, flown = 0;
  for (uint32_t seed = 1; seed <= 6; seed++) {
    sb::PilotSettings set;
    const pr::RunResult off =
        pr::run_course(c, c.map.platform, c.map.east_ledge, sb::PilotHands::human, seed, set);
    set.jump_fly = true;
    const pr::RunResult on =
        pr::run_course(c, c.map.platform, c.map.east_ledge, sb::PilotHands::human, seed, set);
    CHECK_MSG(on.arrived, "seed " + std::to_string(seed) +
                              ": with `jumpfly` the pilot did not cross the pit (a flown jump "
                              "fell short: read jump_flies's landing check)");
    ups_off += off.stats.run_ups;
    ups_on += on.stats.run_ups;
    flown += on.stats.jumps_flown;
  }
  std::printf("pit, human hands, 6 seeds: run-ups %d without jumpfly, %d with (%d flown)\n",
              ups_off, ups_on, flown);
  CHECK_MSG(ups_on <= ups_off, "jumpfly lined up more often than without it");
}

TEST(a_hop_steps_off_a_deep_narrow_drop_on_its_way_and_walks_on_from_its_foot) {
  // A slab 192 over the floor with a well 112 across through it (a ladder well's size): the way
  // to a point on the floor under the slab hops east along the slab, steps off into the well and
  // walks back west under it. Jumped at its lip, the hop flew the well and landed on its far rim;
  // its foot's way followed from up there walked the hopper round the rim for good.
  const FlipRoom room({FlipRoom::box({-512, -128, -64}, {512, 128, 0}),
                       FlipRoom::box({-512, -128, 192}, {0, 128, 256}),
                       FlipRoom::box({112, -128, 192}, {512, 128, 256}),
                       FlipRoom::box({0, -128, 192}, {112, -48, 256}),
                       FlipRoom::box({0, 48, 192}, {112, 128, 256})},
                      {-512, -128, -64}, {512, 128, 512}, {-448, 0, 280});
  sb::PilotSettings set;
  set.hop = true;
  set.lip_jump = true;
  for (const sb::PilotHands hands : {sb::PilotHands::none, sb::PilotHands::practised}) {
    const pr::RunResult r =
        pr::run_route(room.world, room.g, {-448, 0, 280}, {-384, 0, 24}, hands, 1, set);
    int lip_jumps_up_top = 0;
    for (size_t i = 0; i < r.because.size(); i++)
      if (r.trail[i].z > 200 && std::string(r.because[i]) == "at a lip: jump") lip_jumps_up_top++;
    const std::string who = hands == sb::PilotHands::none ? "no hands" : "practised hands";
    CHECK_MSG(r.arrived, who + ": the hopper did not reach the floor under the slab");
    CHECK_MSG(lip_jumps_up_top == 0,
              who + ": the well's lip was jumped " + std::to_string(lip_jumps_up_top) + " times");
  }
}

TEST(a_turn_within_a_jumps_flight_is_run_round_not_hopped_past) {
  // An open floor, the way east. Going east at 400 units a second the next jump follows it; going
  // north or back west it would fly off and away from it.
  FlipRoom room({FlipRoom::box({-512, -512, -64}, {1024, 1024, 0})}, {-512, -512, -64},
                {1024, 1024, 256}, {0, 0, 24});
  const sb::NavGraph& g = room.g;
  sb::Pilot p;
  sb::pilot_init(p, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 77, 1);
  sb::PilotSense s;
  s.origin = g.nodes[static_cast<size_t>(sb::nav_nearest(g, {0, 0, 24}))].origin;
  s.onground = true;
  s.maxspeed = 320;
  s.world = &room.world;
  CHECK(sb::pilot_go(p, sb::nav_nearest(g, {768, 0, 24}), s));
  p.k = 0;
  p.strafe_end_node = static_cast<int32_t>(p.route.size()) - 1;
  CHECK(!sb::pilot_parts::turn_in_flight(p, s, 400, 0));
  CHECK(!sb::pilot_parts::turn_in_flight(p, s, 400, 30));
  CHECK(sb::pilot_parts::turn_in_flight(p, s, 400, 90));
  CHECK(sb::pilot_parts::turn_in_flight(p, s, 400, 180));
}

TEST(a_goal_with_no_way_to_it_is_searched_for_now_and_then_while_he_stands) {
  sh::Server sv;
  sv.edicts.assign(2, sh::Edict{});
  sh::Edict& me = sv.edicts[1];
  me.origin = {0, 0, 24};
  me.flags = sh::kFlagOnGround;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {0, 0, 24};
  g.nodes[1].origin = {400, 0, 24};  // no link to it
  const auto searches = [&](bool walks) {
    sb::PilotBot b;
    // Begun as a game begins him: his hands press what he wants, and with none a command is unset.
    sb::pilot_init(b.pilot, g, sb::PilotSettings{}, sb::pilot_hands(sb::PilotHands::none), 100, 1);
    b.goals = {1};
    const sb::CmdSource next = sb::pilot_source(b);
    int n = 0;
    for (int k = 0; k < 100; k++) {  // a second of commands
      if (walks) me.origin.y += 10;
      next.next(next.ctx, sv, 0, 10);
      n += b.no_way_ms == 0 ? 1 : 0;
    }
    me.origin.y = 0;
    return n;
  };
  CHECK(searches(false) == 4);
  CHECK(searches(true) == 100);
  me.flags = 0;  // in the air he may land by a way at any moment
  CHECK(searches(false) == 100);
}
