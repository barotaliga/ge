// What a client's fire events do in Return to Castle Wolfenstein's single player: the round or the
// blade traced from the eyes, its mark told to everyone near, and the blow struck (rtcw_game_harm).
// Players and characters shoot alike; the campaign hears of every shot and of where each round
// went.
//
// A ROUND flies from the eyes (leaned as the player leans), straying aside by the gun's own stray
// as the aim shakes; a character's strays by its accuracy too. Through a scope the player's flies
// true, to where the scope has swayed. It goes on through each body it leaves dead at half its
// damage. A character's round stops harmlessly in one of its own side.
//
// Grenades, rockets, dynamite, the flamethrower and the tesla do nothing here yet.
//
// ge:summary Return to Castle Wolfenstein's shots in single player: rounds and blades traced from
// ge:summary the eyes, their marks, the blows
// ge:keywords rtcw arms fire shot bullet trace knife impact stray pass-through accuracy
// ge:keywords recoil scope kick view
// ge:skill shooter
// ge:test tests/rtcw_game_harm_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// The fire events the client in `slot` made since its state counted `events_before`, carried out.
// Its entity stands where it is now, linked.
void rtcw_fire_events(RtcwGameRules& r, int32_t slot, int32_t events_before);
// Whether `slot` shot the weapon in its hands since its event number `events_before`.
bool rtcw_fired_since(const RtcwGameRules& r, int32_t slot, int32_t events_before);
// Before the player's move by `cmd`: the view still thrown about by a shot through a scope.
void rtcw_recoil(RtcwGameRules& r, int32_t slot, const gc::RtcwCommand& cmd);

// What a round of `slot`'s going `along` leaves `at` what it met: blood out of a body, a spark
// thrown back off anything else.
void rtcw_round_marked(RtcwGameRules& r, int32_t slot, sh::Vec3f along, const RtcwTrace& met,
                       sh::Vec3f at);
// Whether a round that met `body` is turned by a shield it holds up.
bool rtcw_glances(RtcwGameRules& r, int32_t body);

}  // namespace shooters_edge::server
