// Tests: Quake III Arena's player move (games/shooters_edge/games/q3/defs/q3_move.hpp). The numbers
// its feel rests on, each on a world small enough to work out by hand: a dropped player comes to
// rest an eighth over the floor; a run levels off at 320 and stops; a jump adds 270 and must be
// pressed afresh; hops straight on gain nothing and a turning jump gains a great deal; an 18-unit
// stair is climbed and a 24-unit one is not; a ducked player is half as tall and a quarter as fast;
// a slick floor barely grips; deep water sinks a still player slowly and the bank is jumped; a
// landing says how hard it was; a command from the past does nothing and one far ahead is cut to
// a second; a fixed step length gives the same move whatever the command's length; the rounding
// is halves to even; a jump pad launches the living and raises its event once; a ladder of a
// version 38 map is climbed by looking up and held on to, and a map of Quake III's own has none.
// And the whole of it bit for bit: every recorded scenario (q3_move_scenarios.hpp) against
// tests/golden/classic_q3_move.txt, the table the game's own compiled move wrote (rewrite it with
// GE_GOLDEN_WRITE=1 only when the scenarios change, and check the new table against the game's
// move again: `make golden-q3-move`, while the working area lasts).
//
// ge:summary Test: Quake III Arena's move: run, jump, strafe jump, stairs, duck, water, golden
// ge:keywords test q3 q3-move run jump strafe-jump stairs duck slick water water-jump landing
// ge:keywords fixed-step snap golden recording course flat-world ladder climb version-38
// ge:skill classic shooter testing
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooter/brush_contents.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

namespace {

using namespace ge::classic;  // NOLINT(google-build-using-namespace)

constexpr const char* kGolden = "tests/golden/classic_q3_move.txt";
// A start close enough over a floor at 0 for the first step to find the ground under it.
constexpr float kRest = 24.125f;

// Two records byte for byte (the player state is a plain record with no padding).
bool same_bytes(const void* a, const void* b, size_t n) { return std::memcmp(a, b, n) == 0; }

Q3Command cmd(int forward = 0, int right = 0, int up = 0, float yaw = 0, int buttons = 0) {
  Q3Command c{};
  c.forward_move = static_cast<int8_t>(forward);
  c.right_move = static_cast<int8_t>(right);
  c.up_move = static_cast<int8_t>(up);
  c.angles[1] = q3_angle_to_short(yaw);
  c.buttons = buttons;
  c.weapon = kQ3Machinegun;
  return c;
}

// One player stepped through a world by commands of 8 ms.
struct Run {
  Q3World world;
  Q3PlayerState ps;
  Q3Move m{};
  Q3Feel
      feel{};  // the ground, air and water the move runs on: the game's own unless a test sets it
  const ge::shooter::BodyBoxes* body = nullptr;  // the boxes: the game's own unless a test sets it
  int32_t time;
  int msec = 8;

  Run(const Q3World& w, Vec3f at) : world(w), ps(q3_spawn_state(at)), time(ps.command_time) {}
  void step(Q3Command c, int n = 1) {
    for (int i = 0; i < n; ++i) {
      time += msec;
      c.server_time = time;
      m = {};
      m.cmd = c;
      m.feel = feel;
      m.body = body;
      q3_move(ps, m, world);
    }
  }
  bool grounded() const { return ps.ground_entity != kQ3EntityNone; }
  float speed() const { return m.xy_speed; }
  bool saw(int32_t event) const {
    return (ps.events[0] & ~kQ3EventBits) == event || (ps.events[1] & ~kQ3EventBits) == event;
  }
};

std::unique_ptr<Q3MoveCourse> course() {
  std::string error;
  auto c = q3_move_course(&error);
  CHECK_MSG(c != nullptr, error);
  return c;
}

TEST(a_dropped_player_comes_to_rest_an_eighth_over_the_floor) {
  Run r(q3_flat_world(), {0, 0, 40});
  CHECK(!r.grounded());
  r.step(cmd(), 200);
  CHECK(r.grounded() && r.ps.ground_entity == kQ3EntityWorld);
  CHECK(r.ps.origin[2] == 24.125f);
  CHECK(r.ps.velocity[0] == 0 && r.ps.velocity[1] == 0 && r.ps.velocity[2] == 0);
  CHECK(r.m.mins.z == -24 && r.m.maxs.z == 32 && r.m.maxs.x == 15);
  CHECK(r.ps.view_height == kQ3ViewStand);
}

TEST(a_run_levels_off_at_320_and_stops) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(), 4);
  r.step(cmd(127), 250);
  CHECK_MSG(r.speed() == 320.0f, std::to_string(r.speed()));
  CHECK(r.ps.velocity[0] == 320 && r.ps.velocity[1] == 0);
  CHECK((r.ps.legs_anim & ~kQ3AnimToggle) == kQ3LegsRun);
  r.step(cmd(), 125);
  CHECK(r.speed() == 0);
  CHECK((r.ps.legs_anim & ~kQ3AnimToggle) == kQ3LegsIdle);
  // The walk button halves a small wish, and a full wish is a run whatever the button says.
  r.step(cmd(64, 0, 0, 0, kQ3ButtonWalking), 250);
  CHECK_MSG(r.speed() > 150 && r.speed() < 170, std::to_string(r.speed()));
  CHECK((r.ps.legs_anim & ~kQ3AnimToggle) == kQ3LegsWalk);
}

TEST(a_jump_adds_270_and_must_be_pressed_afresh) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(), 4);
  r.step(cmd(0, 0, 127));
  CHECK(!r.grounded());
  CHECK_MSG(r.ps.velocity[2] == 264, std::to_string(r.ps.velocity[2]));  // 270, less 8 ms of fall
  CHECK(r.saw(kQ3EvJump));
  CHECK(r.ps.move_flags & kQ3MfJumpHeld);
  int jumps = 1;
  bool was = false;
  for (int i = 0; i < 400; ++i) {  // held: it lands and stays down
    r.step(cmd(0, 0, 127));
    if (!r.grounded() && was) ++jumps;
    was = r.grounded();
  }
  CHECK(jumps == 1 && r.grounded());
  r.step(cmd());
  r.step(cmd(0, 0, 127));
  CHECK(!r.grounded() && r.ps.velocity[2] == 264);
}

// Jump pressed on every landing with forward held: straight on it keeps the run's speed; with a
// side held and the view turned to the best angle every jump adds to it.
TEST(hops_straight_on_gain_nothing_and_a_turning_jump_gains) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(127), 50);
  float most = 0;
  for (int i = 0; i < 1500; ++i) {
    r.step(cmd(127, 0, r.grounded() ? 127 : 0));
    most = r.speed() > most ? r.speed() : most;
  }
  CHECK_MSG(most <= 321.0f, std::to_string(most));
  const std::vector<float> speeds = q3_strafe_jump_speeds(q3_flat_world(), 1500, 8);
  CHECK(speeds.size() == 1500);
  CHECK_MSG(speeds.back() > 2 * 320.0f, std::to_string(speeds.back()));
  float low = speeds[60];
  for (size_t i = 60; i < speeds.size(); ++i) {
    CHECK(speeds[i] >= low - 12);  // a landing's one step of friction is all it ever loses
    low = speeds[i] > low ? speeds[i] : low;
  }
}

TEST(a_stair_of_18_is_climbed_and_one_of_24_is_not) {
  const auto c = course();
  if (!c) return;
  Run r(c->world(), {200, 0, kRest});
  r.step(cmd(127), 400);
  // The stairs rise 4, 8, 16 and 18 to a top at 46; the next, 24 higher, stops the run.
  CHECK_MSG(r.ps.origin[2] > 46 + 24 && r.ps.origin[2] < 46 + 24.5f,
            std::to_string(r.ps.origin[2]));
  CHECK_MSG(r.ps.origin[0] > 490 && r.ps.origin[0] < 497, std::to_string(r.ps.origin[0]));
  CHECK(r.grounded());
}

TEST(a_steep_slope_is_no_ground_and_a_gentle_one_is) {
  const auto c = course();
  if (!c) return;
  // A rise of 1 in 4 is run up at the run's speed, standing on it all the way.
  Run gentle(c->world(), {200, 320, kRest});
  gentle.step(cmd(127), 60);
  CHECK_MSG(gentle.grounded() && gentle.ps.origin[2] > 30 && gentle.speed() > 310.0f,
            std::to_string(gentle.ps.origin[2]) + " " + std::to_string(gentle.speed()));
  // A rise of 2 in 1 is run at, slid up a little way and slid back off: never stood on.
  Run steep(c->world(), {200, 640, kRest});
  bool stood = false;
  float highest = 0;
  for (int i = 0; i < 300; ++i) {
    steep.step(cmd(127));
    if (steep.ps.origin[2] > kRest + 1 && steep.grounded()) stood = true;
    highest = steep.ps.origin[2] > highest ? steep.ps.origin[2] : highest;
  }
  CHECK(!stood);
  CHECK_MSG(highest > kRest + 1 && highest < 200, std::to_string(highest));
}

TEST(a_ducked_player_is_lower_and_a_quarter_as_fast) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(127, 0, -127), 250);
  CHECK(r.ps.move_flags & kQ3MfDucked);
  CHECK(r.m.maxs.z == 16 && r.ps.view_height == kQ3ViewDucked);
  CHECK_MSG(r.speed() == 80.0f, std::to_string(r.speed()));
  r.step(cmd(127), 250);
  CHECK(!(r.ps.move_flags & kQ3MfDucked) && r.m.maxs.z == 32 && r.speed() == 320.0f);
  // Under a roof too low to stand under, it stays ducked with the button up.
  const auto c = course();
  if (!c) return;
  Run t(c->world(), {1200, 0, kRest});
  t.step(cmd(127, 0, -127), 250);
  CHECK(t.ps.origin[0] > 1300 && t.ps.origin[0] < 1500);
  t.step(cmd(), 40);
  CHECK(t.ps.move_flags & kQ3MfDucked);
}

// Another game's body (classic remix's `cr_player_collision`): Quake II's ducks to 4 and is 32
// across, Quake's never ducks, and the dead lie in the body's dead box.
TEST(another_games_body_ducks_by_its_own_boxes) {
  Run q2(q3_flat_world(), {0, 0, kRest});
  q2.body = &ge::shooter::kQ2Body;
  q2.step(cmd(127, 0, -127), 50);
  CHECK(q2.ps.move_flags & kQ3MfDucked);
  CHECK(q2.m.maxs.z == 4 && q2.m.maxs.x == 16 && q2.m.mins.x == -16);
  q2.step(cmd(127), 50);
  CHECK(!(q2.ps.move_flags & kQ3MfDucked) && q2.m.maxs.z == 32);
  Run q1(q3_flat_world(), {0, 0, kRest});
  q1.body = &ge::shooter::kQ1Body;
  q1.step(cmd(127, 0, -127), 50);
  CHECK(!(q1.ps.move_flags & kQ3MfDucked) && q1.m.maxs.z == 32);
  q1.ps.move_type = kQ3MoveDead;
  q1.step(cmd(), 1);
  CHECK(q1.m.maxs.z == 32);
  q2.ps.move_type = kQ3MoveDead;
  q2.step(cmd(), 1);
  CHECK(q2.m.maxs.z == -8);
}

TEST(a_slick_floor_barely_grips) {
  const auto c = course();
  if (!c) return;
  Run r(c->world(), {660, -384, kRest + 1});  // the slab stands a unit proud
  r.step(cmd(), 4);
  CHECK(r.grounded());
  r.step(cmd(127), 25);  // 0.2 s: a floor gives the whole 320 in that time
  CHECK_MSG(r.speed() > 40 && r.speed() < 160, std::to_string(r.speed()));
  const float before = r.speed();
  r.step(cmd(), 25);
  CHECK_MSG(r.speed() >= before, std::to_string(r.speed()));  // and no friction takes it away
}

TEST(water_floats_slows_and_is_jumped_out_of) {
  const auto c = course();
  if (!c) return;
  Run r(c->world(), {-512, 0, -60});
  r.step(cmd());
  CHECK(r.m.water_level == 3 && r.m.water_type == kQ3Water);
  r.step(cmd(), 60);  // left alone it sinks slowly
  CHECK_MSG(r.ps.velocity[2] < 0 && r.ps.velocity[2] >= -60, std::to_string(r.ps.velocity[2]));
  Run swim(c->world(), {-512, 0, -60});
  swim.step(cmd(127), 100);
  CHECK_MSG(swim.speed() > 100 && swim.speed() <= 160, std::to_string(swim.speed()));
  // At the bank, facing the floor's edge 8 above the water: the water jump carries it out.
  Run bank(c->world(), {-290, 0, -16});
  bool jumped = false;
  for (int i = 0; i < 400; ++i) {
    bank.step(cmd(127));
    if (bank.ps.move_flags & kQ3MfTimeWaterJump) jumped = true;
  }
  CHECK(jumped);
  CHECK_MSG(bank.ps.origin[0] > -240 && bank.grounded(), std::to_string(bank.ps.origin[0]));
}

TEST(a_landing_says_how_hard_it_was_and_holds_no_jump_back) {
  const auto c = course();
  if (!c) return;
  Run r(c->world(), {1792, 0, 512 + kRest});  // on the tower
  r.step(cmd(), 4);
  CHECK(r.grounded());
  r.step(cmd(0, 127), 80);  // off its side
  int32_t landed = 0;
  for (int i = 0; i < 400 && !landed; ++i) {
    r.step(cmd());
    for (const int32_t e : {kQ3EvFallShort, kQ3EvFallMedium, kQ3EvFallFar})
      if (r.saw(e)) landed = e;
  }
  CHECK_MSG(landed == kQ3EvFallFar, std::to_string(landed));
  // The landing starts a 250 ms timer, which no part of the move waits for: a jump goes at once.
  CHECK((r.ps.move_flags & kQ3MfTimeLand) && r.ps.move_time > 200 && r.grounded());
  r.step(cmd(0, 0, 127));
  CHECK(!r.grounded() && r.ps.velocity[2] == 264);
}

// Another game's feel on the body: a jump that adds to the rise the player still carries, a
// landing that holds the next jump back (longer after a hard fall), and that game's pull in water.
TEST(a_worn_feel_adds_the_jump_to_a_rise_holds_a_landing_and_pulls_harder_in_water) {
  for (const bool adds : {false, true}) {
    Run r(q3_flat_world(), {0, 0, kRest});
    r.feel.jump_adds = adds;
    r.step(cmd(), 4);
    r.ps.velocity[2] = 8;  // a rise too slow to lift the feet
    r.step(cmd(0, 0, 127));
    CHECK(!r.grounded());
    CHECK_MSG(r.ps.velocity[2] == (adds ? 272 : 264), std::to_string(r.ps.velocity[2]));
  }
  const auto c = course();
  if (!c) return;
  for (const bool hard : {false, true}) {
    Run r(c->world(), {1792, 0, (hard ? 512.0f : 0.0f) + kRest + (hard ? 0.0f : 40.0f)});
    r.feel.land_pause_ms = 144;
    r.feel.hard_land_pause_ms = 200;
    if (hard) {
      r.step(cmd(), 4);
      r.step(cmd(0, 127), 80);  // off the tower's side
    }
    bool down = false;
    for (int i = 0; i < 400 && !down; ++i) {
      r.step(cmd());
      down = r.grounded() && (r.ps.move_flags & kQ3MfTimeLand) != 0;
    }
    CHECK(down);
    const int pause = hard ? 200 : 144;
    CHECK_MSG(r.ps.move_time > pause - 8 && r.ps.move_time <= pause,
              std::to_string(r.ps.move_time));
    r.step(cmd(0, 0, 127));  // refused while the pause lasts
    CHECK(r.grounded());
    r.step(cmd(), pause / 8 + 1);
    CHECK(!(r.ps.move_flags & kQ3MfTimeLand));
    r.step(cmd(0, 0, 127));
    CHECK(!r.grounded() && r.ps.velocity[2] == 264);
  }
  float early[2] = {};
  for (int i = 0; i < 2; ++i) {
    Run swim(c->world(), {-512, 0, -60});
    if (i == 1) swim.feel.water_accelerate = 10;
    swim.step(cmd(127), 10);
    early[i] = swim.speed();
  }
  CHECK_MSG(early[1] > early[0] * 1.5f, std::to_string(early[0]) + " " + std::to_string(early[1]));
}

TEST(an_old_command_does_nothing_and_a_far_one_is_cut_to_a_second) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(127), 10);
  const Q3PlayerState before = r.ps;
  Q3Move m{};
  m.cmd = cmd(127);
  m.cmd.server_time = r.ps.command_time - 5;
  q3_move(r.ps, m, r.world);
  CHECK(same_bytes(&before, &r.ps, sizeof before));
  m = {};
  m.cmd = cmd(127);
  m.cmd.server_time = r.ps.command_time + 5000;
  q3_move(r.ps, m, r.world);
  CHECK(r.ps.command_time == before.command_time + 5000);
  CHECK_MSG(r.ps.origin[0] - before.origin[0] < 321, std::to_string(r.ps.origin[0]));
}

TEST(a_fixed_step_gives_the_same_move_whatever_the_commands_length) {
  auto run = [](int msec, int n) {
    Run r(q3_flat_world(), {0, 0, kRest});
    r.msec = msec;
    for (int i = 0; i < n; ++i) {
      r.time += msec;
      Q3Command c = cmd(127, 127, 0, 20);
      c.server_time = r.time;
      r.m = {};
      r.m.cmd = c;
      r.m.fixed_msec = 8;
      q3_move(r.ps, r.m, r.world);
    }
    return r.ps;
  };
  const Q3PlayerState a = run(8, 40), b = run(40, 8);
  CHECK(a.command_time == b.command_time);
  CHECK(a.origin[0] == b.origin[0] && a.origin[1] == b.origin[1] && a.origin[2] == b.origin[2]);
  CHECK(a.velocity[0] == b.velocity[0] && a.velocity[2] == b.velocity[2]);
}

TEST(the_rounding_is_halves_to_even_and_never_minus_zero) {
  CHECK(q3_snap(0.5f) == 0 && q3_snap(1.5f) == 2 && q3_snap(2.5f) == 2 && q3_snap(-1.5f) == -2);
  CHECK(q3_snap(319.6f) == 320 && q3_snap(-0.6f) == -1);
  const float z = q3_snap(-0.25f);
  uint32_t u = 1;
  std::memcpy(&u, &z, 4);
  CHECK(u == 0);
}

TEST(the_view_is_the_commands_angles_plus_the_states_and_the_pitch_is_held) {
  Q3PlayerState ps = q3_spawn_state({0, 0, kRest});
  ps.delta_angles[1] = q3_angle_to_short(90);
  Q3Command c = cmd(0, 0, 0, 45);
  q3_view_angles(ps, c);
  CHECK_MSG(ps.view_angles[1] > 134.99f && ps.view_angles[1] < 135.01f,
            std::to_string(ps.view_angles[1]));
  c.angles[0] = q3_angle_to_short(120);  // past straight down
  q3_view_angles(ps, c);
  CHECK_MSG(ps.view_angles[0] > 87.8f && ps.view_angles[0] < 87.95f,
            std::to_string(ps.view_angles[0]));
  // The delta took up the rest, so turning back up answers at once.
  c.angles[0] = q3_angle_to_short(110);
  q3_view_angles(ps, c);
  CHECK(ps.view_angles[0] < 78.0f);
}

TEST(a_jump_pad_launches_the_living_and_says_so_once) {
  Run r(q3_flat_world(), {0, 0, kRest});
  r.step(cmd(), 4);
  q3_touch_jump_pad(r.ps, 7, {400, 0, 300});
  CHECK(r.ps.velocity[0] == 400 && r.ps.velocity[2] == 300);
  CHECK(r.ps.jumppad_entity == 7 && r.ps.event_sequence == 1);
  CHECK(r.ps.events[0] == kQ3EvJumpPad && r.ps.event_parms[0] == 0);  // flatter than 45 degrees
  r.step(cmd());
  CHECK(!r.grounded());
  q3_touch_jump_pad(r.ps, 7, {400, 0, 300});  // still in its trigger: no second event
  CHECK(r.ps.event_sequence == 1);
  q3_touch_jump_pad(r.ps, 8, {0, 100, 900});  // another pad, a steep launch
  CHECK(r.ps.event_sequence == 2 && r.ps.event_parms[1] == 1 && r.ps.velocity[2] == 900);
  Q3PlayerState watcher = q3_spawn_state({0, 0, kRest});
  watcher.move_type = kQ3MoveSpectator;
  q3_touch_jump_pad(watcher, 7, {0, 0, 900});
  CHECK(watcher.velocity[2] == 0 && watcher.event_sequence == 0);
  Q3PlayerState flyer = q3_spawn_state({0, 0, kRest});
  flyer.powerups[kQ3PowerFlight] = 99999;
  q3_touch_jump_pad(flyer, 7, {0, 0, 900});
  CHECK(flyer.velocity[2] == 0);
}

// A hall of a version 38 map: a floor at 0 and a ladder 256 tall on a wall at y -256, traced by
// Quake III's own rules (its stop an eighth short), as a server whose physics are Quake III's.
struct LadderHall {
  ge::bsp::Map map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  Q3BrushWorld brushes;

  LadderHall() {
    namespace br = ge::bsp;
    namespace sh = ge::shooter;
    br::BrushWorld w;
    w.models.resize(1);
    const float floor_lo[3] = {-512, -512, -16}, floor_hi[3] = {512, 512, 0};
    const float rungs_lo[3] = {-64, -272, 0}, rungs_hi[3] = {64, -256, 256};
    w.models[0].push_back(br::box_brush(floor_lo, floor_hi, sh::kSqSolid, "world/floor"));
    w.models[0].push_back(
        br::box_brush(rungs_lo, rungs_hi, sh::kSqSolid | sh::kSqLadder, "world/ladder"));
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<br::BrushTracer>(map, br::TraceRules::q3);
    brushes.tracer = tracer.get();
  }
};

TEST(a_ladder_of_a_version_38_map_is_climbed_by_looking_up_and_held_on_to) {
  LadderHall hall;
  const Q3World world = hall.brushes.world();
  CHECK(world.ladder != 0);
  Run r(world, {0, -200, kRest});
  Q3Command up = cmd(127, 0, 0, -90);
  up.angles[0] = q3_angle_to_short(-30);  // looking up
  r.step(up, 100);
  CHECK_MSG(r.ps.origin[2] > 100, std::to_string(r.ps.origin[2]));  // about 200 a second
  CHECK_MSG(r.ps.velocity[2] > 150 && r.ps.velocity[2] < 210, std::to_string(r.ps.velocity[2]));
  // Looking level with nothing pressed up or down: held on the rungs, neither rising nor falling.
  Q3Command hold = cmd(127, 0, 0, -90);
  r.step(hold, 40);
  const float held = r.ps.origin[2];
  r.step(hold, 40);
  CHECK_MSG(r.ps.origin[2] == held && r.ps.velocity[2] == 0, std::to_string(r.ps.origin[2]));
}

TEST(a_wall_of_quake_iiis_own_flat_world_is_no_ladder) { CHECK(q3_flat_world().ladder == 0); }

TEST(every_recorded_scenario_holds_golden) {
  const auto c = course();
  if (!c) return;
  const std::vector<std::string> lines = q3_move_recording(c->world());
  if (std::getenv("GE_GOLDEN_WRITE") != nullptr) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# Quake III Arena's move over the recorded scenarios "
           "(games/shooters_edge/games/q3/defs/q3_move_scenarios):\n"
           "# scenario, command, the hash of every state so far, origin, velocity, move flags and\n"
           "# time, ground, the events, the animations, the weapon, touches, water, xy speed.\n";
    for (const std::string& l : lines) out << l << "\n";
    return;
  }
  std::ifstream in(ge::test::root_path(kGolden));
  CHECK_MSG(in.good(), std::string("no ") + kGolden);
  std::vector<std::string> golden;
  for (std::string l; std::getline(in, l);)
    if (!l.empty() && l[0] != '#') golden.push_back(l);
  CHECK_MSG(golden.size() == lines.size(),
            "lines: " + std::to_string(lines.size()) + " golden: " + std::to_string(golden.size()));
  int shown = 0;
  for (size_t i = 0; i < lines.size() && i < golden.size() && shown < 5; ++i) {
    if (lines[i] == golden[i]) continue;
    ++shown;
    CHECK_MSG(false, "line " + std::to_string(i + 1) + "\n  ours   " + lines[i] + "\n  golden " +
                         golden[i]);
  }
}

}  // namespace
