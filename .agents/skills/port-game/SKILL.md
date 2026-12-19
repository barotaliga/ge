---
name: port-game
description: "Use FIRST when bringing a whole classic game into Shooter's Edge (the next game of the brush families, a sector-family game, a mission pack's game) or when moving an already-ported game (Quake, QuakeWorld, Quake II, Quake III Arena) to the shape every game shares. The entry point: the target shape area by area (docs/porting-games.md § One shape for every game), the order of the steps (docs/shooters-edge.md § Adding a classic game), which source this session may read, the generation kit a game on an already ported technology links (kits/gen3), its module for the standalone bots (bot/<id>), and which skill owns each step (layering, port-from-ledger, clean-room, lift, gen3, classic, classicenhance, classic-compare, game-pictures, plugins, console, labs). Not for one feature of a game already in: that is port-from-ledger."
---

# Port a game: the whole port, in one shape

Shooter's Edge loads classic games and remixes them. Every game is one module,
`games/shooters_edge/<id>/`, with the same folders, the same seams and the same shared features
(the quality ladder, classic enhance, remix, the common settings), so a player, a remix and the
next agent find each game's piece in the same place. **No earlier game is the template.** Each
area's pattern comes from the game that does it best, and every game moves to it.

Load this skill to start a port or to move a game to the shared shape. Load the skill each step
names before that step's first edit. Read the lessons first: `make lessons ARGS=port-game`.

## 1. The target, before anything

Read these three, in this order. They are the spec. This skill only routes to them:

1. `docs/porting-games.md` § The module structure and § One shape for every game. The folders,
   the module rules, and per area the pattern, its best example and where each game stands.
2. `docs/shooters-edge.md` § Adding a classic game: the checklist. The order of the steps, each
   naming its best example.
3. `docs/porting/README.md` and the system page of the step you are on. What is shared and where,
   the hook points, what each game gave every game, and what was left behind.

When a game's column in § One shape says Missing or Needs, that game is in debt (rows M93,
M106). Copy the area's Best example column, never the game the new one happens to resemble.

**A game on a technology already ported** (Return to Castle Wolfenstein and Enemy Territory on
Quake III Arena's) links that generation's kit, `kits/gen<N>` (`gen3` skill), and never the game it
came with. Its module writes only what the kit hands in: its field tables, its body and link
records, its move, its protocol's numbers, its own bots' brains and data. A part it needs that the
first game still holds moves into the kit first, in its own PR, with the first game's digests
unchanged. **A game that brings a new engine** (Doom 3, then Quake 4 on it) starts `kits/gen<N>`
beside its module from its first file and splits as it goes, never after
(`docs/porting/README.md` § The next games, in order).

## 2. Which source this session reads

Decide this first, because it binds the whole session (AGENTS.md § THREE LICENCE TIERS):

| You write | You may read directly | Otherwise |
| --- | --- | --- |
| The game's module (`<id>/`, GPL-2.0-or-later) | Its own source and community sources under v2 or later | |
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
| 3. The readers | `brush`, `morph` | A damaged file is refused with what is wrong |
| 4. The adapter | `classic` | The window, console, menus and labs ask through it alone |
| 5. The move and physics, its own copy in `defs/` | `move`, `shooter`, `determinism` | A golden over recorded steps holds it |
| 6. The picture: quality 0 pixel-matched, 1 to 10, `vid_ref` | `render`, `classic-compare`, `game-pictures` | Its comparison against the original's own frames passes at quality 0 (the original's reference checkout first: `classic-compare` § Quake III Arena's original, and the games after it) |
| 7. Models and animation | `morph`, `assets` | The game's models lab |
| 8. Its settings, each `same` or `own` | `console` | No undeclared clash, and its cvars file is in its module |
| 9. HUD and menus through `OwnLook`, over the engine's baseline pages | `ui`, `layering` § The baseline | Its `-hud` and `-menu` labs; no page the engine has (settings rows, config, controls, screenshots, recordings, server browser) written again |
| 10. Classic enhance on every stage | `classicenhance` | No stage reports zero on the full packs |
| 11–12. Rules in C++ in `server/`, and mods hosted | `progs`, `shooter`, `mod` | Bots play a match with a golden digest |
| 13. Its own bots behind the game seam; its `sebot` module | `bots`, `shooterbots`, `gen3` | Its bots lab; `cr_bots <id>` seats its original's bots in another game; `sebot connect --game=<id>` plays it (`docs/sebot.md` § A game's module) |
| 14. Recordings and network, black-box against the original | `net`, `replay` | Its interop lab: our client on its server, and its client on ours |
| 15. Remix, every `cr_` part both ways | `classic`, `classicenhance` | Each part is played by bots in another game with a digest |
| 16. The live map adapter | `replay` | The live map draws its items and players |

Every step: its rows in the ledger turned `done` in the same PR (`port-from-ledger`), its labs
run before and after (`labs`), and `make precheck` before the push (`commit`). A step that reads
another game (remix, a shared reader) also builds and tests each game alone (`-DSE_GAMES=<id>`,
strict by default: `docs/porting-games.md` § The rules a module is held to, rule 4).

## 4. Lift, never copy

Every piece goes through the `layering` skill's checklist first: its rung decides whether the
game writes it at all (the engine's baseline and the classic layer are not the game's to write).
Before a step builds anything, ask whether another game already has it (`port-from-ledger` § 2).
If two games would write it alike, it belongs in the classic layer, the kit or the engine, and the
move goes through `lift` (and through the clean room when it lands in MPL code). If it needs an
`if` on the game, it was never shared: keep it in each module (`docs/porting-games.md` § Do not
over-generalize). A game's own numbers and feel are never "improved" by a shared default.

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
