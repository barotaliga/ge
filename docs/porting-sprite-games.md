# Porting a sector-based sprite shooter

For whoever brings the first **sector-based sprite shooter** into Shooter's Edge: the family of
early-1990s shooters whose maps are a flat plan of rooms with a floor and a ceiling height, and
whose monsters, items and held weapons are flat pictures. `docs/porting-games.md` says where each
piece of any classic game lives; this page is the research for this family, kept so the port can
start from it. It is the M61 row (`docs/goals/M61.md`), whose first game is Doom. § Checked against
the engine (2027-01-02) says what the engine has for it and what is new; § Where each piece lives
places every piece; everything the game does is listed, item by item with its home and its row, in
`porting/shooters-edge/doom-ledger-*.md`; § The order of work is that list as roadmap rows.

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
health and attacks (`porting/shooters-edge/sector-family.md`). The ledger holds the rest: each
kind of line and room, each thing with its runs of pictures, each screen, setting and message.

## The maps: one file, two worlds

A sector map is 2.5D: no room over a room, every sector's floor and ceiling flat (slopes come in
later games), walls always vertical. That turns into 3D cleanly.

**The converter** (in `kits/sectors`, from a neutral form of rooms and walls, so every sector game shares it):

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
   (`kits/bsp/compile/source.hpp`: brushes and entities, the same source a `.map`, a plan or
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

- **Figures**: a sprite family reads into the engine's set of frames with sides and
  mirrors (M61af), and the engine's sprite pass (`engine/render/sprites.hpp`) stands it `upright` and
  picks the rotation from the angle between the eye and the figure's heading. Under free aim a
  figure seen from far above looks flat; classic enhance can add a generated depth for its light,
  and a figure stays a picture by design.
- **Films**: its figures can be cast in one, but their faces and limbs do not act (`docs/porting/models.md`
  § Figures that can act says why): a picture has no surface to bend.
- **Remix** between sprite games and 3D games, both ways (weapons, items, monsters):
  [`docs/porting-cross-remix.md`](porting-cross-remix.md).
- **Sprite weapons**: the held weapon is a picture at the bottom of the screen that bobs and plays
  its frames; it goes in the view model's slot (`engine/viewmodel`) as a flat layer, so the player
  switches between it and a 3D weapon with one setting.
- **Classic enhance on sprites**: the texture grower that enhances textures takes the pictures
  too (the alpha comes from the column gaps); the height and normal maps it already makes let a
  sprite weapon and a sprite figure catch the scene's light and the muzzle flash; the palette's
  bright colours, which no light level of `COLORMAP` darkens, become the glow map. Each is one
  classic-enhance switch, as every effect is.

- **Another game's things in a sprite game** are always drawn as sprites made from their models,
  never as 3D, and a sprite is never turned into 3D. That direction is a later stage
  (`docs/porting-cross-remix.md` § A model drawn as sprites). What an item does comes from the game
  that lends it, never from how it is drawn.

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

Each classic game has a folder, a library and a licence of its own, picked at build time
(`SE_GAMES`), and is one row of each module table the shared code calls. `docs/porting/hooks.md` lists
every table and its members. Doom is `games/shooters_edge/games/doom/` (id `doom`) and Doom II
`games/shooters_edge/games/doom2/` (id `doom2`), two games that never include each other; Final Doom is two installs of Doom II's
(`docs/goals/M61.md` § Two games on one kit). What the two share is written once, in
`kits/gen1`, as `kits/gen3` is for the third generation: the kit never includes the module and never names
a game, and the module hands it names, tables, limits and callbacks.

| Layer | The family's pieces | Licence, and what may be read for it |
| --- | --- | --- |
| Engine | The lump directory (`IWAD`/`PWAD`, its marker ranges) beside the wad reader in `engine/vfs`; the MIDI sequencer, the compact MIDI form and an FM voice in `engine/audio`, beside the music player; sprites with sides, recolouring, the shadow look and the held layer (M61af); palette pictures through light tables (M61ag); the low stage, runs of pictures and the melt (M61ah); fixed point (M61ai); the line map and typed words (M61aj); sound rules as data (M61ak) | MPL: written from the public format specifications and the FM chip's datasheet only, never from the game's source (`clean-room` skill when a behaviour is only in the source) |
| Shooter kit (`genres/shooter`) | Unchanged: the movers kit runs the sector machine's brush models, the rules runner's seam takes the module's rules, `map_spec` and the bots' view see the converted map | GPL-2.0-or-later, as today |
| Bots (`kits/shooterbots`) | In matches unchanged: the nav is built on the converted brush map as on any other. The campaign bot (`solo_*.hpp`, M61am) needs no nav and plays on the game's own rooms and lines with its own move; the kit gains a body that cannot jump; the game's arsenal and maps' book come from the module | GPL-2.0-or-later |
| Classic (`games/shooters_edge/classic`) | The content row (`content/profile.hpp`) and load order for the family's archives; its items' roles in `item_roles` (the game's `Reads` and `Spawns` lists); its palettes and light maps (14 palettes, 34 light levels) beside Quake's one palette and 64 | GPL-2.0-or-later |
| `kits/gen1` (new, GPL) | The column-post pictures, wall textures built from patches, flats, sprite names and sounds, read from lumps into the engine's types; the map reader with refusals by line, filling `kits/sectors`' form; the state machine a thing runs on; the 2D collision, sight, auto-aim and monster walk; the exact rules of the quality-0 picture, handed to the engine; the weapons, items, things, monsters, line kinds, bar and menus that Doom and Doom II share, as data a game adds rows to | GPL-2.0-or-later (`LICENSE.md`); the source is read directly |
| `kits/sectors` (new, GPL) | Rooms and walls in a form that names no game (M61al), the converter to the compiler's source (M61h), the machine that moves floors, ceilings and lights (M61k); room left for sloped floors and rooms over rooms, which Duke Nukem 3D has | GPL-2.0-or-later (`LICENSE.md`) |
| `kits/morph` | Its sprites are handed to the same set of frames and sides, so remix takes the family's figures like any other sprite | GPL-2.0-or-later |
| `games/shooters_edge/enhance` | The upscaler, depth and glow on sprites and flats; its switches in `games/shooters_edge/classic/enhance_switches.hpp` | GPL-2.0-or-later |
| Game modules (`games/shooters_edge/games/doom/` and `doom2/`, `SE_GAMES=doom`, `SE_GAMES=doom2`) | A row of each module table; its installs, levels and their order, names, stories, songs, skies and endings, what a boss's death sets off, and the weapons, monsters and things only it has | GPL-2.0-or-later (`LICENSE.md`); the source is read directly. Includes plugins only, never another game's module |

What the tables ask of it: its install and facts (`Profile`, `GameProfile`), its files opened
(`GameAdapter`), its rules (`GameModule`), its network over our own server and protocol (`NetModule`), its
window (`ClientModule`), its effects (`FxModule`), its 2D (`GameScreen`), its menus (`OwnLook`), its bots
(`BotModule`, `BotTable`), its place on the hub (`HubLook`, `HubBoard`) and its staged pictures (`StageHooks`).
The original's lockstep network play is not ported.

## Risks

| Risk | Weight | What answers it |
| --- | --- | --- |
| Demos playing back as recorded need every rule exact to the bit, bugs included | High | Its own move, auto-aim and monsters match the original, in 16.16 fixed point over the map's own lines and not over the 3D map, and staged runs are compared tic by tic from the first row on. The game's own recordings must play to their end (the owner, 2027-01-02) |
| Converting real maps: broken sectors and tricks | Medium | The converter's rules, a lab that converts every map of the player's own files and reports each failure by line |
| Moving sectors as brush models where several sectors share a move or a special changes a sector's floor texture | Medium | The sector machine owns the heights; brush models follow; a texture change swaps the slab's material |
| Maps played with jumps and free aim break their intended routes | Medium | Clip brushes over sky areas; accepted as remix |
| Music without an FM chip emulator | Medium | Our own FM voice; General MIDI as the fallback |
| Licensing of the data | Low | The player brings the game's files; the free shareware file may sit in the project folder for labs, never in the tree |
| The original's source is GPL | Resolved | The port lands in the GPL-2.0-or-later directories; the source is read directly, code copied closely keeps its notice |

## Checked against the engine (2027-01-02)

| Piece | The engine now | What is new for the family |
| --- | --- | --- |
| The archive | `engine/vfs/wad.hpp` reads Quake's `WAD2` only | A reader for the 16-byte directory of `IWAD` and `PWAD` with its marker ranges, and archives over archives |
| Palette and light | `engine/vfs/palette.hpp`: one palette of 256 colours and a map of 64 levels | 14 palettes and 34 maps; the light bands by wall direction and distance |
| Music | `engine/audio/music.hpp` streams FLAC, OGG, MP3 and WAV, with loop marks | The short MIDI form, standard MIDI (the free replacement archives ship only that) and an FM voice with the archive's instruments |
| Sounds | The synth's sampled voices, spatial sound, a channel limit | The lump reader, and the original's loudness, sides and three voices at quality 0 |
| Pictures | Palette pictures of Quake's wads | Column-post pictures, textures made of patches, flats |
| Sprites | `kits/morph`'s sprite form has frames and groups, no rotations; `engine/render/sprites.hpp` stands a picture `upright`, cut out, blended or added, with an origin | Eight rotations and mirrors, a light table for each sprite, the shadow look, pictures cut by steps as the original cuts them |
| Map to 3D | `kits/bsp/compile`: source of convex brushes and entities to a version 29 or 38 map with hulls, light and moving models; `kits/bsp/rebake.hpp` lights a map again | The rooms read, cut and closed; the original's picture places kept on each face |
| Movers | `genres/shooter/mover_motion.hpp`: its steps are data, so 35 a second fits | The sector machine that says where each plane is; the movers follow |
| Its own move | The move seam takes a game's own move; `kits/move` holds bodies in real 3D | Movement, collision, sight and auto-aim over lines, in fixed point |
| Rules | `genres/shooter/program.hpp` and the rules rows; `GameModule` in the module table | The state machine, the monsters, weapons and items |
| Held weapon | `engine/viewmodel` holds models with hands | A flat picture layer with its swing, light and flash |
| HUD, menus | `GameScreen`, `OwnLook`, the shared HUD file, one modern menu | The bar, the face, the automap and its own pages |
| Remix | Items by role (`classic/item_roles.hpp`), monsters by part (`classic/monster_parts.hpp`), and rows a module lends at run time (`classic/lent_things.hpp`, `classic/lent_monsters.hpp`) | Its rows, said once in its own module |
| Server, TV, proxy, forward, hub, lists, accounts | Shared by every game through `NetModule`, `HubLook` and `HubBoard` | Its rows |
| Recordings, films, replays | Every game's own recordings beside our `.ged` | Its `.lmp` recordings read, played by running the game |
| Bots | `kits/shooterbots` on any brush map, `BotModule` and `bot/<id>`; the campaign bot of the lab `campaign-play` over any level that answers `WayLevel` | Its arsenal and its maps' book, on the converted map; its rooms and lines as the campaign bot's view |
| Modern picture | `r_quality` 0 to 10, living lamps, liquids, skies, decals, blood, the enhancer | Lamps told from pictures and things, its floors as liquids, its sprites lit (M61c) |
| The gates | The features list (`docs/porting/features.md`) and the hooks list (`docs/porting/hooks.md`) | A row for each in the ledger |

## The order of work

`docs/goals/M61.md` holds the rows, what each waits on and which run side by side. In short: the
archive, the music, the module's folder and the kit start together; then the 3D map, the sector machine,
the move and the bar; then the picture beside the original's (the first goal), the weapons, the
monsters and the level's start and end (playable from start to exit); then at once the bot that plays the
campaign to test it; then the rest of the game, matches, what watches them, bots in matches, the 3D move, the modern picture, the second game, and the last features.
