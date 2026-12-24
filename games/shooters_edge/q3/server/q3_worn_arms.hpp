// ANOTHER GAME'S WEAPONS IN QUAKE III ARENA'S SLOTS (classic remix's `cr_items`, the server's
// `sv_wear`). A wear names, by Quake III Arena's weapon number, the row of the weapon the slot
// fires instead (`profiles::WeaponRow`: its kind of shot, its damage, its clock, its rounds a
// shot), the hit set those weapons bring (genres/shooter/hit_rules.hpp) and the clocks the
// player's move runs them by. A slot with no row keeps Quake III Arena's own weapon.
//
// Quake's eight: the axe in the gauntlet's slot (it swings on the press), the shotgun in the
// machinegun's, the super shotgun in the shotgun's, the nailgun in the plasma gun's, the super
// nailgun in the railgun's, and its grenade launcher, rocket launcher and lightning gun in their
// namesakes'. The BFG keeps its own.
//
// Nine of Quake II's: the blaster in the gauntlet's slot (it fires on the press, and takes no
// rounds), the machinegun, the super shotgun in the shotgun's, the chaingun in the lightning
// gun's (one bullet a shot, then two, then three as it is held), the hyperblaster in the plasma
// gun's, the railgun, its grenade launcher and rocket launcher, and the BFG (its ball leaves 0.8 s
// after the press, strikes with lasers in flight and bursts on all it and its owner see). Each is
// ready again after its own fire run (q2/defs/q2_arms.hpp), and a hit pushes by the weapon's own
// knockback. Quake II's shotgun and hand grenade have no slot.
//
// Nine of ours (`se`, `cr_items se`), one in each slot: the power saw in the gauntlet's, the double
// shotgun in the shotgun's, the room clearer in the BFG's, the others in their namesakes'
// (classic/own_arsenal.hpp's kOwnInQ3). They fire by their rows (`by_row`), hit by Quake III
// Arena's own set, and look and sound by the slot's own effects. Team Arena's own guns fire as
// they do there and look like ours (kOwnInQ3Packs).
//
// A game whose module lends its things at run time (Return to Castle Wolfenstein's, `rtcw`) has its
// wear made from them (q3_lent_wear.hpp): eight of its weapons, fired by their rows too.
//
// The armour, health and ammunition in the items' places are the worn game's too, by its own rule
// and amounts (q3/defs/q3_worn_items.hpp). What stays Quake III Arena's: the rounds a weapon
// gives, the power-ups' seconds, the weapons' looks and sounds on the wire (a nail flies as a
// plasma ball), the muzzle a shot starts from and the damage power. A grenade comes off a wall by
// its own game's rule (`bounce`).
//
// ge:summary Another game's weapons by Quake III Arena's weapon number: rows, hit set, clocks,
// ge:summary shots
// ge:keywords q3 remix cr_items sv_wear worn-arms wear quake-weapons weapon-rows hit-set
// ge:keywords worn-clock worn-shot
// ge:keywords own-arms cr_items-se by_row own-arsenal kq3wearsown
// ge:keywords axe nailgun super-shotgun quake2-weapons blaster chaingun hyperblaster
// ge:skill shooter classic
// ge:test tests/shooters_edge_remix_q3_q1_arms_test.cpp
// ge:test tests/shooters_edge_remix_q3_q2_arms_test.cpp
// ge:test tests/shooters_edge_remix_q3_own_arms_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <iterator>
#include <span>
#include <string_view>
#include <utility>

#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/own_remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_arms.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_arms.hpp"
#endif
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_worn_items.hpp"

namespace shooters_edge::server {

struct Q3Wear {
  std::string_view id;  // the game whose weapons these are
  const ge::shooter::HitRules* hits = nullptr;
  const profiles::WeaponRow* arm[ge::classic::kQ3WeaponCount] = {};
  ge::classic::Q3WornClock clock{};
  ge::classic::Q3OtherBounce bounce{};  // how its grenade comes off a wall
  // Its armour, health and ammunition in the items' places, and their looks (null: the items stay
  // Quake III Arena's own).
  const ge::classic::Q3WornItems* items = nullptr;
  // Ours in each weapon's slot, by name (classic/own_weapons.hpp); empty: none of ours.
  // Team Arena's three among them, which fire as Team Arena's: they have no row in `arm`.
  std::string_view own[ge::classic::kQ3TeamArenaWeaponCount] = {};
  // Its rows say all a shot is (`q3_row_blast`); false: the shots of its kind keep their game's
  // numbers.
  bool by_row = false;
};

// Whether the player whose snapshot `me` is holds one of ours before the eye. A free spectator's
// state still names the weapon it flies with, and it holds nothing; one that follows a player reads
// that player's state, team and all.
constexpr bool q3_holds_ours(const Q3Wear* wear, const ge::classic::Q3PlayerState& me) {
  return wear != nullptr && me.weapon > ge::classic::kQ3WeaponNone &&
         me.weapon < ge::classic::kQ3TeamArenaWeaponCount &&
         !wear->own[size_t(me.weapon)].empty() &&
         me.persistant[ge::classic::kQ3PersTeam] != ge::classic::kQ3TeamSpectator;
}

// Seconds as the nearest whole millisecond.
constexpr int32_t whole_ms(float seconds) {
  const float ms = seconds * 1000.0f;
  const auto under = static_cast<int32_t>(ms);
  return ms - static_cast<float>(under) < 0.5f ? under : under + 1;
}

// `rows` by their slot (1 up) into the weapon numbers `slot_of` gives them (0: none).
constexpr Q3Wear q3_wear_of(std::string_view id, const ge::shooter::HitRules& hits,
                            std::span<const profiles::WeaponRow> rows,
                            const int8_t (&slot_of)[ge::classic::kQ3WeaponCount], bool swings) {
  Q3Wear w{id, &hits};
  w.clock.swings = swings;
  for (int n = 0; n < ge::classic::kQ3WeaponCount; ++n)
    for (const profiles::WeaponRow& r : rows) {
      if (slot_of[n] == 0 || r.slot != slot_of[n]) continue;
      w.arm[n] = &r;
      w.clock.refire_ms[n] = whole_ms(r.refire);
      w.clock.cost[n] = r.cost;
    }
  return w;
}

// Quake's slots by Quake III Arena's weapon number (none, gauntlet, machinegun, shotgun, grenade
// launcher, rocket launcher, lightning gun, railgun, plasma gun, BFG, hook).
inline constexpr int8_t kQ3SlotsAsQuake[ge::classic::kQ3WeaponCount] = {0, 1, 2, 3, 6, 7,
                                                                        8, 5, 4, 0, 0};
// Quake's grenade rests on a floor once it rises slower than 60; Quake II's once it moves slower.
constexpr Q3Wear q3_wear_bouncing(Q3Wear w, ge::classic::Q3OtherBounce bounce,
                                  const ge::classic::Q3WornItems* items) {
  w.bounce = bounce;
  w.items = items;
  return w;
}
#if SE_REMIX_Q1_Q3
inline constexpr Q3Wear kQ3WearsQuake = q3_wear_bouncing(
    q3_wear_of("q1", ge::shooter::kQ1Hits, profiles::kQ1Weapons, kQ3SlotsAsQuake, true),
    {.rest_up = true}, &ge::classic::kQ3WornQuake);
#endif

#if SE_REMIX_Q2_Q3

// Quake II's nine, numbered here by the slot each takes: its rounds a shot and its time between
// shots from its own row; the files it is drawn and heard by (its view model, its fire, its
// missile, a grenade's bounce, its blast, the model it is held as) are Quake II's own, which the
// window draws and plays in place of the slot's (q3/client/q3_worn_things.hpp).
constexpr profiles::WeaponRow q3_worn_q2(int32_t slot, ge::classic::Q2ArmId id,
                                         std::string_view view, std::string_view fire,
                                         std::string_view missile = "-",
                                         std::string_view land = "-", std::string_view blast = "-",
                                         std::string_view held = "-") {
  return profiles::q2_worn(slot, id, profiles::Ammo::none, view, fire, missile, land, blast, held,
                           0);
}
// The BFG takes one of the arena's boxes of its ammunition a shot (15), as Quake II's takes one
// pack of cells (50): its shots in a box as Quake II's in a pack.
inline constexpr int32_t kQ3WornBfgCost = 15;
constexpr profiles::WeaponRow q3_worn_q2_bfg() {
  profiles::WeaponRow row =
      q3_worn_q2(9, ge::classic::Q2ArmId::bfg, "models/weapons/v_bfg/tris.md2",
                 "weapons/bfg__f1y.wav", "-", "-", "-", "models/weapons/g_bfg/tris.md2");
  row.cost = kQ3WornBfgCost;
  return row;
}
inline constexpr profiles::WeaponRow kQ3WornQ2Rows[] = {
    q3_worn_q2(1, ge::classic::Q2ArmId::blaster, "models/weapons/v_blast/tris.md2",
               "weapons/blastf1a.wav", "models/objects/laser/tris.md2"),
    q3_worn_q2(2, ge::classic::Q2ArmId::machinegun, "models/weapons/v_machn/tris.md2",
               "weapons/machgf1b.wav", "-", "-", "-", "models/weapons/g_machn/tris.md2"),
    q3_worn_q2(3, ge::classic::Q2ArmId::super_shotgun, "models/weapons/v_shotg2/tris.md2",
               "weapons/sshotf1b.wav", "-", "-", "-", "models/weapons/g_shotg2/tris.md2"),
    q3_worn_q2(4, ge::classic::Q2ArmId::grenade_launcher, "models/weapons/v_launch/tris.md2",
               "weapons/grenlf1a.wav", "models/objects/grenade/tris.md2",
               ge::classic::kQ2GrenadeBounce, ge::classic::kQ2GrenadeBoom,
               "models/weapons/g_launch/tris.md2"),
    q3_worn_q2(5, ge::classic::Q2ArmId::rocket_launcher, "models/weapons/v_rocket/tris.md2",
               "weapons/rocklf1a.wav", "models/objects/rocket/tris.md2", "-",
               ge::classic::kQ2RocketBoom, "models/weapons/g_rocket/tris.md2"),
    q3_worn_q2(6, ge::classic::Q2ArmId::chaingun, "models/weapons/v_chain/tris.md2",
               "weapons/machgf1b.wav", "-", "-", "-", "models/weapons/g_chain/tris.md2"),
    q3_worn_q2(7, ge::classic::Q2ArmId::railgun, "models/weapons/v_rail/tris.md2",
               "weapons/railgf1a.wav", "-", "-", "-", "models/weapons/g_rail/tris.md2"),
    q3_worn_q2(8, ge::classic::Q2ArmId::hyperblaster, "models/weapons/v_hyperb/tris.md2",
               "weapons/hyprbf1a.wav", "models/objects/laser/tris.md2", "-", "-",
               "models/weapons/g_hyperb/tris.md2"),
    q3_worn_q2_bfg(),
};
inline constexpr int8_t kQ3SlotsAsQuake2[ge::classic::kQ3WeaponCount] = {0, 1, 2, 3, 4, 5,
                                                                         6, 7, 8, 9, 0};
inline constexpr Q3Wear kQ3WearsQuake2 =
    q3_wear_bouncing(q3_wear_of("q2", ge::shooter::kQ2Hits, kQ3WornQ2Rows, kQ3SlotsAsQuake2, true),
                     {}, &ge::classic::kQ3WornQuake2);

// The Quake II weapon a worn row fires, when it is one.
constexpr ge::classic::Q2ArmId q3_worn_q2_id(const profiles::WeaponRow& row) {
  return static_cast<ge::classic::Q2ArmId>(static_cast<int>(row.fire) -
                                           static_cast<int>(profiles::kFireQ2First));
}
#endif

// OURS (classic/own_arsenal.hpp), by the slot of each: the numbers its row holds are all of it.
inline constexpr size_t kQ3OwnSlots = std::size(ge::classic::kOwnInQ3);
inline constexpr auto kQ3WornOwnRows = []<size_t... n>(std::index_sequence<n...>) {
  return std::array{
      profiles::own_detail::own_in_slot(static_cast<int32_t>(n) + 1, ge::classic::kOwnInQ3[n])...};
}(std::make_index_sequence<kQ3OwnSlots>());
inline constexpr int8_t kQ3SlotsAsOwn[ge::classic::kQ3WeaponCount] = {0, 1, 2, 3, 4, 5,
                                                                      6, 7, 8, 9, 0};
constexpr Q3Wear q3_wear_own() {
  Q3Wear w = q3_wear_of(ge::classic::kOwnThings, ge::shooter::kQ3Hits, kQ3WornOwnRows,
                        kQ3SlotsAsOwn, true);
  w.items = &ge::classic::kQ3WornOwn;
  for (int n = 0; n < ge::classic::kQ3WeaponCount; ++n)
    if (kQ3SlotsAsOwn[n] > 0) w.own[n] = ge::classic::kOwnInQ3[kQ3SlotsAsOwn[n] - 1];
  for (size_t k = 0; k < std::size(ge::classic::kOwnInQ3Packs); ++k)
    w.own[size_t{ge::classic::kQ3WeaponCount} + k] = ge::classic::kOwnInQ3Packs[k];
  w.by_row = true;
  return w;
}
inline constexpr Q3Wear kQ3WearsOwn = q3_wear_own();
// A box of our rockets feeds both launchers and one of cells three guns, and armour of ours takes
// the share this game's does.
static_assert(ge::classic::own_detail::kBothLaunchers[0] == ge::classic::kQ3GrenadeLauncher &&
              ge::classic::own_detail::kBothLaunchers[1] == ge::classic::kQ3RocketLauncher);
static_assert(ge::classic::own_detail::kCellGuns[0] == ge::classic::kQ3LightningGun &&
              ge::classic::own_detail::kCellGuns[1] == ge::classic::kQ3PlasmaGun &&
              ge::classic::own_detail::kCellGuns[2] == ge::classic::kQ3Bfg);

// How far a blast of a row's `splash` points reaches: this much past its points, as in every game
// ours are played in.
constexpr int32_t q3_row_blast(const profiles::WeaponRow& row) {
  return row.splash > 0 ? static_cast<int32_t>(row.splash) + 40 : 0;
}

// What a worn weapon's shot is to someone aiming it (a bot): how fast it flies (0: it hits at
// once), whether it falls, its fuse, the hit it deals (all its pellets together), its pellets, the
// radius its blast reaches (0: none) and whether it only cuts within reach. The numbers are the
// ones the shot is fired with (q3_weapons.cpp).
struct Q3WornShot {
  float speed = 0, radius = 0, fuse = 0;
  int32_t damage = 0, pellets = 1;
  bool falls = false, melee = false;
};

// A blast reaches this much farther than the damage at its middle (Quake's rule).
inline constexpr int32_t kQ3WornQ1BlastReach = 40;

// `by_row`: the wear's own (Q3Wear::by_row).
constexpr Q3WornShot q3_worn_shot(const profiles::WeaponRow& row, bool by_row = false) {
  namespace gc = ge::classic;
  using profiles::Fire;
  const auto whole = [](float v) { return static_cast<int32_t>(v); };
  if (by_row && (row.fire == Fire::grenade || row.fire == Fire::rocket)) {
    const bool lobbed = row.fire == Fire::grenade;
    return {.speed = row.reach,
            .radius = static_cast<float>(q3_row_blast(row)),
            .fuse = lobbed ? row.life : 0,
            .damage = whole(lobbed ? row.splash : row.damage),
            .falls = lobbed};
  }
#if SE_REMIX_Q2_Q3
  if (profiles::fire_is_q2(row.fire)) {
    const gc::Q2ArmId id = q3_worn_q2_id(row);
    const int32_t hit = gc::kQ2Arms[static_cast<int>(id)].damage_dm;
    switch (id) {
      case gc::Q2ArmId::blaster:
      case gc::Q2ArmId::hyperblaster:
        return {.speed = gc::kQ2BoltSpeed, .damage = hit};
      case gc::Q2ArmId::grenade_launcher:
        return {.speed = gc::kQ2GrenadeSpeed,
                .radius = gc::kQ2GrenadeRadius,
                .fuse = gc::kQ2GrenadeFuse,
                .damage = hit,
                .falls = true};
      case gc::Q2ArmId::rocket_launcher:
        return {.speed = gc::kQ2RocketSpeed, .radius = gc::kQ2RocketRadius, .damage = hit};
      case gc::Q2ArmId::bfg:
        return {.speed = gc::kQ2BfgSpeed, .radius = gc::kQ2BfgRadius, .damage = hit};
      case gc::Q2ArmId::super_shotgun:
        return {.damage = hit * gc::kQ2SuperHalfPellets * 2,
                .pellets = gc::kQ2SuperHalfPellets * 2};
      default:
        return {.damage = hit};
    }
  }
#endif
  switch (row.fire) {
#if SE_REMIX_Q1_Q3
    case Fire::spike:
      return {.speed = gc::kQ1SpikeSpeed, .damage = whole(row.damage)};
    case Fire::grenade:
      return {.speed = gc::kQ1GrenadeSpeed,
              .radius = gc::kQ1GrenadeSplash + kQ3WornQ1BlastReach,
              .fuse = gc::kQ1GrenadeFuse,
              .damage = whole(gc::kQ1GrenadeSplash),
              .falls = true};
    case Fire::rocket:
      return {.speed = gc::kQ1RocketSpeed,
              .radius = gc::kQ1RocketSplash + kQ3WornQ1BlastReach,
              .damage = whole(gc::kQ1RocketHit)};
#endif
    case Fire::melee:
      return {.damage = whole(row.damage), .melee = true};
    default:
      return {.damage = whole(row.damage * static_cast<float>(row.count)), .pellets = row.count};
  }
}

// THE FRAME A WORN WEAPON'S OWN VIEW MODEL SHOWS, of a model of `frames`: `since_ms` after its
// last shot (-1: none known), `firing` while the trigger is held, `now_ms` the clock. Quake's
// rests on its first frame and plays the rest once a shot, ten a second; Quake II's rests on its
// first idle frame and plays its fire frames the same. A weapon that fires as it is held (Quake's
// nailguns and lightning gun, Quake II's machinegun, chaingun and hyperblaster) goes round its
// fire frames while it fires.
constexpr int q3_worn_view_frame(const profiles::WeaponRow& row, int32_t since_ms, bool firing,
                                 int32_t now_ms, int frames) {
  using profiles::Fire;
  int rest = 0, first = 1, last = frames - 1;
  constexpr float kNonStop = 0.25f;  // s between shots a trigger held runs into one another
  bool held = row.fire == Fire::spike || row.fire == Fire::beam || row.fire == Fire::flame ||
              (row.fire == Fire::pellets && row.refire < kNonStop);
#if SE_REMIX_Q2_Q3
  if (profiles::fire_is_q2(row.fire)) {
    const ge::classic::Q2Arm& a = ge::classic::q2_arm(q3_worn_q2_id(row));
    rest = a.frames.last_fire + 1;
    first = a.frames.last_activate + 1;
    last = a.frames.last_fire;
    held = a.held != ge::classic::Q2Held::once;
  }
#endif
  if (frames <= 0) return 0;
  const auto fits = [frames](int f) { return f >= 0 && f < frames ? f : 0; };
  if (last < first) return fits(rest);
  if (held && firing) return fits(first + (now_ms / 100) % (last - first + 1));
  if (since_ms < 0 || first + since_ms / 100 > last) return fits(rest);
  return fits(first + since_ms / 100);
}

// The wear of the tables above `id` names, or null.
constexpr const Q3Wear* q3_table_wear(std::string_view id) {
#if SE_REMIX_Q1_Q3
  if (id == kQ3WearsQuake.id) return &kQ3WearsQuake;
#endif
#if SE_REMIX_Q2_Q3
  if (id == kQ3WearsQuake2.id) return &kQ3WearsQuake2;
#endif
  return id == kQ3WearsOwn.id ? &kQ3WearsOwn : nullptr;
}
// The wear `sv_wear` names, a table's or one a game's module lends (q3_lent_wear.hpp), or null (the
// game's own weapons).
const Q3Wear* q3_wear(std::string_view id);

}  // namespace shooters_edge::server
