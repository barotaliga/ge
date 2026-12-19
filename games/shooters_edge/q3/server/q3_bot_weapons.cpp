// Quake III Arena's bot weapons (q3_bot_weapons.hpp): the weapon list's records read and checked,
// each weapon given what it fires, the best weapon weighed.
//
// ge:summary Quake III Arena's bot weapons: weapon and projectile records read, best weapon weighed
// ge:keywords q3 bot-weapons weapon-list projectile best-weapon
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "shooters_edge/q3/server/q3_bot_weapons.hpp"

#include <algorithm>

#include "shooters_edge/q3/server/q3_bot_record.hpp"

namespace shooters_edge::server {
namespace {

using F = Q3BotFieldKind;

constexpr Q3BotField kWeaponFields[] = {
    {"number", F::whole},          {"name", F::text},
    {"level", F::whole},           {"model", F::text},
    {"weaponindex", F::whole},     {"flags", F::whole},
    {"projectile", F::text},       {"numprojectiles", F::whole},
    {"hspread", F::number},        {"vspread", F::number},
    {"speed", F::number},          {"acceleration", F::number},
    {"recoil", F::number, 3},      {"offset", F::number, 3},
    {"angleoffset", F::number, 3}, {"extrazvelocity", F::number},
    {"ammoamount", F::whole},      {"ammoindex", F::whole},
    {"activate", F::number},       {"reload", F::number},
    {"spinup", F::number},         {"spindown", F::number},
};

constexpr Q3BotField kProjectileFields[] = {
    {"name", F::text},         {"model", F::text},        {"flags", F::whole},
    {"gravity", F::number},    {"damage", F::whole},      {"radius", F::number},
    {"visdamage", F::whole},   {"damagetype", F::whole},  {"healthinc", F::whole},
    {"push", F::number},       {"detonation", F::number}, {"bounce", F::number},
    {"bouncefric", F::number}, {"bouncestop", F::number},
};

Q3BotWeapon weapon_of(const Q3BotRecord& r) {
  Q3BotWeapon w;
  w.valid = true;
  w.number = r.whole("number");
  w.name = r.text("name");
  w.model = r.text("model");
  w.projectile = r.text("projectile");
  w.level = r.whole("level");
  w.slot = r.whole("weaponindex");
  w.flags = r.whole("flags");
  w.shots = r.whole("numprojectiles");
  w.ammo_per_shot = r.whole("ammoamount");
  w.ammo_slot = r.whole("ammoindex");
  w.spread_across = r.fraction("hspread");
  w.spread_up = r.fraction("vspread");
  w.speed = r.fraction("speed");
  w.acceleration = r.fraction("acceleration");
  w.extra_up = r.fraction("extrazvelocity");
  w.recoil = r.vec("recoil");
  w.offset = r.vec("offset");
  w.angle_offset = r.vec("angleoffset");
  w.raise = r.fraction("activate");
  w.reload = r.fraction("reload");
  w.spin_up = r.fraction("spinup");
  w.spin_down = r.fraction("spindown");
  return w;
}

Q3BotProjectile projectile_of(const Q3BotRecord& r) {
  Q3BotProjectile p;
  p.name = r.text("name");
  p.model = r.text("model");
  p.flags = r.whole("flags");
  p.damage = r.whole("damage");
  p.sight_damage = r.whole("visdamage");
  p.damage_kind = r.whole("damagetype");
  p.health_gain = r.whole("healthinc");
  p.gravity = r.fraction("gravity");
  p.radius = r.fraction("radius");
  p.push = r.fraction("push");
  p.fuse = r.fraction("detonation");
  p.bounce = r.fraction("bounce");
  p.bounce_loss = r.fraction("bouncefric");
  p.bounce_stop = r.fraction("bouncestop");
  return p;
}

// The records of the file, or a fault.
bool read_records(ge::gen3::ScriptReader& r, int32_t most_weapons, int32_t most_projectiles,
                  std::vector<Q3BotWeapon>& weapons, std::vector<Q3BotProjectile>& fired) {
  ge::gen3::ScriptToken t;
  while (r.next(t)) {
    const bool weapon = t.kind == ge::gen3::ScriptKind::name && t.text == "weaponinfo";
    const bool projectile = t.kind == ge::gen3::ScriptKind::name && t.text == "projectileinfo";
    if (!weapon && !projectile)
      return r.fail("only weaponinfo and projectileinfo belong in a weapon list, found " + t.text);
    if (projectile && static_cast<int32_t>(fired.size()) >= most_projectiles)
      return r.fail("more than " + std::to_string(most_projectiles) + " projectiles");
    Q3BotRecord rec;
    if (!ge::gen3::bot_read_record(r,
                                   weapon ? std::span<const Q3BotField>(kWeaponFields)
                                          : std::span<const Q3BotField>(kProjectileFields),
                                   rec))
      return false;
    if (projectile) {
      fired.push_back(projectile_of(rec));
      continue;
    }
    const Q3BotWeapon w = weapon_of(rec);
    if (w.number < 0 || w.number >= most_weapons)
      return r.fail("weapon number " + std::to_string(w.number) + " is out of range");
    weapons[static_cast<size_t>(w.number)] = w;
  }
  return r.fault().empty();
}

}  // namespace

bool q3_bot_read_weapons(const ge::gen3::ScriptOpen& open, const std::string& file,
                         Q3BotWeaponList& out, std::vector<std::string>& notes,
                         int32_t most_weapons, int32_t most_projectiles) {
  out.weapons.clear();
  ge::gen3::ScriptReader r(open);
  if (!r.start(file)) {
    notes.push_back("can't open the weapon list " + file);
    return false;
  }
  std::vector<Q3BotWeapon> weapons(static_cast<size_t>(std::max(most_weapons, 0)));
  std::vector<Q3BotProjectile> fired;
  if (!read_records(r, most_weapons, most_projectiles, weapons, fired)) {
    notes.push_back(r.fault());
    return false;
  }
  // Each weapon is given what it fires.
  for (Q3BotWeapon& w : weapons) {
    if (!w.valid) continue;
    const std::string what = w.name.empty() ? "weapon " + std::to_string(w.number) : w.name;
    if (w.name.empty() || w.projectile.empty()) {
      std::string why = file;
      why += ": " + what + " has no ";
      why += w.name.empty() ? "name" : "projectile";
      notes.push_back(why);
      return false;
    }
    const auto p = std::find_if(fired.begin(), fired.end(),
                                [&](const Q3BotProjectile& x) { return x.name == w.projectile; });
    if (p == fired.end()) {
      std::string why = file;
      why += ": " + what + " fires " + w.projectile;
      why += ", which no record names";
      notes.push_back(why);
      return false;
    }
    w.fired = *p;
  }
  out.weapons = std::move(weapons);
  return true;
}

const Q3BotWeapon* q3_bot_weapon(const Q3BotWeaponList& list, int32_t n) {
  return n > 0 && static_cast<size_t>(n) < list.weapons.size()
             ? &list.weapons[static_cast<size_t>(n)]
             : nullptr;
}

bool q3_bot_weapon_weights(Q3BotWeaponState& ws, Q3BotWeightBook& book, const Q3BotWeaponList& list,
                           const std::string& file) {
  ws.weights = ge::gen3::bot_read_weights(book, file);
  ws.weight_of.clear();
  if (!ws.weights) return false;
  for (const Q3BotWeapon& w : list.weapons)
    ws.weight_of.push_back(w.valid ? ge::gen3::bot_weight_index(*ws.weights, w.name) : -1);
  return true;
}

int32_t q3_bot_best_weapon(const Q3BotWeaponState& ws, const Q3BotWeaponList& list,
                           std::span<const int32_t> inventory) {
  if (!ws.weights) return 0;
  int32_t best = 0;
  float best_weight = 0;
  for (size_t i = 0; i < list.weapons.size() && i < ws.weight_of.size(); ++i) {
    if (!list.weapons[i].valid || ws.weight_of[i] < 0) continue;
    const float w = ge::gen3::bot_weight(*ws.weights, ws.weight_of[i], inventory);
    if (w > best_weight) {
      best_weight = w;
      best = static_cast<int32_t>(i);
    }
  }
  return best;
}

}  // namespace shooters_edge::server
