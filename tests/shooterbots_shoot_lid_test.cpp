// A swimmer short of air under a wall that slid shut behind him (bot/brain/water.hpp `shoot_lid`):
// rising, he looks up and shoots it when a shot opens it, and leaves any other ceiling alone.
//
// ge:summary Tests a shut secret wall over a swimmer short of air shot open again
// ge:keywords test shoot_lid water air drowning secret-door shot
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/water.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

}  // namespace

TEST(a_shut_wall_over_a_swimmer_short_of_air_is_shot_open) {
  lb::Bench bench;
  bench.start({lb::box({-512, -512, -512}, {512, 512, -448})});
  const int lid =
      bench.spawn_box({0, 0, 60}, {-64, -64, -8}, {64, 64, 8}, sh::kSolidBbox, sh::kMovetypeNone);
  View view(bench.sv);
  view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts));
  sh::WorldEntity& me = view.world.entities[1];
  me.free = false;
  me.origin = {0, 0, 0};
  me.waterlevel = 3;
  auto f = std::make_unique<sb::Fighter>();
  sb::ButtonSpot spot;
  spot.ent = lid;
  spot.shoot = true;
  f->button_spots.push_back(spot);
  const auto shoots = [&] {
    sh::MoveCmd cmd;
    f->bot.look = false;
    sb::lid_look(*f, sb::BotView(view), 1, 20);
    f->bot.pitch = f->bot.look ? -80.0f : 0.0f;  // the hand got there
    const bool took = sb::shoot_lid(*f, sb::BotView(view), 1, 20, cmd);
    return took && cmd.angles.x < -45 && (cmd.buttons & sh::kButtonAttack) != 0;
  };
  f->under_since = 19;
  CHECK(!shoots());  // air enough
  f->under_since = 1;
  CHECK_MSG(shoots(),
            "he is short of air under a shut wall a shot opens and does not shoot (water.cpp)");
  f->button_spots[0].shoot = false;  // its button is elsewhere
  CHECK(!shoots());
  f->button_spots[0].shoot = true;
  me.origin.z = -200;  // far under it still
  CHECK(!shoots());
}
