// A monster stood in his way that he does not fight (bot/brain/way_body.hpp): met on the walk to
// his route's next stops, after a moment he turns to it, walks at it and strikes; one lying down,
// one far off and one beside the way are let be, and one that lies there is walked on over.
//
// ge:summary Tests a monster in his way: found ahead, turned to, struck, let be when down
// ge:keywords test way_body way_body_ahead doorway zombie blocked crowd
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/way_body.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/nav.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

// The least a BotView reads, over the bench's server.
struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// A floor, him at the origin on a route east (+x), and a monster 50 ahead of him.
struct Hall {
  lb::Bench bench;
  sb::NavGraph g;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  sb::WayBody b;
  int monster = 0;
  Hall() {
    bench.start({lb::box({-512, -512, -64}, {512, 512, 0})});
    sh::Edict& me = bench.ent(1);
    me.free = false;
    me.health = 100;
    me.flags = sh::kFlagOnGround;
    me.waterlevel = 0;
    me.solid = sh::kSolidSlidebox;
    me.origin = {0, 0, 24};
    monster = sh::spawn_edict(bench.sv);
    sh::Edict& m = bench.ent(monster);
    m.health = 60;
    m.solid = sh::kSolidSlidebox;
    m.mins = {-16, -16, -24};
    m.maxs = {16, 16, 40};
    m.size = m.maxs - m.mins;
    put({50, 0, 24});
    for (int i = 0; i < 3; i++) {
      sb::NavNode n;
      n.origin = {64.f * static_cast<float>(i + 1), 0, 24};
      g.nodes.push_back(n);
    }
    sb::Pilot& p = f->bot.pilot.pilot;
    p.g = &g;
    p.route = {0, 1, 2};
    p.k = 0;
    p.mode = sb::PilotMode::walk;
    f->bot.target = -1;
    f->bot.yaw = 90;  // looking north of his way
  }
  void put(sh::Vec3f at) {
    bench.ent(monster).origin = at;
    sh::link_edict(bench.sv, monster, false);
  }
  // `seconds` of commands from `t`; whether the last one was taken, and its keys.
  bool run(double t, double seconds, sh::MoveCmd& cmd) {
    View v(bench.sv);
    bool took = false;
    constexpr double kFrame_s = 0.0139;
    for (int i = 0; i * kFrame_s < seconds; i++) {
      cmd = {};
      took = sb::way_body(b, *f, sb::BotView(v), 1, t + i * kFrame_s, cmd);
    }
    return took;
  }
};

}  // namespace

TEST(a_monster_stood_in_his_way_is_turned_to_and_struck) {
  Hall h;
  sh::MoveCmd cmd;
  CHECK(!h.run(1, 0.2, cmd));  // a moment first: it may only be passing
  CHECK_MSG(h.run(1.2, 1, cmd),
            "a monster 50 units ahead on his route was not dealt with (way_body.cpp)");
  CHECK(cmd.forward > 0);
  CHECK((cmd.buttons & sh::kButtonAttack) != 0);
  CHECK_MSG(h.f->bot.yaw < 12 && h.f->bot.yaw > -12,
            "he strikes facing " + std::to_string(h.f->bot.yaw) + ", the monster at 0");
  // Down (a zombie lying there is not solid): he walks on.
  h.bench.ent(h.monster).solid = sh::kSolidNot;
  CHECK(!h.run(2.5, 0.1, cmd));
}

TEST(a_monster_that_is_not_in_his_way_or_is_his_target_already_is_let_be) {
  Hall h;
  sh::MoveCmd cmd;
  h.put({50, 80, 24});  // beside the way
  CHECK(!h.run(1, 1, cmd));
  h.put({150, 0, 24});  // on it, but far
  CHECK(!h.run(3, 1, cmd));
  h.put({50, 0, 24});
  h.f->bot.target = 5;  // he fights another: the fight has his hands
  CHECK(!h.run(5, 1, cmd));
}
