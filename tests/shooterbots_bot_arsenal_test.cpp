// The reach a bot's loaded weapons give it (kits/shooterbots/bot_arsenal.hpp `loaded_reach`):
// a blade alone is a reach of its own range, a gun carried with no ammunition adds nothing, and a
// loaded gun's range is the reach. The fighter turns from a foe kept in sight past a blade's reach
// (`outreach`): on e1m4 a bot out of shells held a fight with the axe for nine minutes against a
// monster across the pit.
//
// ge:summary Tests for the reach of a bot's loaded weapons: a blade's alone, a gun's when loaded
// ge:keywords test arsenal loaded_reach reach blade axe out-of-ammo outreach fighter
// ge:skill shooterbots testing
#include <array>

#include "check.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace {

namespace sb = ge::shooterbots;

struct TwoWeapons {
  std::array<sb::BotWeapon, 2> w{};
  sb::BotArsenal a;
  TwoWeapons() {
    w[0].bit = 1;  // a blade: no ammunition
    w[0].range = 72;
    w[1].bit = 2;  // a gun on shells
    w[1].ammo = 0;
    w[1].cost = 1;
    w[1].range = 1200;
    a.weapons = w;
  }
};

}  // namespace

TEST(a_blade_alone_reaches_its_own_range) {
  const TwoWeapons t;
  sb::Stats st;
  st.arsenal = &t.a;
  st.items = 1;
  CHECK(sb::loaded_reach(st) == 72);
  // The gun carried with no shells: still the blade's.
  st.items = 3;
  CHECK(sb::loaded_reach(st) == 72);
  st.ammo[0] = 5;
  CHECK(sb::loaded_reach(st) == 1200);
}

TEST(nothing_carried_reaches_nothing) {
  const TwoWeapons t;
  sb::Stats st;
  st.arsenal = &t.a;
  CHECK(sb::loaded_reach(st) == 0);
}

TEST(against_monsters_far_off_the_slow_nails_and_the_spread_give_way_to_the_scatter) {
  // The campaign's bots (`Fighter::range_fall`): past 900 units the nails take most of a second
  // to land and a walker steps out of their way, so the plain scatter is the better call; near,
  // the nails stay ahead of it. The matches' curves are unchanged.
  sb::BotWeapon scatter, spiker, heavy;
  scatter.curve = sb::WeaponCurve::scatter;
  spiker.curve = sb::WeaponCurve::spiker;
  heavy.curve = sb::WeaponCurve::heavy;
  CHECK(sb::weapon_score(spiker, 300, true) > sb::weapon_score(scatter, 300, true));
  CHECK(sb::weapon_score(heavy, 300, true) > sb::weapon_score(scatter, 300, true));
  CHECK(sb::weapon_score(scatter, 1100, true) > sb::weapon_score(spiker, 1100, true));
  CHECK(sb::weapon_score(scatter, 1100, true) < sb::weapon_score(scatter, 300, true));
  CHECK(sb::weapon_score(spiker, 1100) == sb::weapon_score(spiker, 300));  // the matches'
}

TEST(the_gun_never_lost_is_put_away_for_any_other_within_a_scatter_guns_reach) {
  // Quake II's blaster (10 to 15 a shot, two shots a second) beside its shotgun (48 a shot).
  sb::BotWeapon pistol, scatter;
  pistol.curve = sb::WeaponCurve::pistol;
  scatter.curve = sb::WeaponCurve::scatter;
  for (const bool far : {false, true}) {
    CHECK(sb::weapon_score(pistol, 200, far) < sb::weapon_score(scatter, 200, far));
    CHECK(sb::weapon_score(pistol, 600, far) < sb::weapon_score(scatter, 600, far));
    CHECK(sb::weapon_score(pistol, 1200, far) > sb::weapon_score(scatter, 1200, far));
  }
}
