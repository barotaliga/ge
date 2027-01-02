---
name: render
description: "Use for engine/render and a game's draw code in gameengine2: the pass table and named targets, a pass's prepare/encode halves, GPU-driven instance families and two-phase culling, the depth prepass, the heightfield clipmap, shadows (horizon map, cached cascades, shadow atlas), the sky tables and clouds, TAA-U and post, particles, skinning, the quality ladder, lab captures and frame budgets."
---

# Render

The renderer reads the simulation through one extraction a frame (`FrameView`, plain
data, interpolated by `alpha`) and never writes simulation state. **`docs/rendering.md`
is the plan**: the workload, every technique and why, the pass order, and what was
rejected. Read the section for your pass before the first edit. If you change a
technique, change that page in the same PR.

## Where a piece goes

- `engine/render/`: a mechanism any game could use, with no genre's words (a
  heightfield, an instance family, a cloud volume, TAA-U).
- `engine/bake/`: light worked out once on the CPU into a lightmap atlas (charts, a BVH, bounce, the light's direction; no GPU, `docs/rendering.md` § Baked light).
- `genres/<name>/app/` or `kits/<name>/app/`: a plugin's presentation half, such as `mountain/app`'s snow material or tree shapes (the `plugins` skill classifies a file).
- `games/<game>/app/`: the game's pass table, its quality ladder's values, its grade.

## A pass

```cpp
struct TerrainPass { /* GPU buffers, pipelines, CPU staging */ };
void prepare(TerrainPass&, const FrameView&, Upload&);   // CPU: decide, fill staging; testable with no GPU
void encode(TerrainPass&, gpu::Encoder&);                 // GPU: bind and dispatch or draw; makes no decisions
```

- The **pass table** is one function in the game's app that lists the passes in order.
  Each pass declares the named targets it reads and writes. Add a pass by adding a row
  there, never by drawing from inside another pass.
- `prepare` allocates nothing. It fills staging arrays reserved at load.
- `encode` makes no decisions. If it needs a branch, the branch belongs in `prepare`.

## What is built (M7a to M7d1), and where

| File | What |
| --- | --- |
| `engine/render/view.hpp` | `FrameView` (what a game extracts each frame), the camera's matrices (camera-relative, reversed-z, infinite far), the frustum's planes |
| `engine/render/frame.hpp` | `FrameUniforms` (twin of `wgsl/frame_types.wgsl`: the jittered camera, the last frame's, the jitter), `FrameHistory`, `FrameTargets` (`hdr`, `depth`, `motion`), `PassRow` and `check_pass_table`, `FrameRecorder` (timestamps and `FrameStats` per pass), `make_layout` / `make_group` / `make_buffer` / `make_texture`, `read_red` (any target's channel 0 read back, for labs and tests) |
| `engine/render/sky.hpp` | The atmosphere's tables by compute (`sky_tables.wgsl`), the sky pass (`sky.wgsl`), `frame_layout` and `frame_group` (group 0 of every draw) |
| `engine/render/terrain.hpp` | The GPU-culled geometry clipmap (`terrain_cull.wgsl`, `terrain_normals.wgsl`), `clipmap_levels`, `min_max_pyramid`; drawn twice, `encode_terrain_depth` (the prepass) then `encode_terrain` (`equal`, writing colour and motion); `encode_terrain_overdraw` is the labs' probe. The colour pass is a MATERIAL's: a shader that includes `wgsl/terrain_draw.wgsl` (the bindings, `vs_main`, `ground_at`, `ground_out`) and defines `fs_main`, its own group 3 (`TerrainSource::shader`, `material`, `bind_terrain_material`); `terrain.wgsl` is the default, the albedo lit. One module serves the prepass, the colour pass and the probe, so their depths stay the same bits |
| `engine/render/hiz.hpp` | The depth pyramid (`hiz.wgsl`): the farthest depth per texel down to 1 × 1, `hiz_reduce` its CPU reference, `read_hiz` and `read_depth` |
| `engine/render/taa.hpp` | TAA-U (`taa.wgsl`): `taa_jitter` and `taa_phases`, `taa_render_size`, the history ping-pong, the resolve, `reset_taa`, `taa_output` (what post reads) |
| `engine/render/shadows.hpp` | The sun's shadows of what stands: two cached cascades (`update_cascade`, the redraw decision, pure CPU; `SunShadows::redraws`) and the figures' atlas, three layers of one depth array; `prepare_sun_shadows`, `encode_sun_shadows`; the receivers bind `sun_shadow_layout` (`no_sun_shadows` until a frame's are bound) and call `sun_shadow` in `wgsl/sun_shadow.wgsl` |
| `engine/render/horizon.hpp` | The ground's own shadow: two horizon maps either side of the sun's bearing (`horizon.wgsl` bakes one), the bake decision (`prepare_horizon`, `Horizon::bakes`), the CPU reference `horizon_tan`, `read_horizon`; the terrain owns one and its draw and the instances read it (`ground_shadow` in `wgsl/terrain_common.wgsl`) |
| `engine/render/bloom.hpp` | The glow: a half-size mip chain down (13-tap, a Karis first level) and up (tent), alpha counting the levels (`bloom.wgsl`) |
| `engine/render/post.hpp` | The bloom mixed in, exposure from the sky, the tone curve, the grade's 32³ table (`set_grade`, `identity_grade`), dither, encoding (`post.wgsl`); the lens and the film (`PostLook`: sharpening, fringes, vignette, grain, dirt), each an `override` switch with a live strength (`set_post_look`) |
| `engine/render/lens.hpp` | The quarter-size `lens` pass: the sun's rays through what stands (a march over the open sky round its place, off the depth) and its flare (`lens.wgsl`) |
| `engine/render/ao.hpp` | Ambient occlusion's half-size `ao` pass (a horizon search over the depth, turned per frame, then a depth-aware 3 x 3 mean), read by the lit passes through `sky_seen` (the frame group's binding 10) |
| `engine/render/dof.hpp` | Depth of field's half-size `dof` gather round a focus the game names, mixed in by post (`kDof`) by each pixel's own circle (`wgsl/dof_coc.wgsl`) |
| `engine/render/motion_blur.hpp` | Motion blur's `motion_blur.tiles` pass: each 16 x 16 tile's fastest and slowest motion and over its neighbours, read by post's gather (`PostLook::motion_blur`) |
| `engine/render/grade.hpp` | The grade's knobs (contrast, saturation, temperature, tint, gamma) baked into the table, CPU only |
| `engine/render/lights.hpp` | Local lights (M39a): `LocalLight` in candela with range, radius and cone; `flicker_level` (flame, buzz, strobe, pulse, steps); the clusters (`bin_lights`, `cluster_of`, the CPU twin of `wgsl/lights.wgsl`'s `cluster_index`), `prepare_lights` into group 0 binding 10; `lamp_lux_at` for `FrameView::lamp_lux`; the `gpu-lights` lab |
| `engine/render/surface.hpp` | Materials (M39b): `Surface` (albedo, roughness, metal, spec, emissive, porous), the presets, `pack_surfaces`; the model is `wgsl/surface.wgsl` (`surface_brdf` for a lamp; no frame block, so any shader may take it) and `wgsl/surface_sky.wgsl` (`surface_lit` for the frame's sun and sky); a figure's burn and gleam are `wgsl/figure_skin.wgsl`, as free of a frame; an instance family takes surfaces, the rgb form is matte |
| `engine/render/blackbody.hpp` | The blackbody: `blackbody(kelvin)` (linear sRGB at luminance 1, relative radiance) and `blackbody_table` (64 rows, 700–3200 K), read in WGSL through `render/wgsl/blackbody.wgsl`'s `blackbody_coord`/`blackbody_mix`; flames and explosions share it |
| `engine/render/flame.hpp` | Flames (M39f): `Flame` and its presets, `flame_light` (the flame's `LocalLight`, flickering with it), `prepare_flames`/`encode_flames` (the "flames" pass, `render/flame.wgsl`, after the sky); the `gpu-flames` lab |
| `engine/render/mesh.hpp` | CPU meshes for instance families: `add_box`, `add_cylinder` (and cones), `add_ellipsoid`, all wound outward; `bounding_sphere`; `pack_mesh` (three words a vertex) and `unpack_vertex` |
| `engine/render/instances.hpp` | Instance families (`instances_cull.wgsl`, `instances.wgsl`, `wgsl/instances_common.wgsl`): `create_family`, `set_instances` / `cut_family`, `prepare_family`; the two-phase cull (`encode_instances_cull`, `late` false then true), the depth draws, the lit draw over both phases, the overdraw probe; `pick_lod` (the CPU twin of the LOD band), `read_instance_stats` (the cull's counters) |
| `engine/render/morph.hpp` | Morph meshes (`morph.wgsl`, `docs/rendering.md` § Morph meshes): vertex-animated models uploaded once (`create_morph`), each draw's two frames blended on the GPU with the last frame's for motion, skins in one atlas (`pack_morph_atlas`) whose alpha is a mark (plain, glow, tint region and step) resolved against the game's `TintRamps` (`ramp_from`), sharp or smooth per draw, lit by `outdoor` sky and sun plus the game's own ambient and shade; CPU twins `pose_morph` and `morph_texel` |
| `engine/render/sprites.hpp` | Sprites (`sprites.wgsl`, `docs/rendering.md` § Sprites): frames in one atlas (`pack_sprite_atlas`), each with an origin; five facing rules worked out on the CPU (`sprite_basis`: parallel, upright, parallel_upright, oriented, parallel_oriented); `cutout` (alpha-tested, depth and motion written, drawn first) or `over` / `add` (premultiplied through one blend, sorted far to near, the reactive channel); `glow`, `outdoor` and `ambient` light; sharp or smooth; `painted` (painter's order), `shadow` (the picture behind, darkened and unsteady) and `stage` (flat before the eye) |
| `engine/render/sprite_set.hpp` | Figures with sides: `SpriteSet`, `sprite_side` (which of 1, 4, 8 or 16 the eye sees), mirrors, `sprite_gaps`, `colour_picture` (palette numbers through a table); no GPU |
| `engine/render/palette_frame.hpp`, `palette_light.hpp` | A whole frame of palette numbers: faces and sprites through a light table by a rule handed in, shown in the palette picked; the CPU twins `light_row`, `lit_number` |
| `engine/render/low_stage.hpp` | A small picture enlarged pixel by pixel: `fit_stage`, `stage_pixel`, whole multiples, doubled columns |
| `engine/render/wgsl/` | The shared WGSL: `frame_types.wgsl` (and `screen_motion`, the one motion vector), `atmosphere.wgsl` (the air, the tables' maps, the scattering march), `frame.wgsl` (group 0, the haze, the sun's light, the sky's irradiance, the exposure), `terrain_common.wgsl` (the terrain's params block, `ground_shadow`), `terrain_draw.wgsl` (the half every ground material shares), `instances_common.wgsl` (the family's blocks, the packed vertex, the list entry's bits) |
| `games/fall_line/app/frame.hpp` | Fall Line's pass table (`kPassTable`) and the `GameFrame` that owns the GPU half; `create_frame` is the manifest, `FrameOptions` the TAA switch and the render scale, `cut` the camera cut |
| `games/fall_line/app/views.hpp`, `look.hpp` | The named views, the chase camera and the map's day; the ground's albedo |
| `games/fall_line/app/scene.hpp`, `games/fall_line/kits/skier/app/figure.hpp` | The forest's and the racers' meshes, materials and instances; the placeholder figure posed from a `SkierState` |

Group 0 is the frame block and the sky's tables; group 1 is the pass's own. A compute pass
that WRITES a table binds it only in its group 1 (a dispatch may not read and write one
texture), so the sky's table passes use their own group 0 (`sky.in`).

## The rules that keep it fast

1. **The CPU never walks instances in a frame.** Repeated things are an instance
   family, culled and LOD-selected in compute, drawn with indirect draws. The CPU
   writes only the instances that moved.
2. **Every opaque pixel is shaded once.** Opaque draws go in the depth prepass, and the
   colour pass tests `equal`. Opaque shaders never `discard`; alpha-tested foliage
   writes its coverage in the prepass only.
   A see-through shader laid over much that is hidden (a mark, a layer over a whole box) returns
   right after its `discard`: on Metal the pixel otherwise runs the rest of the shader. A small sprite
   in the "over" pass does not: there the return cost more than it saved (`docs/perf.md` § A
   discarded pixel). Where Tint refuses it, a `dpdx` or a `textureSample` comes after it.
3. **Nothing is created mid-run.** No pipeline, no buffer, no texture after load (the
   `gpu` skill's manifest).
4. **What stands still is not redrawn.** Shadow cascades, sky tables and the horizon map
   are updated when their inputs move past a threshold, not every frame.
5. **One copy of each shading idea.** The haze, the sun, shadow lookups and decoding
   live in the shared WGSL library. A pass that needs them includes them.
6. **Quality is data.** A ladder stop changes pass parameters and `override` constants,
   never which code runs.

## Checking a pass

- **Capture it, in the container.** Every target is named, and the lab tools capture
  any of them headless on the software adapter, at the lab's small default size, with
  per-pass stats beside the picture (`docs/rendering.md` § Lab hooks). Put before and
  after captures in the PR. A pass that cannot be checked this way is not done.
- **Price it.** Draws, instances and triangles per pass come from the container. GPU ms
  only means something on a real GPU, so a timing claim needs the Mac: open a
  `needs-mac` issue (`docs/rendering.md` § Where it is developed) and say so.
- **Reset temporal state for stills.** A capture cuts first (`fall_line::app::cut`: the
  frame's `FrameHistory` dropped and `render::reset_taa`) and renders the settle frames, so a
  picture does not depend on what came before. One jitter cycle (`taa_phases`) converges a
  still exactly: a young history is a running mean.
- **A new opaque draw writes the motion target** beside its colour (`screen_motion` with its
  camera-relative position, w = 0 for a direction at infinity) and joins the depth prepass
  with the same `@invariant` vertex stage, or the `equal` test drops its pixels.
- **While porting**, reference pictures of the same views are made as
  `porting/subsystems.md` § render says, and `porting/rendering-survey.md` maps the
  measured costs onto these passes. Put both pictures in the PR.

## Traps every render change meets

Each of these cost a session a build or a day. They hold for every pass.

**Choosing a technique.** Name the measured cost it removes (`docs/rendering.md`: pipelines
compiled mid-run, a shadow pass that redraws the scene, CPU instance selection, the ground's
fragment shader on tile GPUs). A technique that answers no measured cost stays in the doc's
"not taken" list.

**WGSL.**
- Every draw's shader includes `frame.wgsl`, flattened into one module, so a name added to an
  include shares one namespace with every shader in the tree (`fresnel`, `Medium` and
  `medium_at` each collided once). Prefix a shared function with its file's subject
  (`surface_fresnel`) and grep the tree's `.wgsl` for the name first. A module that must write
  a binding `frame.wgsl` declares read-only gets its own module and its own copy of the struct.
- `from` and `target` are reserved words, and `a * b ^ c` is refused (bracket the products).
  Tint's error names the first shader that includes the file, and a pipeline only reports
  `finish()` false.
- An embedded shader is capped at 60000 bytes after resolving, and trailing comments count
  (full-line ones are stripped). Near the cap, look for duplicated functions in the resolved file
  (`build/<preset>/gen/...`) before cutting code, and debug with one short line.
- A pass with its own group 0 (a copy, a table built by compute) lives in its own module. A
  compute pass that writes a texture group 0 samples gets a hand-built layout holding only the
  bindings its code reads, at group 0's numbers (`make_layout` numbers its slots in order).
- `select(x, y, c)` evaluates both sides, integer `%` and `/` are dear (a float wrap is cheap), a
  SIMD group runs as long as its slowest lane, and a loop's mere presence costs registers: a path
  no pixel of a frame takes is removed with an `override` in a second pipeline, not a branch.
- When a pipeline fails with no message, run `make shaders-check`, or the resolved file under
  `build/<preset>/gen/render/` through `.cache/deps/Dawn-*/bin/tint --format spirv`. A missing
  entry point means the resolved file was cut short: read its tail.

**The device.**
- Read the FIRST `gpu:` line of a failure: one refused texture fails every bind group and
  command buffer after it.
- A texture's mip chain halves rounding down (`floor(log2(n)) + 1` levels); a CPU pyramid uploaded
  into one halves the same way. Never ask `textureDimensions` for a level that differs between a
  dispatch's threads (lavapipe answers wrong); derive it as `max(size0 >> mip, 1)`.
- A texture is a storage target or sampled within one dispatch, never both, counting every
  binding of every bound group. Passes that BUILD a table group-0 bind their own layout (`sky.in`).
- A level change is a load: set `device.loading = true` before building its frame and call
  `gpu::end_load` after, or every pipeline counts as created mid-run. The proof nothing was built
  mid-run is `device.pipelines_after_load` before and after, not the absence of a crash.
- Pipelines compile asynchronously but `CreateShaderModule` parses WGSL synchronously (tens of
  ms a pass): a device keeps each module by its text, constant inputs (moon maps) are prepared
  once a process, and a world is built a step a frame. A GPU cost shows on the CPU as
  `surface.acquire` waiting; `FrameRecorder::stats` says which pass.
- A feature compiled in by an `override` is turned off live by a second pipeline made at load
  with it compiled out; binding a black input is not off where the shader mixes toward it.
- A vertex rewritten on the GPU (skinning, morphs) copies its old position out before writing,
  or TAA smears motion inside the mesh; a cut, a still or an undrawn slot settles with no motion.
- A generated data table is a `nullptr`-ended array of one short literal a line: Clang rejects a
  literal over 65,536 characters and MSVC caps one piece at 16 KB; GCC accepts both, so only CI's
  other rows catch it. The line cap (warned past 1000, failed past 2000) holds generated files too.

**The pass table.**
- A pass that is only sometimes needed still opens every frame, or the recorder's GPU times shift
  onto the wrong rows. Open it as an EMPTY COMPUTE pass: an empty render pass still loads and
  stores its whole target (5.8 ms for a 2048² attachment on lavapipe).
- A camera cut resets the cached cascades as well as the TAA history; so does anything that
  changes what stands after the first frame (felled trees: `reset-sun-shadows`).
- A pass that reads a set of things into a draw compacts with a scan, never an atomic append:
  the append's order changes the depth test's winner between coplanar faces, and the digest.
- After the prepass, `equal` passes coincident triangles twice (clipmap ring edges): an overdraw
  of 1.0002 is right, a count UNDER 1 is a missed pixel.
- A line takes no depth bias; write `frag_depth` a little nearer (×1.002, reversed-z) and test
  `greater-equal` against the read-only depth.

**Light and exposure.** The exposure keys to the light on a sunlit white face, so:
- `pre_exposure` and `white_luminance` must count `FrameView::lamp_lux`, or a night stored in
  RGBA16F overflows at a bright emitter (infinity, then NaN, drawn black). An emissive fragment
  clamps what it writes to 60000. When something bright draws black, read the HDR target's raw
  values first.
- Tune a glow (an emissive surface, a spark's heat, a lamp) in the BRIGHTEST dark view it is seen
  in (dusk, or the darkest room with bloom on), where the exposure is highest and it clips first.
- A lab view with a lamp in it sets `lamp_lux` as the game's frame does; a lab measuring the moon
  turns the lamps off.
- State a brightness that must hold at any exposure ("as bright as the room", a fullbright
  colour) in multiples of the picture's white (`white_luminance()`), not in cd/m²: a value right
  by day is invisible or blown out at night. Look at every glow change at night too.
- What lights a thing indoors is the game's to hand over: the engine lights smoke, particles and
  ash by the open sky and the sun unless the game passes the room's light (`Blast::light`,
  pre-lit particles), so in a room of a brush world they glow white.

**Judging a picture.**
- A view must find its subject: a shadow, a fog or a glint needs the sun on it. A pass that costs
  more and changes no pixel is a view in the mountain's shade, not a broken pass. Check at the
  map's own hour and at one that lights the look (`--hour=11`, `--hour=12`), and at the LOWEST sun
  the scene can have for anything lit off a noise.
- Measure, don't eye: a glint by contrast against its neighbours, a subject's visibility off the
  depth target, framing as a screen share, a lamp layout against its lighting class in a test.
- Time a pass as the median of several frames with nothing else running. On lavapipe any
  full-screen pass costs about 13 ms at 1280x720, timestamps can land on the wrong row, and a
  resolution change saves the pixels' ratio on a GPU, not on the CPU raster.
- An honest before of a shader change: copy the new shaders aside, `git checkout` the old ones,
  build, run the labs `--tag=before` with the new views in, restore, `--compare=before`.
- Anything that moves is judged in motion, never by stills: a film (`se-client --film=<frames>`,
  a lab's frame-to-frame jump share) shows what a still hides. Any `fract` or `floor` of time in
  a shader must wrap where its result is unseen (a weight of 0, or a state equal on both sides).
- An effect too subtle for the eye (a bend of milliradians, a cull, a scissor) is proved by the
  same run with the pass skipped or switched off, diffed by pixel count; a cull or a scissor
  must match to the byte on the software adapter.
- A small subject must be big enough to judge: a speck far off is under a pixel, so throw an
  effect a few metres from the eye (the explosion labs' yard), and a particle within the pool's
  soft band of a surface (`ParticleSettings::soft_m`) fades to nothing.
- A GPU lab's digest is the same with and without an adapter: plan the shot list once and walk it
  in both paths, count CPU-side metrics before asking for the adapter, attach files in the same
  order in both (an attachment's name enters the digest), and check with `GE_GPU_OFF=1`.

## Finding a cause, pricing a cost

- **Knock out, never guess.** A glow, a dark rim or a cost is found by switching off each thing
  that could make it, one at a time, at one view (`--cvars="<one thing off>"`, or a scratch edit
  of the shader), and printing a pixel row or the GPU span. An hour of guessing at the obvious
  knob has lost to minutes of this more than once; the cause was a neighbour (sparks, a map light,
  a filter) each time.
- **A switch's price is not the bill.** Price a quality stop by its parts first
  (`se-timedemo --price-cvars=...`, a knocked-out part in a release build, `GPU span: p50` over
  three runs at 1440p, where the frame waits on the GPU): the cost was rarely the pixels a stop
  would halve. Time a pass by drawing the same frames without it.
- **Price from a view the subject fills**, by the whole frame's median, with nothing else drawing
  on that GPU (other threads' game windows count). Skipping pixels inside one pass saves nothing
  while every SIMD group still holds one that works: put the working pixels in a pass of their own.
- Work that depends only on the camera's ray (shafts, aerial perspective) goes in a volume made
  once a frame, read once a pixel.

## Labs

**`world`** (`games/fall_line/labs/gpu_world_lab.cpp`): Fall Line's frame from each named view
of a seed (`--seed`, `--views`, `--hour`, `--width`, `--height`, `--taa`, `--scale`,
`--settle`), captured headless; the tiles the cull drew, every pass's GPU ms, the CPU half,
the shimmer of a still and the overdraw probe (shaded per covered pixel, with and without the
prepass) are measured metrics beside each picture.
Run it before and after any change to a pass, and look at every view's picture against its
`look_for`. For a shadow change, run it at several `--hour`s.
A view name takes a turn after `@`: `vista@<deg>[:<pitch deg>[:<lens deg>]]` turns the named
view's eye, and `vista@sun[:<lens deg>]` or `vista@moon[:<lens deg>]` aims it at the sun or the
moon at the scene's hour (`ge::render::aim_at`), in every lab that takes Fall Line's views; the
`gpu-bsp` lab's `--view=<map>:x,y,z,sun[,lens]` (or `moon`) does the same over a classic map.

**`shadows`** (`games/fall_line/labs/gpu_shadows_lab.cpp`): the horizon maps themselves, the
map from straight above at each `--hours` hour with its shadowed share, and the bake counter
of a sun swept from `--from` to `--to` (deterministic, no GPU: `sweep-bakes` is two plus one
per bearing step crossed). A change to the bake or its decision runs it before and after.

**`taa`** (`games/fall_line/labs/gpu_taa_lab.cpp`): a camera flown from a view (`--speed`,
`--turn`, `--frames`, `--scale`), its last frame against the converged still of the same
camera (ghosting, and a picture of the difference eight times brighter), a single jittered
frame against it (aliasing), and two stills after a cut, which must be the same bits. A change
to the resolve, the jitter or the motion vectors runs it before and after.

**`post`** (`games/fall_line/labs/gpu_post_lab.cpp`): every post effect off, at Fall Line's
defaults and each alone at full strength, into the sun through the trees and down the start, with
each variant's post, lens, motion blur tiles, ao and dof passes' ms; `moving` and `motionblur` shoot with
the eye moving at 21 m/s and turning, and `--only=moving,motionblur` runs just those against off.
Ambient occlusion shows best in the `world` lab (`--views=wood --moments=15 --cfg="r_ao 1"`
against `r_ao 0`: the trees' feet and the skiers' boots), and so does depth of field
(`--moments=15 --cfg="r_dof 1"`: each moment focuses on the chase camera's subject). A change to the post pass, the lens pass, the ao pass or the grade runs
it before and after; judge a default by whether the defaults' picture reads as the scene, not as
an effect.

Every pass lands with a `picture` lab. Until the GPU capture exists (M6–M7), a lab draws on
the CPU raster (`engine/lab/raster.hpp`). After that, a lab renders a named view offscreen
(`docs/rendering.md` § Lab hooks), reads it back to a `ge::lab::Picture` and hands it to
`Lab::shot`, so it gets the same caption band, sidecar and contact sheet. Caption every view
with what to look for. The design is `docs/labs.md` § Pictures before and after the renderer,
and the `labs` skill owns how.
