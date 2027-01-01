# Your own textures

Put your own high-resolution textures in a game's folder and they are drawn in place of the game's.
It works the same way in Quake, QuakeWorld, Quake II, Quake III and Return to Castle Wolfenstein.
Each texture can also bring its bumps, its shine and its glow. Whatever you leave out is made from
your picture.

The quick way, for a pack you downloaded:

```
secli files check quake ~/Downloads/textures.zip        what it holds that your game has; writes nothing
secli files add quake ~/Downloads/textures.zip --yes    puts it in the right place
secli files which quake city4_2                         which file is drawn, and what lies behind it
secli files remove quake textures                       takes it out again
```

It copies pictures, sounds and models, whichever way the pack was packed, and never runs or changes
anything of yours. The rest of this page is for doing it by hand, or for making your own.

## Where

Everything goes under the game's own folder in the data folder (type `path` in the console to see
where the game reads its files; on a Mac it is in
`~/Library/Application Support/gameengine2/shooters_edge/data/` unless you chose another):

```
q1/id1/                          Quake and QuakeWorld
  textures/
    city4_2.png                  this texture on every map
    city4_2_norm.png             its bumps (a normal map)
    city4_2_gloss.png            its shine
    city4_2_luma.png             what glows on it
    dm3/
      city4_2.png                the same texture on dm3 only: it wins there
    #lava1.png                   a name with * in it is written with #
    models/
      player_0.png               a model's first skin
    charsets/
      conchars.png               the letters: the console, chat and menus
    wad/
      num_0.png                  the status bar's pictures, by the names in the game's gfx.wad
      sbar.png
    my-textures.pk3              a whole pack, left as you got it
    dm3.pk3                      any name works
  progs/
    player.mdl_0.png             a model's first skin, beside the model: the same thing
q2/baseq2/
  textures/
    e1u1/
      floor1_1.png               Quake II keeps its textures in folders of their own
      floor1_1_norm.png
    base1/
      e1u1/
        floor1_1.png             on the map base1 only
  pics/
    conchars.png                 the letters
    num_0.png                    the status bar's pictures
q3/baseq3/
  textures/
    base_wall/
      concrete.png               Quake III: a loose file is enough, no pk3 needed
      concrete_norm.png
    q3dm17/
      base_wall/
        concrete.png             on q3dm17 only
    my-textures.pk3
  models/players/sarge/
    blue.png                     a player's skin
    blue_norm.png                its bumps, beside it
rtcw/main/
  textures/
    castle_wall/
      castle_c31.png             Wolfenstein: as in Quake III, a loose file is enough
      castle_c31_norm.png
    escape1/
      castle_wall/
        castle_c31.png           on escape1 only
    my-textures.pk3
  models/mapobjects/skull/
    skull.png                    a model's skin
```

- **Letters** (a charset) are one square picture of 16 by 16 letters. Makers name it after themselves:
  name yours `conchars.png`, or `secli files add quake povo5.png --charset --yes`. The bars and the letters
  are read when the game starts.
- Quake III's and Wolfenstein's menus, letters and status bars work the same way, under the names
  their packs give them (`q3/baseq3/menu/art/fight_0.png`, `q3/baseq3/gfx/2d/bigchars.png`).
- A picture is `.png`, `.tga` or `.jpg`. It may be up to 8 times as wide and tall as the game's own;
  a larger one is made smaller to that.
- **Texture packs** are `.pk3`, `.pak`, `.pkz` or `.zip` files lying in `textures/`. It does not matter
  how one was packed: `textures/city4_2.png`, `city4_2.png`, `some pack/textures/city4_2.png` and
  `id1/textures/city4_2.png` inside it all mean `textures/city4_2.png`, and a folder named after a map
  is for that map. The pack's own name means nothing. Put a `_` first in its name to turn it off.
- When the same texture is there more than once, the one for the map wins over the one for every map;
  then a loose file wins over a pack, and of two packs the later by name.
- Several textures can share one picture: a text file `city4_1.link` that says `city4_2.png`.
- New files are seen at the next map (or type `r_reload`).
- A server that checks everyone's files (a pure server) shows only the game's own textures. A game
  you start yourself always shows yours.

## Bumps, shine and glow

Beside `city4_2.png`, with the same name and one of these endings:

| Ending | Also read as | What it is |
| --- | --- | --- |
| `_norm` | `_normal` | The normal map: red to the right, green **up**. Its alpha, when it has one, is the height |
| `_bump` | `_height` | The height as a grey picture, white the top. Without a `_norm` the bumps are made from it |
| `_gloss` | | The shine: bright is polished, dark is dull |
| `_rough` | `_roughness` | The same the other way round: white is dull. It wins over `_gloss` |
| `_luma` | `_glow` | What gives light by itself, in its own colours, on black |

Every one is optional, and each may lie in any of the places the texture itself may. They also work
alone: `city4_2_norm.png` with no `city4_2.png` gives the game's own texture your bumps. If a normal
map looks pressed in where it should stand out, its green is the other way: turn that channel over.

**What you leave out is made for you.** When a texture of yours has no bumps or no shine of its own,
they are made from your picture beside the game, a second or so each, the first time a map uses it;
the map is drawn again when they are done. They are kept in `own-textures/` in the cache folder, apart
from the game's own enhanced textures, so running `enhance` never touches yours. A glow is never
guessed: a wall glows only where `_luma` says so. Water, lava and the sky get no bumps.

The bumps, the shine and the glow go with `r_textures_upscale`, so with **QUALITY 0** your
pictures are still drawn, but flat, as the game first drew its own. `r_relief 0` turns off all bumps alone.

Not read: a pack's shirt and trouser colours (`_shirt`, `_pants`), its mirrors (`_reflect`) and
coloured shine. A coloured `_gloss` is read by its brightness. In Quake III and Wolfenstein a
few models begin with a moving reflection or have holes in them (the armours, the ammunition boxes,
a chain): they take your pictures but keep the game's own shine, with no bumps and no glow of yours.
Wolfenstein's characters take your pictures and your glow, but no bumps yet; its weapons and items
take them all.

## For agents

`secli files` is `games/shooters_edge/cli/files.cpp` over `classic/content/own_packs.hpp` (a pack sorted, put in and
taken out) and `known_pictures.hpp` (every picture name a game has, with its size); the players' agents read
`games/shooters_edge/cli/skills/files/` (M228). `games/shooters_edge/classic/content/own_pictures.hpp` finds the files, `own_maps.hpp` beside it reads
the maps, `kits/bsp/surface_maps.hpp` lays them into a map's atlas, `client/world/own_thing_maps.hpp` puts
them on the models of a game drawn by materials, and `enhance/own_maps.hpp` makes the missing ones (`client/world/own_maps_job.hpp` runs it beside the
game). The rows are in [`docs/goals/M152.md`](goals/M152.md).

## The upscaled graphics in ezQuake, or for a friend

Everything Shooter's Edge upscales of a game can be taken out as one file:

```
secli upscale quake --out=quake-upscaled.pak
```

A name ending in `.pak`, `.pk3`, `.pk4`, `.pkz` or `.zip` gives one file, any other name a folder. It takes what is upscaled
already, makes the rest and says how far it is. It can be stopped and run again: it goes on where it
was. It writes over nothing unless you add `--replace`. `quakeworld`, `quake2` and `quake3` work the
same way.

One map alone:

```
secli upscale quake --map=dm3 --out=dm3.pk3
```

That holds the walls, floors, liquids and sky of dm3 and nothing else, and changes no other map. It is
about 2 MB; everything of Quake is about 94 MB.

- **In ezQuake**: put the file in the `qw` folder (or in `id1`) and start it. It takes `.pak`, `.pk3` and
  `.pk4`. Then type in its console `gl_lightmode 0; gl_consolefont conchars; vid_restart`: ezQuake shows
  replaced walls a quarter darker without the first, and the second is for the new letters.
- **To a friend**: send them the file. They need their own Quake: none of the game's own files are in
  it, and nothing about your computer.
- `--no-sounds` leaves the sounds out. ezQuake tells other players about changed sounds of weapons
  and items (`f_modified`), and some leagues do not allow them.

The same files lie loose in the cache folder (`secli path enhanced`), in each game's `upscaled/`, under
the names ezQuake looks for: that folder can be copied as it is, but it is several times larger.
