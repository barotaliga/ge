Status: done
Milestone: **The third generation's join settings registered once**: the packets, the time nudge, downloads, what is told of the player and what the window writes, for any game on the kit
Exit: `add_gen3_join_cvars` (`games/shooters_edge/client/join/gen3_join_cvars.hpp`) registers what the shared join reads; a game hands in the default that differs (`snaps`) and registers only its own beside it; Quake III Arena's names, defaults and ranges are unchanged
Labs: `se-q3-join` (`tests/shooters_edge_gen3_join_cvars_test.cpp`, `tests/shooters_edge_q3_net_cvars_test.cpp`)

**Built (2026-12-22).** The recording commands' spellings (`demo`, `stoprecord`) moved to the
generation's other spellings (`classic/gen3_spellings`).

Next: Return to Castle Wolfenstein registers them and sends its player's.
