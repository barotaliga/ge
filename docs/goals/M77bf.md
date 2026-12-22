Status: done
Milestone: **A bot map's build can be given up and says how far it is**: a server that builds the bots' map on a thread of its own stops it when the match ends, and tells how long the bots will stand
Exit: `botmap_for` and `botmap_build` take a `BotMapWatch` (`stop` set from any thread, `done` 0 to 1 read from any); every stage asks inside its long loops, so a stopped build ends within a moment as "none" with "it was given up", nothing kept; a build not watched makes the same bytes as before
Labs: `se-q3-botmap` (`tests/shooters_edge_q3_botmap_test.cpp`)

**Built (2026-12-22).** The stages (`botmap_space`, `botmap_areas`, `botmap_ways` and its blast
jumps and clusters) and the brush kit's `build_tree` and `make_portals` take an `Onward`: long
work asked now and then, with its share done, whether to go on. The shares follow where a large
multiplayer map spends its time: the tree half of it, the ways a third.

Next: a game's server passes a watch when it builds off the match's thread.
