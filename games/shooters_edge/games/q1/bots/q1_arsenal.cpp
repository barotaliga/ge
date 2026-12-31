// Quake's arsenals as its bots read them (q1_arsenal.hpp): Quake's, Scourge of Armagon's
// and Dissolution of Eternity's (Quake II's: games/q2/bots/q2_arsenal.cpp).
//
// ge:summary Quake's and its mission packs' arsenals as the bots read them
// ge:keywords bot-arsenal first-arsenal stats-reader arsenals hipnotic-arsenal q1-arsenal
// ge:keywords arsenal-for-mod laser-cannon mjolnir proximity-gun mission-pack rogue-arsenal
// ge:keywords lava-nailgun multi-rockets plasma-gun
// ge:skill bots shooter
// ge:test tests/shooters_edge_packs_test.cpp
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/games/q1/bots/q1_maps.hpp"

#include <array>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/items.hpp"

namespace shooters_edge::bots {

namespace {

using shooters_edge::profiles::ItemKind;

constexpr int32_t kWScatter = 1, kWDouble = 2, kWSpiker = 4, kWHeavy = 8, kWGrenades = 16;
constexpr int32_t kWRockets = 32, kWArc = 64, kWBlade = 4096;

// Shells 0, nails 1, rockets 2, cells 3.
const BotWeapon kFirstWeapons[8] = {
    make_weapon_row(kWBlade, 1, "blade", -1, 0, 0, 0, 24, 72, 0.5f, false, false,
                    WeaponCurve::blade, 30),
    make_weapon_row(kWScatter, 2, "scattergun", 0, 1, 0, 0, 24, 1200, 0.5f, false, false,
                    WeaponCurve::scatter, 30),
    make_weapon_row(kWDouble, 3, "double", 0, 2, 0, 0, 32, 350, 0.7f, false, false,
                    WeaponCurve::double_, 45, 1.3f),
    make_weapon_row(kWSpiker, 4, "spiker", 1, 1, 1000, 0, 16, 1500, 0.1f, true, false,
                    WeaponCurve::spiker, 30, 1.2f),
    make_weapon_row(kWHeavy, 5, "heavy spiker", 1, 2, 1000, 0, 20, 1500, 0.1f, true, false,
                    WeaponCurve::heavy, 60, 1.5f),
    make_weapon_row(kWGrenades, 6, "grenades", 2, 1, 600, -20, 40, 500, 0.6f, false, true,
                    WeaponCurve::lob, 40, 1.5f),
    // Fired as people fire it, loosely: near him is enough, the blast reaches the rest.
    make_weapon_row(kWRockets, 7, "rockets", 2, 1, 1000, -20, 96, 1200, 0.8f, false, true,
                    WeaponCurve::rocket, 30, 2),
    make_weapon_row(kWArc, 8, "arc", 3, 1, 0, 0, 20, 600, 0.1f, true, false, WeaponCurve::beam, 90,
                    2),
};

int first_item_ammo(ItemKind kind) {
  switch (kind) {
    case ItemKind::shells:
      return 0;
    case ItemKind::nails:
      return 1;
    case ItemKind::rockets:
      return 2;
    case ItemKind::cells:
      return 3;
    default:
      return -1;
  }
}

void first_read(const ge::shooter::PlayerNumbers& n, Stats& st) {
  st.items = static_cast<int32_t>(n.items);
  st.weapon = static_cast<int32_t>(n.weapon);
  for (int k = 0; k < 4; k++) st.ammo[k] = n.ammo[k];
}

int first_monster(std::string_view model) {
  namespace pf = shooters_edge::profiles;
  for (std::string_view name : pf::kQ1NoWeapon)
    if (model == name) return 3;
  for (std::string_view name : pf::kQ1BlastOnly)
    if (model == name) return 2;
  for (std::string_view name : pf::kQ1Monsters)
    if (model == name) return 1;
  return 0;
}

// How far a Quake player keeps from a monster in a fight, by the reach of its bite or leap: the
// dog's and the fiend's leaps, the knights' swords, the ogre's chainsaw, the shambler's claws, the
// spawn's bounce; none for the ones that shoot (a soldier, an enforcer, a scrag, a vore).
float first_keep_off(std::string_view model) {
  struct Reach {
    std::string_view model;
    float keep;
  };
  static constexpr Reach kReach[] = {
      {"progs/dog.mdl", 192},     {"progs/demon.mdl", 320},  {"progs/knight.mdl", 160},
      {"progs/hknight.mdl", 192}, {"progs/ogre.mdl", 160},   {"progs/shambler.mdl", 192},
      {"progs/tarbaby.mdl", 224}, {"progs/zombie.mdl", 128},
  };
  for (const Reach& r : kReach)
    if (model == r.model) return r.keep;
  return 0;
}

// The ones beaten at their own reach. All of them bite within 60: within 120 the ogre
// saws and never throws, the knights swing within 80. The fiend leaps from 100 to 350 off. The
// shambler's lightning is waited out behind a corner.
ge::shooterbots::FoeDance first_dance(std::string_view model) {
  if (model == "progs/ogre.mdl") return {.near = 98, .far = 116};
  if (model == "progs/shambler.mdl") return {.bolt_reach = 600, .wind_first = 65, .wind_last = 76};
  if (model == "progs/knight.mdl" || model == "progs/hknight.mdl") return {.near = 84, .far = 120};
  if (model == "progs/demon.mdl") return {.leaps = true};
  return {};
}

// The shots a Quake player steps out of: what blasts by its blast, a monster's bolt by its width.
float first_shot_room(std::string_view model) {
  struct Shot {
    std::string_view model;
    float room;
  };
  static constexpr Shot kShots[] = {
      {"progs/missile.mdl", 110}, {"progs/grenade.mdl", 110}, {"progs/lavaball.mdl", 120},
      {"progs/w_spike.mdl", 40},  {"progs/k_spike.mdl", 40},  {"progs/laser.mdl", 40},
      {"progs/zom_gib.mdl", 40},  {"progs/spike.mdl", 28},    {"progs/s_spike.mdl", 28},
  };
  for (const Shot& s : kShots)
    if (model == s.model) return s.room;
  return 0;
}

// Quake's zombie: only a blast puts it down for good (a lesser hit knocks it down to rise again).
bool first_blast_only(std::string_view model) { return model == "progs/zombie.mdl"; }

// Quake's exploding boxes, tall and small: 160 at their middle, as far as 200.
float first_burst_room(std::string_view model) {
  return model == "maps/b_explob.bsp" || model == "maps/b_exbox2.bsp" ? 200.f : 0.f;
}

// Quake's grenade and rocket launchers as they lie on a map.
bool first_blast_pickup(std::string_view model) {
  return model == "progs/g_rock.mdl" || model == "progs/g_rock2.mdl";
}

// How long after its last fire sound a weapon is surely still in hand: a weapon select waits until
// the refire is over (porting/shooters-edge/weapon-switch.md). A single shot's refire; a stream
// (the nailguns, the arc) ends 0.2 s after its last shot, and the arc sounds at most every 0.6 s
// while it fires, so its last bolt may come that much after the last sound heard.
double held_after(const shooters_edge::profiles::WeaponRow& w) {
  if (w.fire == shooters_edge::profiles::Fire::spike) return 0.2;
  if (w.fire == shooters_edge::profiles::Fire::beam) return 0.6 + 0.2;
  return w.refire;
}

BotArsenal make_first() {
  BotArsenal a;
  a.weapons = kFirstWeapons;
  a.ammo_count = 4;
  a.item_ammo = first_item_ammo;
  a.launcher = kWRockets;
  a.lob = kWGrenades;
  a.beam = kWArc;
  a.heavy = kWHeavy;
  a.launcher_ammo = 2;
  a.ammo_max[0] = 100;  // shells
  a.ammo_max[1] = 200;  // nails
  a.ammo_max[2] = 100;  // rockets
  a.ammo_max[3] = 100;  // cells
  a.tables = &shooters_edge::profiles::kQ1Tables;
  a.monster = first_monster;
  a.keep_off = first_keep_off;
  a.dance = first_dance;
  a.shot_room = first_shot_room;
  a.burst_room = first_burst_room;
  a.blast_only = first_blast_only;
  a.blast_pickup = first_blast_pickup;
  a.short_of[0] = 40;  // shells
  a.short_of[1] = 60;  // nails
  a.short_of[2] = 20;  // rockets
  a.short_of[3] = 30;  // cells
  a.read = first_read;
  a.heard = &shooters_edge::profiles::kQ1Tables;
  a.fire_sounds = first_fire_sounds();
  a.maps = &quake_maps();
  a.talk = &team_words();
  return a;
}

// SCOURGE OF ARMAGON (the `hipnotic` mission pack, porting/shooters-edge/q1-pack-weapons.md): the
// base game's eight and the pack's three. The laser cannon (bit 2^23, impulse 225) streams bolts at
// 1000 units/s, a cell a tenth of a second; Mjolnir (bit 128, impulse 226) is a blow at arm's
// length that spends no ammunition; the proximity gun (bit 2^16) throws the grenade launcher's lob
// on rockets, asked for by key 6 as the launcher is (the key toggles the two), and is carried but
// never chosen to fight with. Each says its aim slot: its impulse lies past the base numbers.
constexpr int32_t kWLaser = 8388608, kWHammer = 128, kWProximity = 65536;

const std::array<BotWeapon, 11> kHipWeapons = [] {
  std::array<BotWeapon, 11> w{};
  for (size_t i = 0; i < 8; i++) w[i] = kFirstWeapons[i];
  w[8] = make_weapon_row(kWLaser, 225, "laser cannon", 3, 1, 1000, 0, 16, 1500, 0.1f, true, false,
                         WeaponCurve::spiker, 60, 1.6f);
  w[8].aim_slot = 1;
  w[9] = make_weapon_row(kWHammer, 226, "mjolnir", -1, 0, 0, 0, 24, 72, 0.7f, false, false,
                         WeaponCurve::blade, 40, 1.2f);
  w[9].aim_slot = 0;
  // Kept, not fought with: its bombs lie in wait for anyone who comes near, their thrower too,
  // and it shares key 6 with the grenade launcher (the key toggles the two). Thrown in a fight it
  // cost hipdm1's bots 20 frags in five minutes, most of them their own.
  w[10] = make_weapon_row(kWProximity, 6, "proximity gun", 2, 1, 600, -20, 40, 500, 0.6f, false,
                          true, WeaponCurve::kept, 10, 1.2f);
  w[10].aim_slot = 2;
  return w;
}();

// The base game's item rows, then the pack's three guns.
const std::vector<shooters_edge::profiles::ItemRow>& hip_items() {
  static const std::vector<shooters_edge::profiles::ItemRow> rows = [] {
    std::vector<shooters_edge::profiles::ItemRow> r(std::begin(shooters_edge::profiles::kQ1Items),
                                                    std::end(shooters_edge::profiles::kQ1Items));
    r.push_back({.class_name = "weapon_laser_gun",
                 .kind = ItemKind::weapon,
                 .respawn_s = 30,
                 .weapon = kWLaser,
                 .name = "laser cannon"});
    r.push_back({.class_name = "weapon_mjolnir",
                 .kind = ItemKind::weapon,
                 .respawn_s = 30,
                 .weapon = kWHammer,
                 .name = "mjolnir"});
    // No row for the proximity gun: a bot never fights with it, and as a weapon to fetch it
    // drew the bots to it five to seven times a match on hipdm1, a fifth of their kills lost
    // (se-pack-dm, six seeds); taken in passing it is still known by its bit.
    return r;
  }();
  return rows;
}

const shooters_edge::profiles::ItemTables& hip_tables() {
  static const shooters_edge::profiles::ItemTables t{hip_items(), shooters_edge::profiles::kQ1Words,
                                                     shooters_edge::profiles::kQ1Sounds,
                                                     shooters_edge::profiles::kQ1Names};
  return t;
}

// The grenade and rocket launchers and the proximity gun as they lie on a map: a blast for the
// monsters only a blast keeps down.
bool hip_blast_pickup(std::string_view model) {
  return first_blast_pickup(model) || model == "progs/g_prox.mdl";
}

// The packs' own monsters a player keeps his distance from, by the reach of what they do close
// (rough reaches, read off how each fights, not measured): Scourge's scourge (its sting), gremlin
// (its leap) and Armagon (its stomp), and the spike mine that floats at a player to burst;
// Dissolution's phantom swordsman, mummy, eel (its shock) and dragon (its breath).
struct Reach {
  std::string_view model;
  float keep;
};
constexpr Reach kPackReach[] = {
    {"progs/scor.mdl", 192},     {"progs/grem.mdl", 224},   {"progs/armabody.mdl", 256},
    {"progs/spikmine.mdl", 320}, {"progs/sword.mdl", 160},  {"progs/mummy.mdl", 160},
    {"progs/eel2.mdl", 128},     {"progs/dragon.mdl", 256},
};

float pack_keep_off(std::string_view model) {
  for (const Reach& r : kPackReach)
    if (model == r.model) return r.keep;
  return first_keep_off(model);
}

// Quake's monsters (the packs' own among them), and the two a pack fields that the shared list
// does not name: Scourge's spike mine and Dissolution's phantom swordsman.
int pack_monster(std::string_view model) {
  if (model == "progs/spikmine.mdl" || model == "progs/sword.mdl") return 1;
  return first_monster(model);
}

BotArsenal make_hipnotic() {
  BotArsenal a = make_first();
  a.keep_off = pack_keep_off;
  a.shot_room = first_shot_room;
  a.burst_room = first_burst_room;
  a.monster = pack_monster;
  a.weapons = kHipWeapons;
  a.tables = &hip_tables();
  a.blast_pickup = hip_blast_pickup;
  return a;
}

// DISSOLUTION OF ETERNITY (the `rogue` mission pack, porting/shooters-edge/q1-pack-weapons.md): the
// base game's eight with the blade moved to bit 2048 (its 4096 is the lava nailgun's here), and the
// pack's five, each on an ammunition of its own: lava nails (4), multi rockets (5), plasma (6). The
// status bar's four ammunitions switch meaning with the gun held, so the bots read the program's
// true stock (`PlayerNumbers::stock`, filled by the server from the program's own fields). Each
// pack gun has its own impulse (60..64) and says its aim slot.
constexpr int32_t kRogueBlade = 2048, kWLava = 4096, kWSuperLava = 8192, kWMultiGrenades = 16384;
constexpr int32_t kWMultiRockets = 32768, kWPlasma = 65536;

const std::array<BotWeapon, 13> kRogueWeapons = [] {
  std::array<BotWeapon, 13> w{};
  for (size_t i = 0; i < 8; i++) w[i] = kFirstWeapons[i];
  w[0].bit = kRogueBlade;
  w[8] = make_weapon_row(kWLava, 60, "lava spiker", 4, 1, 1000, 0, 16, 1500, 0.1f, true, false,
                         WeaponCurve::spiker, 40, 1.4f);
  w[8].aim_slot = 1;
  w[9] = make_weapon_row(kWSuperLava, 61, "heavy lava spiker", 4, 2, 1000, 0, 20, 1500, 0.1f, true,
                         false, WeaponCurve::heavy, 70, 1.7f);
  w[9].aim_slot = 1;
  w[10] = make_weapon_row(kWMultiGrenades, 62, "multi grenades", 5, 1, 600, -20, 48, 500, 0.6f,
                          false, true, WeaponCurve::lob, 50, 1.7f);
  w[10].aim_slot = 2;
  // Four rockets in a fan: loosely aimed, as the launcher is, and wider.
  w[11] = make_weapon_row(kWMultiRockets, 63, "multi rockets", 5, 1, 1000, -20, 128, 1200, 0.8f,
                          false, true, WeaponCurve::rocket, 50, 2.2f);
  w[11].aim_slot = 3;
  // A slow-starting bolt at 1250 units/s that bursts (70 units) and arcs to those near it.
  w[12] = make_weapon_row(kWPlasma, 64, "plasma", 6, 1, 1250, 0, 48, 1200, 1.0f, false, true,
                          WeaponCurve::rocket, 70, 2);
  w[12].aim_slot = 3;
  return w;
}();

void rogue_read(const ge::shooter::PlayerNumbers& n, Stats& st) {
  st.items = static_cast<int32_t>(n.items);
  st.weapon = static_cast<int32_t>(n.weapon);
  for (int k = 0; k < 7; k++) st.ammo[k] = n.stock[k];
}

const std::vector<shooters_edge::profiles::ItemRow>& rogue_items() {
  static const std::vector<shooters_edge::profiles::ItemRow> rows = [] {
    std::vector<shooters_edge::profiles::ItemRow> r(std::begin(shooters_edge::profiles::kQ1Items),
                                                    std::end(shooters_edge::profiles::kQ1Items));
    for (shooters_edge::profiles::ItemRow& it : r)
      if (it.weapon == kWBlade) it.weapon = kRogueBlade;
    // No rows for the pack's three ammunitions (lava nails, multi rockets, plasma): the bot reads
    // its stock of each and fights with the guns, but as boxes to fetch they drew the bots away
    // from the fight, on ctf1 twenty to forty boxes a match and a third of the frags (se-pack-dm,
    // four seeds; rating them with the base ammunition their key shares did not help). Taken in
    // passing, they still feed the guns.
    return r;
  }();
  return rows;
}

const shooters_edge::profiles::ItemTables& rogue_tables() {
  static const shooters_edge::profiles::ItemTables t{
      rogue_items(), shooters_edge::profiles::kQ1Words, shooters_edge::profiles::kQ1Sounds,
      shooters_edge::profiles::kQ1Names};
  return t;
}

BotArsenal make_rogue() {
  BotArsenal a = make_first();
  a.weapons = kRogueWeapons;
  a.ammo_count = 7;
  a.ammo_max[4] = 200;  // lava nails
  a.ammo_max[5] = 100;  // multi rockets
  a.ammo_max[6] = 100;  // plasma
  a.tables = &rogue_tables();
  a.read = rogue_read;
  a.keep_off = pack_keep_off;
  a.shot_room = first_shot_room;
  a.burst_room = first_burst_room;
  a.monster = pack_monster;
  return a;
}

}  // namespace

// Quake's fire sounds, by its weapon table, and the arc's start where a game plays one.
std::span<const BotFireSound> first_fire_sounds() {
  static const std::vector<BotFireSound> all = [] {
    std::vector<BotFireSound> out;
    for (const shooters_edge::profiles::WeaponRow& w : shooters_edge::profiles::kQ1Weapons)
      out.push_back({w.fire_sound, w.slot, held_after(w)});
    out.push_back({"weapons/lstart.wav", 8, held_after(shooters_edge::profiles::kQ1Weapons[7])});
    return out;
  }();
  return all;
}

const BotArsenal& first_arsenal() {
  static const BotArsenal a = make_first();
  return a;
}

const BotArsenal& hipnotic_arsenal() {
  static const BotArsenal a = make_hipnotic();
  return a;
}

const BotArsenal& rogue_arsenal() {
  static const BotArsenal a = make_rogue();
  return a;
}

const BotArsenal& arsenal_for_mod(std::string_view mod) {
  std::string m(mod);
  for (char& c : m) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  if (m == "hipnotic") return hipnotic_arsenal();
  if (m == "rogue") return rogue_arsenal();
  return first_arsenal();
}

}  // namespace shooters_edge::bots
