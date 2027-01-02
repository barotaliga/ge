Status: open
Milestone: **Doom II is a game of its own**: its folder, build target and row in every table, and its installs found under its own name
Exit: `make doom2` builds and opens Shooter's Edge with Doom II in the list of games beside Doom; a build with either game alone passes its tests; Doom's module no longer finds or names Doom II
Labs: none
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02 ("as two games using the kit"). Its items are the rows marked `M61ap` in
`porting/shooters-edge/doom-ledger-levels.md` (8 missing on 2027-01-02).

M61f put both games' installs in Doom's folder. This row takes Doom II's out: its files by name and checksum, its map names
and the French release's go to `games/shooters_edge/games/doom2/` (id `doom2`), with the free stand-in Freedoom has for it. What both
modules would say alike is lifted to the kit or the classic layer, never copied. Its map opens through the
kit; what M61z adds is absent until then, and says so.

`tools/` is MPL-2.0: the checks that list the games by id (`tools/check-plugins.mjs`, `tools/agents-index.mjs`) gain `doom2` from a thread
that reads no GPL source, before this row's pull request.

- **Written in:** games/shooters_edge/games/doom2, games/shooters_edge/games/doom, classic; the thread works under GPL-2.0-or-later.
- **Starts after:** M61f. It waits for nothing on the way to E1M1 and nothing there waits for it.
- **Can run beside:** everything but a row that edits Doom's install.
