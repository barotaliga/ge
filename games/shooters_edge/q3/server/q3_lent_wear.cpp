// Another game's lent things as a wear of Quake III Arena's rules (q3_lent_wear.hpp).
//
// ge:summary A lent wear made for Quake III Arena's rules: places, rows, items, blade and fire
// ge:keywords cr_items rtcw lent-wear q3_lent_wear knife flamethrower lent-armour lent-ammo
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_lent_arms_test.cpp
#include "shooters_edge/q3/server/q3_lent_wear.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/q3/defs/q3_body.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_antilag.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/lent_fire.hpp"

namespace shooters_edge::server {

namespace {

using ge::classic::LentArm;
using ge::classic::LentShot;

// Which of a lender's things each place takes, by the lender's words.
struct ArmPlace {
  int32_t weapon;
  std::string_view lies;  // the class it lies on a map as (empty: it never does)
  std::string_view arm, box;
  std::string_view box_class;
};
struct ItemPlace {
  std::string_view item, thing;
  int32_t tier = -1;
};
struct Places {
  std::string_view items;  // the lender's content profile id
  std::span<const ArmPlace> arms;
  std::span<const ItemPlace> armour, health;
};

// Return to Castle Wolfenstein's: the pistol and the submachine gun fire 9 mm rounds, the automatic
// rifle and the minigun 7.92 mm, each from its own slot's boxes.
constexpr ArmPlace kRtcwArms[] = {
    {gc::kQ3Gauntlet, "", "knife", "", ""},
    {gc::kQ3Machinegun, "weapon_machinegun", "luger", "9mm", "ammo_bullets"},
    {gc::kQ3Shotgun, "weapon_shotgun", "mp40", "9mm", "ammo_shells"},
    {gc::kQ3PlasmaGun, "weapon_plasmagun", "fg42", "7.92mm", "ammo_cells"},
    {gc::kQ3Railgun, "weapon_railgun", "venom", "7.92mm", "ammo_slugs"},
    {gc::kQ3GrenadeLauncher, "weapon_grenadelauncher", "grenade", "grenades", "ammo_grenades"},
    {gc::kQ3RocketLauncher, "weapon_rocketlauncher", "panzerfaust", "rockets", "ammo_rockets"},
    {gc::kQ3LightningGun, "weapon_lightning", profiles::kArcSlotTakes, "cells", "ammo_lightning"},
};
constexpr ItemPlace kRtcwArmour[] = {{"item_armor_shard", "", 0},
                                     {"item_armor_combat", "helmet", 2},
                                     {"item_armor_body", "flak_jacket", 3}};
constexpr ItemPlace kRtcwHealth[] = {{"item_health_small", "health_small"},
                                     {"item_health", "health_medium"},
                                     {"item_health_large", "health_large"}};
constexpr Places kPlaces[] = {{"rtcw", kRtcwArms, kRtcwArmour, kRtcwHealth}};

constexpr int32_t kItemsStand = 15;  // the game's items' places over the floor, units
constexpr int32_t kShard = 5;        // points
constexpr int32_t kFull = 100;       // health

struct Lent {
  Q3Wear wear;
  std::array<profiles::WeaponRow, gc::kQ3WeaponCount> rows;
  std::array<const LentArm*, gc::kQ3WeaponCount> arms{};
  std::vector<gc::Q3WornItem> list;
  gc::Q3WornItems items;
};

std::unique_ptr<Lent> make(const Places& at, const ge::classic::LentThings& things) {
  auto out = std::make_unique<Lent>();
  Q3Wear& w = out->wear;
  w.id = at.items;
  w.hits = &ge::shooter::kQ3Hits;
  w.by_row = true;
  const int32_t lift = things.lift - kItemsStand;
  for (const ArmPlace& p : at.arms) {
    const LentArm* arm = ge::classic::lent_named(things.arms, p.arm);
    const auto n = static_cast<size_t>(p.weapon);
    const ge::classic::LentAmmo* box = ge::classic::lent_named(things.ammo, p.box);
    const int32_t most = box != nullptr ? box->most : 0;
    if (arm != nullptr) {
      const profiles::LentPlaces::Slot slot{arm->name, profiles::Ammo::none, !p.lies.empty()};
      out->rows[n] = profiles::lent_detail::weapon(p.weapon, slot, *arm, 0, things.lift, at.items);
      // Another player's hands hold what lies on the map, or the thing itself.
      if (arm->lies.empty() && !arm->missile.empty()) out->rows[n].pickup = arm->missile;
      out->arms[n] = arm;
      w.arm[n] = &out->rows[n];
      w.clock.refire_ms[n] = whole_ms(arm->refire_s);
      w.clock.cost[n] = arm->cost;
      if (p.weapon == gc::kQ3Gauntlet) w.clock.swings = true;
      if (!p.lies.empty())
        out->list.push_back({.class_name = p.lies, .amount = arm->holds, .most = most});
    }
    if (box != nullptr && !p.box_class.empty())
      out->list.push_back({.class_name = p.box_class,
                           .amount = box->box,
                           .model = box->model,
                           .lift = lift,
                           .most = most});
  }
  gc::Q3WornItems& items = out->items;
  for (const ItemPlace& p : at.armour) {
    const ge::classic::LentArmour* a = ge::classic::lent_named(things.armour, p.thing);
    if (a == nullptr && p.tier > 0) continue;
    out->list.push_back({.class_name = p.item,
                         .amount = a != nullptr ? a->points : kShard,
                         .tier = p.tier,
                         .model = a != nullptr ? a->model : std::string_view("-"),
                         .lift = a != nullptr ? lift : 0});
    if (a == nullptr) continue;
    items.takes[p.tier] = a->takes;
    items.armour_most = std::max(items.armour_most, a->most);
  }
  if (items.takes[1] <= 0) items.takes[1] = items.takes[2] > 0 ? items.takes[2] : items.takes[3];
  for (const ItemPlace& p : at.health)
    if (const auto* h = ge::classic::lent_named(things.health, p.thing))
      out->list.push_back({.class_name = p.item,
                           .amount = h->points,
                           .over = h->limit > kFull,
                           .model = h->model,
                           .lift = lift});
  items.id = at.items;
  items.armour = gc::Q3ArmourRule::lent;
  items.items = out->list;
  items.weapon_lift = lift;
  w.items = &items;
  return out;
}

const Lent* lent_of(std::string_view name) {
  const auto at = std::find_if(std::begin(kPlaces), std::end(kPlaces),
                               [&](const Places& p) { return p.items == name; });
  const ge::classic::LentThings* things = at != std::end(kPlaces) ? lent_things(name) : nullptr;
  if (things == nullptr) return nullptr;
  static std::mutex one;
  static std::map<const ge::classic::LentThings*, std::unique_ptr<Lent>> made;
  const std::scoped_lock lock(one);
  std::unique_ptr<Lent>& own = made[things];
  if (own == nullptr) own = make(*at, *things);
  return own.get();
}

sh::Vec3f eye_of(const Q3Client& c) {
  return gc::q3_vec(c.ps.origin) + sh::Vec3f{0, 0, static_cast<float>(c.ps.view_height)};
}

bool stands(const Q3Ent& e) {
  return e.in_use && e.is_client && e.r.linked && e.take_damage && e.health > 0;
}

float powers(const Q3Game& g, const Q3Client& c) {
  const bool doubled =
      gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerDoubler;
  return (c.ps.powerups[gc::kQ3PowerQuad] != 0 ? g.set.quad_factor : 1) * (doubled ? 2.0f : 1.0f);
}

}  // namespace

const Q3Wear* q3_lent_wear(std::string_view items) {
  const Lent* lent = lent_of(items);
  return lent != nullptr ? &lent->wear : nullptr;
}

const LentArm* q3_lent_arm(const Q3Wear* wear, int weapon) {
  if (wear == nullptr || weapon < 0 || weapon >= gc::kQ3WeaponCount) return nullptr;
  const Lent* lent = lent_of(wear->id);
  return lent != nullptr && &lent->wear == wear ? lent->arms[static_cast<size_t>(weapon)] : nullptr;
}

const Q3Wear* q3_wear(std::string_view id) {
  const Q3Wear* known = q3_table_wear(id);
  return known != nullptr ? known : q3_lent_wear(id);
}

void q3_lent_swing(Q3Game& g, Q3Ent& e, int weapon) {
  const LentArm* arm = q3_lent_arm(g.set.wear, weapon);
  if (arm == nullptr) return;
  Q3Client& c = g.client_of(e);
  if (arm->shot == LentShot::blade)
    c.lent_cut_at = c.ps.command_time + whole_ms(arm->life_s);
  else if (arm->shot == LentShot::flame && e.water_level < 3)
    lent_fire_shot(g.lent_flames, *arm, e.s.number, 0.001 * g.level.time);
}

void q3_lent_turn(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  if (c.lent_cut_at == 0 || c.ps.command_time < c.lent_cut_at) return;
  c.lent_cut_at = 0;
  const Q3Wear* wear = g.set.wear;
  if (wear == nullptr || wear->arm[gc::kQ3Gauntlet] == nullptr || e.health <= 0) return;
  q3_worn_cut_lands(g, e, *wear->arm[gc::kQ3Gauntlet]);
}

void q3_lent_frame(Q3Game& g) {
  const LentArm* arm = q3_lent_arm(g.set.wear, gc::kQ3LightningGun);
  if (arm == nullptr || arm->shot != LentShot::flame) return;
  std::vector<FireBody> bodies;
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (const Q3Ent& e = g.ents[n]; stands(e))
      bodies.push_back({n, e.r.origin + (e.r.mins + e.r.maxs) * 0.5f, e.water_level > 1});
  constexpr int32_t kStops = gc::kQ3Solid;
  const auto line = [&](sh::Vec3f from, sh::Vec3f to) {
    return q3_trace(g.space, g.ents, from, {}, {}, to, gc::kQ3EntityNone, kStops);
  };
  lent_fire_step(
      g.lent_flames, *arm, 0.001 * g.level.time,
      [&](int32_t holder, sh::Vec3f& at, sh::Vec3f& way) {
        const Q3Ent& e = g.ents[holder];
        if (!stands(e) || e.water_level > 2) return false;
        const Q3Client& c = g.client_of(e);
        const sh::ViewAxes aim = gc::q3_view_axes(c.ps.view_angles);
        const sh::Vec3f eye = eye_of(c);
        way = aim.forward;
        at = eye + aim.forward * kLentNozzleAhead + aim.right * kLentNozzleBeside -
             aim.up * kLentNozzleBelow;
        if (line(eye, at).fraction < 1) at = eye;
        return true;
      },
      [&](int32_t, sh::Vec3f from, sh::Vec3f to, float box) {
        const gc::Q3Trace t = line(from, to);
        sh::FlameHit hit = sh::flame_stop(from, to, t.fraction, t.normal, box);
        hit.solid = t.start_solid;
        hit.sky = t.fraction < 1 && (t.surface_flags & gc::kQ3SurfNoImpact) != 0;
        return hit;
      },
      bodies, [&](sh::Vec3f from, const FireBody& b) { return line(from, b.middle).fraction >= 1; },
      [&](int32_t body, int32_t by, int points) {
        const Q3Ent& dealer = g.ents[by];
        if (!dealer.in_use || !dealer.is_client) return;
        const float times = powers(g, g.client_of(dealer));
        q3_damage(g, g.ents[body],
                  {.damage = static_cast<int32_t>(static_cast<float>(points) * times),
                   .means = gc::kQ3MeansLightning,
                   .inflictor = by,
                   .attacker = by});
      },
      [](const FireBody&) {});
}

}  // namespace shooters_edge::server
