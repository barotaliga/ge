// WHAT A GUEST MONSTER LETS GO (rtcw_campaign_guest.hpp), in the campaign's rules.
//
// - **From its gun**: the row's place for it, before the monster's middle, but never past a wall it
//   stands against.
// - **Lines** stray by the row's two spreads, the whole shot's aim and each line's. All that one
//   shot's lines do to a body is one blow. A wall stops them; they go on through what they break
//   and, a rail's, through bodies.
// - **What it sends** flies as this game's missiles do, with the row's charge and the guest's mark
//   in its `damage_flags` (rtcw_guest_missile).
// - **A rail or a bolt of lightning** is told as an event, for whoever draws it.
// - The shot is heard about as its character's own weapon would be.
//
// ge:summary The rounds, rails, lightning and missiles Quake's and Quake II's monsters fire here
// ge:keywords rtcw classic-remix sv_monsters guest-shots pellets rail lightning bolt grenade rocket
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#pragma once

namespace shooters_edge::server {

struct RtcwGameRules;

// Every shot the campaign's guests let go this frame.
void rtcw_guest_shots(RtcwGameRules& r);

}  // namespace shooters_edge::server
