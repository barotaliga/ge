---
name: classicenhance
description: "Use for games/shooters_edge/classicenhance in gameengine2: the classic packs (the shareware pack or the player's own full game) enhanced on the player's own machine. Finding the pack (the release zip and its self-extracting LHA archive, an installed folder, the pack file) the full game's later packs layered over the first, known releases reported by SHA-256 and any other pack taken unverified; the local cache and its stages (pack, textures, lightmaps, sounds, models, pictures); the texture enhancer (the trained upscaler, a dual aggregation transformer on the CPU and on the GPU through compute shaders, its weights fetched at bake time; the edge-aware kernel; the height, normal, roughness and glow maps); the sound enhancer (noise reduction, 48 kHz, the rebuilt top band); the models as glTF and the effects the engine draws in their place; the pack's held weapons as view models (`weapons.hpp`, the `classic-weapons` lab); the lightmap stage's slot for the rebake; the `classicenhance` tool run by `ge tool`; and the line that keeps it legal: ship the pipeline, never its output."
---

# Classic enhance, a Shooter's Edge module

`games/shooters_edge/classicenhance/` (`shooters_edge_classicenhance`, namespace `ge::classicenhance`), a
Shooter's Edge module picked by `SE_MODULES` (not a genre module), takes the
classic shareware pack a player already has and enhances it on their machine into a local
cache. It depends on the core, `assets` (the inflater, SHA-256), `audio` (the spectrum and the
resampler), `lab` (the PNG writer), `vfs`
(the pack and zip archives), `camera` and `viewmodel` (the view, and the held weapon's form, place and light), `brush` (the
maps) and `morph` (the models and sprites):
`games/shooters_edge/classicenhance/CMakeLists.txt`'s `target_link_libraries` lines are the list (`detail` for the
spent shells' bounce and the surfaces their landings are heard on).

**It is built in or left out** (`SE_MODULES`; `-DSE_MODULES=` leaves it out). What every game reads of it
lives in the classic plugin, so a game draws without it: the cache's layout and its readers
(`shooters_edge/classic/enhance/cache.hpp`, `cached.hpp`), the pack's palette (`palette.hpp`), the held
weapons from the pack (`weapons.hpp`), the spent shells (`shells.hpp`), the replaced models
(`replace.hpp`), the hologram (`hologram.hpp`) and the models' cache names (`models.hpp`), beside
the switches' catalog (`shooters_edge/classic/enhance_switches.hpp`). This module is the enhancing itself (the
source, the stages, the upscaler, the menu page, the tool, the CLI group) and it registers the
settings (`app/look_cvars.hpp`: every switch, `r_enhance`, the three quality levels). A game takes
it by `if(TARGET shooters_edge_classicenhance)` and says so to its code (Shooter's Edge: `SE_CLASSIC_ENHANCE`,
`shooters_edge_enhance`); left out, `Picture::enhance` is 0 so every switch reads off, and no
setting, page, row or command of its is built (`tests/shooters_edge_enhance_module_test.cpp`).
A new piece a game must read goes in `games/shooters_edge/classic/enhance/`, never here.

## The line that keeps it legal

- **Ship the pipeline, never its output.** The shareware pack may be passed on only unchanged;
  its textures, sounds and maps stay its authors'. Everything this plugin derives (upscaled
  textures, generated maps, rebaked light) is written to the player's cache and nowhere else.
  Nothing derived from the pack is ever committed, attached to a PR or put in a release.
  Pictures for a PR come from the tests' own fixtures. The user may ask to see the real pack's
  results: those go on a PRIVATE Artifact page for them alone, never linked from the PR.
- **Read any pack that reads; name the ones that are known.** `source.hpp`'s `kKnownPacks` lists
  known releases by SHA-256 and they are reported as such; any other pack (the full game the
  player owns, another release) is taken as their own copy and reported unverified. A pack that
  does not read is refused with its digest and nothing is written. The full game's later packs
  (`pak1.pak` ...) are layered over the first (`Source::content`). No stage may list one
  release's files: find assets by path and kind, so the full game works whole. Never fetch,
  commit or publish the full game's data; only the shareware pack is ever fetched here.
- **A release is also known by its files** (`known_sets.hpp`, rows in `known_files.cpp`): the
  merged packs matched against each set's path, size and 128-bit digest, extra files ignored, so
  the full game repacked into one `pak0.pak` or a `pak0.pk3` is still the full game
  (`Source::set`). Only verification lists a release's files; a stage never reads the list. A
  set's rows are digests and paths, never content: make them with
  `ge tool classicenhance -- manifest <path>` from the player's own packs, and list a file whose
  name trips `make agents-check` (the startup script) by its contents alone (a null path). A
  `remade_sounds` set (the remaster: 44.1 kHz 16-bit sounds) skips only the sounds stage; its
  textures and models are the original's, byte for byte, and are enhanced like any pack's.
- **Only the classic pack's own steps live here**: finding it, its palette's conventions (the
  fullbright range), what its texture names mean, and wiring its maps to the cache. A technique
  any game could use goes in the engine or the plugin that owns it (the light baker: `engine/`
  and `kits/brush`, row M40; fog, reflections, glow, eye adaptation: the renderer), and this
  plugin calls it.
- **Paths come from the profile.** A stage or reader never writes a folder, an archive name or
  an asset path itself: it asks the source's profile (`profile.hpp`), so a second classic game is a
  second row. A file kind the engine has no reader for is a new reader, not a branch in a stage.
- **Call the games by name** (Quake, Quake II; `q1`, `q2` in code; never on our own branding,
  `docs/shooters-edge.md` § The games' names): "Quake's shareware pack", "the release zip". The release's own file names inside its
  archive (`resource.1`, `id1/pak0.pak`) are matched by the code and are fine.

| File | What |
| --- | --- |
| `classicenhance/source.hpp/.cpp` | `open_source`: a path to the release zip, an installed folder, the pack or a content zip (`pak0.pk3`), found by every route and verified (`kKnownPacks`, `kKnownZips`, the known sets); `pack_from_zip`, `verify_pack`, `match_known_set`; a full-colour game's install (no palette in its row) opened in place as a search path (`Source::files`, `full_colour()`), every pack digested, none copied |
| `classicenhance/known_sets.hpp/.cpp`, `known_files.cpp` | The known sets: a release by every file it holds (path, size, 128-bit digest), `match_sets`, `sha128_hex`; the full game's and the remaster's rows |
| `shooters_edge/classic/content/profile.hpp/.cpp` (the classic plugin's, read here) | The content profiles (`kProfiles`): a classic game's base folder, numbered packs, asset kinds (maps, sounds, models, sprites, pictures) and named files (palette, wad, start map, full-game marker); `q1_profile`, `find_profile`, `asset_name`, `assets_of`, `read_palette`. Every stage finds its files through `Source::profile`, never a path of its own |
| `classicenhance/texture.hpp/.cpp` | One texture enhanced, from palette indices or from a full-colour picture and its glow bytes (both end in the same surface set): the kernel-regression upscale with one round of back-projection, sharpening and grain; height, normal, roughness and emissive; `material_of`, `never_drawn` |
| `classicenhance/texture_set.hpp/.cpp`, `stage_run.hpp` | A set of textures made into one folder, several at once (`enhance_set`), and what a stage keeps while it runs (its journal, its reports) |
| `classicenhance/redrawn.hpp/.cpp` | The walls and floors drawn by an upscaler that keeps its own folder (`r_upscaler` 2, `engine/blueprint`): `redraw_texture`, what it leaves alone (`left_as_enhanced`), how many at once (`redraw_workers`) |
| `shooters_edge/classic/enhance/upscalers.hpp` | `kUpscalers`: `r_upscaler`'s choices, one row each (its number, the tool's word, its folder, the menu's words). A new upscaler is a row here and a branch in `redraw_texture` |
| `classicenhance/upscaler.hpp/.cpp` | The trained texture upscaler (M41g): `kUpscalerWeights` (where the tool fetches them, their SHA-256), `load_upscaler`, `open_upscaler`, `upscale` on the CPU, `seeded_upscaler_weights` (the small network the tests and labs run), `UpscaleDevice` |
| `classicenhance/net.hpp/.cpp` | The upscaler's CPU layers: blocked linear and 3 × 3 kernels, depthwise, layer norm, batch norm folded, GELU, softmax, pixel shuffle |
| `classicenhance/safetensors.hpp/.cpp` | The weights file's reader and writer |
| `classicenhance/app/upscaler_gpu.hpp/.cpp`, `app/upscaler.wgsl` | The upscaler on the GPU: the weights uploaded once, a texture's dispatches recorded and submitted at once; the tool links it when the build has a GPU |
| `classicenhance/planes.hpp/.cpp` | The wrapping float planes the enhancer works in: blur, percentile, the sRGB tables |
| `shooters_edge/classic/enhance/cache.hpp/.cpp` | The cache's root (`GE_CLASSIC_CACHE`, else the per-user cache folder), the per-pack layout, stage records, whole-file writes, `safe_name` |
| `classicenhance/lightmaps.hpp/.cpp` | The lightmap stage: `texture_means` (the enhanced albedo's means, else the pack's pixels) and `light_map`, each map rebaked by `brush::rebake_map` into `lightmaps/<map>.gerb` |
| `classicenhance/sound.hpp/.cpp` | The sound enhancer: `read_wav`, `write_wav` (the loop start in a `cue ` chunk), `reduce_noise`, `extend_band`, `enhance_sound` |
| `classicenhance/models.hpp/.cpp` | The models stage: `enhance_models` (every model as glTF with enhanced skins, sprites' frames as PNGs, the index and `replaced.txt`), `drop_glowing` |
| `shooters_edge/classic/enhance/replace.hpp` | `kReplacements`: the pack files the engine draws its own effect in place of (file, effect id, keep the glowing parts, why) |
| `classicenhance/pictures.hpp/.cpp` | The pictures stage: `pack_pictures` (the wad's pictures and font sheet, the `gfx/` pictures; the palette and colour map left out), `picture_rgba` (index 255 see-through, index 0 in the font sheet), `enhance_picture` (upscaled by the textures' upscaler, the see-through texels kept: colours bled out, edge-padded, the font a cell at a time, the mask filtered apart); read back by `cached_picture` under `scr_upscale` |
| `classicenhance/pipeline.hpp/.cpp` | `run_pipeline`: the stages pack → textures → redrawn (only when asked for) → lightmaps → sounds → models → pictures, each skipped when its recorded key is current; `pack_textures` (a palette game's merged packs), `files_textures` (a full-colour game's maps' face pictures and glows through its search path); a full-colour game runs every stage in place: its maps rebaked, its WAVs, its model skins into `skins/`, its 2D pictures with their alpha into `pictures/enhanced/` |
| `shooters_edge/classic/enhance/weapons.hpp/.cpp` | The held weapons (M48b): `held_from_morph` (the eye frame into the held frame, wound back out, the fullbright skin texels as glow), `classic_weapon_row`, `probe_under` (the lightmap under the player, 128 = 1), `muzzle_flash_light`, `flame_lights`, `pack_weapons`, `classic_fire_of` and `classic_fire_frame` (each weapon's muzzle-fire look and rate, the firing frames); the labs `classic-weapons` and `classic-weapons-fire` (GPU) |
| `shooters_edge/classic/enhance/stored_png.hpp/.cpp` | `StoredPng`: the cache's own uncompressed PNGs read row by row with no checksum, what `cached.cpp` reads first; any other PNG goes to `lab::read_png`. Keep the stages writing with `lab::encode_png` |
| `shooters_edge/classic/enhance/cached.hpp/.cpp` | The cache read back by a game: `find_cache`, `cached_texture` (the albedo, glow in alpha), `cached_surface` (normal x, y, height and roughness in one texel, for the BSP scene's surface atlas: `r_relief`, `r_parallax`), `cached_skins`, `cached_picture`, `cached_rebake`, `cached_sound` (a sound's WAV, played in place of the pack's under `s_upscale`) |
| `shooters_edge/classic/enhance/shells.hpp/.cpp` | The spent cases (`r_shells`): the hull, brass and heavy brass; each one's bounce (`engine/detail/debris.hpp`'s shapes), its model coloured from the game's palette (`casing_model`), its landing sound by the surface's class (`casing_sound`, named `ce/shell/<case>/<class>/<variant>`); which gun throws which is each game's |
| `classicenhance/tool/main.cpp` | The `classicenhance` executable (`verify`, `run`, `status`), one JSON object an answer |

Beside it in the engine: `engine/vfs/zip.hpp` (the zip reader, also the `.pk3` container),
`engine/assets/inflate.hpp`'s `inflate_raw`, `engine/assets/sha256.hpp`, and for the sounds
`engine/audio/fft.hpp` (the short-time spectrum) and `engine/audio/resample.hpp`.

## Running it

```sh
ge tool classicenhance -- verify <path>      # where the pack is, its digest, which release and set
ge tool classicenhance -- manifest <path>    # the packs' files as a known set's rows
ge tool classicenhance -- run <path>         # every stage into the cache
ge tool classicenhance -- run <path> --only=textures --scale=2 --limit=20   # a quick look
ge tool classicenhance -- status             # the cache's packs and their stages
ge tool classicenhance -- setup <path|https-url> --basedir=<dir>   # a --game folder in one step
ge tool classicenhance -- run <path> --upscaler=kernel --device=cpu   # no download, no GPU
ge tool classicenhance -- run <path> --upscaler=blueprint   # the redrawn walls too (r_upscaler 2)
make lab LAB=gpu-upscaler ARGS="--weights=<file> --limit=2"           # CPU against GPU, timed
make lab LAB=enhance ARGS="--weights=<file>"                          # the network's column
```

The trained upscaler's weights are fetched by the tool into the cache's `weights/` folder (never
into the tree); in this repository's container fetch them into the scratchpad and pass
`--weights`.

In Shooter's Edge the player runs none of this: SELECT GAME (or `basedir <folder>`) opens their
install and runs the pipeline on it in the background at once (`fs_enhance_auto`; `enhance` by
hand), the console saying when it is done. The game mounts none of this plugin's menu pages: its
only row is QUALITY on VIDEO, every switch the console's and the config's
(`games/shooters_edge/menu/game_menu.hpp`, `client/game_folder.hpp`). The window's run upscales by the trained network on the CPU when the cache already holds the
published weights (the tool fetched them: `open_cached_upscaler`, `RunOptions::cached_network`,
`r_upscaler` not 0), else by the kernel; it never fetches. The tool's default is the network.

`<path>` is the shareware release zip as published, an installed game folder (its `id1/pak0.pak`
and any later packs, in any case), the pack file itself, or a folder holding the release zip. In this repository's
container the pack is fetched into the scratchpad only, never into the tree.

**A game folder for a lab or the client** is `setup`: given the release zip's https URL it
fetches it once with curl into the cache's `downloads/` folder (refusing and removing it unless
it is a known release), or given any `<path>` above it reads that, and writes the packs unchanged
into `<dir>/<base folder>/`; the answer's `game` is what `--game=` takes. Point `--cache` at the
scratchpad in this container. The release zip's URL is kept in the working area
(`porting/shooters-edge/README.md` § The shareware release), the only place that may name it.

## Changing a stage

1. A stage's output depends on its version and options: bump `kTextureStageVersion`,
   `kRedrawnStageVersion` (also when `engine/blueprint` draws differently),
   `kLightmapStageVersion`, `kSoundStageVersion` or `kModelStageVersion` when what it writes changes, so every cache
   reruns it.
2. Texture work: measure before and after. Upscale each texture's own quarter-size mip back by
   4× and compare with its full-size picture (PSNR; the palette's quantisation caps it near
   24 dB), and look at zoomed crops beside nearest and Catmull-Rom. PSNR alone hides edge
   quality: a wider kernel scores the same and looks soft.
   Sound work: measure on synthetic signals in the test (a band-limited burst, a voice-like
   chirp, a hum with hiss), each resampled from a full-band original: the log-spectral distance
   above the source's band for the extension, and segmental SNR for the noise reduction, which
   must never lower it on a clean signal. Then listen: render the real set to a private page with
   before and after players. Never a per-sample `tanh` on the output: it leaves bars of
   harmonics in the rebuilt band; the look-ahead limiter does not.
   Upscaler work: check a change against the original network on a real texture, numbers not
   looks (the CPU path agrees within 1.2e-6; a layer wrong by a transpose or a missed fold is off
   by tenths), then the GPU against the CPU (`gpu-upscaler` lab, `shooters_edge_classicenhance_upscaler_gpu_test`).
   A buffer too small for what a kernel writes shows as a wrong picture, not an error: the GPU
   clamps the access. Size every map for the widest thing written into it.
3. Tests: `tests/classicenhance_*_test.cpp` on fixtures made in the test (the installer's LHA archive from
   `vfs::write_lha`, packs from `vfs::write_pak`, maps from `brush::write_bsp`). A test
   passes its fixture's digest as the known list; the real list stays the default.

## The lightmap stage

The baker (`engine/bake`) and its brush adapter (`kits/brush/rebake.hpp`) are the lightmaps
work's (rows M40a and M40b); this plugin only wires them to the cache. `light_map` fills
`RebakeInput` with `texture_means` and `brush::map_bake_lights` (the map's light entities as
`kits/brush/lights.hpp` reads them: the renderer's point lights read the same, so a light baked
and a light drawn live agree) and no sun or sky (the game draws both live, at the map's hour), and
writes `write_rebaked`'s bytes (GERB version 2: irradiance, direction and the bounce alone). The
stage's key carries its `LightmapOptions` and the textures stage's key, so new textures rebake.
The game reads the file with `cached_rebake` (`r_rebake`), and the modern look adds only its
bounce under the live lights (`bsp_draw.hpp`'s `rebake_bounce`).
A 46-family map is lit as its compile lit it, not by the first game's lights: `lights_46` reads
each texture's material (`open_materials` over the search path) for its surface light and the
sky's sun, the colour from its light, editor or own picture as stored (`picture_means`, white when
none is found), and hands `brush::map46_bake_lights` to the rebake; its sky's light and sun are
baked, since that family's sky is fixed. Check a change on the real q3dm17 and q3dm1 from above,
light only, beside the map's own lightmaps (a private page), never by numbers alone.
