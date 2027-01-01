---
name: files-names
part-of: files
description: "The folders, file names and formats of every kind of replacement in each game, and the exact order in which folders, pak files and loose files win."
---

# Names, formats and the order files win in

## Folders

`secli files <game>` prints them for this machine: the folder the game is in, and `your_files`, the one new files go in.

| Game | Its folder | Its packs |
| --- | --- | --- |
| Quake, QuakeWorld | `id1/` | `pak0.pak`, `pak1.pak` |
| Quake II | `baseq2/` | `pak0.pak`, `pak1.pak`, `pak2.pak` |
| Quake III | `baseq3/` | `pak0.pk3` ... `pak8.pk3` |
| Wolfenstein | `main/` | `pak0.pk3`, `sp_pak*.pk3`, `mp_pak*.pk3` |

- A game played from the user's own folder (Steam, GOG, an old install) keeps everything new in `se/` inside it:
  `Quake/se/id1/`. A game copied into Shooter's Edge's data folder keeps it in the game's folder itself. Both are laid out
  as the game's folder, and both are read.
- A mod or mission pack is a folder beside it (`Quake/hipnotic/`), and its files win over the game's while it is played.
  Files put in `id1` still show under a mod, where the mod has none of its own.
- To use a game that is somewhere else, for one command: `--fs_basedir_q1=<the folder that holds id1>` (`_q2`, `_q3`, `_rtcw`); new files then
  go in that folder's own `id1/`. To keep it: `secli games add`, or `fs_data_game` in the game's console with
  `cfg_save`.

## What a pack is

`.pak` and `.pk3` are archives: one file with folders inside, laid out as the game's folder. `.pk3` (and `.pkz`) is an
ordinary zip under another name. Read one with `secli pak ls <file>`, take a file out with `secli pak extract`.

## The order, first wins

Within each game folder; the mod's folder comes before the game's, and `se/` before the folder it is for.

| | Quake | Quake II | Quake III, Wolfenstein |
| --- | --- | --- | --- |
| 1 | loose files | packs with other names, last by name first | packs, last by name first (`zz-mine.pk3` is before `pak0.pk3`) |
| 2 | packs with other names, last by name first | `pak9` down to `pak0` | loose files |
| 3 | `pak9` down to `pak0` | loose files | |
| Archives read | `.pak .pk3 .pkz`, `.pk3dir` folders | `.pak .pk3 .pkz` | `.pk3 .pak` |
| `_` before its name | turned off | turned off | no meaning |

**Pictures are kinder.** For textures, skins, letters and status bar pictures, in every game:

1. the map's own folder (`textures/dm3/city4_2.png`), then the one for every map (`textures/city4_2.png`);
2. in each: `.png`, then `.tga`, then `.jpg`;
3. of one name: a loose file, then a **texture pack**, then the game's packs.

A texture pack is a `.pk3`, `.pak`, `.pkz` or `.zip` lying in the folder `textures/` itself (`id1/textures/hires.pk3`). Of two the
later by name wins, and `_` first turns one off, in every game. Skies, crosshairs, sounds, models and maps are not read
from there: those packs lie in the game's folder itself. `secli files add` puts each in the right one.

## Pictures

`.png`, `.tga` or `.jpg`, up to 8 times as wide and tall as the game's own (larger is made smaller). Transparent where the
picture is see-through: use `.png` or `.tga` for anything but walls. All names in lower case; a `*` in a texture's name is
written `#`.

| What | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| A wall | `textures/city4_2` | `textures/e1u1/floor1_1` | `textures/base_wall/concrete` |
| On one map only | `textures/dm3/city4_2` | `textures/base1/e1u1/floor1_1` | `textures/q3dm17/base_wall/concrete` |
| Water, lava | `textures/#lava1` | as a wall | as a wall |
| Letters | `textures/charsets/conchars` | `pics/conchars` | `gfx/2d/bigchars` |
| Status bar | `textures/wad/num_0`, `sbar`, `face1`, `inv_rlaunch` | `pics/num_0`, `pics/i_health`, `pics/w_rlauncher` | `gfx/2d/numbers/zero_32b`, `icons/iconw_rocket` |
| Console back | `gfx/conback` | `pics/conback` | `gfx/misc/console01` |
| Menu | `gfx/qplaque`, `gfx/ttl_main` | `pics/m_banner_main` | `menu/art/fight_0` |
| A model's skin | `textures/models/player_0` or `progs/player.mdl_0` | `players/male/grunt`, `models/monsters/soldier/skin` | `models/players/sarge/blue` |
| Crosshair | `crosshairs/<name>`, then `crosshair_image <name>` in the console | the same | the same |
| A sky | `env/<name>rt` and `lf ft bk up dn`, then `r_skyname <name>` | `env/<name>rt` ... | in the map's own shader |
| A map's picture | `levelshots/dm3` | `levelshots/base1` | `levelshots/q3dm17` |

Wolfenstein is as Quake III, with its own names: ask `secli files which wolfenstein <part of a name>`.

Beside any wall or skin, under its name and an ending: `_norm` its bumps (green up), `_gloss` its shine, `_luma` what
glows (on black). Each is optional; bumps and shine left out are made from the picture. Two textures can share a picture: a text file
`city4_1.link` that holds `city4_2.png`.

## Other files

| What | Where | Form |
| --- | --- | --- |
| A sound | `sound/` and the game's name for it: `sound/weapons/sgun1.wav` | `.wav`, 8 or 16 bit |
| A model | `progs/player.mdl`, `models/weapons/v_rail/tris.md2`, `models/weapons2/railgun/railgun.md3` | the game's own kind |
| A map | `maps/<name>.bsp`, or `maps/<name>.pak` with all its files | `secli map pack` makes one |
| Coloured light (Quake) | `maps/lits/<map>.lit` | `.lit` |
| Place names (Quake) | `locs/<map>.loc` | text |
| Music | `music/track02.flac` ... | `.flac`; `secli import <folder or disc>` makes them from `.ogg`, `.wav` or a disc |

## Make one yourself

1. `secli files which <game> <name>` for the real name and the size of the game's own.
2. Draw it at 2, 4 or 8 times that size, the same shape. Letters keep their 16 by 16 grid.
3. `secli files add <game> my.png --as=textures/city4_2 --yes`, or a folder of them laid out as above.
4. `secli files which` again: it must say the picture is the user's.
