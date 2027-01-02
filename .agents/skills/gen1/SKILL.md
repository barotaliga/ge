---
name: gen1
description: "Use for kits/gen1 in gameengine2: the first engine generation's file forms, shared by Doom and Doom II: a map's ten lumps read into one checked view (kits/sectors' rooms and walls, the things, the tree and its side-of-a-cut test, the grid of blocks, the sight table), pictures kept in columns, floors, patch lists and wall pictures put together from patches, sampled sounds, where a wall's picture hangs, the fixture writers and the gen1-map lab; and the generation's own rules of a body in a level: its sine table and list of chance, bodies and their blocks, walls, steps, drops, the slide, falling, paths, sight, auto-aim and shots, and of how things act: states and their actions, noise, a monster's look, chase and choice of attack, missiles thrown, bit for bit. Load it before adding to the kit, before a game's module reads any of these lumps, and to decide whether a piece belongs in the kit, the engine or the module."
---

# The gen1 kit

`kits/gen1/` (`ge_gen1`, namespace `ge::gen1`, GPL-2.0-or-later) reads the files of the games of flat
rooms and picture figures, Doom and Doom II, and moves bodies through their maps as those games do. It is named by its generation, never by a game, and it
names none: names, limits and tables are the module's, handed in (row M61; the ledger is
`porting/shooters-edge/doom-ledger-*.md`).

| File | What |
| --- | --- |
| `gen1/lump.hpp` | `LumpReader` (bounded reads, the refusal with the lump and the next step), eight-letter names, `same_name` |
| `gen1/map.hpp` | `Map`: the rooms and walls (`sectors::Form`, skill `sectors`), the things, the tree, `grid_lines`, `never_sees` |
| `gen1/read_map.hpp/.cpp` | `read_map` over the ten lumps (`kMapLumpNames`, which `vfs::lump_group` takes) |
| `gen1/tree.hpp/.cpp` | `left_of_cut`, `leaf_at`, `room_at` |
| `gen1/numbers.hpp/.cpp` | The sine table, `angle_to`, `quotient`, `rough_distance`, `Chance` with its two counters |
| `gen1/sides.hpp/.cpp` | Which side of a line, in the four ways the rules ask it; where two lines cross |
| `gen1/level.hpp/.cpp` | `Level`: the map in play, its bodies on their blocks' lists, `LevelHooks` (what the game is told) |
| `gen1/fit.hpp/.cpp` | `fits_at`, `move_to`, `settle`, `room_moved` after a floor or ceiling moved |
| `gen1/step.hpp/.cpp`, `gen1/slide.cpp` | A body's tic: `move_sideways`, `slide_along`, `move_up_down` |
| `gen1/path.hpp/.cpp` | `along_path`: lines and bodies on a straight way, nearest first |
| `gen1/sight.hpp/.cpp`, `gen1/aim.hpp/.cpp` | `sees`; `aim_along`, `aim_ahead`, `shoot_along` |
| `gen1/order.hpp` | `take_turns`: one list of everything that acts, oldest first |
| `gen1/cast.hpp/.cpp` | `Cast`: the game's lists of kinds and states; `make_body`, `enter_state`, `count_down` |
| `gen1/noise.hpp/.cpp` | `spread_noise`: who a room heard last |
| `gen1/monster.hpp/.cpp` | The actions `look`, `chase`, `face_target`; the ways it tries, when it strikes or shoots |
| `gen1/missile.hpp/.cpp` | `throw_missile`, `burst_missile` |
| `gen1/wall.hpp/.cpp` | `hang_pictures`: a line's two picture flags turned into the edges the form hangs pictures by |
| `gen1/picture.hpp/.cpp` | Pictures in columns (`read_picture`, `flatten`) and floors (`read_flat`) |
| `gen1/texture.hpp/.cpp` | The patch list, the wall picture lists, `find_texture`, `build_texture` |
| `gen1/sound.hpp/.cpp` | Sampled sounds; `body` leaves the padding out |
| `gen1/pixels.hpp` | A stand-in for the engine's own (M61ag): add nothing to it |
| `gen1/write.hpp/.cpp` | Lumps for tests, and `sample_map`, two rooms |
| `gen1/labs/gen1_map_lab.cpp` | The `gen1-map` lab: a map from above with its floors; with `--archive=<file>` every lump of these kinds read |

## What belongs here

Only the generation's own file forms, its own move, sight and aim, how its things act, and the quirks that come with them. The maintainer's rule
(2027-01-02): what another game could use goes lower.

- **Anything drawn or animated is the engine's**: sprites with sides, palette pictures and their
  light, the shadow look. The kit reads names and bytes into the engine's types.
- **Rooms and walls**, the 3D converter and the machine that moves rooms are `kits/sectors`, shared
  with later games. This kit fills the form in and adds only what its file has more.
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
- **A rule that looks wrong is right.** Recordings play to their end only on these exact numbers: a step
  is halved going east or north only, a path misses a block at a corner, sight mixes a level line's
  height with a place's x. Before changing one line of the move, sight or aim, have a comparison with
  the original that fails; a tidier rule that passes `make test` can still part from it.
- **Every draw of `Chance::play` is a rule.** One more, one less or one in another place parts a recording
  from its game. A new rule says how many it makes and when, and its test asks `play_place`.
- **A try of a place has effects.** `fits_at` takes items and lets a missile do its harm even when it
  then refuses. Never call it to ask.
- **The lists' order is play.** Bodies of a block are met newest first, a moved body is newest again,
  and a game saves the order with the level.
- **Names that repeat**: the first wall picture of a name wins, the last lump does (the search path).

## Checking

`make test T=gen1`, then the lab over real archives (Freedoom's two are free:
`https://freedoom.github.io`; keep them outside the tree):

```sh
make lab LAB=gen1-map ARGS="--archive=<dir>/freedoom1.wad --map=E1M1"
```

`tests/golden/gen1_course.txt` holds a hand-made map with what was measured on it of the generation's own
program: 182 looks and 1920 aims.

`refused` and `broken-forms` must be 0 (the table's last four columns count what is odd in each map), and the picture's floors must reach every wall.
