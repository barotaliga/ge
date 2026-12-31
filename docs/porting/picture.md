# Picture: the two looks, the world's draw, effects

How a classic game is drawn: the CLASSIC look (the game as it was made to look) and the MODERN look
(the same faces under the engine's lights, shadows, sky, water and bloom), the world pass, the
effects of shots, blasts and arrivals, and the switches that turn each enhancement on or off. The
player meets it in every frame, in the VIDEO and CLASSIC ENHANCE menus, and in classic mode (`vid_classic`).

## The quality setting: every ported game gets it

Every classic game ported into Shooter's Edge gets the same picture setting, and a port is not done
without it:

- **`r_quality 0` to `10`** (`games/shooters_edge/menu/quality.hpp`, its table in `quality.cpp`)
  writes the picture's cvars each level owns; each stays the player's to change after.
- **Quality 0 is the original game's look.** It draws the classic look (`vid_classic 1`, classic mode) and
  matches the original's own renderer pixel for pixel: the new game's light, mips, sky and models
  as its renderer drew them, its numbers data in its content row (`games/shooters_edge/classic/content/profile.hpp`),
  never a branch on the game.
- **Which original renderer quality 0 matches** is `vid_ref soft|gl`, ONE setting in every game
  (`soft`: the software renderer, the default; `gl`: the 3D-card renderer). A new game keeps that
  name; a game that shipped one renderer only matches that one.
- **Classic mode (`vid_classic`) is the one look switch, set by `r_quality`**: 0 turns it on (the
  classic look, every later picture setting disabled), 1 and up off (the modern look); a new game
  adds no look switch of its own. A modern setting is held by it where it is registered (the
  `variables` skill).
- **Classic enhance adds two menu rows on the VIDEO page: QUALITY (`r_quality`) and RENDERER
  (`vid_ref`) beside it.** Every other enhancement is a console setting, written in the player's
  manual, never a menu row or page of its own.
- **Without classic enhance built in, the game looks exactly as quality 0**, held by a pixel test:
  the `se-world` lab draws a console registered as the left-out build
  (`add_unenhanced_picture_cvars`, `hold_level_zero`) beside one at `r_quality 0` from every view
  and fails on one pixel's difference.
- **A pixel-match lab against the original is required for each game**: the `se-original` lab
  stages the same view in the original game and in ours (`classic-compare` skill), and the game's
  row is done when every map of its baseline holds 95% of pixels within 4 levels of the original
  (`picture.within4`), for each of its renderers (Quake and Quake II's: `docs/goals/M70.md`,
  `docs/goals/M71.md`).
- **`r_quality auto`** (a level picked from the machine's frame budget) may come back; the
  maintainer has not decided. Until then a new game registers the levels 0 to 10 alone.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/render/` (`frame.hpp`, `lights.hpp`, `shadows.hpp`, `sky.hpp`, `water.hpp`, `liquid.hpp`, `fog.hpp`, `bloom.hpp`, `post.hpp`, `grade.hpp`, `taa.hpp`, `particles.hpp`, `explosion.hpp`, `beam.hpp`, `muzzle.hpp`, `flame.hpp`, `body_burn.hpp`, `mirror.hpp`, `underwater.hpp`, `precip.hpp`) | Every mechanism: the pass table, real-time lights and shadows, the sky and clouds, water and liquids, fog, bloom and the palette grade, particles, blasts, beams, flames (`docs/rendering.md`) |
| Engine | `engine/detail/decals.hpp`, `hits.hpp`, `surfaces.hpp` | Decals that age (scorch, bullet holes, blood), the marks a fight leaves, a surface's stuff from its texture's name |
| Brush plugin | `kits/bsp/app/bsp_draw.hpp` and its `Options` | THE WORLD RENDERER for every map family: classic or modern, our sky, our liquids, real-time lights; one `Options` field per enhancement |
| Brush plugin | `kits/bsp/app/bsp_sky.hpp`, `sky_moods.hpp` (a game brings a table of its maps' skies, `ClientModule::sky_rows`: `docs/classic-enhance.md` § The skies), `bsp_glass.hpp` (and of the pictures that are windows, `ClientModule::window_rows`: § The windows there), `sky_box.hpp`, `bsp_fog.hpp`, `bsp_liquids.hpp`, `bsp_flames.hpp`, `bsp_air.hpp`, `bsp_views.hpp`, `light_grid.hpp`, `casters.hpp`, `bsp_cull.hpp` | A map's sky picked by its texture, its own sky box, its fog areas, its liquids as bodies, its torches as flames, weather, mirrors, the light grid, moving casters, the cull |
| Classic plugin | `games/shooters_edge/classic/app/look.hpp` | THE TWO LOOKS: `vid_classic`, the picture's `r_` cvars with a game's defaults, the stops (off, low, medium, high) of shadows, water and skies; `world_options` maps the switches to the renderer's `Options` |
| Classic enhance | `games/shooters_edge/classic/enhance_switches.hpp` | One classic-enhance switch per effect, the catalog `kSwitches` (textures, relief, glow, rebake, shadows, decals, water, lava, slime, teleports, skies, flames, muzzles, explosions, trails, hits, blood, beams, warps, burning, fog, clouds, weather, reflections, bloom, models, smooth, weapons, sounds, acoustics, ...) |
| Classic enhance | `games/shooters_edge/enhance/texture.hpp`, `lightmaps.hpp`, `replace.hpp` | Textures drawn large by the texture grower with height, normal, roughness and glow maps; lightmaps rebaked; the pack's effects the engine replaces |
| Shell | `games/shooters_edge/app/look.hpp`, `effects.hpp`, `muzzle.hpp`, `weapon_fx.hpp`, `monster_fx.hpp`; `menu/quality.hpp` | The game's effects joined to the plugin's look: trails, bursts, dynamic lights, muzzle fire, the weapons' and monsters' modern effects, the picture's quality 0 to 10 (`r_quality`) |
| Shell | `games/shooters_edge/client/world/world_draw.hpp`, `world_extras.hpp`, `world_fx.hpp`, `warps.hpp`, `burning.hpp` | The window's frame: the map, effects, sky, bloom, post; water, lava, flames and weather by switch; arrivals; bodies burning |

## Each game's

| | Quake | Quake II | Quake III Arena | Later: the sector family |
| --- | --- | --- | --- | --- |
| Light | grey lightmaps with styles | coloured lightmaps (texel times luxel over 128), lamps and sky faces emit | lightmaps and a light grid; shaders | sector light levels, no lightmaps: the converted map baked or lit live |
| The look's input | `client/world/world_draw.cpp` as both | Quake II's effect and render bits (`games/shooters_edge/games/q2/defs/q2_look.hpp`) | its material scripts, stage by stage (`kits/bsp/material.hpp`); the drawer `client/world/world_materials.hpp` in both looks | the palette and colour map (`engine/vfs/palette.hpp`) |
| Effects | `app/effects.hpp` (its fog at a warp, its trails) | its own: `q2_teleport_burst` and kin, rail, bolts, lasers | its own, by name (`games/q3/client/q3_world_fx`, `q3_effect_meshes`) | its own sprites' effects |
| Status | done | done, every switch checked (M18v6e) | done (`docs/goals/M65.md`) | research (`docs/porting-sprite-games.md`) |

## Adding a game

1. Draw the map in the CLASSIC look first, matching the original's brightness rule (read from the
   game's source for the classic look's GPL code, `README.md` § Who reads the source, then
   measured on the game's own maps). Measure it pixel by pixel: the
   `se-q2` lab's `<map>-formula` shot draws the game's rule on the CPU from the same texels and
   luxels between the two looks and gives each look's middle brightness over it (1 when equal).
   The classic look is display-referred (`PostSettings::display`: no exposure, no tone curve), the
   light multiplied into the encoded colour as the games did; a game whose renderer drew in full
   colour says so in its profile (`palette_look` false) and keeps its texels unpicked.
2. Read the game's render bits (its entities' effects, colours, shells) into what the picture
   draws, as `q2_look.hpp` does; never branch the renderer on the game.
3. Turn every classic-enhance switch on the game's maps and compare: each must change the picture or be
   named as a gap. A difference in the map's data (Quake II's lightmaps) is a field of
   `Options` under the SAME switch (Quake II's lightmapped maps get a lightmap overlay path under `r_shadows_live`),
   never a second switch.
4. The game's effects as its own functions in `app/effects.hpp` and kin, by the game's names. An
   effect the engine draws in a pack's place goes in `replace.hpp`.
5. A strength beside a switch is an `r_` cvar named after its switch and `_` (the reflections' strength
   beside `r_reflections`), with a menu slider.

## The rooms' light and their lamps

Above quality 0 a map is lit by what is seen shining in it, not by the light painted on its walls
(`r_living`; `docs/classic-enhance.md` § The lamps). A new game gives:

1. **What in its maps shines**: its light entities read into `bsp::Map`'s lights, and which of its
   textures or materials are lamps (`kits/bsp/light_sources.hpp`: a lamp, the sky, a glowing pool,
   or a fill light that hangs in the air with nothing at it).
2. **What suits its maps**: its row in `classic/map_look.cpp` (`MapLook`, found by the map's family
   and version). `living` says how much of the painted mood is kept, how bright, how dark and how
   much a fog gives back; the rest of the row says how its sky, its air, its fields, its textures'
   rate and its models' light are drawn. The drawing code asks the row and never the game's name.
3. **The lamps hung at its fill lights** (`r_lamps`, `client/world/hung_lamps.hpp`): a set of our own models
   in the game's own style, and the textures' words that say whether caged lamps or torches belong in
   a map (the row's `lamps`: `LampRow`, read by `suits_lamps`). A game with a torch model of its own hangs that
   one (`LampModels::torch`).
4. **Its figures, items and held weapon handed to the frame's figures.** They take the light of the
   same lamps, from the side the lamp stands on, and shade each other. A game whose models are
   vertex frames gets it from the shared drawer (`client/figures/model_lamps.hpp`). A game whose models are
   drawn through materials gives each thing's place and size (`WorldThings`) and
   `client/figures/things_living.hpp` does the rest: a material lit by the level's light grid takes the
   lamps, one that glows or holds its own colour keeps it (`kits/bsp/app/material_living.hpp`).
   No side of a thing falls below what the game's own rule gives that side there
   (`least_living_light`): lamp and room are raised alike, and the room gives what a side then still
   lacks, so a player in a dim hall or seen against the lamps is seen as well as at quality 0. The
   game says what it does on purpose with two numbers of the mesh (`ModelOnFrame` in
   `kits/gen3/app/model_meshes.hpp`, `PlacedMesh`):
   - `least_light`: how many times the small even light it adds. An item that shines, one the player
     looks at, a flag: the lamps leave it no less than that.
   - `keeps_light = true`: the light is the game's alone and no lamp reaches it, as in a night sight
     where everybody is lit evenly. It still throws its shadow.

Prove it on a dark room, a room with a lamp in view and a yard, each beside quality 0
(`game-pictures` skill), and with `r_lamps` at each of its values.

## The software look (`vid_ref soft`)

`vid_ref soft` (the classic look's default; `games/shooters_edge/classic/app/look.hpp`) draws the world as the
games' software renderers did, so quality 0 matches their pictures pixel for pixel. Where it lives:
`kits/bsp/app/bsp.wgsl` (`soft_texel`, `soft_sky`), `bsp_draw.cpp` (`soft_face_mips`) and
`draw_data.hpp` (`Scene::palette_indices`, `Scene::colormap`, `set_colormap`); each game's rule is
data in its content row (`games/shooters_edge/classic/content/profile.hpp`: `colormap`, `light_step`,
`light_brightest`).

- **Light through the colormap.** A texel keeps its palette index; the light at it is a row of the
  game's 64-row colormap (Quake's `gfx/colormap.lmp`, Quake II's top rows of `pics/colormap.pcx`),
  so dark areas band in 64 steps and light past normal brightens a colour to about twice itself.
  Each luxel's light is the sum of its styles' bytes times the style's level in fixed point (22 a
  letter step for Quake, 32 for Quake II), turned into a row `max((65280 - light) >> 2, 64)`.
- **Stepped in 16-texel blocks.** The row is interpolated down a block's left and right edges and
  stepped across each row of it, in integers, as the original's block filler: the blocks show.
- **Quake II's light is grey:** its RGB lightmap becomes the brightest channel (ties to blue).
- **One mip a face**, picked from the nearest point of the face inside the view and the mean
  length of the texture's two axes as the map stores them (`Surface::axes`: a sloped face's axes
  are longer than its texels lie along it, and the originals read the axes) (`soft_face_mips` on
  the CPU each frame, a word per vertex); texels point-sampled.
- **Texels in 8-pixel spans** (`soft_span`): along a row a face's texel is exact only every 8
  pixels (16.16 fixed point in the mip's texels) and steps in a straight line between, the
  difference shifted down 3. The spans count from where the face's run of pixels on the row
  starts, and the run's last span ends exactly on its last pixel, its step the difference divided.
  A fragment finds its run in the face numbers "bsp.ids" draws before the faces (a number a
  pixel, `fs_ids`), scanning left to the run's start and right to the span's end.
- **Quake's sky:** the two layers scrolled in the software sky's projection (the view ray's height
  tripled), the front layer see-through at index 0.
- **The liquids' ripple** (`soft_ripple`): a warped face read from mip 0 at any distance, unlit
  (the palette's own colour, the colourmap atlas's last row), each axis pushed by
  `8 + 8 sin(2 pi i / 128)` where `i` is the other axis's whole texel plus `20 t`, mod 128, and the
  texel taken mod 64. Every warped face counts from the same origin, so the waves run on across
  the faces' seams.
- **Models** (`client/world/world_models.cpp`, `InPlace::soft_light`): one grey light from the floor
  under the model (Quake II's read down the map's tree from its origin, `ge::bsp::light_point`,
  the luxel's brightest channel), its ambient that level plus any
  dynamic light, held to 128, its shade the same level (Quake II's with the dynamic light too)
  held so the two stay at 192 or under, lit from the map's +x whichever way the eye looks. A level shows a texel at `level / 128` of its painted value, so the shader's line from
  the dark side to the lit one runs between the two levels raised to 2.2.
- **Quake II's sky** (`add_flat_sky`): the sides' own pictures in the game's 256 colours, nearest
  texel, never turned; and behind everything, as in every look of that game (`Options::sky_behind`).
- Not yet: models through the colormap's 64 steps. The exit and each map's score:
  `docs/goals/M70.md`.

## The 3D-card look (`vid_ref gl`)

`vid_ref gl` (Quake II's own name for the switch, taken for every game) draws the classic look as the
games' 3D-card renderers did (`Options::gl_*` in `kits/bsp/app/bsp_draw.hpp`, `gl_filtered`
in `bsp.wgsl`; each game's numbers in its content row: `gl_gamma`, `gl_light_gain`,
`gl_light_cap`):

- **Textures filtered inside the nearest mip** (the auto `r_texturemode`, or any `*_MIPMAP_NEAREST`),
  bilinear in the display's values, never blended with the next mip, no taps along a slant.
- **The texels' gamma** before the filter: Quake's 0.7 on each of the palette's 256 steps
  (`(c + 1) / 256` to the power), a brighter picture than its software one; Quake II's 1.
- **The light:** Quake's luxel is its byte times 264 over 128, clipped at 255 (a texel never
  brighter than painted); Quake II's unchanged.
- **No texel lights itself**, and the picture is not pulled to the palette at the end.
- **Its own mips** (`TextureSource::box_gamma`, the atlas's lower half from `Scene::box_row`): the
  3D card never saw the map's own smaller pictures. Each texture is brightened by the game's
  gamma first, then every smaller level is the mean of four texels of the one above, byte by
  byte, rounded down; the filter reads those bytes as they are.
- **Liquids rippled on a grid** (`warp_grid.hpp`, the content row's `gl_warp_grid`,
  `gl_warp_centre`, `gl_warp_reach`): a liquid's face is cut along a world grid (Quake's 128
  units, a fan from the piece's first corner; Quake II's 64, a fan from the piece's middle) and
  the ripple is worked out at each corner off a 256-step sine table, 8 texels of reach in Quake
  and 4 in Quake II, straight between corners; the software look ripples per pixel.
- **Quake's wave clock** (`Options::wave_clock`): its 3D-card renderer scrolls the sky and
  ripples the water on the program's own clock, not the level's, so a picture compared with it
  takes that clock from the original's state (`state.realtime`, the `se-original` lab).

**Quake II's see-through water, in both looks:** a warped face its map marks a third or two
thirds opaque is drawn in the see-through pass at that opacity, face by face, the rest of its kind
with the world (`Options::face_alpha`, the content row's `face_alpha`; the face's opacity rides
on its vertices' `lm`). A player's own `r_wateralpha` under 1 still holds for every face.

**See-through faces blend in the display's values** (both looks, the classic mode): the frame
behind them is copied before their pass (`bsp_fix.wgsl`'s `fs_copy`) and each face mixes its
colour with it in the display's values, as the originals' renderers blended, written whole; a
blend in linear light made a third-opaque face read brighter and heavier. Quake II's GL look also
takes back its texture prescale on an unlit warped or see-through face (`gl_intensity`): each texel
doubled, clipped at white, then halved, so the water's highlights dim as the original's do.

**The software look blends through the game's table.** Quake II's colourmap picture carries, under
its 64 light levels, 256 rows that pair every palette colour with every other (`game_colormap`
reads them, `set_colormap` holds them from `kBlendRow`): a see-through face's texel and the
pixel behind it are found in the palette and the table names the colour shown (`soft_blend`; a
two-thirds face reads it one way round, a third the other), so the water holds only the palette's
colours. The faces are blended a layer at a time, farthest first (`over_layers`: a face goes in the
layer after the last one that holds a face it overlaps on the screen), each layer's face numbers
drawn first so its texels step in 16-pixel spans from the face's own row start. A layer costs four
passes, so a face the map's visibility hides from the eye joins none, and a layer's passes touch only
the box of pixels its faces cover (`over_boxes`, `kits/bsp/app/screen_box.hpp`). A face's picture
slides only when the face's own flag says so (`Surface::flowing`): one texture may flow on one
face and stand on another.

The exit and each map's score: `docs/goals/M71.md`.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Coloured light carried through the modern look | Quake II | `bsp_draw.hpp`; any family with RGB lightmaps |
| The maps' light as a setting (`intensity`, `r_modulate`) | Quake II | `look.hpp`'s `light_intensity` and kin, both looks; Quake keeps 2, 1 |
| A power's coloured shell, an item's pulse (`r_powershells`, `r_itempulse`) | Quake II | `games/shooters_edge/games/q2/defs/q2_look.hpp`'s `power_look`; on in Quake II, off in Quake |
| Signs over players' heads, a mark over a flag's carrier (`r_player_signs`, `r_carrier_mark`) | Quake III Arena, the objective games | `genres/shooter/signs.hpp`, `client/hud/signs.hpp`; off where a game never had them |
| A map's own fog, sky box and its turn | the later clients of both | `bsp_fog.hpp`, `sky_box.hpp`, `map_fog.hpp` |
| Real-time lights and shadows, our sky, water, lava, slime, bloom, upscaled textures | ours | classic-enhance switches, every family |

| Drawback left behind | How |
| --- | --- |
| A fixed 8-bit picture | the modern look; Quake's classic look keeps it by `palette_grade`, chosen, not forced; Quake II's classic look is full colour, as its renderer drew |
| A tone curve's toe on painted-dark textures | neither look has it (`PostSettings::toe`): it sank the classic games' greys and blues to brown |
| Liquids as flat warped faces | bodies of our water and liquids (`bsp_liquids.hpp`) |
| A teleporter's water with no splash, or none at all | hand every shot, missile and warp to `FxFrame::portals` (`client/effects/world_fx_portals.cpp`); its face is told by `portal_face` (`bsp/windows.hpp`): a liquid named as a teleporter, or a material's `portal`; an upright round mesh is a column (`column_of`), any other shape keeps the field |
| A teleport drawn with another game's fog | each game's own arrival effect; `r_warps` adds the dust, and builds up whoever comes out on a dry pad: the teleporters' ends are told by `teleport_exits` (`classic/teleporters.hpp`) |

## Gaps

- Quake II's modern look keeps its lightmaps, so its shadows ride them (a lightmap overlay under `r_shadows_live`);
  which other switches draw in which game is the census of `docs/goals/M18v.md` § M18v6e, kept
  current there.
- An item's return as an entity event in Quake II.

## Labs and tests

`gpu-bsp`, `se-world`, `se-q2`, `se-weapon-fx`, `se-q2-weapon-fx`,
`se-muzzle`, `se-burn`, `se-wade`, `enhance`; `tests/shooters_edge_effects_test.cpp`.

## Lessons

- A switch can reach `Options` and still draw nothing because the uniform lane it rides was never
  written. Check the lane before taking shots.
- Measure on real maps before keeping an effect: two switches changed under 1 % of the picture on
  classic maps and were judged for removal. Put lab views near lamps, items and figures; a start
  view often shows no change.
- Screen-space reflections use the face's own normal, not the relief's bumped one; gate them by
  baked roughness, keep them to floors, keep the default subtle.
- An effect that changes over time needs a chart lab, not a still (the flicker of lights, the reverb's RT60 at every spawn).
