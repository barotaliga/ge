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

TEST(the_lip_before_a_platform_not_here_yet_is_stopped_at_sooner) {
  sb::NavGraph g;
  g.nodes.resize(3);
  for (int i = 0; i < 3; i++)
    g.nodes[static_cast<size_t>(i)].origin = {64.f * static_cast<float>(i), 0, 24};
  g.nodes[1].first_link = 1;
  g.nodes[0].links = g.nodes[1].links = 1;
  g.links.resize(2);
  g.links[0].to = 1;
  g.links[1].to = 2;
  g.links[1].kind = sb::NavKind::ride;  // from the middle spot, on the platform's top
  g.links[1].mover = 7;
  Armed a;
  a.f.features.set(sb::Feature::jumpbrink, true);
  sb::Pilot& p = a.f.bot.pilot.pilot;
  p.g = &g;
  p.route = {0, 1, 2};
  p.k = 0;
  p.mode = sb::PilotMode::walk;
  sb::NavMover car;
  car.ent = 7;
  car.absmin = {32, -32, -300};
  car.absmax = {96, 32, -284};
  std::vector<sb::NavMover>& now = a.f.bot.pilot.now;
  now = {car};
  const float away = fp::brink_hand(a.f, ge::shooter::kFlagOnGround, {0, 0, 24}).late_s;
  now[0].absmin.z = -16;
  now[0].absmax.z = 0;
  const float here = fp::brink_hand(a.f, ge::shooter::kFlagOnGround, {0, 0, 24}).late_s;
  CHECK(here > 0);
  CHECK(away > here);
}

// Told as "sg", a pistol or a rifle was a shotgun to the team: a status names only the guns a team
// has a word for.
TEST(a_status_names_a_shotgun_only_where_one_is_carried) {
  Armed a;
  a.guns[0].curve = sb::WeaponCurve::scatter;  // a pistol: no double shares its rounds
  a.guns[0].ammo = 1;
  a.guns[1].curve = sb::WeaponCurve::double_;
  CHECK(sb::status_of(a.st).weapon.empty());
  a.guns[0].ammo = 0;  // the single of the double's shells
  CHECK(sb::status_of(a.st).weapon == "sg");
  a.st.items = 3;
  CHECK(sb::status_of(a.st).weapon == "ssg");
}
