// The corner a shambler's lightning is waited out behind (bot/brain/foe_cover.hpp): with a pillar
// beside him he stands to his post, ducks behind it once its arms are up and stays there until the
// bolt is over, out of its sight too; with nothing near there is no duck.
//
// ge:summary Tests the duck behind a pillar as a shambler winds its lightning up
// ge:keywords test foe_cover shambler lightning pillar duck out_of_line campaign fight
// ge:skill shooterbots bots testing
#include "bot/brain/foe_cover.hpp"

#include <memory>
#include <string>
#include <string_view>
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

constexpr int kArmsUp = 67;  // a frame of its lightning

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "progs/shambler.mdl"}, sounds{""};
  std::string map_name = "test";
};

// A floor, him at the middle of it, a shambler 400 along x and, asked for, a pillar beside him.
struct Hall {
  ge::test::loop::Bench bench;
  View view{bench.sv};
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  sb::BotArsenal arsenal = shooters_edge::bots::first_arsenal();
  int foe = 0;
  explicit Hall(bool pillar) {
    std::vector<sh::Brush> world{ge::test::loop::box({-1024, -1024, -64}, {1024, 1024, 0})};
    if (pillar) world.push_back(ge::test::loop::box({16, 28, 0}, {64, 92, 120}));
    bench.start(world);
    foe = bench.spawn_box({400, 0, 24}, {-32, -32, -24}, {32, 32, 64}, sh::kSolidSlidebox,
                          sh::kMovetypeStep);
    bench.ent(foe).modelindex = 1;
    view.world.entities.resize(static_cast<size_t>(foe) + 1);
    view.world.entities[1].free = false;
    view.world.entities[1].origin = {0, 0, 24};
    sb::Contact c;
    c.ent = foe;
    c.visible = true;
    f->bot.senses.contacts.push_back(c);
    f->bot.target = foe;
    f->arsenal = &arsenal;
  }
  void frame(int n) { view.world.entities[static_cast<size_t>(foe)].frame = n; }
  bool cover(double t, sh::MoveCmd& cmd) {
    bench.sv.time = t;
    return sb::foe_cover(*f, sb::BotView(view), 1, 0, cmd);
  }
};

}  // namespace

TEST(beside_a_pillar_he_stands_and_ducks_behind_it_until_the_bolt_is_over) {
  Hall h(true);
  sh::MoveCmd cmd;
  cmd.forward = 320;
  CHECK(h.cover(10, cmd));
  CHECK(cmd.forward == 0 && cmd.side == 0);  // his post: not out into the open to it
  h.frame(kArmsUp);
  CHECK(h.cover(10.1, cmd) && h.f->stats.ducked == 0);  // no quicker than a person
  CHECK(h.cover(10.4, cmd) && h.f->stats.ducked == 1);
  CHECK(cmd.side < 0 || cmd.forward != 0);
  CHECK(sb::out_of_line(h.bench.sv, {400, 0, 64}, h.f->cover.spot));
  h.f->bot.senses.contacts[0].visible = false;  // behind it
  cmd = {};
  CHECK(h.cover(10.9, cmd));
  CHECK(!h.cover(11.3, cmd));  // over: the fight and the route have the feet again
}

TEST(he_stays_behind_it_for_as_long_as_that_monsters_fire_lasts) {
  Hall h(true);
  h.arsenal.dance = [](std::string_view model) {
    sb::FoeDance d = shooters_edge::bots::first_arsenal().dance(model);
    d.bolt_s = 2.5;
    return d;
  };
  sh::MoveCmd cmd;
  h.cover(10, cmd);
  h.frame(kArmsUp);
  h.cover(10.1, cmd);
  h.cover(10.4, cmd);
  h.f->bot.senses.contacts[0].visible = false;
  CHECK(h.cover(12, cmd));  // a tank's gun is still sweeping
  CHECK(!h.cover(12.8, cmd));
}

TEST(a_post_the_fight_gets_nowhere_from_is_left) {
  Hall h(true);
  sh::MoveCmd cmd;
  CHECK(h.cover(10, cmd));
  h.f->nowhere_foe = h.foe;
  h.f->nowhere_s = 11;
  CHECK(h.cover(20, cmd));
  h.f->nowhere_s = 13;  // neither has hurt the other for so long: the route has the feet
  CHECK(!h.cover(21, cmd));
  h.f->nowhere_foe = h.foe + 1;  // that was another's
  CHECK(h.cover(22, cmd));
}

TEST(with_the_axe_alone_he_goes_on_where_his_way_leads) {
  Hall h(true);
  h.f->range_fall = true;
  h.f->bot.pilot.pilot.mode = sb::PilotMode::walk;
  sh::MoveCmd cmd;
  cmd.forward = 320;
  CHECK(!h.cover(10, cmd) && cmd.forward == 320);  // no post kept, his guns empty
  h.frame(kArmsUp);
  h.cover(10.1, cmd);
  CHECK(h.cover(10.4, cmd) && h.f->stats.ducked == 1);  // out of its lightning all the same
}

TEST(in_the_open_there_is_nothing_to_duck_behind) {
  Hall h(false);
  sh::MoveCmd cmd;
  h.frame(kArmsUp);
  h.cover(10, cmd);
  CHECK(!h.cover(10.4, cmd) && h.f->stats.ducked == 0);
}
