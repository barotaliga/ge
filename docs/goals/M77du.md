Status: open
Milestone: **Return to Castle Wolfenstein's match server on the kit's shared settings, and the pointer's hints in a match**: what a player of the original program still misses on our server
Exit: the original's client on our server sees the hint for dynamite, an unarmed charge, a fallen comrade and a door; `rcon`, `sv_timeout` and `sv_lanForceRate` do on our server what they do on the original's; held by `tests/rtcw_match_*_test.cpp` and the same script run on both by `se-rtcw-interop`
Labs: `se-rtcw-interop`
Priority: 50

Left by M77cj:

- **The hint under the pointer.** A match's server names what a player looks at (`cursor_hint` in his
  state: plant, arm, defuse, revive, a pack, a door). Ours looks only in the campaign
  (`rtcw_hints_look` in `rtcw_game_rules.cpp`), so a match always sends none.
- **The server's settings and console** from the kit (`docs/goals/M77ci.md`, "A game on it"): the
  remote console answers nothing today, a silent client is let go after 200 s whatever
  `sv_timeout` says (240 is the game's own), and a client on the server's own network cannot be
  paced. Keep what `rtcw_serve` does to a second line within a second: `team`, `setspawnpt` and
  `score` never wait.
- **Words.** Three texts differ: sides swapped by a vote is shown as `swap_teams` with an empty word
  after it; a vote for a map also shows the map after it; one let go by a vote reads our words.
- A player who has just joined to watch is told weapon 3 where the original tells none, and stands at
  a side's place instead of the watchers'.
