// WHAT A MULTIPLAYER BOT of Return to Castle Wolfenstein blows up and calls down: grenades, the
// lieutenant's smoke and artillery, and the mounted guns.
//
// - **A throw** (`rtcw_bot_throws`) is foreseen before it is made (shooterbots/throw_pick.hpp),
//   by the rules' own flight for each of a few heights of its view. It is made when the one that
//   bursts nearest its target does so near enough, with nothing in between, no teammate about and
//   itself out of reach. A grenade is lit
//   first and held until little enough of its fuse is left for the enemy to run from; a bot that
//   finds no way for it by then lets go of it all the same, where it harms least.
// - **Whom it throws at**: an enemy it sees or has just lost, not too near and not too far, one
//   time in a few; the smoke for one under open sky, when the charge bar allows.
// - **Artillery** (`rtcw_bot_calls`) for one far off under open sky: it stands, looks through the
//   binoculars and pulls the trigger.
// - **A mounted gun** (`rtcw_bot_mans`) is taken with the use key from behind it. It fires at whom
//   it sees within the gun's arcs and leaves when its time is up, or when one it cannot turn to is
//   close.
//
// ge:summary Return to Castle Wolfenstein's bots' grenades, airstrikes, artillery, mounted guns
// ge:keywords rtcw match bots grenade throw airstrike smoke artillery binoculars mounted-gun
// ge:keywords rtcw_bot_throws rtcw_bot_calls rtcw_bot_mans
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_match_bot_turn.hpp"

namespace shooters_edge::server {

// The grenade it can throw now, 0: none.
int32_t rtcw_bot_grenade(const ge::classic::RtcwPlayerState& ps);
// It makes up its mind to throw or call, or not.
void rtcw_bot_minds_blasts(RtcwBotTurn& t);
// At the place it throws at a wall from.
void rtcw_bot_clears(RtcwBotTurn& t);
// Its frame at each: true while its hands and eyes are taken. Throwing, it walks on.
bool rtcw_bot_throws(RtcwBotTurn& t);
bool rtcw_bot_calls(RtcwBotTurn& t);
bool rtcw_bot_mans(RtcwBotTurn& t);

// Whether the sky is open over `at`.
bool rtcw_bot_open_sky(const RtcwGameRules& r, sh::Vec3f at);

}  // namespace shooters_edge::server
