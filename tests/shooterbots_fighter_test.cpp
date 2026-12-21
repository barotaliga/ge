// A gun that stays where it lies is worth nothing to whoever has it, and a player in a small match
// with only what he spawned with wants a gun first (bot/brain/fighter_items.cpp).
// The fighter's climb out of the water at an edge (bot/brain/fighter.hpp): tried a few
// seconds, then the view is the aim's a while, then tried again. A hover sat on hangar1's lip over
// the bot's pool was never shot while the climb held the view on the edge for ten minutes.
//
// ge:summary Tests: a gun first in a small match, guns that stay, the climb out of the water
// ge:keywords test fighter climb_turn climb_out hangar1 hover water edge arms_first gun_had
// ge:keywords weapons-stay armfirst item_value small_habit
// ge:skill shooterbots testing
#include <array>
#include <cstdint>

#include "bot/brain/fighter.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/mind.hpp"
#include "bot/brain/team.hpp"
#include "check.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace sb = ge::shooterbots;
namespace fp = ge::shooterbots::fighter_parts;

TEST(the_climb_has_the_view_for_its_try_then_the_aim_for_its_rest) {
  double since = -1, rest = -1;
  int64_t yielded = 0;
  CHECK(sb::climb_turn(since, rest, 10, yielded));
  CHECK(since == 10);
  CHECK(sb::climb_turn(since, rest, 10 + sb::kClimbOutTry_s, yielded));
  CHECK(!sb::climb_turn(since, rest, 10.5 + sb::kClimbOutTry_s, yielded));  // the try is up
  CHECK(yielded == 1);
  CHECK(!sb::climb_turn(since, rest, 11 + sb::kClimbOutTry_s, yielded));  // the aim's rest
  CHECK(yielded == 1);
  const double back = 10.5 + sb::kClimbOutTry_s + sb::kClimbOutRest_s;
  CHECK(sb::climb_turn(since, rest, back, yielded));  // and a new try
  CHECK(since == back);
}

namespace {

struct Armed {
  std::array<sb::BotWeapon, 2> guns{};
  sb::BotArsenal arsenal;
  sb::Team team;
  sb::Fighter f;
  sb::Stats st;
  Armed() {
    guns[0].bit = 1;  // what a spawn gives
    guns[0].arms = 1;
    guns[1].bit = 2;  // a gun that fights
    guns[1].arms = 2;
    guns[1].ammo = 0;
    guns[1].cost = 1;
    arsenal.weapons = guns;
    f.arsenal = st.arsenal = &arsenal;
    f.team = &team;
    f.mind.players = 2;
    f.features = {};
    f.features.set(sb::Feature::armfirst, true);
    st.health = 100;
    st.items = 1;
    st.ammo[0] = 20;
    sb::ItemSpot gun;
    gun.kind = sb::ItemKind::weapon;
    gun.weapon = 2;
    f.items = {gun};
  }
};

}  // namespace

TEST(a_gun_first_in_a_small_match_until_one_that_fights_is_his) {
  Armed a;
  CHECK(fp::arms_first(a.f, a.st));
  CHECK(sb::small_habit(a.f, sb::Feature::routetime));
  a.f.mind.players = 8;  // a 4on4 keeps its team's plan
  CHECK(!fp::arms_first(a.f, a.st));
  CHECK(!sb::small_habit(a.f, sb::Feature::routetime));
  a.f.mind.players = 2;
  a.st.items = 3;
  CHECK(!fp::arms_first(a.f, a.st));
}

TEST(a_gun_that_stays_is_worth_nothing_to_whoever_has_it) {
  Armed a;
  a.f.items[0].stays = true;
  CHECK(fp::item_value(a.f.items[0], a.st) > 0);
  CHECK(!fp::gun_had(a.f, a.st, 0));
  a.st.items = 3;
  CHECK(fp::item_value(a.f.items[0], a.st) == 0);
  CHECK(fp::gun_had(a.f, a.st, 0));
  a.f.items[0].stays = false;  // one that goes when taken: its ammunition is worth the step
  CHECK(fp::item_value(a.f.items[0], a.st) > 0);
  CHECK(!fp::gun_had(a.f, a.st, 0));
}
