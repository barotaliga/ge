// WHAT A GAME LENDS THE OTHERS, SAID BY ITS OWN MODULE (classic remix's `cr_items`): its weapons,
// ammunition, armour and health as plain rows. The shared code holds no numbers of a game whose
// module it may not read (a module under a licence of its own, docs/architecture.md § Licence
// tiers), so such a game hands them over at run time: its row of the module table says
// `lends_things` (server/game_module.hpp), and the played game's slots take them by name
// (profiles/lent_remix.hpp).
//
//   constexpr LentArm kArms[] = {{.name = "luger", .shot = LentShot::rounds, .ammo = "9mm", ...}};
//   constexpr LentThings kLent{.arms = kArms, .ammo = kAmmo, .armour = ..., .health = ...};
//
// - **A weapon** (`LentArm`) says what one shot does while the trigger is held: what it spends, how
//   long until the next, what flies and what that does. It knows nothing of clips: a played game
//   with no reloading has none for a lent weapon either.
// - **Names** (`name`) are the lending game's own words for its things; a mapping asks for them by
//   those words, and a thing the module does not lend leaves the played game's own in its place.
// - **Models and sounds** are the lending game's file names as its packs spell them (a sound's
//   below `sound/`); empty where there is none.
// - **What a player reads and sees** (`title`, `icon`): the thing's name as the lending game writes
//   it ("MP40", "Flak Jacket") for the played game's pickup line and its bar, and its picture in
//   the lending game's files ("icons/iconw_mp40_1.tga"). Empty: the played game's own stays.
//
// ge:summary A game's weapons, ammunition, armour and health as rows its module lends the others
// ge:keywords lent-things lent-arsenal lends_things cr_items classic-remix weapon-row lent-arm
// ge:keywords lent-shot lent-ammo lent-armour lent-health module-licence title icon
// ge:skill classic shooter
// ge:test tests/shooters_edge_lent_remix_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

// How a weapon hits: a blade swung, rounds at once, a grenade thrown, a rocket, an arc held on a
// target, a stream of fire. A fire's `reach` is how far it goes, `spread` its width there as a
// share of that (near 0.22), `life_s` how long a flame burns (near 0.9), `damage` a touch's,
// `splash` what a burning body loses each half second, and `refire_s` between two flames (0.1 at
// most).
enum class LentShot : uint8_t { blade, rounds, grenade, rocket, arc, flame };

// A grenade is thrown up so fast unless its row says otherwise, units a second.
inline constexpr float kLentRise = 200;

struct LentArm {
  std::string_view name;
  LentShot shot = LentShot::blade;
  // Its number in its own game, by which its hits are told (told_shot.hpp); 0: they are told as the
  // played game's own.
  int32_t told = 0;
  std::string_view ammo = {};  // a `LentAmmo`'s name; empty: it spends none
  int32_t cost = 0;            // ammunition a shot
  float refire_s = 0;          // between shots while the trigger is held
  int32_t count = 1;           // rounds a shot
  float damage = 0;            // each round's, the blade's, a rocket's hit, a touch of the arc
  float spread = 0;            // rounds: how far aside at most, a share of the way flown
  float reach = 0;             // units: a blade's, a round's, the arc's
  float speed = 0;             // units a second along the aim: a grenade's, a rocket's
  float rise = kLentRise;      // units a second up besides: a grenade's
  float life_s = 0;   // how long it flies; a grenade's fuse; a blade's, from the swing to its hit
  float splash = 0;   // a blast's points at its middle; an arc's, a cell let go under water
  int32_t holds = 0;  // ammunition that comes with one found
  std::string_view held = {};     // the model in the hand
  std::string_view lies = {};     // the model it lies on a map as
  std::string_view missile = {};  // the model that flies
  std::string_view fire_sound = {};
  std::string_view land_sound = {};   // where it lands: a blade on a wall, a grenade's bounce
  std::string_view blast_sound = {};  // its blast
  std::string_view title = {};        // its name as a player reads it
  std::string_view icon = {};         // its picture's file
};

struct LentAmmo {
  std::string_view name;
  std::string_view model;
  int32_t box = 0;   // in one box
  int32_t most = 0;  // carried
  std::string_view title = {};
  std::string_view icon = {};
};

// Armour of one count: each piece adds its points onto what is worn.
struct LentArmour {
  std::string_view name;
  std::string_view model;
  std::string_view sound;
  int32_t points = 0;
  int32_t most = 0;  // worn at most
  float takes = 0;   // the share of a blow it takes
  std::string_view title = {};
  std::string_view icon = {};
};

struct LentHealth {
  std::string_view name;
  std::string_view model;
  std::string_view sound;
  int32_t points = 0;
  int32_t limit = 0;  // the health it may take a player to
  std::string_view title = {};
  std::string_view icon = {};
};

struct LentThings {
  std::span<const LentArm> arms;
  std::span<const LentAmmo> ammo;
  std::span<const LentArmour> armour;
  std::span<const LentHealth> health;
  std::string_view weapon_sound = {};  // a weapon picked up
  std::string_view ammo_sound = {};    // a box picked up
  int32_t lift = 0;  // how far above the floor its things' models have their origin, units
};

// The row of `rows` named `name`, or null.
template <class Row>
constexpr const Row* lent_named(std::span<const Row> rows, std::string_view name) {
  for (const Row& r : rows)
    if (r.name == name) return &r;
  return nullptr;
}

}  // namespace ge::classic
