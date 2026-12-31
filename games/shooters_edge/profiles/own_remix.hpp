// OUR OWN THINGS IN A CLASSIC GAME'S RULES (classic remix's `cr_items se`): the arsenal the rules
// play with when every weapon, ammunition box, armour and health item on their maps is ours. The
// numbers are classic/own_arsenal.hpp's, the same in every game; a row here says which of the
// game's places each of ours takes.
//
// - **The names stay the game's**: a row keeps the game's own model and sound names, so any client
//   can join, and one of ours draws our models in their places (`own_weapons.hpp`,
//   `own_items.hpp`) once the server info says `cr_items se`.
// - **The numbers are the rows'** (`arsenal_by_row`): the played game's own firing code, which
//   keeps its weapons' numbers in itself, steps aside for the code that reads the rows. Rules that
//   put on another game's weapons by name (`sv_wear`, Quake III Arena's) put on ours the same way
//   (`worn`): their rows are theirs (games/q3/server/q3_worn_arms.hpp), made by `own_in_slot`.
// - **A mission pack's own program** keeps its rules (`own_drawn`): its campaign is played by the
//   pack's numbers, and ours are what its weapons and items look and sound like.
// - **A game whose rules have no place for ours** (Return to Castle Wolfenstein's) keeps them the
//   same way: ours are drawn and heard, and nothing of a match changes.
// - **No second game is needed**: nothing is read from another game's files, and no map is changed.
//
// ge:summary Our own weapons, ammunition, armour and health in the places of a classic game's
// ge:keywords cr_items se own-remix own_remix own-arsenal arsenal_by_row own-weapons own-items
// ge:keywords slot-mapping classic-remix base-game
// ge:skill shooter classic
// ge:test tests/shooters_edge_own_remix_test.cpp
#pragma once

#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace shooters_edge::profiles {

struct OwnRemix {
  std::string_view played;  // the content profile id whose rules play
  Arsenal arsenal;          // for rules that read their weapons and items from an arsenal's lines
  bool worn = false;        // for rules that hold ours themselves, by name (`sv_wear se`)
  bool drawn = false;       // seen and heard alone: the rules keep their own things and numbers
};

namespace own_detail {

constexpr Fire fire_of(ge::classic::OwnShot s) {
  switch (s) {
    case ge::classic::OwnShot::edge:
      return Fire::melee;
    case ge::classic::OwnShot::pellets:
      return Fire::pellets;
    case ge::classic::OwnShot::nail:
      return Fire::spike;
    case ge::classic::OwnShot::grenade:
      return Fire::grenade;
    case ge::classic::OwnShot::rocket:
      return Fire::rocket;
    case ge::classic::OwnShot::beam:
      return Fire::beam;
    case ge::classic::OwnShot::rail:
      return Fire::rail;
    case ge::classic::OwnShot::ball:  // flies and bursts as a rocket does
      return Fire::rocket;
  }
  return Fire::melee;
}

// The four kinds a row may name; ours past them are the kind such a game feeds a like weapon with
// (a game with places for them counts them itself).
constexpr Ammo ammo_of(ge::classic::OwnAmmoKind k) {
  switch (k) {
    case ge::classic::OwnAmmoKind::bullets:
      return Ammo::nails;
    case ge::classic::OwnAmmoKind::slugs:
      return Ammo::cells;
    case ge::classic::OwnAmmoKind::bombs:
      return Ammo::rockets;
    default:
      return static_cast<Ammo>(k);
  }
}
static_assert(ammo_of(ge::classic::OwnAmmoKind::shells) == Ammo::shells &&
              ammo_of(ge::classic::OwnAmmoKind::cells) == Ammo::cells);

// A game's row `theirs` holding ours by `name`: our numbers, its slot and its names. (A name ours
// has not does not compile.)
consteval WeaponRow own_weapon(WeaponRow theirs, std::string_view name) {
  const ge::classic::OwnArm& a = *ge::classic::own_arm(name);
  theirs.fire = fire_of(a.shot);
  theirs.ammo = ammo_of(a.ammo);
  theirs.cost = a.cost;
  theirs.refire = a.refire_s;
  theirs.count = a.count;
  theirs.damage = a.damage;
  theirs.spread = a.spread;
  theirs.reach = a.speed > 0 ? a.speed : a.reach;
  theirs.life = a.life_s;
  theirs.splash = a.splash;
  theirs.pickup_ammo = theirs.pickup == "-" ? 0 : a.found_with;
  theirs.ammo_most =
      a.ammo == ge::classic::OwnAmmoKind::none ? 0 : ge::classic::own_ammo(a.ammo)->most;
  return theirs;
}

// Ours by `name` in a game's weapon slot `slot`, nothing of it named: the game's own sounds, and
// whatever model it has for the slot.
consteval WeaponRow own_in_slot(int32_t slot, std::string_view name) {
  return own_weapon({.slot = slot,
                     .view = "-",
                     .fire_sound = "-",
                     .missile = "-",
                     .land_sound = "-",
                     .blast_sound = "-"},
                    name);
}

#if SE_BUILT_Q1

// Quake's armour `theirs` holding ours by `name`, each adding onto the one count.
consteval ArmourRow own_plate(ArmourRow theirs, std::string_view name) {
  theirs.absorb = ge::classic::kOwnArmourShare;
  theirs.amount = ge::classic::own_armour(name)->points;
  theirs.most = -ge::classic::kOwnArmourMost;
  return theirs;
}

consteval ItemLook own_box(std::string_view setting, ge::classic::OwnAmmoKind kind) {
  return {.setting = setting, .model = "-", .amount = ge::classic::own_ammo(kind)->box};
}
consteval ItemLook own_healing(std::string_view setting, std::string_view name) {
  const ge::classic::OwnHealthRow& h = *ge::classic::own_health(name);
  return {.setting = setting, .model = "-", .amount = h.points, .limit = h.limit};
}

#endif  // SE_BUILT_Q1

}  // namespace own_detail

#if SE_BUILT_Q1

// Quake's eight slots, its three armours, its boxes and its health, ours in each.
inline constexpr WeaponRow kQ1AsOwnWeapons[] = {
    own_detail::own_weapon(kQ1Weapons[0], "axe"),
    own_detail::own_weapon(kQ1Weapons[1], "shotgun"),
    own_detail::own_weapon(kQ1Weapons[2], "double_shotgun"),
    own_detail::own_weapon(kQ1Weapons[3], "nailgun"),
    own_detail::own_weapon(kQ1Weapons[4], "heavy_nailgun"),
    own_detail::own_weapon(kQ1Weapons[5], "grenade_launcher"),
    own_detail::own_weapon(kQ1Weapons[6], "rocket_launcher"),
    own_detail::own_weapon(kQ1Weapons[7], "lightning_gun"),
};
static_assert(std::size(kQ1AsOwnWeapons) == std::size(kQ1Weapons));
inline constexpr ArmourRow kQ1AsOwnArmour[] = {
    own_detail::own_plate(kQ1Armour[0], "armour_light"),
    own_detail::own_plate(kQ1Armour[1], "armour_medium"),
    own_detail::own_plate(kQ1Armour[2], "armour_heavy"),
};
inline constexpr ItemLook kQ1AsOwnLooks[] = {
    own_detail::own_box("arsenal_ammo1", ge::classic::OwnAmmoKind::shells),
    own_detail::own_box("arsenal_ammo2", ge::classic::OwnAmmoKind::nails),
    own_detail::own_box("arsenal_ammo3", ge::classic::OwnAmmoKind::rockets),
    own_detail::own_box("arsenal_ammo4", ge::classic::OwnAmmoKind::cells),
    own_detail::own_healing("arsenal_health1", "health_small"),
    own_detail::own_healing("arsenal_health2", "health_medium"),
    own_detail::own_healing("arsenal_health3", "health_mega"),
};
inline constexpr OwnRemix kQ1OwnRemix{"q1", {kQ1AsOwnWeapons, kQ1AsOwnArmour, kQ1AsOwnLooks}};
inline constexpr OwnRemix kQ1OwnDrawn{.played = "q1", .arsenal = {}, .drawn = true};

#endif  // SE_BUILT_Q1

#if SE_BUILT_Q2
inline constexpr OwnRemix kQ2OwnRemix{.played = "q2", .arsenal = {}, .worn = true};
inline constexpr OwnRemix kQ2OwnDrawn{.played = "q2", .arsenal = {}, .drawn = true};
#endif
#if SE_BUILT_Q3
inline constexpr OwnRemix kQ3OwnRemix{.played = "q3", .arsenal = {}, .worn = true};
#endif
#if SE_BUILT_RTCW
inline constexpr OwnRemix kRtcwOwnDrawn{.played = "rtcw", .arsenal = {}, .drawn = true};
#endif

// Ours in the rules of the game `played`; null where they have no place for ours yet.
constexpr const OwnRemix* own_remix([[maybe_unused]] std::string_view played) {
#if SE_BUILT_Q1
  if (played == kQ1OwnRemix.played) return &kQ1OwnRemix;
#endif
#if SE_BUILT_Q2
  if (played == kQ2OwnRemix.played) return &kQ2OwnRemix;
#endif
#if SE_BUILT_Q3
  if (played == kQ3OwnRemix.played) return &kQ3OwnRemix;
#endif
#if SE_BUILT_RTCW
  if (played == kRtcwOwnDrawn.played) return &kRtcwOwnDrawn;
#endif
  return nullptr;
}

// Ours in the picture alone, for a mission pack's own program in the rules of the game `played`:
// the pack's weapons do what it made them do, and what is seen and heard of them is ours; and for
// a game that never holds ours in its rules. Null where they hold ours themselves.
constexpr const OwnRemix* own_drawn([[maybe_unused]] std::string_view played) {
#if SE_BUILT_Q1
  if (played == kQ1OwnDrawn.played) return &kQ1OwnDrawn;
#endif
#if SE_BUILT_Q2
  if (played == kQ2OwnDrawn.played) return &kQ2OwnDrawn;
#endif
#if SE_BUILT_RTCW
  if (played == kRtcwOwnDrawn.played) return &kRtcwOwnDrawn;
#endif
  return nullptr;
}

// The server's lines that put `own` in its rules.
inline std::vector<std::string> own_remix_lines(const OwnRemix& own) {
  if (own.drawn) return {};
  if (own.worn) return {"set sv_wear \"" + std::string(ge::classic::kOwnThings) + "\""};
  std::vector<std::string> lines = arsenal_lines(own.arsenal);
  lines.emplace_back("set arsenal_by_row 1");
  return lines;
}

}  // namespace shooters_edge::profiles
