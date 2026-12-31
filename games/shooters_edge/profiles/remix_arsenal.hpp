// CLASSIC REMIX'S ARSENALS: a game's rules with another game's things (`cr_items`,
// docs/goals/M18u.md). A weapon swapped in is the other game's weapon whole: Quake II's weapons in
// Quake's rules fire by Quake II's own hand and shots (`q2_worn`,
// shooters_edge/games/q2/defs/q2_arms.hpp: frames, refire, damage, spreads, missiles, blasts, hits,
// sounds), on the ammunition of Quake's that stands for theirs. The map keeps its class names, so
// its items stand where they always have; each weapon's view model and pickup, and each armour's
// model and pickup sound, are the other game's.
//
// - **By role** (`kRemixArsenals`): the weapon in a slot takes the other game's weapon of the
//   same place, as the item table does (profiles/remix.hpp: the nail weapons the bullet ones, the
//   beam the rail), the three armours the other game's three, weakest first, and the ammunition
//   and health boxes the other game's of the same kind and size (`ItemLook`).
// - **The held set** (`RemixArsenal::held`): the view models by slot, which the window draws in
//   the hand in place of the game's own.
// - **The frames** (`HeldFrames`, `held_frames`): a view model of Quake II's runs every
//   animation in one file (up, firing, idle, down); the hand takes the first idle frame as its
//   rest and the firing frames as its shot.
// - **Built games only** (profiles/built_games.hpp): a row of two games is here only when both
//   are in the build (`SE_BUILT_<ID>`), so a build of one game carries no remix of another.
//
// ge:summary Classic remix's arsenals: a game's rules with another game's weapons, armour, sounds
// ge:keywords remix classic-remix cr_items remix-arsenal held-frames q2-weapons
// ge:keywords view-model pickup-model fire-sound by-role remix_arsenal held_frames
// ge:keywords cr_player remix_figure player-figure cr_physics remix_physics sv_physics
// ge:keywords movement-feel body-physics misc_explobox misc_deadsoldier dead-body set-piece
// ge:keywords remix_hits hit-set hit-rules remix_arms weapons-alone
// ge:skill shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_body.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#endif
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_arm_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#endif

namespace shooters_edge::profiles {

// How far above the floor Quake II's items stand: its items are measured from their middle,
// 15 units over the floor (profiles/remix.hpp's `kItemFeet`).
inline constexpr int32_t kQ2Lift = 15;

// Whether the remix rows of two games are in this build: both games are (SE_BUILT_<ID>).
#define SE_REMIX_Q1_Q2 (SE_BUILT_Q1 && SE_BUILT_Q2)
#define SE_REMIX_Q1_Q3 (SE_BUILT_Q1 && SE_BUILT_Q3)
#define SE_REMIX_Q2_Q3 (SE_BUILT_Q2 && SE_BUILT_Q3)
#define SE_REMIX_RTCW_Q1 (SE_BUILT_RTCW && SE_BUILT_Q1)
#define SE_REMIX_RTCW_Q2 (SE_BUILT_RTCW && SE_BUILT_Q2)
#define SE_REMIX_RTCW_Q3 (SE_BUILT_RTCW && SE_BUILT_Q3)
// How many rows a table holds: `per` for each pair of games built.
constexpr size_t remix_rows(size_t per, bool q1_q2, bool q1_q3, bool q2_q3) {
  return per * ((q1_q2 ? 1 : 0) + (q1_q3 ? 1 : 0) + (q2_q3 ? 1 : 0));
}

#if SE_BUILT_Q2

// A slot of the classic rules holding Quake II's weapon `id` whole: the rules fire it by Quake II's
// own hand and shots (shooters_edge/games/q2/defs/q2_arms.hpp: its frames, refire, damage, spreads,
// missiles, blasts, hits and sounds), spending `ammo` (Quake's kind that stands for Quake II's) a
// shot as Quake II does. The row's refire is the weapon's period for a reader (the hand keeps its
// own time); its pellets, damage, spread, reach, life and splash are the hand's, so the row leaves
// them 0.
constexpr WeaponRow q2_worn(int32_t slot, ge::classic::Q2ArmId id, Ammo ammo, std::string_view view,
                            std::string_view fire_sound, std::string_view missile,
                            std::string_view land_sound, std::string_view blast_sound,
                            std::string_view pickup, int32_t pickup_ammo) {
  const ge::classic::Q2Arm& a = ge::classic::q2_arm(id);
  const bool held = a.held != ge::classic::Q2Held::once;
  const float period =
      held ? 0.1f : static_cast<float>(a.frames.last_fire - a.frames.last_activate + 1) / 10.0f;
  // Quake II's own carry limit of the ammunition the slot's stands for (nails the bullets, cells
  // the slugs).
  const int32_t most = ammo == Ammo::shells    ? ge::classic::kQ2MostShells
                       : ammo == Ammo::nails   ? ge::classic::kQ2MostBullets
                       : ammo == Ammo::rockets ? ge::classic::kQ2MostRockets
                       : ammo == Ammo::cells   ? ge::classic::kQ2MostSlugs
                                               : 0;
  return {slot,       static_cast<Fire>(static_cast<int>(kFireQ2First) + static_cast<int>(id)),
          ammo,       a.per_shot,
          period,     0,
          0,          0,
          0,          0,
          0,          view,
          fire_sound, missile,
          land_sound, blast_sound,
          pickup,     pickup_ammo,
          most,       kQ2Lift};
}

#endif  // SE_BUILT_Q2: Quake II's weapons worn by the other games' rules

#if SE_REMIX_Q1_Q2

// Quake's eight slots as Quake II's weapons, whole: the axe's slot the blaster, the nailguns the
// machinegun and chaingun (on nails, standing for bullets), the lightning gun the railgun (on
// cells, standing for slugs).
inline constexpr WeaponRow kQ1AsQ2Weapons[] = {
    q2_worn(1, ge::classic::Q2ArmId::blaster, Ammo::none, "models/weapons/v_blast/tris.md2",
            "weapons/blastf1a.wav", "models/objects/laser/tris.md2", "-", "-", "-", 0),
    q2_worn(2, ge::classic::Q2ArmId::shotgun, Ammo::shells, "models/weapons/v_shotg/tris.md2",
            "weapons/shotgf1b.wav", "-", "-", "-", "-", 0),
    q2_worn(3, ge::classic::Q2ArmId::super_shotgun, Ammo::shells,
            "models/weapons/v_shotg2/tris.md2", "weapons/sshotf1b.wav", "-", "-", "-",
            "models/weapons/g_shotg2/tris.md2", 5),
    q2_worn(4, ge::classic::Q2ArmId::machinegun, Ammo::nails, "models/weapons/v_machn/tris.md2",
            "weapons/machgf1b.wav", "-", "-", "-", "models/weapons/g_machn/tris.md2", 30),
    q2_worn(5, ge::classic::Q2ArmId::chaingun, Ammo::nails, "models/weapons/v_chain/tris.md2",
            "weapons/machgf1b.wav", "-", "-", "-", "models/weapons/g_chain/tris.md2", 30),
    q2_worn(6, ge::classic::Q2ArmId::grenade_launcher, Ammo::rockets,
            "models/weapons/v_launch/tris.md2", "weapons/grenlf1a.wav",
            "models/objects/grenade/tris.md2", ge::classic::kQ2GrenadeBounce,
            ge::classic::kQ2GrenadeBoom, "models/weapons/g_launch/tris.md2", 5),
    q2_worn(7, ge::classic::Q2ArmId::rocket_launcher, Ammo::rockets,
            "models/weapons/v_rocket/tris.md2", "weapons/rocklf1a.wav",
            "models/objects/rocket/tris.md2", "-", ge::classic::kQ2RocketBoom,
            "models/weapons/g_rocket/tris.md2", 5),
    q2_worn(8, ge::classic::Q2ArmId::railgun, Ammo::cells, "models/weapons/v_rail/tris.md2",
            "weapons/railgf1a.wav", "-", "-", "-", "models/weapons/g_rail/tris.md2", 15),
};
// Its three armours as Quake II's jacket, combat and body armour, taken by Quake II's rule: each
// its own count, adding onto the one worn up to its most.
inline constexpr ArmourRow kQ1AsQ2Armour[] = {
    {1, ge::classic::kQ2Armours[1].normal, ge::classic::kQ2Armours[1].base, 0,
     "models/items/armor/jacket/tris.md2", "misc/ar1_pkup.wav", ge::classic::kQ2Armours[1].maximum,
     kQ2Lift},
    {2, ge::classic::kQ2Armours[2].normal, ge::classic::kQ2Armours[2].base, 0,
     "models/items/armor/combat/tris.md2", "misc/ar1_pkup.wav", ge::classic::kQ2Armours[2].maximum,
     kQ2Lift},
    {3, ge::classic::kQ2Armours[3].normal, ge::classic::kQ2Armours[3].base, 0,
     "models/items/armor/body/tris.md2", "misc/ar1_pkup.wav", ge::classic::kQ2Armours[3].maximum,
     kQ2Lift},
};
// Its ammunition and health as Quake II's: the nails the bullets, the cells the slugs, the
// small health the medium, the plain one the large, the mega health Quake II's own, each giving
// Quake II's own points.
inline constexpr ItemLook kQ1AsQ2Looks[] = {
    {"arsenal_ammo1", "models/items/ammo/shells/medium/tris.md2", "misc/am_pkup.wav", kQ2Lift,
     ge::classic::kQ2AmmoShells},
    {"arsenal_ammo2", "models/items/ammo/bullets/medium/tris.md2", "misc/am_pkup.wav", kQ2Lift,
     ge::classic::kQ2AmmoBullets},
    {"arsenal_ammo3", "models/items/ammo/rockets/medium/tris.md2", "misc/am_pkup.wav", kQ2Lift,
     ge::classic::kQ2AmmoRockets},
    {"arsenal_ammo4", "models/items/ammo/slugs/medium/tris.md2", "misc/am_pkup.wav", kQ2Lift,
     ge::classic::kQ2AmmoSlugs},
    {"arsenal_health1", "models/items/healing/medium/tris.md2", "items/n_health.wav", kQ2Lift,
     ge::classic::kQ2HealthMedium},
    {"arsenal_health2", "models/items/healing/large/tris.md2", "items/l_health.wav", kQ2Lift,
     ge::classic::kQ2HealthLarge},
    {"arsenal_health3", "models/items/mega_h/tris.md2", "items/m_health.wav", kQ2Lift,
     ge::classic::kQ2HealthMega},
    // The artifacts Quake II has: the quad, the pentagram as the invulnerability, the suit as the
    // environment suit (Quake II has no ring), each with Quake II's own pickup sound; its artifacts
    // stand 15 over the floor, Quake's 24.
    {"arsenal_power1", "models/items/quaddama/tris.md2", "items/pkup.wav", kQ2Lift - 24},
    {"arsenal_power2", "models/items/invulner/tris.md2", "items/pkup.wav", kQ2Lift - 24},
    {"arsenal_power4", "models/items/enviro/tris.md2", "items/pkup.wav", kQ2Lift - 24},
};
// The view models by slot, 1..8.
inline constexpr std::string_view kQ1AsQ2Held[] = {
    "models/weapons/v_blast/tris.md2",  "models/weapons/v_shotg/tris.md2",
    "models/weapons/v_shotg2/tris.md2", "models/weapons/v_machn/tris.md2",
    "models/weapons/v_chain/tris.md2",  "models/weapons/v_launch/tris.md2",
    "models/weapons/v_rocket/tris.md2", "models/weapons/v_rail/tris.md2"};
#endif  // SE_REMIX_Q1_Q2

#if SE_REMIX_Q1_Q3

// A slot of the classic rules holding Quake III Arena's weapon `weapon` whole: the rules fire it
// by its own clock, shot and missile (shooters_edge/games/q3/defs/q3_arms.hpp) and land it by Quake
// III Arena's hit set, spending one of `ammo` (Quake's kind that stands for its own) a shot. The
// row's refire is the weapon's clock; its damage, spread, reach, life and splash are the weapon's
// own numbers, so the row leaves them 0. It carries up to Quake III Arena's 200.
inline constexpr int32_t kQ3MostAmmo = 200;
// How far above the floor Quake III Arena's items stand: they are measured from their middle, 15
// units over the floor, as Quake II's are.
inline constexpr int32_t kQ3Lift = 15;
constexpr WeaponRow q3_worn(int32_t slot, int32_t weapon, Ammo ammo, std::string_view model,
                            std::string_view missile, int32_t pickup_ammo) {
  const ge::classic::Q3Arm& a = ge::classic::q3_arm(weapon);
  const std::string_view none = "-";
  const bool thrown = weapon == ge::classic::kQ3GrenadeLauncher;
  const bool blasts = a.shot == ge::classic::Q3Shot::missile;
  return {slot,
          static_cast<Fire>(static_cast<int>(kFireQ3First) + weapon - ge::classic::kQ3Gauntlet),
          ammo,
          ammo == Ammo::none ? 0 : 1,
          static_cast<float>(a.refire_ms) / 1000.0f,
          0,
          0,
          0,
          0,
          0,
          0,
          model,
          ge::classic::kQ3ArmFireSounds[weapon],
          missile,
          thrown ? std::string_view(ge::classic::kQ3GrenadeBounce) : none,
          blasts ? std::string_view(ge::classic::kQ3BlastSound) : none,
          pickup_ammo > 0 ? model : none,
          pickup_ammo,
          ammo == Ammo::none ? 0 : kQ3MostAmmo,
          kQ3Lift};
}

// Quake's eight slots as Quake III Arena's weapons, whole: the axe's slot the gauntlet, the
// shotgun's the machinegun (a spawn's weapon in both, on shells standing for bullets), the super
// shotgun's the shotgun, the nailgun's the plasma gun (on nails), the super nailgun's the railgun
// and the lightning gun's the lightning gun (both on cells); the BFG has no slot. Each lying on
// a map comes with Quake III Arena's own amount.
inline constexpr WeaponRow kQ1AsQ3Weapons[] = {
    q3_worn(1, ge::classic::kQ3Gauntlet, Ammo::none, "models/weapons2/gauntlet/gauntlet.md3", "-",
            0),
    q3_worn(2, ge::classic::kQ3Machinegun, Ammo::shells,
            "models/weapons2/machinegun/machinegun.md3", "-", 0),
    q3_worn(3, ge::classic::kQ3Shotgun, Ammo::shells, "models/weapons2/shotgun/shotgun.md3", "-",
            10),
    q3_worn(4, ge::classic::kQ3PlasmaGun, Ammo::nails, "models/weapons2/plasma/plasma.md3",
            ge::classic::kQ3PlasmaGlow, 50),
    q3_worn(5, ge::classic::kQ3Railgun, Ammo::cells, "models/weapons2/railgun/railgun.md3", "-",
            10),
    q3_worn(6, ge::classic::kQ3GrenadeLauncher, Ammo::rockets,
            "models/weapons2/grenadel/grenadel.md3", "models/ammo/grenade1.md3", 10),
    q3_worn(7, ge::classic::kQ3RocketLauncher, Ammo::rockets, "models/weapons2/rocketl/rocketl.md3",
            "models/ammo/rocket/rocket.md3", 10),
    q3_worn(8, ge::classic::kQ3LightningGun, Ammo::cells, "models/weapons2/lightning/lightning.md3",
            "-", 100),
};
// The view models by slot, 1..8.
inline constexpr std::string_view kQ1AsQ3Held[] = {
    "models/weapons2/gauntlet/gauntlet.md3", "models/weapons2/machinegun/machinegun.md3",
    "models/weapons2/shotgun/shotgun.md3",   "models/weapons2/plasma/plasma.md3",
    "models/weapons2/railgun/railgun.md3",   "models/weapons2/grenadel/grenadel.md3",
    "models/weapons2/rocketl/rocketl.md3",   "models/weapons2/lightning/lightning.md3"};
// Quake III Arena's power-ups against Quake's artifacts, which stand 24 units over the floor.
inline constexpr int32_t kQ3PowerLift = kQ3Lift - 24;
// Its three armours as Quake III Arena's: the green and the yellow the yellow armour (50), the
// red the red (100), each taking 0.66 of a blow (`kQ3ArmourTakes`), taken by Quake III Arena's
// pooled rule: one count, each pickup adding onto it up to 200 (a negative most, `ArmourRow`).
inline constexpr ArmourRow kQ1AsQ3Armour[] = {
    {1, 0.66f, 50, 0, "models/powerups/armor/armor_yel.md3", "misc/ar2_pkup.wav", -200, kQ3Lift},
    {2, 0.66f, 50, 0, "models/powerups/armor/armor_yel.md3", "misc/ar2_pkup.wav", -200, kQ3Lift},
    {3, 0.66f, 100, 0, "models/powerups/armor/armor_red.md3", "misc/ar2_pkup.wav", -200, kQ3Lift},
};
// Its ammunition, health and artifacts as Quake III Arena's, each giving Quake III Arena's own
// amount (its item table, games/q3/defs/q3_items.cpp): the shells as the bullets (the machinegun is
// the spawn's weapon on them), the nails as the plasma gun's cells, the rockets as rockets, the
// cells as the railgun's slugs; the small health the 25, the plain one the 50, the mega health the
// mega; the quad, the pentagram and the suit as the quad damage and the battle suit, the ring as
// the invisibility, each with Quake III Arena's own pickup sound.
inline constexpr ItemLook kQ1AsQ3Looks[] = {
    {"arsenal_ammo1", "models/powerups/ammo/machinegunam.md3", "misc/am_pkup.wav", kQ3Lift, 50},
    {"arsenal_ammo2", "models/powerups/ammo/plasmaam.md3", "misc/am_pkup.wav", kQ3Lift, 30},
    {"arsenal_ammo3", "models/powerups/ammo/rocketam.md3", "misc/am_pkup.wav", kQ3Lift, 5},
    {"arsenal_ammo4", "models/powerups/ammo/railgunam.md3", "misc/am_pkup.wav", kQ3Lift, 10},
    {"arsenal_health1", "models/powerups/health/medium_cross.md3", "items/n_health.wav", kQ3Lift,
     25},
    {"arsenal_health2", "models/powerups/health/large_cross.md3", "items/l_health.wav", kQ3Lift,
     50},
    {"arsenal_health3", "models/powerups/health/mega_cross.md3", "items/m_health.wav", kQ3Lift,
     100},
    {"arsenal_power1", "models/powerups/instant/quad.md3", "items/quaddamage.wav", kQ3PowerLift},
    {"arsenal_power2", "models/powerups/instant/enviro.md3", "items/protect.wav", kQ3PowerLift},
    {"arsenal_power3", "models/powerups/instant/invis.md3", "items/invisibility.wav", kQ3PowerLift},
    {"arsenal_power4", "models/powerups/instant/enviro.md3", "items/protect.wav", kQ3PowerLift},
};
#endif  // SE_REMIX_Q1_Q3

struct RemixArsenal {
  std::string_view played;  // the content profile id whose rules play
  std::string_view items;   // the content profile id whose things they wear
  Arsenal arsenal;
  std::span<const std::string_view> held;  // the view models by slot, 1 first
  bool by_row = false;  // its rows say a weapon's whole shot (`arsenal_by_row`: lent_remix.hpp)
};

inline constexpr std::array<RemixArsenal, remix_rows(1, SE_REMIX_Q1_Q2, SE_REMIX_Q1_Q3, false)>
    kRemixArsenals{
#if SE_REMIX_Q1_Q2
        RemixArsenal{
            "q1",
            "q2",
            {kQ1AsQ2Weapons, kQ1AsQ2Armour, kQ1AsQ2Looks, "misc/w_pkup.wav", "items/respawn1.wav"},
            kQ1AsQ2Held},
#endif
#if SE_REMIX_Q1_Q3
        RemixArsenal{
            "q1",
            "q3",
            {kQ1AsQ3Weapons, kQ1AsQ3Armour, kQ1AsQ3Looks, "misc/w_pkup.wav", "items/respawn1.wav"},
            kQ1AsQ3Held},
#endif
    };

// The arsenal `played`'s rules wear with `items`'s things, or null (the same game, or no row).
constexpr const RemixArsenal* remix_arsenal(std::string_view played, std::string_view items) {
  if (played == items) return nullptr;
  for (const RemixArsenal& r : kRemixArsenals)
    if (r.played == played && r.items == items) return &r;
  return nullptr;
}

// THE HIT SET that goes with the weapons (genres/shooter/hit_rules.hpp): `played`'s rules fire
// `items`'s weapons by `items`'s own rules for landing a shot and a blast on a body, wherever one
// game's weapons are fired whole in another's rules; else, and for its own weapons, the played
// game's own. Null for a game with no set.
constexpr const ge::shooter::HitRules* remix_hits(std::string_view played, std::string_view items);

// A THING RENAMED (`Look`): a rules engine of our own that names its models and sounds in code
// (Quake II's) wears another game's by name: each name the rules register is sent to the
// players as `to`, an entity drawn with that model takes `skin`, and is drawn `offset` units from
// where the rules hold it (the other game measures its items from another point of their box),
// on `frames[f]` for each frame `f` of `from` (empty: the same frame).
struct Look {
  std::string_view from;
  std::string_view to;
  int32_t skin = 0;
  float offset[3] = {0, 0, 0};
  std::span<const uint8_t> frames = {};
};

// Quake II's body a map lays down (`misc_deadsoldier`'s six poses: on the back, on the face,
// headless on the back, curled up, headless sitting, run through) as Quake's player figure on
// the last frame of a death of its own: the flattest four for the bodies lying (deaths a, the
// axe's, c and d: under 16 units high), the least flat for the one sitting (e), a's for the last.
inline constexpr uint8_t kQ1BodyPoses[] = {60, 49, 84, 93, 102, 60};

// Where Quake's items stand against Quake II's: Quake II's lie 15 units over the
// floor, the classic weapons and armour on it, its boxes from their corner, its artifacts 24 over.
inline constexpr float kOnFloor = -kQ2Lift;
inline constexpr float kArtifact = 24 - kQ2Lift;

// Quake II's rules in Quake's things, by role as the item table maps the items
// (profiles/remix.hpp): the weapons on the floor (the shotgun the double-barrelled one, the
// machinegun and chaingun the nailguns, the hyperblaster, railgun and BFG the lightning gun), the
// armour, the boxes and packs by kind and size, the artifacts, what the monsters' missiles look
// and sound like, the pickups' sounds. The weapons in the hand are not renamed: Quake's own eight
// are fired whole (games/q2/server/q2_quake_arms.hpp), their models and sounds their own. The map's
// set pieces are Quake's where Quake has one: the exploding box, the bodies a map lays down.
#if SE_REMIX_Q1_Q2
inline constexpr Look kQ2AsQ1[] = {
    // On the floor.
    {"models/weapons/g_shotg/tris.md2", "progs/g_shot.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_shotg2/tris.md2", "progs/g_shot.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_machn/tris.md2", "progs/g_nail.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_chain/tris.md2", "progs/g_nail2.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_launch/tris.md2", "progs/g_rock.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_rocket/tris.md2", "progs/g_rock2.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_hyperb/tris.md2", "progs/g_light.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_rail/tris.md2", "progs/g_light.mdl", 0, {0, 0, kOnFloor}},
    {"models/weapons/g_bfg/tris.md2", "progs/g_light.mdl", 0, {0, 0, kOnFloor}},
    {"models/items/armor/jacket/tris.md2", "progs/armor.mdl", 0, {0, 0, kOnFloor}},
    {"models/items/armor/combat/tris.md2", "progs/armor.mdl", 1, {0, 0, kOnFloor}},
    {"models/items/armor/body/tris.md2", "progs/armor.mdl", 2, {0, 0, kOnFloor}},
    {"models/items/ammo/shells/medium/tris.md2", "maps/b_shell0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/ammo/bullets/medium/tris.md2", "maps/b_nail0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/ammo/grenades/medium/tris.md2", "maps/b_rock0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/ammo/rockets/medium/tris.md2", "maps/b_rock0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/ammo/cells/medium/tris.md2", "maps/b_batt0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/ammo/slugs/medium/tris.md2", "maps/b_batt0.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/healing/stimpack/tris.md2", "maps/b_bh10.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/healing/medium/tris.md2", "maps/b_bh10.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/healing/large/tris.md2", "maps/b_bh25.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/mega_h/tris.md2", "maps/b_bh100.bsp", 0, {-16, -16, kOnFloor}},
    {"models/items/quaddama/tris.md2", "progs/quaddama.mdl", 0, {0, 0, kArtifact}},
    {"models/items/invulner/tris.md2", "progs/invulner.mdl", 0, {0, 0, kArtifact}},
    {"models/items/enviro/tris.md2", "progs/suit.mdl", 0, {0, 0, kArtifact}},
    // Set pieces: the box from its corner, the body from its middle (Quake II's from the floor).
    {"models/objects/barrels/tris.md2", "maps/b_explob.bsp", 0, {-16, -16, 0}},
    {"models/deadbods/dude/tris.md2", "progs/player.mdl", 0, {0, 0, 24}, kQ1BodyPoses},
    // In flight.
    {"models/objects/rocket/tris.md2", "progs/missile.mdl"},
    {"models/objects/grenade/tris.md2", "progs/grenade.mdl"},
    {"models/objects/laser/tris.md2", "progs/laser.mdl"},
    // Heard.
    {"weapons/rocklx1a.wav", "weapons/r_exp3.wav"},
    {"weapons/grenlx1a.wav", "weapons/r_exp3.wav"},
    {"weapons/grenlb1b.wav", "weapons/bounce.wav"},
    {"misc/w_pkup.wav", "weapons/pkup.wav"},
    {"misc/am_pkup.wav", "weapons/lock4.wav"},
    {"misc/ar1_pkup.wav", "items/armor1.wav"},
    {"misc/ar2_pkup.wav", "items/armor1.wav"},
    {"items/s_health.wav", "items/r_item1.wav"},
    {"items/n_health.wav", "items/r_item1.wav"},
    {"items/l_health.wav", "items/health1.wav"},
    {"items/m_health.wav", "items/r_item2.wav"},
    {"items/respawn1.wav", "items/itembk2.wav"},
};
#endif  // SE_REMIX_Q1_Q2

// Quake II's rules in Quake III Arena's things (`RemixArms::looks`): the weapons are Quake III
// Arena's own, fired whole (games/q2/server/q2_arena_arms.hpp); the rest of what lies on a map
// wears Quake III Arena's model of the same role (games/q3/defs/q3_item_roles.hpp): the jacket and
// combat armour the yellow armour, the body armour the red, the shard the shard; the stimpack the 5
// health, the medium and large health the 25 and the 50, the mega health the mega; each ammunition
// box the one of the weapon it feeds (the cells the plasma gun's); the quad, the invulnerability
// and the environment suit the quad damage and the battle suit. Both games measure their items from
// their middle, 15 units over the floor, so none moves; the amounts stay Quake II's rules'.
#if SE_REMIX_Q2_Q3
inline constexpr Look kQ2AsQ3[] = {
    {"models/items/armor/shard/tris.md2", "models/powerups/armor/shard.md3"},
    {"models/items/armor/jacket/tris.md2", "models/powerups/armor/armor_yel.md3"},
    {"models/items/armor/combat/tris.md2", "models/powerups/armor/armor_yel.md3"},
    {"models/items/armor/body/tris.md2", "models/powerups/armor/armor_red.md3"},
    {"models/items/healing/stimpack/tris.md2", "models/powerups/health/small_cross.md3"},
    {"models/items/healing/medium/tris.md2", "models/powerups/health/medium_cross.md3"},
    {"models/items/healing/large/tris.md2", "models/powerups/health/large_cross.md3"},
    {"models/items/mega_h/tris.md2", "models/powerups/health/mega_cross.md3"},
    {"models/items/ammo/shells/medium/tris.md2", "models/powerups/ammo/shotgunam.md3"},
    {"models/items/ammo/bullets/medium/tris.md2", "models/powerups/ammo/machinegunam.md3"},
    {"models/items/ammo/grenades/medium/tris.md2", "models/powerups/ammo/grenadeam.md3"},
    {"models/items/ammo/rockets/medium/tris.md2", "models/powerups/ammo/rocketam.md3"},
    {"models/items/ammo/cells/medium/tris.md2", "models/powerups/ammo/plasmaam.md3"},
    {"models/items/ammo/slugs/medium/tris.md2", "models/powerups/ammo/railgunam.md3"},
    {"models/items/quaddama/tris.md2", "models/powerups/instant/quad.md3"},
    {"models/items/invulner/tris.md2", "models/powerups/instant/enviro.md3"},
    {"models/items/enviro/tris.md2", "models/powerups/instant/enviro.md3"},
};
#endif  // SE_REMIX_Q2_Q3

struct RemixLooks {
  std::string_view played;  // the content profile id whose rules play
  std::string_view items;   // the content profile id whose things they wear
  std::span<const Look> looks;
};

inline constexpr std::array<RemixLooks, remix_rows(1, SE_REMIX_Q1_Q2, false, false)> kRemixLooks{
#if SE_REMIX_Q1_Q2
    RemixLooks{"q2", "q1", kQ2AsQ1},
#endif
};

// The renames `played`'s rules wear with `items`'s things, or null (the same game, or no row).
constexpr const RemixLooks* remix_looks(std::string_view played, std::string_view items) {
  if (played == items) return nullptr;
  for (const RemixLooks& r : kRemixLooks)
    if (r.played == played && r.items == items) return &r;
  return nullptr;
}

// THE WEAPONS WHOLE ON THE GAME'S OWN BAR: the played game's own rules fire `items`'s weapons whole
// (its `sv_wear`) and keep their own status bar and held set's order: Quake II's rules with Quake
// III Arena's nine (games/q2/server/q2_arena_arms.hpp), the rest of what lies on a map renamed to
// Quake III Arena's (`looks`, `kQ2AsQ3`), its amounts Quake II's; Quake III Arena's rules with
// Quake's eight or eight of Quake II's in its own slots (games/q3/server/q3_worn_arms.hpp); Return
// to Castle Wolfenstein's with any of the three's shots out of its own guns.
struct RemixArms {
  std::string_view played;           // the content profile id whose rules play
  std::string_view items;            // the content profile id whose weapons they fire
  std::span<const Look> looks = {};  // what else the rules draw renamed (none: their own)
};
inline constexpr std::array<RemixArms,
                            remix_rows(2, false, false, SE_REMIX_Q2_Q3) +
                                remix_rows(1, false, SE_REMIX_Q1_Q3, false) +
                                remix_rows(1, SE_REMIX_RTCW_Q1, SE_REMIX_RTCW_Q2, SE_REMIX_RTCW_Q3)>
    kRemixArms{
#if SE_REMIX_Q2_Q3
        RemixArms{"q2", "q3", kQ2AsQ3}, RemixArms{"q3", "q2"},
#endif
#if SE_REMIX_Q1_Q3
        RemixArms{"q3", "q1"},
#endif
#if SE_REMIX_RTCW_Q1
        RemixArms{"rtcw", "q1"},
#endif
#if SE_REMIX_RTCW_Q2
        RemixArms{"rtcw", "q2"},
#endif
#if SE_REMIX_RTCW_Q3
        RemixArms{"rtcw", "q3"},
#endif
    };

// The weapons `played`'s rules fire as `items`'s with no renames, or null.
constexpr const RemixArms* remix_arms(std::string_view played, std::string_view items) {
  for (const RemixArms& r : kRemixArms)
    if (r.played == played && r.items == items) return &r;
  return nullptr;
}

constexpr const ge::shooter::HitRules* remix_hits(std::string_view played, std::string_view items) {
  bool whole = remix_arms(played, items) != nullptr;
  for (const RemixArsenal& r : kRemixArsenals) whole |= r.played == played && r.items == items;
  for (const RemixLooks& r : kRemixLooks) whole |= r.played == played && r.items == items;
  return ge::shooter::hit_set(whole ? items : played);
}

// The look `name` takes in `looks` (any case), or null when it keeps its own.
constexpr const Look* look_of(std::span<const Look> looks, std::string_view name) {
  for (const Look& l : looks) {
    if (l.from.size() != name.size()) continue;
    bool same = true;
    for (size_t i = 0; i < name.size() && same; i++) {
      const char a = l.from[i], b = name[i];
      same = (a >= 'A' && a <= 'Z' ? char(a + 32) : a) == (b >= 'A' && b <= 'Z' ? char(b + 32) : b);
    }
    if (same) return &l;
  }
  return nullptr;
}

// THE FIGURES (`cr_player`): the one figure every player is drawn as while the played game's
// players wear another game's. The window reads it as the folder `folder` under players/; `file`
// names where the worn game keeps it when that is not players/<folder>/ (Quake's own
// figure, which stands alone), its frames mapped from the played game's figure's by kind
// (classic/figure_frames.hpp).
struct RemixFigure {
  std::string_view played;  // the content profile id whose players are drawn
  std::string_view player;  // the content profile id whose figure they wear
  std::string_view folder;
  std::string_view file;  // "": players/<folder>/tris.*
  // The picture it wears where its model names none (players/<folder>/<skin>.pcx; "": its own).
  std::string_view skin;
};

// Quake III Arena's and Return to Castle Wolfenstein's players wear the others' one-piece figures
// (its window draws them, games/q3/client/q3_worn_figure.hpp); the others wear its default figure,
// its three parts joined into one (a `file` ending in a slash names the figure's folder:
// classic/figure_parts.hpp), and all three Return to Castle Wolfenstein's soldier, his body on
// bones baked the same way in the skin `skin` names (classic/figure_bones.hpp).
inline constexpr std::array<RemixFigure,
                            remix_rows(2, SE_REMIX_Q1_Q2, SE_REMIX_Q1_Q3, SE_REMIX_Q2_Q3) +
                                remix_rows(2, SE_REMIX_RTCW_Q1, SE_REMIX_RTCW_Q2, SE_REMIX_RTCW_Q3)>
    kRemixFigures{
#if SE_REMIX_Q1_Q2
        RemixFigure{"q1", "q2", "male", "", ""},
        RemixFigure{"q2", "q1", "q1", "progs/player.mdl", ""},
#endif
#if SE_REMIX_Q1_Q3
        RemixFigure{"q3", "q1", "q1", "progs/player.mdl", ""},
        RemixFigure{"q1", "q3", "sarge", "models/players/sarge/", ""},
#endif
#if SE_REMIX_Q2_Q3
        RemixFigure{"q3", "q2", "male", "", "grunt"},
        RemixFigure{"q2", "q3", "sarge", "models/players/sarge/", ""},
#endif
#if SE_REMIX_RTCW_Q1
        RemixFigure{"rtcw", "q1", "q1", "progs/player.mdl", ""},
        RemixFigure{"q1", "rtcw", "soldier", "models/players/multi/", "bluesoldier1"},
#endif
#if SE_REMIX_RTCW_Q2
        RemixFigure{"rtcw", "q2", "male", "", "grunt"},
        RemixFigure{"q2", "rtcw", "soldier", "models/players/multi/", "bluesoldier1"},
#endif
#if SE_REMIX_RTCW_Q3
        RemixFigure{"rtcw", "q3", "sarge", "models/players/sarge/", ""},
        RemixFigure{"q3", "rtcw", "soldier", "models/players/multi/", "bluesoldier1"},
#endif
    };

// The figure `played`'s players wear as `player`'s, or null (the same game, or no row).
constexpr const RemixFigure* remix_figure(std::string_view played, std::string_view player) {
  if (played == player) return nullptr;
  for (const RemixFigure& f : kRemixFigures)
    if (f.played == played && f.player == player) return &f;
  return nullptr;
}

// THE MOVES (`cr_physics`): the played game's players move and collide as another game's do.
// Each game's move keeps its own body (the step's order, the duck, the timers); what differs is
// set on it: the running speed, the ground's friction, how the air steers, the water, and the
// collision set under the body (shooter/collision_sets.hpp: the other game's slide, steps, ground
// check and trace rules). `lines` are the played game's server lines, set at once: Quake's
// rules' move told Quake II's (300 and 6, the air steered at 1 by the whole wish, the landing
// pause, `pm_collision 2`) or Quake III Arena's; Quake II's, Quake III Arena's and Return to Castle
// Wolfenstein's told another game's by `sv_physics` (`q2_feel_as`, `q3_physics_as`).
//
// Return to Castle Wolfenstein's numbers were read off the running game, its player's velocity
// frame by frame: a run of 256 on Quake III Arena's friction (6) and acceleration (10), the air
// steered at 1, a swim of 160 on water that brakes at 1 and pushes at 4, and jumps no closer than
// 0.85 s apart: on level ground a landing pause of 175 ms, which Quake's and Quake II's moves
// give as their own 144. Its sprint has no key in the others and is left out.
struct RemixPhysics {
  std::string_view played;   // the game whose rules play
  std::string_view physics;  // the game whose physics they take (it needs none of its content)
  std::span<const std::string_view> lines;
};

#if SE_REMIX_Q1_Q2
inline constexpr std::string_view kQ1PhysicsAsQ2[] = {
    "sv_maxspeed 300", "sv_friction 6",      "pm_airaccel 1",    "pm_airwish 0",
    "pm_landpause 1",  "sv_waterfriction 1", "pm_swimscale 0.5", "pm_waterjump 350",
    "pm_collision 2",  "set sv_falldamage 1"};
inline constexpr std::string_view kQ2PhysicsAsQ1[] = {"set sv_physics \"q1\""};
#endif
#if SE_REMIX_Q1_Q3
inline constexpr std::string_view kQ1PhysicsAsQ3[] = {
    "sv_maxspeed 320",    "sv_friction 6",        "pm_airaccel 1",    "pm_airwish 0",
    "sv_waterfriction 1", "sv_wateraccelerate 4", "pm_swimscale 0.5", "pm_waterjump 350",
    "pm_collision 3",     "set sv_falldamage 1"};
inline constexpr std::string_view kQ3PhysicsAsQ1[] = {"set sv_physics \"q1\""};
#endif
#if SE_REMIX_Q2_Q3
inline constexpr std::string_view kQ2PhysicsAsQ3[] = {"set sv_physics \"q3\""};
inline constexpr std::string_view kQ3PhysicsAsQ2[] = {"set sv_physics \"q2\""};
#endif
#if SE_REMIX_RTCW_Q1
inline constexpr std::string_view kRtcwPhysicsAsQ1[] = {"set sv_physics \"q1\""};
inline constexpr std::string_view kQ1PhysicsAsRtcw[] = {
    "sv_maxspeed 256",  "sv_friction 6",      "pm_airaccel 1",        "pm_airwish 0",
    "pm_landpause 1",   "sv_waterfriction 1", "sv_wateraccelerate 4", "pm_swimscale 0.625",
    "pm_waterjump 350", "pm_collision 3",     "set sv_falldamage 1"};
#endif
#if SE_REMIX_RTCW_Q2
inline constexpr std::string_view kRtcwPhysicsAsQ2[] = {"set sv_physics \"q2\""};
inline constexpr std::string_view kQ2PhysicsAsRtcw[] = {"set sv_physics \"rtcw\""};
#endif
#if SE_REMIX_RTCW_Q3
inline constexpr std::string_view kRtcwPhysicsAsQ3[] = {"set sv_physics \"q3\""};
inline constexpr std::string_view kQ3PhysicsAsRtcw[] = {"set sv_physics \"rtcw\""};
#endif

inline constexpr std::array<RemixPhysics,
                            remix_rows(2, SE_REMIX_Q1_Q2, SE_REMIX_Q1_Q3, SE_REMIX_Q2_Q3) +
                                remix_rows(2, SE_REMIX_RTCW_Q1, SE_REMIX_RTCW_Q2, SE_REMIX_RTCW_Q3)>
    kRemixPhysics{
#if SE_REMIX_Q1_Q2
        RemixPhysics{"q1", "q2", kQ1PhysicsAsQ2},     RemixPhysics{"q2", "q1", kQ2PhysicsAsQ1},
#endif
#if SE_REMIX_Q1_Q3
        RemixPhysics{"q1", "q3", kQ1PhysicsAsQ3},     RemixPhysics{"q3", "q1", kQ3PhysicsAsQ1},
#endif
#if SE_REMIX_Q2_Q3
        RemixPhysics{"q2", "q3", kQ2PhysicsAsQ3},     RemixPhysics{"q3", "q2", kQ3PhysicsAsQ2},
#endif
#if SE_REMIX_RTCW_Q1
        RemixPhysics{"rtcw", "q1", kRtcwPhysicsAsQ1}, RemixPhysics{"q1", "rtcw", kQ1PhysicsAsRtcw},
#endif
#if SE_REMIX_RTCW_Q2
        RemixPhysics{"rtcw", "q2", kRtcwPhysicsAsQ2}, RemixPhysics{"q2", "rtcw", kQ2PhysicsAsRtcw},
#endif
#if SE_REMIX_RTCW_Q3
        RemixPhysics{"rtcw", "q3", kRtcwPhysicsAsQ3}, RemixPhysics{"q3", "rtcw", kQ3PhysicsAsRtcw},
#endif
    };

// The game a physics id names, as a player reads it ("" for none).
constexpr std::string_view physics_game(std::string_view id) {
  return id == "q1"     ? "Quake"
         : id == "q2"   ? "Quake II"
         : id == "q3"   ? "Quake III Arena"
         : id == "rtcw" ? "Return to Castle Wolfenstein"
                        : "";
}

// The physics `played`'s rules take as `physics`'s, or null (the same game, or no row).
constexpr const RemixPhysics* remix_physics(std::string_view played, std::string_view physics) {
  if (played == physics) return nullptr;
  for (const RemixPhysics& m : kRemixPhysics)
    if (m.played == played && m.physics == physics) return &m;
  return nullptr;
}

// Quake's ground and air as Quake II's move takes them (`sv_physics q1`): its
// running speed, its friction, its air steered by the strafing rule in every mode, and no landing
// pause, so a hop chains on the landing; and Quake's collision set under the body (number 1).
#if SE_BUILT_Q2
using MoveFeel = ge::classic::Q2Feel;
#if SE_REMIX_Q1_Q2
inline constexpr MoveFeel kQ1Feel{320, 4, 10, false, 0.7f, 4, 310, false, true, 1, 0};
#endif
// Quake III Arena's as Quake II's move takes them (`sv_physics q3`): a run of 320 on the same
// friction, the air steered at 1 by the whole wish (the body's own rule with no air acceleration
// set), no landing pause and no fixed lift for a held jump under water; and Quake III Arena's
// collision set under the body (number 3).
#if SE_REMIX_Q2_Q3
inline constexpr MoveFeel kQ3FeelOnQ2{320, 6, 0, false, 0.5f, 1, 350, true, false, 3, 0};
#endif
// Return to Castle Wolfenstein's: slower than either, with the landing pause.
#if SE_REMIX_RTCW_Q2
inline constexpr MoveFeel kRtcwFeelOnQ2{256, 6, 0, true, 0.625f, 1, 350, true, false, 3, 0};
#endif

// The feel Quake II's move takes for `physics` (its `sv_physics`), or null: its own.
constexpr const MoveFeel* q2_feel_as(std::string_view physics) {
#if SE_REMIX_Q1_Q2
  if (physics == "q1") return &kQ1Feel;
#endif
#if SE_REMIX_Q2_Q3
  if (physics == "q3") return &kQ3FeelOnQ2;
#endif
#if SE_REMIX_RTCW_Q2
  if (physics == "rtcw") return &kRtcwFeelOnQ2;
#endif
  (void)physics;
  return nullptr;
}
#endif  // SE_BUILT_Q2

// Quake's and Quake II's as Quake III Arena's move takes them (its `sv_physics`): the feel, the
// running speed its players are given and the collision set under the body.
#if SE_BUILT_Q3
struct Q3Physics {
  ge::classic::Q3Feel feel;
  int32_t speed = 320;
  int collision = 0;  // shooter/collision_sets.hpp's number
};
#if SE_REMIX_Q1_Q3
inline constexpr Q3Physics kQ1PhysicsOnQ3{
    {4, 100, 10, 10, 30, 0.7f, 4, 310, 10, true, 0, 0}, 320, 1};
#endif
#if SE_REMIX_Q2_Q3
inline constexpr Q3Physics kQ2PhysicsOnQ3{
    {6, 100, 10, 1, 0, 0.5f, 1, 350, 10, true, 144, 200}, 300, 2};
#endif
#if SE_REMIX_RTCW_Q3
inline constexpr Q3Physics kRtcwPhysicsOnQ3{
    {6, 100, 10, 1, 0, 0.625f, 1, 350, 4, false, 175, 175}, 256, 3};
#endif
constexpr const Q3Physics* q3_physics_as(std::string_view physics) {
#if SE_REMIX_Q1_Q3
  if (physics == "q1") return &kQ1PhysicsOnQ3;
#endif
#if SE_REMIX_Q2_Q3
  if (physics == "q2") return &kQ2PhysicsOnQ3;
#endif
#if SE_REMIX_RTCW_Q3
  if (physics == "rtcw") return &kRtcwPhysicsOnQ3;
#endif
  (void)physics;
  return nullptr;
}
#endif  // SE_BUILT_Q3

// A view model whose file holds every animation: the frame it rests on and its firing frames,
// and the weapon of Quake II's it is (its hand's runs and its kick,
// games/shooters_edge/games/q2/defs/q2_arms.hpp).
struct HeldFrames {
  std::string_view model;
  int rest = 0;        // the first idle frame
  int fire_first = 0;  // the firing frames, both ends included
  int fire_last = 0;
#if SE_BUILT_Q2
  ge::classic::Q2ArmId arm = ge::classic::Q2ArmId::blaster;
#endif
};

#if SE_BUILT_Q2
// Quake II's view models: up 0..a, firing a+1..f, idle from f+1.
inline constexpr HeldFrames kHeldFrames[] = {
    {"models/weapons/v_blast/tris.md2", 9, 5, 8, ge::classic::Q2ArmId::blaster},
    {"models/weapons/v_shotg/tris.md2", 19, 8, 18, ge::classic::Q2ArmId::shotgun},
    {"models/weapons/v_shotg2/tris.md2", 18, 7, 17, ge::classic::Q2ArmId::super_shotgun},
    {"models/weapons/v_machn/tris.md2", 6, 4, 5, ge::classic::Q2ArmId::machinegun},
    {"models/weapons/v_chain/tris.md2", 32, 5, 31, ge::classic::Q2ArmId::chaingun},
    {"models/weapons/v_launch/tris.md2", 17, 6, 16, ge::classic::Q2ArmId::grenade_launcher},
    {"models/weapons/v_rocket/tris.md2", 13, 5, 12, ge::classic::Q2ArmId::rocket_launcher},
    {"models/weapons/v_rail/tris.md2", 19, 4, 18, ge::classic::Q2ArmId::railgun},
};
#endif

// The last frame of the idle run that starts at `f.rest` (the weapon's fidgets at rest).
constexpr int held_idle_last(const HeldFrames& f) {
#if SE_BUILT_Q2
  return ge::classic::q2_arm(f.arm).frames.last_idle;
#else
  return f.rest;
#endif
}

// The frames of the view model `model`, or null when its first frame is its rest and the rest its
// shot (Quake's own, and every one in a build without Quake II).
constexpr const HeldFrames* held_frames(std::string_view model) {
#if SE_BUILT_Q2
  for (const HeldFrames& f : kHeldFrames)
    if (f.model == model) return &f;
#endif
  (void)model;
  return nullptr;
}

}  // namespace shooters_edge::profiles
