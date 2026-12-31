// QUAKE II'S OTHER SINGLE-PLAYER ENTITIES: the locks, counters, hazards, effects and props a
// campaign's levels use beyond the movers and triggers (q2_map.hpp), from the clean-room note
// porting/shooters-edge/q2-campaign.md § The remaining single-player map entities.
//
// - **Locks and counts**: `trigger_key` (a use by a player holding its `item` spends it and fires
//   its targets once; without it a centred word of what is needed, at most every 5 s);
//   `trigger_counter` (`count` uses, 2 by default, then its targets; "N more to go" on the way
//   unless flag 1).
// - **Hazards**: `func_killbox` (a use kills everything in its box); `target_laser` (a beam of
//   2048, or at its target's middle, that hurts by `dmg` every frame while on; flag 1 starts it on
//   a second in); `target_blaster` (a bolt along its angle); `target_earthquake` (`count` s of
//   shaking every player on the ground up by `speed` × 100 ÷ 200); `target_splash` (a splash and
//   radius damage `dmg` within `dmg` + 40).
// - **Things that break**: `func_explosive` (100 health by default, or hidden until used with flag
//   1, or blown by a use when only named; radius damage `dmg` within `dmg` + 40, its targets,
//   gone); `misc_explobox` (a barrel: 10 health, blows 0.2 s after it is killed for 150 within
//   190); `misc_deadsoldier` (a body in one of six poses, thrown apart at -80).
// - **Light and words**: `target_lightramp` (a named light's style stepped from one letter to
//   another over `speed` s; flag 1 turns it back next time); `target_string` setting the frames of
//   its team's `target_character`s (digits 0-9, '-' 10, ':' 11, blank 12).
// - **Monsters' triggers**: `trigger_monsterjump` throws a walker that touches it along its angle
//   (`speed`, and `height` up when on the ground); `trigger_gravity` sets a toucher's gravity.
// - **Still figures**: the still ships and poses, a black hole a use removes; `func_conveyor`'s
//   switch; `target_temp_entity` sends its effect.
// - **Set pieces that move**: `func_object` (with any flag hidden until a use; it falls when
//   nothing holds it and crushes by `dmg`, 100 by default, what it lands on); `target_spawner`
//   (a monster from four spares waiting unseen, counted when they come out, or an item);
//   `misc_viper_bomb` (thrown on at the first ship's speed, nose down over a second, blowing on
//   whatever it touches: radius damage `dmg`, 1000 by default, within `dmg` + 40). The fly-by
//   ships (`misc_viper`, `misc_strogg_ship`) are the map's trains (q2_map.cpp), hidden and
//   passable until used.
// - **The turret**: `turret_breach` turns in pitch and yaw toward what its driver sees, at most
//   `speed` (50) degrees a second, held within its limits, its `turret_base` turning with it; the
//   `turret_driver` (a roster monster) rides it and fires a rocket from its muzzle marker once it
//   has seen a player for 3 - skill seconds, then every 4 - skill. With its driver dead it levels.
//   The prisoner (`misc_insane`) is a roster monster that never fights and is never counted.
//
// ge:summary Quake II's other entities: keys, counters, lasers, shakes, blasts, barrels, ramps
// ge:keywords q2 trigger-key trigger-counter target-laser earthquake func-explosive explobox
// ge:keywords lightramp killbox monsterjump target-string deadsoldier func-object target-spawner
// ge:keywords viper-bomb fly-by-ship turret-breach turret-base turret-driver misc-insane
// ge:skill shooter
// ge:test tests/shooters_edge_q2_targets_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_move.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

struct Q2Server;
struct Q2Monster;
struct Q2Entity;

// Map entity `e` set up when it is one of these; false when it is not.
bool targets_spawn(Q2Server& s, int e);
// A use of entity `e` by `activator` (a slot or -1); false when it is not one of these.
bool targets_use(Q2Server& s, int e, int activator);
// A blow to entity `e`; false when it is not one of these or takes no damage.
bool targets_damage(Q2Server& s, int e, int attacker, int damage);
// One rules frame of the lasers, shakes, ramps and fuses.
void targets_frame(Q2Server& s);
// A walking monster's touch of the monster triggers it stands in.
void targets_monster_touch(Q2Server& s, Q2Monster& m);
// The jump pads and gravity fields listed into `Q2Server::touch_pads` (the monsters' frame).
void targets_list_touch(Q2Server& s);
// A turret driver's frame: it rides its breach and aims it at `enemy` (a slot it sees, or -1),
// firing once it has seen him for 3 - skill seconds.
void targets_turret(Q2Server& s, Q2Monster& m, int enemy);
// The turret_breach entity `d` targets (the last of that name), or -1.
int targets_breach_of(const Q2Server& s, const Q2Entity& d);
// Where breach `breach` fires from, as it faces now.
sh::Vec3f targets_breach_muzzle(const Q2Server& s, int breach);
// Breach `breach` turned to aim at `at` (held within its arcs: the nearer limit beyond them).
void targets_breach_aim(Q2Server& s, int breach, sh::Vec3f at);
// Breach `breach` fires its rocket the way it faces: 100 to 150, at 550 + 50 x skill, entity
// `from` its owner and `cause` the death's words.
void targets_breach_fire(Q2Server& s, int breach, int from, int cause);
// Their world rows: frames, models, what shows.
void targets_rows(Q2Server& s);

// Kills every living player and monster in `e`'s box (a killbox, a thing appearing in place),
// past armour and god mode, as a telefrag.
void targets_kill_inside(Q2Server& s, const Q2Entity& e);
// Player `slot` placed (a spawn, a teleport): every living player and monster his box overlaps is
// struck with 100 000 points no armour, god mode or invulnerability stops, he the attacker, the
// telefrag the cause.
void targets_telefrag(Q2Server& s, int slot);

}  // namespace shooters_edge::server
