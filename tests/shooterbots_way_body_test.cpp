// A monster stood in his way that he does not fight (bot/brain/way_body.hpp): met on the walk to
// his route's next stops, after a moment he turns to it, walks at it and strikes; one lying down,
// one far off and one beside the way are let be, and one that lies there is walked on over.
//
// ge:summary Tests a monster in his way: found ahead, turned to, struck, let be when down
// ge:keywords test way_body way_body_ahead doorway zombie blocked crowd
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <utility>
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

TEST(one_blow_of_the_double_barrel_is_asked_for_against_it_when_it_is_loaded) {
  static constexpr sb::BotWeapon kGuns[] = {
      {.bit = 1, .number = 2, .name = "sg", .ammo = 0, .cost = 1},
      {.bit = 2,
       .number = 3,
       .name = "ssg",
       .ammo = 0,
       .cost = 2,
       .curve = sb::WeaponCurve::double_},
      {.bit = 4, .number = 4, .name = "ng", .ammo = 1, .cost = 1, .curve = sb::WeaponCurve::spiker},
  };
  sb::BotArsenal arsenal;
  arsenal.weapons = kGuns;
  arsenal.ammo_count = 2;
  static float shells;
  arsenal.read = [](const sh::PlayerNumbers&, sb::Stats& st) {
    st.items = 7;
    st.weapon = 4;
    st.ammo[0] = shells;
    st.ammo[1] = 100;
  };
  const auto asked = [&](float loaded) {
    shells = loaded;
    Hall h;
    h.f->arsenal = &arsenal;
    int number = 0;
    View v(h.bench.sv);
    for (int i = 0; i < 100; i++) {
      sh::MoveCmd cmd;
      sb::way_body(h.b, *h.f, sb::BotView(v), 1, 1 + i * 0.0139, cmd);
      if (cmd.impulse != 0) number = cmd.impulse;
    }
    return number;
  };
  CHECK(asked(20) == 3);
  CHECK(asked(1) == 2);
  CHECK(asked(0) == 0);  // the nails go on
}

TEST(a_lob_in_hand_is_not_thrown_at_one_stood_against_him) {
  static constexpr sb::BotWeapon kGuns[] = {
      {.bit = 1, .number = 1, .name = "axe", .curve = sb::WeaponCurve::blade},
      {.bit = 2,
       .number = 3,
       .name = "ssg",
       .ammo = 0,
       .cost = 2,
       .curve = sb::WeaponCurve::double_},
      {.bit = 4,
       .number = 6,
       .name = "gl",
       .ammo = 1,
       .cost = 1,
       .blast = true,
       .curve = sb::WeaponCurve::lob},
  };
  sb::BotArsenal arsenal;
  arsenal.weapons = kGuns;
  arsenal.ammo_count = 2;
  static float shells;
  static int32_t held;
  arsenal.read = [](const sh::PlayerNumbers&, sb::Stats& st) {
    st.items = 7;
    st.weapon = held;
    st.ammo[0] = shells;
    st.ammo[1] = 10;
  };
  // The keys at the end of a stretch at it, and the guns asked for in it.
  const auto meets = [&](float loaded, int32_t in_hand, int fight_asks) {
    shells = loaded;
    held = in_hand;
    Hall h;
    h.f->arsenal = &arsenal;
    h.f->bot.yaw = 0;
    View v(h.bench.sv);
    int asked = 0, struck = 0;
    for (int i = 0; i < 90; i++) {
      sh::MoveCmd cmd;
      cmd.impulse = static_cast<uint8_t>(fight_asks);
      if (!sb::way_body(h.b, *h.f, sb::BotView(v), 1, 1 + i * 0.0139, cmd)) continue;
      if (cmd.impulse != 0) asked = cmd.impulse;
      struck += (cmd.buttons & sh::kButtonAttack) != 0;
    }
    return std::pair{asked, struck};
  };
  const auto lob = meets(10, 4, 0);
  CHECK_MSG(lob.first == 3 && lob.second == 0,
            "asked " + std::to_string(lob.first) + ", struck " + std::to_string(lob.second));
  CHECK(meets(0, 4, 0).first == 1);  // no shells: the blade
  const auto fight = meets(10, 2, 6);
  CHECK_MSG(fight.first == 0 && fight.second > 0,
            "the fight's ask for the lob went out while he struck: " + std::to_string(fight.first));
}

TEST(the_monster_he_stands_on_is_struck_whatever_his_way) {
  Hall h;
  h.f->bot.pilot.pilot.mode = sb::PilotMode::idle;  // no way out of the slot they are both in
  h.f->bot.pilot.pilot.route.clear();
  h.bench.ent(1).origin = {0, 0, 88};
  h.put({0, 0, 24});
  h.bench.ent(1).groundentity = h.monster;
  sh::MoveCmd cmd;
  CHECK(h.run(10, 2, cmd));
  CHECK(cmd.angles.x > 70);  // looking down at it
  CHECK((cmd.buttons & sh::kButtonAttack) != 0);
  CHECK(cmd.forward == 0);
}
