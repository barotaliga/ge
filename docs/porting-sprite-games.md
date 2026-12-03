# Porting a sector-based sprite shooter

For whoever brings the first **sector-based sprite shooter** into Shooter's Edge: the family of
early-1990s shooters whose maps are a flat plan of rooms with a floor and a ceiling height, and
whose monsters, items and held weapons are flat pictures. `docs/porting-games.md` says where each
piece of any classic game lives; this page is the research for this family, kept so the port can
start from it. It is the M61 row (`docs/goals/M61.md`). Nothing here is built yet. § Checked
against the engine (2026-11-30) says what the engine has gained since this was first written and
how the plan changed for it; § Where each piece lives places every piece in the module layout
of the module split (M60).

**Its settings keep their own meanings.** This family's console names (its `crosshair`, gamma,
sound and mouse settings) are settled name by name from its source before any is registered,
then registered in the game's own layer as the same setting, its own meaning or its own spelling
(`docs/porting-games.md` § One name, one meaning). A name another game already has is never
reused for this family's meaning by accident: the window prints the clash and its test fails.

**The verdict: viable.** The maps convert into real 3D geometry and play both ways; sprite
figures and sprite weapons fit the engine's sprite pass and view model; the file formats are small
and publicly documented. The work is bigger than Quake II's port because the map and the move
are a different family, not a new version of one. The hard parts are named in § Risks.

## What the family is

| Piece | What the files hold |
| --- | --- |
| The archive | One lump directory (an `IWAD` for the game, `PWAD`s over it); a later lump of the same name wins; marker lumps bracket the sprites (`S_START`..`S_END`) and the flats (`F_START`..`F_END`) so a `PWAD` adds to those ranges instead of replacing them |
| A map | A marker lump and its lumps: `THINGS` (start spots, monsters, items), `LINEDEFS` (walls, with flags, a special and a tag), `SIDEDEFS` (a side's three textures and offsets, its sector), `VERTEXES`, `SECTORS` (floor and ceiling heights and flats, light level, a special and a tag), and the prebuilt `SEGS`, `SSECTORS`, `NODES`, `REJECT` and `BLOCKMAP`. Later games of the family add an extended binary form (a line's arguments, a thing's height) and a text form |
| Wall textures | Built at load from patches: `TEXTURE1`/`TEXTURE2` place `PNAMES`' patches on a canvas |
| Flats | 64 x 64 raw palette indices, for floors and ceilings |
| Pictures | The column-post format: per column, runs of opaque pixels; the gaps are transparent. Patches, sprites, the status bar and menus all use it |
| Sprites | Named by four letters, a frame letter and a rotation digit: `0` is one picture for every angle, `1`..`8` are eight views 45 degrees apart; one lump may serve two rotations mirrored (`A2A8`) |
| The palette | `PLAYPAL`, 14 palettes of 256 colours (the normal one, red tints for pain, gold for pickups, green for the radiation suit); `COLORMAP`, 34 maps of 256 indices (32 light levels, the invulnerability map, black) |
| Sounds | 8-bit unsigned mono with a small header (format, rate, count), mostly at 11025 Hz |
| Music | A compact MIDI form, played on an FM chip through an instrument bank lump, or as General MIDI |
| Demos | Input recordings: one command a tick per player, at 35 ticks a second, replayed by running the game again |

Every format above has a public specification; read those freely. The behaviour (what each line
special does, the monsters' thinking, the weapons' numbers, the move) comes from the original
program, whose source is GPL (its release carries the GPL v2 text, so any version applies), so it
is read directly for the port's code, which lands in the GPL directories (AGENTS.md § THREE
LICENCE TIERS; a session that reads it writes only GPL-2.0-or-later code), and what was learned goes into notes under
`porting/`. The first round of those notes is kept: the move, blocking,
auto-aim, every line and sector special with its speeds and waits, sight and sound, randomness,
demos, the lockstep network play, the drawing rules, the held weapon and every monster's size,
health and attacks (`porting/shooters-edge/sector-family.md`).

## The maps: one file, two worlds

A sector map is 2.5D: no room over a room, every sector's floor and ceiling flat (slopes come in
later games), walls always vertical. That turns into 3D cleanly.

**The converter** (a plugin, `genres/sector/`, so every game of the family shares it):

1. Each sector's outline is walked from its sides into closed loops, with holes. Broken sectors
   (an unclosed loop, a line with the same sector on both sides) are mended or reported with the
   line's index.
2. Each sector is cut into convex pieces. The floor and ceiling become polygons at their heights;
   a sky ceiling is marked as sky.
3. Each side becomes up to three walls: the **middle** on a one-sided line, the **upper** and
   **lower** where two sectors' heights differ, and a masked middle (a grate) on a two-sided line.
   The pegging flags decide where each texture starts.
4. The convex pieces become brushes: a slab under each floor and above each ceiling, and the void
   outside the one-sided lines sealed. The converter writes them as **the map compiler's source**
   (`genres/brush/compile/source.hpp`: brushes and entities, the same source a `.map`, a plan or
   an SVG floor plan gives), and the compiler builds a real brush map of it: the tree, the seal
   (a leak is refused with where it is), the faces, the clip hulls for the first classic game's
   move (version 29) or the brushes for Quake II's (version 38), and the light with shadows. From
   there the converted map is any other brush map: the renderer, both 3D moves, the bots' nav,
   the overview, brush detail and remix take it unchanged.
5. Every sector a special can move (a door, a lift, a crusher, a stair, a floor) becomes its own
   brush entity, which the compiler makes a model of its own (`*1`, `*2` ...): a door is the
   ceiling slab, a lift the floor slab, its sides wearing the walls' textures that the move
   uncovers. The movers kit (`genres/shooter/mover_motion.hpp`) moves them on the server's frames
   to the heights the sector machine sets.

**One sector machine drives both worlds.** The specials (doors, lifts, crushers, rising stairs,
moving floors and ceilings, teleporters, switches, light effects, scrolling walls) run in one
place that changes sector heights and light levels on the game's tick. The family's own move
reads those heights; the 3D world moves its brush models to them. A sector's light level and its
effects (flicker, glow, strobe) become light styles.

**Played as it was** (the family's game module): the original move on the 2D plan, in 16.16 fixed
point at 35 ticks a second. Actors are circles on the plan that block one another as if infinitely
tall in Quake; a step is up to 24 units; there is no jump and no looking up or down, and
shots find their height by auto-aim, the vertical slope to a target in the line of fire. The
`REJECT` table and the line of sight decide what a monster sees. Its random numbers come from the
game's own fixed table, which fits the determinism rule as it is (integers, no libm).

**Played under the first classic game's move**: the same map, its 3D brushes and the shooter
plugin's move, free aim, jumps and rocket jumps. Scale nearly matches (both players stand 56 units
tall and 32 wide), but the family runs far faster (about 290 units a second walking, 580 running and nearly 750 running diagonally, with no air control and no fall damage) and climbs 24-unit steps where the first classic
game climbs 18; the remix sets the step height from the map's family. Maps never built for jumping
may let a player out of bounds over a wall top or onto a sky ceiling; the converter can raise an
invisible clip over a sky-walled outdoor area.

**One conversion, a fit per move.** The geometry is converted once; what depends on the move
is a thin fitting pass over it, chosen by the move the match runs (`cr_physics` in remix):
- **The first classic game's move** traces three fixed hull sizes, so the brushes are compiled
  into those clip hulls (the map compiler already does). Its 18-unit step cannot climb the
  family's 24-unit stairs: the fit lays an invisible clip ramp up each such stair, or raises the
  step height for the map.
- **Quake II's move** traces any box against the brushes directly, so no hulls are compiled;
  its step is 18 units too, so the same stair fit applies, and its crouch needs no change.
- **The family's own move** uses the 2D plan and needs no fit.
- **Both 3D moves** get the clip brushes over sky-walled areas, and may get a scale on the map
  (the family runs much faster, so its rooms feel small at the classic moves' speeds); a scale
  is one number the fit applies to every coordinate, held per map family.
- **Items** are swapped by role whatever the move (`docs/porting-games.md` § Remix); the fit only
  places them, since the family's things have no height and stand on the floor below them.

**Map tricks to keep**: self-referencing sectors (deep water, invisible bridges), a missing texture
that floods a floor into view, two sky sectors whose shared upper wall is never drawn, and lines
that only block monsters or only the player. Each is a rule in the converter with a test map.

## Sprite monsters and sprite weapons

- **Figures**: a sprite family reads into `genres/morph`'s sprite form with eight rotations and
  their mirrors, and the engine's sprite pass (`engine/render/sprites.hpp`) stands it `upright` and
  picks the rotation from the angle between the eye and the figure's heading. Under free aim a
  figure seen from far above looks flat; classic enhance can add a generated depth for its light,
  and a figure stays a picture by design.
- **Remix**: a sprite monster walks a first-classic-game map (it is a box and a picture, so the
  shooter's trace and bots take it), and a 3D monster walks a converted sector map. The family's
  monsters keep their own thinking in their own module; remix reaches them by role.
- **Sprite weapons**: the held weapon is a picture at the bottom of the screen that bobs and plays
  its frames; it goes in the view model's slot (`engine/viewmodel`) as a flat layer, so the player
  switches between it and a 3D weapon with one setting.
- **Classic enhance on sprites**: the trained upscaler that enhances textures takes the pictures
  too (the alpha comes from the column gaps); the height and normal maps it already makes let a
  sprite weapon and a sprite figure catch the scene's light and the muzzle flash; the palette's
  bright colours, which no light level of `COLORMAP` darkens, become the glow map. Each is one
  classic-enhance switch, as every effect is.

- **3D figures and items in a sector map**: the converted map is real 3D, so another game's 3D
  models stand in it as they do in their own maps. To sit them in the family's look, the classic
  look's palette and banded-light pass covers the whole frame, models included; a switch can go
  further and bake a 3D model at load into eight rotations of pictures at the family's pixel
  size, so it is drawn as a sprite like the rest. What an item does comes from the game that
  owns the rules (§ Remix in `docs/porting-games.md`), never from how it is drawn.

## The look and the sound

- **The classic look**: light falls off with distance through `COLORMAP`'s levels, banded, and the
  palette tints for pain and pickups cover the screen. Both fit a post pass over the palette.
  The partial-invisibility smear is a screen-space shimmer behind the figure.
- **The enhanced look**: the baked light per sector, the engine's dynamic lights, shadows and
  sky. The sky texture is a band around the horizon that repeats four times, drawn as a panorama.
- **The pixels** were drawn for a 320 x 200 screen shown at 4:3, so each was 1.2 times taller than
  wide; drawing square changes nothing in play, and the classic look can stretch it back.
- **Sounds** are sampled voices; classic enhance's sound stage takes them to 48 kHz.
- **Music** needs a MIDI sequencer and an FM voice built on the engine's synth (`engine/audio`),
  playing the instrument bank lump's patches, so any game can play MIDI. The well-known FM chip
  emulators are under GPL or LGPL, so ours is written here.

## Where each piece lives

The module split (M60l, `docs/goals/M60.md`) gives each classic game a folder, a library and a
licence of its own, picked at build time (`SE_GAMES`), behind one game module table that the
shared code calls instead of asking which game runs. The family's first game (Doom, phase 1.4)
lands as one more row of that table and touches no other game's module.

| Layer | The family's pieces | Licence, and what may be read for it |
| --- | --- | --- |
| Engine | The lump directory (`IWAD`/`PWAD`, its marker ranges) beside the wad reader in `engine/vfs`; the MIDI sequencer, the compact MIDI form and an FM voice in `engine/audio`, beside the music player | MPL: written from the public format specifications and the FM chip's datasheet only, never from the game's source (`clean-room` skill when a behaviour is only in the source) |
| Shooter kit (`genres/shooter`) | Unchanged: the movers kit runs the sector machine's brush models, the rules runner's seam takes the module's rules, `map_spec` and the bots' view see the converted map | GPL-2.0-or-later, as today |
| Bots (`genres/shooterbots`) | Unchanged: the nav is built on the converted brush map as on any other; the game's arsenal and maps' book come from the module | GPL-2.0-or-later |
| Classic (`games/shooters_edge/classic`) | The content row (`content/profile.hpp`) and load order for the family's archives; its items' roles in `item_roles` (the game's `Reads` and `Spawns` lists); its palettes and light maps (14 palettes, 34 light levels) beside Quake's one palette and 64 | GPL-2.0-or-later |
| `genres/sector/` (new, GPL) | The map reader (binary, extended and text forms) with refusals by line, the converter to the compiler's source, the sector machine (specials and light effects), the 2D move and its blockmap | GPL-2.0-or-later (`LICENSE.md`); the source is read directly |
| `genres/morph` | The column-post pictures, the sprite families with eight rotations and their mirrors, the textures built from patches | GPL-2.0-or-later |
| `games/shooters_edge/classicenhance` | The upscaler, depth and glow on sprites and flats; its switches in `games/shooters_edge/classic/enhance_switches.hpp` | GPL-2.0-or-later |
| Game module (`games/shooters_edge/doom/`, `shooters_edge_doom`, `SE_GAMES=doom`) | Its row of the module table; its rules, monsters and their thinking, weapons' numbers, the specials' table, animated textures and switch pairs by name, its menus and status bar, its settings in its own layer, its input demo format (`.lmp`) | GPL-2.0-or-later (`LICENSE.md`); the source is read directly. Includes plugins only, never another game's module |

What the module table asks of it, by the entries the split names (`/mnt/project-files/m60/b2-map.md`
lists them for Quake II): make its rules, its net game (the native protocol, M18x, so the family
plays over the same server, TV and hub as every other game), its demo reader, its look of an
entity, its held weapon (the 2D layer below), its bar, its bots' arsenal and nav move, its manual
rows, and its remix entries (its monsters on another game's rules and theirs on its own, its arms,
its items by role). The original's lockstep network play is not ported: matches run on the
engine's server like every other game's.

## Risks

| Risk | Weight | What answers it |
| --- | --- | --- |
| Demos playing back as recorded need every rule exact to the bit, bugs included | High | Choose the parity goal first: the spirit (fun, close) first, exact only if old demos must play. The fixed-point sim makes exact possible later |
| Converting real maps: broken sectors and tricks | Medium | The converter's rules, a lab that converts every map of the player's own files and reports each failure by line |
| Moving sectors as brush models where several sectors share a move or a special changes a sector's floor texture | Medium | The sector machine owns the heights; brush models follow; a texture change swaps the slab's material |
| Maps played with jumps and free aim break their intended routes | Medium | Clip brushes over sky areas; accepted as remix |
| Music without an FM chip emulator | Medium | Our own FM voice; General MIDI as the fallback |
| Licensing of the data | Low | The player brings the game's files; the free shareware file may sit in the project folder for labs, never in the tree |
| The original's source is GPL | Resolved | The port lands in the GPL-2.0-or-later directories; the source is read directly, code copied closely keeps its notice |

## Checked against the engine (2026-11-30)

The plan was written on 2026-11-15. What the engine has gained since, and what each changes:

| Piece | The plan said | The engine now | The change |
| --- | --- | --- | --- |
| Map to 3D | Brushes fed to the trace's hulls and lit by the bake | The map compiler (`genres/brush/compile`): a plan or a `.map` to a version 29 or 38 map with hulls, light and brush entities, and the reader back to source | The converter writes compiler source; no hull or light code of its own |
| Movers | Moving brush models | The movers kit (`mover_motion.hpp`), Quake II's movers on it bit for bit | Sector specials drive the kit's movers |
| The archive | Lump directory "beside its wads" | `engine/vfs/wad.hpp` reads Quake's `WAD2` only (32-byte entries, typed lumps) | A second reader for the 16-byte `IWAD`/`PWAD` directory and its marker ranges; the ledger's "its archive read" was too strong |
| Palette and light | Fits a post pass | `engine/vfs/palette.hpp`: one palette and a 64-level colour map (Quake's) | The family's 14 palettes and 34-level map are a second shape; the classic look's banded light (`games/shooters_edge/classic/app/look.hpp`) takes the level count as data |
| Sprites | Rotations in the sprite form | `genres/morph`'s `Sprite` is frames facing the viewer, no rotations; `engine/render/sprites.hpp` has `upright` | Eight rotations and mirrors added to the form; the pass picks the frame by the eye's angle |
| Held weapon | A flat layer in the view model | `engine/viewmodel` draws 3D forms with the hands and their light | A 2D layer is new: the picture, its bob and its frames, lit by the view model's light |
| Music | MIDI on an FM voice | `engine/audio/music.hpp` plays kept FLAC recordings | The sequencer and FM voice are still new; General MIDI on the synth's voices first |
| Items and remix | By role | `games/shooters_edge/classic/item_roles.hpp`: each game lists its items once | The family adds its two lists; no pairwise rows |
| Network, server, TV, hub, accounts | The shooter's shared machinery | The engine's server core, the native protocol (M18x), TV, the hub and accounts serve every shooter | The family plays over them; its own lockstep play is left out |
| Bots | Nav on the converted map | `genres/shooterbots` reads a view and `map_spec`, any brush map | Unchanged: the converted map is a brush map |
| Homes and licences | A game module | The module split (M60l): a folder, library and `LICENSE.md` per game, `SE_GAMES`, a module table | § Where each piece lives, above |
| Porting guide | `docs/porting-games.md` | `docs/porting/`: a page a system and the ledger | Each step keeps its system's page and the ledger's sector column current |

## The plan, when the port starts (after M60l's module split lands)

1. **Notes**: the remaining facts from the source (the specials' table in full, the monsters'
   state tables, the weapons' frames), kept in `porting/shooters-edge/sector-family.md`.
2. **The archive and the pictures**: the `IWAD`/`PWAD` directory, the column-post pictures, the
   patch textures and flats, the family's palettes; a content row and a lab that lists and draws
   a real archive of the player's files.
3. **The map in 3D**: the reader and the converter to compiler source, built into a version 29
   map; a `sector-map` lab that converts every map of the player's files, reports each failure by
   line, and draws one from inside, walked with the first classic game's move.
4. **The sector machine**: doors, lifts, stairs and crushers on the movers kit, light effects as
   light styles.
5. **The module**: `games/shooters_edge/doom/` as a row of the module table, its rules on the
   rules runner's seam, sprites with rotations, items by role, the 2D held weapon.
6. **Its own move**: the 2D move, auto-aim and the monsters at 35 tics, with goldens.
7. **Sound and music**, then classic enhance on all of it, then remix both ways.
