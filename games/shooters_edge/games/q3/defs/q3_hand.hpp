// THE WEAPON A QUAKE III ARENA PLAYER ASKS FOR. The game's server holds whatever weapon a
// player's commands name, so which weapon that is belongs to whoever writes the commands: the
// window joined to a server, or the window's own server writing them for a seat that sends the
// shared command. `Q3WeaponHand` is that choice kept between commands, and the calls here are
// everything that moves it:
//
// - `q3_hand_look`, once before each command, reads what happened to the player since the last:
//   a new life takes the weapon the rules put in hand; a weapon picked up is taken in hand at
//   once when `autoswitch` is on (the machinegun never, so a new life's first pickup of one does
//   not take the hand off something better); a trigger pulled on an empty weapon moves to the
//   highest weapon that has rounds.
// - `q3_hand_pick` is a weapon key: the weapon by number, when it is carried (empty or not: an
//   empty one clicks once and the look moves on).
// - `q3_hand_step` is the next or the previous weapon: round the numbers to the first one
//   carried with rounds, never stopping on the gauntlet.
//
// The pickups and the empty click are read off the player state's own events (the move's ring
// and the one from outside it), so the same code serves a state the server holds and one a snapshot
// brought.
//
// ge:summary The weapon a Quake III Arena player's commands name: pickups, keys, steps, empties
// ge:keywords q3 q3-hand weapon-wanted autoswitch cg_autoswitch weapnext weapprev weapon-key
// ge:keywords out-of-ammo no-ammo pickup-switch weapon-cycle q3_hand_look q3_hand_pick q3_hand_step
// ge:skill classic shooter
// ge:test tests/classic_q3_hand_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace ge::classic {

struct Q3WeaponHand {
  uint8_t wanted = 0;        // the weapon the next commands name (0: none yet)
  int32_t life = -1;         // the player's spawn count when `wanted` was last taken from them
  int32_t events_read = 0;   // the player's event count as last looked at
  int32_t outside_read = 0;  // and the event from outside the move, as last looked at
};

// True when the player carries `weapon` and it has rounds (the gauntlet always has).
bool q3_weapon_ready(const Q3PlayerState& ps, int weapon);

void q3_hand_look(Q3WeaponHand& hand, const Q3PlayerState& ps, bool autoswitch);

// False when `weapon` is no weapon the player carries (the hand is left as it was).
bool q3_hand_pick(Q3WeaponHand& hand, const Q3PlayerState& ps, int weapon);

// `way` +1: the next weapon; -1: the one before. The hand is left alone when no other is ready.
void q3_hand_step(Q3WeaponHand& hand, const Q3PlayerState& ps, int way);

}  // namespace ge::classic
