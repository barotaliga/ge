// Out of what burns him (bot/brain/harm_out.hpp): in a pit of lava with no route he turns to the
// nearest dry floor he can climb onto and goes for it with jump held; on a route his feet keep to
// it while he fights; on dry ground and in plain water it leaves his keys alone.
//
// ge:summary Tests getting out of lava: the nearest bank, the turn and the keys, the route kept
// ge:keywords test harm_out dry_shore lava bank climb-out
// ge:skill shooterbots bots testing
#include "bot/brain/harm_out.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/harm_dive.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter/trace.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

sh::Brush box(int contents, sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b = ge::test::loop::box(lo, hi);
  b.contents = contents;
  return b;
}

// The least a BotView reads.
struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// A pit 48 deep between two banks (x < -200 and x > 200), `liquid` in it up to 16 under their
// tops; a wall stands before the east bank. He is nearer to that one, at x = 60.
struct Pit {
  ge::test::loop::Bench bench;
  sb::NavGraph g;
  View view{bench.sv};
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  explicit Pit(int liquid = sh::kContentsLava) {
    bench.start({box(sh::kContentsSolid, {-512, -512, -128}, {512, 512, -48}),
                 box(sh::kContentsSolid, {-512, -512, -48}, {-200, 512, 0}),
                 box(sh::kContentsSolid, {200, -512, -48}, {512, 512, 0}),
                 box(sh::kContentsSolid, {180, -512, -48}, {200, 512, 256}),
                 box(liquid, {-200, -512, -48}, {180, 512, -16})});
    for (const sh::Vec3f at : {sh::Vec3f{-230, 0, 24}, {230, 0, 24}, {0, 0, -24}}) {
      sb::NavNode n;
      n.origin = at;
      g.nodes.push_back(n);
    }
    g.harm = {0, 0, 1};
    view.world.entities.resize(2);
    view.world.entities[1].free = false;
    view.world.entities[1].origin = {60, 0, -24};
    view.world.entities[1].waterlevel = 1;
    f->features.set(sb::Feature::harmout, true);
    f->bot.pilot.pilot.g = &g;
    f->bot.target = -1;
    f->bot.yaw = 0;
  }
  bool run(int commands, sh::MoveCmd& cmd) {
    bool took = false;
    for (int i = 0; i < commands; i++) {
      cmd = {};
      cmd.angles.y = f->bot.yaw;
      took = sb::harm_out(*f, sb::BotView(view), 1, 3 + i * 0.0139, cmd);
    }
    return took;
  }
};

}  // namespace

TEST(the_nearest_bank_is_one_he_can_get_onto) {
  Pit p;
  const auto clear = [&](sh::Vec3f a, sh::Vec3f b) {
    return sh::trace_move(p.bench.sv, a, sh::kPlayerMins, sh::kPlayerMaxs, b, sh::kTraceNoMonsters,
                          1)
               .fraction >= 1;
  };
  CHECK(sb::dry_shore(p.g, clear, {60, 0, -24}) == 0);  // the near one is behind a wall
}

TEST(a_bank_he_is_back_in_the_lava_from_a_third_time_is_an_islet) {
  const Pit pit;
  CHECK(sb::islets(pit.g, std::vector<int32_t>{0, 1, 0}).empty());
  const std::vector<int32_t> found = sb::islets(pit.g, std::vector<int32_t>{0, 1, 0, 0});
  CHECK(found == (std::vector<int32_t>{0, 0, 0}));
}

TEST(with_no_route_he_turns_to_the_bank_and_goes_for_it) {
  Pit p;
  sh::MoveCmd cmd;
  CHECK(p.run(40, cmd));
  CHECK(std::fabs(std::fabs(p.f->bot.yaw) - 180) < 5);  // west, away from the walled bank
  CHECK(cmd.forward > 0);
  CHECK((cmd.buttons & sh::kButtonJump) == 0);  // too far off to jump at it yet
  p.view.world.entities[1].origin = {-170, 0, -24};
  CHECK(p.run(4, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0);
}

TEST(on_a_route_his_feet_keep_to_it_while_he_fights) {
  Pit p;
  p.f->bot.pilot.pilot.route = {2, 0};
  p.f->bot.pilot.pilot.k = 0;
  p.f->bot.pilot.pilot.mode = sb::PilotMode::walk;
  p.f->harm_since = 3;
  p.f->bot.target = 5;  // his view stays on it, to the east
  sh::MoveCmd cmd;
  CHECK(p.run(4, cmd));
  CHECK(cmd.forward < 0);  // backing out west
  CHECK(p.f->bot.yaw == 0.f);
  p.f->bot.target = -1;  // no fight, but something holds his feet still (a button looked at)
  CHECK(p.run(4, cmd));
  CHECK(cmd.forward < 0);
}

TEST(a_route_that_stays_in_it_is_no_way_out) {
  // e3m2: his next place to fight from lay in the lava too, and he walked to and fro in it.
  Pit p;
  sb::NavNode deeper;
  deeper.origin = {120, 0, -24};
  p.g.nodes.push_back(deeper);
  p.g.harm.push_back(1);
  p.f->bot.pilot.pilot.route = {2, 3};
  p.f->bot.pilot.pilot.k = 0;
  p.f->bot.pilot.pilot.mode = sb::PilotMode::walk;
  p.f->harm_since = 3;
  p.f->bot.target = 5;
  sh::MoveCmd cmd;
  CHECK(p.run(40, cmd));
  CHECK(std::fabs(std::fabs(p.f->bot.yaw) - 180) < 5);  // round to the bank, west
  CHECK(cmd.forward > 0);
}

TEST(slime_waded_on_the_way_is_not_stood_in_at_its_end) {
  Pit p(sh::kContentsSlime);
  p.g.waded = {0, 0, 1};
  p.f->bot.pilot.pilot.route = {2, 0};
  p.f->bot.pilot.pilot.k = 0;
  p.f->bot.pilot.pilot.mode = sb::PilotMode::walk;
  sh::MoveCmd cmd;
  CHECK(!p.run(20, cmd));  // through it, on purpose
  p.f->bot.pilot.pilot.mode = sb::PilotMode::arrived;
  CHECK_MSG(p.run(20, cmd),
            "his way ends in the slime and he waits there: harm_out.cpp takes him for wading");
}

TEST(a_leap_out_of_it_is_kept_on_toward_the_bank) {
  Pit p;
  sh::MoveCmd cmd;
  CHECK(p.run(40, cmd));
  p.view.world.entities[1].waterlevel = 0;  // clear of the lava at the top of a leap
  p.view.world.entities[1].origin.z = 30;
  CHECK(p.run(4, cmd));
  CHECK(cmd.forward > 0);
  p.bench.sv.edicts[1].flags |= sh::kFlagOnGround;  // on the bank: it is over
  CHECK(!p.run(4, cmd));
}

TEST(water_and_dry_ground_leave_him_alone) {
  Pit wet(sh::kContentsWater);
  sh::MoveCmd cmd;
  CHECK(!wet.run(4, cmd));
  Pit dry;
  dry.view.world.entities[1].origin = {-230, 0, 24};
  dry.view.world.entities[1].waterlevel = 0;
  CHECK(!dry.run(4, cmd));
}

// A pool of slime 200 deep, its banks too high to climb but for one behind a wall across it, which
// ends short of the bed.
TEST(a_pool_with_no_bank_is_left_under_the_wall_across_it) {
  ge::test::loop::Bench bench;
  bench.start({box(sh::kContentsSolid, {-512, -512, -300}, {512, 512, -200}),
               box(sh::kContentsSolid, {-512, -512, -200}, {-160, 512, 100}),
               box(sh::kContentsSolid, {60, -512, -120}, {90, 512, 200}),   // the wall
               box(sh::kContentsSolid, {260, -512, -200}, {512, 512, 16}),  // the low bank
               box(sh::kContentsSolid, {-512, -512, -200}, {512, -200, 200}),
               box(sh::kContentsSolid, {-512, 200, -200}, {512, 512, 200}),
               box(sh::kContentsSlime, {-160, -200, -200}, {260, 200, 0})});
  View view(bench.sv);
  view.world.entities.resize(2);
  sh::WorldEntity& him = view.world.entities[1];
  him.free = false;
  him.origin = {-60, 0, -10};
  him.waterlevel = 2;
  sb::NavGraph g;
  for (const sh::Vec3f at : {sh::Vec3f{-300, 0, 124}, {290, 0, 40}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  g.harm = {0, 0};
  sb::Fighter f;
  f.features.set(sb::Feature::harmout, true);
  f.bot.pilot.pilot.g = &g;
  f.bot.target = -1;
  sh::MoveCmd cmd;
  bool under = false;
  // Carried along his view and up by jump, at a swimmer's pace: under the wall and to the bank.
  for (int i = 0; i < 1500 && him.origin.x < 230; i++) {
    cmd = {};
    cmd.angles = {f.bot.pitch, f.bot.yaw, 0};
    CHECK(sb::harm_out(f, sb::BotView(view), 1, 3 + i * 0.0139, cmd));
    const sh::Vec3f ahead = sh::angle_vectors(cmd.angles).forward;
    const float go = cmd.forward > 0 ? 2.5f : 0.f;
    sh::Vec3f to = him.origin + ahead * go;
    if ((cmd.buttons & sh::kButtonJump) != 0) to.z += 2;
    to.z = std::fmin(to.z, -4.f);
    him.origin = sh::trace_move(bench.sv, him.origin, sh::kPlayerMins, sh::kPlayerMaxs, to,
                                sh::kTraceNoMonsters, 1)
                     .endpos;
    under |= him.origin.x > 60 && him.origin.x < 90;
  }
  CHECK(under);
  CHECK(him.origin.x > 200);
}

TEST(the_way_along_the_floor_ends_on_the_first_dry_node_by_time) {
  // Burning nodes in a row, a dry one past each end: the one by a lift is sooner than the nearer
  // one, whose link is a jump he cannot make down there.
  sb::NavGraph g;
  for (const float x : {0.f, 100.f, 200.f, 300.f, -100.f}) {
    sb::NavNode n;
    n.origin = {x, 0, 0};
    g.nodes.push_back(n);
  }
  g.harm = {1, 1, 1, 0, 0};
  const auto link = [&](size_t from, int32_t to, sb::NavKind kind) {
    sb::NavLink l;
    l.to = to;
    l.kind = kind;
    l.time_s = 1;
    if (g.nodes[from].links++ == 0) g.nodes[from].first_link = static_cast<int32_t>(g.links.size());
    g.links.push_back(l);
  };
  link(0, 4, sb::NavKind::jump);
  link(0, 1, sb::NavKind::walk);
  link(1, 2, sb::NavKind::swim);
  link(2, 3, sb::NavKind::ride);
  const auto open = [](sh::Vec3f, sh::Vec3f) { return true; };
  const std::vector<sh::Vec3f> way = sb::floor_out(g, open, {10, 0, 60});
  CHECK(way.size() == 4 && way.back().x == 300);
  CHECK(sb::floor_out(g, open, {10, 0, 300}).empty());  // too far over the floor to take it
  CHECK(sb::floor_out(g, [](sh::Vec3f, sh::Vec3f) { return false; }, {10, 0, 60}).empty());
}

TEST(a_raised_lift_over_the_slime_is_waited_for_from_beside_its_shaft) {
  static const sh::BrushModel kModel{};
  sb::NavMover plat;
  plat.model = &kModel;
  plat.absmin = {-64, 0, -336};
  plat.absmax = {64, 128, -280};
  sb::NavGraph g;
  g.movers = {plat};
  for (const float y : {64.f, -8.f, -40.f}) {  // under it, under its edge, clear of it
    sb::NavNode n;
    n.origin = {0, y, -256};
    g.nodes.push_back(n);
  }
  float top = 64;
  const auto now = [&](const sb::NavMover&) { return top; };
  const sh::Vec3f up{0, 64, 88}, self{0, 60, -180};
  const auto off = sb::off_the_lift(g, now, up, self);
  CHECK(off && off->y == -40);
  CHECK(!sb::off_the_lift(g, now, {200, 64, 88}, self));  // his way out goes up no lift
  top = -280;                                             // down: onto it
  CHECK(!sb::off_the_lift(g, now, up, self));
}
