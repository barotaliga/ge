// QUAKE III ARENA'S SOUNDS HEARD AS QUAKE'S OR QUAKE II'S: the sound of the other game that plays
// the part of each of Quake III Arena's outside its weapons: a thing taken or coming back, a
// teleport, a player's jump, landing, pain, death, steps and splashes. Two uses:
//
//   q3_heard_as("player/visor/jump1.wav", "q1")   // `cr_sounds q1`: "player/plyrjmp8.wav"
//   q3_heard_as("misc/ar2_pkup.wav", "q2")        // an armour worn from Quake II: its own sound
//
// "" is a sound that game does not make (Quake's players walk in silence); a name with no pair is
// given back as it came. A weapon's own sounds have none: the weapon fires as its game's whole.
//
// ge:summary Quake III Arena's sounds paired with Quake's and Quake II's, for cr_sounds
// ge:keywords q3 cr_sounds heard_as q3_heard_as sound-swap remix pickup-sound voice footsteps
// ge:skill audio classic
// ge:test tests/shooters_edge_q3_event_sounds_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

// `name` lies under the sound folder; the answer is `name` itself or lives for good.
std::string_view q3_heard_as(std::string_view name, std::string_view game);

}  // namespace shooters_edge::client
