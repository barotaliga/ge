Status: done
Milestone: **The third generation's view size, one setting**: `viewsize` with `cg_viewsize` its spelling, for any game on the kit
Exit: `bind_gen3_view_size` (`games/shooters_edge/classic/gen3_spellings.hpp`) registers it over a game's number, a value read from a config before the game was loaded kept; Quake III Arena's is registered by it
Labs: `se-q3-world` (`tests/classic_gen3_spellings_test.cpp`, `tests/shooters_edge_q3_game_screen_test.cpp`)

**Built (2026-12-22).** Held to 30 to 100, the game's own beside the other games' `viewsize`.

Next: Return to Castle Wolfenstein registers it.
