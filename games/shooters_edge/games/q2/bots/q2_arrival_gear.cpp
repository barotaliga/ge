// Quake II's gear on arrival (q2_arrival_gear.hpp): the earlier maps on a scratch server, the
// pickups taken by Quake II's own rule and the monsters paid for; the campaign's map order.
//
// ge:summary Quake II's gear on arrival: earlier maps on a scratch server, the campaign's order
// ge:keywords arrival-gear q2_arrival_body q2_campaign_order q2
// ge:skill shooter bots
// ge:test tests/shooters_edge_arrival_gear_test.cpp
#include "shooters_edge/games/q2/bots/q2_arrival_gear.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <set>
#include <span>
#include <string_view>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::bots {

namespace sv = server;

bool q2_arrival_body(sv::MapLoader load, void* ctx, gc::Q2Pack pack, int skill,
                     const std::vector<std::string>& before, sv::SqBody& out,
                     std::vector<GearLeg>& legs, std::string& error) {
  out = sv::sq_new_body(pack);
  if (before.empty()) return true;
  sv::Q2ServerOptions so;
  so.pack = pack;
  sv::RulesRunner rules = sv::q2_runner(sv::make_q2_server(so));
  rules.console("deathmatch 0");
  rules.console("coop 0");
  rules.console("skill " + std::to_string(skill));
  for (const std::string& name : before) {
    sv::MapSpec map;
    if (!load(ctx, name, map, error)) return false;
    if (!rules.start(map, error)) return false;
    const sv::Q2Server& s = *sv::q2_of(rules);
    GearLeg leg;
    leg.map = name;
    for (const sv::Q2Entity& e : s.entities) {
      if (e.item < 0 || e.gone) continue;
      const sv::SqItem& it = sv::kSqItems[e.item];
      if (it.kind == sv::SqKind::health || it.kind == sv::SqKind::powerup) continue;
      int count = 0;
      if (it.kind == sv::SqKind::ammo && e.block >= 0 && s.map != nullptr &&
          static_cast<size_t>(e.block) < s.map->entities.size())
        count =
            std::atoi(s.map->entities[static_cast<size_t>(e.block)].get_any_case("count").c_str());
      if (sv::sq_pick_up(e.item, out, false, skill, 0, count)) leg.pickups++;
    }
    // The keys this map's locks take (a lock takes its key in single player); the rest carry
    // on to the maps that need them (Ground Zero's last level opens for the bomb brought to it).
    for (const sv::Q2Entity& e : s.entities)
      if (e.classname == "trigger_key" && !e.gone && e.needs >= 0 && out.counts[e.needs] > 0)
        out.counts[e.needs]--;
    for (const sv::Q2Monster& m : s.monsters) {
      if (m.spare || m.entity < 0) continue;
      const sv::Q2Entity& e = s.entities[static_cast<size_t>(m.entity)];
      if (!e.gone && e.health > 0) leg.monster_health += e.health;
    }
    const std::span<const int> have(out.ammo, sv::kSqAmmoKinds);
    for (int k = 0; k < sv::kSqAmmoKinds; k++)
      leg.capacity += static_cast<double>(std::max(out.ammo[k], 0)) * kQ2Damage[k];
    leg.kept = gear_kept_share(have, kQ2Damage, leg.monster_health);
    for (int k = 0; k < sv::kSqAmmoKinds; k++)
      if (kQ2Damage[k] > 0) out.ammo[k] = static_cast<int>(out.ammo[k] * leg.kept);
    out.health = out.max_health;
    leg.after = q2_gear_text(out, pack);
    legs.push_back(std::move(leg));
  }
  return true;
}

std::string q2_gear_text(const sv::SqBody& body, gc::Q2Pack pack) {
  std::string out;
  for (int i = 0; i < sv::kSqItemCount; i++) {
    const sv::SqItem& it = sv::kSqItems[i];
    if (it.kind != sv::SqKind::weapon || body.counts[i] <= 0) continue;
    if (it.pack != gc::Q2Pack::base && it.pack != pack) continue;
    out += std::string(out.empty() ? "" : ", ") + it.pickup;
  }
  if (out.empty()) out = "Blaster";
  std::string keys;
  for (int i = 0; i < sv::kSqItemCount; i++)
    if (sv::kSqItems[i].kind == sv::SqKind::key && body.counts[i] > 0)
      keys += std::string(keys.empty() ? "" : ", ") + sv::kSqItems[i].pickup +
              (body.counts[i] > 1 ? " x" + std::to_string(body.counts[i]) : "");
  if (!keys.empty()) out += " | keys: " + keys;
  static constexpr const char* kAmmo[sv::kSqAmmoKinds] = {
      "",         "shells", "bullets",    "grenades", "rockets", "cells", "slugs",
      "magslugs", "traps",  "flechettes", "prox",     "tesla",   "rounds"};
  out += " |";
  for (int k = 1; k < sv::kSqAmmoKinds; k++)
    if (body.ammo[k] > 0) out += " " + std::to_string(body.ammo[k]) + " " + kAmmo[k];
  if (body.armour != sv::SqArmour::none) {
    static constexpr const char* kArmour[4] = {"", "jacket", "combat", "body"};
    out += " | " + std::string(kArmour[static_cast<int>(body.armour)]) + " " +
           std::to_string(body.armour_count);
  }
  return out;
}

namespace {

// A level change's map string ("eou1_.cin+*bunk1$start"): the map it enters ("" none: a picture
// or a film alone), whether it begins a new unit and the start it names there.
std::string change_target(const std::string& text, bool& new_unit, std::string* place = nullptr) {
  std::string part = text;
  if (const size_t plus = part.rfind('+'); plus != std::string::npos) part = part.substr(plus + 1);
  if (const size_t d = part.find('$'); d != std::string::npos) {
    if (place != nullptr) *place = part.substr(d + 1);
    part = part.substr(0, d);
  }
  new_unit = !part.empty() && part[0] == '*';
  if (new_unit) part = part.substr(1);
  const size_t dot = part.rfind('.');
  if (dot != std::string::npos) {
    const std::string ext = part.substr(dot);
    if (ext == ".cin" || ext == ".pcx") return "";
  }
  return part;
}

// A map's entities; false when it does not load or read.
bool map_entities(sv::MapLoader load, void* ctx, const std::string& name,
                  std::vector<ge::bsp::Entity>& ents) {
  sv::MapSpec map;
  std::string error;
  if (!load(ctx, name, map, error)) return false;
  if (map.brushes != nullptr) {
    ents = map.brushes->entities;
    return true;
  }
  return ge::bsp::parse_entities(map.entities, &ents, &error);
}

}  // namespace

std::vector<std::string> q2_campaign_order(sv::MapLoader load, void* ctx,
                                           const std::string& first) {
  std::vector<std::string> order;
  std::set<std::string> seen{first};
  std::deque<std::string> unit{first}, next_units;
  while (!unit.empty() || !next_units.empty()) {
    if (unit.empty()) {
      unit.push_back(next_units.front());
      next_units.pop_front();
      continue;
    }
    const std::string name = unit.front();
    unit.pop_front();
    std::vector<ge::bsp::Entity> ents;
    if (!map_entities(load, ctx, name, ents)) continue;
    order.push_back(name);
    for (const ge::bsp::Entity& e : ents) {
      if (e.get("classname") != "target_changelevel") continue;
      bool new_unit = false;
      const std::string to = change_target(e.get("map"), new_unit);
      if (to.empty() || !seen.insert(to).second) continue;
      (new_unit ? next_units : unit).push_back(to);
    }
  }
  return order;
}

std::vector<Q2ComingIn> q2_coming_in(sv::MapLoader load, void* ctx, const std::string& from,
                                     const std::string& to) {
  std::vector<Q2ComingIn> out;
  std::vector<ge::bsp::Entity> ents;
  if (!map_entities(load, ctx, from, ents)) return out;
  for (const ge::bsp::Entity& e : ents) {
    if (e.get("classname") != "target_changelevel") continue;
    Q2ComingIn in;
    bool new_unit = false;
    if (change_target(e.get("map"), new_unit, &in.place) != to) continue;
    std::sscanf(std::string(e.get("origin")).c_str(), "%f %f %f", &in.at.x, &in.at.y, &in.at.z);
    out.push_back(std::move(in));
  }
  return out;
}

}  // namespace shooters_edge::bots
