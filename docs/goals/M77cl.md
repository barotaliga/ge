Status: done
Milestone: **How a game uses an engine generation's kit, written down**: what the kit holds, what the game holds, how the game plugs in and how a part it lacks gets there, as Return to Castle Wolfenstein's port worked it out, so the next game on `kits/gen3` and the first on another kit start from it
Exit: `port-game` holds the pattern for any kit and `gen3` what is this kit's own; the lessons that taught it folded into them; `docs/porting-games.md` § One shape has the game's column; `tools/check-plugins.mjs` lists only the gaps the game still has; the status of every M77 row whose work is merged says so
Labs: none (documents and a check)

**Gaps and statuses (2026-12-22).** The check's list for the game went from eleven gaps to six, each
naming the row that closes it, and its search for a shared default that names a game knows this game
too. M77 rows whose work was in were marked done, and those partly in say what is left.

**The pattern (2026-12-22).** `port-game` § 7 is the pattern for a game on any generation's kit: which
half a piece is in, the four forms a game plugs in by, the order that costs least rework, two
programs in one game, how a missing part is asked for, the proof, and starting another kit. `gen3`
§ A game on the kit gained what a game hands in for its snapshots' pick, its move, its entities and
scripts, its figures and its menus. Ten of that skill's twelve lessons are folded into the two; one
of them said level scripts stay in the module, which M77m had since overtaken. The threads that built
the port's parts were asked what cost them rework, and the order comes from their answers.
