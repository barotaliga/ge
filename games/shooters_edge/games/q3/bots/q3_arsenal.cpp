// Quake III Arena's arsenal as its bots read it (q3_arsenal.hpp).
//
// ge:summary Quake III Arena's arsenal as its bots read it: weapons, item rows, ammunitions
// ge:keywords q3-arsenal q3_arsenal q3_item_ammo q3_rows bot-arsenal q3
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include "shooters_edge/games/q3/bots/q3_arsenal.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <vector>

#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/profiles/items.hpp"

namespace shooters_edge::bots {

namespace gc = ge::classic;

namespace {

using shooters_edge::profiles::ItemKind;

// A weapon's own ammunition is the bots' number one below the weapon's (the gauntlet's 0 holds
// none). The item kinds of the eight, in that order from the machinegun's bullets.
constexpr ItemKind kAmmoKinds[] = {ItemKind::nails,   ItemKind::shells,     ItemKind::grenades,
                                   ItemKind::rockets, ItemKind::ammo_more1, ItemKind::slugs,
                                   ItemKind::cells,   ItemKind::ammo_more2};

int ammo_number(int32_t weapon) { return weapon - 1; }

int q3_item_ammo(ItemKind kind) {
  const auto* at = std::find(std::begin(kAmmoKinds), std::end(kAmmoKinds), kind);
  return at != std::end(kAmmoKinds) ? ammo_number(gc::kQ3Machinegun) + int(at - kAmmoKinds) : -1;
}

void q3_read(const ge::shooter::PlayerNumbers& n, Stats& st) {
  st.items = n.carried;
  st.weapon = n.held;
  for (int k = 0; k < kMaxAmmo; k++) st.ammo[k] = n.stock[k];
}

// A power first comes out half a minute to a minute into a match: looked for from here on, s.
constexpr float kPowerFirst_s = 60;

int no_monster(std::string_view) { return 0; }

// The game's items as the bots' rows: armour by its amount, health (the mega health and the small
// one that goes past the most apart), the weapons by their bit, each ammunition, the damage power
// and the battle suit; the rest (holdables, the other powers, flags) left out.
std::vector<shooters_edge::profiles::ItemRow> q3_rows() {
  std::vector<shooters_edge::profiles::ItemRow> out;
  for (const gc::Q3Item& it : gc::q3_items()) {
    shooters_edge::profiles::ItemRow r;
    r.class_name = it.class_name;
    r.name = it.pickup_name;
    r.amount = static_cast<float>(it.quantity);
    bool keep = true;
    switch (it.kind) {
      case gc::kQ3ItemArmor:
        r.kind = it.quantity >= 100  ? ItemKind::armor3
                 : it.quantity >= 50 ? ItemKind::armor2
                                     : ItemKind::armor1;
        r.respawn_s = gc::kQ3ReturnArmour;
        break;
      case gc::kQ3ItemHealth:
        r.kind = it.quantity >= 100 ? ItemKind::mega : ItemKind::health;
        r.respawn_s = float(it.quantity >= 100 ? gc::kQ3ReturnMegaHealth : gc::kQ3ReturnHealth);
        break;
      case gc::kQ3ItemWeapon:
        keep = it.tag > gc::kQ3WeaponNone && it.tag < gc::kQ3GrapplingHook;
        r.kind = ItemKind::weapon;
        r.weapon = int32_t{1} << it.tag;
        r.respawn_s = gc::kQ3ReturnWeapon;
        break;
      case gc::kQ3ItemAmmo:
        keep = it.tag >= gc::kQ3Machinegun && it.tag <= gc::kQ3Bfg;
        if (keep) r.kind = kAmmoKinds[it.tag - gc::kQ3Machinegun];
        r.respawn_s = gc::kQ3ReturnAmmo;
        break;
      case gc::kQ3ItemPowerup:
        keep = it.tag == gc::kQ3PowerQuad || it.tag == gc::kQ3PowerBattleSuit;
        r.kind = it.tag == gc::kQ3PowerQuad ? ItemKind::quad : ItemKind::pent;
        r.respawn_s = gc::kQ3ReturnPower;
        r.late_s = kPowerFirst_s;
        r.model = it.models[0];
        break;
      default:
        keep = false;
        break;
    }
    if (keep && !r.class_name.empty()) out.push_back(r);
  }
  return out;
}

// How each weapon is aimed and scored: its shot's speed, how much under the target a blast is
// aimed, how wide the trigger takes the target, the range it is fired within, whether it streams,
// whether it blasts, its curve of worth by range, its worth to pick up and the arms it lends, and
// the aim trait it is held by.
struct Q3Use {
  int32_t weapon;
  float speed, aim_dz, width, range;
  bool stream, blast;
  WeaponCurve curve;
  float worth, arms;
  int aim_slot;
};
constexpr Q3Use kQ3Uses[] = {
    {gc::kQ3Gauntlet, 0, 0, 32, 64, true, false, WeaponCurve::blade, 0, 1, 0},
    {gc::kQ3Machinegun, 0, 0, 20, 1500, true, false, WeaponCurve::hitscan, 20, 1.1f, 1},
    {gc::kQ3Shotgun, 0, 0, 32, 600, false, false, WeaponCurve::tight, 40, 1.3f, 0},
    {gc::kQ3GrenadeLauncher, 700, -20, 40, 500, false, true, WeaponCurve::lob, 35, 1.4f, 2},
    {gc::kQ3RocketLauncher, 900, -20, 96, 1200, false, true, WeaponCurve::rocket, 80, 2, 3},
    {gc::kQ3LightningGun, 0, 0, 24, 768, true, false, WeaponCurve::beam, 70, 1.8f, 4},
    {gc::kQ3Railgun, 0, 0, 12, 4000, false, false, WeaponCurve::rail, 85, 2, 0},
    {gc::kQ3PlasmaGun, 2000, 0, 32, 1000, true, true, WeaponCurve::heavy, 60, 1.6f, 1},
    {gc::kQ3Bfg, 2000, -20, 128, 1500, false, true, WeaponCurve::big_blast, 100, 2, 3},
};

struct Q3Arsenal {
  std::vector<BotWeapon> weapons;
  std::vector<shooters_edge::profiles::ItemRow> rows;
  shooters_edge::profiles::ItemTables tables;
  BotArsenal arsenal;
};

Q3Arsenal make_q3() {
  Q3Arsenal out;
  for (const Q3Use& u : kQ3Uses) {
    const gc::Q3Arm& arm = gc::q3_arm(u.weapon);
    const int ammo = u.weapon == gc::kQ3Gauntlet ? -1 : ammo_number(u.weapon);
    const float refire = static_cast<float>(arm.refire_ms) * 0.001f;
    // The name is a literal of the weapon table, so it ends in a zero.
    out.weapons.push_back(make_weapon_row(int32_t{1} << u.weapon, u.weapon, arm.name.data(), ammo,
                                          1, u.speed, u.aim_dz, u.width, u.range, refire, u.stream,
                                          u.blast, u.curve, u.worth, u.arms));
    out.weapons.back().aim_slot = u.aim_slot;
  }
  out.rows = q3_rows();
  BotArsenal& a = out.arsenal;
  a.ammo_count = ammo_number(gc::kQ3Bfg) + 1;
  a.item_ammo = q3_item_ammo;
  a.launcher = int32_t{1} << gc::kQ3RocketLauncher;
  a.lob = int32_t{1} << gc::kQ3GrenadeLauncher;
  a.beam = int32_t{1} << gc::kQ3LightningGun;
  a.heavy = int32_t{1} << gc::kQ3PlasmaGun;
  a.launcher_ammo = ammo_number(gc::kQ3RocketLauncher);
  // Short of: a few shots' worth (a stream's second or two).
  const float shorts[] = {0, 50, 5, 5, 5, 50, 5, 30, 5};
  for (int k = 0; k < a.ammo_count; k++) {
    a.ammo_max[k] = k == 0 ? 0 : static_cast<float>(gc::kQ3AmmoMost);
    a.short_of[k] = shorts[k];
  }
  a.read = q3_read;
  // Every armour takes two thirds of a hit (the mirror's `armour_type`): the shard, the yellow and
  // the red by the points each gives.
  a.armour[0] = {0.66f, 5};
  a.armour[1] = {0.66f, 50};
  a.armour[2] = {0.66f, 100};
  a.monster = no_monster;
  a.heard = &shooters_edge::profiles::kQ1Tables;
  a.fire_sounds = built_fire_sounds();
  a.maps = &built_map_book();
  a.talk = &team_words();
  return out;
}

}  // namespace

const BotArsenal& q3_arsenal() {
  // Built once and never moved: its spans point into it.
  static Q3Arsenal all = make_q3();
  static const BotArsenal arsenal = [] {
    all.tables = shooters_edge::profiles::ItemTables{all.rows, {}, {}, {}};
    BotArsenal out = all.arsenal;
    out.weapons = all.weapons;
    out.tables = &all.tables;
    return out;
  }();
  return arsenal;
}

}  // namespace shooters_edge::bots
