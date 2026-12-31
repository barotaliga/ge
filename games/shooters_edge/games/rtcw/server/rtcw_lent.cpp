// What Return to Castle Wolfenstein lends the other classic games (rtcw_lent.hpp).
//
// ge:summary The rows this game lends the others under classic remix, filled from its tables
// ge:keywords rtcw rtcw_lent lent-things lends_things cr_items classic-remix lent-arm
// ge:skill classic shooter
// ge:test tests/rtcw_lent_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_lent.hpp"
#include "core/math.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <deque>
#include <iterator>
#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_fires.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

using ge::classic::LentAmmo;
using ge::classic::LentArm;
using ge::classic::LentArmour;
using ge::classic::LentHealth;
using ge::classic::LentShot;
using ge::classic::LentThings;

constexpr float kSecondMs = 1000;

// The rows, and the names they had to be given another spelling of.
struct Lent {
  std::deque<std::string> names;  // a deque: a name stays where it was put
  std::array<LentArm, 9> arms;
  std::array<LentAmmo, 4> ammo;
  std::array<LentArmour, 2> armour;
  std::array<LentHealth, 3> health;
  LentThings things;
};

const gc::RtcwSpItem& item(int32_t row) { return gc::rtcw_sp_items()[static_cast<size_t>(row)]; }
const gc::RtcwSpItem& item(std::string_view class_name) {
  return item(gc::rtcw_sp_find_item(class_name));
}

// The packs hold the item table's models compressed, under another ending.
std::string_view packed(Lent& lent, std::string_view model) {
  constexpr std::string_view kTable = ".md3", kPacked = ".mdc";
  if (!model.ends_with(kTable)) return model;
  model.remove_suffix(kTable.size());
  return lent.names.emplace_back(std::string(model).append(kPacked));
}

std::string_view below_sound(std::string_view file) {
  constexpr std::string_view kFolder = "sound/";
  if (file.starts_with(kFolder)) file.remove_prefix(kFolder.size());
  return file;
}

// The picture's file: the table leaves its ending out. Its packs hold none for the armour and
// the large health, whose rows name one all the same: empty there, so the played game's
// own stays.
std::string_view picture(Lent& lent, std::string_view icon) {
  constexpr std::string_view kNone[] = {"icons/iconr_body", "icons/iconr_bodyh", "icons/iconr_head",
                                        "icons/iconh_large"};
  if (icon.empty() || std::ranges::find(kNone, icon) != std::end(kNone)) return {};
  return lent.names.emplace_back(std::string(icon).append(".tga"));
}

// What a weapon looks and sounds like. `stands`: the packs hold the model made for lying on a map;
// else the one in a soldier's hands lies there.
struct Looks {
  int32_t weapon;
  bool stands;
  std::string_view fire;
  std::string_view lands = {}, blast = {}, missile = {};
};

LentArm arm(Lent& lent, std::string_view name, LentShot shot, const Looks& looks) {
  const gc::RtcwSpWeapon& row = gc::rtcw_sp_weapon(looks.weapon);
  const gc::RtcwSpItem& found = item(gc::rtcw_sp_find_weapon_item(looks.weapon));
  constexpr double kMiddle = 0.5;
  LentArm a;
  a.name = name;
  a.title = found.pickup_name;
  a.icon = picture(lent, found.icon);
  a.shot = shot;
  a.told = looks.weapon;  // its hits are drawn by this number (`rtcw_round_name`)
  a.refire_s = static_cast<float>(gc::rtcw_gap_after_shot_sp(looks.weapon)) / kSecondMs;
  a.held = packed(lent, found.models[1]);
  a.fire_sound = looks.fire;
  a.land_sound = looks.lands;
  a.blast_sound = looks.blast;
  a.missile = looks.missile;
  if (shot == LentShot::blade) return a;
  a.cost = row.uses;
  a.holds = gc::rtcw_sp_found_rounds(looks.weapon, kMiddle);
  a.lies = packed(lent, found.models[looks.stands ? 2 : 0]);
  return a;
}

LentArm blade(Lent& lent, std::string_view name, const Looks& looks) {
  LentArm a = arm(lent, name, LentShot::blade, looks);
  a.damage = static_cast<float>(gc::rtcw_sp_gun(looks.weapon)->damage) +
             static_cast<float>(gc::kRtcwBladeLuck - 1) / 2;
  a.reach = gc::kRtcwKnifeReach;
  return a;
}

LentArm gun(Lent& lent, std::string_view name, std::string_view rounds, const Looks& looks) {
  LentArm a = arm(lent, name, LentShot::rounds, looks);
  const gc::RtcwGun& row = *gc::rtcw_sp_gun(looks.weapon);
  a.ammo = rounds;
  a.damage = static_cast<float>(gc::rtcw_sp_round_damage(row, false));
  a.reach = gc::kRtcwShotReach;
  a.spread = row.stray / gc::kRtcwShotReach *
             gc::rtcw_sp_shake(looks.weapon, gc::rtcw_held_aim_spread_sp(looks.weapon));
  return a;
}

LentArm grenade(Lent& lent, std::string_view name, const Looks& looks) {
  constexpr float kHalfWayUp = -25;
  LentArm a = arm(lent, name, LentShot::grenade, looks);
  const gc::RtcwCharge& charge = *gc::rtcw_sp_charge(looks.weapon);
  const int32_t ready = gc::rtcw_sp_weapon(looks.weapon).ready_ms;
  a.ammo = "grenades";
  a.refire_s += static_cast<float>(ready) / kSecondMs;
  // Thrown a fifth of the way up over the aim, at the hand's one speed (rtcw_grenade_throw).
  const float along = rtcw_throw_speed(looks.weapon, kHalfWayUp) /
                      static_cast<float>(ge::core::hypot(1, kThrowLift));
  a.speed = along;
  a.rise = along * kThrowLift;
  a.life_s =
      static_cast<float>(gc::rtcw_sp_fuse(charge, gc::kRtcwGrenadeLitMs - ready)) / kSecondMs;
  a.splash = static_cast<float>(gc::rtcw_sp_load(charge, false).blast);
  return a;
}

LentArm rocket(Lent& lent, std::string_view name, const Looks& looks) {
  LentArm a = arm(lent, name, LentShot::rocket, looks);
  const gc::RtcwCharge& charge = *gc::rtcw_sp_charge(looks.weapon);
  const gc::RtcwLoad load = gc::rtcw_sp_load(charge, false);
  a.ammo = "grenades";
  a.damage = static_cast<float>(load.strike);
  a.splash = static_cast<float>(load.blast);
  a.speed = load.speed;
  a.life_s = static_cast<float>(gc::rtcw_sp_fuse(charge, 0)) / kSecondMs;
  return a;
}

LentArm tesla(Lent& lent, const Looks& looks) {
  LentArm a = arm(lent, "tesla", LentShot::arc, looks);
  a.ammo = "cells";
  a.damage = static_cast<float>(kRtcwTeslaTakes) * a.refire_s * kSecondMs /
             static_cast<float>(kRtcwTeslaEveryMs);
  a.reach = kRtcwTeslaReach;
  return a;
}

LentArm flamethrower(Lent& lent, const Looks& looks) {
  constexpr float kBurnsEveryMs = 500;  // the row's own word for a burning body
  LentArm a = arm(lent, "flamethrower", LentShot::flame, looks);
  const ge::shooter::FlameLaw law = gc::rtcw_fire_laws(gc::RtcwRelease::kSingle).gun;
  a.ammo = "cells";
  a.life_s = law.launch / law.drag;
  a.reach = law.launch * a.life_s / 2;
  a.spread = law.widest / a.reach;
  a.damage = static_cast<float>(kRtcwGoutTakes);
  a.splash =
      static_cast<float>(kRtcwAlightTakes) * kBurnsEveryMs / static_cast<float>(kRtcwAlightEveryMs);
  return a;
}

// A charge kept in the weapon alone has its most there; other rounds are carried beside it.
int32_t most_of(int32_t weapon) {
  const bool charge = weapon == gc::kRtcwWeaponTesla;
  const gc::RtcwSpWeapon& row = gc::rtcw_sp_weapon(weapon);
  return charge ? row.clip_most : row.ammo_most;
}

// Its picture is the one its weapon shows its rounds by: the box's own row names a weapon's, or one
// the packs hold empty.
LentAmmo box(Lent& lent, std::string_view name, std::string_view class_name) {
  const gc::RtcwSpItem& i = item(class_name);
  const gc::RtcwSpItem& fed = item(gc::rtcw_sp_find_weapon_item(i.tag));
  return {name,          packed(lent, i.models[0]),   i.by_skill[kRtcwLentSkill], most_of(i.tag),
          i.pickup_name, picture(lent, fed.ammo_icon)};
}

LentArmour plate(Lent& lent, std::string_view name, std::string_view class_name) {
  const gc::RtcwSpItem& i = item(class_name);
  return {name,          packed(lent, i.models[0]), below_sound(i.pickup_sound),
          i.quantity,    gc::kRtcwFullArmour,       static_cast<float>(gc::kRtcwArmourShare),
          i.pickup_name, picture(lent, i.icon)};
}

LentHealth health(Lent& lent, std::string_view name, std::string_view class_name) {
  const gc::RtcwSpItem& i = item(class_name);
  return {name,
          packed(lent, i.models[0]),
          below_sound(i.pickup_sound),
          i.by_skill[kRtcwLentSkill],
          gc::kRtcwFullHealth,
          i.pickup_name,
          picture(lent, i.icon)};
}

void fill(Lent& l) {
  constexpr std::string_view kBlast = "weapons/rocket/rocklx1a.wav";
  l.arms = {
      blade(l, "knife",
            {gc::kRtcwWeaponKnife, false, "weapons/knife/knife_slash1.wav",
             "weapons/knife/knife_hitwall1.wav"}),
      gun(l, "luger", "9mm", {gc::kRtcwWeaponLuger, false, "weapons/luger/lugerf1.wav"}),
      gun(l, "mp40", "9mm", {gc::kRtcwWeaponMp40, true, "weapons/mp40/mp40f1.wav"}),
      gun(l, "fg42", "7.92mm", {gc::kRtcwWeaponFg42, false, "weapons/fg42/fg42f1.wav"}),
      gun(l, "venom", "7.92mm", {gc::kRtcwWeaponVenom, true, "weapons/venom/venomf1.wav"}),
      grenade(l, "grenade",
              {gc::kRtcwWeaponGrenadeLauncher, false, "weapons/grenade/grenlf1a.wav",
               "weapons/grenade/hgrenb1a.wav", kBlast, "models/ammo/grenade1.mdc"}),
      rocket(l, "panzerfaust",
             {gc::kRtcwWeaponPanzerfaust,
              false,
              "weapons/rocket/rocklf1a.wav",
              {},
              kBlast,
              "models/ammo/rocket/rocket.mdc"}),
      tesla(l, {gc::kRtcwWeaponTesla, true, "weapons/tesla/zap2.wav"}),
      flamethrower(l, {gc::kRtcwWeaponFlamethrower, true, "weapons/flamethrower/fl_fire.wav"}),
  };
  l.ammo = {box(l, "9mm", "ammo_9mm"), box(l, "7.92mm", "ammo_792mm_large"),
            box(l, "grenades", "ammo_grenades"), box(l, "cells", "ammo_cell")};
  l.armour = {plate(l, "helmet", "item_armor_head"), plate(l, "flak_jacket", "item_armor_body")};
  l.health = {health(l, "health_small", "item_health_small"),
              health(l, "health_medium", "item_health"),
              health(l, "health_large", "item_health_large")};
  l.things = {.arms = l.arms,
              .ammo = l.ammo,
              .armour = l.armour,
              .health = l.health,
              .weapon_sound = below_sound(item("weapon_mp40").pickup_sound),
              .ammo_sound = below_sound(item("ammo_9mm").pickup_sound)};
}

}  // namespace

const LentThings& rtcw_lent() {
  static const Lent& lent = []() -> const Lent& {
    static Lent made;
    fill(made);
    return made;
  }();
  return lent.things;
}

}  // namespace shooters_edge::server
