Status: done
Milestone: **Return to Castle Wolfenstein's match server on the kit's shared settings, and the pointer's hints in a match**: what a player of the original program still misses on our server
Exit: the original's client on our server sees the hint for dynamite, an unarmed charge, a fallen comrade and a door; `rcon`, `sv_timeout` and `sv_lanForceRate` do on our server what they do on the original's; held by `tests/rtcw_match_*_test.cpp` and the same script run on both by `se-rtcw-interop`
Labs: `se-rtcw-interop`
Priority: 50

**Built (2026-12-23).**

- **The hint under the pointer** (`rtcw/server/rtcw_match_hints.hpp`): each player's state names what
  he looks at and how near it is to done: a door, a switch, a ladder, a mounted gun, a pack; dynamite
  an engineer can set, an armed one he can defuse and one that wants arming; a teammate a medic can
  bring back; a gun nest that can be repaired. The numbers a match sends are not the campaign's
  (`rtcw/defs/rtcw_mp_hints.hpp`); the HUD draws both from one list
  (`tests/rtcw_match_hints_test.cpp`).
- **The server's owner** (`rtcw/net/rtcw_match_owner.hpp`): the kit's settings with the game's own
  defaults (a silent client is let go after 240 s), its console lines, the remote console, the masters
  with the game's word as it starts, beats and closes, and the keys its browsers filter on.
  `sv_floodprotect` still lets `team`, `setspawnpt` and `score` through at once
  (`tests/rtcw_match_owner_test.cpp`, `rtcw_match_dedicated_test.cpp`).
- **Words**: a vote to swap the sides, one for a map, and the word of one put out read as the
  original's do.
- One who joins to watch stands exactly where the original puts him and holds no weapon, with no hint.

**Left**: the packs of a match are neither checked (`sv_pure`) nor sent (`sv_allowdownload`);
`games/shooters_edge/net/gen3_packs_told.hpp` is where both would come from. A client's own hint of
the knife behind an unaware enemy.
