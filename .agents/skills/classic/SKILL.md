---
name: classic
description: "Use for games/shooters_edge/classic in gameengine2 (rung 4 of the layering skill): what every classic game shares below its module and a shooter of our own would not link, and each game's defs/ (its numbers and pure functions, the only part of a module another may include). The content layer (content/: the content row, the search path, load orders, open calls, materials, map packs, downloads, imports, the soundtrack, cinematics), the classic protocol family (protocol/: the channel, info strings, the wire, challenges, masters, address lists), the classic look (app/look.hpp: r_look, vid_ref, the r_ cvars), classic mode (vid_classic), the console in a game's glyph sheet, place names, item tables and roles, rulesets, video modes, visible weapons, teleporters foreseen, the stride view, the original-move prediction, flash blends, a third-family figure, held weapon and shot glow, a game's own config over the series' one. Load it before adding a content row or moving a piece of a game into the layer."
---

# classic

`games/shooters_edge/classic` (`ge::classic`) is the layer between the shooter kit and each classic game's
module: everything a classic game needs that a shooter of our own would not. It is Shooter's
Edge's own lower layer, not a genre module (only this game links it; `docs/goals/M73.md`), and
its headers are spelled `"shooters_edge/classic/<file>.hpp"`. A game's own numbers and pure
functions (its move, weapons, bodies, items, monsters' tables) live in that game's
`games/shooters_edge/games/<id>/defs/`, spelled `"shooters_edge/games/<id>/defs/<id>_<file>.hpp"`, built into
the same library (`ge_classic`) whatever `SE_GAMES` names; the layer and the defs include nothing
else of the game, and a module's `defs/` is the only part of it another module may include. Dependencies run
one way: `classic` uses `shooter`, `bsp`, `morph` and `progs`; `shooter` never includes
`classic`, and `enhance` sits OVER `classic` (it reads the content row and the switches),
so `classic` never includes `enhance`: a game links classic enhance only for the cache it
bakes and reads (`shooters_edge/classic/enhance/cached.hpp`'s `content_cache`). Shooter's Edge links all three;
a new pure game links only `shooter`.

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: weapons and figures worn in another game, guest maps, drawing, files and servers.
Each line there cost someone a round.

## What lives here

- **A game's maps' look** (`map_look.hpp`, `ge::classic::MapLook`): one row a game for what the
  shared drawing code needs to know of its maps (the living light, the lamps, the sky, the air, the
  models' light), found by the MAP's family and version, so a guest map keeps its own light. A new
  question about a game goes in its row, never in an `if` on a family or an id in `client/`.
- `content/` (`ge::classic::content`): the search path, the load orders, the open calls, and
  the content row (`profile.hpp`: each game's base folder, packs, asset kinds and named files).
  Three rows: Quake, Quake II, Quake III Arena (zips in name order over loose files, no palette;
  its pictures by `open_picture`: TGA, the JPEG behind a `.tga` name, PNG, PCX). A kind a game
  has no files of has no ending and matches nothing; a named file it lacks is "". A row may land
  before its game row: the shell then finds and lists the install and opens nothing
  (`games/shooters_edge/client/content/game_folder.hpp`'s `plays`). The `content-open` lab
  (`labs/content_open_lab.cpp`) mounts a game folder by its row and opens every map, model,
  picture, sound and script in it: run it on the player's own install after touching a row, a
  load order or an open call (`labs content-open --basedir=<install> --game=<id>`).
  **Map packs** (`docs/levels.md` § Map packs): `find_file` opens `maps/<name>.pak` (any archive
  the engine reads; beside the map, or inside a mounted archive) through the shooter kit's slot
  (`shooter/map_pack_slot.hpp`) when a map's file is asked for and nothing mounted holds it, and reads the
  map's other files from it under everything mounted; `peek_file` for a look that must not swap
  the open pack; `content/map_pack_build.hpp` plans a pack from a map's needs
  (`bsp/map_needs.hpp`) for `secli map pack`.
  **A game's materials** (`content/materials.hpp`): `open_materials(files)` reads every
  `scripts/*.shader` into one book (`bsp/material.hpp`) in the order the game lists them
  (`files_as_listed`: the zip searched first first, a zip's files in its own order; never
  `files_in`'s name order: which of two definitions of a name is found depends on where their
  scripts stand in the listing), a picture or a video
  there by what the files hold. The `q3-shaders` lab (`games/q3/labs/q3_shaders_lab.cpp`) counts a
  folder's whole set (`labs q3-shaders --basedir=<install> [--name=<material>]`). The `q3-look`
  lab (`games/q3/labs/gpu_q3_look_lab.cpp`) draws one of the folder's maps by its materials
  (`bsp/app/material_draw.hpp`) from the places players start at, or from the eyes of a folder
  of the game's own frames (`--orig=<folder>` of `<view>.png` and `<view>.json`), and scores each
  view: `labs q3-look --basedir=<install> --map=<name> [--orig=<folder>]`. The `se-q3-world`
  lab (`games/q3/labs/gpu_se_q3_world_lab.cpp`) draws the same views through the window's own frame
  (`client/world/world_materials.hpp`) in both looks, with the same flags; the two labs share their
  views and scoring (`labs/gpu_world_views.hpp`), and with neither `--basedir` nor `--orig` both
  run on the set built in memory (`content/q3_set_fixture.hpp`: a 46 map with a scripted flame
  and a mirror). `app/q3_map_places.hpp` stands a 46 map's doors, lifts and portal cameras at
  rest from its entities.
- `enhance_switches.hpp`, `enhance_games.hpp` (`ge::classic`): the classic-enhance switches (the
  catalog, the values, the cvars) and each switch against each game (works, partly, missing), read
  by the look and whatever draws. `enhance/` is the cache a game reads
  (`cached.hpp`'s `content_cache`, models, shells, held weapons, the palette).
- `app/look.hpp` (`ge::classic::look`, `ge_classic_app`): the picture every classic game shares;
  `classic_mode.hpp` the game as first made (`vid_classic`, set by `r_quality 0`);
  `video_modes.hpp` a game's numbered video modes on the window.
- What the games' windows share, each file's `ge:summary` naming it: `console_look` (the console
  in a game's glyph sheet over its backdrop), `glyph_caption`, `palette_picture`, `flash_blend`,
  `stride_view` (the walking view any classic game can draw), `teleporters` (foreseen by the
  client), `vweps` (visible weapons), `weapon_predict`, `predict_original` (prediction on the
  original move), `sky_typed`.
- The third family's drawing pieces any game on it reads: `figure_parts` (legs, torso and head
  baked into one model of whole-body runs), `held_parts` (a weapon joined from its weapon, hands
  and barrel files at the eye: a `.md3` held weapon is never read alone, it would stand at the eye
  and fill the view), `shot_glow`, `figure_art`.
- What the games' rules and servers share: `way_map` (a map file as a level the bots' way search
  walks, its doors, lifts and teleporters read), `locs` (place names, and the areas and points a map
  marks with `_place`: `map_places`), `target_words` (what is said to the player aimed at and to
  whoever hurt you last), `item_tables`, `item_roles`
  (remix's swaps by role), `gen3_spellings` (the third generation's setting, command and key
  names as ours, and its view size, `bind_gen3_view_size`), `gen3_map_switches` (its map
  picture settings, `add_gen3_map_cvars`; `add_gen3_sun_cvar` only for a game whose skies name a sun), a load order's `logo_film` and `intro_film`, `rulesets` (competition rulesets), `server_sheet`, `short_names`,
  `level_string`, `coop`, `game_configs` (a game's own config over the series' one).
  A header names the kit types it reads by using-declarations (`using ge::shooter::Vec3f;`); a
  `.cpp` may use the kit's namespace.
- `protocol/` (`ge::classic::protocol`): the protocol family every classic game's own protocol
  shares. A game's own protocol (its version, ports, usercmd, move checksum) stays in its module
  (`games/shooters_edge/games/q1/net/qw_wire.hpp`).

## Adding a content row

Everything that lists the classic games walks `kProfiles`. Before a new row lands, read every loop
over it (`grep -rn kProfiles games genres`) and decide each: found and listed (`install_of`,
`installs_near`, `fs_basedir_<id>`), played (`plays`: the game row exists; the take-in, remix), or
read by a stage that exists (classic enhance's `reads`). A kind of file the game lacks matches
nothing, and code that picked "the other game" by `!= q1` names its row by id. Prove the row on the
player's own install, every file: `labs content-open --basedir=<install> --game=<id>` and
`labs content-scan`; a count that is not "all" says whose the rest are.

## Moving a piece here

1. Run the `layering` checklist: is the piece what every classic game shares with one meaning, or
   would our own shooter want it? A mechanism a new game might choose (the classic move in floats,
   the movers) stays in `genres/shooter`; a piece of one engine generation's technology goes to
   its kit (`kits/gen3`); one game's numbers go to its `defs/`.
2. `git mv` the files, rename the namespace (`ge::shooter::x` to `ge::classic::x`), the includes
   (`"shooters_edge/classic/..."`), the tests (`tests/classic_<file>_test.cpp`) and their goldens.
3. Qualify every name the moved code found by its old enclosing namespace (`ge::shooter::Locs`),
   and compile every object, the tests' too, not only the game.
4. Goldens and lab digests unchanged prove the move (`make precheck`).
