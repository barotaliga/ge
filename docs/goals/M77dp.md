Status: open
Milestone: **Bots that foresee their blasts**: any shooter's bots throw a grenade where it will burst, not where they look, and get out of the way of one that is due
Exit: `kits/shooterbots` picks a throw by flying each of a few heights through the game's own flight to where it bursts, refuses one that would reach the thrower or a teammate or is walled off from its target, holds a lit grenade until its fuse suits; ground about to blow is left and not walked onto; Return to Castle Wolfenstein's bots and one older game's use it
Labs: `se-rtcw-match`

A lift out of `games/shooters_edge/rtcw/server/rtcw_match_bot_arms.hpp` and the hot ground of
`rtcw_match_bot_goals.cpp` (GPL-3.0-or-later) into `kits/shooterbots` (GPL-2.0-or-later), through
the clean room. The game hands in its flight, its charges and who is on which side. Who gains:
Quake's and Quake II's bots with the grenade launcher and hand grenades, Quake III Arena's with
the grenade and the proximity mines.
