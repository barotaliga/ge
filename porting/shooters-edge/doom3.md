# Doom 3 and Quake 4: the working notes

**A WORKING AREA**, like the rest of `porting/`: deleted when the ports end. This file covers
Doom 3 (M66, phase 1.7) and Quake 4 (M67, phase 1.8), which runs on Doom 3's formats. It records
what the two ports need from the module split (M60l) and the licence tiers (the maintainer,
2026-11-30), and it checks both against the engine as it stands. Nothing is built yet. Each row
splits into child rows by system when it starts.

## The sources and who may read them

| Source | Licence | Who may read it, for which code |
| --- | --- | --- |
| Doom 3's GPL release (2011), the BFG edition's (2012) | GPL-3.0-or-later with id's additional terms (GPL-3.0 § 7; the first child row quotes them into `LICENSES/` beside `GPL-3.0.txt`) | **Read directly only for Doom 3's own GPL-3.0-or-later module** (the maintainer, 2026-11-30), by a session that writes nowhere else: not the GPL-2.0-or-later plugins, not the engine, not another module. Every other destination takes its facts through the clean room (`clean-room` skill). |
| Quake 4's SDK (its game code, 2005) | An end-user licence, not GPL | **The clean room only, for every destination**, now and after the tiers. A reader session reads it and writes facts; the builder never opens it. Quake 4's engine was never released, so its engine behaviour is measured black-box by running the retail game, in the reader's session only. |
| Public format descriptions (the model, animation, map, area and material formats are widely documented as prose) | Prose, not code | Read and cited by anyone (the skill's "public format description" row) |

**Why the formats must not come from Doom 3's code.** Quake 4 uses Doom 3's formats. A later
shooter of our own could too. If a reader were written by reading GPL-3.0 code, it would have to
live in a GPL-3.0 directory. Quake 4's module would then depend on it, and every build with
Quake 4 would be GPL-3.0 as a whole. So the formats are written from public descriptions and
clean-room facts, and they live in the GPL-2.0-or-later kit, `kits/gen4`, that both games link. Only Doom 3's
own rules and game logic go in its GPL-3.0 module.

## Where each piece lives (the module split, M60l)

| Layer | Doom 3's and Quake 4's pieces | Licence, and what is read for it |
| --- | --- | --- |
| Engine (MPL) | Per-pixel lighting and shadows from every light (the renderer's light and shadow passes), interaction materials' stages on the GPU, the sound's emitters and shaders, the GUI surfaces drawn in the world | Clean room and public descriptions only |
| `kits/gen4` (GPL-2.0-or-later; the maintainer, 2026-12-16: one kit from its first file, instead of spreading these over `kits/brush`, `kits/morph` and `kits/progs`) | The text map (brushes, patches, entities), the compiled rooms and portals, the collision model; the skeletal mesh and animation formats into the engine's skinning; the material and sound scripts, the declarations' parser; the screens drawn in the world; the game script (`.script`) as data for a VM of our own; the network both games share | Public descriptions and clean-room facts |
| `games/shooters_edge/classic` (GPL-2.0-or-later) | The two content rows (`content/profile.hpp`: their base folders and packs), their words for remix (items by role, `LentArm` rows, sound names) | Public descriptions and clean-room facts |
| `genres/shooter`, `kits/shooterbots` (GPL-2.0-or-later) | Their moves on the kit, bots on their maps through `map_spec` and the bot view | Clean-room facts |
| Doom 3's module (`games/shooters_edge/d3/`, `shooters_edge_d3`, `SE_GAMES=d3`) | Its row of the game module table: its rules (monsters, weapons, triggers, the PDA, the scripted events), its HUD and menus as GUIs, its settings in its own layer, its demo format, its multiplayer's net game | **GPL-3.0-or-later** (`LICENSE.md` and the additional terms). Clean room until the rule changes. |
| Quake 4's module (`games/shooters_edge/q4/`, `shooters_edge_q4`, `SE_GAMES=q4`) | Its row: its rules (the campaign, the squad, the vehicles, its weapons), its HUD and menus, its multiplayer | **GPL-2.0-or-later** if it takes only the GPL-2 plugins above and nothing of Doom 3's module (modules never include one another). Clean room only. |

The checks hold:
- `tools/check-plugins.mjs` fails a GPL-2.0-or-later directory that depends on a GPL-3.0 one.
- No module includes another module.
- A build's licence follows `SE_GAMES`: with `d3` it is GPL-3.0-or-later, and without it GPL-2.0-or-later.

## Checked against the tree (2026-12-27)

What is built already, system by system, is `docs/porting/ledger.md` § Ready for the next games: the
Doom 3 and Quake 4 column. Largest first, what the port adds: every surface lit only by its lights,
each shadowed (the engine's); the rooms, portals and collision files; the game script; the material
conditions; the screens in the world; the skeletal readers; the sound scripts.

## Before the first file

The dry run of the first steps (row M115, 2026-12-27) followed `port-game` with only the docs in
hand. What it met:

| Needed | State |
| --- | --- |
| The licence files, the tier check, a build named by its tier | Built with Return to Castle Wolfenstein: `LICENSES/GPL-3.0.txt`, `tools/check-plugins.mjs`, `cmake/Licence.cmake`. Doom 3's additional terms still to be quoted in its folder's `LICENSE.md` |
| The player's own files, to run and to test against | **MISSING**: the shared folder holds no Doom 3. The maintainer brings `pak000` to `pak004` (the reference's `make data` fetches the 1.3.1 update), and `d3xp/` for the expansion. Until then `make demo-data` there fetches the free demo |
| The original running with agent tools (`classic-compare`), a checkout beside this one | In place: `niclaslindstedt/doom3` (1.3.1, `tools/agentshot.py`). It still lacks what the others have for monsters and timing (`agent_ents`, `agent_at`, `agent_key`, `agent_loadtimes`, `--ents`, `--shot-at`, `--fixed`, `--game`), the expansion is not built, and software rendering leaves black specks in its pictures. The session of tier 3 asks before it adds them there |
| Doom 3's release in `gpl-sources.json`, before any session reads it | Not listed yet: the first child row adds it |
| The ledger (`doom3-ledger-*.md`), each row marked kit or module | Not written: the first job after the three above (`port-from-ledger` § making a ledger). Rows from the clean room for the kit's half, from the source for the module's |
| Two sessions | One of tier 2 (kit, shared folders, engine asks) that never opens the source; one of tier 3 for the module. Asks go across in plain words (`port-game` § 7) |

## The order, when the port starts

`docs/shooters-edge.md` § Adding a classic game is the order; what is particular here:

1. The table above.
2. `kits/gen4` with its survey, its skill and its `PLUGINS` line (`port-game` § 7 Starting another
   kit); then the map, rooms, collision, material and model readers, each with a lab that reads the
   player's own files.
3. The engine's light and shadow passes, begun beside step 2: they decide quality 0. `vid_ref` has
   one classic look here, since the original has only one renderer; quality 0 is that look.
4. A served level drawn beside the original's frame, before the first monster or effect.
5. Doom 3's module: its rules, its HUD, its menus, its multiplayer, each played first through the
   calls a borrower uses, so its weapons, items and monsters go into the other games and theirs into
   it from the start.
6. Quake 4's module, on the same kit: its campaign, squad, vehicles and multiplayer.

## The reading rule (the maintainer, 2026-11-30)

Doom 3's GPL-3.0 source is read directly for code in Doom 3's own GPL-3.0-or-later module, and
through the clean room for everything else, the GPL-2.0-or-later plugins included. A session that
reads it implements nothing outside that module; a session that reads GPL-2.0-or-later source
implements nothing outside the GPL directories. Work on both sides is two sessions (`clean-room`
skill § One session, one tier; the router's licence tiers).

## Notes by child row

(Empty until M66 and M67 are split into their child rows.)
