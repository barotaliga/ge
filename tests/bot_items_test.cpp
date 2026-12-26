// What an item is worth going for (bot/brain/fighter_items.cpp) and what a player learns of the
// server's weapons by standing on their spots (bot/brain/knowledge.cpp).
//
// ge:summary Tests a full box of ammunition left lying, and weapons found not to stay
// ge:keywords test item_value ammo_max rockets-full weapons_go weapons_stay bare-spot knowledge
// ge:skill shooterbots bots testing
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/knowledge.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr int32_t kLauncher = 32;

// The least a BotView reads.
struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "gun"}, sounds{""};
  std::string map_name = "test";
};

// A player with a game of one gun, the launcher, its rockets the first ammunition.
struct Armed {
  std::array<sb::BotWeapon, 1> guns{};
  sb::BotArsenal arsenal;
  sb::Stats st;
  Armed() {
    guns[0].bit = kLauncher;
    guns[0].ammo = 0;
    guns[0].worth = 80;
    arsenal.weapons = guns;
    arsenal.launcher = kLauncher;
    arsenal.launcher_ammo = 0;
    arsenal.item_ammo = [](sb::ItemKind) { return 0; };
    arsenal.ammo_max[0] = 100;
    st.arsenal = &arsenal;
    st.health = 100;
  }
};

}  // namespace

TEST(a_box_of_what_he_is_full_of_is_worth_nothing) {
  Armed a;
  sb::ItemSpot box;
  box.kind = sb::ItemKind::rockets;
  box.present = true;
  a.st.items = kLauncher;
  a.st.ammo[0] = 99;
  CHECK(sb::fighter_parts::item_value(box, a.st) > 0);
  a.st.ammo[0] = 100;
  CHECK(sb::fighter_parts::item_value(box, a.st) == 0);
  a.st.items = 0;  // nor to one without the gun yet
  CHECK(sb::fighter_parts::item_value(box, a.st) == 0);
}

TEST(an_empty_spot_under_his_feet_tells_him_that_weapons_do_not_stay) {
  ge::test::loop::Bench bench;
  bench.start();
  View view{bench.sv};
  const auto f = std::make_unique<sb::Fighter>();
  Armed a;
  f->arsenal = &a.arsenal;
  f->weapons_stay = true;
  sb::ItemSpot gun;
  gun.kind = sb::ItemKind::weapon;
  gun.weapon = kLauncher;
  gun.present = gun.confirmed = true;
  gun.at = {0, 0, 24};
  gun.ent =
      bench.spawn_box(gun.at, {-16, -16, -24}, {16, 16, 32}, sh::kSolidTrigger, sh::kMovetypeToss);
  f->items.push_back(gun);
  const int me = bench.spawn_box({0, 0, 24}, {-16, -16, -24}, {16, 16, 32}, sh::kSolidSlidebox,
                                 sh::kMovetypeWalk);
  view.world.entities.resize(static_cast<size_t>(me) + 1);
  view.world.entities[static_cast<size_t>(me)].origin = {0, 0, 24};
  const auto stand = [&](double t) {
    sb::knowledge_update(*f, sb::BotView(view), me, {0, 0, 46}, a.st, t);
  };
  stand(10);
  CHECK(!f->weapons_go && f->items[0].present);  // one frame's gap tells nothing
  stand(10.5);
  CHECK(f->weapons_go);
  stand(10.6);
  CHECK(!f->items[0].present);  // waited for now, as any other item
}

// Quake III Arena's quad comes in half a minute and more after the start: known from the map, its
// entity met only once it is there.
TEST(an_item_that_comes_in_late_is_due_at_its_time_and_known_once_it_is_seen) {
  ge::test::loop::Bench bench;
  bench.start();
  View view{bench.sv};
  const auto f = std::make_unique<sb::Fighter>();
  sb::ItemSpot quad;
  quad.kind = sb::ItemKind::quad;
  quad.ent = -1;
  quad.at = {600, 0, 24};
  quad.late_s = 60;
  quad.model = "gun";
  f->items.push_back(quad);
  sb::knowledge_init(*f);
  CHECK(!f->items[0].present);
  Armed a;
  f->arsenal = &a.arsenal;
  const int me = bench.spawn_box({0, 0, 24}, {-16, -16, -24}, {16, 16, 32}, sh::kSolidSlidebox,
                                 sh::kMovetypeWalk);
  view.world.entities.resize(static_cast<size_t>(me) + 1);
  view.world.entities[static_cast<size_t>(me)].origin = {0, 0, 24};
  sb::knowledge_update(*f, sb::BotView(view), me, {0, 0, 46}, a.st, 10);
  CHECK(f->items[0].back_at == 70 && f->items[0].ent < 0);
  sb::ViewEntity seen;
  seen.ent = 9;
  seen.modelindex = 1;
  seen.origin = {600, 8, 40};
  f->bot.view.entities.push_back(seen);
  sb::knowledge_update(*f, sb::BotView(view), me, {0, 0, 46}, a.st, 71);
  CHECK(f->items[0].ent == 9);
}
