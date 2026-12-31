// Quake II's arsenal as its bots read it (q2_arsenal.hpp).
//
// ge:summary Quake II's arsenal as its bots read it: weapons, item rows, ammunitions
// ge:keywords q2-arsenal q2_arsenal q2_item_ammo q2_rows bot-arsenal q2
// ge:skill bots shooter
// ge:test tests/shooters_edge_q2_nav_test.cpp
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <string_view>
#include <vector>

#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"
#include "shooters_edge/profiles/items.hpp"

namespace shooters_edge::bots {

namespace gc = ge::classic;

namespace {

using shooters_edge::profiles::ItemKind;

// The shots a Quake II player steps out of: what blasts by its blast, a bolt by its width.
float q2_shot_room(std::string_view model) {
  if (model == "models/objects/rocket/tris.md2" || model == "models/objects/grenade/tris.md2" ||
      model == "models/objects/grenade2/tris.md2")
    return 110;
  if (model == "sprites/s_bfg1.sp2") return 120;
  return model == "models/objects/laser/tris.md2" ? 40.f : 0.f;
}

// The barrel: 150 at its middle, half a point less a unit, as far as 190.
float q2_burst_room(std::string_view model) {
  return model == "models/objects/barrels/tris.md2" ? 190.f : 0.f;
}

// Quake II's roster: every kind that hunts (not a good guy, not a figure that only answers a
// use) is one any weapon puts down.
int q2_monster(std::string_view model) {
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (!k.good && !k.prop && model == k.model) return 1;
  return 0;
}

// How far a Quake II player keeps from a monster: out of the reach of what claws, leaps or drains,
// and far enough from a gun that its spread and its sweep miss him mostly (a tank's gun at fifty
// units puts every round into him, at three hundred one in three).
float q2_keep_off(std::string_view model) {
  struct Reach {
    std::string_view model;
    float keep;
  };
  static constexpr Reach kReach[] = {
      {"models/monsters/soldier/tris.md2", 260},     {"models/monsters/berserk/tris.md2", 160},
      {"models/monsters/mutant/tris.md2", 250},      {"models/monsters/brain/tris.md2", 200},
      {"models/monsters/parasite/tris.md2", 280},    {"models/monsters/gladiatr/tris.md2", 250},
      {"models/monsters/infantry/tris.md2", 250},    {"models/monsters/gunner/tris.md2", 280},
      {"models/monsters/tank/tris.md2", 380},        {"models/monsters/boss1/tris.md2", 450},
      {"models/monsters/boss2/tris.md2", 450},       {"models/monsters/boss3/jorg/tris.md2", 450},
      {"models/monsters/boss3/rider/tris.md2", 400},
  };
  for (const Reach& r : kReach)
    if (model == r.model) return r.keep;
  return 0;
}

// Quake II's bosses stand on their origin, a hundred units of them over it: rockets sent at the
// origin of the hornet, in the air, went by under it.
float q2_middle(std::string_view model) {
  constexpr float kMans = 4;  // a man's middle over his origin
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (model == k.model) return std::max(0.f, (k.mins.z + k.maxs.z) * 0.5f - kMans);
  return 0;
}

// A tank's gun, swept across him for two seconds, and a super tank's are waited out behind a
// corner: the frames they raise the arm and fire in.
ge::shooterbots::FoeDance q2_dance(std::string_view model) {
  if (model == "models/monsters/tank/tris.md2")
    return {.bolt_reach = 1000, .wind_first = 168, .wind_last = 192, .bolt_s = 2.5};
  if (model == "models/monsters/boss1/tris.md2")  // the super tank's, while it sees him
    return {.bolt_reach = 1200, .wind_first = 0, .wind_last = 19, .bolt_s = 1.5};
  return {};
}

// Its good guys: the prisoners.
bool q2_harmless(std::string_view model) {
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (k.good && model == k.model) return q2_monster(model) == 0;
  return false;
}

// Quake II's ammunitions by their index in its rules, less one: shells 0, bullets 1, grenades 2,
// rockets 3, cells 4, slugs 5.
int q2_ammo(server::SqAmmo a) { return static_cast<int>(a) - 1; }

// The item kinds that are ammunition, in the order of the bots' ammunition numbers: shells, the
// second ammunition (Quake II's bullets), grenades, rockets, cells, slugs, then a pack's two own
// (The Reckoning's mag slugs and traps).
constexpr ItemKind kAmmoItems[] = {ItemKind::shells,     ItemKind::nails,     ItemKind::grenades,
                                   ItemKind::rockets,    ItemKind::cells,     ItemKind::slugs,
                                   ItemKind::ammo_more1, ItemKind::ammo_more2};

int q2_item_ammo(ItemKind kind) {
  const auto* at = std::find(std::begin(kAmmoItems), std::end(kAmmoItems), kind);
  return at != std::end(kAmmoItems) ? static_cast<int>(at - std::begin(kAmmoItems)) : -1;
}

// Ground Zero's: its flechettes, prox mines and disruptor rounds, by their place in its rules (the
// tesla, thrown and never aimed, is left out).
int q2_gz_item_ammo(ItemKind kind) {
  switch (kind) {
    case ItemKind::ammo_more1:  // flechettes
      return 8;
    case ItemKind::ammo_more2:  // prox mines
      return 9;
    case ItemKind::ammo_more3:  // disruptor rounds
      return 11;
    default:
      return q2_item_ammo(kind);
  }
}

// The bots' kind of an ammunition of the rules (`health` for one they have no index for). A pack's
// own are its `ammo_more` kinds in its own order: no two packs are loaded at once.
ItemKind q2_ammo_kind(server::SqAmmo a) {
  const ItemKind kinds[] = {ItemKind::health,     ItemKind::shells,     ItemKind::nails,
                            ItemKind::grenades,   ItemKind::rockets,    ItemKind::cells,
                            ItemKind::slugs,      ItemKind::ammo_more1, ItemKind::ammo_more2,
                            ItemKind::ammo_more1, ItemKind::ammo_more2, ItemKind::health,
                            ItemKind::ammo_more3};
  const auto i = static_cast<size_t>(a);
  return i < std::size(kinds) ? kinds[i] : ItemKind::health;
}

void q2_read(const ge::shooter::PlayerNumbers& n, Stats& st) {
  st.items = n.carried;
  st.weapon = n.held;
  for (int k = 0; k < kMaxAmmo; k++) st.ammo[k] = n.stock[k];
}

// Quake II's items as the bots' rows, off its rules' own item table (games/q2/server/q2_items.hpp):
// armour by its tier (shards left out), health (the mega health apart), the weapons by their bit,
// the ammunitions, the quad and the shield; the rest (keys, the other powers, packs) left out. A
// mission pack's own rows come in with `pack` (its weapons, its ammunitions; its other items as the
// rest).
std::vector<shooters_edge::profiles::ItemRow> q2_rows(gc::Q2Pack pack) {
  std::vector<shooters_edge::profiles::ItemRow> out;
  {
    for (int i = 0; i < server::kSqItemCount; i++) {
      const server::SqItem& it = server::kSqItems[i];
      if (!gc::q2_pack_has(pack, it.pack)) continue;
      shooters_edge::profiles::ItemRow r;
      r.class_name = it.classname;
      r.name = it.pickup;
      r.respawn_s = it.respawn_s > 0 ? static_cast<float>(it.respawn_s) : -1.f;
      r.amount = static_cast<float>(it.amount);
      bool keep = true;
      switch (it.kind) {
        case server::SqKind::armour:
          r.kind = it.amount == int(server::SqArmour::body)     ? ItemKind::armor3
                   : it.amount == int(server::SqArmour::combat) ? ItemKind::armor2
                                                                : ItemKind::armor1;
          r.amount = -1;
          // A shard (two points, no tier) is no armour to go for: read as the jacket, a bot
          // waited out its respawn on q2dm1's rows of shards with only the blaster in hand.
          keep = it.amount > 0;
          break;
        case server::SqKind::health:
          r.kind = it.amount >= 100 ? ItemKind::mega : ItemKind::health;
          keep = it.amount > 0;
          break;
        case server::SqKind::weapon: {
          const int w = server::sq_weapon_of_item(i);
          keep = w >= 0;
          r.kind = ItemKind::weapon;
          r.weapon = w >= 0 ? 1 << w : 0;
          break;
        }
        case server::SqKind::ammo:
          r.kind = q2_ammo_kind(it.ammo);
          keep = it.ammo != server::SqAmmo::none && r.kind != ItemKind::health;
          break;
        case server::SqKind::powerup: {
          // Ground Zero's double damage is sought as the quad is: more damage for a while.
          const std::string_view c = it.classname;
          keep = c == "item_quad" || c == "item_double" || c == "item_invulnerability";
          r.kind = c == "item_invulnerability" ? ItemKind::pent : ItemKind::quad;
          break;
        }
        default:
          keep = false;
          break;
      }
      if (keep) out.push_back(r);
    }
  }
  return out;
}

struct Q2Arsenal {
  std::vector<BotWeapon> weapons;
  std::vector<shooters_edge::profiles::ItemRow> rows;
  shooters_edge::profiles::ItemTables tables;
  BotArsenal arsenal;
};

// How each of Quake II's weapons is aimed and scored: its shot's speed, its curve, how wide the
// trigger takes the target, the range it is fired within, whether it streams, and its worth. By
// the rules' weapon index; the hand grenade and the trap (thrown, not aimed) are left out.
struct Q2Use {
  int weapon;
  float speed, aim_dz, width, range;
  bool stream, blast;
  WeaponCurve curve;
  float worth, arms;
  int aim_slot;  // the aim trait it is held by (BotWeapon::aim_slot)
};
constexpr Q2Use kQ2Uses[] = {
    {0, 1000, 0, 20, 1000, false, false, WeaponCurve::pistol, 0, 1, 0},        // blaster
    {1, 0, 0, 24, 1200, false, false, WeaponCurve::scatter, 30, 1.1f, 0},      // shotgun
    {2, 0, 0, 32, 350, false, false, WeaponCurve::double_, 45, 1.3f, 0},       // super shotgun
    {3, 0, 0, 20, 1500, true, false, WeaponCurve::hitscan, 40, 1.2f, 1},       // machinegun
    {4, 0, 0, 24, 1500, true, false, WeaponCurve::heavy, 70, 1.5f, 1},         // chaingun
    {5, 600, -20, 40, 500, false, true, WeaponCurve::lob, 40, 1.5f, 2},        // grenade launcher
    {6, 650, -20, 96, 1200, false, true, WeaponCurve::rocket, 30, 2, 3},       // rocket launcher
    {7, 1000, 0, 24, 1000, true, false, WeaponCurve::beam, 70, 1.6f, 4},       // hyperblaster
    {8, 0, 0, 12, 4000, false, false, WeaponCurve::rail, 90, 2, 0},            // railgun
    {9, 400, -20, 128, 1500, false, true, WeaponCurve::big_blast, 100, 2, 3},  // BFG
    // The Reckoning's: the ion ripper's bolt (500 a second, it bounces: best in rooms), the
    // phalanx's two balls (725 a second, each a blast).
    {11, 500, 0, 32, 700, false, false, WeaponCurve::spiker, 50, 1.4f, 1},    // ion ripper
    {12, 725, -20, 80, 1200, false, true, WeaponCurve::rocket, 60, 1.8f, 3},  // phalanx
    // Ground Zero's: the chainfist at arm's length, the ETF rifle's stream of flechettes (1150 a
    // second), the prox launcher's mines lobbed, the plasma beam's heat beam (it hits at once),
    // the disruptor's tracker that homes on its target. The tesla is thrown, not aimed.
    {14, 0, 0, 32, 64, true, false, WeaponCurve::blade, 10, 1, 0},            // chainfist
    {15, 1150, 0, 20, 1000, true, false, WeaponCurve::spiker, 45, 1.2f, 1},   // ETF rifle
    {16, 600, -20, 64, 500, false, true, WeaponCurve::lob, 35, 1.5f, 2},      // prox launcher
    {17, 0, 0, 24, 1000, true, false, WeaponCurve::beam, 65, 1.6f, 4},        // plasma beam
    {18, 1000, 0, 48, 1500, false, false, WeaponCurve::spiker, 60, 1.6f, 1},  // disruptor
};

// Weapon `u` as ours plays it (classic/own_arsenal.hpp): what flies at our speed and what hits at
// once, at our clock and cost.
void as_ours(Q2Use& u, float& refire, float& per_shot) {
  const gc::OwnArm* a = server::sq_own_arm(u.weapon);
  if (a == nullptr) return;
  u.speed = a->speed;
  refire = a->refire_s;
  per_shot = static_cast<float>(a->cost);
}

Q2Arsenal make_q2(gc::Q2Pack pack, bool ours = false) {
  Q2Arsenal out;
  for (Q2Use u : kQ2Uses) {
    const server::SqWeaponRow& r = server::kSqWeapons[u.weapon];
    if (!gc::q2_pack_has(pack, r.pack)) continue;
    // From one shot to the next: the frames from its first firing frame to its last, a tenth of a
    // second each (a stream fires every frame).
    float refire = u.stream ? 0.1f : 0.1f * static_cast<float>(r.last_fire - r.last_activate);
    auto per_shot = static_cast<float>(r.per_shot);
    const int bit = 1 << u.weapon;
    if (ours) as_ours(u, refire, per_shot);
    out.weapons.push_back(make_weapon_row(
        bit, u.weapon + 1, r.name, r.ammo == server::SqAmmo::none ? -1 : q2_ammo(r.ammo), per_shot,
        u.speed, u.aim_dz, u.width, u.range, refire, u.stream, u.blast, u.curve, u.worth, u.arms));
    out.weapons.back().aim_slot = u.aim_slot;
    // Its raising frames, the one that finds it up and the one that fires.
    out.weapons.back().raise_s = 0.1f * static_cast<float>(r.last_activate + 2);
    if (static_cast<gc::Q2ArmId>(u.weapon) == gc::Q2ArmId::machinegun) {
      out.weapons.back().climb = gc::kQ2MachineClimb;
      out.weapons.back().climb_most = gc::kQ2MachineClimbMost;
    }
  }
  out.rows = q2_rows(pack);  // its tables are pointed at them where it rests (q2_arsenal)
  BotArsenal& a = out.arsenal;
  a.ammo_count = 6;
  a.item_ammo = q2_item_ammo;
  a.launcher = 1 << 6;
  a.lob = 1 << 5;
  a.beam = 1 << 7;
  a.heavy = 1 << 4;
  a.launcher_ammo = 3;
  const float most[6] = {100, 200, 50, 50, 200, 50};
  for (int k = 0; k < 6; k++) a.ammo_max[k] = most[k];
  if (ours)
    for (const server::SqOwnRounds& r : server::kSqOwnRounds)
      a.ammo_max[static_cast<int>(r.theirs) - 1] = static_cast<float>(gc::own_ammo(r.ours)->most);
  const float shorts[6] = {20, 100, 10, 20, 100, 10};
  for (int k = 0; k < 6; k++) a.short_of[k] = shorts[k];
  if (gc::q2_pack_has(pack, gc::Q2Pack::reckoning)) {  // mag slugs and traps
    a.ammo_count = 8;
    a.ammo_max[6] = 50;
    a.ammo_max[7] = 5;
    a.short_of[6] = 10;
    a.short_of[7] = 1;
  }
  if (gc::q2_pack_has(pack, gc::Q2Pack::ground_zero)) {  // flechettes, prox, tesla, rounds
    a.ammo_count = 12;
    a.item_ammo = q2_gz_item_ammo;
    const float gz_most[4] = {200, 50, 50, 100};
    const float gz_short[4] = {50, 5, 0, 5};
    for (int k = 0; k < 4; k++) {
      a.ammo_max[8 + k] = gz_most[k];
      a.short_of[8 + k] = gz_short[k];
    }
  }
  a.read = q2_read;
  // The jacket, the combat and the body armour: the points each item gives (it is worn to twice
  // that).
  a.armour[0] = {0.3f, 25};
  a.armour[1] = {0.6f, 50};
  a.armour[2] = {0.8f, 100};
  a.monster = q2_monster;
  a.harmless = q2_harmless;
  a.keep_off = q2_keep_off;
  a.dance = q2_dance;
  a.middle = q2_middle;
  a.shot_room = q2_shot_room;
  a.burst_room = q2_burst_room;
  a.heard = &shooters_edge::profiles::kQ1Tables;  // as before the seam; its own words next
  a.fire_sounds = built_fire_sounds();
  a.maps = &built_map_book();  // other games' maps' rows, by name: none on Quake II's own
  a.talk = &team_words();
  return out;
}

}  // namespace

const BotArsenal& q2_arsenal(gc::Q2Pack pack) {
  // One a pack, built once and never moved: its spans point into it.
  static std::array<Q2Arsenal, gc::kQ2Packs> all = {
      make_q2(gc::Q2Pack::base), make_q2(gc::Q2Pack::reckoning), make_q2(gc::Q2Pack::ground_zero),
      make_q2(gc::Q2Pack::ctf)};
  static const std::array<BotArsenal, gc::kQ2Packs> arsenals = [] {
    std::array<BotArsenal, gc::kQ2Packs> out;
    for (size_t k = 0; k < out.size(); k++) {
      all[k].tables = shooters_edge::profiles::ItemTables{all[k].rows, {}, {}, {}};
      out[k] = all[k].arsenal;
      out[k].weapons = all[k].weapons;
      out[k].tables = &all[k].tables;
    }
    return out;
  }();
  const auto k = static_cast<size_t>(pack);
  return arsenals[k < arsenals.size() ? k : 0];
}

const BotArsenal& q2_own_arsenal() {
  static Q2Arsenal own = make_q2(gc::Q2Pack::base, true);
  static const BotArsenal arsenal = [] {
    own.tables = shooters_edge::profiles::ItemTables{own.rows, {}, {}, {}};
    BotArsenal a = own.arsenal;
    a.weapons = own.weapons;
    a.tables = &own.tables;
    return a;
  }();
  return arsenal;
}

}  // namespace shooters_edge::bots
