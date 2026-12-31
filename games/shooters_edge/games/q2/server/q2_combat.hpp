// QUAKE II'S WEAPONS AND DAMAGE AS DATA: every weapon a player holds (its rows, `kSqWeapons`, in
// games/q2/defs/q2_weapon_table.hpp), the hand that steps a weapon's frames once a rules frame
// (`SqHand`, `sq_hand_step`), the best weapon with ammo, and how a blow is shared between armour
// and health
// (`sq_armour_save`, `sq_knockback`). The runner (q2_fight.cpp) makes the shots the step asks
// for, moves the missiles and deals the damage; this file only says what a weapon is and when it
// fires, so it is tested without a map.
//
// The numbers (frames, damage, spreads, speeds) are the clean-room notes' (docs/goals/M18v.md,
// M18v7b); the words a player reads are our own.
//
// - **The step** runs once a rules frame (100 ms) through activating, ready, firing and
//   dropping. Ready with attack and enough ammo fires from the first fire frame in the same step;
//   without, a click (at most once a second) and the best weapon with ammo is chosen. A firing
//   weapon is ready again a step after its last fire frame, so its period is (last fire frame −
//   last activate frame + 1) steps.
// - **Held fire**: the machinegun alternates frames 4 and 5 while attack is held; the chaingun
//   loops 15 to 21 (1, 2, then 3 bullets a step) and stops early at 14 on release; the
//   hyperblaster loops 12 back to 6.
// - **The hand grenade** steps 1 to 15: its fuse (3.2 s) is lit at 11, which holds while attack is
//   held; let go, it is thrown at 400 + (3 − fuse left) × 400 / 3 units/s (400 to 800), and held
//   to the fuse's end it explodes in the hand. Frame 15 waits for the fuse to end; 16 is ready.
// - **Armour** saves the share of a blow (the energy share for energy hits), rounded up, at most
//   its count; **knockback** pushes by 500 × knockback / mass (1600 when a player hits himself).
//
// ge:summary Quake II's weapons as data: the frames, the hand's step, the best weapon, armour
// ge:keywords q2 weapons weapon-frames hand-step fire-frame period ammo-per-shot best-weapon
// ge:keywords armour-save knockback rocket-jump machinegun chaingun hyperblaster railgun bfg
// ge:skill shooter
// ge:test tests/shooters_edge_q2_combat_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_hand.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

// The model each shot flies as ("": none), in the server's model list while its shot flies.
inline constexpr const char* kSqShotModels[kSqShotKinds] = {"models/objects/laser/tris.md2",
                                                            "",
                                                            "",
                                                            "models/objects/grenade/tris.md2",
                                                            "models/objects/rocket/tris.md2",
                                                            "",
                                                            "sprites/s_bfg1.sp2",
                                                            "models/objects/grenade2/tris.md2",
                                                            "models/objects/boomrang/tris.md2",
                                                            "models/objects/blaser/tris.md2",
                                                            "sprites/s_photon.sp2",
                                                            "models/objects/rocket/tris.md2",
                                                            "models/objects/loogy/tris.md2",
                                                            "models/weapons/z_trap/tris.md2",
                                                            "models/proj/flechette/tris.md2",
                                                            "models/weapons/g_prox/tris.md2",
                                                            "models/weapons/g_tesla/tris.md2",
                                                            "models/proj/disintegrator/tris.md2",
                                                            "models/weapons/g_nuke/tris.md2",
                                                            "",
                                                            "",
                                                            "models/proj/laser2/tris.md2",
                                                            "models/items/defender/tris.md2",
                                                            "models/items/hunter/tris.md2",
                                                            "models/items/vengnce/tris.md2",
                                                            "models/weapons/grapple/hook/tris.md2",
                                                            "progs/spike.mdl",
                                                            "progs/s_spike.mdl",
                                                            "progs/grenade.mdl",
                                                            "progs/missile.mdl",
                                                            "models/ammo/grenade1.md3",
                                                            "models/ammo/rocket/rocket.md3",
                                                            "sprites/plasma1",
                                                            "models/weaphits/bfg.md3"};

// The pack each shot kind belongs to, by `SqShot` (its missile model registered only under it).
inline constexpr gc::Q2Pack kSqShotPacks[kSqShotKinds] = {
    gc::Q2Pack::base,        gc::Q2Pack::base,        gc::Q2Pack::base,
    gc::Q2Pack::base,        gc::Q2Pack::base,        gc::Q2Pack::base,
    gc::Q2Pack::base,        gc::Q2Pack::base,        gc::Q2Pack::reckoning,
    gc::Q2Pack::reckoning,   gc::Q2Pack::reckoning,   gc::Q2Pack::reckoning,
    gc::Q2Pack::reckoning,   gc::Q2Pack::reckoning,   gc::Q2Pack::ground_zero,
    gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero,
    gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero,
    gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero, gc::Q2Pack::ground_zero,
    gc::Q2Pack::ground_zero, gc::Q2Pack::ctf,         gc::Q2Pack::base,
    gc::Q2Pack::base,        gc::Q2Pack::base,        gc::Q2Pack::base,
    gc::Q2Pack::base,        gc::Q2Pack::base,        gc::Q2Pack::base,
    gc::Q2Pack::base};
// Whether shot kind `k` flies under `pack` with `worn`'s weapons held: another game's last, each
// registered only while its weapons are worn.
constexpr bool sq_shot_flies(int k, gc::Q2Pack pack, SqArsenal worn) {
  if (sq_quake_shot(SqShot(k))) return worn == SqArsenal::quake;
  if (sq_arena_shot(SqShot(k))) return worn == SqArsenal::arena;
  return gc::q2_pack_has(pack, kSqShotPacks[k]);
}
// Whether a weapon steps and throws as the hand grenade does (the grenades and the trap).
constexpr bool sq_thrown(int w) {
  return w == int(SqWeapon::hand_grenade) || w == int(SqWeapon::trap);
}
// Whether weapon `w` plays under `pack` (the base game's always, a pack's under it); with another
// game's weapons worn (`worn`), that game's alone.
constexpr bool sq_weapon_plays(int w, gc::Q2Pack pack, SqArsenal worn = SqArsenal::own) {
  if (w < 0 || w >= kSqWeaponCount) return false;
  if (kSqWeapons[w].arsenal != worn) return false;
  return worn != SqArsenal::own || gc::q2_pack_has(pack, kSqWeapons[w].pack);
}

// The hand grenade's fuse, s, lit at frame 11; its throw's speed runs from the least (let go at
// once) to the most (held 3 s), units/s.
inline constexpr double kSqGrenadeFuse = 3.2;
inline constexpr float kSqThrowLeast = 400, kSqThrowMost = 800;

// The weapon `item` (an item row) gives, or -1 when it gives none; `worn`: among that game's, by
// the item that stands for it (q2_quake_arms.hpp, q2_arena_arms.hpp).
inline int sq_weapon_of_item(int item, SqArsenal worn = SqArsenal::own) {
  if (item < 0 || item >= kSqItemCount) return -1;
  for (int w = 0; w < kSqWeaponCount; w++)
    if (kSqWeapons[w].arsenal == worn && kSqWeapons[w].item != nullptr &&
        std::string_view(kSqWeapons[w].item) == kSqItems[item].classname)
      return w;
  return -1;
}
// The weapon called `name` (its name, any case), or -1; `worn`: among that game's.
int sq_weapon_named(std::string_view name, SqArsenal worn = SqArsenal::own);

// The item a player calls `name` (its pickup name, any case), or -1.
int sq_item_named(std::string_view name);

// Whether `body` holds weapon `w` (the blaster always; Quake's axe and shotgun always when Quake's
// are worn, Quake III Arena's gauntlet and machinegun when its are, and none of these rules' own
// then).
bool sq_holds(const SqBody& body, int w);
// Whether `body` holds `w` and the ammo for a shot of it.
bool sq_can_fire(const SqBody& body, int w);
// The best weapon with ammo: railgun, hyperblaster, chaingun, machinegun, super shotgun (2 shells
// or more), shotgun, blaster; with Quake's worn: lightning gun, super nailgun, super shotgun,
// nailgun, shotgun, axe; with Quake III Arena's, the newest it can fire (q2_arena_arms.hpp).
int sq_best_weapon(const SqBody& body);

using SqHandState = gc::Q2HandState;

// The weapon in a player's hand and its view model's frame.
struct SqHand {
  int weapon = int(SqWeapon::blaster);
  int pending = -1;  // the weapon chosen next; -1 none
  SqHandState state = SqHandState::activating;
  int frame = 0;
  double click_at = -10;  // level time of the last no-ammo click
  int held_shots = 0;     // the machinegun's shots in a row (its climbing kick)
  double fuse_at = 0;     // the hand grenade's: level time its fuse ends; 0 not lit
  float throw_speed = 0;  // Ground Zero's tesla: the speed of the throw this step asks for
  int swing = 0;          // Ground Zero's chainfist: the swing played last (0 A, 1 B, 2 C)
};

// What a step asks of the runner.
struct SqStep {
  int shots = 0;         // shots of the hand's weapon to make this step (ammo already taken)
  bool click = false;    // the no-ammo click
  bool changed = false;  // the weapon in hand changed (its view model)
  // The hand grenade's: its fuse lit (the ticking), and a shot's throw speed and fuse left (a shot
  // with no speed is the grenade held to the end of its fuse: it explodes in the hand).
  bool lit = false;
  float throw_speed = 0;
  double fuse_left = 0;
};

// The grapple's hand while its hook is out: held on the last frame of its throw as long as attack
// is, and at rest once it is let go. True: that was its step.
bool sq_hook_hand(SqHand& hand, bool attack);

// Steps the hand once (`attack` held this frame, `now` the level time); ammo is taken from `body`
// for each shot it asks for. `infinite`: shots take no ammo. `swap`: the frames a lower or a raise
// advances a step (g_swap_speed; 1 the classic pace). `idle_draw`: whether a ready hand rests on
// an idle pause frame (`ge::classic::q2_idle_step`); the server's is `q2_pause_draw` of the frame
// and the slot, a window predicting ahead of it always rests and waits for the server's frame.
SqStep sq_hand_step(SqHand& hand, SqBody& body, bool attack, double now, bool infinite = false,
                    int swap = 1, uint32_t idle_draw = ge::classic::kQ2PauseRests);

// The packs' weapons' idle pause frames, in SqWeapon order from the ion ripper (porting notes
// q2-reckoning-rules.md, gz-weapons.md). The ion ripper's 36 is its last idle frame, so it never
// holds; the trap rests on 48 before its wrap, as the hand grenade it steps like.
inline constexpr ge::classic::Q2ArmPauses kSqPackPauses[] = {
    {{36, 0, 0, 0}},           // ion ripper
    {{29, 42, 55, 0}},         // phalanx
    {{29, 34, 39, 48}, true},  // trap
    {{0, 0, 0, 0}},            // chainfist
    {{18, 28, 0, 0}},          // ETF rifle
    {{34, 51, 59, 0}},         // prox launcher
    {{35, 0, 0, 0}},           // plasma beam
    {{14, 19, 23, 0}},         // disruptor
    {{21, 0, 0, 0}},           // tesla
    {{10, 18, 27, 0}},         // grapple
};
inline constexpr int kSqPackPauseCount =
    static_cast<int>(sizeof(kSqPackPauses) / sizeof(kSqPackPauses[0]));

// The idle run's pause frames of weapon `w`: the base game's own and the packs' (none for Quake's).
constexpr const ge::classic::Q2ArmPauses& sq_pauses(int w) {
  if (w >= 0 && w < ge::classic::kQ2ArmCount) return ge::classic::kQ2ArmPauses[w];
  const int pack = w - ge::classic::kQ2ArmCount;
  return pack >= 0 && pack < kSqPackPauseCount ? kSqPackPauses[pack] : ge::classic::kQ2NoPauses;
}
static_assert(int(SqWeapon::ion_ripper) == ge::classic::kQ2ArmCount &&
                  int(SqWeapon::grapple) == ge::classic::kQ2ArmCount + kSqPackPauseCount - 1,
              "kSqPackPauses follows SqWeapon's pack rows");

// A match server's faster weapon switch (`g_fast_weap_switch`), before the hand's step: `mode` 1
// skips the lowering (the swap is this step's), 2 also the raising (ready the step after the swap);
// 0 leaves the classic pace.
void sq_hand_hasten(SqHand& hand, int mode);

// Chooses weapon `w` for the hand (when held and not already in hand); true when chosen.
bool sq_choose(SqHand& hand, const SqBody& body, int w);

// The muzzle flash value (games/q2/server/q2_flash.hpp) a shot of weapon `w` sends, `shots` the
// chain gun's bullets this frame; -1 for a weapon with none (the hand grenade). The server sends it
// and the client's weapon prediction plays it (games/q2/net/q2_weapon.hpp).
int sq_flash_value(int w, int shots);
// Whether flash `value` plays `sample` as its shot (a remixed weapon's own sound is sent as a sound
// instead).
bool sq_flash_plays(int value, const char* sample);

// THE HAND'S OWN SOUNDS, the server's and the joined window's prediction alike: the one-shots a
// step's frames make (the hand grenade's pin, the chaingun's spin up and down, the hyperblaster's
// wind-down, The Reckoning's trap cocked) and the loop the hand carries (the railgun's and the
// BFG's hum while held, the hyperblaster's and the chaingun's spin while firing, a lit hand
// grenade's fuse in the hand, a held trap's suck and the phalanx's hum).
struct SqHandSound {
  const char* sample;
  int channel;      // 0 any, 1 the weapon's
  int attenuation;  // the protocol's factor
};
inline constexpr int kSqHandSounds = 5;
inline constexpr SqHandSound kSqHandSound[kSqHandSounds] = {{"weapons/hgrena1b.wav", 1, 1},
                                                            {"weapons/chngnu1a.wav", 0, 2},
                                                            {"weapons/chngnd1a.wav", 0, 2},
                                                            {"weapons/hyprbd1a.wav", 0, 1},
                                                            {"weapons/trapcock.wav", 1, 1}};
// The one-shot (kSqHandSound's row) the step that took weapon `weapon`'s hand from frame `was`
// (firing or not) to `after` makes; -1 none. A weapon changed by the step makes none.
int sq_hand_sound(int weapon, int was, bool was_firing, const SqHand& after);
// The loop `h` carries (a sample's name), null none.
const char* sq_hand_loop(const SqHand& h);

// The armour's part of a blow of `damage` (taken off its count): the share (the energy share for
// an energy hit) × damage, rounded up, at most the count.
int sq_armour_save(SqBody& body, int damage, bool energy);

// The speed a blow adds along its (normalised) way: 500 × knockback / mass (at least 50), or 1600 ×
// when a player hits himself (the rocket jump).
float sq_knockback(int knockback, float mass, bool self);

// The entry of the segment `from`..`to` into the box `lo`..`hi`, 0..1, or -1 when it misses (0
// when it starts inside).
float sq_enter_box(ge::shooter::Vec3f from, ge::shooter::Vec3f to, ge::shooter::Vec3f lo,
                   ge::shooter::Vec3f hi);

}  // namespace shooters_edge::server
