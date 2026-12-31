// Tests: Return to Castle Wolfenstein's single player items and weapons
// (games/shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp, rtcw_sp_weapons.hpp). The table keeps the
// game's numbering (row 0 is none, the binoculars last); a class is found exactly and a pickup
// name in any case; each kind's lookup finds the row the game finds; health and ammo give by skill;
// weapons share ammunition by their ammo weapon; the ammunition rows stop at the gauntlet; the
// second modes pair both ways.
//
// ge:summary Tests of Return to Castle Wolfenstein's item table and weapon rows:
// ge:summary order, lookups, pairs
// ge:keywords rtcw rtcw-items rtcw-weapons item-table lookup ammo-table alternate-weapon
// ge:skill classic testing
// test-links: ge_classic
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

using namespace ge::classic;

TEST(rtcw_sp_items_keep_the_games_numbers) {
  const auto items = rtcw_sp_items();
  CHECK(items.size() == 69);
  CHECK(items[0].class_name.empty() && items[0].kind == kRtcwItemBad);
  CHECK(items[1].class_name == "item_clipboard");
  CHECK(items[15].class_name == "weapon_gauntlet");
  CHECK(items[23].class_name == "NOT_weapon_garandRifle");
  CHECK(items[41].class_name == "ammo_9mm_small");
  CHECK(items[61].class_name == "holdable_wine");
  CHECK(items[68].class_name == "key_binocs");
  CHECK(items[68].kind == kRtcwItemKey && items[68].tag == kRtcwKeyBinocs);
  // every row but none has a class
  for (std::size_t i = 1; i < items.size(); ++i) {
    CHECK(!items[i].class_name.empty());
  }
}

TEST(rtcw_sp_items_found_by_class_and_by_name) {
  CHECK(rtcw_sp_find_item("weapon_mp40") == 24);
  CHECK(rtcw_sp_find_item("WEAPON_MP40") == 0);  // a map's class is matched exactly
  CHECK(rtcw_sp_find_item("weapon_garandRifle") == 0);
  CHECK(rtcw_sp_find_item("") == 0);
  CHECK(rtcw_sp_find_item_by_pickup("mp40") == 24);
  CHECK(rtcw_sp_find_item_by_pickup("Venom Tech Manual") == 63);
  CHECK(rtcw_sp_find_item_by_pickup("weapon_mp40") == 0);
  CHECK(rtcw_sp_find_item_by_name("weapon_MP40") == 24);
  CHECK(rtcw_sp_find_item_by_name("Flak Jacket") == 12);  // the first of two rows with that name
  CHECK(rtcw_sp_find_item_by_name("nothing") == 0);
  // the clipboard's pickup name is empty, so an empty name finds it
  CHECK(rtcw_sp_find_item_by_pickup("") == 1);
}

TEST(rtcw_sp_items_found_by_kind_and_tag) {
  CHECK(rtcw_sp_find_weapon_item(kRtcwWeaponMauser) == 18);
  CHECK(rtcw_sp_find_weapon_item(kRtcwWeaponSniperrifle) == 34);
  CHECK(rtcw_sp_find_weapon_item(kRtcwWeaponGarand) == 23);
  CHECK(rtcw_sp_find_weapon_item(kRtcwWeaponSniper) == 0);
  CHECK(rtcw_sp_find_weapon_item(99) == 0);
  CHECK(rtcw_sp_find_power_item(kRtcwPowerNofatigue) == 10);  // the stein before the brandy
  CHECK(rtcw_sp_find_power_item(kRtcwPowerRedflag) == 66);
  CHECK(rtcw_sp_find_holdable_item(kRtcwHoldBook3) == 65);
  CHECK(rtcw_sp_find_holdable_item(kRtcwHold11) == 0);
  CHECK(rtcw_sp_find_key_item(kRtcwKeyBinocs) == 68);
  CHECK(rtcw_sp_find_ammo_item(kRtcwWeaponLuger) == 41);  // the small box comes first
  CHECK(rtcw_sp_find_ammo_item(kRtcwWeaponMp40) == 0);    // 9mm weapons all fill the luger's
}

TEST(rtcw_sp_items_give_by_skill_and_share_ammunition) {
  const auto items = rtcw_sp_items();
  const RtcwSpItem& meal = items[rtcw_sp_find_item("item_health_turkey")];
  CHECK(meal.by_skill[0] == 45 && meal.by_skill[3] == 15);
  CHECK(meal.models[2] == "models/powerups/health/health_t1.md3");
  const RtcwSpItem& clip = items[rtcw_sp_find_item("ammo_30cal_small")];
  CHECK(clip.by_skill[0] == 5 && clip.by_skill[1] == 2);
  const RtcwSpItem& sten = items[rtcw_sp_find_item("weapon_sten")];
  CHECK(sten.ammo_of == kRtcwWeaponLuger && sten.clip_of == kRtcwWeaponSten);
  const RtcwSpItem& silencer = items[rtcw_sp_find_item("weapon_silencer")];
  CHECK(silencer.clip_of == kRtcwWeaponLuger);  // the silencer fires the luger's clip
  const RtcwSpItem& wine = items[rtcw_sp_find_item("holdable_wine")];
  CHECK(wine.more_sounds == "sound/pickup/holdable/use_wine.wav");
}

TEST(rtcw_sp_weapon_rows_and_pairs) {
  const RtcwSpWeapon mp40 = rtcw_sp_weapon(kRtcwWeaponMp40);
  CHECK(mp40.clip_most == 32 && mp40.ammo_most == 300);
  CHECK(rtcw_sp_weapon(kRtcwWeaponVenom).heat_most_ms == 5000 &&
        rtcw_sp_weapon(kRtcwWeaponSten).cool_per_s == 300);
  CHECK(rtcw_sp_weapon(kRtcwWeaponGarand).ammo_most == 10 &&
        rtcw_sp_weapon(kRtcwWeaponGauntlet).clip_most == 999);
  // no row past the gauntlet, and none for a number outside the table
  CHECK(rtcw_sp_weapon(kRtcwWeaponMortar).ammo_most == 0);
  CHECK(rtcw_sp_weapon(-1).death == kRtcwDeathUnknown &&
        rtcw_sp_weapon(kRtcwWeaponTesla).death == kRtcwDeathTesla);
  CHECK(kRtcwDeathBat == 70 && kRtcwWeaponCount == 32);
  // five pairs of modes, each leading back to where it started
  int paired = 0;
  for (int32_t w = 0; w < kRtcwWeaponCount; ++w) {
    const RtcwWeapon other = rtcw_sp_weapon_alternate(w);
    if (other == kRtcwWeaponNone) continue;
    paired += rtcw_sp_weapon_alternate(other) == w ? 1 : 100;
  }
  CHECK(paired == 10);
  CHECK(rtcw_sp_weapon_alternate(kRtcwWeaponLuger) == kRtcwWeaponSilencer &&
        rtcw_sp_weapon_alternate(kRtcwWeaponMp40) == kRtcwWeaponNone);
}
