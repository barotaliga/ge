---
name: port-game
description: "Use FIRST when bringing a whole classic game into Shooter's Edge (the next game of the brush families, a sector-family game, a mission pack's game) or when moving an already-ported game (Quake, QuakeWorld, Quake II, Quake III Arena) to the shape every game shares. The entry point: the target shape area by area (docs/porting-games.md § One shape for every game), the order of the steps (docs/shooters-edge.md § Adding a classic game), which source this session may read, the generation kit (tech kit) a game on an already ported technology links (kits/gen3) and the pattern for it: what the kit holds, what the game holds, how it plugs in, how a missing part is asked for (§ 7), its module for the standalone bots (bot/<id>), the one checklist of every shared feature a new game connects (docs/porting/features.md), and which skill owns each step (layering, port-from-ledger, clean-room, lift, gen3, classic, enhance, classic-compare, game-pictures, plugins, console, labs). Not for one feature of a game already in: that is port-from-ledger."
---

# Port a game: the whole port, in one shape

Shooter's Edge loads classic games and remixes them. Every game is one module,
`games/shooters_edge/games/<id>/`, with the same folders, the same seams and the same shared features
(the quality ladder, classic enhance, remix, the common settings), so a player, a remix and the
next agent find each game's piece in the same place. **No earlier game is the template.** Each
area's pattern comes from the game that does it best, and every game moves to it.

Load this skill to start a port or to move a game to the shared shape. Load the skill each step
names before that step's first edit. Read the lessons first: `make lessons ARGS=port-game`.

## 1. The target, before anything

Read these five, in this order. They are the spec. This skill only routes to them:

1. `docs/porting-games.md` § The module structure and § One shape for every game. The folders,
   the module rules, and per area the pattern, its best example and where each game stands.
2. `docs/shooters-edge.md` § Adding a classic game: the checklist. The order of the steps, each
   naming its best example.
3. `docs/porting/README.md` and the system page of the step you are on. What is shared and where,
   the hook points, what each game gave every game, and what was left behind.
4. `docs/porting/hooks.md`: every member of every row a game fills, by step, and the shared tables
   that gain a row. Copy its lists into the ledger on day one and mark each filled or left out with
   the reason: a member left null is no error, only something a player never sees.
5. `docs/porting/features.md`: THE ONE CHECKLIST of every feature the games share, big and small,
   where a new game connects each and how to see it working. It grows with every shared feature
   built, so read it as it stands today and copy its rows into the ledger too.

When a game's column in § One shape says Missing or Needs, that game is in debt. Copy the area's
Best example column, never the game the new one happens to resemble.

**A game on a technology already ported** (Return to Castle Wolfenstein and Enemy Territory on
Quake III Arena's) links that generation's kit, `kits/gen<N>` (`gen3` skill), and never the game it
came with. Its module writes only what the kit hands in: its field tables, its body and link
records, its move, its protocol's numbers, its own bots' brains and data. A part it needs that the
first game still holds moves into the kit first, in its own PR, with the first game's digests
unchanged. § 7 is the pattern. **A game that brings a new engine** (Doom 3, then Quake 4 on it) starts `kits/gen<N>`
beside its module from its first file and splits as it goes, never after
(`docs/porting/README.md` § The next games, in order).

## 2. Which source this session reads

Decide this first, because it binds the whole session (AGENTS.md § THREE LICENCE TIERS):

| You write | You may read directly | Otherwise |
| --- | --- | --- |
| The game's module (`games/<id>/`, GPL-2.0-or-later) | Its own source and community sources under v2 or later | |
| A GPL-3.0-or-later game's module | Its own v3 source, for that module only | |
| `engine/` or any MPL directory | nothing GPL | `clean-room` skill: a reader in another session |
| Another tier, or a source no tier can take | nothing | `clean-room` skill |

Record the read first (`node tools/lift.mjs read <spdx> --source=<project>`). After that the
session writes only code of that tier. A generation kit is GPL-2.0-or-later even when the game on
it is GPL-3.0-or-later: a session that read the version 3 game's source never writes to the kit.
A part moves into the kit from the kit's first game in a GPL-2.0-or-later session; what only the
version 3 game's source can answer reaches the kit through the clean room. A rewrite is our
structure, names and data, and it passes `tools/similarity.mjs compare` (`lift` skill). This tree's own GPL
directories (the kit, the first game's module) record no read: a version 3 session reads them to
link them and writes only to its own module.

## 3. The steps and who owns each

| Step (the checklist's number) | Load | Done when |
| --- | --- | --- |
| 0. The ledger, then the module folder, `LICENSE.md`, `SE_GAMES`, the one-game build | `port-from-ledger` § 5, `plugins`, `build` | The ledger is committed in four halves with the reference's commit pinned, each row marked engine (the kit's) or game, its source in `lift/gpl-sources.json` before the first read, and `make build:<game>` links the module alone |
| 0b. The generation kit linked (or started, for a new engine) | `gen3` (or a new kit's skill), `layering`, `lift` | The module includes nothing of the kit's first game; a build with the new game and without the first one links |
| 1–2. The content row, the install and its load order | `classic`, `vfs` | The packs are named by SHA-256, and the game is told apart from every other row |
| 3. The readers | `bsp`, `morph` | A damaged file is refused with what is wrong |
| 4. The adapter | `classic` | The window, console, menus and labs ask through it alone |
| 5. The move and physics, its own copy in `defs/` | `move`, `shooter`, `determinism` | A golden over recorded steps holds it |
| 6. The picture: quality 0 pixel-matched, 1 to 10, `vid_ref`; its rooms lit by their lamps, lamps hung in its style | `render`, `classic-compare`, `game-pictures` | Its comparison against the original's own frames passes at quality 0 (the original's reference checkout first: `classic-compare` § Quake III Arena's original, and the games after it) |
| 7. Models and animation; its dead limp once done acting; blows told to the view; its row of stage hooks | `morph`, `assets`, `camera`, `game-pictures` | The game's models lab, and `se-stage --game=<id>` pictures a burning, a firing and a breaking |
| 7b. Figures that can act in films: faces and limbs (a game of models; one of sprites skips it) | `movie`, `assets` | `docs/porting/models.md` § Figures that can act: a staged close-up of a player and of a monster smiles, winks, glances, speaks and bends an elbow, and who has no face is written down |
| 8. Its settings, each `same` or `own`; the shared `competition` ruleset (`docs/porting/settings.md` § Rulesets) | `console`, `variables` | No undeclared clash, its cvars file is in its module, and its menu row and its server's `sv_ruleset` take `competition` |
| 9. HUD and menus through `OwnLook`, over the engine's baseline pages; every page as rows, so `cr_menu se` draws it too; its mouse pointers as a table (`OwnLook::pointers`) | `ui`, `layering` § The baseline | Its `-hud` and `-menu` labs; no page the engine has (settings rows, config, controls, screenshots, recordings, server browser) written again |
| 9b. Its place on the hub: its look, its own scoreboard's code on a server's record | `ui`, `net` | The hub's front page shows a match of it beside the others' (`docs/porting/online.md` step 5) |
| 10. Classic enhance on every stage | `enhance` | No stage reports zero on the full packs |
| 11–12. Rules in C++ in `server/`, and mods hosted | `progs`, `shooter`, `mod` | Bots play a match with a golden digest |
| 13. Its own bots behind the game seam; its `sebot` module | `bots`, `shooterbots`, `gen3` | Its bots lab; `cr_bots <id>` seats its original's bots in another game; `sebot connect --game=<id>` plays it (`docs/sebot.md` § A game's module) |
| 14. Recordings and network, black-box against the original; its recordings on DEMOS with mode, teams and scores (`demo_board`) | `net`, `replay` | Its interop lab: our client on its server, and its client on ours; on the third generation a table of the game's words over the shared script player (`games/shooters_edge/labs/gen3_interop.hpp`), one script on the original's server and on ours |
| 15. Remix, every `cr_` part both ways, on the code the game itself plays through since step 5 (§ 4, one path) | `classic`, `enhance` | Each part is played by bots in another game with a digest, and its home-against-borrowed test passes |
| 16. The live map adapter | `replay` | The live map draws its items and players: the module has a `sample_recording` and `shooters_edge_live_map_games_test` passes with it |
| 17. Action replays and autotrack: its events off the match's state, each moment's start, beats and two weights | `replay` | `docs/porting/demos.md` § Action replays and autotrack, every point; a launched kill and a hot streak found and replayed in a test |
| 18. Every shared feature connected | the skill of each row's subject | `docs/porting/features.md` gone down from top to bottom: each row connected and looked at in this game by its "See that it works", or a named gap with its reason in the game's row file. New rows since step 0 included. `node tools/port-features.mjs --game=<id>` lists the row members left empty, by feature: each filled or its reason written |

Every step: its rows in the ledger turned `done` in the same PR (`port-from-ledger`), its labs
run before and after (`labs`), and `make precheck` before the push (`commit`). A step that reads
another game (remix, a shared reader) also builds and tests each game alone (`-DSE_GAMES=<id>`,
strict by default: `docs/porting-games.md` § The rules a module is held to, rule 4).

**Not last steps.** Faces for films, remix both ways, `r_quality` and `vid_ref`, the lamps, `v_jolt`, action replays,
DEMOS' scores, the hub's look and board and the stage hooks each decide something about the FIRST
map, figure, blow, recording or scoreboard. `docs/porting/README.md` § From the first day says which;
the ledger plans them before the first line of code.

**A port is done at step 18, not at 17.** What is missed is never the big systems but what was built
last week: the menu's new row, a recording's own description, a pointer, the ruleset's fair
mirrors. None of them fails a test when it is left out.

## 4. Lift, never copy

Every piece goes through the `layering` skill's checklist first: its rung decides whether the
game writes it at all (the engine's baseline and the classic layer are not the game's to write).
Before a step builds anything, ask whether another game already has it (`port-from-ledger` § 2).
If two games would write it alike, it belongs in the classic layer, the kit or the engine, and the
move goes through `lift` (and through the clean room when it lands in MPL code). If it needs an
`if` on the game, it was never shared: keep it in each module (`docs/porting-games.md` § Do not
over-generalize). A game's own numbers and feel are never "improved" by a shared default.

**One path: a game at home is its default remix** (`docs/porting-games.md` § Remix). Write each part
once: the game plays its own weapon, item, shot, bar and monster through the function a borrower
calls. Never write a version for the game itself and another for the game that borrows it; a pairing's
file holds only slots, ammunition and wire words. The first weapon and the first item land with a
test that runs them at home and borrowed. The games already in all play this way (M145).

## 5. How far a game is: two numbers

"Is game A as complete as game B" has two answers, and both are given. The ledger's share:
`node porting/ledger-count.mjs` counts done, missing and not-taken rows, and the share is
done ÷ (done + missing). The shape: the game's column in `docs/porting-games.md` § One shape
(`node tools/check-plugins.mjs --shape-table` prints the seams a check sees). A ledger read against
the original release only is not comparable to one read against the client players use today:
say which each was measured against.

## 6. When the shape moves

If a game does an area better than its current Best example, change the table in
`docs/porting-games.md` § One shape for every game in the same PR, mark the other games' cells
Needs, and add the moves as a roadmap row (`docs/goals/<row>.md`; M93 held the last round). The
table is the one place the shape is written: the checklist and this skill point to it and never
restate it.

## 7. A game on a generation's kit: the pattern

Return to Castle Wolfenstein is the first game on a kit that another game started, and what worked
there is the pattern for the next one (Enemy Territory on `kits/gen3`, Quake 4 on Doom 3's). The
kit's own skill lists its parts and what each is handed (`gen3` § A game on the kit).

**Which half a piece is in.** Ask what would change if another game of the generation used it.

| It is | Home |
| --- | --- |
| A mechanism that comes out the same with other numbers: a format, a codec, the ends of the wire, the entity space, the loop that serves a match, a mover's push, the menu language, the arithmetic of a move | The kit |
| A number, a table, the meaning of a flag, the order of a step, a rule, a choice of files, a word a player reads | The game's module |
| The window's or the server program's side of a kit part (a join, a host, a screen's hooks) | The shell, as a template over the game's end or a row the game fills |
| Useful to a game of any generation | A lower rung (`layering`), through `lift` |

An order of steps is the game's even when every step is the kit's: the two moves on `kits/gen3`
share their friction and their pull and keep their own order.

**How the game plugs in**, the plainest form that does it:

1. **Data.** A table or a small record of numbers and switches (field tables, flag bits, falls,
   caps, script words). A bit the game lacks is 0 and its test never fires.
2. **Types.** A struct naming the game's records, codecs and limits, over which the kit's templates
   are instantiated in one file of the module.
3. **Calls.** A type of the game's that derives from the kit's template and answers its calls, each
   one line onto the game's own functions. A hook only some games need is optional: the template
   asks whether the type has it.
4. **A finder.** Bytes by name, handed to a loader, so the same code reads packs in the window and
   fixtures in a test.

The kit never includes the game or asks which game it is. A difference between two games is a
value handed in, or the file's own version. What is not handed in keeps the earlier games' bits.
Look at what a flag really changes in each of the game's kinds before building a seam for it: one
that was asked for turned out to do nothing.

**The order that costs least rework:**

1. The wire: records and field tables, proved on recordings made with the original.
2. The entity space and collision, then the served match, then the client end that reads it. A
   joined match and a recording become the drawn frame by one path from the start.
3. Material rules and pack order handed to the shared layers, before anything is drawn.
4. A lab that draws a served level beside the original's frame, and one that lays the HUD over the
   original's picture of the same state, each BEFORE the first effect or element. They find more
   faults an hour than anything else.
5. The level, its characters, then events with their effects and sounds.
6. The packs' own menu files on the kit's reader; the shell's pages stand in for the original's
   servers, saves, picture and sound pages. Read the hooks a game's screen has
   (`client/module/game_screen.hpp`) before planning a page.
7. Settings: ask the window about each name in the original's list (`help <name>`: there, a
   spelling of a shared one, or missing), and only then write the game's own.

**Two programs in one game** (a campaign and a multiplayer program that number events, weapons and
texts apart): choose ONE numbering for the rules on the first day and translate at the wire. Every
table carries its release; records are one set, templates take the release as a parameter; packs,
HUD and menus follow the program that made the level.

**When the kit lacks a part**, the module does not grow its own copy to be lifted later. Ask for it,
as a roadmap row of its own. When the game's licence tier is higher than the kit's, the asker is a
session that may not write the kit and the builder one that has not read the game's source, so the
ask is plain words: what a player or a server sees, the numbers, where the two games differ, which
file does it for the first game today, and whether work waits on it. "Lift file X" is no ask, and a
rule only one game has stays in that game, with at most a switch or a hook in the kit. The answer
is a name and a test. The row is done when BOTH games run on the part: the first with its digests
unchanged, the new one with its own copy gone.

**Proof the split holds**: the module includes nothing of the kit's first game; `SE_GAMES=<id>` alone
links; the kit's tests build with no game module; the first game's goldens never moved.

**Starting another kit** (`kits/gen<N>`): its survey first (each part engine or game, and the cut it
needs), its skill with a tracked file in `.lessons/` (git keeps no empty folder, and CI's
agents-check then fails), its `PLUGINS` line, its tests with toy records and never the game's. A
part goes to the kit from its first file; with one game on it, a guess about what the next will
change stays out until that game asks.
