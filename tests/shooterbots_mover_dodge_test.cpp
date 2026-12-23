// Stepping clear of what crushes (bot/brain/mover_dodge.hpp): a train coming along the floor and a
// crusher coming down are left before they arrive; one that goes by, one that hurts nobody and one
// under his feet leave his keys alone.
//
// ge:summary The step clear of a train or a crusher
// ge:keywords mover_dodge moverdodge train crusher test
// ge:skill shooterbots bots testing
#include "bot/brain/mover_dodge.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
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
  explicit Floor(float dmg = 35) {
    bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0})});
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
    return sb::mover_dodge(*f, sb::BotView(*view), 1, cmd);
  }
};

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

TEST(a_crusher_coming_down_is_left) {
  Floor x;
  sh::MoveCmd cmd;
  CHECK(x.step({0, 0, 160}, {0, 0, -100}, cmd));
  CHECK(cmd.forward != 0 || cmd.side != 0);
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
