// THE GAME'S VALUES AND FUNCTIONS for a config's scripts (docs/console.md § Functions, conditions,
// variables and game values), in Quake, QuakeWorld and Quake II alike: what the team's `$` macros
// read (team_macros.hpp), so `$health` in a line and `health` in an expression always agree. A
// value a game has not reads 0 or "". Every one that tells what the player holds or where they are
// is of the team kind, which a strict ruleset's team macro limit holds (console.hpp).
//
// - **Values** (beside the team macros' own `health`, `armor`, `ammo`, `weapon`, `location`):
//   `armor_type` (0 none, 1 green, 2 yellow, 3 red), `weapon_num` (1..8; Quake II's key, 1..11),
//   `dead` (1 or 0), `frags`, `players` and `rank` (the frag board's), `quad`, `pent`, `ring`,
//   `suit` (seconds left; Quake II's `invuln` and `enviro` are its own two of them), `map`, `game`
//   (`q1`, `qw` or `q2`), `connected` (a server joined or a recording watched), `death_location`.
// - **The match**: `mode` (`sp`, `coop`, `dm`, `team`: the server's settings), `team` (the
//   player's, "" with teamplay off), `team_size` (its players; 1 in a local game), `time_left`
//   (seconds of the time limit left, 0 with none), `warmup` (1 while the server stands by or
//   counts down) and `demo` (1 while a recording is played).
// - **The body** (hud::Status's, where the client is told it: a local game in every game, Quake
//   II's stream, QuakeWorld's speed; else 0): `speed` (along the ground, units a second),
//   `in_air`, `crouched` (Quake II), `water_level` (0 to 3), `in_water`, `in_slime`, `in_lava`
//   (where a stream does not say the liquid, read off the level: timedemo.hpp's `demo_liquid`).
// - **Functions**: `has_weapon(n)` and `can_fire(n)` (carried, and with the ammunition for one
//   shot) by the weapon's number key, `ammo(kind)` (`'shells'`, `'nails'`, `'rockets'`, `'cells'`,
//   quoted: a bare `rockets` is the value `$rockets`),
//   `best_weapon()` (as `$bestweapon`).
//
// ge:summary Shooter's Edge's game values and functions for scripts: health, weapons, powerups
// ge:keywords game-values game-functions has_weapon can_fire best_weapon armor_type weapon_num
// ge:keywords quad pent ring suit invuln enviro players rank connected death_location scripting
// ge:keywords speed in_air crouched water_level in_water in_slime in_lava time_left warmup
// ge:keywords demo
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#pragma once

#include "console/console.hpp"
#include "shooters_edge/client/team_chat.hpp"

namespace shooters_edge::client {

// The values and functions above, reading `chat` (kept by reference: it outlives the console's
// use of them).
void add_game_values(ge::console::Console& con, TeamChat& chat);

}  // namespace shooters_edge::client
