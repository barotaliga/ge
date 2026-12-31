// QUAKE II'S ITEMS AS DATA: every pickable thing on its maps (armour, power armour, weapons,
// ammo, health, powerups, keys) as one row of `kSqItems` (games/q2/defs/q2_item_table.hpp), the
// player's body and inventory
// (`SqBody`), and the pickup rule each kind follows (`sq_pick_up`). The runner
// (q2_server.hpp) spawns an item from its class name, drops it to the floor, touches it with
// the players' boxes and hides it until its respawn; this file only says what an item is and
// what taking it does, so it is tested without a map.
//
// The numbers (amounts, carry limits, armour shares, respawn times) are the clean-room notes'
// (docs/goals/M18v.md, M18v7); the wording a pickup prints is our own.
//
// - **Ammo** is refused at the carry limit, else added up to it. A weapon is always taken: it adds
//   itself and its ammo's amount up to the limit; the grenades are both an ammo and a weapon.
// - **Health** is refused at the maximum unless the item goes past it (the small one, +2, and the
//   mega, +100, which then counts down to the maximum).
// - **Armour**: one worn at a time. With none, the new one's base; with one worn, the better
//   protection wins and the other's count is converted by the ratio of their shares, truncated,
//   held to the winner's maximum; a pickup that adds nothing is refused.
// - **Powerups**: refused when the skill's hold is full (2 held at skill 1, 1 at skill 2 or more).
// - **Keys** are always taken.
//
// ge:summary Quake II's items as data: the table, the body and inventory, the pickup rule
// ge:keywords q2 items pickup armour armor health ammo weapon powerup key carry-limit
// ge:keywords inventory respawn sq_item sq_pick_up item-table armour-share mega-health
// ge:skill shooter
// ge:test tests/shooters_edge_q2_items_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/q2/defs/q2_body.hpp"
#include "shooters_edge/games/q2/defs/q2_item_table.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

// The row of `classname` among the rows `pack` plays: the pack's own row first (one may replace a
// base item), then the base game's; -1 when it is no item there.
int sq_item(std::string_view classname, gc::Q2Pack pack = gc::Q2Pack::base);

// Quake II's own effect bit that turns an entity about its yaw on the client's clock, 100° a
// second (an item lying about).
inline constexpr int kSqTurnEffect = 1;
// The effect bits a player's powers send (a client wears them as a blue and a red shell), and the
// render bit that pulses an item's light where it lies.
inline constexpr int kSqQuadEffect = 32768, kSqInvulnerableEffect = 65536;
// Ground Zero's double damage shell.
inline constexpr int kSqDoubleEffect = 0x08000000;
inline constexpr int kSqGlowRender = 512;
// A beam's render bits (a laser's): drawn from the origin to the row's far end, seen through.
inline constexpr int kSqBeamRender = 128, kSqTranslucentRender = 32;
// The effect bit that keeps specks rising over a teleporter's pad.
inline constexpr int kSqTeleporterEffect = 131072;
// The effect bit of flies buzzing round a corpse.
inline constexpr int kSqFliesEffect = 16384;
// A rocket's trail and glow on a thing that is not a rocket (the viper's bomb).
inline constexpr int kSqRocketEffect = 16;
// God mode's white shell: the colour-shell effect bit with the red, green and blue render bits.
inline constexpr int kSqColourShellEffect = 256, kSqGodShellRender = 1024 | 2048 | 4096;
// The red render bit alone: a red shell with the colour-shell effect.
inline constexpr int kSqRedShellRender = 1024;
// Power armour that has just taken a blow (for 0.2 s): a screen's green plate before its bearer
// (the effect bit), a shield's green shell (the colour shell with the green render bit).
inline constexpr int kSqPowerScreenEffect = 512, kSqShieldShellRender = 2048;
inline constexpr double kSqPowerFlashS = 0.2;
// The plate a power screen shows (the client draws it as a green shell).
inline constexpr const char* kSqPowerScreenModel = "models/items/armor/effect/tris.md2";
// Whether a power with `left` seconds still to run shows this server frame (10 a second): always
// while more than 3 s are left, then 4 frames on and 4 off.
inline bool sq_power_shown(double left) {
  if (left <= 0) return false;
  const int frames = static_cast<int>(left * 10);
  return frames > 30 || (frames & 4) != 0;
}
// Whether item `item` turns where it lies: armour, weapons, powerups, packs and keys, adrenaline
// and the ancient head; never ammo, the other health or the commander's head.
bool sq_turns(int item);

struct SqLent;

// A player's body and what he carries.
struct SqBody {
  int health = 100, max_health = 100;
  int counts[kSqItemCount] = {};     // how many of each item he holds (weapons, keys, powerups)
  int ammo[kSqAmmoKinds] = {};       // by `SqAmmo`
  int max_ammo[kSqAmmoKinds] = {};   // the carry limits
  SqArmour armour = SqArmour::none;  // the one worn
  int armour_count = 0;              // its points
  bool blaster = true;               // the starting weapon, always held
  // Another game's weapons worn (classic remix): they are held in place of these rules' own (of
  // Quake's the axe and the shotgun always, of Quake III Arena's the gauntlet and the machinegun),
  // and the items give that game's.
  SqArsenal worn = SqArsenal::own;
  bool ours = false;  // our own things in these rules' places (q2_own_arms.hpp), `worn` then own
  // Another game's lent things in these rules' places (q2_lent_arms.hpp), `worn` then own.
  const SqLent* lent = nullptr;
  double mega_until_drain = 0;  // level time a mega's count-down starts; 0 none
  int selected = 7;  // the selected item as the game's list numbers it (q2_bar.hpp); -1 none
  int cubes = 0;     // in coop, the bits of the power cubes taken (bit n: the level's cube n)
  int held = -1;  // carried to the next level: the weapon in his hand (`SqWeapon`); -1 the start's
};

// A fresh body: health 100 of 100, the blaster, the starting carry limits (`pack`'s ammo too).
SqBody sq_new_body(gc::Q2Pack pack = gc::Q2Pack::base);

// Takes item row `item` into `body` by its kind's rule (`skill` 0..3; adrenaline raises the
// maximum only outside `deathmatch`); true when it is taken (the item hides or goes), false when
// the rule refuses it. `now` is the level time (the mega's count-down starts 5 s after).
bool sq_pick_up(int item, SqBody& body, bool deathmatch, int skill, double now, int count = 0);

}  // namespace shooters_edge::server
