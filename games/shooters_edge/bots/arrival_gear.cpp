// Gear on arrival (arrival_gear.hpp): the kept share, and Quake's earlier maps walked on the
// campaign host, the pickups taken by its program's own rule and the monsters paid for.
//
// ge:summary Gear on arrival: earlier maps' pickups taken by the game's rule, monsters paid for
// ge:keywords arrival-gear q1_take_map_gear gear_kept_share kept-share
// ge:skill shooter bots
// ge:test tests/shooters_edge_arrival_gear_test.cpp
#include "shooters_edge/bots/arrival_gear.hpp"

#include <algorithm>
#include <cstdlib>
#include <string_view>

#include "core/num_text.hpp"
#include "progs/file.hpp"
#include "progs/vm.hpp"
#include "shooters_edge/q1/server/qc_server.hpp"

namespace shooters_edge::bots {

namespace sv = server;
namespace sh = ge::shooter;
namespace pg = ge::progs;
using ge::core::num::to_fixed;

double gear_kept_share(std::span<const int> have, std::span<const double> damage, double health) {
  double capacity = 0;
  for (size_t k = 0; k < have.size() && k < damage.size(); k++)
    capacity += static_cast<double>(std::max(have[k], 0)) * damage[k];
  if (health <= 0) return std::max(0.0, 1 - kGearMargin);
  if (capacity <= 0) return 0;
  return std::max(0.0, 1 - health / capacity - kGearMargin);
}

namespace {

bool has(std::string_view s, std::string_view part) {
  return s.find(part) != std::string_view::npos;
}

// A pickup that is gear: a weapon, ammunition, armour; never health, a power, a key or a rune.
bool q1_gear_item(std::string_view cn) {
  if (cn.rfind("weapon_", 0) != 0 && cn.rfind("item_", 0) != 0) return false;
  for (std::string_view no : {"health", "artifact", "key", "sigil", "rune", "powerup", "sphere",
                              "horn", "wetsuit", "empathy"})
    if (has(cn, no)) return false;
  return true;
}

float get_f(const sv::QcServer& q, int e, int f) {
  return pg::as_float(*pg::entity_field(q.q.vm, e, f));
}
void put_f(sv::QcServer& q, int e, int f, float v) {
  *pg::entity_field(q.q.vm, e, f) = pg::as_word(v);
}

}  // namespace

GearLeg q1_take_map_gear(sv::Campaign& c, int slot) {
  GearLeg leg;
  leg.map = c.map.name;
  sv::QcServer* q = sv::qc_of(c.server);
  if (q == nullptr) return leg;
  sh::Server& s = q->sv;
  const int me = slot + 1;
  // Every pickup the map placed for this skill, touched by him.
  for (int e = s.set.maxclients + 1; e < s.num_edicts; e++) {
    if (s.edicts[static_cast<size_t>(e)].free) continue;
    if (static_cast<size_t>(e) >= q->spawned_as.size()) break;
    const std::string& cn = q->spawned_as[static_cast<size_t>(e)];
    if (!q1_gear_item(cn)) continue;
    const sh::Func touch = s.edicts[static_cast<size_t>(e)].touch;
    if (touch == sh::kNoFunc) continue;
    const int old_self = s.g.self, old_other = s.g.other;
    s.g.self = e;
    s.g.other = me;
    s.g.time = static_cast<float>(s.time);
    sh::call_program(s, touch);
    s.g.self = old_self;
    s.g.other = old_other;
    leg.pickups++;
  }
  // The monsters' health.
  for (int e = s.set.maxclients + 1; e < s.num_edicts; e++) {
    const sh::Edict& d = s.edicts[static_cast<size_t>(e)];
    if (d.free || static_cast<size_t>(e) >= q->spawned_as.size()) continue;
    if (q->spawned_as[static_cast<size_t>(e)].rfind("monster_", 0) != 0) continue;
    if (d.health > 0) leg.monster_health += d.health;
  }
  // Paid out of every kind by one share: the true stock where the program keeps one apart from
  // the four the status bar shows (Dissolution of Eternity), else the four.
  const pg::LayoutFields& f = q->q.layout->f;
  const int shown[4] = {f.ammo_shells, f.ammo_nails, f.ammo_rockets, f.ammo_cells};
  const int* stock = q->q.fields.stock;
  const bool stocked = stock[0] >= 0;
  std::vector<int> have;
  std::vector<double> damage;
  for (int k = 0; k < 4; k++) {
    have.push_back(static_cast<int>(get_f(*q, me, stocked ? stock[k] : shown[k])));
    damage.push_back(kQ1Damage[k]);
  }
  for (int k = 4; stocked && k < 7; k++) {
    if (stock[k] < 0) continue;
    have.push_back(static_cast<int>(get_f(*q, me, stock[k])));
    damage.push_back(kQ1PackDamage[k - 4]);
  }
  for (size_t k = 0; k < have.size(); k++)
    leg.capacity += static_cast<double>(std::max(have[k], 0)) * damage[k];
  leg.kept = gear_kept_share(have, damage, leg.monster_health);
  auto scale = [&](int field) {
    if (field < 0) return;
    const float v = get_f(*q, me, field);
    put_f(*q, me, field, static_cast<float>(static_cast<int>(v * leg.kept)));
  };
  for (int k = 0; k < 4; k++) scale(shown[k]);
  for (int k = 0; stocked && k < 7; k++) scale(stock[k]);
  put_f(*q, me, f.health, 100);
  s.edicts[static_cast<size_t>(me)].health = 100;
  // The ammunition in hand read again for the weapon held.
  if (const int fn = pg::find_function(*q->progs, "W_SetCurrentAmmo"); fn > 0) {
    const int old_self = s.g.self;
    s.g.self = me;
    sh::call_program(s, fn);
    s.g.self = old_self;
  }
  leg.after = q1_gear_text(c, slot);
  return leg;
}

std::string q1_gear_text(const sv::Campaign& c, int slot) {
  const sv::QcServer* q = sv::qc_of(c.server);
  if (q == nullptr) return "";
  const int me = slot + 1;
  const pg::LayoutFields& f = q->q.layout->f;
  const int items = static_cast<int>(get_f(*q, me, f.items));
  static constexpr const char* kNames[7] = {"SG", "SSG", "NG", "SNG", "GL", "RL", "LG"};
  std::string out;
  for (int b = 0; b < 7; b++)
    if (items & (1 << b)) out += std::string(out.empty() ? "" : " ") + kNames[b];
  const int* stock = q->q.fields.stock;
  const bool stocked = stock[0] >= 0;
  const int shown[4] = {f.ammo_shells, f.ammo_nails, f.ammo_rockets, f.ammo_cells};
  static constexpr const char* kAmmo[7] = {"s", "n", "r", "c", "lava", "multi", "plasma"};
  out += " |";
  for (int k = 0; k < 7; k++) {
    const int field = stocked ? stock[k] : (k < 4 ? shown[k] : -1);
    if (field < 0) continue;
    out += " " + std::to_string(static_cast<int>(get_f(*q, me, field))) + kAmmo[k];
  }
  const float type = get_f(*q, me, f.armortype), value = get_f(*q, me, f.armorvalue);
  if (value > 0) {
    out += type >= 0.75f ? " | RA " : type >= 0.55f ? " | YA " : " | GA ";
    out += std::to_string(static_cast<int>(value));
  }
  return out;
}

}  // namespace shooters_edge::bots
