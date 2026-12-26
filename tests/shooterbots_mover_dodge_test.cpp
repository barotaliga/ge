// Stepping clear of what crushes (bot/brain/mover_dodge.hpp): a train coming along the floor and a
// crusher coming down are left before they arrive; one that goes by, one that hurts nobody and one
// under his feet leave his keys alone.
//
// ge:summary The step clear of a train or a crusher
// ge:keywords mover_dodge moverdodge sill_ahead train crusher test
// ge:skill shooterbots bots testing
#include "bot/brain/mover_dodge.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/trace.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// Him at the origin looking east on an open floor, and a mover 64 across that takes `dmg`.
struct Floor {
  lb::Bench bench;
  std::unique_ptr<View> view;
  sb::NavGraph g;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  int mover = 0;
  explicit Floor(float dmg = 35) : Floor(std::vector<sh::Vec3f>{}, dmg) {}
  // With `walls`: pairs of corners.
  explicit Floor(const std::vector<sh::Vec3f>& walls, float dmg = 35) {
    std::vector<sh::Brush> solids{lb::box({-1024, -1024, -64}, {1024, 1024, 0})};
    for (size_t i = 0; i + 1 < walls.size(); i += 2)
      solids.push_back(lb::box(walls[i], walls[i + 1]));
    bench.start(solids);
    mover = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    sh::Edict& me = bench.sv.edicts[1];
    me.origin = {0, 0, 24};
    me.flags |= sh::kFlagOnGround;
    me.waterlevel = 0;
    if (dmg >= 10) g.crushers.push_back(mover);
    f->features.set(sb::Feature::moverdodge, true);
    f->bot.pilot.pilot.g = &g;
  }
  // The mover's box with its middle at `at`, moving at `v`, and what he presses.
  bool step(sh::Vec3f at, sh::Vec3f v, sh::MoveCmd& cmd) {
    sh::Edict& e = bench.sv.edicts[static_cast<size_t>(mover)];
    e.absmin = at - sh::Vec3f{32, 32, 32};
    e.absmax = at + sh::Vec3f{32, 32, 32};
    e.velocity = v;
    return sb::mover_dodge(*f, sb::BotView(*view), 1, 0, cmd);
  }
};

// mine4 again, with a run's own weight: the ground's friction and acceleration on what he presses,
// at full speed at `start` with the train 125 behind him, and a sill across the passage's mouth
// (from 240 to `to`). Whether he gets out by it.
bool out_over_the_sill(float start, float to = 320) {
  Floor x({{-1024, -164, 0},
           {1024, -100, 128},
           {-1024, 100, 0},
           {240, 164, 128},
           {to, 100, 0},
           {1024, 164, 128},
           {440, -100, 0},
           {504, 100, 128},
           {240, 100, 0},
           {to, 164, 14}});
  sh::Edict& me = x.bench.sv.edicts[1];
  me.origin.x = start;
  me.velocity = {320, 0, 0};
  sh::Vec3f train{start - 200, 0, 64};
  const sh::Vec3f half{75, 90, 60};
  constexpr float kTick = 1.f / 72;
  for (int tick = 0; tick < 180; tick++) {
    sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
    e.absmin = train - half;
    e.absmax = train + half;
    e.velocity = {230, 0, 0};
    sh::MoveCmd cmd;
    cmd.forward = 400;  // on down the hall
    sb::mover_dodge(*x.f, sb::BotView(*x.view), 1, tick / 72.0, cmd);
    const sh::Vec3f keys{static_cast<float>(cmd.forward), static_cast<float>(-cmd.side), 0};
    const float speed = sh::length(me.velocity), pressed = sh::length(keys);
    if (speed > 0)
      me.velocity = me.velocity * std::max(0.f, 1 - std::max(speed, 100.f) * 4 * kTick / speed);
    if (pressed > 0) {
      const sh::Vec3f way = keys * (1 / pressed);
      const float more = 320 - sh::dot(me.velocity, way);
      me.velocity = me.velocity + way * std::clamp(more, 0.f, 3200 * kTick);
    }
    // Stepped as feet do: over the sill, then down onto what is there.
    const sh::Vec3f up = me.origin + sh::Vec3f{0, 0, 18};
    sh::HullTrace go = sh::trace_move(x.bench.sv, up, sh::kPlayerMins, sh::kPlayerMaxs,
                                      up + me.velocity * kTick, sh::kTraceNormal, 1);
    if (go.fraction < 1) {  // on along the wall
      me.velocity = me.velocity - go.plane.normal * sh::dot(me.velocity, go.plane.normal);
      const float left_s = (1 - go.fraction) * kTick;
      go = sh::trace_move(x.bench.sv, go.endpos, sh::kPlayerMins, sh::kPlayerMaxs,
                          go.endpos + me.velocity * left_s, sh::kTraceNormal, 1);
    }
    me.origin = sh::trace_move(x.bench.sv, go.endpos, sh::kPlayerMins, sh::kPlayerMaxs,
                               go.endpos - sh::Vec3f{0, 0, 36}, sh::kTraceNormal, 1)
                    .endpos;
    train.x += 230 * kTick;
    if (train.x + half.x >= me.origin.x - 16 && train.x - half.x <= me.origin.x + 16 &&
        me.origin.y - 16 <= half.y)
      return false;
  }
  return me.origin.y > 100;  // in the passage
}

}  // namespace

TEST(a_train_coming_at_him_is_stepped_out_of_the_way_of) {
  Floor x;
  sh::MoveCmd cmd;
  CHECK(x.step({200, 10, 32}, {-300, 0, 0}, cmd));  // its middle a little to his left
  CHECK(cmd.side != 0);                             // across its course, not down it
  sh::MoveCmd ahead;
  ahead.forward = 400;  // he runs at it
  CHECK(x.step({300, 0, 32}, {-300, 0, 0}, ahead));
  CHECK(ahead.side != 0);
}

TEST(what_fills_a_hall_is_run_ahead_of_and_left_by_the_passage) {
  // mine4: a hall 200 wide east, the driller 150 wide up it behind him at 230 a second, and the
  // one way out of its lane a passage to the left 100 on.
  Floor x({{-1024, -164, 0},
           {1024, -100, 128},
           {-1024, 100, 0},
           {60, 164, 128},
           {180, 100, 0},
           {1024, 164, 128}});
  sh::Edict& me = x.bench.sv.edicts[1];
  sh::Vec3f train{-250, 0, 64};
  const sh::Vec3f half{75, 90, 60};
  for (int tick = 0; tick < 150; tick++) {
    sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
    e.absmin = train - half;
    e.absmax = train + half;
    e.velocity = {230, 0, 0};
    sh::MoveCmd cmd;
    sb::mover_dodge(*x.f, sb::BotView(*x.view), 1, tick / 72.0, cmd);
    const float dx = static_cast<float>(cmd.forward) * (320.f / 400 / 72);
    const float dy = static_cast<float>(-cmd.side) * (320.f / 400 / 72);
    const sh::HullTrace go = sh::trace_move(x.bench.sv, me.origin, sh::kPlayerMins, sh::kPlayerMaxs,
                                            me.origin + sh::Vec3f{dx, dy, 0}, sh::kTraceNormal, 1);
    me.origin = go.endpos;
    train.x += 230.f / 72;
    CHECK(train.x + half.x < me.origin.x - 16 || train.x - half.x > me.origin.x + 16 ||
          me.origin.y - 16 > half.y);
  }
  CHECK(me.origin.y > 100);  // in the passage
}

// mine4's passage dips at its mouth: off his feet for a moment there, he keeps on out of the lane.
TEST(off_his_feet_on_the_way_out_he_keeps_on) {
  Floor x;
  x.bench.sv.edicts[1].flags &= ~sh::kFlagOnGround;
  sh::MoveCmd cmd;
  CHECK(!x.step({200, 10, 32}, {-300, 0, 0}, cmd));  // a jump of his own is let fly
  x.f->lane_until = 1;
  CHECK(x.step({200, 10, 32}, {-300, 0, 0}, cmd));
  CHECK(cmd.forward != 0 || cmd.side != 0);
}

// The lintel of mine4's alcove: his head against it at the top of his jump, nothing led out for a
// moment, and his own way took him back into the lane.
TEST(on_the_way_out_he_keeps_to_it_while_nothing_else_is_found) {
  // Boxed in all round but the way the train comes from.
  Floor x(
      {{-64, -64, 0}, {-20, 64, 128}, {-20, 20, 0}, {64, 64, 128}, {-20, -64, 0}, {64, -20, 128}});
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(!x.step({200, 0, 32}, {-300, 0, 0}, cmd) || cmd.forward <= 0);
  x.f->lane_until = 0.2;
  x.f->lane_way = 90;
  x.f->lane_turn_at = 1;
  cmd = {};
  cmd.forward = 400;
  CHECK(x.step({200, 0, 32}, {-300, 0, 0}, cmd));
  CHECK(cmd.side < 0 && cmd.forward == 0);  // to his left still
}

// The sill is stepped over: read as a wall, he ran on past the passage to the hall's end.
TEST(a_passage_with_a_sill_across_it_is_a_way_out) {
  for (const float start : {230.f, 250.f, 270.f})
    CHECK_MSG(out_over_the_sill(start), "caught from " + std::to_string(start));
}

// mine4: turned for a narrow passage only as he came level with it, his run slid him past its mouth
// into the wall beside it. The keys are turned that much sooner.
TEST(a_narrow_passage_is_turned_into_before_he_is_level_with_it) {
  for (const float start : {60.f, 80.f, 100.f, 120.f, 140.f})
    CHECK_MSG(out_over_the_sill(start, 276), "caught from " + std::to_string(start));
}

// mine4: the curb of the alcove beside the drill's hall, its face a slope no step clears, threw a
// run at it up and stopped it there. It is jumped; a plain one as high is stepped over.
TEST(a_sloped_sill_on_the_way_out_is_jumped_and_a_plain_one_is_not) {
  for (const bool sloped : {true, false}) {
    Floor x;
    std::vector<sh::Brush> solids{lb::box({-1024, -1024, -64}, {1024, 1024, 0})};
    for (const float to : {1.f, -1.f}) {  // either side of the lane
      sh::Brush sill =
          lb::box({-1024, to > 0 ? 60.f : -124.f, 0}, {1024, to > 0 ? 124.f : -60.f, 14});
      if (sloped) sill.planes.push_back({{0, -0.8944272f * to, 0.4472136f}, -0.8944272f * 60});
      solids.push_back(sill);
    }
    x.bench.start(solids);
    x.mover = sh::spawn_edict(x.bench.sv);
    sh::Edict& me = x.bench.sv.edicts[1];
    me.origin = {0, 0, 24};
    me.flags |= sh::kFlagOnGround;
    sh::MoveCmd cmd;
    CHECK(x.step({200, 10, 32}, {-300, 0, 0}, cmd));
    CHECK((cmd.buttons & sh::kButtonJump) == 0);  // it is not near yet
    me.velocity = {0, x.f->lane_way > 180 ? -300.f : 300.f, 0};
    CHECK(x.step({200, 10, 32}, {-300, 0, 0}, cmd));
    CHECK(((cmd.buttons & sh::kButtonJump) != 0) == sloped);
  }
}

TEST(a_slow_wall_far_behind_him_is_outrun_not_dodged) {
  // e4m6: a wall down the hall behind him at 100 a second, a door out of its lane at the side.
  Floor x({{-1024, -164, 0},
           {1024, -100, 128},
           {-1024, 100, 0},
           {60, 164, 128},
           {180, 100, 0},
           {1024, 164, 128}});
  sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
  e.absmin = {-168, -90, 0};
  e.absmax = {-150, 90, 64};
  e.velocity = {100, 0, 0};
  sh::MoveCmd cmd;
  CHECK(!sb::mover_dodge(*x.f, sb::BotView(*x.view), 1, 0, cmd));  // left to his own way
  e.velocity = {230, 0, 0};
  CHECK(sb::mover_dodge(*x.f, sb::BotView(*x.view), 1, 0, cmd));
}

TEST(a_crusher_coming_down_is_left) {
  Floor x;
  sh::MoveCmd cmd;
  CHECK(x.step({0, 0, 160}, {0, 0, -100}, cmd));
  CHECK(cmd.forward != 0 || cmd.side != 0);
}

// mine4's ledge under its crusher, a shaft beside it: the step clear is one along the ledge.
TEST(a_step_clear_of_a_crusher_is_not_one_into_a_deep_pit) {
  Floor x;
  x.bench = {};
  // A ledge 48 wide, running east and west, 600 over the floors either side of it.
  x.bench.start({lb::box({-1024, -24, -600}, {1024, 24, 0}),
                 lb::box({-1024, -1024, -664}, {1024, 1024, -600})});
  x.mover = sh::spawn_edict(x.bench.sv);
  sh::Edict& me = x.bench.sv.edicts[1];
  me.origin = {0, 0, 24.03125f};
  me.flags |= sh::kFlagOnGround;
  x.g.crushers = {x.mover};
  x.f->bot.pilot.pilot.set.lip_walk = 100;
  sh::MoveCmd cmd;
  cmd.angles.y = 90;  // looking out over the pit
  CHECK(x.step({0, 0, 160}, {0, 0, -100}, cmd));
  CHECK_MSG(cmd.forward == 0 && cmd.side != 0,
            "the step clear of the crusher was one off the ledge: read deep_beside");
}

TEST(he_does_not_run_in_under_a_crusher_on_its_way_down) {
  Floor x;
  sh::MoveCmd ahead;
  ahead.forward = 400;
  // Two seconds up and 150 ahead: he would be in under it well before it is down.
  CHECK(x.step({150, 0, 300}, {0, 0, -100}, ahead));
  CHECK(ahead.forward <= 0 || ahead.side != 0);  // he waits, or goes round it
  sh::MoveCmd stood;
  CHECK(!x.step({150, 0, 300}, {0, 0, -100}, stood));  // beside it he is let be
}

TEST(a_crusher_behind_him_is_met_when_a_monster_blocks_his_way_on) {
  // e1m6: a slab at 50 a second up the passage behind him, an ogre before him.
  Floor x;
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(!x.step({-72, 0, 32}, {50, 0, 0}, cmd));  // the way on is free: he runs out ahead of it
  const int ogre = sh::spawn_edict(x.bench.sv);
  sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(ogre)];
  e.solid = sh::kSolidSlidebox;
  e.origin = {52, 0, 24};
  e.mins = {-32, -32, -24};
  e.maxs = {32, 32, 64};
  sh::link_edict(x.bench.sv, ogre, false);
  CHECK(x.step({-72, 0, 32}, {50, 0, 0}, cmd));
  CHECK(cmd.side != 0);  // out to the side of its course
}

TEST(a_lever_tipping_over_onto_him_is_stepped_out_from_under) {
  Floor x;
  sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
  e.origin = {-32, 0, 8};
  e.avelocity = {30, 0, 0};  // its top comes east, down on him
  sh::MoveCmd cmd;
  CHECK(x.step({-32, 0, 28}, {}, cmd));
  CHECK(cmd.side != 0 || cmd.forward > 0);
  // Tipping away from him, or down already, it is nothing to him.
  sh::MoveCmd away;
  e.avelocity = {-30, 0, 0};
  CHECK(!x.step({-32, 0, 28}, {}, away));
  sh::MoveCmd down;
  e.avelocity = {};
  CHECK(!x.step({-32, 0, 28}, {}, down));
}

TEST(what_does_not_come_at_him_leaves_his_keys_alone) {
  Floor x;
  sh::MoveCmd cmd;
  CHECK(!x.step({200, 200, 32}, {-300, 0, 0}, cmd));  // it goes by
  CHECK(!x.step({200, 0, 32}, {}, cmd));              // it stands
  CHECK(!x.step({0, 0, -40}, {0, 0, 100}, cmd));      // it comes up under his feet
  Floor soft(2);
  CHECK(!soft.step({200, 0, 32}, {-300, 0, 0}, cmd));  // a door that hurts nobody
}

namespace {

// A crusher (a door that came down) standing across his way east, its near face `gap` in front of
// his box, pushed at.
struct Shut : Floor {
  sh::MoveCmd cmd;
  explicit Shut(float gap) {
    sh::Edict& e = bench.sv.edicts[static_cast<size_t>(mover)];
    const float face = sh::kPlayerMaxs.x + gap;
    e.absmin = {face, -128, 0};
    e.absmax = {face + 64, 128, 128};
    f->crusher = mover;
    f->crusher_until = 6;
  }
  bool back(double t) {
    cmd = {};
    cmd.forward = 400;
    return sb::crusher_back(*f, sb::BotView(*view), 1, t, cmd);
  }
};

}  // namespace

TEST(a_crusher_standing_in_his_way_is_backed_off_from_and_watched) {
  Shut near(4);
  CHECK(near.back(0) && near.cmd.forward < 0 && near.cmd.side == 0);
  Shut far(100);  // off the plate that holds it down: he stands
  CHECK(far.back(0) && far.cmd.forward == 0 && far.cmd.side == 0);
}

TEST(a_crusher_that_has_risen_or_stood_too_long_is_run_under_again) {
  Shut x(4);
  sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
  e.absmin.z = 100;
  e.absmax.z = 228;
  CHECK(!x.back(1) && x.cmd.forward == 400 && x.f->crusher == 0);
  Shut y(4);
  CHECK(!y.back(7) && y.cmd.forward == 400);
}

// mine4: the companion waited before the car, a step under its floor, and it stood still for good.
TEST(a_train_he_holds_up_is_stepped_onto) {
  const auto pressed = [](float top, bool campaign, float gap, float speed = 0) {
    Floor x(0);
    sb::NavMover m;
    ge::shooter::BrushModel model;
    m.ent = x.mover;
    m.model = &model;
    m.stops = {{0, 0, 0}, {0, 512, 0}};
    x.g.movers.push_back(m);
    x.f->ledge_guard = campaign;
    sh::Edict& e = x.bench.sv.edicts[static_cast<size_t>(x.mover)];
    e.absmin = {-32, 16 + gap, top - 24};
    e.absmax = {32, 80 + gap, top};
    x.bench.sv.edicts[1].velocity = {speed, 0, 0};
    sh::MoveCmd cmd;
    for (int k = 0; k < 20; k++) sb::car_boarded(*x.f, sb::BotView(*x.view), 1, 1 + 0.05 * k, cmd);
    return cmd.side;
  };
  CHECK(pressed(16, true, 10) < 0);  // it is to his left
  CHECK(pressed(16, false, 10) == 0);
  CHECK(pressed(40, true, 10) == 0);       // too high to step on
  CHECK(pressed(16, true, 40) == 0);       // still on its way to him
  CHECK(pressed(16, true, 10, 300) == 0);  // he runs by
}
