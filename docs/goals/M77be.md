Status: done
Milestone: **The connection's graph shared by the third generation**: the bars of a joined game's frames and snapshots, and its "Connection Interrupted", for any game on the kit
Exit: `kits/gen3/lag_graph.hpp` holds the rings, what a join's packets put in them and the marks they are drawn as; a game hands in where the square stands and its pictures' names; Quake III Arena's is that list turned into its HUD's own, its lab's digest unchanged
Labs: `se-q3-hud` (`tests/gen3_lag_graph_test.cpp`)

**Built (2026-12-22).** `LagFeed` takes a join's packets once a frame, `lag_graph` lays the marks,
`kLagUnanswered` is when the line counts as interrupted.

Next: Return to Castle Wolfenstein's HUD draws it at its own corner.
