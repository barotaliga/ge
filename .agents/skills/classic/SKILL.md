---
name: classic
description: "Use for games/shooters_edge/classic in gameengine2: what only an imported classic game needs on top of the shooter kit (genres/shooter), kept apart so a shooter of our own links the kit alone. The content layer (content/: an install's search path over base, bundle and mod folders, packs, zips and loose files; each game's load order and startup configs; the open calls for maps, wall textures, models by kind, sounds, configs, place names and pictures, taking the game's content row as an argument) and the classic protocol family (protocol/: the net channel with its sequences, reliable resend, qport, rate and choke; info strings; the wire's sizes, quantization, fields and CRC-16); place names (locs: the .loc format, macros, the nearest place); the item tables' shapes and item roles with remix's swaps; the prediction on the original move; Quake II's view (bob, kicks, falls) and its own move (packed integer state over brushes); the classic look (app/look.hpp: r_look, the r_ cvars). Load it before moving a piece of a classic game out of genres/shooter (docs/goals/M60.md § M60j's survey says which pieces go)."
---

# classic

`games/shooters_edge/classic` (`ge::classic`) is the layer between the shooter kit and each classic game's
module: everything a classic game needs that a shooter of our own would not. It is Shooter's
Edge's own lower layer, not a genre module (only this game links it; `docs/goals/M73.md`), and
its headers are spelled `"shooters_edge/classic/<file>.hpp"`. A game's own numbers and pure
functions (its move, weapons, bodies, items, monsters' tables) live in that game's
`games/shooters_edge/<id>/defs/`, spelled `"shooters_edge/<id>/defs/<id>_<file>.hpp"`, built into
the same library (`ge_classic`) whatever `SE_GAMES` names; the layer and the defs include nothing
else of the game, and a module's `defs/` is the only part of it another module may include. Dependencies run
one way: `classic` uses `shooter`, `brush`, `morph` and `progs`; `shooter` never includes
`classic`, and `classicenhance` sits OVER `classic` (it reads the content row and the switches),
so `classic` never includes `classicenhance`: a game links classic enhance only for the cache it
bakes and reads (`shooters_edge/classic/enhance/cached.hpp`'s `content_cache`). Shooter's Edge links all three;
a new pure game links only `shooter`.

## What lives here

- `content/` (`ge::classic::content`): the search path, the load orders, the open calls, and
  the content row (`profile.hpp`: each game's base folder, packs, asset kinds and named files).
  Three rows: Quake, Quake II, Quake III Arena (zips in name order over loose files, no palette;
  its pictures by `open_picture`: TGA, the JPEG behind a `.tga` name, PNG, PCX). A kind a game
  has no files of has no ending and matches nothing; a named file it lacks is "". A row may land
  before its game row: the shell then finds and lists the install and opens nothing
  (`games/shooters_edge/client/game_folder.hpp`'s `plays`). The `content-open` lab
  (`labs/content_open_lab.cpp`) mounts a game folder by its row and opens every map, model,
  picture, sound and script in it: run it on the player's own install after touching a row, a
  load order or an open call (`labs content-open --basedir=<install> --game=<id>`).
  **Map packs** (`docs/levels.md` § Map packs): `find_file` opens `maps/<name>.pak` (any archive
  the engine reads; beside the map, or inside a mounted archive) through the shooter kit's slot
  (`shooter/map_pack_slot.hpp`) when a map's file is asked for and nothing mounted holds it, and reads the
  map's other files from it under everything mounted; `peek_file` for a look that must not swap
  the open pack; `content/map_pack_build.hpp` plans a pack from a map's needs
  (`brush/map_needs.hpp`) for `secli map pack`.
  **A game's materials** (`content/materials.hpp`): `open_materials(files)` reads every
  `scripts/*.shader` into one book (`brush/material.hpp`) in the order the game lists them
  (`files_as_listed`: the zip searched first first, a zip's files in its own order; never
  `files_in`'s name order: which of two definitions of a name is found depends on where their
  scripts stand in the listing), a picture or a video
  there by what the files hold. The `q3-shaders` lab (`q3/labs/q3_shaders_lab.cpp`) counts a
  folder's whole set (`labs q3-shaders --basedir=<install> [--name=<material>]`). The `q3-look`
  lab (`q3/labs/gpu_q3_look_lab.cpp`) draws one of the folder's maps by its materials
  (`brush/app/material_draw.hpp`) from the places players start at, or from the eyes of a folder
  of the game's own frames (`--orig=<folder>` of `<view>.png` and `<view>.json`), and scores each
  view: `labs q3-look --basedir=<install> --map=<name> [--orig=<folder>]`. The `se-q3-world`
  lab (`q3/labs/gpu_se_q3_world_lab.cpp`) draws the same views through the window's own frame
  (`client/world_materials.hpp`) in both looks, with the same flags; the two labs share their
  views and scoring (`q3/labs/gpu_q3_views.hpp`), and with neither `--basedir` nor `--orig` both
  run on the set built in memory (`content/q3_set_fixture.hpp`: a 46 map with a scripted flame
  and a mirror). `app/q3_map_places.hpp` stands a 46 map's doors, lifts and portal cameras at
  rest from its entities.
- `enhance_switches.hpp` (`ge::classic`): the classic-enhance switches (the catalog, the values,
  the cvars), read by the look and whatever draws; classic enhance turns the bake ones into its
  pipeline's options (`classicenhance/switches.hpp`'s `apply_bakes`).
- `locs`, `item_tables`, `item_roles`, `predict_original`, `q2_view`, `q2_move`
  (`ge::classic`): the old
  games' formats, tables and views. A header names the kit types it reads by using-declarations
  (`using ge::shooter::Vec3f;`); a `.cpp` may use the kit's namespace.
- `app/look.hpp` (`ge::classic::look`, `ge_classic_app`): the picture every classic game shares.
- `protocol/` (`ge::classic::protocol`): the protocol family every classic game's own protocol
  shares. A game's own protocol (its version, ports, usercmd, move checksum) stays in its module
  (`games/shooters_edge/q1/net/qw_wire.hpp`).

## Moving a piece here

1. Check the survey (`docs/goals/M60.md` § M60j): is the piece classic-only, or would our own shooter
   want it? A mechanism a new game might choose (the classic move in floats, the movers) stays
   in `genres/shooter`; only each old game's numbers and formats come here.
2. `git mv` the files, rename the namespace (`ge::shooter::x` to `ge::classic::x`), the includes
   (`"classic/..."`), the tests (`tests/classic_<file>_test.cpp`) and their goldens.
3. Qualify any `ge::shooter` name the moved code used unqualified.
4. Goldens and lab digests unchanged prove the move (`make precheck`).
