---
name: gen1
description: "Use for kits/gen1 in gameengine2: the first engine generation's file forms, shared by Doom and Doom II: a map's ten lumps read into one checked view (the plan of rooms and walls, the things, the tree and its side-of-a-cut test, the grid of blocks, the sight table), pictures kept in columns, floors, patch lists and wall pictures put together from patches, sampled sounds, where a wall's picture hangs, the fixture writers and the gen1-map lab. Load it before adding to the kit, before a game's module reads any of these lumps, and to decide whether a piece belongs in the kit, the engine or the module."
---

# The gen1 kit

`kits/gen1/` (`ge_gen1`, namespace `ge::gen1`, GPL-2.0-or-later) reads the files of the games of flat
rooms and picture figures: Doom and Doom II. It is named by its generation, never by a game, and it
names none: names, limits and tables are the module's, handed in (row M61; the ledger is
`porting/shooters-edge/doom-ledger-*.md`).

| File | What |
| --- | --- |
| `gen1/lump.hpp` | `LumpReader` (bounded reads, the refusal with the lump and the next step), eight-letter names, `same_name` |
| `gen1/plan.hpp/.cpp` | Rooms and walls and nothing of a file's: corners, lines, sides, rooms, flags in our own terms; `finish_plan` works out a line's box and slant and each room's lines |
| `gen1/map.hpp` | `Map`: the plan, the things, the tree, `grid_lines`, `never_sees` |
| `gen1/read_map.hpp/.cpp` | `read_map` over the ten lumps (`kMapLumpNames`, which `vfs::lump_group` takes) |
| `gen1/tree.hpp/.cpp` | `left_of_cut`, `leaf_at`, `room_at` |
| `gen1/wall.hpp` | The height a wall picture's first row is at, for each part of a side |
| `gen1/picture.hpp/.cpp` | Pictures in columns (`read_picture`, `flatten`) and floors (`read_flat`) |
| `gen1/texture.hpp/.cpp` | The patch list, the wall picture lists, `find_texture`, `build_texture` |
| `gen1/sound.hpp/.cpp` | Sampled sounds; `body` leaves the padding out |
| `gen1/fixed.hpp`, `gen1/pixels.hpp` | Stand-ins for the engine's own (M61ai, M61ag): add nothing to them |
| `gen1/write.hpp/.cpp` | Lumps for tests, and `sample_map`, two rooms |
| `gen1/labs/gen1_map_lab.cpp` | The `gen1-map` lab: a map from above with its floors; with `--archive=<file>` every lump of these kinds read |

## What belongs here

Only the generation's own file forms and the quirks that come with them. The maintainer's rule
(2027-01-02): what another game could use goes lower.

- **Anything drawn or animated is the engine's**: sprites with sides, palette pictures and their
  light, the shadow look. The kit reads names and bytes into the engine's types.
- **Rooms and walls as a neutral form**, the 3D converter and the machine that moves rooms are
  shared with later games of rooms and walls (M61al): `plan.hpp` is kept clear of the file's
  meanings so that it can move there whole.
- **What a number means is the module's**: a line's kind, a room's kind, a thing's type, map names.

## Rules

- **The original's order and edges are kept, because its recordings depend on them.** Each block's
  list keeps its leading 0, which the games walk as line 0. A place exactly on a slanting cut is on
  its left. `left_of_cut` is the tree's test only: a body crossing a line, and a shot's path, are
  told by other tests that differ at the edges.
- **Two-sided has two meanings**: the flag (picture, shots, sight, sound) and a back side (a body's
  move). Ask the one the original asked.
- **A wall column of one patch ignores the patch's height in the picture** and runs on into the
  lump's bytes; a column of several is laid out. `BuiltTexture::wall` is for solid walls, `grate`
  for see-through ones, where the runs keep their own rows.
- **A reader refuses or hands back a whole view.** Nothing that walks a `Map` checks a number again.
  What is mended instead of refused is listed in `Map::mended`.
- **Names that repeat**: the first wall picture of a name wins, the last lump does (the search path).

## Checking

`make test T=gen1`, then the lab over real archives (Freedoom's two are free:
`https://freedoom.github.io`; keep them outside the tree):

```sh
make lab LAB=gen1-map ARGS="--archive=<dir>/freedoom1.wad --map=E1M1"
```

`refused` must be 0, and the picture's floors must reach every wall.
