// A Quake II player's team line (games/shooters_edge/games/q2/server/q2_team_info.hpp): the place,
// the figures, the weapons' word and the rounds for the best weapon, the armour's class, the
// powers.
//
// ge:summary Tests sq_team_info: the weapons' word, the rounds, the armour's class, the powerups
// ge:keywords q2 team-info sq_team_info team-overlay best-weapon test
// ge:skill shooter
#include <memory>
#include <string>

#include "check.hpp"
#include "shooter/team_overlay.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_team_info.hpp"

namespace {

namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

void give(sv::SqBody& b, sv::SqWeapon w, int rounds) {
  const sv::SqWeaponRow& r = sv::kSqWeapons[static_cast<int>(w)];
  const int item = sv::sq_item(r.item, r.pack);
  CHECK(item >= 0);
  b.counts[item] = 1;
  b.ammo[static_cast<int>(r.ammo)] = rounds;
}

}  // namespace

TEST(a_fresh_player_holds_the_blaster_alone_and_no_rounds) {
  sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
  sv::Q2Server& s = *sv::q2_of(r);
  s.players[3].body = sv::sq_new_body();
  s.players[3].move.origin[0] = 800, s.players[3].move.origin[1] = -160;
  const sh::TeamInfo t = sv::sq_team_info(s, 3);
  CHECK(t.slot == 3 && t.geared);
  CHECK(t.origin.x == 100 && t.origin.y == -20);
  CHECK(t.health == 100 && t.armour == 0 && t.gear.armour_class == 0);
  CHECK(t.gear.weapons.empty() && t.ammo == -1 && t.gear.powers.empty());
}

TEST(the_word_names_the_best_weapon_and_the_rounds_are_its_own) {
  sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
  sv::Q2Server& s = *sv::q2_of(r);
  sv::SqBody& b = s.players[0].body;
  b = sv::sq_new_body();
  give(b, sv::SqWeapon::shotgun, 20);
  CHECK(sv::sq_team_info(s, 0).gear.weapons == "SG" && sv::sq_team_info(s, 0).ammo == 20);
  give(b, sv::SqWeapon::rocket_launcher, 7);
  CHECK(sv::sq_team_info(s, 0).gear.weapons == "RL" && sv::sq_team_info(s, 0).ammo == 7);
  give(b, sv::SqWeapon::railgun, 12);
  CHECK(sv::sq_team_info(s, 0).gear.weapons == "RLRG" && sv::sq_team_info(s, 0).ammo == 12);
}

TEST(the_armour_worn_is_its_class_and_a_running_quad_its_letter) {
  sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
  sv::Q2Server& s = *sv::q2_of(r);
  sv::Q2Player& p = s.players[0];
  p.body = sv::sq_new_body();
  p.body.armour = sv::SqArmour::combat, p.body.armour_count = 50;
  p.quad_until = s.level_time + 10;
  const sh::TeamInfo t = sv::sq_team_info(s, 0);
  CHECK(t.armour == 50 && t.gear.armour_class == 2 && t.gear.powers == "Q");
  // The line a client reads back says the same.
  const auto back = sh::parse_team_info(sh::team_info_line(t));
  CHECK(back && back->geared && back->gear.armour_class == 2 && back->gear.powers == "Q");
}
