// The steps against a monster's own attack (bot/brain/foe_dance.hpp): an ogre walked up to until
// it is about to saw and then backed off from, not danced with a launcher up nor with another
// monster close by, and a fiend in the air stepped out from under with the side key alone, held one
// way until it is down.
//
// ge:summary Tests the monster dance: in and out of an ogre's saw, the side step under a leap
// ge:keywords test foe_dance dance_in ogre fiend knight leap side-step campaign fight
// ge:skill shooterbots bots testing
#include "bot/brain/foe_dance.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// The least a BotView reads.
struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "progs/ogre.mdl", "progs/demon.mdl"}, sounds{""};
  std::string map_name = "test";
};

// A floor, him at the middle of it looking along x, a monster `away` in front of him.
struct Hall {
  ge::test::loop::Bench bench;
  View view{bench.sv};
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  int foe = 0;
  Hall(int model, float away) {
    bench.start();
    foe = monster({away, 0, 24});
    bench.ent(foe).modelindex = model;
    view.world.entities.resize(2);
    view.world.entities[1].free = false;
    view.world.entities[1].origin = {0, 0, 24};
    f->arsenal = &shooters_edge::bots::first_arsenal();
    f->bot.target = foe;
  }
  int monster(sh::Vec3f at) {
    const int e = bench.spawn_box(at, sh::kPlayerMins, sh::kPlayerMaxs, sh::kSolidSlidebox,
                                  sh::kMovetypeStep);
    sb::Contact c;
    c.ent = e;
    c.visible = true;
    c.seen.x = at.x;
    c.seen.y = at.y;
    c.seen.z = at.z;
    f->bot.senses.contacts.push_back(c);
    return e;
  }
  sb::Contact& contact() { return f->bot.senses.contacts[0]; }
  bool dance(sh::MoveCmd& cmd, bool blast = false) {
    return sb::foe_dance(*f, sb::BotView(view), 1, 0, blast, cmd);
  }
};

}  // namespace

TEST(once_in_he_goes_on_in_to_the_near_mark_and_once_out_to_the_far_one) {
  const sb::FoeDance d{.near = 100, .far = 120};
  CHECK(sb::dance_in(d, true, 110) && !sb::dance_in(d, true, 99));
  CHECK(!sb::dance_in(d, false, 110) && sb::dance_in(d, false, 121));
}

TEST(an_ogre_is_walked_up_to_and_backed_off_from_when_it_can_saw) {
  Hall far(1, 300);
  sh::MoveCmd cmd;
  CHECK(far.dance(cmd) && cmd.forward > 0);
  Hall near(1, 80);
  cmd = {};
  CHECK(near.dance(cmd) && cmd.forward < 0);
}

TEST(no_dance_with_a_launcher_up_nor_between_two_of_them) {
  sh::MoveCmd cmd;
  Hall blast(1, 300);
  CHECK(!blast.dance(cmd, true) && cmd.forward == 0);
  Hall two(1, 180);
  two.monster({-150, 0, 24});
  CHECK(!two.dance(cmd) && cmd.forward == 0);
}

TEST(a_fiend_in_the_air_is_stepped_aside_from_one_way_until_it_is_down) {
  Hall h(2, 250);
  sh::MoveCmd cmd;
  cmd.forward = 320;
  CHECK(!h.dance(cmd));  // on its feet: fought as before
  h.contact().course = {-600, 0, 0};
  cmd.side = -320;
  CHECK(h.dance(cmd));
  const int side = cmd.side;
  CHECK(cmd.forward == 0 && side < 0);
  cmd = {};
  cmd.side = 320;  // his dodge turned the other way
  CHECK(h.dance(cmd) && cmd.side == side);
}

// Dropped onto one's head he walks off it, away from its middle; beside it or over it in the air
// his keys are his own.
TEST(he_walks_off_the_head_of_the_one_he_stands_on) {
  Hall hall(1, 10);
  sh::WorldEntity& own = hall.view.world.entities[1];
  const auto off = [&](sh::MoveCmd& cmd) {
    return sb::off_its_head(*hall.f, sb::BotView(hall.view), 1, 0, cmd);
  };
  own.flags = sh::kFlagOnGround;
  sh::MoveCmd cmd;
  own.origin = {0, 0, 80};  // it is 10 on along his view: back off it
  CHECK(off(cmd) && cmd.forward < 0 && cmd.side == 0);
  own.origin = {10, -12, 80};
  CHECK(off(cmd) && cmd.forward == 0 && cmd.side > 0);
  own.origin = {10, 1, 80};
  CHECK(off(cmd) && cmd.forward > 0);
  cmd = {};
  own.origin = {60, 0, 80};
  CHECK(!off(cmd) && cmd.forward == 0);
  own.origin = {0, 0, 24};
  CHECK(!off(cmd));
  own.origin = {0, 0, 80};
  own.flags = 0;
  CHECK(!off(cmd));
}
