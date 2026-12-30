# Classic content enhanced locally

`games/shooters_edge/classicenhance` (row M41) takes a player's own classic packs (the shareware pack, or
the full game they own) and enhances them on their machine into a local cache. The enhanced textures look sharper, and the
generated maps give a modern renderer normals, height, roughness and glow to light them with.

## The line that keeps it legal

The shareware pack may be used unchanged, as it comes in its release zip or as an installed game
leaves it; the full game is the player's own copy, for them alone. So the pipeline:

- starts from **any pack that reads**: the release zip (and the self-extracting LHA installer
  inside it), an installed folder, the pack file itself, or a content zip standing in for the
  first pack (`pak0.pk3`: its files read into a pack, its own digest keying the cache). A pack whose SHA-256 is in
  `kKnownPacks` (`source.hpp`) is reported as that release; any other (the full game, another
  release) is taken as the player's own copy and reported **unverified** in `source.txt` and the
  tool's answer. A pack that does not read is refused, and the refusal prints the digest it saw;
- layers the **full game's later packs** (`pak1.pak`, `pak2.pak` ... beside `pak0.pak`, in any
  case, read until one is missing) over the first, a later copy of a path winning, as the game
  does. Every stage finds its assets by path and kind in the merged packs (`maps/*.bsp`,
  `sound/*.wav`, `progs/*.mdl` and `*.spr`), never by a list of one release's files, so the full
  game's every level, sound and model is enhanced. The cache folder is keyed by every pack's
  digest together;
- knows a **release by its files**, whatever packs hold them (`known_sets.hpp`): the merged
  packs are matched against each known set (the full game of release 1.06: its two packs' 424
  files; the 2021 remaster: the 423 of those paths it holds), every file by path, size and the
  first 128 bits of its SHA-256, and files a set does not list are ignored. The full game
  repackaged into one `pak0.pak` or `pak0.pk3`, with or without the player's own files added, is
  reported as the full game (`"set"` in the tool's answer, `set` in `source.txt`); with no set
  whole, the nearest is named with what of it is missing or changed. The startup script is
  listed by its contents alone, at any path: its name is one this tree does not spell.
  `ge tool classicenhance -- manifest <path>` prints a source's files as a set's rows;
- leaves a **release's remade sounds** alone: the remaster's sounds (44.1 kHz 16-bit, against the
  original's 11 kHz 8-bit) are not enhanced. Its textures, models and 2D art are the original's
  byte for byte (its maps are rebuilt and relit around the same textures), so every other stage
  runs as for any pack;
- writes everything it reads or makes to the player's **local cache** and nowhere else, beside a
  `NOTICE.txt` that says not to share it;
- ships the **code** and never the output. Nothing read from the pack or made from it is
  committed, published, attached to a pull request or put on a page. Tests and the `enhance` lab
  run on fixtures painted in code.

Only the steps that are about the pack live here. The renderer's own effects (fog, reflections,
glow, eye adaptation, shadows) belong to the engine and apply to any level; the rebaked light is
the lightmaps work's (`kits/brush`, M40) and this plugin only calls it.

## Running it

```sh
ge tool classicenhance -- verify <zip|folder|pack>   # which route, each pack's digest, known or not, the set
ge tool classicenhance -- manifest <zip|folder|pack> # the packs' files as a known set's rows
ge tool classicenhance -- run <zip|folder|pack>      # every stage, skipping those up to date
ge tool classicenhance -- run <src> --only=textures --force --scale=4 --limit=8
ge tool classicenhance -- status <src>               # what the cache holds for this pack
```

A stage cut off (a cancel, a killed process, a failure) resumes on the next run
with the same options: each stage but the pack and the models keeps a journal,
`<stage>.partial` in the pack's cache folder (its key, then a line for each item whose files
are written), and the rerun skips every item the journal holds. A long CPU bake stopped at 186
of 217 pictures does the last 31. Changed options (a new key) or `--force` start the stage over;
the journal is removed once the stage is recorded.

`ge tool <plugin>` builds the plugin's `tool/` executable and relays its one JSON answer. The
cache is `GE_CLASSIC_CACHE` when set, else the platform's cache folder (`XDG_CACHE_HOME` or
`~/.cache`, `~/Library/Caches`, `%LOCALAPPDATA%`) under `ge/classicenhance/<digest>/`.

## Profiles: more than one classic game

Everything the pipeline reads is found through a **content profile** (`profile.hpp`): one row of
data a classic game, holding its base folder in an install, its numbered packs, the folder and
extension of each asset kind (maps, sounds, models, sprites, loose pictures) and its named files
(the palette, the picture wad, the start map, the file only the full game has). Quake is
the first row (`classic`), the default of every function that takes a profile, so it reads
exactly as before. `open_source` finds the profile with the pack: by the base folder an install
keeps the first pack in, by the path a zip or the installer stores it under, or for a pack on its
own by the first row whose palette it holds. `Source::profile` carries it through every stage,
and `ge tool classicenhance -- verify` names it (`"profile"`).

A second classic game is a second row, plus a reader for any file kind the engine does not read
yet (its models, its pictures); no stage changes. The game-side half of a profile (its programs,
movement, arsenal, menus and HUD art) is Shooter's Edge's (`docs/shooters-edge.md` § Profiles,
row M18t). What still names Quake's files, to move into rows as the work goes on
(M18t): the effects drawn in place of its sprites and flames (`replace.hpp`), its held weapons'
models (`weapons.hpp`), and the texture rules that read meaning from names (a liquid's `*`, a sky's
`sky`, an animation's `+`, the palette's glowing range from 224), which move into the map reader so
a format that marks them with surface flags feeds the same renderer.

## The stages

| Stage | Writes | Rerun when |
| --- | --- | --- |
| `pack` | `pack/pak0.pak`, `NOTICE.txt`, `source.txt` | the source changes |
| `pictures` | `pictures/<name>.png` (the wad's pictures and the 128x128 font sheet by lump name, `pictures/gfx/<name>.png` for the pack's own picture files), unscaled, in the palette's colours with the see-through index clear; the same drawn large under `pictures/enhanced/` (`enhance_picture`); `pictures/index.txt` | `kPictureStageVersion` or the scale moves |
| `textures` | `textures/<name>/{albedo,relief,emissive}.png` (`relief.png`: the normal's x and y, the height and the roughness in its four channels) | `kTextureStageVersion` or the options move |
| `models` | `models/<name>.glb` (every model: enhanced skins, smooth normals, a morph target a frame, its clips), `models/<name>/skin<k>.png` and `glow<k>.png` (each skin alone, for a game drawing the pack's own model), `sprites/<name>/<frame>.png`, `models/index.txt`, `replaced.txt` | `kModelStageVersion` or the options move |
| `sounds` | `sounds/<path>.wav` (48 kHz, 16-bit, the loop start in a `cue ` chunk), `sounds/index.txt` | `kSoundStageVersion` or the options move |
| `lightmaps` | `lightmaps/<map>.gerb`: each map's light rebaked (`brush::rebake_map`: 0.25 m luxels, two bounces off the textures' mean colours, the light's direction, and the bounce alone); the shareware pack's 21 maps take about 4 minutes on four cores and 53 MB | `kLightmapStageVersion`, the options or the textures' stage move |

**A game of two programs** (a single player and a multiplayer one, each with its own packs) keeps one
cache. A name both hold is made once, from the first program's file; where the second's file under that
name is another, its own is made too, in `second/` under the same folders
(`second/textures/<name>/albedo.png`). `content_cache` hands the second program that folder, and every
reader of `classic/enhance/cached.hpp` looks there first and in the shared folders after.

The stages run in this order, what the player sees first made first: in `pictures` the letters come
before every other picture. The files are PNGs that open fast and pack little, so a game of large
textures takes room: about 5.5 GB for Quake III Arena's maps, 10 GB for Return to Castle
Wolfenstein's. A stage that would not fit on the disk is refused before its first texture, with the
room it needs.

Each stage records a key in `stages.txt`; a file is written whole (to `.part`, then renamed), so a
stopped run never leaves half a texture that looks finished.

## The menu

In the game the player does not run the tool: the classic-enhance menu (`menu.hpp`) does the same
from a menu over the engine's own (`engine/ui`). Its root page picks the pack among those found on
the machine, starts ENHANCE and opens the switches. ENHANCE starts an `EnhanceJob`
(`progress.hpp`): the pipeline on its own thread, reporting every stage's start, every item and
its end (`RunOptions::progress`), and stopping when cancelled (`RunOptions::leg`, a leg of the
engine's side work, `core/side_work.hpp`; the stages finished kept): after the item it is on, or
within milliseconds inside a map's light, which keeps no file of that map. Every thread it works on
gives way to the game's, so the frames stay whole while it runs. A `ProgressBoard` keeps what the reports say
for the drawing thread: each stage's state (waiting, working, up to date, done, failed), its
count and the item it is on, the run's whole fraction (each stage alike, a skipped one whole; the
job's own share where it is further, so the bar moves inside a big map's light), the
time so far and the time left at the running stage's own rate, and the last six textures, the
pack's picture beside its enhanced albedo, shrunk to 96 texels.

The enhancing page draws that board (`draw_progress`) in a panel beside the column (above it on a
phone held upright): the head (ENHANCING, READY or STOPPED and the percent), the whole bar, the
clock, a row a stage with its bar, then the textures and the result: READY with PLAY lit, or the
stage that failed and how to go on. The player can leave the page; the run goes on. The
`classic-menu` lab pictures every page at three screen sizes over a run on the lab's fixture pack.

Shooter's Edge mounts none of these pages: the player picks the game on SELECT GAME and the window
enhances the install it opened in the background at once (`fs_enhance_auto`), whichever game it is,
or when the player types `enhance`. The console's top right says what it is on and how far it is,
and a line there says when it is done. The games it borrows from (`cr_menu`, `cr_monsters` and the
rest of classic remix) are enhanced with it, since what is borrowed is drawn from that game's own
cache: `EnhanceQueue` (`queue.hpp`) makes the played game's pictures first, then the borrowed ones',
then the walls of a game whose map is played, then the rest, one run at a time, and `borrowed_games`
(`client/remix_borrowed.hpp`) says which they are. Every start asks for all of it, so a cache an
older version drew is made again by itself. The rebaked light is made only with `r_living 0`, the
one look that reads it. New pictures and textures are worn as soon as their stage is written. Its
only row in the game's menu is QUALITY on VIDEO; every switch is the console's and the config's
(`docs/shooters-edge.md` § The main menu).

## The switches

Every enhancement is a switch (`games/shooters_edge/classic/enhance_switches.hpp`), off meaning the classic original as the pack has
it: the textures (enhanced, the relief, the glow), the light (rebaked, live
lights, shadows), the world (round arches, bevels, decals), the liquids and the
sky (water, lava, slime, teleporters, skies), the effects (fire, bonfires, muzzle fire, explosions,
flares, bubbles, lightning beams), the air (fog, low clouds, wind, weather), the picture (reflections,
bloom), the models (enhanced skins, smooth shading, lit weapons) and the sound
(enhanced sounds, room acoustics). Each is a cvar named in the picture's or the sound's own pattern, `r_decals`, `r_textures_upscale`, `s_upscale` (`bind_switches`: boolean, saved with
the player's settings), so the console and a config set it as the menu does (`r_decals 0`); the
menu's `switches` pages hold a toggle a switch, a page a group, with every switch of the group on
or off together and the defaults. A switch changes only what is drawn and played, read by whatever
draws or plays the thing; none changes the cache. `r_skies` is read by
the modern look (`brush/app/bsp_draw.hpp`'s `pack_sky`): on, the sky faces show the engine's sky
([The skies](#the-skies)); off, the pack's own (Quake's two scrolling layers, Quake II's box, Quake
III Arena's sky materials) under the modern look's lights.
`r_bonfires` burns the braziers (a map's large flames on the floor) as bonfires throwing sparks
into the wind and the lanterns' caged flames bigger (`brush/app/bsp_flames.hpp`, M41l); off,
they burn at the pack's flame sizes. The wall torches are torches either way.
`r_relief` and `r_parallax` light the enhanced textures with their maps under the modern look
(`brush/app/bsp_draw.hpp`'s `relief`, `specular` and `parallax`; the game reads the maps beside
each albedo with `cached.hpp`'s `cached_surface` into the scene's surface atlas). `r_relief` puts
each texel's normal under every light (the torches, the lamps, the sun and the sky) and gives each
lamp and torch a highlight by the texel's roughness (GGX, widened for a near flame and dimmed at
glancing angles: the metal shines, the stone barely); off, flat
faces. `r_parallax` marches the eye's ray into the height map (parallax occlusion, 3 cm deep from
the top to the deepest, within 10 m of the eye and faded out before it), so mortar and cracks sink
into the wall and shift as the player moves, and shades the crevices on the room's light; off, the
bumps lie flat. Neither changes the cache.
Under a lava's or a slime's level the modern look draws the liquid round the eye
(`render/liquid.hpp`, seen from below, with a least view of 3 m) and leaves out the screen's flat
tint for it.

`r_rebake` reads the map's rebake from the cache (`cached.hpp`'s `cached_rebake`, for a map of the
same vertices only) and, under the modern look, adds the light bounced round the rooms from it
(`brush/app/bsp_draw.hpp`'s `rebake_bounce`) in place of the stand-in the look otherwise uses (a
share, `r_bounce`, of the pack's own lightmaps). The bake leaves out the sun and the open sky,
which the game draws live at the map's own hour. The classic walls are dark (their mean colour is
about 0.1 in linear light), so their true bounce is about a twentieth of the direct light: rooms
read a little darker and more contrasted than under the stand-in, with the walls' colour in their
shadows. Off, the stand-in. It is seen only with the living light off (`r_living 0`): under it the
game does not read the rebake, and `classicenhance run` makes one only when `--only` names
`lightmaps`.

## The texture enhancer

Every small painted picture of a pack is drawn anew at four times its size (`--scale`: 1, 2, 4 or
8) by the engine's texture grower ([`blueprint.md`](blueprint.md)): traced into shapes, told apart
by what it is made of, and drawn again with its edges sharp, its grain kept and every map a
material reads. There is one upscaler and no setting for it. `texture.hpp` is the bridge:

- **What it is made of** comes from the texture's name by the grower's own words, then by the game's
  words for its textures (`material_of`, the profile's `MaterialWords`), then from the picture.
- **The maps**: albedo, height, normal (+Y up), roughness, and the glow of the texels that light
  themselves (a paletted game's fullbright ones, or the glow a full-colour game's material names).
  A liquid keeps a third of its relief, so its surface stays smooth under the waves; a sky has the
  albedo only.
- **Walls repeat, skins do not.** A wall's maps tile as its picture does; a model's skin
  (`EnhanceOptions::tiles` off) ends at its sides, so the back of a head never bleeds into a boot.
- **What is seen through** (a grate, a fence) keeps its cut in `alpha.png`, drawn at the new size as
  the slope or the ring its texels stood for.
- **Size.** No side passes 4096 texels: a picture that would is drawn at the largest scale that
  fits (`fitted_scale`), and one already that large only gets its maps.
- **Several at once** (`core::run_pieces`, beside the game): one a core, waiting for each other when together they would
  not fit in memory (`grow_large`). The files are the same bytes as one at a time.

It runs on the CPU, needs no download, and takes about 7 s of one core for a 256 x 256 picture at
4x: a map's hundred walls are 15 to 80 s on four cores, by the size of the game's pictures.

**The player's own textures** (`docs/own-textures.md`) keep out of a pack's cache: a cached copy never
stands over a picture the player put there, and the bumps, roughness and height a picture came
without are read off it (`classicenhance/own_maps.hpp`) beside the running game into
`own-textures/` in the cache's root, a file a picture, keyed by its pixels, so changing a picture
makes its file anew and `enhance` never touches them.

A cache filled by an earlier version is made again by the next `enhance`; until then a game draws
what it holds. What an earlier version kept beside it (a second set of walls, fetched weights) is
removed by the same run.

## The held weapons

The pack's first-person weapons (`progs/v_*.mdl`) are drawn through the engine's view-model layer
(`engine/viewmodel`, `docs/rendering.md` § The view model); `games/shooters_edge/classic/enhance/weapons.hpp`
is the bridge, and like everything here it reads the player's own pack and writes nothing that
ships.

- **The form**: the classic model reader (`kits/morph`) reads each file; `held_from_morph`
  turns every frame into the held frame in metres. The files author a held weapon at the eye
  (+x forward, +y left, +z up), so no grip mount is needed: the classic row
  (`classic_weapon_row`) holds it at the eye with no offset, and the bob, the lag on a turn and
  the kick are the engine's. The two frames differ in handedness, so the triangles are wound the
  other way round to keep their fronts outward. The frames play at ten a second.
- **The skin**: the palette indices through `gfx/palette.lmp`; the fullbright entries (224 and
  up) are the glow mask, so a sight or a lamp on the weapon lights itself. An enhanced skin from
  the cache can stand in for it unchanged.
- **The light**: Quake lights a model by the floor under it. `probe_under` follows
  the line straight down from the player to the first lit surface (up to 2048 units) and reads
  its lightmap there, bilinear, with a luxel of 128 as 1 (the surface as painted): most of it
  ambient and the rest from above. The weapon is never darker than the classic 24 of 128
  (`kClassicFloor`). A shot's flash is a point light at the muzzle (`muzzle_flash_light`, 200
  units of reach); in the enhanced mode, whose torches burn as live lights, `flame_lights` lists
  the map's torches and flames as point lights (outside it their light is in the lightmaps
  already).
- **The fire**: in the enhanced mode a weapon's shot is the engine's muzzle fire
  (`engine/render/muzzle.hpp`), not the flash its file draws. `classic_fire_of` names each
  weapon's look by its file (the shotguns `muzzle.shotgun`, the grenade launcher
  `muzzle.grenade`, the rocket launcher `muzzle.rocket`, each turned down to how a real gun's
  flash looks: a few hundredths of a second of small, dim fire, the smoke what is left; the nailguns throw nails, not burning
  powder, so theirs is `muzzle.nailgun` turned down to a faint puff with no flame and no light;
  the axe and the lightning gun throw no flame) and its rate of fire. Each shot leaves from the
  barrel the file shows its flash on for that frame: where the flash stands on each firing frame
  is read as a barrel (`barrels`, `frame_barrel` on the held model), so the nailgun's two barrels
  fire in turn and the super nailgun's cluster one barrel at a time. A shot plays the firing frames at ten a
  second, blended (`classic_fire_frame`), and the flame is staged each frame off the muzzle carried
  into the world through the gun's lens (`viewmodel::muzzle_to_world`), so it rides the recoil.
  The file's flash triangles (the model's `flame` mask) are hidden with `DrawLit::hidden`.

The `classic-weapons` lab draws every weapon over the map in first person: the lineup at the
start, one weapon at the darkest and brightest places to stand, a shot in the dark and the
torches baked and live. The `classic-weapons-fire` lab (GPU) fires every weapon that throws a
flame in the explosion labs' yard: each shot through its life at dusk, the file's flash beside the
engine's fire, and each by day. With `--source` the pictures are of the player's pack and stay
local.

## The sound enhancer

The pack's sounds are 8-bit or 16-bit mono PCM at 11 025 Hz: band-limited near 5 kHz, with
quantisation hiss under the quiet ones. `enhance_sound` (`games/shooters_edge/classicenhance/sound.hpp`) brings
each to 48 kHz in four steps, all deterministic:

1. **Noise reduction** at the source rate: a short-time spectrum (256 samples, hop 64), the noise
   measured in the sound's own quiet gaps, and a decision-directed Wiener gain with a floor
   (`floor_db`), which lowers the hiss without the warble of plain spectral subtraction. A sound
   with no quiet gap is held to a quarter of the quantisation floor, so a held tone is never taken
   for noise.
2. **Resampling** to 48 kHz through `audio::resample` (a Kaiser-windowed sinc; images under −85 dB).
3. **Bandwidth extension**: the empty band above the source's edge, up to `extend_to_hz`, is filled
   by copying the top of the real spectrum upward by a shift that is a whole number of frame hops,
   so the copies' phases stay coherent and transients stay sharp. Each copy is attenuated by the
   frame's own spectral slope plus `rolloff_db` an octave, and less is added to tonal frames than
   to noisy ones.
4. **Peaks**: a look-ahead limiter with a smooth gain holds them under `knee`. Levels are not
   normalised, so the set keeps its original balance.

The cache keeps WAV. A compressed form (Opus) waits on the engine's encoder (M23d2); at 64 kbit/s
the whole set is about 2.5 MB against the original 3.2 MB.

## The models

The pack's models (`progs/*.mdl`) are vertex-animated: a few hundred triangles, a skin or a few,
and every frame a full set of positions. `kits/morph` reads them (and the sprites) into one
view; the models stage (`games/shooters_edge/classicenhance/models.hpp`) writes each as one binary glTF:

- **Skins** go through the texture enhancer at `--scale` (glowing texels as an emissive picture).
- **Shading** is smooth: each frame's own vertex normals, summed across the skin's seam so the
  seam never shows. The facets themselves stay as built: rounding them into curved patches
  swelled thin parts and softened silhouettes drawn on purpose, so it was taken out.
- **Frames** are morph targets, one a frame in the file's order, and the frames play as clips of
  morph weights (a frame group at its own intervals, a run of frames sharing a name stem at
  10 a second). Units are metres, the same as a map's. The engine's glTF loader reads the targets
  and the weight clips back (`assets/pose.hpp`'s `sample_weights` and `morph_mesh`), so
  `labs models --model=<cache>/models/<name>.glb` draws a cached model's clips frame by frame.
- **Replaced effects**: `replaced.txt` lists the files the engine draws its own effect in place of
  (`games/shooters_edge/classic/enhance/replace.hpp`): the explosion, flare and bubble sprites, and the torches'
  painted flames, which become the brush renderer's fire. A torch model keeps its stick and cage
  and loses the triangles whose skin glows, so the engine's fire burns where the painted flame was.

Sprites are written frame by frame at their source size, their transparent index clear.

## The pictures

The `pictures` stage writes the pack's 2D art twice: the status bar, its digits and alarm digits,
the portraits, the weapon, key and powerup icons, the 128x128 font sheet, and the menus' pictures.

- **As it is**, under `pictures/`: unscaled, for a HUD that draws them at a whole number of screen
  pixels a pixel, sampled nearest (`scr_upscale 0`). Index 255 is see-through in a picture and
  index 0 in the font sheet.
- **Enhanced**, under `pictures/enhanced/` (`enhance_picture`, `games/shooters_edge/classicenhance/pictures.hpp`):
  drawn at the textures' scale (4) by the same grower, told that the picture is a drawing: every
  line of it is meant and none is grain, so lettering and faces come out clean. It ends at its sides
  instead of wrapping, what is seen through takes the colour beside it, so no fringe shows, and its
  outline is drawn as the slope or the ring its texels stood for.
- **Letters** are not read by the grower, which takes a small letter for a bumpy surface and rounds
  it off. The font sheets, the menus' fonts and most status bars' numbers (`lettering_of`) are drawn
  by their outlines, each glyph in its own cell
  (`games/shooters_edge/classicenhance/letters.hpp`). A hard-edged glyph of eight texels a side is
  traced: a straight stroke stays straight and as wide as it was, a stair becomes a slope, and the
  letter lies over its own shadow. A glyph drawn at a finer size with fading sides keeps its shape
  and gets a side one drawn pixel wide. Lettering that is a painting itself (the first game's big
  numbers, the menus' plaques, words with a glow) stays with the grower, which draws it better.

The third game's menus and console read the same copies (`OwnLook::load_enhanced`, `picture_upgrade` in `classic/picture_opener.hpp`): their letters are
cut from the pack's own sheets, so they stand at the same places with the copies or without.

Shooter's Edge's window reads them by their names (`cached_picture` in `cached.hpp`) when
`scr_upscale` is on (the default): its classic status bar, the counts and the crosshair in the
glyph sheet, the classic menu's plaque, titles, strips, cursor, help pages and text box, the
glyph text of the menu pages, the intermission and the scoreboard all come from four times the
pixels, drawn at their classic sizes and filtered (`client/classic_pictures.hpp`). A picture the
cache lacks is the pack's own scaled up nearest, so one set never mixes sizes. The demo video's
status bar is drawn the same way. The `se-menu` lab (`--pack`) adds an `enhanced` set once the
stage has run on that pack, and the `se-hud` lab reads `--classic=<cache>/pictures/enhanced`.

## The air

Every classic level is played in the evening or at night, in a wind and under low cloud. The air
over each is a `wind::Climate` (`docs/climate.md`), held per level in `climate.hpp`:
`level_airs()` lists the pack's levels in the order they are played, each with what the level is
(a base by cold water, a castle, a cave, a hall by lava), its solar hour, its mean temperature,
swing and humidity, and its pools' water temperature. So its pools steam in the cold, the breath
shows in its cold halls, and what falls over its open yards is snow or rain by the wet bulb.
`level_air(map)` looks a map up by name in any case; a map the table does not hold (a level of the
full game, a player's own map) is played under `fallback_air()`. `lava_warmth` is the warmth a
lava pool adds to the air near its edge (`Site::warmth`). The `classic-climate` lab draws every
level's air and fog by the hour.

## The skies

In the modern look each map stands under a new sky that matches the one the game gave it. A sky is a
**mood** (`brush/app/sky_moods.hpp`): a **painted** sky (`SkyMood::paint`, `render/sky_paint.hpp`), one
for each look the games' own skies have, the same at any hour, with no cloud, land or moon of the
engine's before it. Quake's are maroon, lavender and moss; Quake II's blaze (and blaze-walls, -cliffs, -stacks, -towers, -city),
embers, cinders, maw, airless and asteroids; Quake III Arena's murk, smoky-gold, blood, violet-storm,
brown-lid, slate, pitch, furnaces, orbit, wisps, void, starfield and moonlight. Six more are skies of
a real land, for a game set on earth: moonlit-cloud, silver-night, overcast, summer-day, burning-dusk
and last-light. A painted mood's air
and sun light only what is under the sky: the haze, the grass, the water.

Which mood a map gets, first found:

1. The game's own table: `games/shooters_edge/<id>/client/<id>_skies.cpp`, a row for
   each of its own skies by name, and one for a map whose sky goes by a name another picture has
   (`brush/sky_row.hpp`); so a player's own map gets the match of the sky it asks for.
   `SkyRow::light_yaw` turns the painting's lights together to stand where the game's own light does. It is handed to the window by `ClientModule::sky_rows`. A new game brings its own.
2. The rule for a map in no table (`mood_for`): one of three moods that suit the colours of the map's
   own sky, dealt off its name.

The sun's bearing is the map's own where it names one (Quake III Arena's sky materials), so the light
on the walls and the sun agree. A server's hour (`sv_hour`) keeps the mood's air and sets the sun by the
clock. No airliner crosses a classic sky unless `r_skies_airliners` asks for some. `r_quality 0` draws
the original's sky, untouched by any of this.

To see them: `labs gpu-bsp --maps=<map> --skies=all --skies-on=<view>` draws a view under every mood,
and `se-client --cvars="r_quality 10"` a map in the game under its own.

## The windows

In the modern look a map's windows are real panes of glass (`r_glass`; `docs/rendering.md` § Glass): they
mirror the room, the sky and whoever stands before them, glow with the light of the room behind, and are
gone when the pane is shot out.

- **Which pictures are windows** is each game's table, `games/shooters_edge/<id>/client/<id>_windows.cpp`
  (`ClientModule::window_rows`): a row a picture, `clear` for a pane one sees through, `mirror` for one
  whose picture is a painted reflection, `painted` for a window on a solid wall. A new game brings its own.
- **Finding them** (`brush/windows.hpp`, `plan_windows`): the faces of those pictures in the world and in
  every brush model, where its entity stands it. A sheet belongs to one model, so a pane that breaks or a
  glass door that slides takes its own glass with it. The pictures are the pack's own pixels.
- **Drawing them** (`brush/app/bsp_glass.hpp`, `client/world_draw_glass.cpp`): the map's own see-through
  face is left out while glass stands in its place, a 46 map's materials too (`MaterialView::left_out`);
  the rooms the panes keep are second views of the map, a face a frame; the figures are drawn once more
  for the pane that fills the most of the view.
- **`r_glass`** 1 to 3: how many rooms are mirrored and how finely, by `r_quality`. The modern look always
  has the glass; the flat windows are the original look's (`r_quality 0`, `vid_classic 1`).

**A teleporter's face** is water standing upright under `r_teleports` (`docs/rendering.md` § Portal
water): seen through, mirroring whoever comes near and reaching out round them.

- **Found** with the windows (`kits/brush/windows.hpp`'s `portal_face`), in a map with no window too: a
  liquid named as a teleporter, or a material's teleporter. An upright round mesh (Quake III Arena's
  teleporters) is a column of it (`column_of`), turned to the eye each frame; a face of any other shape
  keeps the shimmering field, and so does the whole map it stands in.
- **Stirred** by `FxFrame::portals` (`client/world_fx_portals.cpp`): every round, rail, held bolt and
  missile that goes through, a blast beside it, whoever steps in, and whoever arrives with one at his
  back. What it shows changes no rule: nobody is held by it.
- **Not drawn** from above (the live map) nor under `r_teleports_view`, whose far end shows in its place.
- **Coming out** of a teleporter (`client/warps.hpp`'s `WarpWay`) goes by what stands at its end
  (`classic/teleporters.hpp`'s `teleport_exits`): water within reach splashes and he is simply there; a
  dry pad builds him up from dust and glowing flakes, feet first in 0.8 s, his own weapon with him, a
  lamp in his middle while he glows (`render/assemble.hpp`, `r_warps`; no flakes without
  `r_particles`). A shot fired shows the weapon whole at once. A spawn keeps its own arrival.

## The lamps

A classic map lights its rooms with points in the air, most with nothing to show where the light
comes from. `r_lamps` (the modern look's, under the living light) says what is done about it:

- `0`: no lamp. A light with nothing to show for it shines no more: the walls it painted throw that
  light back, softly, from everywhere, and nothing throws a shadow by it (`soften_unseen`). What the
  player sees burn (a lamp, a torch, the sky, lava) shines as before.
- `1`: a lamp of our own at each, on the nearest ceiling or wall.
- `2` (the default): only where someone would have hung one: on a wall as high over the floor as the map hangs its
  own lamps and torches, over a floor one can stand on, or on a ceiling no higher than the map's own
  hang. A light with no such place goes out, and what it painted with it; one beside a real lamp or
  torch is that lamp's soft light. The rooms look different, and more as if someone lit them.

The lamps are each game's own style (`content/models/lamps*/`, `classic/map_look.hpp`): Quake's bases rusted
cages, its castles the game's own torch (`progs/flame.mdl`) with our fire on it; Quake II's a war
factory's cast steel; Quake III Arena's thorned iron and bronze, with fire baskets; Return to Castle
Wolfenstein's a 1940s plant's enamelled shade and oval bulkhead.

A base map, and every map of Quake II, gets caged lamps: on the ceiling
over the light or the wall beside it, warm or cold as the light is, the glass flickering with the
light's style. Every other map gets wall torches: a burning flame, the light a flame's colour. A
Quake III map is a base or a castle by what most of its walls are named for, and most of its lights
already stand at a lamp, a torch or a model the map shows, so few of ours hang there.
No torch burns under water: a light lying in a liquid only softens the room round it, whatever
`r_lamps` says, and a torch by a pool hangs clear of it. A pool that mirrors the map
(`r_water_quality high`, the quality steps from 9) mirrors the lamps, the fires, the players and the items
too (`brush/app/water_figures.hpp`).
`brush/fittings.hpp` finds a flat, clear place, never lower than a head's height on a wall, and moves
the light into it in the renderer's copy of the map; torches are fewer, each taking the lights within
5 m, and none hangs within 3 m of one of the map's own. `client/hung_lamps.hpp` draws the nearest 64
the eye may see and none off the screen, with a lighter model once one is 32 pixels long on the screen. They are drawn and nothing
more: no one bumps into one, and the server never hears of them. A light by one of the map's own lamp
textures stays there (`brush/light_sources.hpp`).
