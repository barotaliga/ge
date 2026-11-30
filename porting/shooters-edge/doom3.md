# Doom 3 and Quake 4: the working notes

**A WORKING AREA**, like the rest of `porting/`: deleted when the ports end. This file covers
Doom 3 (M66, phase 1.5) and Quake 4 (M67, phase 1.6), which runs on Doom 3's formats. It records
what the two ports need from the module split (M60l) and the licence tiers (the maintainer,
2026-11-30), and it checks both against the engine as it stands. Nothing is built yet. Each row
splits into child rows by system when it starts.

## The sources and who may read them

| Source | Licence | Who may read it, for which code |
| --- | --- | --- |
| Doom 3's GPL release (2011), the BFG edition's (2012) | GPL-3.0-or-later with id's additional terms (GPL-3.0 § 7; the first child row quotes them into `LICENSES/` beside `GPL-3.0.txt`) | **Today: the clean room for all code** (`clean-room` skill). The router (`CLAUDE.md`, the licence tiers) already lets v3 code be read for the GPL-3.0-or-later tier, in its own module only. The `clean-room` skill still lists Doom 3's v3 code as clean room "until the GPL side moves to v3". Bringing the skill in line is a decision for the maintainer (see § For the maintainer). Until then, nothing reads this source outside a reader session. |
| Quake 4's SDK (its game code, 2005) | An end-user licence, not GPL | **The clean room only, for every destination**, now and after the tiers. A reader session reads it and writes facts; the builder never opens it. Quake 4's engine was never released, so its engine behaviour is measured black-box by running the retail game, in the reader's session only. |
| Public format descriptions (the model, animation, map, area and material formats are widely documented as prose) | Prose, not code | Read and cited by anyone (the skill's "public format description" row) |

**Why the formats must not come from Doom 3's code.** Quake 4 uses Doom 3's formats. A later
shooter of our own could too. If a reader were written by reading GPL-3.0 code, it would have to
live in a GPL-3.0 directory. Quake 4's module would then depend on it, and every build with
Quake 4 would be GPL-3.0 as a whole. So the formats are written from public descriptions and
clean-room facts, and they live in GPL-2.0-or-later plugins that every game may use. Only Doom 3's
own rules and game logic go in its GPL-3.0 module.

## Where each piece lives (the module split, M60l)

| Layer | Doom 3's and Quake 4's pieces | Licence, and what is read for it |
| --- | --- | --- |
| Engine (MPL) | Per-pixel lighting and shadows from every light (the renderer's light and shadow passes), interaction materials' stages on the GPU, the sound's emitters and shaders, the GUI surfaces drawn in the world | Clean room and public descriptions only |
| `plugins/brush` (GPL-2.0-or-later) | The text map (version 2: brushes, patches, entities) and the compiled area and portal file; the collision model; the maps into the one map view | Public descriptions and clean-room facts |
| `plugins/morph` (GPL-2.0-or-later) | The skeletal mesh and animation formats (joints, weights, frames), their bounds; into the engine's skinning | Public descriptions and clean-room facts |
| `plugins/classic` (GPL-2.0-or-later) | The two content rows (`content/profile.hpp`: their base folders and packs), the material and sound shader text readers, the declarations' parser, items by role (`item_roles`) | Public descriptions and clean-room facts |
| `plugins/progs` or a new plugin (GPL-2.0-or-later) | Doom 3's game script (`.script`) as data for a VM of our own, as the QC VM runs QC | Clean-room facts (the language's semantics), public descriptions |
| `plugins/shooter`, `plugins/shooterbots` (GPL-2.0-or-later) | Their moves on the kit, bots on their maps through `map_spec` and the bot view | Clean-room facts |
| Doom 3's module (`games/shooters_edge/d3/`, `shooters_edge_d3`, `SE_GAMES=d3`) | Its row of the game module table: its rules (monsters, weapons, triggers, the PDA, the scripted events), its HUD and menus as GUIs, its settings in its own layer, its demo format, its multiplayer's net game | **GPL-3.0-or-later** (`LICENSE.md` and the additional terms). Clean room until the rule changes. |
| Quake 4's module (`games/shooters_edge/q4/`, `shooters_edge_q4`, `SE_GAMES=q4`) | Its row: its rules (the campaign, the squad, the vehicles, its weapons), its HUD and menus, its multiplayer | **GPL-2.0-or-later** if it takes only the GPL-2 plugins above and nothing of Doom 3's module (modules never include one another). Clean room only. |

The checks hold:
- `tools/check-plugins.mjs` fails a GPL-2.0-or-later directory that depends on a GPL-3.0 one.
- No module includes another module.
- A build's licence follows `SE_GAMES`: with `d3` it is GPL-3.0-or-later, and without it GPL-2.0-or-later.

## Checked against the engine (2026-11-30)

| Piece | The engine now | What the port adds |
| --- | --- | --- |
| Maps | `plugins/brush` reads the binary BSP families (29, BSP2, 38, 46); the compiler writes 29 and 38 from source | The text map version 2, the area and portal file, the collision model; no BSP tree to read |
| Models | `plugins/morph` reads vertex-animated families and skeletal `.iqm`; `engine/assets` skins on the CPU and GPU | The skeletal mesh and animation text formats onto the same skinning |
| Picture | The world renderer lights by lightmaps and a few live lights with shadows (M41v's Quake II blasts cast) | Every surface lit per pixel by every light and shadowed: the largest single piece, and the engine's (MPL) |
| Materials | The `.tex` recipes (`engine/texgen`), classic enhance's maps | The material text (stages, blends, conditions) as data |
| Game code | The QC VM and the compiled-module VM | A third program form: the game script, as data for a VM of our own |
| Sound | The synth's spatial voices, WAV and FLAC | The sound shaders (samples, volumes, falloff) as data; OGG decoding |
| Network | The native protocol (M18x), the server core, TV, the hub | Each game's own wire for its own clients (clean-room facts); ours on the native protocol |
| Homes | The module table (M60l, landing) | Two rows, two folders, two licences |

## The order, when the ports start (after M60l, M65 and M61)

1. The licence files and the check: `LICENSES/GPL-3.0.txt`, the additional terms, Doom 3's
   module folder with its `LICENSE.md`, and `check-plugins.mjs` refusing a v2 to v3 dependency.
   The maintainer's decision on reading Doom 3's source directly comes first (below).
2. The formats in the GPL-2.0-or-later plugins: the map and area files, the skeletal models, the
   materials and the declarations. Each has a lab that reads the player's own files.
3. The renderer's per-pixel lights and shadows in the engine.
4. Doom 3's module: its rules, its script VM, its HUD and GUIs, its multiplayer.
5. Quake 4's module, using the same plugins: its campaign, squad, vehicles and multiplayer.

## For the maintainer

The tiers make Doom 3's module GPL-3.0-or-later, and the router already lets v3 code be read for
that tier in its own module only. The `clean-room` skill still says that Doom 3's v3 code is clean
room "until the GPL side moves to v3", which was the plan the tiers replaced. The rule would become: Doom 3's source is read directly only for code in Doom 3's own
GPL-3.0-or-later module, and through the clean room for everything else. That change loosens a
guard, so it waits for the maintainer to make it. These notes follow the current rule meanwhile.

## Notes by child row

(Empty until M66 and M67 are split into their child rows.)
