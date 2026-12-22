Status: done
Milestone: **A bot map is built from a map file in seconds**: a match on a map that ships none has its bots walking soon after it starts, and the build takes no more memory than a match should give it
Exit: the eight multiplayer maps that ship no bot map each build in seconds rather than minutes on four cores, in about half the memory, and the bot map is the same bytes as before (so what is kept on disk stays good and no other game's digests move); a build can still be stopped and says how far it is; one that runs beside a game leaves it half the machine
Labs: `se-q3-botmap` (`tests/shooters_edge_q3_botmap_test.cpp`, `tests/brush_tree_test.cpp`)

**Built (2026-12-22).** The numbers are `docs/perf.md` § Bot maps: 72 to 388 s became 6 to 24 s on
four cores and the peak fell to about half; the eight bot maps have the bytes they had, so
`kBotMapRecipe` stays. The brush kit's `build_tree` (now `compile/tree_split.cpp`) keeps its
sides, boxes and candidate cuts in flat lists and cuts the lower parts of the tree on threads of
their own; `shut_leaves` marks the leaves no body can stand in before `make_portals`, which then
makes none between two of them; the areas remember which joins were refused; the ways skip pairs
whose boxes are out of reach, (`botmap_spots.hpp`) and work the running jumps and ledges out on threads. A build with
a `BotMapWatch` takes half the machine's threads, one waited for takes them all. The map compiler
cuts its tree with the same `build_tree`, so building a map gains from it too.

What is left, smaller: portals are made on one thread (0.7 to 2.6 s); the areas' joins are one
thread too (0.8 to 3.3 s); a debug build has not been timed.

Next: M77ed (areas left open on a side), then M77ee (the threads and the watch lifted to the engine).
