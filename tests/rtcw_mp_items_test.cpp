// Return to Castle Wolfenstein's multiplayer items (rtcw_mp_items.hpp) and what each class gets of
// them (rtcw_mp_pickup.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's multiplayer items, and which class takes what
// ge:keywords test rtcw multiplayer item pickup health-pack ammo-pack two-handed objective
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace {

namespace gc = ge::classic;

constexpr int32_t kKeptTeam = 3;

gc::RtcwPlayerState dressed(int32_t play_as, bool axis, int32_t gun = 0) {
  gc::RtcwPlayerState ps;
  gc::RtcwMpOutfit outfit{.play_as = play_as, .gun = gun, .axis = axis};
  gc::rtcw_mp_outfit(ps, outfit);
  ps.persistant[kKeptTeam] = axis ? 1 : 2;
  ps.stats[gc::kRtcwStatPlayerClass] = play_as;
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = 100;
  return ps;
}

const gc::RtcwSpItem& row(int32_t n) { return gc::rtcw_mp_items()[size_t(n)]; }

}  // namespace

TEST(rtcw_mp_items_are_the_numbers_clients_know_them_by) {
  CHECK(gc::rtcw_mp_items().size() == 93);
  CHECK(gc::rtcw_mp_find_item("item_health") == 4);
  CHECK(gc::rtcw_mp_find_weapon_item(gc::kRtcwMpWeaponAmmo) == 35);
  CHECK(gc::rtcw_mp_find_item("team_CTF_redflag") == 75);
  CHECK(gc::rtcw_mp_find_item("team_CTF_blueflag") == 76);
  CHECK(gc::rtcw_mp_find_item("no_such_thing") == 0);
}

TEST(rtcw_a_class_takes_only_the_guns_that_are_its_own) {
  const int32_t mauser = gc::rtcw_mp_find_weapon_item(gc::kRtcwMpWeaponMauser);
  const int32_t sten = gc::rtcw_mp_find_weapon_item(gc::kRtcwMpWeaponSten);
  gc::RtcwPlayerState soldier = dressed(gc::kRtcwMpSoldier, true);
  const int32_t held = gc::rtcw_mp_gun_held(soldier);
  CHECK(held != 0);
  CHECK(!gc::rtcw_mp_wants({.item = &row(mauser), .count = 10, .let_go = true}, soldier));
  soldier.weapons[held / 32] = int32_t(uint32_t(soldier.weapons[held / 32]) & ~(1U << (held % 32)));
  CHECK(gc::rtcw_mp_gun_held(soldier) == 0);
  CHECK(gc::rtcw_mp_wants({.item = &row(mauser), .count = 10, .let_go = true}, soldier));

  gc::RtcwPlayerState leader = dressed(gc::kRtcwMpLieutenant, true);
  const int32_t his = gc::rtcw_mp_gun_held(leader);
  leader.weapons[his / 32] = int32_t(uint32_t(leader.weapons[his / 32]) & ~(1U << (his % 32)));
  CHECK(!gc::rtcw_mp_wants({.item = &row(mauser), .count = 10, .let_go = true}, leader));
  CHECK(gc::rtcw_mp_wants({.item = &row(sten), .count = 10, .let_go = true}, leader));
  const int32_t clip = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponSten).clip_of;
  gc::rtcw_mp_take({.item = &row(sten), .count = 7, .let_go = true}, leader);
  CHECK(gc::rtcw_mp_gun_held(leader) == gc::kRtcwMpWeaponSten);
  CHECK(leader.ammo_clip[clip] == 7);

  const gc::RtcwPlayerState medic = dressed(gc::kRtcwMpMedic, true);
  CHECK(!gc::rtcw_mp_wants({.item = &row(mauser), .count = 10, .let_go = true}, medic));
}

TEST(rtcw_a_health_pack_mends_twenty_up_to_the_most) {
  const gc::RtcwMpOffer pack{.item = &row(4), .let_go = true};
  gc::RtcwPlayerState ps = dressed(gc::kRtcwMpEngineer, false);
  CHECK(!gc::rtcw_mp_wants(pack, ps));
  ps.stats[gc::kRtcwStatHealth] = 50;
  CHECK(gc::rtcw_mp_wants(pack, ps));
  gc::rtcw_mp_take(pack, ps);
  CHECK(ps.stats[gc::kRtcwStatHealth] == 70);
  ps.stats[gc::kRtcwStatHealth] = 95;
  gc::rtcw_mp_take(pack, ps);
  CHECK(ps.stats[gc::kRtcwStatHealth] == 100);
}

TEST(rtcw_an_ammo_pack_fills_grenades_pistol_and_gun) {
  const gc::RtcwMpOffer pack{.item = &row(35), .let_go = true};
  gc::RtcwPlayerState ps = dressed(gc::kRtcwMpSoldier, true);
  const int32_t gun = gc::rtcw_mp_weapon(gc::rtcw_mp_gun_held(ps)).ammo_of;
  ps.ammo[gun] = 0;
  CHECK(gc::rtcw_mp_wants(pack, ps));
  gc::rtcw_mp_take(pack, ps);
  const int32_t once = ps.ammo[gun];
  CHECK(once > 0);
  for (int i = 0; i < 5; ++i) gc::rtcw_mp_take(pack, ps);
  CHECK(ps.ammo[gun] == 3 * once);
}

TEST(rtcw_an_objective_is_wanted_by_the_other_side_or_where_it_was_let_go) {
  const gc::RtcwPlayerState axis = dressed(gc::kRtcwMpSoldier, true);
  const gc::RtcwPlayerState allies = dressed(gc::kRtcwMpSoldier, false);
  CHECK(!gc::rtcw_mp_wants({.item = &row(75)}, axis));
  CHECK(gc::rtcw_mp_wants({.item = &row(75)}, allies));
  CHECK(gc::rtcw_mp_wants({.item = &row(75), .let_go = true}, axis));
}
