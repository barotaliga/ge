// QUAKE III ARENA'S BOT WEAPONS: what a bot knows of each weapon and what it fires, read from the
// weapon list, and the weapon it fights with by its weapon weights, as the original bots choose.
//
// - **The weapon list** is data, never a table in the code (`weapons.c` by default, or any list a
//   game hands over, so a remix hands its own weapons): `weaponinfo` records by weapon number (0 to
//   31) with a name, the inventory slots of the weapon and its ammunition, the spread, speed and
//   offsets of its shots, and the name of what it fires; `projectileinfo` records by name with
//   damage, splash radius, gravity, bounce and push. A weapon without a name or a projectile, a
//   projectile no record names, or a number out of range refuses the whole list.
// - **Choosing**: every weapon in the list is weighed by the bot's weapon weights (by the weapon's
//   name), decided, for what the bot holds; the heaviest above 0 is the one to fight with (0 when
//   none weighs anything).
//
// ge:summary Quake III Arena's bot weapons: the weapon list as data, the best weapon to fight with
// ge:keywords q3 bot-weapons weapon-config weapons-c weaponinfo projectileinfo best-fight-weapon
// ge:keywords q3_bot_read_weapons q3_bot_best_weapon remix-weapons
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/q3/server/q3_bot_weights.hpp"
#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

// A projectile's damage kind: a shot that splashes (the weapon list's bit).
inline constexpr int32_t kQ3BotSplashes = 2;

struct Q3BotProjectile {
  std::string name, model;
  int32_t flags = 0, damage = 0, sight_damage = 0, damage_kind = 0, health_gain = 0;
  float gravity = 0, radius = 0, push = 0, fuse = 0, bounce = 0, bounce_loss = 0, bounce_stop = 0;
};

struct Q3BotWeapon {
  bool valid = false;
  int32_t number = 0;
  std::string name, model, projectile;
  int32_t level = 0, slot = 0, flags = 0, shots = 0, ammo_per_shot = 0, ammo_slot = 0;
  float spread_across = 0, spread_up = 0, speed = 0, acceleration = 0, extra_up = 0;
  sh::Vec3f recoil, offset, angle_offset;
  float raise = 0, reload = 0, spin_up = 0, spin_down = 0;  // seconds
  Q3BotProjectile fired;
};

// The weapon list: weapons by number.
struct Q3BotWeaponList {
  std::vector<Q3BotWeapon> weapons;
};

// The weapon list of `file` (numbers below `most_weapons`, at most `most_projectiles` projectiles)
// read through `open`; false with a note when it can't be read or refuses.
bool q3_bot_read_weapons(const Q3ScriptOpen& open, const std::string& file, Q3BotWeaponList& out,
                         std::vector<std::string>& notes, int32_t most_weapons = 32,
                         int32_t most_projectiles = 32);
// Weapon `n` of the list, null when `n` is not a weapon number of it (0 is none).
const Q3BotWeapon* q3_bot_weapon(const Q3BotWeaponList& list, int32_t n);

struct Q3BotWeaponState {
  std::shared_ptr<Q3BotWeights> weights;
  std::vector<int32_t> weight_of;  // per weapon number, -1: none
};

// The bot's weapon weights read from `file` and tied to the list by name; false when they can't
// be read.
bool q3_bot_weapon_weights(Q3BotWeaponState& ws, Q3BotWeightBook& book, const Q3BotWeaponList& list,
                           const std::string& file);
// The weapon to fight with for `inventory`: its number, 0 when none weighs anything.
int32_t q3_bot_best_weapon(const Q3BotWeaponState& ws, const Q3BotWeaponList& list,
                           std::span<const int32_t> inventory);

}  // namespace shooters_edge::server
