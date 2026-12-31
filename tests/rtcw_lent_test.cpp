// What Return to Castle Wolfenstein lends the other classic games
// (games/rtcw/server/rtcw_lent.hpp): its row of the module table hands over every name Quake's
// slots ask for, and each number is the one its own tables and rules hold: the pace, the rounds,
// the harm, the reach, the blasts, the boxes, the armour and the health.
//
// ge:summary Tests the weapons and items this game lends against its own tables (cr_items rtcw)
// ge:keywords test rtcw rtcw_lent lent-things lends_things cr_items classic-remix lent-arm
// ge:skill shooter classic testing
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "check.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_event_sounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

namespace {

const gc::LentArm& arm(std::string_view name) {
  static const gc::LentArm kNone;
  const gc::LentArm* a = gc::lent_named(sv::rtcw_lent().arms, name);
  CHECK_MSG(a != nullptr, std::string(name));
  return a != nullptr ? *a : kNone;
}

const gc::RtcwSpItem& item(std::string_view class_name) {
  return gc::rtcw_sp_items()[static_cast<size_t>(gc::rtcw_sp_find_item(class_name))];
}

void near(std::string_view what, double got, double want) {
  CHECK_MSG(std::abs(got - want) < 1e-3,
            std::string(what) + " is " + std::to_string(got) + ", due " + std::to_string(want));
}

double seconds(int32_t ms) { return ms / 1000.0; }

// The table's model, as the packs hold it.
bool same_model(std::string_view lent, std::string_view table) {
  return lent.ends_with(".mdc") && table.ends_with(".md3") &&
         lent.substr(0, lent.size() - 4) == table.substr(0, table.size() - 4);
}

}  // namespace

TEST(the_modules_row_lends_every_name_quakes_slots_ask_for) {
  const sv::GameModule* m = sv::game_module("rtcw");
  CHECK(m != nullptr && m->lends_things == &sv::rtcw_lent());
  if (m == nullptr) return;
  CHECK(!m->takes_map({}) && !m->make_rules({}));  // the shared server runs none of its maps
  const gc::LentThings& lent = sv::rtcw_lent();
  const pf::LentPlaces& at = *pf::lent_places("q1", "rtcw");
  for (const pf::LentPlaces::Slot& s : at.slots) CHECK(gc::lent_named(lent.arms, s.arm) != nullptr);
  CHECK(gc::lent_named(lent.arms, "flamethrower") != nullptr);
  for (const std::string_view n : at.ammo) CHECK(gc::lent_named(lent.ammo, n) != nullptr);
  for (const std::string_view n : at.armour) CHECK(gc::lent_named(lent.armour, n) != nullptr);
  for (const std::string_view n : at.health) CHECK(gc::lent_named(lent.health, n) != nullptr);
  const pf::RemixArsenal* worn = cl::lent_arsenal("q1", "rtcw");
  CHECK(worn != nullptr && worn->arsenal.weapons.size() == 8 && worn->by_row);
}

TEST(each_arm_tells_its_hits_by_the_campaigns_weapon_number) {
  for (const gc::LentArm& a : sv::rtcw_lent().arms) {
    CHECK_MSG(a.told > 0, std::string(a.name));
    // The number its own window draws a hit by.
    CHECK_MSG(gc::rtcw_sp_weapon(a.told).uses == a.cost || a.cost == 0, std::string(a.name));
  }
  CHECK(gc::lent_named(sv::rtcw_lent().arms, "mp40")->told == gc::kRtcwWeaponMp40);
  CHECK(gc::lent_named(sv::rtcw_lent().arms, "panzerfaust")->told == gc::kRtcwWeaponPanzerfaust);
}

TEST(the_guns_fire_by_the_games_tables) {
  struct Gun {
    const char* name;
    int32_t weapon;
    double shakes;  // of its stray, with the trigger held
  };
  for (const Gun& g :
       {Gun{"luger", gc::kRtcwWeaponLuger, 0.4}, Gun{"mp40", gc::kRtcwWeaponMp40, 1},
        Gun{"fg42", gc::kRtcwWeaponFg42, 1}, Gun{"venom", gc::kRtcwWeaponVenom, 1}}) {
    const gc::LentArm& a = arm(g.name);
    const gc::RtcwSpWeapon& row = gc::rtcw_sp_weapon(g.weapon);
    const gc::RtcwGun& gun = *gc::rtcw_sp_gun(g.weapon);
    CHECK(a.shot == gc::LentShot::rounds && a.count == 1 && a.cost == row.uses);
    near(g.name, a.refire_s, seconds(row.next_shot_ms));
    near(g.name, a.damage, gun.damage);
    near(g.name, a.reach, gc::kRtcwShotReach);
    near(g.name, a.spread, double(gun.stray) / double(gc::kRtcwShotReach) * g.shakes);
    CHECK(a.holds == 4 + (row.clip_most - 4) / 2);
  }
  const gc::LentArm& knife = arm("knife");
  CHECK(knife.ammo.empty() && knife.cost == 0 && knife.life_s == 0);
  near("knife", knife.refire_s, seconds(gc::rtcw_sp_weapon(gc::kRtcwWeaponKnife).next_shot_ms));
  near("knife", knife.damage, gc::rtcw_sp_gun(gc::kRtcwWeaponKnife)->damage + 2);  // 0 to 4 more
  near("knife", knife.reach, gc::kRtcwKnifeReach);
}

TEST(the_grenade_and_the_rocket_burst_by_the_games_tables) {
  const gc::LentArm& g = arm("grenade");
  const gc::RtcwSpWeapon& hand = gc::rtcw_sp_weapon(gc::kRtcwWeaponGrenadeLauncher);
  const gc::RtcwCharge& stick = *gc::rtcw_sp_charge(gc::kRtcwWeaponGrenadeLauncher);
  near("grenade's pace", g.refire_s, seconds(hand.ready_ms + hand.next_shot_ms));
  near("grenade's fuse", g.life_s, seconds(4000 - hand.ready_ms));  // lit as the hand came up
  near("grenade's blast", g.splash, gc::rtcw_sp_load(stick, false).blast);
  // Three quarters of the hardest, 800, a fifth of it up.
  near("grenade's throw", std::hypot(g.speed, g.rise), 600);
  near("grenade's rise", g.rise, g.speed / 5);
  const gc::LentArm& p = arm("panzerfaust");
  const gc::RtcwCharge& rocket = *gc::rtcw_sp_charge(gc::kRtcwWeaponPanzerfaust);
  const gc::RtcwLoad load = gc::rtcw_sp_load(rocket, false);
  near("rocket's pace", p.refire_s,
       seconds(gc::rtcw_sp_weapon(gc::kRtcwWeaponPanzerfaust).next_shot_ms));
  near("rocket's hit", p.damage, load.strike);
  near("rocket's blast", p.splash, load.blast);
  near("rocket's speed", p.speed, load.speed);
  near("rocket's life", p.life_s, seconds(gc::rtcw_sp_fuse(rocket, 0)));
}

// The tesla spends four a second and takes 8 five times a second; its row does both.
TEST(the_tesla_and_the_flamethrower_keep_the_games_rates) {
  const gc::LentArm& t = arm("tesla");
  near("tesla's rounds a second", t.cost / double(t.refire_s), 4);
  near("tesla's harm a second", double(t.damage) / double(t.refire_s), 40);
  near("tesla's reach", t.reach, 800);
  const gc::LentArm& f = arm("flamethrower");
  const ge::shooter::FlameLaw law = gc::rtcw_fire_laws(gc::RtcwRelease::kSingle).gun;
  near("a flame's pace", f.refire_s,
       seconds(gc::rtcw_sp_weapon(gc::kRtcwWeaponFlamethrower).next_shot_ms));
  near("a flame's width", double(f.spread) * double(f.reach), law.widest);
  CHECK(f.life_s <= law.life);
  near("a flame's touch", f.damage, 5);
  near("a fire's half second", f.splash, 5 * 500 / 399.0);
}

TEST(the_items_give_the_games_amounts) {
  const gc::LentThings& lent = sv::rtcw_lent();
  struct Box {
    const char *name, *class_name;
    int32_t most;
  };
  const auto carried = [](int32_t w) { return gc::rtcw_sp_weapon(w).ammo_most; };
  for (const Box& b :
       {Box{"9mm", "ammo_9mm", carried(gc::kRtcwWeaponLuger)},
        Box{"7.92mm", "ammo_792mm_large", carried(gc::kRtcwWeaponMauser)},
        Box{"grenades", "ammo_grenades", carried(gc::kRtcwWeaponGrenadeLauncher)},
        Box{"cells", "ammo_cell", gc::rtcw_sp_weapon(gc::kRtcwWeaponTesla).clip_most}}) {
    const gc::LentAmmo& a = *gc::lent_named(lent.ammo, b.name);
    CHECK_MSG(a.box == item(b.class_name).by_skill[sv::kRtcwLentSkill] && a.most == b.most, b.name);
    CHECK(same_model(a.model, item(b.class_name).models[0]));
  }
  for (const auto& [name, class_name] :
       {std::pair{"helmet", "item_armor_head"}, std::pair{"flak_jacket", "item_armor_body"}}) {
    const gc::LentArmour& a = *gc::lent_named(lent.armour, name);
    CHECK_MSG(a.points == item(class_name).quantity && a.most == 100, name);
    CHECK(same_model(a.model, item(class_name).models[0]));
    // Of a blow of 100, what the game's own armour keeps.
    CHECK(std::lround(a.takes * 100) == gc::rtcw_armour_keeps(100, a.most));
  }
  for (const auto& [name, class_name] :
       {std::pair{"health_small", "item_health_small"}, std::pair{"health_medium", "item_health"},
        std::pair{"health_large", "item_health_large"}}) {
    const gc::LentHealth& h = *gc::lent_named(lent.health, name);
    CHECK_MSG(h.points == item(class_name).by_skill[sv::kRtcwLentSkill] && h.limit == 100, name);
    CHECK(same_model(h.model, item(class_name).models[0]));
  }
}

// The names are the packs': no `sound/` before a sound, and the shot the game's own window plays
// (the tesla's and the fire's last, and are said elsewhere).
TEST(the_weapons_sound_and_look_as_the_game_has_them) {
  struct Named {
    const char* name;
    int32_t weapon;
  };
  for (const Named& n :
       {Named{"knife", gc::kRtcwWeaponKnife}, Named{"luger", gc::kRtcwWeaponLuger},
        Named{"mp40", gc::kRtcwWeaponMp40}, Named{"fg42", gc::kRtcwWeaponFg42},
        Named{"venom", gc::kRtcwWeaponVenom}, Named{"grenade", gc::kRtcwWeaponGrenadeLauncher},
        Named{"panzerfaust", gc::kRtcwWeaponPanzerfaust}}) {
    const gc::LentArm& a = arm(n.name);
    CHECK_MSG("sound/" + std::string(a.fire_sound) == cl::rtcw_weapon_sounds(n.weapon).fire[0],
              n.name);
    const gc::RtcwSpItem& i =
        gc::rtcw_sp_items()[static_cast<size_t>(gc::rtcw_sp_find_weapon_item(n.weapon))];
    CHECK_MSG(same_model(a.held, i.models[1]), n.name);
    CHECK_MSG(a.lies.empty() ? a.shot == gc::LentShot::blade
                             : same_model(a.lies, i.models[0]) || same_model(a.lies, i.models[2]),
              n.name);
  }
  CHECK(sv::rtcw_lent().weapon_sound == "misc/w_pkup.wav");
  CHECK(sv::rtcw_lent().ammo_sound == "misc/am_pkup.wav");
}

TEST(each_thing_is_named_and_pictured_as_its_table_has_it) {
  const gc::LentThings& lent = sv::rtcw_lent();
  for (const gc::LentArm& a : lent.arms) CHECK(!a.title.empty() && a.icon.ends_with("_1.tga"));
  for (const gc::LentAmmo& a : lent.ammo) CHECK(!a.title.empty() && !a.icon.empty());
  const auto is = [](const auto& got, std::string_view class_name, std::string_view icon) {
    CHECK_MSG(got.title == item(class_name).pickup_name && got.icon == icon,
              std::string(got.title) + ", " + std::string(got.icon));
  };
  is(arm("mp40"), "weapon_mp40", "icons/iconw_mp40_1.tga");
  is(*gc::lent_named(lent.health, "health_small"), "item_health_small", "icons/iconh_small.tga");
  // A box shows the rounds its weapon does: its own row names a gun, or a picture that is empty.
  is(*gc::lent_named(lent.ammo, "9mm"), "ammo_9mm", "icons/ammo2.tga");
  is(*gc::lent_named(lent.ammo, "cells"), "ammo_cell", "icons/ammo10.tga");
  // The packs hold no picture of these, whatever the table says: the played game's own stays.
  is(*gc::lent_named(lent.health, "health_large"), "item_health_large", "");
  is(*gc::lent_named(lent.armour, "helmet"), "item_armor_head", "");
  is(*gc::lent_named(lent.armour, "flak_jacket"), "item_armor_body", "");
}
