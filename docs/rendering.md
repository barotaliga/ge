# Rendering

How the engine draws a frame: the GPU backend, the frame's passes, and the techniques
each pass uses. Milestones M6 to M8 in `docs/goals.md` build it, and this page is the plan
they build to: M6 built the backend (`engine/gpu`, `engine/platform`); the passes are M7 and
M8. Change this page in the same PR that
changes the plan.

The aim is a picture that looks good and costs little. Every technique below was
chosen against the workload in § The workload, and each one names what it replaces and
what it costs. A technique that does not pay for itself on that workload is listed under
§ Considered and not taken, with the reason, so the question is not reopened without
new evidence.

## The workload

The demo game draws an open mountain to a horizon several kilometres away, seen from a
fast chase camera close to the ground. Per frame, at the top of its picture ladder:

| What | Size | What it implies |
| --- | --- | --- |
| Terrain | One heightfield, about 4 km of reach, a few cm a texel near the camera through a deformable patch | Shading the ground's pixels is the largest single GPU cost, most of all on tile-based (phone) GPUs |
| Vegetation | 30–40 thousand instanced trees in a few shapes, three levels of detail plus impostor cards | The CPU cost of choosing and sending instances, and the shadow pass that draws them all again |
| Props and buildings | Lifts and their moving carriers, a village, gates, fences: hundreds of instanced meshes | Draw submission; per-instance culling, not per-mesh |
| Figures | The player, a few rivals, and up to a few hundred people in a crowd, all skinned | Skinning once and drawing many times (main view and shadows) |
| Snow marks | Trail maps stamped from the skiers' prints every frame | Render-to-texture with max blending, a fine window that follows the camera redrawn from the stamps' history, and a coarse map over the whole mountain |
| Particles | Tens of thousands of spray, snow, rain and cloud particles | Overdraw of soft transparent quads; simulated on the GPU |
| Grass | Hundreds of thousands of blades near the eye in summer, none stored: grown from a cover of triangles every frame (`docs/grass.md`) | A compute scatter with culling and distance thinning into indirect draws; the vertex stage bends each blade in the wind |
| Sky | A physical atmosphere, a raymarched cloud volume, a night sky, aerial perspective on every material | Lookup tables computed on the GPU; a temporal cloud buffer |
| Light | One sun or moon, the sky's light, at most a handful of point lamps at night | No need for a many-light pipeline |
| Shadows | The mountain shading itself over kilometres, sharp shadows under the figures | Two different problems, solved by two different techniques |

Measured on this scene, the costs that matter most are: 200–350 draw calls and about
1 M triangles a frame when meshes are drawn one by one; a sun shadow pass that redraws
most of the scene; CPU time spent choosing instances; shader programs compiled in the
middle of a run, which cause visible hitches; and, on a phone, the ground's fragment
shader taking more than half of the GPU's time. Each of those has a direct answer below.

## The backend: Dawn, native only

The targets are macOS, Linux and Windows on the desktop, and iOS, iPadOS, the Mac App
Store and Android on the stores. There is no web build. Under the hood that is Metal on
Apple, Vulkan on Linux and Android, and D3D12 or Vulkan on Windows.

**Decision: Dawn, compiled natively on every target, through its standard `webgpu.h` C
header.** The header's name comes from the API's origin as a browser standard; nothing
here runs in a browser or ships for the web. Dawn is a native library that translates
that API to Metal, Vulkan and D3D12, and the engine uses it only for that. With no web
build, the case rests on these reasons:

- **One API over every native backend.** Dawn translates to Metal, Vulkan and D3D12.
  Our own layer would mean at least two backends (Metal for the App Store, Vulkan for
  Linux and Android) for agents to keep correct, plus our own barrier tracking and
  memory management.
- **Mobile drivers come with workarounds.** Dawn is the GPU layer of a large browser on
  Android, macOS and Windows, so it carries per-vendor workarounds for driver bugs
  (Adreno, Mali, PowerVR, Apple, and the desktop vendors) that a hand-written Vulkan
  backend would have to rediscover one crash at a time.
- **Validation an agent can act on.** In debug builds, every call is validated and an
  error names the object by its label and says what was wrong. A GPU-side fault in raw
  Vulkan or Metal is often a hang or a corrupt frame with no message, which only agents
  can debug here. Release builds turn validation off (Dawn's `skip_validation` toggle)
  and drop the shader robustness transform (`disable_robustness`), so the checks cost
  nothing in a shipped frame. `gpu::create_device` sets both in a release build
  (`tests/gpu_device_test.cpp` draws with them on).
- **WGSL everywhere, compiled by one compiler.** Tint compiles WGSL to MSL, SPIR-V and
  HLSL, so there is no shader cross-compiler toolchain in the build, and
  `make shaders-check` validates every shader offline.
- **Native extensions without forking the code.** Dawn native exposes what the web
  spec lacks (multi-draw indirect, subgroups, push-constant-like "immediates",
  timestamps inside passes, memoryless transient attachments). The engine turns them
  on per adapter and keeps a path for when they are missing (§ Feature tiers).
- **A software GPU for the main development environment and CI.** Dawn runs on
  SwiftShader or Mesa's lavapipe (Vulkan drivers on the CPU) on Linux. The everyday
  environment and the CI runners have no GPU, and both can still run the renderer and
  capture screenshots (§ Where it is developed).

**What Dawn does not reach, and the native side path.** Dawn's API has no ray queries, mesh
shaders, variable rate shading or second queue, and its backends keep their device, queue and swap
chain to themselves, so a vendor's SDK that records into the game's queue or replaces its swap chain
(Reflex, Anti-Lag 2, DLSS, XeSS, frame generation) has no way in. These are built on THE NATIVE SIDE
PATH (`engine/gpu/native`, M105m), beside Dawn and never instead of it:

- **A native device on the same GPU**: Metal on Apple, Vulkan on Linux and Android, Direct3D 12 on
  Windows, made on the adapter Dawn drew with (matched by its UUID or LUID).
- **Shared resources, not copies**: a texture or buffer is made once and opened on both sides
  (IOSurface on Apple, DXGI shared handles on Windows, opaque FDs and DMA-BUFs on Linux, through
  Dawn's shared texture and buffer memory), and the two queues wait on each other through shared
  fences (Metal shared events, D3D12 fences, Vulkan semaphores). On Vulkan (`gpu::VulkanSide`) the
  side path allocates the image (exportable memory, a mutable RGBA8 with its sRGB view listed),
  releases it to the external queue family and Dawn imports the same allocation. Dawn's Vulkan
  backend signals an exportable semaphore on every submit that touches an imported image, so a
  driver without external semaphores (lavapipe) can import but not use one: `can_share` is false
  there and the feature stays off. Each frame the image goes back and forth: `share` hands it to
  Dawn (the release signals an exportable semaphore Dawn imports as a shared fence and waits on in
  its begin-access; the memory is imported once, the same texture after), `give_back` ends Dawn's
  access, and Dawn's end-of-access fences (opaque semaphore FDs or sync files) are imported as
  temporary semaphores the side path's next submit on the image waits on, after taking it back
  from the external queue family in the layout Dawn left. A fence the side path cannot import is
  waited out on Dawn's queue instead. The round trip without fences runs on lavapipe; the fenced
  one waits for a GPU driver with external semaphores. On Metal (`gpu::MetalSide`, Apple's
  header-only metal-cpp pinned by `cmake/MetalCpp.cmake`) the image is an RGBA8 IOSurface with a
  texture over it; every command buffer the side path commits signals one shared event, one value
  higher each time, which Dawn imports once as its shared fence and begins access behind; Dawn's
  end-of-access fences are Metal shared events too, which the side path's next command buffer on
  the image waits on. Mesh pipelines come from MSL source (Metal 3).
  On Direct3D 12 (`gpu::D3D12Side`) the image is an RGBA8 texture in a shared heap, at rest in the
  common state; Dawn opens its DXGI shared handle as shared texture memory, behind a shared D3D12
  fence every side submit signals, and the side path opens Dawn's end-of-access fences by their
  shared handles and waits on them on its queue before the next submit on the texture.
  The native presenter (`VulkanSide::make_presenter`) is the side device's own swap chain on the
  game's window (or a headless surface in the container): `present` copies a side image into the
  next swap chain image with a blit (scaled where the sizes differ) and queues it, so what needs
  the moment of presenting (the vendors' latency marks, frame generation, HDR on Vulkan) has it.
- **The native presenter**: when a feature needs the swap chain (Reflex's and Anti-Lag's markers at
  the present, frame generation, HDR's colour space on Vulkan), the native side presents the frame
  Dawn drew into a shared texture, in place of Dawn's surface.
- **A WGSL pass on the side's compute queue** (M105j): a pass the engine writes in WGSL is also
  compiled to SPIR-V by Tint at build time (`ge_wgsl_spirv` in cmake/Wgsl.cmake: its bindings keep
  their numbers, uniforms are uniform buffers on the side, the entry point keeps its name), so the
  same text runs in Dawn's frame or on the side device's compute queue, beside the frame. The
  precip flight is the first (`render/precip_side.hpp`): from the same start and parameters its
  particles match Dawn's bit for bit on lavapipe. Side dispatches also write images made for compute
  (`SideImageUse::compute`: storage usage, RGBA8 views only, since no GPU stores to sRGB), which
  Dawn's frame then reads as shared textures.
- **Each feature asks the seam, never the API.** A feature finds what it needs through the side
  path's own verdicts (`gpu/modern.hpp`), and a GPU, driver or platform that lacks it turns that
  feature off, with its reason, and the frame is Dawn's alone as before.
- **Everything else stays on Dawn.** The pass table, the WGSL and the lab captures are Dawn's; a
  native pass draws into a shared target that the next Dawn pass reads.

| What | Through Dawn | On the native side path |
| --- | --- | --- |
| Ray queries | Traced in compute over our own BVH (`r_raytrace`, M104) | Hardware ray queries as a tier |
| Mesh shaders, variable rate shading | Compute culling plus indirect draws | Metal's mesh shaders and rasterization rate maps, Vulkan's `VK_EXT_mesh_shader` and fragment shading rate, D3D12's mesh shaders and VRS (M105l), built and used by no pass: worlds are small and their cost is per pixel |
| Async compute | Compute ordered where the GPU would otherwise idle | A compute queue of the native device beside Dawn's (M105j), built and used by no pass: the hand-over goes through host memory |
| Vendor SDKs | The engine's own pacing (`vid_lowlatency`) and upscalers | Reflex and Anti-Lag 2 on the native presenter, DLSS and XeSS on shared textures (M105k) |
| Frame generation | The engine's own maker in compute (`render/frame_interp.hpp`, M105i), on any GPU | MetalFX's interpolator on Apple (M105i) |
| Explicit barriers | Dawn places them | Only at the side path's own hand-offs (the shared fences) |

**What Dawn native adds over the API's core**, each a tier with a path for when it is missing
(§ Feature tiers): a 16-bit float swap chain on Metal and Direct3D 12 (HDR and EDR output, M105b:
Dawn refuses its own surface colour management natively, so the window puts the Metal layer in
extended linear sRGB itself, and Windows reads a 16-bit float swap chain as scRGB), the
experimental sampling resource table (bindless: any texture by index from any shader, M105g),
subgroups and their size control, multi-draw indirect, and the shared texture, buffer and fence
memory the native side path stands on.

**Alternatives**:

- **Vulkan everywhere, with MoltenVK or KosmicKrisp on Apple.** One API with bindless,
  async compute and full control. It was rejected because agents would own manual
  synchronisation and memory, mobile driver bugs and the Metal translation layer, and
  the workload has no measured need for what it adds.
- **Our own thin layer over Metal and Vulkan.** The most control and the best fit to each
  platform, at the cost of two backends to keep in step.
- **SDL3's GPU API** (stable since SDL 3.2) covers Vulkan, Metal and D3D12, including
  iOS and Android, and SDL is already a dependency. It was rejected for now because it
  has no GPU timestamp queries, which the perf-first goal needs, and it needs a shader
  cross-compiler (SPIR-V, MSL, DXIL) in the build.
- **wgpu-native** implements the same header. Two implementations would double the
  platform matrix for shader and validation behaviour. Code that keeps to the standard
  header keeps the option open.
- **bgfx, sokol_gfx, Diligent, Filament**: each brings its own shader dialect, build and
  abstraction for agents to learn, and none gives more of what this workload needs.

**Where Dawn is built.** The prebuilt GitHub release covers Linux x64, Windows x64 and
macOS (arm64): `cmake/Dawn.cmake` pins one release tag and each archive's SHA-256, and
downloads it into `.cache/deps/` at configure time (the archive also carries `tint`, which
`make shaders-check` runs). The prebuilt library is a Release build, so an MSVC Debug build
refuses `GE_GPU=ON`. The same release carries the MOBILE archives (M11a): an Apple
xcframework (a static library for iOS and iPadOS devices, one for the iOS Simulator, one for
the Mac), Android's static libraries (one an ABI) and a headers archive. Their CMake package
was written by the Android build, with that machine's paths, so `cmake/Dawn.cmake` declares
`dawn::webgpu_dawn` itself over the target's slice and the system libraries it needs (Metal,
QuartzCore, IOSurface, UIKit; Android's log). Only Linux arm64 has no archive; it will build Dawn
from source, and until then builds with `GE_GPU=OFF`, which builds and tests everything except
`engine/gpu`, `engine/render` and the app.

**The iOS Simulator draws no shadowed frame.** Dawn's Metal backend turns comparison samplers
off there (the simulator's Metal has none), and every shadow lookup samples with one, so the
device is lost at the first frame. A device has them. The simulator proves the build, the
bundle and the start; the picture is a device's (M11b).

**The C++ surface.** `engine/gpu` calls Dawn's `webgpu_cpp.h` (`wgpu::Device`,
`wgpu::Buffer`, …), whose handles are reference-counted RAII already. The engine adds
behaviour (the device's choices, the error lines, the manifest's counter, readback, timing)
and no second layer of handles, so the code reads as Dawn's API spells it.

## Mobile GPUs

Phones and tablets (Apple's GPUs, Adreno, Mali) render in tiles. That changes a few
choices, and each is a feature tier, not a separate renderer:

- **No depth prepass on tile GPUs.** Apple's GPUs remove hidden surfaces in hardware,
  and Adreno and Mali have their own early-depth schemes, so a prepass mostly costs a
  second vertex pass. On a tiler, the opaque pass draws front to back with
  `less-equal`, and the two-phase occlusion culling runs one phase against last frame's
  pyramid. The rule against `discard` in opaque shaders matters even more there.
- **Memoryless attachments.** Depth, MSAA colour and other targets that do not outlive a
  pass are transient (Dawn's transient attachments: memoryless on Metal, lazily
  allocated on Vulkan), so they never leave tile memory.
- **Bandwidth over arithmetic.** Targets are 16-bit floats or packed formats where the
  look allows; post work is merged into as few full-screen passes as possible; MSAA
  resolves in the tile.
- **Thermal headroom.** A phone holds its clock only below full load, so the budget for
  the middle of the ladder leaves headroom (§ Measurement), and the game can cap the
  frame rate at 30 or 60 Hz.

## Feature tiers

The device asks the adapter for its own limits (the defaults are far below what a
desktop GPU offers) and turns on every optional feature from the list below that the
adapter has. Each feature has a path for when it is absent. Both paths are captured by
the lab tests, so neither one can rot.

| Feature | Used for | When it is missing |
| --- | --- | --- |
| `timestamp-query` | GPU time per pass | CPU timing only; the frame's stats show `gpu ms: n/a` |
| `indirect-first-instance` | Indirect draws that start at an offset into a culled instance list | Each draw's base offset is read from a small per-draw storage buffer |
| `multi-draw-indirect` (Dawn extension) | One call for every LOD bucket of a family | A loop of `drawIndexedIndirect`, one per bucket |
| `subgroups` | Prefix sums and reductions in culling and the depth pyramid | Workgroup shared memory |
| `shader-f16` | Half-precision particle and post maths | 32-bit floats |
| `float32-filterable` | Filtering the height and sky tables in 32-bit | 16-bit float copies of those tables |
| `texture-compression-bc` / `-astc` / `-etc2` | Compressed textures for authored assets (BC on the desktop, ASTC on Apple and most phones) | Uncompressed RGBA8 |
| Transient attachments (Dawn extension) | Depth and MSAA targets kept in tile memory on mobile | Ordinary textures |
| Sampling resource table (Dawn, experimental; the adapter allows unsafe APIs for it to be listed) | Bindless: a material's maps by index from one table (M105g) | Texture arrays per size class and the material table |
| `subgroup-size-control` | A compute entry's subgroup size fixed (`@subgroup_size`) where a reduction is written for one width | The adapter's own width |
| Shared texture memory (Dawn: an fd on Linux, an IOSurface on Apple, a DXGI handle on Windows) | An image the native side path drew, read by Dawn's frame with no copy (M105m) | The side path stays off |
| Shared fences (Dawn: a Vulkan semaphore fd, an MTLSharedEvent, a DXGI fence) | The side path and Dawn's queue waiting on each other each frame (M105m) | The side path stays off |

Only Dawn's core API is a hard requirement. Compatibility mode (Dawn over GLES or D3D11)
is not targeted, because its limits (few or no storage buffers in the vertex stage)
would rule out vertex pulling. On Android that means a Vulkan 1.1 device, which covers
the phones that can run the game at all.

## The frame

The frame is a fixed, ordered **pass table**: one function in the game's app lists the
passes in order, and each pass declares the named targets it reads and writes. Dawn
schedules barriers from those uses. There is no general render graph; the table is the
graph, written out where an agent can read it. A pass has two halves:

```cpp
void prepare_terrain(gpu::Device&, Terrain&, const FrameView&);   // CPU: decide, stage, upload
void encode_terrain(const Terrain&, const gpu::PipelineSet&,      // GPU: bind and draw;
                    FrameRecorder&, wgpu::CommandEncoder&, ...);  // makes no decisions
```

**As built (M7a).** The table is a `constexpr` array of `render::PassRow {name, reads,
writes}` in the game's app (`games/fall_line/app/frame.cpp`, `kPassTable`), the read and
write lists space-separated target names; `render::check_pass_table` names any read before
its write (or a pass listed twice) with no GPU, and the `world` lab holds the game's table
to it. Each pass is opened through `render::FrameRecorder`, which gives it its timestamp
pair and its row in `FrameStats` (GPU ms a frame late, draws, dispatches, the CPU half).
The camera is at the origin of every matrix (the GPU works camera-relative in float, so a
point kilometres away keeps its millimetres), and depth is **reversed-z with an infinite
far plane** in `Depth32Float`, cleared to 0 and tested `greater`. The frame block (`FrameUniforms`,
`render/wgsl/frame_types.wgsl`) and the sky's tables are group 0 of every draw
(`render/wgsl/frame.wgsl`).

The order, with what each stage is for:

1. **Upload.** Each buffer that changed gets one `queue.writeBuffer` from a CPU staging
   array that `prepare` filled. Instance data sends only the ranges that changed.
2. **Compute, before any view is drawn:**
   - the sky's tables, only when the sun moved more than a threshold (§ Sky);
   - the aerial-perspective volume for this camera;
   - the terrain's horizon map, a slice a frame while the sun's bearing moves (§ Shadows);
   - stamping this frame's contacts into the snow-mark maps;
   - particle simulation;
   - skinning for figures that are drawn in more than one view;
   - instance culling, phase one (§ GPU-driven instances).
3. **Shadow views:** the cached sun cascades when they are due, and the figures' shadow
   atlas every frame.
4. **Depth prepass** (desktop GPUs; skipped on tile GPUs, § Mobile GPUs) of the terrain and opaque instances, then a **depth pyramid**
   (Hi-Z) built from it, then culling **phase two** for what the pyramid shows was
   wrongly culled.
5. **Opaque colour** with the depth test set to `equal`: every pixel of the expensive
   snow shader runs exactly once, whatever the draw order. This is the direct answer to
   the ground's fragment cost, and it lets the ground's shader drop `discard`, which
   tile-based GPUs pay for across a whole draw.
5b. **Grass** (`render/grass.hpp`, `docs/grass.md` § Drawn): its blades grown by
   `grass.scatter` (after the frame's uniforms; any time before the draw) and drawn by `grass`
   after the opaque colour, testing and writing the depth, as blades bent in the wind.
6. **Sky and clouds:** the sky behind the depth buffer; the cloud volume over it (marched at a
   quarter of the pixels, a quarter of those each frame and the rest reprojected from the last,
   then upsampled by depth and resolved by TAA: § Sky).
7. **Water** (`render/water.hpp`, `docs/water.md` § Drawn): the opaque frame's colour and
   depth copied (`water.copy`), then every body drawn over it (`water`), reading the copies
   for what lies under it and what it mirrors, testing and writing the depth, so what follows
   sits in front of or behind it; both rows run empty with no water in view (`box_in_view`, a body's box with room for its waves; a pool behind the eye costs nothing, and no scene copy). A pool in the frustum behind a wall costs no copy either: the boxes round what reads it are drawn against the depth, and one visible pixel dispatches it (`render/scene_copy.hpp`; the lava's and the slime's `liquid.copy` the same). The same test turns on what is drawn over one box with no depth test, the air over a lava body and the light a pool throws on its room (`draw_shown`). With the eye
   under a body, `water.below` draws the surface seen from under it of every body the eye is
   under (Snell's window, the world above bent through it, total internal reflection past it;
   a flooded passage's far pool too, the depth test keeping the nearest) into targets of its own,
   `water.shafts` marches the sun's shafts through the water at a quarter of the pixels (they
   were most of the view's cost at every pixel: 15 ms of a 21 ms frame at 2560x1440 on the M3
   Max), and `water.under` redraws the picture as seen through the water, the underside laid in where the
   eye's ray meets it first (`render/underwater.hpp`). A game that draws its world again for the
   water (a classic map's `bsp.views`: a planar mirror in the pool's plane, the view up from under
   it; `bsp/app/bsp_views.hpp`) encodes it before these and hands it in (`WaterViews`), the models
   and the fires laid into the mirror by depth ("water.figures", `bsp/app/water_figures.hpp`). A classic
   map's room round the eye (`bsp.probe`, § The scene in a mirror) is drawn before the opaque
   map, which reads it.
   A lava's own air (`render/lava_air.hpp`, `docs/liquids.md` § The air over a lava): the melt's map after
   the lake's step (`lava.maps`), the smoke marched a ray a block of pixels into a coarse target
   (`lava.air`), then laid on the picture and its embers drawn at the end of `liquid`.
8. **Transparent:** particles and glows, softened against the depth buffer.
9. **Temporal resolve:** anti-aliasing and upscaling to the output size (§ Anti-aliasing).
10. **Post:** one compute pass for exposure, bloom, the colour grade, tone mapping, dither
   and the output encoding (§ Post).
11. **UI:** the HUD and cards, at output resolution.

**As built (M7c).** Fall Line's table runs `sky.tables`, `terrain.cull`, `terrain.horizon`,
`terrain.depth`, `hiz`, `terrain`, `sky`, `taa`, `post`. The terrain draws twice from one
vertex stage whose position is `@invariant`: depth only (`terrain.depth`, `greater`, writing),
then shaded where the depth is `equal` with the depth read only (`terrain`), so a covered
pixel's snow shader runs once. The `world` lab's overdraw probe (`encode_terrain_overdraw`)
counts it: exactly 1 a covered pixel, but where two clipmap rings meet at the very same depth
and both pass `equal` (a few pixels in ten thousand); with no prepass the same draw shades 1.0
to 2.2 a pixel on seed 38's views, by how much of the mountain hides behind itself. The
**Hi-Z pyramid** (`render/hiz.hpp`) reduces the prepass's depth to an `R32Float` mip chain from
half the render size down to 1 × 1, each texel the farthest depth (reversed-z: the minimum)
of every texel below it that overlaps it, so an odd edge is never dropped; it matches its CPU
reference (`hiz_reduce`) texel for texel, and the instance families' second culling phase
reads it (§ GPU-driven instances). The colour pass and the sky write the **motion target** (`RGBA16Float` at
the render size: rg the uv this pixel's surface moved since the last frame, unjittered; b the
reactive mask, 0 for the ground and the sky but where the snow's glitter writes it (M8a), and
particles' later) from
the frame block's `prev_view_proj` and `eye_delta` (`FrameHistory`, `frame_types.wgsl`'s
`screen_motion`); the sky's motion is the camera's turn alone.

**As built (M7d1).** The table grows the instances around the terrain's: `sky.tables`,
`terrain.cull`, `instances.cull` (phase one, reading the last frame's pyramid),
`terrain.horizon`, `terrain.depth`, `instances.depth`, `hiz`, `instances.cull.late`,
`instances.depth.late`, `terrain`, `instances` (both phases' lists, tested `equal`), `sky`,
`taa`, `bloom` (M7d3), `post`; M8e2 adds `skinning` straight after `sky.tables`, writing
`figures.posed`, which every pass that reads the figures' family reads. The late phase's depth lands before the colour pass, so it is still shaded
once; the late phase's draws are not in this frame's pyramid, which only makes the next
frame's phase one keep a little more.

**No pipeline is created after load.** Every pipeline the game can use is listed in a
manifest and created with `createRenderPipelineAsync` behind the loading card. The GPU
layer counts pipeline creations, and after load a creation is an error that names the
pipeline and says to add it to the manifest. A missing entry fails the lab tests
instead of causing a hitch in a run.

**As built (M7d2).** The sun's shadows land between the horizon bake and the prepass:
`shadows.cull` (the casters' cull into each map drawn this frame), then `shadows.near`,
`shadows.far` and `shadows.figures`, each a depth-only pass into its layer of the shadow maps;
the `terrain` and `instances` rows read `shadows.maps`. A cascade that is not due still opens its
pass (read-only, nothing drawn), so the recorder's GPU times keep their order.

## Frame pacing

How a window's frames meet the display matters as much as how fast they are drawn: a frame that
starts at the wrong moment either waits in the swap chain's queue (lag between the mouse and the
picture) or misses its refresh (a repeated picture). The pacing is the engine's, whole
(`engine/loop/pacing.hpp` the arithmetic, `engine/platform/pacing.hpp` the cvars and the wait,
`engine/gpu/frame_gate.hpp` the frames in flight); a game wires it in a few lines (Shooter's
Edge's `client/window/main.cpp`). The `pacing` lab runs every strategy against a model of a display and
measures the lag and the judder each gives.

A frame, in order: the GPU's queue waited down to the frame latency (the gate, before the input
is read: the time a frame waits is time its input does not age), the cap waited on its grid, the
input read, the game stepped by the STEADY time, the frame drawn and presented, the gate told.

| Setting | Default | What it does |
| --- | --- | --- |
| `vid_vsync` | 1 | Present at the refresh (FIFO); 0 presents as soon as drawn (immediate, else mailbox): a desktop's compositor shows the newest at each refresh, a fullscreen display tears |
| (the frame latency) | 2 | GPU frames that may be queued when a frame reads its input; no setting, `vid_lowlatency` brings it to 1. The swap chain keeps 2 images (3 at latency 3; Apple's Metal layer takes it through `platform::set_swap_images`, its own default being 3) |
| `vid_steady` | 1 | At vsync the game's frame time is whole refreshes (`loop::SteadyClock`), the difference from the wall clock repaid a twentieth a frame: the motion is even whenever the frame started |
| `cl_maxfps` | 0 | A cap in frames a second on a fixed grid of deadlines (a late frame paid back by the next; a frame late by a whole interval restarts the grid) |
| `cl_maxfps_hz` | 0 | The cap as a multiple of the display's refresh (`platform::refresh_hz`); wins over `cl_maxfps` |
| `vid_vsync_lagfix` | 0 | With vsync, each frame starts just in time to finish before its refresh (`loop::VsyncPhase`): the refresh's phase from the acquires that block, the frame's cost the worst of the last 8 (start to the GPU's last work, less the acquire's wait), the start the next refresh less the cost and 1 ms spare. The window waits for its GPU after each present to measure the cost, so a frame that takes more than a refresh runs as at a latency of 1 |
| `vid_lowlatency` | 0 | The low-latency mode over the settings above, which it leaves as the player set them (`loop::in_force`, M105c): 1 one GPU frame in flight and, at vsync, the just-in-time start (the least lag vsync gives, every platform); 2 that with vsync off and a cap at 0.97 of the refresh unless the player's own is lower (the least lag of all: whole on a display of variable refresh, tearing on another). The vendors' own modes (Reflex, Anti-Lag 2) wait on Dawn handing out its queue (M105k) |
| `scr_showfps` | 0 | 1 the rate in the top-right corner; 2 with the last 120 frames' times as bars, the refresh's interval dashed, a missed refresh red |
| `framestats` | | One line: the rate, the 1% low, the percentiles, the jitter, the hitches, the waits (the cap's, the GPU's queue's, and the swap chain's for a free image: a frame that waits there is held by the display, one that waits on the GPU is held by its own cost), the display's refresh, the cap, the present mode |
| `profile [frames]` | 600 | The next frames timed part by part (`prof/frames.hpp` over the timing zones): the frame's median, p99 and worst; each part's own time (mean, median, p99, worst, share) and heap allocations a frame; the time in no part; and the five slowest frames with the parts that made each slow. `profile stop` reports at once. Beside `gpustats` (the GPU's passes), it says whether a slow frame is the CPU's and which part, on the player's own machine |
| `r_speeds` | 0 | Once a second, what the frames cost (`render/debug_views.hpp`): the frames drawn, the mean frame, the CPU's part, the GPU's span, the draws and dispatches a frame; 2 adds the five dearest passes of the last frame |
| `r_showtris`, `r_shownormals`, `r_drawworld`, `r_nocull`, `r_measureoverdraw`, `r_showimages` | 0 (`r_drawworld` 1) | The debug views, cheats: triangle edges, normals, the level left out, culling off, overdraw as heat, the loaded images as a sheet; a game binds them (`add_debug_view_cvars`) and its passes honour what they can |
| `imagelist`, `modellist`, `shaderlist`, `skinlist` [word] | | What the game has loaded, each row its size, name and note, the total last; a word keeps the rows whose names hold it (`add_asset_list_commands` over the game's `AssetLists`) |

**A pass's real GPU time on the Mac.** Metal's tiled GPU runs one pass's vertices beside the
last one's pixels, so `gpustats`' per-pass timestamps overlap and add up to more than the frame's
span. A pass's own time is read from Instruments' Metal System Trace (`xcrun xctrace record
--template 'Metal System Trace' --attach <the process> --time-limit 10s`) with `GE_GPU_LABELS=1`
in the game's environment, which hands our pass labels down to Metal so each encoder carries its
pass's name (issue #1521's run).

**Why these defaults** (the `pacing` lab, 120 Hz, a light and a heavy load): the old loop (vsync,
Metal's three images, nothing else) held every frame ~25 ms from input to picture. Two images and
two frames in flight take that to ~16.6 ms with no missed refresh until the CPU or the GPU alone
passes a refresh; one frame in flight is ~13.7 ms but misses refreshes once CPU and GPU together
pass one. A cap at the refresh looks ideal on paper and is undone by the display's clock drifting
from the CPU's. Vsync off is the least lag at vsync's rate of pictures and the most judder unless
the frame rate is far above the refresh (why the classic competitive setting is vsync off at
hundreds of frames). Variable refresh with a cap a few percent under the panel's top rate is
best of all where the display has it. The lag fix (`vid_vsync_lagfix 1`) keeps vsync's even
pictures and takes the light load to ~8.8 ms (its frame plus the 1 ms margin and the wait for the
display's scan); under the heavy load, where a frame does not fit a refresh, it cannot help and
runs as one frame in flight.

**Stated once:** the frame's own interpolation (models, the eye: the client's `model_lerp.hpp` and
the eye in `present.cpp`) is what makes a 77 Hz server look smooth at 120 Hz; the pacing makes
the pictures land evenly. Both are needed.

## GPU-driven instances

Every repeated thing (trees, rocks, props, carriers, crowd members, gate poles) is an
**instance family**: one storage buffer of instances in SoA layout (position, rotation,
scale, kind, flags), a table of meshes with their LOD ranges and bounding spheres, and
the indirect draw arguments for each (mesh, LOD) bucket. The CPU never walks the
instances in a frame. It writes only the instances that moved.

Culling is a compute pass over every family for every view:

1. **Phase one:** test each instance against the view's frustum and last frame's depth
   pyramid, choose its LOD from its projected size (with a dithered cross-fade band
   between LODs, so a change never pops), and append the visible ones to a compacted
   list for each bucket. Atomics or a subgroup prefix sum give each instance its slot,
   and the bucket's instance count is written into its indirect arguments.
2. **Phase two**, after the depth prepass: retest the instances that phase one rejected
   by occlusion against this frame's pyramid, and draw the ones that are visible now.
   This two-phase scheme removes the one-frame-late artefacts of plain reprojected
   occlusion culling when the camera turns fast.

Shadow views run the same pass with their own rule. An instance casts when its shadow
can reach the shadowed area, not when it is near the camera, so riding towards a wood
never switches its shadows on.

Each bucket is one indirect draw, or one multi-draw indirect call for a whole family
where the feature exists. The forest and the crowd then cost a handful of draws
whatever their size, and the CPU's frame cost no longer grows with the instance count.

**As built (M7d1)** (`render/instances.hpp`, `instances_cull.wgsl`, `instances.wgsl`). A
family's meshes are built on the CPU (`render/mesh.hpp`: boxes, cylinders and cones,
ellipsoids, faceted, wound outward) and packed to three words a vertex: the position in
16-bit steps of the mesh's box, a part (a material slot) and the normal octahedral in two
snorm16s. The vertex stage pulls them from one storage buffer, so a family is one pipeline
whatever its meshes. The instances are five streams of `vec4f` in one storage buffer
(position and material, rotation, scale and mesh, last position, last rotation, the last two
for the motion target); `set_instances` writes a range, and the CPU keeps a mirror so a write
carries the old pose into the last one. A **bucket** is one (phase, LOD) pair with its own
`DrawIndexedIndirect` arguments; portable indirect draws carry no first instance, so the
bucket rides in `base_vertex` (`bucket << 20`) and the vertex stage reads its list slot from
`vertex_index >> 20` and `instance_index`.

The cull is one thread an instance. **Phase one** drops what lies outside the frustum, what
is under 0.35 px of radius, and (with a last frame) what the last frame's pyramid hides,
seen through the last frame's camera; that last kind is marked. **Phase two**, after the
pyramid, retests the marked ones against this frame's. The test projects the bounding
sphere's box, widens its rectangle by a render pixel (the last frame was drawn under a
jitter this camera does not have), reads the mip where the rectangle spans at most three
texels a side and compares the box's nearest depth with the farthest there. A mip's size is
taken from the pyramid's halving, never from `textureDimensions(hiz, mip)`, which the
software adapter answers wrongly when the level differs between threads. The **LOD** is
picked by the radius on screen against each LOD's least size, with a band of ±15 % round
each threshold where the instance is appended to both LODs and each discards its share of
pixels by a dithered threshold in the depth prepass only (the colour pass tests `equal` and
never discards); `pick_lod` is the CPU twin. The lit draw shades by the sun, the ground's own
horizon shadow at the instance's point (`terrain_common.wgsl`'s `ground_shadow`, shared with
the terrain) and the sky's light, hazed like the ground. Back faces are culled: the world is
left-handed and the view a reflection, so a front face is clockwise on screen.

The **cull check**: the `world` lab draws every view a second time with occlusion culling
off and counts the pixels that differ, which must be none (`cull-faults`);
`tests/render_instances_test.cpp` holds the phases' counts on a wall with boxes behind it.
On seed 38 at 640 × 360 a run's moment draws about 3,000 trees of 21,000 and the pyramid
hides about 9,000; the forest is twenty meshes (five forms, four variants each) at three LODs
each (`games/fall_line/kits/mountain/app/trees.hpp`), 9 to 384 triangles a tree.

**Seeing through (M26g)** (`set_see_through`, `SeeThrough`). A follow camera in a wood sees
crowns, not its subject. A family may be told the point the camera frames; every upright
instance whose crown holds the eye or crosses the line from the eye to that point (stopped
0.6 m short of it, so a tree beside the subject and not before him stays whole) keeps only a
dithered share of its pixels in the depth prepass, easing from all of them 1 m off the line
to 15 % on it. An instance stands as its axis (its position up its rotated +y by its y
scale) and its crown (the larger of its x and z scales), which is what a unit-sized upright
mesh at its true size is. The share is computed per instance in the vertex stage (a branch
on a uniform when the family is not seen through), uses the LOD band's dither, so in a band
the two LODs together keep just that share, and moves smoothly with the line, so nothing
pops; under TAA the screen door reads as a ghost of the tree. The shadow maps draw it whole,
so its shadow stays on the snow. `see_through_keep` is the CPU twin; the `camera-world` lab
measures how much of the skier each outside lens sees in the densest wood of seed 38: 80 to
93 % of him, against 0 to 33 % with the trees drawn whole.

## Geometry and resources

- **Vertex pulling.** Meshes of one vertex format share one large storage buffer, and
  the vertex shader reads its vertex by index. Pipelines are keyed by material model,
  not by mesh, so there are few of them.
- **Compact vertex formats.** Positions are 16-bit normalised integers inside the mesh's
  bounds, normals and tangents are octahedral-encoded 16-bit pairs, and texture
  coordinates are 16-bit. This is about a third of the bytes of 32-bit floats, and
  vertex bandwidth is what instanced meshes spend.
- **A substitute for bindless.** Material parameters live in one storage buffer indexed
  by a material id. Textures of a size class live in one texture array indexed by a
  layer id. A draw selects both by an index, so draws of different materials do not
  change bind groups.
- **Bindless where the driver has it** (`gpu::TextureTable`, M105g). On the `resource-table`
  tier every texture sits in one table a shader reads by slot
  (`getResource<texture_2d<f32>>(slot)` under `enable chromium_experimental_resource_table;`),
  so textures of any size need no array per size class. The table takes one bind group slot of
  the four, its pipelines are made on `table_layout`, and each pass sets it before drawing. The
  slot must be the same across a draw (a material's, an instance's): on a Vulkan driver an index
  that differs pixel to pixel reads one lane's texture for all (measured on lavapipe), so a
  per-pixel choice goes through the material buffer, not the table. A slot never filled or freed
  reads `hasResource` false. Where the tier is missing the arrays above stay the path.
- **Meshlets** (`render::build_meshlets`, M105l): a mesh cut into clusters of at most 64 vertices
  and 124 triangles, the unit a mesh shader draws (one workgroup a meshlet) and a cluster cull
  tests. The cut grows each meshlet from a seed by the neighbour adding the fewest new vertices,
  nearest its centroid, so meshlets are compact patches (a 32 by 32 grid: 22 meshlets, 93 triangles
  each on average). Each keeps a bounding sphere and a normal cone (axis, cutoff, apex) that skips it
  whole when it faces away from the eye (`meshlet_backfacing`).
- **Virtual textures** (`render::VirtualTexture`, M105h): a texture far larger than memory,
  read through a page table into an atlas of the pages that are in. The texture is cut into pages
  (128 texels a side by default) at every mip down to the one that is a single page; the atlas
  holds tiles of a page and a 4-texel border of its neighbours, so the bilinear read stays inside
  its tile. A material's shader holds `VirtualTexture::wgsl(group)` and calls `vt_sample(uv)`:
  the read picks the mip its footprint asks, sets that page's bit in a feedback buffer (an
  `atomicOr` from the fragment), and reads the page table (an R32Uint texture with a mip per page
  mip), whose entry names the tile of the page or, while the page is not in, of its nearest
  ancestor that is: a read never misses, it is only coarser for a frame or two. The feedback is
  copied out after the frame and mapped without a wait (a ring of three; a frame whose slot is
  busy drops its feedback); `update` then streams in up to its budget of the pages asked, coarse
  mips first, from the game's fill (an image's mips with `vt_fill`, the texture cache's pages),
  evicts the tiles read longest ago, and writes the table again. The last mip's page is always in.
  Plain WGSL, so every adapter runs it, the software one included (`render_virtual_texture_test`
  on lavapipe: the fallback, the streaming, a zoom to mip 0, eviction in a full atlas). It reads
  one mip (no blend between two) and no anisotropy: the pages are what the classic maps' enhanced
  textures and baked light need first.
- **Bind group frequency.** Group 0 is per frame (camera, sun, time, the sky tables),
  group 1 is per pass (the shadow maps, the snow-mark maps), group 2 is the material
  table and texture arrays, and group 3 is per draw (instance list, bucket offset).
- **Procedural meshes are built on the CPU at load**, from the game's seeded data,
  directly into the shared buffers. Nothing is generated mid-run except the instances'
  positions.

## Authored models

Most of what the game draws is built in code at load (above). A few things are worth
authoring: the rigged, detailed objects the camera sits close to (the skis, the player's
figure, the machines). They come in as **glTF 2.0**, and a mod's skinned model as the
skeletal model file (`.iqm`, below).

- **Loaded once, into the engine's form** (`engine/assets`, the `assets` skill). The loader
  (cgltf) fills a `Model`: every node a joint, every mesh skinned (a rigid part bound
  whole to its node's joint), the base colours as materials, the clips baked at 60 Hz. glTF's
  frame is mirrored in x into the world's, so a model faces heading 0. Nothing after the
  load reads glTF.
- **A mod's skeletal model** (`assets/iqm.hpp`): the `.iqm` file (version 2) is read into the
  same `Model`: its joints at rest, one mesh a file's mesh (a run of one name joined), the
  material names a game reads as textures, and each animation baked at 60 Hz from its 16-bit
  frames. Its frame is +z up and front +x, turned into the world's with a mirror, so a triangle
  faces as its normals say. `write_iqm` writes a `Model` back, which is how the tests and the
  `models` lab (`--format=iqm`, or `--model=<file>.iqm --metres=0.025`) make one in code. A game
  that draws vertex-animated models draws one as it draws them: `morph/skeletal.hpp` poses each
  clip on the CPU at a steady rate (20 a second in Shooter's Edge) into a morph model's frames, a
  clip a frame group, and the morph pass blends between them. A few hundred frames of a few
  thousand vertices is a few megabytes, and every lighting, tint and warp path of the morph pass
  is the skeletal model's with no new pipeline; the GPU skinning pass stays the authored models'.
- **Morph targets are read too**: each mesh's targets (offsets of its positions and normals from
  the bind, named by the mesh's `targetNames`) and its default weights, and each clip's weights
  channels baked at 60 Hz into a track a mesh (`MorphTarget`, `MorphTrack` in
  `assets/model.hpp`). A pose takes a mesh's weights (`sample_weights`), adds the weighted
  targets to the bind (`morph_mesh`) and skins that; the `models` lab draws a morph model's
  clips that way, frame by frame. On the GPU, a classic model's whole-frame animation is the
  morph-mesh pass below; the skinning pass skins the bind alone.
- **A base colour texture is baked into parts at load** (`assets/image.hpp`, its PNG reader
  palettes included). Each triangle takes the texel at its middle (NEAREST, repeating, through
  the texture's KHR_texture_transform), linear and times the base colour factor, as a material
  of its own colour (`<material>#rrggbb`, at most 256 a model), and a vertex two colours share
  is split. A low-poly kit's colour atlas (flat swatches, the common free kits' one 512 x 512
  palette PNG) then draws exactly in every pass that draws parts (the instances, the skinning,
  the shadows, the `models` lab) with no texture on the GPU and nothing more a frame. Not
  taken, for now: sampling the texture per pixel, which needs UVs in the packed vertex and a
  texture binding in every instanced pass; it waits on a model whose texture is a picture
  rather than an atlas (the loader notes one: a face whose corners read other colours than its
  middle).
- **Posed on the CPU, skinned on the GPU.** A frame samples a clip (or the game's own pose)
  into the joints' locals, chains them to model space and multiplies the inverse binds into
  a bone palette (`assets/pose.hpp`; no allocation). The `skinning` compute pass
  (`render/skinning.hpp`) moves each vertex by the linear blend of its four joints and packs
  it, in the packed vertex format above, into the mesh's slot in an instance family's vertex
  buffer. Every view that draws the family then reads the posed mesh, so the cull, the LODs
  and the shadow casters need nothing new. Positions are packed into the mesh's REACH (the
  box of every pose) and the mesh's sphere is the reach's, so the cull keeps a figure in
  every pose.
- **Made in Blender, by script.** A model's source is a Blender Python builder run headless
  by `ge asset build`, fed the game's own numbers as a data set (`GE_ASSET_DATA`, compiled into
  the `assets` executable), so a skeleton or a ski's sidecut is stated once, in the code. The
  committed `.glb` is the engine's input, beside a STAMP of the hashes of everything it was
  built from and under a size BUDGET its manifest states (`engine/assets/manifest.hpp`); the
  `assets_check` test fails a model older than its sources or over its budget, and CI never
  runs Blender.

**As built (M8e1).** The loader, posing, the CPU reference and the `skinning` pass, held to
each other within one 16-bit step on the software adapter (`tests/render_skinning_test.cpp`),
and the `models` lab. **M8g** added `ge asset` and the first built model, the skier on the
reference skis (`games/fall_line/kits/skier/assets/skier/`), and **M8e2** its poser (`games/fall_line/kits/skier/app/rig_pose.hpp`: the rig posed from a `SkierState`, then `rig_locals` for the model, ready for the palette and the `skinning` pass) and the model drawn in Fall Line's frame:
the committed `skier.glb` is compiled into the game as bytes (`cmake/EmbedBinary.cmake`), the
figures' family holds one skinned mesh a racer packed into the poser's fixed reach
(`pose_reach`, held by `tests/skier_rig_pose_test.cpp` over the ride scenarios), each racer's
poser keeps its lags between frames (`FrameScene::dt`; `settle` for a still or a jump), his
palette is written before the frame is encoded and the `skinning` pass runs straight after the
sky's tables, so every view that reads the family (the culls, the prepass, the colour pass, the
figures' shadow atlas) reads the posed mesh. Each skinned vertex carries its own **motion**:
the family keeps a skinned LOD's last frame's positions after its vertices (two words a
vertex, `lod_last`; the bind's to start), the `skinning` pass copies the position it replaces
there before writing the new one, and the colour pass reads it (`Lod::motion`) for the
vertex's last place, so a limb that swings between frames is not smeared by TAA; a cut, a still
and a slot left undrawn settle the skin (`settle_skin`), so the next pose moves nothing. The
`taa` lab's `--scenario=turns` chases the skier through his turns: the ghosting against the
converged still falls from 0.45 to 0.35 levels (0.95% to 0.73% of the pixels off) with it.

**The crowd: palette families (M8e2).** Hundreds of figures of one mesh, each in a pose of its
own, are not a skin each: a **palette family** (`create_family`'s `palette_joints`) holds every
instance's palette in a storage buffer of its own, twice (this frame's half and the last
frame's, swapped by each `set_palettes`, both written after a cut). Its LODs (`palette_source`)
keep the bind pose packed into the reach box and, after the family's vertices, each vertex's
four joints as bytes and four weights as 16-bit unorms (three words a vertex). The draw's
vertex stage, shared by the prepass, the colour pass and every caster, poses each vertex by the
linear blend of its instance's palette rows, and by the last frame's rows for its motion, so no
pass runs and nothing is stored a figure: a palette costs 48 bytes a joint a frame to upload.
`pose_palette` is the CPU twin, within 1e-4 m of `skin_mesh`; `tests/render_palette_test.cpp`
draws two limbs in poses of their own as one palette family and through the `skinning` pass and
finds the same depth on every pixel either covers.

## The view model

A first-person game draws the weapon its player holds in front of the eye (`engine/viewmodel`,
row M48). Three questions decide how it looks, and each has one answer in one file:

- **What it is** (`held.hpp`): a `HeldModel`, morph frames (a position and a normal a vertex a
  frame) over shared triangles, coloured by a skin read at its UVs (its glowing texels lit by
  themselves) or by a colour a vertex. Any format is converted into it once, at load: a glTF
  posed into frames (`held_from_model`), a game's own morph format by its reader. `fit_mount`
  turns a model authored in any frame so its muzzle is +z and its up +y without mirroring it,
  scales it and puts the grip at the origin.
- **Where it is** (`place.hpp`): an affine from the held frame into the view's, a display frame
  at a time from the look, the eye's own bob and the moments (a shot, a landing, a weapon put
  away): the rest offset low and right, the bob pushed forward, the sway that lags a turn on a
  second-order follower (so a gun has weight), the kick on a stiff spring, the put-away at a
  steady rate, and the breath at rest: the gun rises and falls about 15 times a minute, each
  breath drawn its own depth and length (now and then a sigh) and the hands wandering slowly, and
  after a run the body's exertion (climbing with ground speed, falling over about ten seconds)
  makes it faster and deeper until it settles. Presentation only; comfort (`v_motion`) scales every motion the player did not
  command. A classic row and a modern one are the starting points.
- **How it is lit** (`light.hpp`): by the place the player stands in, never by a fixed lamp. A
  game samples its baked light at the player (the lightmap under the feet, a light grid's cell,
  the sky and the sun) as a probe of an ambient and a direct colour, and hands its local lights
  (torches, lamps, a muzzle flash) on the same fall-off law as the renderer's local lights. The
  strongest eight at the grip are kept, a floor keeps a gun in the dark a silhouette, and the
  surface is a wrapped Lambert with a Blinn highlight.

Shooter's Edge's walls multiply their map's painted light in the display's values, so a tenth of
the light is next to black on them. Its held weapon is brought to the same
(`games/shooters_edge/client/held/held_light.hpp:held_as_walls`), a channel at a time, with the least
light at 0.01 of white. A lamp throws on it what the map's light builder had it throw on a wall
there, taken out of the floor's light that already holds it. In the living light (`r_living`), where
walls and weapon are both lit as light is, a material weapon is held under `kHeldLivingMost` whites.

**The draw** is two passes into one target: the world, then the depth cleared and the gun drawn
through its own lens, so it is never cut by a wall it is pushed into and a wide view does not
stretch it. `raster.hpp` is the CPU reference every lab draws with (`viewmodel`, on the stage's
corridor and its six named lights). The GPU pass (`render/viewmodel.hpp`, M48c) draws the same
light per pixel and is held to that reference.

**What it is made of** (M48l). A model that comes with a normal picture or a surface picture
(occlusion, roughness and metal) is lit as that material; one without is lit as above, by the same
shader text and to the same bits. `HeldDraw::material` false draws any model by its colour alone,
which is what a classic look asks for.

- **The pictures** (`assets::Material`, read by `load_gltf` with `keep_textures`): `normalTexture`
  with its scale (tangent space, +Y up), `metallicRoughnessTexture` with its factors, the
  occlusion in its red when `occlusionTexture` names the same image, and the emissive colour times
  `KHR_materials_emissive_strength`. All of them are read at the base colour's coordinates.
  `held_from_model` works the factors in and fills `Skin::normal`, `surface`, `emissive` and
  `emissive_rgb`.
- **On the GPU** (`render/material_maps.hpp`) they are one texture array with mips. A mip's lost
  normals become roughness, so a fine pattern far off turns matt instead of sparkling.
- **The light** (`wgsl/skin_material.wgsl`, `viewmodel/material.hpp` on the CPU): GGX highlights,
  the fine normal turned by a frame found from the screen's derivatives (so no tangents are stored,
  and a gun in the left hand is right by itself), the roughness widened where the normal turns
  fast, occlusion on the even light and the reflections but never on a lamp, and a glow that may
  be brighter than white, for the bloom to spread.
- **The reflection** is the room's cube where the game keeps one (`set_viewmodel_probe`, § The room
  round the eye) and the light the gun stands in, brighter overhead, where it does not. Made with
  `soft`, the cube has blurred levels under it (`encode_room_probe_soften`, once a frame after its
  faces), and a rough metal reads the level as wide as its highlight.

The `gpu-held-material` lab holds the pass to the CPU twin, a left hand to the right one flipped,
and pictures the same weapon in the three looks. `gpu-morph-material` pictures it standing in the
world beside two crates.

**A gun on the left** (`Placement::mirror`, a left-handed player's: Quake II's `hand 1` or
`cl_gun 3`) is the right-handed picture flipped across the screen's middle, not a second offset:
the CPU raster flips x after culling, the GPU pass flips its lens and swaps each triangle's corners
so the culling keeps the same faces, and its view right is the view's left, so the sun's shadow and
the lamps are read where the gun is seen. Its light is found at the grip mirrored and then flipped
to its side (`mirror_lighting`), and its muzzle, flash and arc are reflected into the world beside
it (`mirror_world_point`). The `gpu-viewmodel` lab's `reference` shot holds a mirrored row to the
CPU reference.

**A gun held elsewhere** than its arms were built for (a player's own height or side) would carry
the cut end of the sleeve into the picture. `HeldModel::anchor` says how firmly each vertex stays
with the body (0 the gun and its hand, about 0.5 an elbow, 1 the shoulder) and
`Placement::moved_m` how much of the placement is that set move, so the hand goes with the gun and
the shoulder stays where it was. The muzzle and all that is read through the placement are where the
gun is. A model with no anchor, or no move, is drawn as before. The `gpu-viewmodel` lab's
`reference` shot holds an anchored row to the CPU reference. Shooter's Edge marks its built
set's arms as it loads them (`view/weapons.cpp`) and names the player's `r_viewmodel_x`/`y`/`z` as
the move (`view/hand.cpp:gun_moved_m`).

**A game's own set** sits on top of these three answers. Shooter's Edge's (`games/shooters_edge/view`,
M48d) is its eight free models, each with its own mount (held length, grip), offset from the eye,
kick, refire and muzzle light. Its hand switches weapons by putting one away and raising the
next in `r_viewmodel_switch` s (0.2: 40% down, the rest up; 0 at once); a shot during the switch takes the old
weapon out of the picture and raises the new one from low in the picture `r_viewmodel_switch_fire` times faster
(4), firing as it comes up. It lights the muzzle on every shot. The player moves it with `r_viewmodel`,
`r_viewmodel_fov` (across at 4:3, as `fov`; 95 by default, 0 the view's own), `r_viewmodel_x`/`r_viewmodel_y`/`r_viewmodel_z` (game units) and `r_viewmodel_sway` (0 by default: still), the breath's `r_viewmodel_idle` (its
share, 0 off), `r_viewmodel_idle_rate` (breaths a minute at rest) and `r_viewmodel_idle_exertion` (how much a
run quickens and deepens it), `r_viewmodel_center` (1, the
default: centred under the crosshair as the classic arena games hold it, its raise capped so the eye
never ends up inside it; 0 to the right; -1 to the left, drawn mirrored), `r_viewmodel_reload` (1: a set's `reload` clip once the
weapon has been still after a shot) and
`r_viewmodel_hands` (0: the weapon without the hands and arms it is built holding, the triangles
`HeldModel::hand` marks, left out by `HeldDraw::hide_hands` on the GPU and `DrawLit::hidden` on
the CPU). Every shot fires the engine's muzzle fire (§ Muzzle fire) from the muzzle the hand puts
in the world each frame, scaled with the gun (`games/shooters_edge/app/muzzle.hpp`). The player's
own shots leave the weapon: every game starts a shot near the eye, so drawn where it is a rocket
would come out of the middle of the picture under the crosshair. In the modern look his own
missiles, bolts and rails are drawn from the muzzle as the hand drew it (the gun's lens, its move
by `r_viewmodel_x`/`y`/`z`, its kick and sway included; Quake III Arena's from its weapon's flash
tag) and join their true path over the first 256 units; in the classic look (`r_quality 0`) they
are drawn where the game has them, moved only by the player's own `r_viewmodel_x`/`y`/`z`
(`games/shooters_edge/client/held/own_shots.hpp`). Where a shot flies and hits stays the server's. A
switch lowers an eye-mounted weapon by its own extent, until its tip is out of the picture
(`eye_drop`). `r_viewmodel_sway` and `r_viewmodel_idle` reach each game's own motion too: Quake's
stride push, Quake II's lag behind a turn and its idle frames, Quake III Arena's swing and drift
(`r_viewmodel_sway` 0 stills both). The
`se-viewmodel` lab pictures every weapon held (centred and to the right), fired in the dark,
switched and moved by the cvars; `se-muzzle` fires each one in the explosions' yard.

**The GPU pass** ("viewmodel") draws after the world and its transparent effects and before the TAA
and post, so the HUD lands over it.

- **Upload.** Every frame of every held model goes up once, as the morph meshes' do: positions
  (floats) and normals (folded into one word) in one buffer, 16 bytes a vertex a frame
  (`kHeldVertexBytes`; the whole set must stay under a small card's 128 MiB), the triangles, the UVs or vertex colours, a flag per triangle for the
  model's own flash and one for the hands holding it, and the skins in one atlas with the glow in alpha. A frame writes only its
  draws.
- **Lens and depth.** The gun is projected through its own lens at the frame's aspect and TAA
  jitter. Its depth is squeezed into [near / `guard_m`, 1] of the reversed-z buffer by the
  viewport, so it is in front of anything farther than the guard (0.25 m by default). The depth
  keeps it, so the effects drawn after it (a muzzle flame, the fog) know it is there. A world
  surface nearer than the guard can still cover it; the near plane and the player's own size keep
  the world back from that. Its motion vectors come from where its last placement put it.
- **Light.** The light is `shade_held`'s arithmetic, in the held unit, with three more sources:
  - **The frame's lamps**, read from the cluster the gun's pixel looks into at the gun's depth.
  - **The frame's sun and sky**, by the draw's `outdoor` share. The sun goes through the sun's
    shadow maps at the gun's place on its screen ray, so an awning's shadow falls on it.
  - **The scale**: the held unit's 1 is `white_lux` on white, or, at 0, the white the eye adapted
    to. `held_candela` and `lamp_of` turn a held light into the same lamp.
- **The resolved twin.** `encode_viewmodel_resolved` writes the same pixels resolved to bytes as
  `viewmodel::resolve` does.
- **Through a liquid's surface.** A player wading holds the gun half under the water. The surface
  is drawn before the gun and lies centimetres under the eye, nearer than the guard, so its depth
  would cover every pixel of the gun under it. A game names the liquid under the eye on the draw
  (`HeldDraw::liquid`, a `HeldLiquid`: the surface's level, how far its waves lift it, the water's
  `c`, `kd` and veil as `water::Optics` has them, the veil in the held unit). Such a draw goes
  through a second pipeline ("viewmodel.wet"):
  - **Depth.** On every pixel whose ray crosses the surface, the gun's depth is lifted in front of
    the surface's own depth there, by the share of the range left over it. The gun keeps its own
    order, and the world nearer than the surface still covers it.
  - **Light.** Under the level, with the eye over it, the gun is seen through the water: daylight
    lost down to its depth (`kd`), the beam's loss along the sight's way up through the water
    (`c`) with the veil in its place, the share of each colour the surface lets through
    (`through`), and the ripples' light playing over what faces up (`shimmer`). A share of the
    surface's own picture (`surface`: its glitter, the sky in it) stays over the gun, the
    pipeline blending there.
  - **Bend.** A point under the level is lifted by `bend` of its depth, as refraction lifts what
    is under water (the kink of a stick stood in a pool), and wavers sideways by `ripple_m`; both
    are nothing at the waterline, so the gun stays whole across it.
  - **The waterline.** A thin bright line (`line`) where the gun breaks the surface.

  Above the level the pixels are the dry draw's. With the eye under the level too, only the depth
  is lifted: the view under water fogs the gun with the rest. A draw that names no liquid goes
  through the first pipeline, untouched; the resolved twin never draws the liquid.

- **Cloaked** (`HeldDraw::cloak`, 0 to 1). The gun of a player nobody can see turns to clear glass,
  its hands with it, and still says which gun it is. Such a draw goes through pipelines of its own
  ("viewmodel.cloak", and "viewmodel.cloak-wet" in a liquid, plain or material). A frame that draws
  one first copies the finished world, and each pixel of the gun then shows:
  - **The world behind**, sought a little outward: more toward the gun's edges, less in its
    middle, by slow ripples that climb it, and each colour a little apart from the next. Outward,
    a round part squeezes the world into itself. Inward it would be a magnifier: a narrow tube
    stretched one patch of a wall over all of itself and looked like painted metal.
  - **A quarter of the gun's own light**, and most of its lamps' highlights and glowing parts
    (`held_spark`). The room a metal mirrors all over counts as its own light, not as a highlight.
    With the room's faint sheen, that share is never past about a third of the brightness of the
    world behind it (`kCloakMost`): a quarter of lit brass is brighter than a dim wall.
  - **Lines of light** where the surface turns fast from one pixel to the next: outlines and
    bevels. They carry the room's light (its cube where there is one, the world on that side of the
    picture), so a dark room has dim lines, with the colours of a soap film. A Fresnel rim over
    every grazing face was tried first: a low-poly gun is mostly such faces and turned to milk.

  The draw is opaque and depth tested, so only the nearest surface shows and nothing needs sorting.
  It asks TAA for 0.35 of each new frame, because the gun stands still while the world behind it
  moves. Between 0 and 1 the change sweeps from the arms to the muzzle (the held
  frame's z over the model's reach); `HeldDraw::cloak_falter` lets patches of the gun show for a moment.
  `viewmodel/cloak.hpp:step_cloak` times both from "the power is on" and the seconds left. A frame
  with no cloaked draw makes no texture and no copy and draws the same bits as before. The resolved
  twin draws the gun solid. The `gpu-held-cloak` lab pictures it solid and cloaked by day, by lamps,
  in the left hand and in water, and films a power from pick-up to its end.

The `gpu-viewmodel` lab holds the pass to its CPU reference under the stage's six lights, first
with the lights as the gun's own list and then as the frame's clustered lamps. The stated
difference is a mean under 1 level of 255 and a 99th centile under 16 (where a pixel's centre falls
across a skin texel's edge), with under 2% of coverage differing. It also draws the whole frame
outdoors in the sun, in an awning's shadow, at night by a lamp, and against a wall; its `wading`
shot holds the gun half under a pool's surface, with no liquid named (cut off at the waterline)
and with the pool named (whole).

**The muzzle** is where a game stages what a shot makes (the flash, its smoke, its light). A held
model names its tip as the centre of a few of its vertices (`muzzle_vertices`, the barrel's front
on the rest frame by `find_muzzle`, or the game's own), so `muzzle_at` follows every morph frame
the barrel does, and `muzzle_dir` is the way the shot leaves. A gun of several barrels lists each
one's tip (`barrels`) and the barrel each frame of its firing animation fires from
(`frame_barrel`, `barrel_of_frame`); `muzzle_at` and `muzzle_to_world` take the barrel, so a pair
that alternates or a cluster that turns fires from the right mouth. The gun is drawn through its own
lens, so its tip is carried into the world by `held_to_world` / `held_dir_to_world`: placed into
the view, then moved across at its depth by tan(view / 2) / tan(gun / 2), so an effect drawn in
the world's pass sits on the same screen ray as the barrel. A model that draws its own flash (a
classic weapon's glowing triangles on its firing frames) marks them in `flame`, and a game whose
engine draws the flash hides them through `DrawLit::hidden`. The effect is drawn after the gun,
so a flame can overlap the barrel.

## Morph meshes

A **morph mesh** (`engine/render/morph.hpp`, `morph.wgsl`) is a model animated by whole frames:
every vertex has a position and a normal in every frame, as vertex-animated model formats store
them. Shooter's Edge draws its players, monsters and items this way (M18i). The pass is generic.
A game hands it `MorphModel`s (frames, triangles, texture coordinates, a skin) once, and each
frame a list of `MorphDraw`s.

- **Upload once.** Every frame of every model goes into one storage buffer, two `vec4` a vertex.
  The triangles and the coordinates go into two more. The skins are shelf-packed into one
  2048-wide atlas, tallest first, a texel apart (`pack_morph_atlas`). A frame writes only its
  draws: 512 bytes each (320 and six wounds of 32), at most `kMaxMorphDraws`.
- **A skin to wear.** A model may be skin-only (a skin, no frames), packed into the atlas with
  the rest. A draw's `skin` names the model whose skin it wears over its own coordinates: one
  shared figure, each player in their own picture.
- **Skins worn later.** A skin read while the scene runs (a player's own, the first time it is
  worn) goes into a slot: a layer of a 2D array texture, 512 square, the picture stretched by the
  nearest texel with its marks (`set_morph_slot`, `slot_texels`). A draw's `slot` wears it over its
  own coordinates; the game reuses the slot worn longest ago, so the atlas holds only what the map
  needs and a game may ship any number of skins.
- **Frames blended on the GPU.** The vertex stage pulls each vertex by index and mixes the draw's
  two frames by its share. It does the same for the frame before, so a swinging limb carries its
  own motion into the motion target and TAA keeps it sharp. A model with frames at 10 a second
  is drawn between them at any rate.
- **Team colours without a skin per team.** A skin texel's alpha is its **mark**:
  - plain, an sRGB colour;
  - **glow**, which lights itself (eyes, lamps, a muzzle);
  - **hole** (`kMarkHole`), which is not drawn: a game's skin picture with alpha, its texels
    under half opaque. The texel the point falls in decides, sharp or smooth, so the cut edge
    is the skin's own texels. It costs one more texel read and lives in the mark's spare values,
    so a skin with no holes draws as it did;
  - **tinted**, in region A or B with a step from 0 to 15.

  A tinted texel takes the instance's ramp for its region at its step. The step keeps the
  painter's shading and the ramp gives the colour. The ramps are a table of 16-colour rows the
  game fills, from its palette's colour rows or from any colour with `ramp_from`.
- **Sharp or smooth, per draw.** Sharp reads the texel the point falls in, which gives the
  classic look. Smooth blends the four nearest texels, each resolved to its colour first, so a
  tinted texel never bleeds the wrong ramp into its neighbour.
- **The game's own light.** `outdoor` is the share of the frame's sun and sky. `ambient` and a
  `shade` from one direction are what a game samples where the model stands: an indoor map's
  light at its feet. Glowing texels add `glow` times the scene's white, whatever the light.
- **What it is made of** (M48m). A skin with a normal or a surface picture (`MorphSkin::normal`,
  `surface`, `emissive`) is lit as that material, as the held weapon is (§ The view model, "What it
  is made of"): fine normals, highlights from the sun, the shade and the lamps, occlusion, a glow
  past white, and the reflection of the room (`set_morph_probe`) or of the light it stands in. It
  has two pipelines of its own, made only when a skin needs them; every other skin is drawn by the
  shader it always was. Boxes that share a picture share one skin-only model (`MorphDraw::skin`), so
  the picture is uploaded once. `MorphDraw::material` false draws by colour alone, a classic look.
  Holes, burns, blood and the warp work on a material; a tint is not read.
- **Its own shadow** (`MorphDraw::self_shadow`, 0 off): the parts of one figure shadow each other
  from the way its `shade` comes (an arm on the chest, the far leg behind the near one, a weapon
  on the body). The game points `shade_dir` at the lamp that really lights the figure. Each frame
  the nearest `kMaxSelfShadows` (64) figures that ask get a tile of `kSelfShadowTile` (128) texels
  in one 1024-square depth atlas: the figure alone, seen along `shade_dir` across its bounding
  sphere (every frame of the model's, worked out at upload), about 1.6 cm a texel on a 2 m
  figure. The tile keeps the faces turned away from the light, so a face toward the light never
  meets its own depth and shows no speckle; a small bias that grows at grazing angles covers the
  rest. A point behind another part loses `self_shadow` of the shade's lit share, read at four
  texels and blended for a soft edge; the ambient (the room's bounce) and the far side's loss are
  untouched. One depth pass draws the tiles (`encode_morph_shadows`, "morph.shadows"), a draw a
  figure of a few hundred triangles; `encode_morph` runs it, and a game that draws the figures in
  its own pass calls it first. The sun and the engine's lamps are not shadowed by it: their
  shadow maps do that for any caster. At 0, nothing is dealt or read, so a classic look is
  unchanged (`gpu-morph`'s `self-shadow` view, off beside on). Cost on lavapipe, 64 runners at
  640x360: the frame's GPU span grows by about 1 ms of 32 (the least of five frames each way);
  the "morph" pass's own row reads more, as the software rasterizer runs the tiles late.
- **See-through** (`MorphDraw::alpha`, 1 solid): a draw under 1 leaves out a share `1 - alpha` of
  its pixels by a 4 × 4 ordered pattern shifted every frame (`see_through_gone` in `morph.wgsl`),
  and TAA-U averages the frames into a see-through body. It needs no sort and no blend: the drawn
  pixels keep their depth and motion, and the pass's single pipeline is unchanged. A game hands a
  mod's or a map's `alpha` straight through (Shooter's Edge's `Placed::alpha`). The price is a
  faint shimmer on a body that moves fast across the screen, where the history is thin.
- **The warp** (`MorphWarp`, `wgsl/warp.wgsl`, shared with the view-model pass): a draw coming
  into being or going out of it, a spawn or a teleport, as one share `shown` (1 whole, 0 gone). A
  fragment is drawn where a field lies under `shown`. The field is two octaves of value noise,
  fixed to the model's own frame so it stays on the body as it turns, plus the point's place along
  a sweep axis, so the far end comes in first and the near end goes out first. Within `kWarpEdge`
  of the cut the surface turns to ash: its light greyed and tinted by `ash`. That is the knobs at
  rest, a figure crumbling to dust; the game throws its flakes where the cut passes, reading the
  same field on the CPU (`warp_field`). Other looks are knobs: `edge` burns the band in a light of
  its own, `pinch` draws the figure into a column stretched up, `shimmer` runs bands up it. A
  warped fragment is marked reactive, so TAA does not trail the cut. The view-model pass reads
  the same warp along an axis of the held frame, so a spawn assembles the gun in the hands.
  Shooter's Edge times it at 0.35 s arriving and 0.3 s leaving
  (`games/shooters_edge/client/view/warps.hpp`), short so a player who just teleported in is seen whole
  at once and one who left is never seen where he no longer is; the local player's own weapon is
  never warped (he fights on at once).
- **Built from pieces** (`render/assemble.hpp`, `MorphWarp::flakes`, `wgsl/flakes.wgsl`): the warp of
  somebody appearing where there is nothing to come through, such as a dry teleporter pad: he is put
  together from dust and glowing flakes, a figure crumbling to dust run backwards.
  `assemble_body(look, age, feet, head, seed)` gives the draw's warp for the time since he arrived
  (0.8 s, feet first), `assemble_held` the held weapon's (0.6 s, grip to muzzle, finer chips), and
  both are the plain draw once the time is out. Nothing is kept between frames.
  The field goes by CHIPS in place of the noise: the nearest of points strewn one a cell
  (`warp_piece`), `chips` of them along the span. A chip lands whole, glowing, cools from its
  middle out to a glowing rim over `kPieceEdge` of the field, passes through ash and is the skin. What
  is not built yet shows from the first frames as sparse glowing specks (`warp_grain`), so the whole
  man can be seen, and shot at, at once: 50 ms in he already stands out over 40 to 80 % of the pixels
  he will cover. THE FLAKES are quads made in the vertex stage from nothing but their
  number: each takes a triangle from a table the upload makes (`flake_picks`, 512 by area), poses that
  point as the mesh does (it meets a body that runs), asks the field when the point is built, and flies
  there down one wind a figure on a curl that dies out. Two in five are embers, the rest ash that
  takes the skin's colour as it lands. `flake_count` draws fewer the farther he stands, never one
  under 1.3 pixels half across. The flakes write depth and motion, are marked reactive, and need no
  sorting. `assemble_glow` is the strength of a lamp a game may set in his middle.
  The `gpu-assemble` lab holds it: gone draws nothing, whole draws the plain figure bit for bit, the
  first 50 ms stand out, nothing is compiled after the load; `--film=<fps>` writes the whole of it in a
  scene file's world. **Its price** is only while it lasts: the chips' eight hashes a fragment and at
  most 1600 quads a figure.
- **The blood** (`MorphBlood`): up to `kMorphWounds` (6) wounds a draw, each a soaked patch round
  where it struck and blood run down from it: a main stream and a thinner one beside it, wandering,
  narrowing and ending in a bead at `run`. A wound sits in the model's REST frame (its frame 0,
  times the draw's scale), which the vertex stage passes beside the posed point, so the stain stays
  on the same cloth however the frames move the limbs; down is the rest frame's -y. The stain's
  colour goes from a wet near-black red to a dried brown-black by `wet`. The CPU twin is
  `wound_cover`. A game moves the patch out, the run down and the wet toward dry over time
  (Shooter's Edge: `client/effects/world_fx.cpp`'s `body_blood`). No wound: the shader skips it.
- **The ground shadow** (`MorphDraw::flat`): a second draw of the same pose squashed onto a level
  floor at `flat_y`, each point moved across by `flat_lean` for each metre it stood above the
  floor, in the shell's one flat colour (black) and see-through by `alpha`. It is the classic games'
  blob shadow: one more draw a model, no shadow map. The game finds the floor and sets the floor a
  hair above it, so the two never fight for depth (Shooter's Edge's `client/figures/model_shadow.hpp`,
  Quake II's `gl_shadows`). The squashed copy covers the silhouette once, since the dither drops
  the same pixels from every overlapping triangle, so it never darkens twice.
- **The level cut** (`MorphDraw::cut`): every fragment that stood above `cut_y` (world, sent
  relative to the eye) is left out, so the player's own figure under a first-person eye draws
  without its head and neck (`camera/own_body.hpp`, `v_body`). A shadow cuts by the heights its
  points had before they were laid flat; each draw cuts only by its own. One compare and a discard.
- The draws go into the HDR and motion targets after the opaque world. Depth is tested and
  written (reversed z) and back faces are culled.

The CPU twins (`pose_morph`, `morph_texel`, `warp_vertex`, `warp_field`, `warp_cut`) are the shader's arithmetic
for `tests/render_morph_test.cpp`. The `gpu-morph` lab draws a runner in four teams, sharp beside
smooth, its frames and in-betweens, at dusk, in a game's own light and warping in as dust and as
a beam, checks that a
warp gone draws nothing and one whole draws the plain runner, and times 64 of them.
**Not yet:** the local lights of the lighting pass, shadows cast by the figures, and the classic
model reader (it lands with its plugin).

## Sprites

A **sprite** (`engine/render/sprites.hpp`, `sprites.wgsl`) is a flat picture stood in the world:
one frame of a set of images, turned by a rule, cut out or blended. Shooter's Edge draws its
classic effects and pickups this way (M18i). The pass is generic. A game hands it its
`SpriteFrame`s once, and each frame a list of `SpriteDraw`s.

- **One atlas.** Every frame is shelf-packed into one atlas 2048 wide, tallest first, a texel
  apart (`pack_sprite_atlas`), on as many pages (the layers of one texture, at most 16) as they fill. A frame has an ORIGIN, the texel that stands at the sprite's
  position (a flame's foot, a ball's middle). An animation is a run of frames, and which one
  shows is the game's choice.
- **Five facing rules** (`SpriteFacing`), all worked out on the CPU (`sprite_basis`):
  - `parallel` lies in the screen's plane;
  - `upright` stands on the world's up, turned to face the eye's point;
  - `parallel_upright` stands on the world's up, turned with the camera's heading;
  - `oriented` is fixed by the draw's own rotation;
  - `parallel_oriented` lies in the screen's plane, rolled by the draw's `roll`.

  The shader only builds the quad from the right, up and extent staged for it.
  A sixth, `stage`, lies before the eye (§ Sprites with sides).
- **Three blends** (`SpriteBlend`), and two more below:
  - `cutout` is alpha-tested at half coverage, writes depth and its own motion for TAA, and is
    drawn first, in one draw.
  - `over` (premultiplied) and `add` are drawn after the cutouts, sorted far to near, in one
    draw through one blend state. An added sprite's alpha out is 0, so the same blend adds it.
    They write no depth, and they set the motion target's reactive channel as particles do.
- **Light.** `glow` times the scene's white (fullbright), plus `outdoor` of the sky and sun on
  the face turned to the eye, plus a game's `ambient`. The haze applies. An added sprite only
  fades with distance, because the air adds nothing to light that is itself added.
- **Sharp or smooth**, per draw. Smooth is bilinear over premultiplied texels, so a cutout's
  edge never darkens.
- **On top and out of the haze**, per draw. An `on_top` sprite (blended only) does not ask the
  depth: it lies whole over what stands before it too, and is drawn after the others. One that is
  not `hazed` is drawn as if there were no air between. Lamp glows use both.
- The pass runs after the sky and the clouds, where the particles are drawn: the blended
  sprites lie over whatever is behind them, the sky included. At most `kMaxSprites` (4096) are
  drawn a frame. The sort allocates nothing.

`tests/render_sprites_test.cpp` holds the five rules and the atlas. The `gpu-sprites` lab draws
every kind on a yard by day, from the eye's height and from above, sharp beside smooth, a
fireball's frames and the yard at dusk, and times 2000 sprites.

### Sprites with sides

A figure made of flat pictures, seen from any way round, and the looks such a figure and a hand held
before the eye need. `render/sprite_set.hpp` is the data and the arithmetic, with no GPU; the
drawing is the same pass.

- **The set** (`SpriteSet`) is plain data: a figure's frames, each with 1, 4, 8 or 16 sides, a side
  naming a picture and whether it is mirrored. A mirrored picture turns over about its origin
  (`SpriteDraw::mirrored`), so the figure stands where it stood. `sprite_gaps` lists each frame and
  side with no picture.
- **The side seen** (`sprite_side`) counts from the front round by the figure's right hand. Angles are
  whole 2^32nds of a turn, and the `lead` (how long before its direction a side begins) is handed
  in, so a game with whole-number angles of its own picks the side with no rounding.
- **Painter's order.** `painted` sprites are cut out as cutouts are, but are drawn far to near with the
  blended ones, equally far ones in the order given, and write no depth: figures that stand in one
  plane hide each other by the order, not by the last bit of a depth.
- **The shadow look** (`shadow`): the picture behind the sprite, darkened, in the sprite's outline, each
  pixel read a little off by a pattern (`SpriteShadow`) whose start the game moves from frame to
  frame. It needs what is behind it drawn first, so the pass is split: `encode_sprites` ends it,
  copies the part of the picture the next shadows read and opens it again. A shadow takes a new copy
  only when it lies over a sprite drawn since the last one, and a frame makes at most 8, since a
  tiled GPU loads and stores its targets for each. The game calls `bind_sprite_targets` with its
  targets' size at a load.
- **Before the eye** (`SpriteFacing::stage`): flat in the view, placed in the pixels of a stage laid
  over the whole picture (320 by 200, say), drawn last, in the order given, under the same light,
  blends and shadow look. A held weapon and its flash are two of them; a 2D game's figures need
  nothing else.
- **Recoloured**: a frame may hold palette numbers (`number_frame`, off a `vfs::HoledPicture`), coloured
  as it is drawn by the palette and the tables `set_sprite_colours` hands in, one picture for every
  team. `colour_picture` does the same once, on the CPU.

The `gpu-sprites` lab's `sides`, `recoloured`, `shadow` and `stage` shots show each, and it times
1000 figures with and without shadows among them. `tests/render_sprite_set_test.cpp` holds the sides,
the gaps and the recolouring.

### Palette pictures

A game with one palette of 256 colours draws a whole frame of numbers and colours it last. The palette
frame (`render/palette_frame.hpp`) does that on the GPU, in place of the lit frame.

- **The pictures** are `vfs::HoledPicture`: numbers, which texels are there, and an origin. No number is
  given up for see-through. They live in the sprites' atlas, so walls, floors and figures share one.
- **Into it** go flat faces (`PaletteSurfaces`: vertices, and the surfaces they name, whose light, picture
  and shift are written again when they change) and the same sprite draws the lit picture takes, the
  shadow look and the stage among them.
- **The light** (`render/palette_light.hpp`): a light table of any number of rows, each the 256 numbers
  drawn in place of the picture's own, and up to four rules. A rule is a table too: the row for each
  level of light and each step of distance, filled by the game or by `sloped_rule`, so nothing is
  rounded on the GPU that the game rounded otherwise. The distance is along the way the eye looks, for
  a sprite its own one distance. One row may be fixed for a surface, a sprite or the whole view. A
  fixed row of the view wins over a sprite's own.
- **Shown** (`encode_palette_show`) in the palette picked that frame; a tint is another palette.

The CPU's `light_row` and `lit_number` are the shader's twins. The `gpu-palette` lab draws a hall with
figures, a shadow and a lantern before the eye, and holds every pixel to a twin drawn by rays; a pixel
within 1/512 of a pixel of an edge is counted apart, since there a GPU's own rounding may pick the
neighbour.

### A low stage

`render/low_stage.hpp` holds a picture of a game's own small size, drawn into as any target is, and
enlarges it into the window with no smoothing. The game hands in a pixel's shape (1.2 for 320 by 200 on
a screen of four to three), and asks for whole multiples or doubled columns. `fit_stage` says where it
lies and `stage_pixel` which pixel is under the mouse, both in whole numbers.

- **Runs of pictures** (`loop/picture_run.hpp`): a list of pictures, each held so many ticks, that loops,
  stops or goes on to another run. The picture at a tick is a pure function, for walls, floors, sprites,
  a held weapon and a 2D game's figures. Places on one clock move in step.
- **The melt** (`ui/melt.hpp`): the old picture runs down off the new one in strips, by a strip's width,
  the strips' waits and their falls. It is put on the 2D layer's list, so a level's end, a menu and a
  film (`with melt`) share it.

The `gpu-low-stage` lab draws a 2D yard in three windows, moves it at 35 and at 60 ticks a second and
melts day into night, each picture byte for byte its CPU twin.

**Made frames** (`render/sprite_shapes.hpp`): the pictures a game draws in place of a pack's flat
effect sprites, made once at load, pure functions of their size. `flare_frame` is a light's glow,
a warm core and a soft halo fading to nothing at the frame's edge, drawn `add`ed. `bubble_frame` is
a ball of air in water: nearly clear, a Fresnel rim, a highlight up and to the left and a darker
ring just inside the rim, drawn `over`. Shooter's Edge draws them for the pack's light globe and
bubble sprites under `r_flares` and `r_bubbles` (classic-enhance's replacement table names them),
one ball a bubble, and of the bubbles the game blows only `r_bubbles_share` (0.3) is drawn in
either look: a map's air vents blow one a second each, ten in a column at once.

## Lamp glows

A **lamp glow** (`engine/render/glows.hpp`) is the soft light an eye makes of a lamp it looks at. It
lights nothing (`render/lights.hpp` does that) and is laid whole over the picture, so no edge ever
cuts it: it is there, or on its way in or out. A game hands in the lamps near the eye, a line test
of its own world, the boxes of its bodies and its numbers (`GlowLaw`), once a frame; `glow_sprites`
gives back sprites.

- **Size** (`glow_share`): a share of the picture's width, `steady * size + shrink_m / depth`. The
  first part keeps a far lamp's glow visible, the second lets a near one swell. A scope enlarges
  the lamp and not its glow, as a glow is the eye's.
- **What hides it**: one line from the eye to the lamp, against the world (`GlowSight::clear`) and
  then each body's box. Past the reach, or outside the cone (the view's corner and a little more),
  a lamp is hidden with no line drawn.
- **The fade** is straight in time and goes on from the strength reached when the sight changes, so
  a lamp behind a moving crowd shimmers without a jump. A set's first frame and a camera cut show
  every lamp as it is. `sudden` takes a game's list as it is: a lamp switched on or off changes at
  once instead of fading.
- **The budget** is lines a frame (32), not glows: the lamps that waited longest go first, then the
  nearest, and one that waits keeps its last answer. A thousand lamps in view cost 32 lines a frame
  and each is asked again within 32 frames.
- **A lamp that shines one way** (`beam_rad`) glares at an eye in its beam and shrinks to nothing at
  the beam's edge.

Considered and not taken: reading the depth buffer at the lamp instead of drawing a line. It costs
the CPU nothing, but it needs a readback (a frame or more late, so a lamp met round a corner glows
late) and it sees the held weapon, smoke cards and glass as walls.

`tests/render_glows_test.cpp` holds the laws; the `gpu-glows` lab draws a night street with its
lamps seen, behind a wall, behind a figure, faded as it walks past, through a scope and from a
searchlight.

## Terrain

A generic **heightfield renderer** in `engine/render`, which a game hands a height
texture and a material function.

- **Geometry clipmap.** Concentric rings of a fixed grid follow the camera, each ring
  twice the spacing of the one inside it. The vertex shader reads the height from the
  height texture, so the mesh itself never changes.
- **Seams without `discard`.** Where a coarse ring meets a fine one, the vertex shader
  morphs the fine ring's outer vertices onto the coarse grid and sinks the coarse
  ring's covered cells under the fine one.
- **Culled on the GPU.** Each ring is split into tiles. A min/max height grid baked at
  load gives each tile a tight box, and the culling compute pass writes one indirect
  draw a ring with only the tiles in view.
- **Normals from the height texture** in the fragment shader, which keeps the vertex
  small and gives per-pixel lighting at every distance.
- **Detail near the camera** (deformed snow) is a separate fine patch whose vertex
  density follows how much the surface is disturbed, so untouched snow does not pay
  for vertices it does not need.
- **The material function** is the game's or the plugin's: the snow, its age, its
  grooves and glitter (§ Where the code goes).
- **Past the map's edge the grid is read mirrored** (height, normals and albedo alike), so
  the ground runs on to the horizon as its own reflection, with no seam at the edge,
  instead of the edge's heights stretched outward. The far ranges replace it with M8.

**As built (M7a)** (`render/terrain.hpp`): eight levels of 4 × 4 tiles of 32 × 32 quads,
level 0 at 1 m a quad, so the clipmap reaches about 8 km from the eye; each level's square
is centred on the eye snapped to twice its spacing, which puts every finer square on its
coarser neighbour's grid. Every tile is an instance of one 16-bit indexed mesh whose
vertices are pulled from the vertex index; a compute pass culls the tiles (boxes from a
min/max pyramid with a texture's mip chain) into one indirect draw. The morph runs by the
vertex's distance from the eye, from 80 % to 95 % of a level's half side, so nothing pops
as the eye moves; a coarse vertex inside the finer square sinks two spacings. The normals
are baked once into an `RGBA16Float` texture by compute. The game hands the albedo as an
sRGB texture over the same grid (Fall Line's: snow, the packed piste, steep rock).

**As built (M8a): the ground's material.** The terrain's colour pass is a material's: a
shader that includes `render/wgsl/terrain_draw.wgsl` (the bindings of groups 1 and 2, the vertex
stage, the overdraw probe and the two halves every material shares: `ground_at`, the pixel's
place, normal, albedo and the sun that reaches it, and `ground_out`, the haze, the motion and the
reactive mask) and defines `fs_main`, with a bind group of its own at group 3
(`TerrainSource::shader`, `material`; `bind_terrain_material`). The prepass, the colour pass and
the probe all run the material's module, so their depths are still the same bits. `terrain.wgsl`
is the default: the albedo lit by the sun and the sky. Fall Line's is the snow's, in
`games/fall_line/kits/mountain/app/snow.wgsl`, over a ground map baked once a map (the packed share, rock by
slope, the piste's direction as its doubled angle): wind swells and grain bent into the normal on
the loose snow, a broken face on rock, the groomer's corduroy (14 cm a rib, worn in patches) and
lanes (5.2 m a swath, each its own shade) across the piste's way, every term faded by the pixel's
own footprint before it aliases; the wrap's blue terminator; the glare, the sun scattered forward,
harder on the piste; and the glitter, at most one crystal a cell of world space flaring as a point
where its facet lines the sun up with the eye, written to the reactive mask so TAA-U keeps it.
On the software adapter at 1280x720 the snow costs the terrain pass about 17 % over the plain
albedo (the `profile` lab's `--snow=0`).

**As built (M8b): the snow marks.** Every skier's skis lay two capsules a frame
(`games/fall_line/kits/skier/app/tracks.hpp`: a stance apart, the outside ski of a turn the deeper, a carve
narrower, a skid wider and shallower, a scuff on the piste and a hand's furrow in loose snow),
kept in two RGBA8 maps in `games/fall_line/kits/mountain/app/trails.hpp`: a coarse one over the whole map
(about 1.5 m a texel) and a fine window round the camera (96 m at 4.7 cm a texel). Each texel holds
the groove's depth and the berm's height, each as the root of its share of the channel's full
scale (so a centimetre's scuff keeps some 25 levels), and the pressed floor. A render pass draws
each capsule as an instanced quad with **max blending**: a groove ridden twice is as deep as the
deeper, and overlapping stamps in one draw cannot race, which a compute pass writing a texture
could not promise without atomics. Narrower than a texel, a stamp is widened and scaled by its
coverage, so the coarse map holds a faint line. The window is not toroidal: when the camera leaves
its middle half it is **redrawn from the stamps' history**, kept on the CPU and filed in 32 m
buckets (a frame's worst CPU cost, 1.7 ms on a window move in `profile`), so a track laid outside
the window comes back as sharp as it was cut. The snow's material reads the fine map inside the
window and the coarse beyond (blended over the window's rim): the slope of berm less depth, taken
across the larger of a texel and the pixel's footprint, bent into the normal (a groove narrower
than a pixel fades rather than shimmers); the sky's light dimmed in a deep trough; the pressed
floor smooth, with no grain, glitter or comb; and no berm inside a groove (the ring round one
stamp's end crosses the next stamp's groove). A pass with nothing to stamp opens an empty compute
pass under its name rather than loading and storing its map. Fall Line's table runs the two,
`trails.fine` then `trails.coarse`, after `terrain.horizon`; the colour pass reads both. On the software adapter at 1280x720
the tracks cost the terrain pass about 6 % and the two stamp passes about 0.5 ms each (the
`profile` lab's `--trails=0`).

The deformation field (the snow standing higher and lower than the ground, moving the vertices)
is not built: the grooves are light, not geometry, and a furrow's silhouette is the case that
would need it.

## Lighting and shadows

**Forward shading with clustered local lights.** The sun or moon, the sky's light (read
from the sky's irradiance table), and the local lights (§ Local lights) a game sets, each pixel
reading only the lamps its cluster lists. Forward shading keeps the lowest bandwidth, works with
MSAA and transparency, and suits tile-based GPUs; the clusters make a town's hundreds of lamps
cost a pixel only the few that reach it. Every surface answers all three through one physically
based model (§ Materials).

### Local lights

**As built (M39a, M39c, M39d)** (`render/lights.hpp`, `render/lamp_shadows.hpp`, `wgsl/lights.wgsl`). A game keeps its own list of
`LocalLight`s and hands it to `prepare_lights` each frame; nothing about a light is stored
between frames.

- **Units.** A light's `candela` is its luminous intensity; a point `d` m off gets candela / d²
  lux, the units the sun's 128 000 lx is in, and the shader pre-exposes it as it does the sun. A
  torch is 10 to 40 cd, a bulb about 70, a street lamp 1000 to 3000, a muzzle flash 10⁴ to 10⁵
  for a few milliseconds. Every light ends at its `range_m` by the window (1 − (d/r)⁴)², and the
  emitter's `radius_m` softens the inverse square near it, candela / (d² + radius²). A spot is whole inside `inner_deg` of its
  axis and dark past `outer_deg`, smoothstepped between.
- **Flicker** is `flicker_level(light, t)`, a pure function of the light and the frame's time
  computed on the CPU (so the shader reads one colour a light, and a replay or a lab flickers
  the same): a flame (two octaves of smooth noise and a slow breath, its own seed), a buzz (a
  failing tube's short dark gaps), a strobe, a pulse (up in `attack_s`, down by e every
  `decay_s`: a muzzle flash, a spark, an explosion; dropped once under a thousandth), and steps,
  a pattern of letters 'a' (dark) to 'z' played at `rate_hz`, 'm' its full level.
- **The clusters.** The view is cut into 16 × 9 tiles and 24 depth slices (0 to 2 m, then
  logarithmic to 2 km, the last on to infinity). `bin_lights` (CPU) keeps the lit lights whose
  sphere reaches the frustum, the nearest 256, walks each one's slices and the tiles its
  sphere's box covers and tests the sphere against each cluster's box in view space. One storage
  buffer holds the head, the lights, each cluster's (first, count) and the lists; it is group 0's
  binding 10 (`frame_group`'s `lights`, visible to fragment and compute stages but not the
  vertex stage, whose storage-buffer count is 8 on the smallest devices), and a frame with no
  lights binds the sky's empty list. A pixel finds its cluster from its position and its
  reversed-z depth (distance = near / z), so no extra target is read. The binning is checked
  both ways: `tests/render_lights_test.cpp` against points inside every light's sphere, and the
  `gpu-lights` lab off the depth read back, every pixel a lamp reaches finding that lamp.
- **Readers.** `local_lights(surface, p, n, v, frag)` sums every listed lamp through the
  surface's model; the instances, the plain terrain and the snow call it. `light_inscatter(p,
  dir, frag, g, sigma)` is the air's (a Henyey-Greenstein phase, dimmed by `sigma` a metre
  toward the lamp), read by the fog's inject (M38e).
- **The eye under lamps.** The exposure is read off the sky's light; a lit street at night
  needs the lamps' light in it too, or the eye is at the dark sky's gain and every lamp burns
  out. `FrameView::lamp_lux` is that light (lx on a white face); `lamp_lux_at` gives it at a
  point, and a game picks where its eye adapts (the `gpu-lights` lab takes the geometric mean
  of a few points of what it looks at). Metering it off the picture is the eye adaptation row's.

**Shadows (M39c)** (`render/lamp_shadows.hpp`). One depth atlas (2048² by default) of 8 × 8
square tiles, each a perspective view from a lamp: a spot's one round its axis (as wide as its
outer cone, at most 80°), a point light's six, a cube's faces in a run (+x, −x, +y, −y, +z, −z),
each 6 % wider than 90° so the filter's taps near a face's edge still read that face. Depth is
reversed (near / the distance along the view, cleared to 0 where nothing casts), so the
instances' caster pipeline and the sun's comparison (lit where the receiver is at least as near)
serve unchanged.

- **The deal.** A light casts only if the game gives it a `shadow` key, nonzero and the same from
  frame to frame. `deal_lamp_tiles` (CPU, deterministic) ranks the keyed lights the bins kept by
  the light they put on the eye, candela × level / (d² + 1 m²), so near, bright and in view wins
  and a lamp outside the view is not in the running at all; a lamp already holding tiles counts
  1.5 times, so two lamps of a like score do not trade tiles every frame. Each takes its run
  while the 64 tiles last (a held lamp keeps its own run in place); the rest light unshadowed.
  A light's GPU row's shadow slot is its first tile, and the tiles' matrices and atlas corners
  sit in the light buffer after the lights.
- **The cache.** A tile is redrawn only when it is due: new, its lamp moved or turned, or a
  mover (a sphere the game names each frame: a figure, a door, a thrown crate) touches its view
  within the lamp's range. The atlas is loaded, not cleared; a due tile is cleared by one
  triangle writing depth 0 over its viewport and its casters drawn after. A still lamp that sees
  nothing move costs nothing a frame; the `gpu-lights` lab holds a still frame to redrawing no
  tile and a shoved crate to redrawing only the tiles that see it. A muzzle flash is a lamp like
  any other with its shot's key: its six tiles are drawn the frame it fires and kept for the
  few frames it lasts.
- **The casters** are the instance families made with lamp slots (`create_family_casters`'s
  `lamp_tiles`, one a tile from the family's own `lamp_slot`, after its sun maps); tile k culls
  into its slot by its view's planes and the lamp's range and draws at a LOD picked by its
  texels a metre a quarter of the range out. A family made without them casts no lamp's shadow,
  which is how a lamp's own bulb or flame stays out of its tiles. A slot costs a family its
  capacity's lists, so a game with a big forest deals fewer tiles (`LampShadowSettings::tiles`:
  Fall Line's 16, every family then 16 slots). The terrain casts none (the ground under a lamp
  only receives).
- **The receivers.** `local_lights` multiplies each lamp's light by `lamp_shadow`: a point
  light's face is the one the way to the pixel leaves by, the point is moved off its surface by a
  texel and a half of the tile at its distance and drawn 0.4 % nearer the lamp, and four rotated
  taps (each a hardware 2 × 2 comparison, turned per pixel by interleaved gradient noise and per
  frame, so the TAA averages them) are held inside the tile. The atlas is group 0's binding 13
  and its comparison sampler 14 (`frame_group`'s `lamp_atlas`; without one, the sky's empty 1 × 1
  atlas, never read while every slot is −1).

**Fall Line's lamps after dark (M39d)** (`games/fall_line/kits/mountain/app/night_lamps.hpp`,
`games/fall_line/app/lamps.hpp`). The mountain's lamps are laid off the map and the street plan,
never drawn from a stream: floodlight masts every 50 m down the piste on its left, 3 m off the
edge, 12 m tall (16 m beside a piste over 40 m wide), each with two floods aimed downhill of
square across (a wide near flood at the piste's far half and a brighter, narrower throw into the
gap before the next mast), so a 40 m piste is lit to a mean over 20 lx and nowhere under 4 lx, a
recreational night piste's class (`tests/mountain_night_lamps_test.cpp` holds it); a street lamp
every 30 m along the village's streets (40 m along the road out), 5.5 m tall over the sidewalk,
shining down on the carriageway; and a soft warm point a metre before each lit building's front
for its windows' spill. Every racer wears a headlamp on the brow of his posed head (the rig's
`head` joint): a 5000 cd spot 13° off its axis that casts shadows and a dim 60° flood that does
not, tipped down so the spot lands some seven metres ahead. All of them come up as the sun sinks
to the horizon and are full on once it is 2° under, when the windows light, and the posts' glass
glows with them. The masts' and the street lamps' posts are two instance families casting into
the sun's cascades; the floods, the street lamps and the headlamps' spots are keyed, so the 16
lamps that light the eye most cast into the atlas. The eye adapts to 0.4 of the geometric mean
of the lamps' light on the snow at 5, 10, 18 and 30 m along the view (`eye_lamp_lux`), so the lit
snow reads bright and the moonlit mountain past the lamps is still there, if dim. `r_lights` and
`r_lights_shadows` switch them; the `world` lab at `--hour=22` and the `village-look` lab's
evening, night and small-hours looks (`--lights=0` for a before) picture them.

**As built (M39e): lamps everywhere.** The lamps light everything a frame draws, not only the
terrain and the instances. A cloud of grains or drops reads them through `lamps_through`
(`wgsl/lights.wgsl`): each lamp's irradiance past its shadow tiles, part of it round a
Henyey-Greenstein lobe held to a mean of 1 and the rest every way alike, as the sun's light is
taken through the same cloud. The particles (spray, mist, snow thrown) take it at the sun's own
lobe (asymmetry 0.6, six tenths round the lobe), so a headlamp's beam shows in the spray. A
falling flake takes it at 0.5. A raindrop takes it at 0.85, most of it round the lobe, so the rain
flashes as it passes before a lamp and stays dark beside one. The water (`wgsl/water_light.wgsl`,
the still bodies and the moving water alike) takes three things from each lamp:

- its glitter, Beckmann over the slopes the pixel cannot resolve, with Smith's masking, which a
  lamp low over the water near the eye needs and the far sun does not;
- its light down into the water's own colour;
- its light on the foam.

A street lamp by a lake lays a broken road of light across it at night. The morph models
(`morph.wgsl`) read the lamps on a matte face; their skin (the burn, the paint's gleam) is
`wgsl/figure_skin.wgsl`, which reads no frame, so a game's own figure shader can wear it too. The skier's skinned figure is an instance family,
so it read them already. A GLOWING BODY hands the frame a few lamps of its own:
`liquid_lamps` (`render/liquid.hpp`) lays a grid of point lights over a lava or glowing slime's
plan, at most 16 of them. Each lamp is as bright as its cell of surface, its luminance (the open
melt's black body glow and a fifth of the young crust's) times its area over two. Each is lifted
and softened by its cell's radius and reaches no further than 150 m. The pit's walls are lit by
its lava at night (`gpu-lava`'s `night-walls`). A fire's flames have handed the list their
lamps since M39f.

Pictured:

- `gpu-water`'s `lamp-night`: the lake from the jetty in a light rain under a 1000 cd street
  lamp, its rings and the spray off the post lit, shown with the lamp off and on;
- `gpu-lava`'s `night-walls` and `night-walls-off`;
- `precip --hour=22`: the rain, the snow and the splashes under the piste's floodlights.

**Not yet**: the lamps' shadows in the air (`light_inscatter`, the fog's light shafts), a brush
map's world casting into the atlas, the brush map's own surfaces (they keep their baked light and
their own torches), the lift stations' lamps (the stations are not drawn yet) and fires in the
free ride (nothing there burns yet).

**As built (M39h): the lamps on the grass and the sprites.** A blade reads its cluster as the sun
does: lit on the face turned to the lamp and through it from behind, the share through rising
toward its tip (`grass.wgsl`), each lamp's shadow taken, and what reaches the floor of a deep stand
darkened as its sky is. A sprite is a thin card turned to the eye: `lamps_on_card` lights it as the
sun lights it, half through and full on, whatever its outdoor share (a lamp lights a card indoors
too). An added sprite (a flame, a fireball) is light of its own and takes none. Pictured:
`gpu-grass`'s `lamp-night` (the meadow beside the path under a 1000 cd street lamp) and
`gpu-sprites`'s `lamp-night` (the yard's bushes and sign under a 400 cd lamp), each with `-off`
beside it.

### Shadows of moving models

**As built (M54, in progress)** (`bsp/app/casters.hpp`, `bsp_draw.cpp`, `bsp.wgsl`,
`wgsl/capsules.wgsl`). The brush world's v2 look lit in real time keeps each shadowed light's cube
of the map (drawn when the light takes a slot, not every frame). The models that move (players,
monsters, and the first-person player, who is never drawn in his own eyes but casts) are handed
over each frame (`set_shadow_casters`: their posed triangles in world metres and a box each) and
shadow the lights in two tiers:

- **The casters' cubes.** `caster_lights` ranks the shadowed lights by the most light each puts on
  one caster (its strength over the squared distance to the box, inside its reach), a caster
  counting less the further it is from the eye (half at 4 m), and the first 8 get a cube of the
  casters alone, 384 texels a face. The 48 faces are one depth atlas (a light a row, a face a
  column) drawn in ONE pass with a viewport a face, as the lamps' tiles above: as 48 passes they
  cost 6 ms of GPU a frame on the M3 Max whatever they drew. A pixel reads the world's cube with
  one 2 × 2 compare and the casters' cube with percentage-closer soft shadows: a blocker search
  of 8 taps in the casters' cube alone (most pixels find none and stop there), the penumbra
  `size × (d − d_blocker) / d_blocker`, then 12 compares. The taps are Vogel discs from constant
  tables, turned by one spin a pixel and frame that the TAA resolves; they are directions round the
  point's, so they cross a cube's seams with no special case (a tap is clamped half a texel inside
  its face's tile). A light's source radius (`GpuLight::more.y`) sets how soft: a plain light's
  4 cm is sharp, a flame's a quarter of its height (a wall torch 0.14 m, a large flame 0.26 m).
- **Only the work a caster can touch.** Each face of a casters' cube draws only the casters whose
  box reaches its quarter of the ways within the light's reach (`box_in_face`; a face no caster
  reaches is left clear), and each light carries its casters as at most 4 cones of ways from it
  (`caster_cones`: each box's bounding sphere, the narrowest pairs merged past four, widened by
  the search's reach) and the nearest any comes to it. A pixel whose way from the light lies in no
  cone, or that is nearer the light than any caster, skips the blocker search: it would find
  nothing, so no pixel changes. On the software adapter the casters' cubes cost half as much and
  the map's pass 12 % less on dm3's demo.
- **Only a light whose source shows throws a figure's shadow.** A classic map lights a room with
  many overlapping fill lights: entities hanging alone in the air, where the mapper wanted light
  bounced round the room. A shadow from one is a shadow cast by nothing the player can see, so a
  light throws a figure's shadow only when it is `seen` (`seen_lights`, draw_data.hpp): a flame,
  a torch or a globe the game draws at it, or a lamp within 1 m of a face whose texture glows (3 %
  of its texels or more; never a sky face), its fitting. Pools' and teleporters' glows throw none;
  the dynamic lights (a rocket, an explosion) do. Only seen lights get a casters' cube, and the
  capsules shadow only them. The walls' own cubes stay every shadowed light's: they keep a light in
  its room, as the map's lightmaps do. `r_fill_shadows 1` (`Options::fill_shadows`) brings back
  every light's figure shadow.
- **The capsules.** The 4 casters nearest the eye become vertical capsules fitted to their boxes
  (`shadow_capsules`), and every seen light without a casters' cube is shadowed by the ones within
  6 m of the pixel (found once a pixel), the penumbra from the light's size seen from the point.
- **The sun.** A row more of the atlas: its first tile is the casters seen along the sun, an
  orthographic view 16 m wide round the eye (4 cm texels), drawn in the same pass. A pixel inside
  it multiplies the sun's map of the world by its 2 × 2 compare (`sun_casters_lit`).
- **The room's own light is never shadowed.** The light bounced round the room (the rebake's
  bounce, the lightmaps' share, the `r_minlight` floor) has no one direction, so a figure leaves it
  whole: a darkening there reads as a shadow with no light behind it. Under `r_fill_shadows 1` it is
  dimmed by 0.8 of the share of the casters' lights he hides at the pixel (`kIndirectShadow`), the
  look before.

Lab `se-models`: the views `shadow-lamp`, `shadow-torch`, `shadow-flame` and `shadow-sun` (at
noon, on a map with open sky), each from his eyes and from high to one side, `-side-pair` (the
side view with him and with him gone) and `-shade` (in red, how much darker each pixel is with
him there, eight times over), with the metrics `-darker` (the lower half's mean) and `-deepest`
(the 99th percentile). The cost is `se-timedemo`'s
(`docs/perf.md` § Shooter's Edge's world frame): main + 7 % at 2560 × 1440 on demo1.

### Materials

**As built (M39b)** (`render/surface.hpp`, `wgsl/surface.wgsl`; what the frame's sun and sky give it
is `wgsl/surface_sky.wgsl`, the one part that reads the frame block). One physically based model for
every material: a Lambert body weighed by (1 − F) and by how little metal it is, and a GGX lobe
with the height-correlated Smith visibility and Schlick's Fresnel. A dielectric reflects 0.08 ×
`spec` head on (0.5 is 4 %), a metal its albedo. The sky in a surface is its radiance along the
reflected ray, blurred toward the sky's irradiance as it roughens, times the split sum's
analytic environment term (no table to bake). A `Surface` is albedo, roughness, metal, spec, an
emissive luminance (cd/m², tinted by the albedo) and how porous the rain finds it; the presets
name stone, metal, wood, slime, a wet floor and a lamp's glowing face. An instance family takes
its materials as surfaces (two rows each); the rgb form makes every material matte (`spec` 0:
no lobe at all, not even at a grazing angle), so every picture made before the model is
unchanged. The `gpu-lights` lab's sphere sheet shows roughness across a dielectric, a metal and
the presets under the noon sun and under one lamp at night.

### Flames

**As built (M39f, drawn anew in M132)** (`render/flame.hpp`, `render/flame.wgsl`). Fire is drawn as
burning gas, not a sprite or a model: one card a flame over the gas's own hull, and per pixel four to
nine looks through the gas (by how wide it is on the screen), stopped at the scene's depth so a
bracket or a wall in front of it hides it (the `gpu-flames` lab holds a flame behind a wall to
changing no byte). A flame is mostly a SKIN, the wrinkled sheet where fuel meets air, round a glow
of soot. The gas is a field saying how far inside that sheet a point is, and between two looks the
light of the sheet and the soot is the integral over the field's change, in closed form
(`flame_bell`). So a thin sheet stays sharp however far apart the looks are: there is no jitter, no
grain for the resolve to average, and half the looks a march would need. Every wrinkle is read from
the frame's `cloud_noise` in the gas's own frame, the moment it left the fuel: the sway carried up,
the eddies, then the fingers that draw the sheet into tongues, and soot drawn out in streaks between
them. Air no eddy can bring the sheet to returns before any lookup. A broad fire's eddies are no
wider than twice a torch's, so it parts into several tongues, and past 28 cm it carries lanes of soot
that hide a little of what is behind. Its temperature is
hottest on the axis low down and cools toward the rim and the tip; every temperature's colour
and brightness come from Planck's law against the CIE 1931 observer (`render/blackbody.hpp`, a
64-row table any glowing thing can read through `render/wgsl/blackbody.wgsl`), so a cooling gas dims by orders of magnitude, softened to the eye's 0.45 power. A candle
or a gas flame has a blue base. The gas adds its light, and where it is bright itself it hides what is
behind it (`kFlameCover`), so a wall lit nearly to white does not bleach its core pink. Shown at its physical luminance (a
torch's core is about 9000 cd/m²) it would clip to one white against any lit room, so the pass
shows it as the eye adapts to a bright source: on a log scale of its light past the picture's
white, each primary saturating on its own, so the core reads yellow-white and the rim orange. A
torch or smaller has a white-hot heart low in it that is drawn wider the fewer pixels it has, its rim
held dim enough to stay orange, so it reads as fire from across a room.

A flame and its light flicker as one: `flame_light` makes the `LocalLight` (at the gas's centre,
the colour of its mean temperature, its candela its luminance over its area seen side on: a
torch 78 cd, a candle 0.7, a camp fire 1060; its `radius_m` the flame's height, so it lights the
wall beside it from the whole fire rather than a point and falls off softly; flickering as a flame
with the flame's seed), and
`prepare_flames` swells and brightens the gas with that light's level. A game puts the light in
its lights list. `Flame::wind` bends the flame downwind against its rise, and its light leans
with it. The presets are a torch, a candle, a brazier, a camp fire and a bonfire.

**The motion (M41q)** (`flame_puff_hz`, `flame_puff_phase`, `flame_puff_level`; the shader's
`flame_age`, `flame_puff`). A still of the gas looked right while the gas in motion did not: its
noise was a frozen volume slid up through a fixed teardrop at one speed, and the whole flame was
scaled up and down at its light's flutter (13 times a second, then 5 at M41p's 0.4 pace), which
reads as a picture pumping, not a fire. A real flame moves in three ways the pass now draws:

1. **The gas accelerates.** Buoyant gas speeds up as the square root of its height (McCaffrey's
   flame zone), so a parcel's time from the fuel grows as sqrt(height): the shader reads every
   eddy at the moment its gas left the fuel (`flame_age`, `born`), so a parcel keeps its eddies as
   it climbs, crawling round at the base and stretched into licks near the tip. `kFlameTransit`
   (1.3) puff cycles carry the gas from the fuel to the tip.
2. **It puffs.** A buoyant diffusion flame sheds a ring vortex at a frequency set by its width
   alone, f = 1.5 / sqrt(D) (Cetegen and Ahmed's pool-fire law; Hamins' Strouhal-Froude form):
   a wall torch of 20 cm about 3.4 times a second, a brazier 2.4, a bonfire 1.3. Each puff swells
   the body low down, rides up with the gas and pinches the top off between two puffs as a pocket
   that rises past the tip and burns out, so the tip's height swings with it. The rate drifts a
   tenth either way on two slow beats (`flame_puff_phase`), so no two puffs are alike.
3. **It snakes.** The sway at the fuel (smooth noise in time) is carried up the flame's spine at
   the gas's speed, wider the higher (the spine of Lamorlette and Foster's production flames).

The light follows the puffs (`flame_puff_level`: mean 1, about 13 % either way, read where the gas
is half way up): as the gas swells it gives more light, as the top pinches off less. The gas's own
size swings only 7 % with it; the puffs do the rest. In brush maps both the gas's level and the
wall's light come from it (`fire_flicker`), so the wall wavers with the flame it sees.

**In brush maps (M39g)** (`kits/bsp/app/bsp_flames.hpp`). A classic map's wall torches and
large flames are light entities; `bsp_fires` stands a torch or a brazier flame where each one's
model burns, scaled to the model's flame (a wall torch's from 4 below its origin to 26 above, wrapping the torch's head, a
large flame's from 2 to 43), and drives its gas and the light it casts with the same puffs
(`fire_flicker`), so the fire and the wall it lights waver together. The light is lifted to the middle of the gas and softened over
the flame's height (`fire_light_lift`, `fire_light_size`), as `flame_light` does. A brush map is
lit in its lightmaps' units rather than the sun's, so the gas's core is set by `Flame::relative`:
`kFireGlow` (30) times a white face under the map's own light. The `gpu-bsp` lab draws them in
its real-time panel.

**Bonfires (M41l)** (`FireLook::bonfires`, classic-enhance's `r_bonfires`). A large flame on the
floor (a brazier; `Fire::large`, the entities named large) burns as a bonfire: `bonfire_flame`'s
broad body (2 m, 80 units) with four lesser tongues round its bed, its light from higher up,
softer and 1.6 times as bright (`Options::bonfires`). `bonfire_sparks` throws sparks out of its
bed at 40 a second (`render/emitters.hpp`'s `sparks`: thrown up at 1.5 to 4 m/s, 2900 to 3400 K,
lofted by the plume and slowed by the air) into the particle pool, which lights them and cools
them as it does every glowing particle. The air at a fire (`fire_air`) bends its flames and is
what its sparks are born moving with: the map's wind times the share of open sky over the fire
(`PointLight::sky`, `place_fires` looking up the map's tree once a map) and a slow draught of its own, so a fire in a
closed hall wavers and one under the sky streams its sparks downwind. A large flame
without a bonfire's room over and round it (a lantern's cage, a low roof: `place_fires`,
`kBonfireRoom` 2.2 m up and `kBonfireReach` 0.6 m round) is a `Fire::lantern`: it burns 1.4 times
as tall (58 units) and 1.5 times as wide as the pack's flame, filling its cage, its light 1.25
times as bright (`fire_light_gain`), with no sparks. Wall torches and small flames stay as they
were.

**The fires' pace (M41p, M41q)** (`FireLook::pace`, `Options::fire_pace`, Shooter's Edge's
`r_fire_speed`). A map's fires puff at `kFirePace` (1) times a real flame's rate for their width,
the gas and the wall's light in step; lower is slower. (M41p slowed the old frozen-noise gas to
0.4 of its presets' pace with `r_fire_pace`; M41q's motion made that a real fire's own pace and the
setting was renamed, so a saved 0.4 does not carry over.) The draught a fire wavers in under a roof
is 0.15 m/s, a breath.

**Shadows use three techniques, one for each scale:**

1. **The mountain's own shadow: a horizon map.** For each texel of a grid over the
   whole map, a compute pass stores the highest elevation angle the ground reaches
   looking towards the sun's bearing. A point is lit when the sun stands above its
   horizon. The sun's elevation can change with no rebake, and only a change of bearing
   needs a new map. Two maps, one baked behind the sun's bearing and one ahead of it,
   are blended so that a shadow's edge glides with the sun. This covers kilometres of
   ridge shadow for one texture read a pixel, with no shadow acne on grazing slopes.
2. **Everything that stands still: cached cascaded shadow maps.** Two cascades round
   the camera. The far one is redrawn rarely, the near one only when the camera has
   drifted or the sun has turned past a threshold. A cascade that is not redrawn keeps
   its matrix, so its shadows stay exactly where they were. This is what makes the
   shadow pass, which in a naive renderer redraws the scene every frame, cost almost
   nothing in a typical frame.
3. **The figures: a shadow atlas.** Each figure and its vehicle gets a small map of its
   own in one depth atlas that follows it, at millimetres per texel, redrawn every frame.

Filtering is hardware comparison sampling with a small rotated Poisson kernel. A
contact-hardening (PCSS-style) blocker search is a quality-ladder option for the
figures' atlas only.

**As built (M7d2)** (`render/shadows.hpp`, `wgsl/sun_shadow.wgsl`): the cascades and the
atlas are three layers of one `Depth32Float` array (2048 a side in Fall Line): the near cascade
(48 m round the eye), the far one (400 m), and the figures' atlas of 4 × 4 tiles (1.4 m round
each figure, 128 texels across: about a centimetre a texel). Each map is an orthographic view
along the sun, 2 km deep, with depth 1 toward the sun, cleared to 0 so nothing casts; casters
draw with `greater`, and a receiver is lit where its depth is at least the map's. A cascade is
redrawn (`update_cascade`, pure CPU) only when it was never drawn, the eye has drifted a quarter
of its radius across the sun, or the sun has turned 0.25° (near) or 1° (far); its centre is
snapped to its texels across the sun, so a redraw does not swim. Seed 38's whole run from the
chase camera redraws the near cascade on 187 of 14,382 frames and the far one on 22 (the
`world` lab's `cascade-redraws`). The casters are each family's own slots
(`create_family_casters`): the forest's two (one a cascade) culled against the map's box with
no depth pyramid, the figures' and the crowd's one a tile (sixteen), each culled against its own
tile's box, so a figure is drawn only into the tiles it can shade, each tile under its own
viewport and scissor. The tiles go to the racers first, then to the amateurs nearest the eye
(`games/fall_line/app/scene.hpp`'s `shadow_centres`). A receiver (the terrain and every instance) offsets its point 1.5 texels
along its normal, adds a 5 cm bias and takes four rotated Poisson taps, each a hardware 2 × 2
comparison (interleaved gradient noise, turned every frame for the TAA to average); the near
cascade where the point falls inside it, else the far one, and the darkest of the figures'
tiles. Under the horizon nothing is drawn or read. On the software adapter a cascade's redraw
costs 2 to 30 ms (near) and 50 to 85 ms (far), which is why they are cached; the atlas costs
under 3 ms. The `wood` view (`games/fall_line/app/views.cpp`) stands across the sun from the
sunlit edge of a wood, where the trees' shadows lie on the snow.

**As built (M7b)** (`render/horizon.hpp`): the horizon map. A turn is split into 180 bearings
(2° each); the maps for the two bearings either side of the sun's sit in two `RGBA16Float`
textures, each bearing in the slot of its index's parity, so a step of the sun into the next
interval rebakes one map and leaves the other's bits alone. A map's texel is every second
sample of the field (Fall Line: 751 × 751 at 4 m over its 3 km map); the bake marches 96
samples toward the bearing, growing geometrically from one texel to 8 km, reads the field's
bilinear heights mirrored past the edge (as the terrain draws them), takes the planet's
curvature off each sample and keeps the highest tangent of elevation. The terrain's
fragment shader (`ground_shadow`, in `wgsl/terrain_common.wgsl`, which the instanced draws read too) turns each map into a soft step where the sun's tangent
crosses it (a penumbra of 0.008, the sun's disc and the grid's interpolation) and blends the
two by where the sun lies between their bearings. A bake is a whole map in one dispatch, in
its own `terrain.horizon` compute pass, only on a frame that needs one: two at load, then one
each time the sun crosses a 2° step (on seed 38, 69 bakes from 7 to 17 h, about one every
nine minutes of the day; the `shadows` lab counts them). On the software adapter a bake takes about 0.4 s; real-GPU
timings, and slicing a bake over frames if one shows as a hitch, wait for the `profile` lab
(M7d3). Past the map's edge the ground is drawn mirrored and so are its maps: the shadows
there fall at the mirrored bearing, which only the distant ground shows until the far
ranges replace it (M8).

### Baked light (`engine/bake`)

A static world's light is worked out once on the CPU and drawn from a lightmap atlas
(M40). The baker reads triangles, each with a material and the planar **chart** its luxels
live on, the lights and the sky's brightness, and writes two things a luxel: the
**irradiance** (direct light with soft shadows, then gather passes of bounced light coloured
by what it bounced off, the glow of emissive faces and the sky through sky faces) and the
light's **mean direction**, weighted by luminance, whose length says how much of the light
comes from one way. A renderer shades a face's detailed normal with it
(`directional_scale`: a half-Lambert lobe renormalised so the flat normal gets exactly the
baked irradiance), so relief and normal maps catch the room's real lamps at almost no cost.
Luxels inside walls (their rays mostly meet the backs of faces) and luxels off a face are
filled from their chart's neighbours, so bilinear reads never fetch black. The bake is the
same bits on any number of workers. The `bake` lab compares an old-style bake, the rebake
and its directional reading on a test hall.

### The living light (`engine/relight`, `render/relight.hpp`)

**As built (M129).** A lightmap remembers how bright a spot is, so nothing that changes can change
it: a lamp that flickers, a figure that steps into its light, a bump that should catch it. The
living light remembers instead **which lamps each spot can see**, and the light itself is worked
out at the pixel, every frame, from the lamps as they are now.

- **Tiles on a lattice.** Every plane of the world with faces in it has a square grid anchored to
  the world's origin, 8 cm a cell, cut into tiles of 8 × 8 cells. Faces side by side share grid
  points, so no seam shows, and the parts of a flat wall whose corners a map kept in whole steps are
  one plane. A tile names up to eight lamps. A lamp it sees whole costs two bytes;
  one whose shadow's edge crosses it keeps the share of the lamp seen at 9 × 9 points; a hidden one
  is not named. A map's still shadows so cost memory only along their edges, and a pixel pays only
  for lamps that light it.
- **Edges are areas.** A point sends its rays over the lamp's disc and from its own surroundings on
  the wall (`relight/shaft.hpp`), so an edge finer than the grid runs straight between points, sharp
  by the caster and soft far from it. The rays meet only the faces inside the shaft from the tile to
  the lamp, sixteen at a time.
- **Light goes through holes.** A face may wear a picture that is partly not there: a fence, a grate,
  leaves (`bake::Scene::holes`). Every ray, a lamp's, the sky's or the bounce's, asks the picture
  where it meets the face (`bake::passes`), so a tree throws a tree's shadow and not a board's. The
  GPU's walk asks the same picture (`trace_passes`), kept after the triangles in their own buffer. A
  scene with none is worked out bit for bit as before in the same time; with a tenth of its faces cut
  out, a map of 45,000 triangles and 2,300 lamps took 89 s instead of 83.
- **One lamp is one light.** A mapper piles lights into one lamp to make it brighter, up to four. A
  figure throws the shadows of the few lamps that light it most, and a tile names eight, so the
  maps' point lights of one style within 30 cm are joined before the field is built
  (`kits/bsp/living_lamps.hpp`, `kOneLampM`): as bright two metres off, the brightest hue kept.
- **A wide lamp glows on its own wall.** A flame hung 20 cm off a wall is not a point: its light
  turns to the wall as if it stood a quarter of its near limit further out (`lamp_turn`,
  `relight_facing`), so the wall behind a torch is its brightest part and the highlight is as broad
  as the glow.
- **A sheet is one wall.** Faces of one plane share a grid only where they touch
  (`lattice.cpp`, `part_sheets`): a stair's riser over a wall of the cellar below lies on a sheet of
  its own, so no tile names the lamps or takes the mood of two rooms.
- **Points inside a wall** (a floor that runs on under a block) are asked nothing and take the light
  of the nearest one in the open; a corner that sees next to nothing takes its neighbour's links. So
  no dark line runs along a seam.
- **Nothing is black for want of an answer.** A pixel that asks its sheet where no face lay (a face
  drawn on a sheet that isn't its own) is lit as the middle of the sheet's nearest tile
  (`relight::lent_table`, marked `kLent`). Only a face with no sheet at all takes no light.
- **The rest** is what no named lamp gives: bounced light, open sky, the glow of lava, held at 5 × 5
  points a tile with the way it mostly comes from, so a bump shows in the shade too.
- **What glows can flicker.** The faces that light the room by themselves (lava, a lit panel) are cut
  into pieces of about 4 m (`Field::glows`: material, middle, light), and each corner keeps links to
  those it sees. `set_relight_glows` gives each piece a level a frame, up or down; the difference
  goes through the live bounce, so it names no lamp, takes no guest's place and costs the bounce.
- **The sky is one broad lamp** (`bake/dome.hpp`, `render/sky_lamp.hpp`). A scene's `SkyDome` cuts
  the round of the sky into 20 pieces, each its own colour, and each corner keeps which pieces it
  sees. `update_sky_lamp` gives the pieces the light of the sky this frame draws, off the same
  `FrameView`: the air by the sun's or the moon's height, their straight light as a patch some 20
  degrees wide, the clouds before each piece, what thin cloud throws on round the disc, a grey
  day's lid, a painted sky as painted. `set_relight_sky` sends the difference from the sky the field
  was built under round by the live bounce, so the walls' shader does nothing for it and a sky at
  rest runs no pass. Light falls in at every opening, fades inward with no edge, and comes back off
  the ground. A figure is lit by the pieces it sees itself (`BodySpec::sky`), from every side.
  - *How bright.* As bright as it shows, times `SkyLampSpec::strength`: 1 is the plain truth of the
    picture, `kMapSky` suits a game's maps, whose skies are drawn far dimmer than their lamps light.
    `curve` lets a dim sky give a little more than its share and `most` keeps noon off white.
  - *The hour.* The eye's exposure is in the dome already. What shows the world's light
    (`RelightSettings::bright`) is divided by `SkyLight::white`, or walls and figures go dark twice.
  - *Limits.* The sun's patch has no sharp shadow, and figures throw none under it; a world with a
    sun of its own as a lamp sets `beam` off and reads `SkyLight::beam`. A field built with no dome
    keeps its even sky.
- **The bounce is live.** Each tile corner keeps links to the tiles it sees, worked out once. A
  lamp's change or a passing rocket is sent round over them on the GPU, once in two frames: the
  tiles send in one, the corners gather in the next (`relight_bounce.wgsl`). Past 150 frames a
  second the halves keep to the clock (`kBounceEvery`), not to the frames: a room at 210 frames a
  second is sent round 53 times a second, not 105. Only the difference from the still light
  travels, so a room at rest costs nothing.
- **Guests** are lamps that move: up to 15 a frame, four a tile, those that light it most (one it
  holds keeps its place against another up to a third stronger). Each tile in reach traces its own
  view of them through the world's tree (`relight_guests.wgsl`, `render/trace.hpp`), so a blast
  throws the pillar's shadow and its colour comes back off the far wall. A view is kept until its
  guest has gone a fiftieth of its distance (`render/relight_guests.hpp`, `RelightSettings::stale`):
  a blast that stands still is traced once however it flares and fades, a rocket by the tiles near
  it every frame and by those far off every few. 26 rays round the tile's rim and through its middle
  come first, and only a tile they disagree about sends the rest, up to eight a point. Where the soft
  edge is wide (half the points around are partly lit) the shares are evened out with their
  neighbours', or the rays' steps show as blotches (`evened`). Only points that lie on a face send
  rays: one past a face's rim stands inside the wall there and sees the wall's far side, which lit
  a pillar's foot from behind (`TilePoints::moved`). A tile the frame
  cannot see (`prepare_relight`'s `seen`) is there for the bounce alone and asks with a fifth of the
  rays, after the ones in sight. A spot (a flashlight) is a guest like any other: only the tiles in
  its beam, and 0.1 rad past it so they are ready when it turns, hold it. The shares they keep are
  without the cone, so a beam that turns where it stands sends no ray; the mean each tile sends
  round has the cone (`relight_cone`) and is taken again once the beam has turned `stale` rad.
- **Figures** (`relight/body.hpp`, `render/morph_living.hpp`). A figure is lit by the lamps its feet,
  its middle and its head see and by the room's light from six ways. With a `BodyMemory` it is
  asked for every frame: on the move it looks at a quarter of the room each time and at the still
  lamps every fourth, at rest only at the guests. Each figure and lamp that
  matter to each other get a 256² depth tile, softened by the distance from what blocks, and the
  tile takes away that lamp's light alone: on the floor, on the wall, on the figure itself. A
  figure's own flat face is held against its slope across the disc, off the triangle's plane, so it
  never shades itself; and the search for what stands between starts at the pixel's own place, and
  counts in full only from three finds, so the noise that turns it leaves no single dark pixels. A
  lamp keeps which of them stand which way from it (`render/relight_ways.hpp`: the sphere folded onto
  16 × 16 cells, a bit a figure, worked out on the CPU each frame), so a lit pixel reads one word
  and asks the figures that way alone: in most of a room none. The three lamps that light a figure
  most throw its shadow, held from frame to frame (`render/relight_holds.hpp`): a lamp must be worth
  a third more to take another's place, and the two shadows cross-fade.
  **What moves has places of its own** (M213). Where three or more lamps may shade a figure, two more
  places are the guests' (`kRelightMoving`), and the two strongest guests are named for him before a
  still lamp is: in a row with a room's torches a rocket seldom had its turn before it was past.
  Their shadows come and go four times as fast (40 ms against 150), as a rocket is beside a player
  for a tenth of a second. A lamp may also stand inside a figure's round, which is mostly air (a
  gun's flash before the chest): its shadow is drawn through a wide cone, and fades away only as it
  comes into the body. And what a flash gives the chest beside it does not put out a blast across the
  room: a lamp counts there as from two and a half half-heights. A figure
  with a material (`MorphSkin::has_material`) gleams from each of those lamps by its roughness and metal.
- **The still view** (`RelightSettings::still_view`, `Relight::still_group`). The same field and
  lamps bound with a second info block in which no guest shines and the live bounce is off: a view
  that must not tell of a rocket, a blast or a powerup (a mirror in a competition) is drawn with it.
- **A fire's shadows stir with its flame** (`set_relight_sway`). A lamp that stands within a metre
  of one of the map's fires burns in it (`lamp_fires`), and its flame wanders off its place by a tenth
  of its height (a wall torch 8 cm, a bonfire 20 cm; at 3 cm nobody saw it) in two slow swings an axis at `r_fire_speed`'s
  pace (`fire_sway`, `kits/bsp/app/bsp_flames.hpp`): only the eye the figures' shadows are drawn
  from moves, so no wall is asked again. It goes by the frame's own clock, the same in a demo
  watched twice, and stands still with `r_flicker 0`. Glass and panels never stir.
- **What a fire burns on throws its shadow** (`kits/bsp/app/fire_holders.hpp`): the torch's stick, the
  bracket, the brazier's bowl, each a figure that names its own flame's lamp alone, so its shadow stirs
  with that flame on the wall and floor under it. A holder is the map's own small faces round the
  flame (a strip of the wall or floor is told by the larger face that goes on in its plane), found once
  a map, and the model the game stands there (`hold_fire`). A stick takes one cone; a bowl, wider than a
  cone may be, up to seven side by side. The nearest twenty cones within 30 m are drawn a frame, after
  the figures; farther off the still shadow of the map's light is left. The shadow comes from the
  middle of the gas (`fire_stand`), not from the map's light entity at the torch's head, and a flame is
  7 cm wide to it (`kFireWide`), or a stick's shadow has no edge. A flame painted on a face (family 46)
  is a lamp that shines all round, unlike a panel, so what is under it is lit and casts. It is the level's: it falls with
  `r_shadows_live 0` too, and on no figure.
- **A fire bends in the wind of what goes by** (`client/world/passing_flames.hpp`, M174). Each frame the
  drawn boxes within 3.5 m of one of the map's fires (players, the viewer's own body, monsters, rockets,
  grenades, gibs) go to the engine's passing air (`wind/passing.hpp`, `docs/water.md`) as a person, a creature
  of their size or a ball, at the place the game says they are (a pose's swinging arms move the box, not
  the place), and every fire asks for the air at the middle of its gas (`bend_fires`,
  `kits/bsp/app/bsp_flames.hpp`). A blast blows it away from its heart (12 m/s a metre off, by the square of
  the way, for half a second). A thing behind a wall moves nothing: the map is asked for a clear line. The
  fire's shadows lean with it (`fire_lean`), a frame behind. With nobody by, the fires are drawn exactly as
  without it. Off with `r_wind 0`, `r_flames 0`, below the modern look, and under `r_mirrors 2` (every
  competition ruleset): a flame that bent would tell of somebody round its corner.
- **Doors** (`RelightDoor`). The field is built without what moves. The game hands over the box each
  door, lift or train fills this frame, a lamp keeps those in its reach, and a lit pixel cuts its way
  to that lamp by them, a little softly at the edge. A lamp near no door asks nothing; one with doors
  about has a square of ways as for the figures, each cell naming the doors that way, eight at the
  most, the nearest first (`render/relight_door_ways.hpp`), so a pixel is tested against those alone.
  A door that stands before no tile the lamp lights is left out, and a square is worked out again only
  when a door before its lamp moves. 255 doors a frame.
- **What goes round by the walls** stops at a shut door too, where the scene names the box each door
  fills shut (`bake::Scene::doors`, `relight/doors.hpp`). The field is still worked out with every door
  open, and remembers what came through each: a link that crosses a door's box is sent by a stand-in
  of the tile it meets (`Field::through`, with the light it sent as built), and a lamp that reaches a
  tile by a door is noted (`Field::door_lamps`). A frame lays the doors it is given over those boxes
  (`render/relight_doors.hpp`): a doorway is as open as the share of its box none of them fills, and
  the live bounce takes the rest away, over the few frames any change of light takes. A way through
  two doors needs both open. The game hands over every door, in sight or not, or the light comes back
  into a room while nobody looks. `kits/bsp` keeps the box each `func_door` was last seen to
  fill (shut, before it is first seen) and hands that over while the game leaves the door out of its
  frame (`place_doors`); a door a map removes out of the player's sight therefore counts as shut until
  the map is loaded again. Not yet: figures, pools and fog behind a shut door are lit as if it
  stood open, and the sun and a rocket's bounce pass it.
- **The mood** (`Spec::mood`). 0, the default, is the lamps' own light. 1 holds the field to a
  lightmap the map came with: as bright as it was over a metre or two, with the edges, the colour
  and the bounce the field's own. The narrow flat faces of a curve share what each was given
  (`relight/bend.hpp`), so a pipe reads as round; flat walls and square corners keep theirs.
- **Held to the paint** (`relight/unsaid.hpp`). With a mood of 0 and a lightmap to read, the lamps are
  held between two bounds, corner by corner. What they leave darker than the map painted it, the
  lightmap brings up to its paint: the wall a lamp is set into, and rooms lit by textures that
  shine, a sun, a lowest light or lamps whose reach their entities tell in a way of their own.
  What they light far past the paint is turned down (`held_gain`: free to 1.6 times the paint and
  a little, then by the power 0.15), so a corner painted near black stays dark. The bounce is
  worked out again from the lamps as held. What sees a sky drawn by the hour is left to that sky.
- **A lamp's size and hue** (`relight/fixture.hpp`). A map says a lamp as a point before the panel or
  the tube that shines. Taken as a bulb there it throws hard shadows and mirrors as a round spot on
  floor and ceiling, so it is as big as its way to the nearest face, up to its near limit. Lamps in
  one place are one flame and share the hue of the most tinted. An aimed lamp (a spot) is a beam:
  it glows and mirrors by its own radius, and its near limit only says how its light falls.
- **How much the walls give back** (`Spec::fill`, 6). Half of a wall's tint goes with it, so a red
  room is not dyed by its own light. At a mood of 1 it is half as much, with all the tint.
- **How much a lamp mirrors** (`relight_eye`). A highlight keeps its hue and never passes a fifth of
  white on a wall or a floor, so no lamp lies there as a white spot. Metal and figures near white.
- **Lamps that learn** (`Spec::learn`, `relight/learn.hpp`). Many maps name their lamps but not how
  bright each really was: that was their compiler's to say. Their lightmap holds the answer summed.
  Taken apart over every tile a lamp reaches, by least squares with nothing below zero, it gives
  back each lamp's colour, near limit and reach, and the sky's light. A lamp the lightmap shows
  nothing of goes out. From then on the lamps decide as they do elsewhere, and the mood fills in
  only what no named lamp explains. 0.03 suits such maps, with a mood of 1; 0, the default, takes
  the lamps at their word. It costs about half as long again to work a map out.
- **Lamps that are one** (`find_kin`). A lampshade or an oil lamp of many small faces is named as a
  lamp a face, two dozen in one spot. The lightmap cannot tell them apart, so the fit gave one of
  them everything, or one the blue and its neighbour the yellow: air a metre from one was 38 times as
  bright as any paint near it. Lamps of one kind and hue within a lampshade's width are learnt as one.
- **The eye opens in the dark** (`RelightSettings::dark`, `relight_eye`). Lamps alone leave a corner
  they all miss black, and a player must see what stands in it. The whole of a pixel's light is
  shown up to 1 + `dark` times stronger the less of it there is, and light near white as it is:
  half of `dark` where the light is 0.06 of white. A lit wall, a shadow's edge and the tint stay.
  0, the default, shows the light as worked out; 1 to 2 suits maps with few lamps and dark paint.
- **Kept in a file** (`relight/store.hpp`). `write_field` gives a field's bytes and `read_field` takes
  them back, refusing damage, another version and another scene; the caller's key names the map and
  the `Spec`. A field read back draws the picture the one written drew.

- **Liquids** (`relight/pool.hpp`, `render/pool_light.hpp`). A pool's surface is no face of the field,
  so each body has a grid of its own over its box at its level, at most 256 points half a metre or
  more apart. `build_pool` names each point's six strongest lamps with how much of each comes
  through, by shadow rays, and what the walls and the sky send down on it; a point in rock shows
  its nearest open neighbour. A frame's `light_pool` is then a few products a point, so a pool
  flickers and goes dark with its lamps, and a guest asks one ray at every other point. A point
  knows what it gets of each piece of the sky too, straight and off the walls that see it, so given
  the sky as it is drawn now it follows the hour and the clouds as the walls do.
  `show_pool` opens the dark as the walls are opened and packs it for the body's own uniform
  (`set_water_light`, `set_liquid_light`), so no pass binds anything more. In the shaders `room_at`
  gives it where the one grey `room` stood: scum, foam, the liquid's own colour, its haze and
  the walls it mirrors. With no grid the picture is the grey one to the bit. A body whose shader
  is given the day (`open_sky`) builds its grid without it (`PoolSpec::day`), and a moment's light
  that is already among the frame's lamps (`render/lights.hpp`) is no guest: each counts once.
  The classic maps lay it on water alone (`kits/bsp/app/bsp_pools_living.hpp`): lava and slime
  glow, and a room's light washed their colours out.

The solver gives the same bits on any number of workers. Its long stages run on threads of their own
in many small parts (`relight/crew.hpp`): while a map loads, the shared pool is busy with its
textures, and a stage that found it taken would stay on one core. `relight/read.cpp` reads the field
as the shader does, for the tests. A world's shader takes group 3 (`kRelightGroup`), carries a
`RelightPlace` from its vertices (`relight_sheet` gives a face's) and calls `relight_surface`; the
`gpu-relight` lab's `gpu_relight_world.wgsl` is the smallest such shader.

**In the classic games** (`r_living`, the modern look; `r_quality 0` never draws it). It is on in
Quake, QuakeWorld, Quake II, Quake III Arena and Return to Castle Wolfenstein while `r_living` is
-1, as every level of `r_quality` over 0 sets it; what the player sets after wins (`living_wanted`). The quality levels climb under it by the lamps that
shade a figure (`Options::living_shades`, a quarter of `r_shadows_lights`): no figure casts under 4
(`r_shadows_live` 0, where only what a fire burns on does), then one, two from 6, three from 8, four at 10.

| Part | Where |
| --- | --- |
| The map as a light world, its lamps by family, the field and its key | `kits/bsp/map_scene.hpp`, `living_lamps.hpp`, `living.hpp` |
| The walls: `vs_living` and `fs_living` (the set `walls` for what stays, the plain one for brush models and painted faces), the lamps' levels, doors and lifts lit as figures | `kits/bsp/app/bsp_living.hpp` |
| The field worked out beside the load, kept in the player's cache folder under `living/` | `games/shooters_edge/client/world/world_living.hpp` |
| Figures, the held weapon, the moment's lights as guests | `games/shooters_edge/client/figures/figures_living.hpp` |
| The same for models drawn through materials (Quake III Arena) | `games/shooters_edge/client/figures/things_living.hpp`, `kits/bsp/app/material_living.hpp` |

- **Which lamps.** Quake's light entities stand at the source a player sees. Quake II's lamp panels and
  Quake III Arena's lighting materials are lamps too: faces of one texture close together make one lamp
  as wide as they are, a long strip a row of them, since a tile names few lamps and one split in
  thirty would crowd out the rest. Their faces then glow no more for the solver.
- **How strong, and which colour** (`living_lamps.cpp`). As the map's own compile had it. A Quake II
  face gives its own light value times 0.4 times its area in its picture's mean colour, and a face
  of a lit sky that gives none is a dark wall. A colour the map names was multiplied as it is shown,
  so its hue is decoded before it is light. A bulb with no colour beside a lamp's panel takes the
  panel's. A Quake III Arena sky with no light picture has its sun's colour.
- **Carried off** (a teleporter, a new life): a figure or a held weapon more than 3 m from where it
  was a frame ago takes the new place's lamps at once; one that walks fades from lamp to lamp.
- **Lava lights its room as it moves** (`level_lava_glows`): each piece of a pool the field knows
  (`relight::Field::glows`) at the brightness of the lake there as drawn, a frame behind, within 45 m of
  the eye. The average is 1, so a pool gives what it gave; it takes no guest's place.
- **The view asks for less.** With one view in the frame, the moving lights ask fewer rays of the
  walls out of it (`prepare_relight`'s `seen`); a teleporter's view is a second one, so all are asked.
- **A game's own lights** (a Quake III Arena gun's flash, its rockets, a quad's glow) are told as a
  share of what the wall holds; as guests they are light of their own, that share of an ordinarily lit
  wall (`guest_of`).
- **A game's light becomes light** (`guest_of`). Its colour was told in the display's values and
  multiplied there, so as light it is deeper than told; a pure one is eased at the same luminance (no
  flame is without blue, and an even yellow turned a violet wall olive); Quake II's are also raised
  to look as bright as their brightest channel, as its renderer showed them.
- **Curved walls** have a sheet a triangle, which a shared vertex cannot say, so they are drawn after
  the flat ones from vertices of their own. So is a flat wall whose corners were rounded off its
  plane: its triangles lie on two sheets, and drawn by one of them the other part would be black.
- **What it replaces.** While it lights the map the lightmaps, the rebake, the figures' own shadow
  pass and the lamps' shadow maps are not run. Liquids and what shines by itself keep their light.
  So is the ambient occlusion over the picture: the light knows the map's corners itself, and what is
  left for it is the ground at a figure's feet, which has a cheaper way (the next point).
- **The shade on the ground under a figure** (`kits/bsp/app/ground_shades.hpp`, `ground_shades.wgsl`;
  Shooter's Edge's `r_ao`). The lamps' shadows say nothing of the light from all sides a body keeps
  off the floor it stands on, and without it he hangs over it away from the lamps. Each of the 16 nearest
  figures in sight is drawn once more into the shade atlas, seen straight from below, in a tile of
  128 texels the lamps' pairs leave free: one more `RelightPair`, so the models' and the things'
  shades draw it unchanged. A box round his feet then rebuilds each pixel's point from the depth and
  adds up what his lowest surface over the ground by it covers of the sky (the form factor of a patch
  h over the point and d beside it, `h^2 / (pi (h^2 + d^2)^2)`; a sole on the floor counts as a cover
  0.32 m high, the leg it is the end of), 24 patches a pixel, 16 where the picture is smoothed over
  frames. So it has the body's shape, lies on stairs, and goes by itself as he jumps. Only the light
  from all round is held back: each point works out what the lamps and the moving lights the figure
  is lit by give the floor there, less the figures' own shadows from them, and the shade is weighed by
  the room's share of the whole (`round_share`). So a torch, a rocket or a gun's flash washes it out from the
  side, and behind him, where he stands in that light's way, his cast shadow and the shade meet. It shares the
  marks' pass, before a game's own figures (Quake III Arena's), after the models; those take a little of it
  on their legs, less with the height. It goes with the figures' other shadows (`r_shadows_live 0`). The pass over the whole picture it replaces took 0.52 ms at 2560 x 1440
  on an Apple M3 Max, and 0.33 more in the passes it split.
- **Until it is ready** the painted light shows, with its figures' shadows and all; a map seen before
  is read from the cache. The same light stays where the lamps' cannot be made: a map with no lamp
  or sky it knows, no thread or memory for the work, a browser without threads. That is one status
  line, never an error; with no cache folder the light is worked out again at every load.
- **What suits a family** (`living_look`, off the games' rows in `classic/map_look.cpp`). A version 29 map's lights say how bright they are: the
  lamps alone decide (`r_living_mood` 0) at `r_living_bright` 1.2. In 38 and 46 maps they learn it from
  the painted light (`Spec::learn` 0.03), with a mood of 1, at 3 in 38 maps and at 2.6 in 46
  maps. More light alone burns out the lit walls before it reaches the corners, so there the eye
  opens too (`r_living_dark` 2 and 0.7). All five settings are -1, "what suits",
  until the player types a number.
- **Shadows that show** (`bsp/living_lean.hpp`, `r_living_shadows`). A mood of 1 fills a room with soft
  light no lamp explains, and a figure's shadow takes away one lamp's light alone, so it was faint: 15
  per cent darker in q3dm6 where Quake's torches give 33 to 65. In 38 and 46 maps the lamps
  take over all the soft light they can stand in for at each corner, at most as much again as they gave and
  never more of a colour than the soft light has. The spot keeps its brightness and hue (eight places,
  within 0.2 of 255), the shadow in q3dm6 is 25 per cent, and a frame costs the same: the field is changed
  once, as it is loaded. A hall lit by many lamps alike still shows little. Version 47 maps keep 0.
- **A learnt lamp is held to what the lightmap shows** (`relight/learn.hpp`). A lamp that no wall with
  a lightmap sees once its reach is learnt gives what the map said (`forget_unseen`): any strength
  would have fitted, and one ten thousand times too strong did. A face the lightmap does not cover (a lamp's own
  post) gets at most eight times the brightest painted light the lamp reaches (`dim_near`).
- **Under a sky of ours a classic map has no lamp for its sky** (`living_lamps` with a dome): the
  lamps hung under its sky faces, a 46 map's sun and its sky's panels go, and `stage_bsp_living`
  hands the field the drawn sky every frame (`sky_on_map`). How much light it gives is
  `LivingLook::sky`, about 120 over `bright` in the later families and 60 in a version 29 map, and
  level ground gets at most a fifth of that: dm3's yard dims with its rooms. A sky of
  one strong colour (q3dm1's red, q2dm1's fire) gives 35 per cent of its light as grey, as an eye
  under it takes a part of its colour for white, and its strongest channel gives no more than a grey
  sky's of its luminance would. Where a map keeps its mood the lightmap may brighten what the sky
  lights, never dim it. A door's light is worked out again when the sky's has moved by 4 per cent. The
  light under our sky and the one under the map's own are both kept once made, so `r_skies` turned
  off and on again changes nothing.

### The chest flashlight (`r_flashlight`, M154)

A lamp on the right of the player's chest, in every classic game's modern look
(`games/shooters_edge/client/view/flashlight.hpp`, handed to the frame by `with_flashlight` in
`world_draw_light.cpp`): 0 none (the default), 1 on by itself in the dark, 2 always on. It is one
more of the moment's lights, an AIMED one (`DynamicLight::aimed`: a direction and a cone), so
walls, figures, fog, smoke and the painted-light looks take it by the paths a flash has, with its
shadows. It costs what one moving light costs.

- **Beside the eye, never in it.** A light at the eye hides every shadow it throws. This one hangs
  a hand lower and to the right, turns with the body and not with the look up or down, and its
  middle meets the line of sight 6 m ahead.
- **One lamp for every game.** It is stepped from the eye drawn and the clock alone, so a map
  played here, a server joined, a recording and a followed player have it with nothing to wire.
- **It turns softly** on a damped spring (`r_flashlight_inertia`), at most 24 degrees behind, and
  **sways** with the steps, a landing and the breath (`r_flashlight_movement`). The sway is laid on
  after the spring: a soft lamp sways as far as a stiff one, and with no movement it only turns.
- **The dark is how bright the picture is without the lamp**: what the walls before him SHOW, light
  times their own colour (`living_seen`), never the light alone. A walk of dark brown stone under
  torches takes as much light as a pale room and looks black beside it. One ray every 0.04 s goes
  over nine ways of the view and the middle one of the nine counts, so a torch in the picture does
  not make it light. Under 0.06 of a white wall it comes on, over 0.1 it goes out (e1m2's walk shows
  0.03 to 0.07, e1m1 and base1 0.09 to 0.28), each after a moment: a doorway makes no flicker.
- **Its strength is its own** (`r_flashlight_brightness`), not `r_fx_lights`'. The gun beside it
  takes a share set by eye.
- **One slider from far to wide** (`r_flashlight_width`): the same light in a narrow beam is
  brighter and reaches further, in a wide one it lights what is near.
- **Its colour is a temperature** (`r_flashlight_kelvin`, 5000), two thirds of its tint shown: the
  eye takes a room lit by one lamp for nearly white.
- **Off where players compete**: classic mode and every competitive ruleset hold it at 0.

Look at it with `labs se-stage --stand=1 --walk=... --film=... --cvars="r_flashlight 1"`.

### Ray tracing (`render/trace.hpp`, M104)

The modern look can answer light by rays (`r_raytrace`, M104). The world's still triangles are
built once at the load into the light bake's bounding volume hierarchy (binned surface-area
splits, one fixed order) and uploaded as it is; the moving bodies (players, monsters, limbs,
items) are up to `kTraceBodies` capsules a frame. A pass that traces binds the scene's group as
its group 1 and includes `render/wgsl/trace.wgsl`: `trace_any` (does anything lie between two
points: a shadow ray, which stops at its first hit) and `trace_nearest` (the nearest hit, its
distance and normal, the nearer child searched first).

**Tracing in compute, on every GPU.** Dawn's API has no ray tracing (the WebGPU group has no
standard for it yet; the only Dawn work is an experiment on Vulkan alone), so the walk is a
short-stack loop in plain WGSL. It runs on every adapter the engine has, the software one in the
container included, so every traced picture is checked there. A hardware ray query is the
answer to a measured need, as a Dawn extension behind a feature tier (M104f): `trace_any` and
`trace_nearest` are the seam, and the passes that call them do not change.

**What is traced, and in what order** (the order the industry ships them: shadows and ambient
occlusion first, where a ray query with few materials is cheapest, then reflections where the
screen misses, then bounce through probes):

| `r_raytrace` | Traced | In place of |
| --- | --- | --- |
| 0 | nothing (the default; quality 0 always) | |
| 1 | soft shadows from every shadowed light (M104b); ambient occlusion (M104c) | the lamps' shadow cubes; the depth-only AO search |
| 2 | and reflections where the screen-space reflection misses (M104d) | the room probe's guess |
| 3 | and the bounce of moving lights, through probes (M104e) | none: the maps' baked bounce stays as it is |

The baked lightmaps already hold the still light's bounce, so tracing never adds light the
classic look does not have: it decides where the light that is there reaches.

**A frame that traces nothing holds no walk.** The brush world's shader has the walks behind its
`rays` feature and its modern pipelines are made twice, with it and without (`kLooksRays`,
`kLooksModern`): a walk's stack slows every pixel of a shader that holds one, taken or not
(`docs/perf.md` § Shooter's Edge's world frame). Turning `r_raytrace` on is a load step, as a look is.

**The world's pass traces inline.** The brush world's fragment (`kits/bsp/app/bsp.wgsl`'s
`traced_shadow`) walks the tree itself for each light that casts, its faces one-sided as the shadow
cubes see them, and meets the figures as capsules kept in its own uniform block: on Mesa's
lavapipe a second storage buffer walked beside the tree in one shader reads a null descriptor and
crashes, so the container could not check the picture otherwise.

**Traced AO** (`ao_trace.wgsl`) is the "ao" pass's search swapped for `kAoRays` short
cosine-weighted rays a half-size texel over the hemisphere round the normal rebuilt from the
depth; it writes the same target, so the smoothing and `sky_seen` read it unchanged, and a crease
is shaded whether or not its blocker is on the screen.

**Checked** by `tests/render_trace_test.cpp` (the GPU's walk against the CPU tracer ray for ray,
the capsules, the empty world); priced on the reference machine through the `se-timedemo` lab.

## Sky, atmosphere and clouds

- **A physically based sky from lookup tables** (the scheme of Hillaire, 2020), all
  built by compute passes: the transmittance and multiple-scattering tables once at
  load, the sky-view table when the sun moves more than a threshold, and the
  **aerial-perspective volume** (a low-resolution froxel grid of in-scattered light and
  transmittance) every frame for the camera.
- **Haze is one function.** Every world material applies the aerial-perspective volume
  through a shared WGSL function. No material has its own fog.
- **Clouds are key frames of light, relit every frame.** Each layer is marched into a dome (a
  square map of every direction it is seen in) only every few seconds; every frame blends the
  two nearest domes, moves them with the wind and the eye, and lights what they hold by its own
  sun, moon and sky (§ The clouds' domes).
- **The night sky** (moon, stars, the galaxy band) is drawn into the sky's pass.

**As built (M7a)** (`render/sky.hpp`, `render/wgsl/atmosphere.wgsl`): an Earth-like air
(Rayleigh, Mie, an ozone layer) over a planet of 6360 km, the eye's altitude from the map's
own (`FrameView::altitude_m`). Tables in `RGBA16Float`: transmittance 256 × 64 and multiple
scattering 32 × 32 once; the sky view 192 × 108 (rows crowded at the horizon, columns round
the sun) and the **sky's light** (the irradiance an up-facing surface gets from the sky, and
the sun's transmittance at the eye, in a small storage buffer) when the sun turns past
half a degree or the eye moves 50 m; the aerial volume 32³ over the screen, its slices
spaced as the square of their index out to 8 km, every frame. Every luminance is per unit
of the sun's illuminance (`FrameView::sun_illuminance` scales them all). The sky pass is a
full-screen triangle at the far plane tested `equal`, with the sun's disc. `frame.wgsl`
holds the one copy of the haze, the sun's light at a point and the sky's irradiance.

**The air's three channels (M135).** Light is not three colours. The Rayleigh and ozone numbers in
`wgsl/atmosphere.wgsl` are fitted so that three channels come out as a march of 34 wavelengths
does, with the sun from 40 degrees up to 9 under: the error fell from 2.6 % to 0.01 %, and what
it looked like is a dusk that is blue and not lilac. The exposure at a low sun is keyed to the
bright side of the sky (`kBrightSide`), so the ground is dark under a burning sky and the
colours keep. The sun's disc near the horizon is flattened by up to a sixth, redder at its foot, dims
as it sinks, and is cut by the Earth's edge where no land is drawn.

**Airliners and their trails (M135)** (`render/aircraft.hpp`, `FrameView::traffic`; none unless a game
asks). Flights cross ten kilometres up on lines dealt off a seed and the time, so every client
and every replay sees the same. Behind each a trail: two threads a wing apart that merge, spread,
drift and tear as they age, lit as the cloud up there is, so they burn over a land already dark.
At night it is its lights: a red beacon, white strobes, green and red at the wings. They are drawn
at the end of the sky's pass, under every cloud, one mesh of 276 vertices a flight.

**Sky types (M8f7)** (`render/sky_style.hpp`, `FrameView::style`): a world that is not the Earth
changes its AIR (scales on the Rayleigh scattering per channel, the dust's scattering,
absorption per channel, asymmetry and scale height, and the ozone), which `medium_at` reads, so
the tables are rebuilt in it and everything lit by the sky follows (the sky, the sun's colour,
the sky's light, the haze, the cloud's light). Over the sky the pass draws what an air cannot:
the sun's disc's size and tint, a second sun with a halo, a planet lit as a ball (its phase
fixed by its offset from the sun, banded, a ring whose near half crosses it, dimming half the
sky behind it), a nebula on the star sphere and the stars by day (both against the snow's
white, not physical), and a glow from under the horizon. `floating` takes the horizon away for a
world that hangs in the void: with no air, the stars, the galaxy, the nebula, the discs and the
planet go on below it in every direction. Ten named types of air (`sky_types`) a game
picks by a word, knobs over them (`SkyKnobs`). The Earth's style is every scale 1 and every
extra 0, so its picture is the same to the bit.

**Painted skies (M135)** (`render/sky_paint.hpp`, `SkyStyle::paint`, the catalogue
`render/sky_paints.cpp`): a map whose mood is its sky, which no air on any hour gives. A painted
sky is said in the DISPLAY's colours and looks the same at noon and at midnight: its shader
(`sky_paint.wgsl`) is drawn in the place of the sky's and undoes the frame's exposure and tone
curve, and the frame's clouds, stars, flights and shafts stay out of it. Back to front it is

- a backdrop (zenith, horizon, below) and up to five LOBES: a light with its rays, a gathering of
  smoke, or a gap in every sheet;
- stars, balls (a moon, a living world, a molten one) and rocks lit from one side, which may all
  turn about an axis;
- up to three SHEETS of cloud on a shell over the eye: colours from thin through body to lit, the
  share they cover, how torn, curled, billowed, stretched and pitted they are, and their drift. A
  sheet that adds its light is a FOG: two of them sliding over each other have no edge at all. A
  sheet hangs at a HEIGHT (`PaintSheet::height`: 60 m close overhead, 120 m behind it, 150 to 250
  over land), so it shifts against the walls as one walks and does not follow the eye; the eye's
  place goes in with the drift, on the CPU. The pass writes the motion of the sheet that shows, so
  the temporal pass keeps it sharp. Gas in space has none and is endlessly far, as are the stars,
  the balls, the lights and the land;
- the LAND: three ranges of hills or crags with what is built on them (domes, towers, stacks, masts,
  blocks with lit windows, arches, pillars, spires), and the ground under the eye.

The shader undoes the tone curve the frame is shown through, so a game whose post has no toe
(`PostSettings::toe`) says so in `FrameView::toe`; left on, every dark sky comes out grey.

With no land there is no horizon either: the sheets hang on past it. `paint_light` is the sky's mean
colour, what a map under it sets its lamps against. Water mirrors it from a 256 px square drawn
every eighth frame. A game picks one by name through `sky_style_named`, as any type; the names say
what is seen (`maroon`, `lavender`, `blaze` and its skylines, `embers`, `maw`, `asteroids`, `gold`,
`murk`, `blood`, `storm`, `dusk`, `orbit`, ...). Six are weather over a real land
(`sky_paints_earth.cpp`): `moonlit-cloud`, `silver-night`, `overcast`, `summer-day`, `burning-dusk`,
`last-light`. A new one is a function in `sky_paints.cpp` and a row in its
list. The `sky-paint` lab draws each from every side, films one, and holds noon against midnight;
`--walk=2` walks under each and holds the motion it writes against the picture.

It is worked out from the front back, and nothing hidden is: under the nearest range that hides all
behind it no cloud is read, a sheet stops where a nearer one is thick, and a sheet with no cloud at a
pixel is left before its colours. That halved the skies with a lit town and two sheets.

A sheet's contrast over about 1.3 is flat patches with a step between them; under 1 it is a gradient.

**The weather in the picture (M8f1).** A frame is seen under a `Weather` (`render/view.hpp`,
in the frame block as `weather` and `deck`), and `wgsl/frame.wgsl` is the one place it acts, so
the ground, the trees, the figures, the particles, the flakes and the sky all see the same day:

- the cloud takes its share off the sun's direct light (`sun_light`), so the sun's shadows, the
  snow's glare and the particles' forward lobe fade with it; the glitter, the sun's disc in a
  crystal, goes faster (the pass squared);
- a DECK covers its share of the dome (`sky_luminance`): its grey at the horizon is the clear
  day's light on a level face over pi (so it follows the hour and the night) times the deck's
  tint and light, darker overhead, a pale patch where the sun is behind it; the sun's disc is
  lost behind it;
- the sky's light on a surface becomes the deck's (`sky_irradiance`: pi times its grey, the
  overhead share weighed as a level face sees it), with no direction but up: THE FLAT LIGHT;
- the air under a deck scatters the deck's grey, not the sun's (`haze`), and a FOG or a FALL
  closes every surface into its VEIL at its visual range V (`exp(-3.912 d / V)`: 2 % of a black
  target's contrast left at V). Droplets and flakes are far larger than light's wavelengths and
  scatter every colour alike, so the veil is grey: a white face's light under the sun and sky,
  dimmed to 0.85 (`veil_luminance`), never the clear air's blue. The sky is seen through a slab of
  it 800 m deep over the eye (`veil_sky`), so through a thick fall the blue overhead is lost too,
  and toward the horizon all of it;
- the exposure keys a white face under a deck to 0.6 rather than 0.78, so a grey day's snow is a
  light grey, not a white-out.

A clear `Weather` (the default) changes no bit of the picture. What the mountain's eight skies
are in these numbers is `games/fall_line/kits/mountain/app/weather_look.hpp`, and Fall Line's frame reads the
map's sky at the view's time (`FrameOptions::weather`). The `weather` lab draws all eight: from
seed 38's piste the clear day's picture spreads 37 levels of luma, an overcast's 15, a snow's 3
and a storm's 2. The cloud volume itself is M8f3 (below).

**The cloud in the picture (M8f3).** A frame is seen under up to four cloud layers
(`render/view.hpp`'s `Clouds`, in the frame block as `cloud_info` and `clouds`), drawn by
`render/clouds.hpp`:

- THE COLUMN is one tileable noise, a 64³ value-noise fbm made on the CPU (the same bytes on
  every machine; the frame's group 0 binds it with a repeating sampler beside the sky's tables).
  A layer reads it flat at its cell's scale, the third axis its age, and stands
  where the noise passes the cut its cover sets: `cloud_cut` is the noise's own quantile, so the
  cover is a true share of the sky (the `weather` lab measures fair's dealt 0.29 as 0.28). The
  shadow and the picture read the same columns.
- THE WIND carries each layer along its heading (the drift, kept within the noise's tile in
  double) and its shape changes as it goes (the age).
- THE SHADOW on everything lit (`cloud_shadow` in `wgsl/frame.wgsl`, read by `sun_light(y, xz)`)
  is each layer's column where the beam toward the key light crosses its middle, taking
  exp(−column × the layer's shadow depth) off the light: each place its own share of the sun.

**The clouds' domes (M135)** (`render/cloud_dome.cpp`, `render/clouds.hpp`). A cloud changes over
minutes, its light over seconds, and the eye's view of it every frame, so each is worked at its
own pace:

- THE MARCH, SELDOM. "clouds.march" (compute) writes, for every layer, a KEY: a dome of 256 to
  1536 texels a side by the picture's height, the horizon at its edges and the zenith in its
  middle, finer toward the horizon where cloud is far and small. A texel is not a colour. It is
  what the ray's cloud does with light: its share of the key light, its share of the sky's light,
  what it lets through, and how far off it lies (RGBA16F). A new key is due every three seconds of
  the view's clock and is marched a slice of rows at a time, so no frame pays for a whole sky: every
  layer's rows in one dispatch, and never under four groups of them (`kLeastSlice`), since so few rays
  last as long as the longest however many they are. A cut
  marches it all. A sky that comes back into view keeps the key it had, up to a minute old, and
  fades to the next; `encode_clouds_ahead`, called in the frames that show none, makes the first
  one and renews it a slice a frame, so its coming is no hitch.
- THE COLUMNS FIRST. A key's march would read the columns' noise several times a step, so the
  layer's column, its thickness and its anvil are first written to a map round the eye
  (`cloud_map.wgsl`: 512 texels a side, 280 km across, fine under the eye and coarse far off);
  a step then reads one texel of it and one to three of the lumps' noise.
- THE LUMPS (`cloud_shapes.wgsl`, a 128³ volume made by compute at the load): four channels of
  noise whose reads are bent before they are taken, so no lump is round and none lines up with
  the next. A step in clear air is as long as the shape says nothing can lie within it, a step in
  cloud as short as its light changes, and in the thin skin of a cloud short whatever its light
  does: one long step there draws the steps' own rings on every smooth cloud.
- THE LIGHT, EVERY FRAME ("clouds.lit", at half the picture's size, then "clouds" lays it over
  the frame). A pixel reads the two keys the frame lies between, each moved by the wind's carry and
  the eye's own way since it was marched, by the distance the cloud lies at, and lights them by
  THIS frame's key light: through the air to the cloud's own height and place, over that place's own
  horizon. So a high sheet burns pink while the low cloud under it is already in the Earth's
  shadow, and a day run through in ten seconds is lit right in every frame of it. Then the
  sky over it, the ground under it, the glow round the disc, the lightning in it (a flash needs no
  new march), and the air before it.
- WHERE THE EYE IS IN A LAYER there is no dome to see it in: those pixels march their own rays
  (`fs_inside`).
- THROUGH A SCOPE a dome's texel covers many pixels; past four it is read with a cubic spline, so
  the cloud goes soft and never square.
- IN A MIRROR (`encode_clouds_seen`, the pass "clouds.seen", `wgsl/clouded_sky.wgsl`). A game that draws
  water calls it after the clouds: the lit cloud of every direction over the horizon goes onto a
  square of 256 texels a side, copied behind the numbers in the sky's light buffer, which every
  draw already binds, so no shader pays a binding for it. The water's surface, from over it and
  from under it, then asks `clouded_sky` where it asked for the sky's model. Without the call the
  water mirrors the sky without its cloud.

In a cloud the key light is Beer's law for the light that has not scattered, two rounder lobes
for the light bent a few times and many, and less of the last in the creases between the lumps;
the sky's light dims with the cloud overhead, so a heap's base is grey and a storm's near black.
On the software adapter at 1920 × 1080 (`sky` lab, `--bench`), the sky and its cloud cost against
the march at half size every frame that this replaced: a fair noon 148 ms against 309, towering
heaps 106 against 247, a low sun through three layers 215 against 402, a sunset 208 against 383, a
storm 114 against 214. They say only how the two compare; a GPU's own are the `sky` lab's on one.

What the mountain's broken skies stand is `games/fall_line/kits/mountain/app/cloud_field.hpp`: FAIR heaps at
1.5 to 2 km over the valley floor and a few ice streaks at 8 km, FLURRIES' taller heaps under a
rippled sheet at 4 km, a HIGH sky's streaks over a veil; every band dealt off the map's seed,
the layers carried at a quarter of the wind aloft (the map's mean wind grown and turned with
height) and living their kind's life. Where they are drawn a broken sky's mean cloud
(`weather_look`'s pass and cover) is given back, since the layers cast their own shadows; a
lid keeps its deck, and stands a sheet under it (OVERCAST a stratus, SNOW and a STORM a
nimbostratus) so the deck has a texture.

**Cloud kinds (M8f8)** (`render/cloud_kinds.hpp`): sixteen named kinds, each a layer's bands,
its form and its light, matched by eye against photographs of real skies side by side (the
photographs are kept out of the tree): inversion, fractus (the scud of M8f9), stratus, stratocumulus, cumulus, congestus,
cumulonimbus, nimbostratus, altocumulus, altostratus, lenticular, cirrocumulus, veil,
cirrostratus, cirrus and wisps. A kind's bands are its base over the valley floor, its depth, its cover and
its cell (m); its stretch along the wind, its dome (0 a sheet, 1 a heap), its optical depth,
its shadow, its life and its speed; four FORM knobs, each 0..1, carried in a fourth row of the
layer's frame block (`CloudLayer::anvil`, `erode`, `fibre`, `patch`); its LIGHT in a fifth
(`drop_um`, `drop_spread`, `halo`, `deck`); and its THICKNESS in a sixth (`thin`,
`thick_cells`, `thick_bias`), below:

- THE LUMPS. A heap's edge is pushed in and out by three sizes of lump, harder toward the top, as
  deep as the kind's `erode` (a lenticular's 0.06 leaves it smooth as a lens, a cumulus's 0.6
  boils it).
- THE STRANDS (`fibre`): ice is hairs: noise stretched along the wind at three sizes, bent as it
  falls, so a cirrus is fibres and hooks rather than a smear.
- THE PATCHES (`patch`): a quarter-scale read of the noise masks the column, so a cirrocumulus
  or an altocumulus comes as fields of cells with clear sky between, never a uniform sheet; its sheets ride on waves of the air, two sets of
  rows athwart each other that come and go (the mackerel's scales).
- THE ANVIL (`anvil`): near a heap's top a wider column (its cut lowered to 0.72 of itself) takes
  the core's place, so a cumulonimbus spreads to several times its tower's width; it is ice, so its
  lumps are few and its edge soft.
- THE COLUMN ramps from the cut to full over at most 0.3 of the noise (`kColumnRamp`), so a
  full sheet is evenly thick and does not break into the noise's blotches.
- THE LIGHT IN A SHEET: where a thin slab is marched along a long path the steps grow (up to
  three times) and bunch toward its ends; the light that has scattered many times in a sheet
  is diffusion's 1/(1 + σ′τ) along the path up through the slab (one more read halfway to its
  top) rather than the heap's forward exp(−σ′τ), and the sky's light from above dims through
  the same path, so a deck is grey under and bright on top. A thick sheet under a lid is
  blended toward the deck's own grey (half of the way), so the ground's flat light and the sheet
  overhead agree and the sheet keeps its texture.
- THE HALO: an ice layer lights a ring at 22° round the sun (and the moon, when it is the key
  light), its red inside its blue (a Gaussian of 0.9° at 21.7°, 22.0° and 22.4° for red, green
  and blue), as strong as its kind's `halo`: the veil's 1, cirrus's 0.8, cirrostratus's 0.4.
- THE GLOW ROUND THE DISC (`diffraction` in `clouds.wgsl`): half of what a particle much
  larger than the light's wavelength takes out of a beam is diffracted round its edge, so every
  layer in front of the sun or the moon adds the Airy pattern (k a)²/4π (2 J1(k a θ)/(k a θ))² of
  its particles, for red, green and blue, lit by the key light through the layer as its single
  scattering is: the aureole a few degrees wide and, where the particles are of one size, the
  corona's coloured rings round it. Each kind names its particles' radius and their spread (five
  sizes, a share either side, which wash the outer rings out): altocumulus's 8 µm droplets
  spread 0.1 and a lenticular's 6 µm spread 0.06 ring the moon in colour; altostratus's mixed
  14 µm spread 0.45 give the sun the soft glare of ground glass and no rings; the ice kinds'
  30–40 µm crystals a tight bright glare. The sun's glow dazzles as it is; the moon's is seen
  beside its disc as the disc is (`as_seen`, now in `wgsl/frame.wgsl`): the disc's brightness as
  seen times the glow's ratio to the disc's to the power 0.35 (`kGlowSeen`), never brighter than
  it is, so its rings show at night.
- THE DECK'S TOP (`deck`): the light that scatters on in a deck comes in through its top, which
  the sun lights at a slant, so in a layer whose kind is a deck (stratus, nimbostratus,
  altostratus, an inversion, and 0.6 of stratocumulus) that light is the sun's height's sine of
  the beam's: an altostratus under a low sun is grey with the sun a pale disc in it, not white
  over the whole sky. A heap's sides and a thin layer's edges face the sun at any height, so a
  high veil keeps its pink at sunset.
- THE THICKNESS (`cloud_thickness` in `wgsl/frame.wgsl`, mirrored by `render/clouds.hpp`): a
  layer's extinction is not even across it. A read of the noise a patch wide (`thick_cells`
  cells, set off from the column's read), a share of the column itself (so it thins toward its
  gaps) and the sky's lean (`thick_bias`, dealt per map in ±0.4, or `sv_clouds_density` in Fall Line)
  give each column a share of its kind's full optical depth between its thinnest patches
  (`thin`) and 1. The kinds that vary are the sheets: an altostratus from 1.6 (the sun as
  through frosted glass) to 32 (hidden), a stratus from 3.4 (a watery disc) to 28, a
  stratocumulus from 2.7 to 18, cirrus from 0.4 to 4; a storm's tower is never less than half
  its depth. The cloud's shadow on the ground (`cloud_cast`) is the column times its thickness,
  so a thin patch's shadow is faint.
- THE WARP (`cloud_warped` in `wgsl/frame.wgsl`, `CloudLayer::warp`, mirrored by
  `render/clouds.cpp`): the column's tile point pushed up to `warp` cells by two more reads of
  the noise a tile apart, at the tile's own scale so the drift's wrap stays seamless. A cell's
  outline leans and twists instead of standing as a dome its neighbours match; every read the
  layer makes (its column, its thickness, its detail, its shadow) takes the warped point. A warped
  layer never shows its tile repeating: the warp's second read is at three sevenths of the tile's
  scale, its column's noise is blended with a read at five sevenths (spread back to the noise's
  range, so the cover holds), its islands are read at two sevenths, and its drift wraps at
  `kWarpTiles` (7) tiles, so it repeats every 56 cells instead of every 8. 0 by default; the
  classic maps' stacks deal it (`kits/bsp/app/bsp_sky.hpp`, M8f15).
- THROUGH IT, THE DISC: the sky draws the sun's and the moon's discs behind the cloud, so a
  disc shows by the ray's own transmittance, exp(−τ), wherever on the ray its light was taken:
  bright through a thin patch, gone behind a core. Two things used to leak it: the march stopping
  at a hundredth of the light (the rest of the path is now taken as thick as the ray's so far)
  and the half-size picture's half floats, which hold one minus a transmittance near 1 only in
  steps of 1/2048 (they now hold the transmittance itself). A sun tens of thousands of times the
  white showed through both as a disc behind any deck.
- NO CLOUD ENDS IN A CUT. Round the sun and the moon the glow is seen as the disc is, far over
  the picture's white, so a difference of a thousandth in what a cloud lets through shows. Three
  things cut a cloud's edge into a line a pixel wide there, and each is now continuous:
  - the march's stop: a ray stopped at a hundredth of the light and took the rest of its path
    as thick, while the next ray, past a thin wisp into clear air, marched on and kept its
    hundredth. Within 0.1 rad of the key light the march goes on to a millionth (back to the
    hundredth by 0.3 rad, so only the rays round the disc pay for it);
  - the layers behind an opaque one were dropped once a hundredth was left; they now fade out
    with what is let through, from a hundredth to a thousandth;
  - a layer under a ten-thousandth of cover was skipped, its glow with it; only one under a
    ten-millionth is now.
  And a dense layer's edge is FEATHERED (`feather`): its density's share, climbing from nothing
  to full across the edge, is taken to the power ln τ / ln(1/0.3) (τ the layer's whole depth),
  so the edge reaches an optical depth of one 0.3 of the way in rather than a thirtieth of the
  way in on a scud of 30. A layer under 3.3 deep keeps its edge as it was.
- THE GLOW'S ORDERS: the glow is lit by the light the ray's steps scatter times the ray's own
  transmittance (τ e^−τ: brightest through a patch about one deep, gone behind a thick core).
  Through a thicker cloud the light is bent again and again: the orders past the first (Poisson
  in their count, each the diffracted half of an extinction) spread the glow ever wider, a
  Gaussian of the first's core (0.257 wavelengths over the radius) widened as the root of the
  order, so the disc melts into a bright smudge where the sun stands and, thicker still, into
  the deck's grey: frosted glass, then a bright patch, then nothing.
- THE SHAFTS (`shafts` in `wgsl/frame.wgsl`): the mean of the cloud's shadow over the view
  ray's points out to 20 km, bunched toward the eye (at R a² for a uniform a); the air scatters
  that share of the sun (70 % of its in-scatter is shadowed at most), on the world through the
  haze and on the sky strongest toward the sun, so the gaps between heaps throw beams. They are
  the camera's alone, so a compute pass ("sky.shafts" in the sky's tables, `sky_shafts.wgsl`)
  works them out once a frame in a volume over the screen (128 × 72 rays, 32 slices at
  sqrt(distance / 20 km), 64 points a ray, the running mean kept at each slice's end) and every
  pixel reads it once (group 0's binding 16). Every pixel's haze, the sky and each cloud layer's
  haze once marched six points of their own; on the M3 Max at 2560 × 1440 from the chase camera
  under a flurry that was 1.84 ms of the top's 8.40, and the `weather` lab's pictures against
  the per-pixel march differ by a mean of 0.17 levels at most (a fair sky, 54 dB).
- THE HEIGHT AND THE WIND (M8f9, `mountain/app/cloud_field.hpp`): every layer stands at its
  true height over the valley floor. The march walks the eye's rays through each slab, so a
  cirrus 8 km up needs no world under it. Each layer drifts on the wind aloft at its own
  height: the map's wind grown on a log law and turned with height. A low layer crosses the
  sky the faster for being near. THE EVENING'S LOW-LEVEL JET: as dusk falls (`dusk_of`: 0 with
  the sun 6 degrees up, 1 with it 6 down) the air a few hundred metres up decouples from the
  cooling ground, and its wind speeds up to 1.7 times the day's at 400 m (`jet_at`, a Gaussian
  450 m wide). From twilight a fair, flurrying, grey or snowing sky in a wind of 2 m/s or more
  also gets ragged SCUD (`fractus`) racing under it at 200 to 450 m. It is dealt on a salt of
  its own, so it moves none of the stack's layers, and more of it comes the further dusk has
  fallen. Being so near and in the jet, it crosses the sky five times faster than the heaps
  over it and blows across a lit moon. `Aloft` carries the picked height and speed (`base`, the
  lowest layer's base, every layer over it in proportion; `speed`, a share of the true wind in
  place of the true wind's whole; the layers drifted at a quarter of it before M8f9, and a low
  cloud hung still where a real one races), and Fall Line's `sv_clouds_height` and `sv_clouds_speed` set them.
  The drift is the wind times the clock, not integrated, so with the sky's clock running
  (`sv_skyrate`) a jet winding up moves the layers on a little as it does.
- CLOUDS SKIED THROUGH (M8f13). A layer is a slab of the world's air at its height over the
  valley floor, so a deck lower than the mountain lies across its slopes: the skier skis down
  onto its top, through it and out of its base, and the march, walking each ray from the eye
  through the slab to the scene's depth, puts the cloud round him and between him and the
  ground. `Aloft::thickness` (Fall Line's `sv_clouds_thickness`, m) is how tall the lowest layer
  stands from its base to its top. Its cloud keeps its kind's density a metre, so a taller layer
  is the darker under it and hides more of the sun (its shadow's optical depth grows with it).
  Every layer, dealt or picked, starts at the top of the one under it, so a layer's top is
  where clear sky or the next layer begins; two layers never share a slab of the air. The
  `world` lab stamps every shot with the eye's height and each layer's base and top over the
  floor, so a shot says whether it was taken over, in or under a layer.

Fall Line picks a stack with `sv_clouds` (kinds joined by '+', such as `cumulus+cirrus`, up to
four; `map`, the default, keeps the map's own), each kind's bands dealt off the map's seed by
`cloud_layers_of`; a stack whose lowest kind is a thick, full, low sheet (`lid_under`; a middle
altostratus, its thin patches the sun shows through, is none) turns the day grey under it as a
lid would. `sv_clouds_density` (0 thin .. 1 dense, -1 the map's) leans every layer between its kind's
thin patches and its cores. The `world` lab's `clouds` view stands at the finish in the
valley and looks up the sky with the sun behind and to one side, the way a photograph of a sky
is taken.

**The night in the picture (M8f2).** A frame's `Night` (`render/view.hpp`, filled by
`render/night.hpp`'s `set_night` once the game has placed the sun) carries the moon and the dark
sky; `games/fall_line/kits/mountain/app/night_look.hpp` places the map's moon on its date (a day of the year
read in 2026, longitude 0) by `core/moon.hpp` (M8f6):

- ONE UNIT OF LIGHT is the sun's illuminance outside the air (128 000 lx), and a night is a
  millionth of a day, under a half-float's smallest step. The frame stores its light through a
  PRE-EXPOSURE (`pre_exposure`: the estimated light on a white face brought to about a quarter
  of a unit, in `world.y`), 1 whenever the sun is up so a day's bits never move; the exposure
  divides it back out, and the eye's adaptation and a star's light read through it;
- THE MOON'S PLACE (M8f6, `core/moon.hpp`) is a truncated lunar theory (sixty terms in
  longitude and distance, sixty in latitude), the time's step from the universal hour, the
  nutation, the apparent sidereal time, the parallax of a place on the surface and the
  refraction: within 0.007 degrees of a reference ephemeris from 1990 to 2049. It gives the
  phase, the libration and the axis's tilt (the IAU's pole and prime meridian precessed to the
  date) and the Earth's shadow (its axis and the umbra's and penumbra's radii at the moon);
- the moon's light follows the phase law (a half moon a tenth of a full one) and the square of
  its distance; its disc is drawn at its true size by Lommel-Seeliger's law, scaled to that
  light (`surface_surge`), over THE REAL FACE (`render/moon.hpp`: a public-domain orbiter
  mosaic's albedo, 1024 x 512 with its mips, read at the level the disc's size asks), turned by
  the face's pole and prime meridian, with an earthlit dark part; a faint part beside a bright
  one is drawn as the eye sees it (the earthshine's ratio to the lit limb to the power 0.35,
  never above the earthshine alone), so a day moon is a pale disc in the blue and a twilight
  crescent shows its ashen light;
- THE DISCS DRAWN LARGER (`FrameView::sun_size`, `moon_size`; Fall Line's `r_sunsize` and
  `r_moonsize`): each disc's angular radius times its factor, as through a longer lens. Only the
  disc grows: the sun shares the same light over its larger face and the moon keeps its face's
  brightness, and neither lights the world more. A cloud's glow round the key light is a point's
  pattern spread over the disc, so it is read off the drawn limb (`clouds.wgsl`'s
  `disc_swell`): its core fills a larger face and its corona's rings stand out from the larger
  edge. The Earth's shadow on an enlarged moon is still laid at the real disc's scale;
- AN ECLIPSE: the Earth's shadow on the disc, the penumbra by the share of the sun's disc it
  leaves and the umbra the air's refracted red (a thousandth of the sun's light at its edge, a
  ten-thousandth on its axis), its contrast against the disc's brightest point to the power
  0.5; the moonlight on the snow is dimmed by the disc's mean (`eclipse_of`, on the CPU);
- OTHER WORLDS' MOONS (M8f14; `render/moons.hpp`, `FrameView::moons`, `render/night.hpp`'s
  `set_moons`, `render/wgsl/moons.wgsl`; Fall Line's `sv_moons`): ten kinds taken from real moons
  of other planets, each as large as it looks from its own planet (Io a little larger than the
  Moon, Phobos a third of it, Deimos a point drawn a pixel and a half wide, its light shared
  over it). Up to four go round the sky near the celestial equator, each at its own period
  (Phobos faster than the sky turns, so it rises in the west; Triton backwards). Each is locked
  face-on and rocks by its libration, and is lit by the real sun, so two moons show two phases.
  Each is drawn as an ellipsoid hit in closed form, or, for a dented kind, marched inside that
  bound. Its face is the real moon's map (`render/moon_maps.hpp`: the public-domain spacecraft
  mosaics, 1024 x 512, Io, Ganymede and Triton in colour; `render/moon_maps/SOURCES.md` names
  each), in its body frame at the mip level its size asks; its light is
  Lommel-Seeliger's blended toward Lambert's, as seen, and Titan has a haze shell. A set without
  the Earth's moon hides that disc and keys the night on the others' summed light from the
  brightest one's direction. Each sky type names its own set (`SkyType::moons`). Post's night
  vision leaves each one's bounding disc to the cones (`on_moon`);
- THE KEY LIGHT, the one direct light that casts shadows, is the sun until three degrees under
  the horizon, then the moon when it is up (`FrameView::sun_*` become the moon's; the real sun
  stays in `night_sun`). The sky is TWO tables at once: the sun's own sky view and a second at
  the moon's height lit by its light (`moon_view_lut`, built only at night when the moon turns
  or the eye moves), summed in `sky_luminance` and the sky's light, so the dusk's glow fades
  under the moon's sky and the handover moves the picture by a thousandth. The aerial volume is
  built for the brighter of the two skies and the other is laid over as a veil; while the sun
  still keys, the moon's direct light is spread from above (`world.z`);
- the dark sky's own glow (2e-4 cd/m2 at the zenith, brighter toward the horizon) lights the
  snow without a moon; the stars are the REAL ones (M8f5, `render/stars.hpp`: a bright-star
  catalogue's 9,096, each at its place, magnitude and B-V colour, baked into the engine as a
  generated table), and 24,000 fainter dealt after them where the galaxy's light is. Each is one
  small quad blended over the sky (`render/stars.wgsl`): its limit, its twinkle (more toward the
  horizon), its colour through the air and its glare are worked once a star and not in every pixel, so
  a night's sky costs under half of what a search of a star map in each pixel did (75 ms against 157
  at 1920 × 1080 on the software adapter). They are drawn down to the limiting magnitude the sky's
  brightness leaves (none in the day, thousands on a moonless night, few under a full moon),
  turned by the sidereal angle about the pole at the map's latitude, so the constellations stand
  where the map's place and hour put them (the catalogue's epoch's places: the precession since,
  under half a degree, is not applied);
- THE GALAXY is its real light: a map of the whole celestial sphere (`render/milky_way.png`, 1024 ×
  512, from star counts to the faintest, § Data baked into the engine) with its dust lanes and its
  bulge, over the same limits as the stars;
- THE EYE: under 14 lx on white the exposure adapts only partly (dark scenes stay dark), and
  the rods' share desaturates the picture toward a blue tint (`night_vision`, in post before
  the exposure). The share is the scene's or the pixel's own, whichever is less, so a bright
  star keeps its tint; the moon's disc, drawn far dimmer than it is but always bright enough
  for the cones (an eclipse's umbra near 1 cd/m2), keeps its own colour: the sky pass gives the
  sky in front of it to the rods and post leaves the disc's pixels alone (`on_moon`), so a full
  moon is a warm white and an eclipsed one copper red over a blue-grey night.

The `night` lab draws it on seed 38's vista: the snow's luma falls from 194 at three degrees
under to 67 at fourteen, a full moon's snow is 71, a quarter's 28 and a new moon's 10, the
handover moves the snow by 0.1 %, a moonless sky draws 319 star pixels, and the sky tables'
twilight matches `twilight_lux` within 1 % down to twelve degrees under.

## The far land

A small world closed under the sky (a classic map's halls under their sky faces) stands in
nothing: through the sky faces there was only sky. **The far land** (`render/far_land.hpp`, M8f16)
is the land round it that is never walked, a "3D skybox": ranges of mountains to the horizon,
lakes and seas, snow, meadows, forest and rock, seen once the eye is high enough to look over the
walls.

- **Real geometry, not a picture.** It is a mesh at its true size (90 km out), drawn with the
  frame's camera, so it has true parallax as the eye climbs, it is lit by the frame's key light
  and sky (the sun, the moon at night, the deck's flat light), it stands in the cloud (the clouds
  march to its depth) and goes through the frame's haze. A cube map painted once could do none of
  that with a sky that turns through the hours.
- **The keep-out.** The site is the world's circle on the plan and its lowest point; the land
  is a level top just under that point inside the circle, then falls to the valley floor past it,
  and the ranges rise from there. So the world's own faces hide the land wherever the two could
  meet, and the pass needs nothing but the depth test: it draws after the world's opaque passes
  and the sky faces' fix-up (which gives their pixels the cleared depth), tests `greater` and
  writes depth, colour and motion, and the sky pass fills what is left. A classic map's veil over
  its sky pixels dims or lifts the land with the sky, so the two stay one picture.
- **The mesh**, built once a site on the CPU in bands (about 250 ms for 246k vertices; `build_far_land`):
  a polar grid round the site, 640 bearings by 384 rings spaced by a constant ratio, so it is fine
  under the eye and coarse at the horizon; the Earth's curve sinks it with distance (283 m at
  60 km); the water is a second polar sheet at its level. Each vertex keeps its HORIZON in eight
  bearings, marched over the grid: the key light's elevation against the horizon toward it is the
  ranges' own shadow (long across the valleys at a low sun), and the share of sky they leave is
  the valleys' shade under the open sky. No shadow map, no per-frame work.
- **The shape** of a kind: ridged noise (each octave folded about its mean, the finer weighed by
  the coarser's crest, so detail climbs the ridges) on a broad body, in massifs with passes;
  flat-topped towers where a coarse noise crosses a band (dolomites, needles); cones in a share
  of a coarse grid's cells, concave flanks and a crater (volcanoes); a mesa's terraces; lakes dug
  into the low ground under the water's level.
- **The climate** decides the ground in the shader: the air's temperature at a point is the
  valley's cooled by the standard lapse rate (6.5 K a km), so the snow lies over the snow line
  `temp_c / 0.0065` m over the valley floor, off the rock too steep to hold it; the forest stops at
  the kind's tree line and the cover thins to bare rock 500 to 1000 m over it; the shore is sand;
  water under air below -1 C is ice. A game warms or cools a kind (Shooter's Edge's
  `r_farland_warm`): colder brings the snow down the ranges and freezes the lakes.
- **The glade.** The key light off the water is the surface model's GGX lobe (2 % head on) over
  the drawn ripples, its roughness rising from 0.12 near the eye to 0.3 where a pixel spans the
  ripples, so the moon's (or the low sun's) light lies across the water in a path that widens
  with distance and sparkles near. The water keeps its horizons as the land does, so a moon behind
  a ridge lays no glade on the water under it.
- **The far air.** The frame's aerial volume reaches 8 km; past it the land closes toward the sky
  at the horizon at the kind's own visual range (30 km in a hellish air, 120 km on an airless ice
  moon), so ranges stack into paler layers to the horizon.

Eleven kinds (`far_land_kinds`, `render/far_land_kinds.cpp`): the Earth's alps, fjord, highlands,
winter, dolomites, sierra, volcano and arctic, and other worlds' xeno (violet meadows, teal needles,
green-glass lakes), ember (black crags, lava lakes) and rime (an ice moon). Nothing is built on
them: no houses. A classic map's land is dealt off its name among the kinds that suit its sky's type
(`bsp/app/bsp_sky.hpp`'s `far_land_for`: an Earth air one of the eight, a violet or alien air
xeno, a hellish or ashen one ember) in the `gpu-bsp` lab. The games' painted skies hold their own land,
so there a map has one of these only where the player names it with `r_farland`.

The `far-land` lab draws every kind from 60 m over a site by day, at a low sun and by night, each
kind with open water under the moon's glade (the moon 7 degrees up over the way the land is
lowest), and the first kind warmed and cooled; the `gpu-bsp` lab's `<map>-high` view looks out from just
under a map's largest sky ceiling (`--farland=off` is the before).

## Fog in an area

The sky's haze is the air's, the same over the whole map; the weather's fog closes everything at
one visual range. **Fog in an area** is the third kind: a mist lying in a wood, the dust of a
hall, the haze over a pool of slime, placed by the game where it is (`render/fog.hpp`,
M38a). The froxels reach a few hundred metres; the sea of fog in the valleys seen from a peak is
the next section's.

- **The volumes** (`FogVolume`): a box or an ellipsoid turned about the vertical; its extinction
  at its floor, thinning upward by a falloff; soft over an edge inside its faces; carved into
  wisps by two octaves of the cloud's tiled noise drifting on the wind; scattering an albedo's
  share of what it takes out on a Henyey-Greenstein lobe; glowing (cd/m2 a metre of extinction).
  One that **hugs the ground** measures its height up from the terrain under each point, so a
  mist lies as deep on a slope as on a flat. `prepare_fog` keeps the 32 nearest in reach.
- **The froxels**: 160 x 90 columns over the screen, 64 slices deep to the range (160 m by
  default), a slice's far edge at range x (slice / slices)^2: centimetres deep at the eye,
  metres at the far end. A bank kilometres off takes a range of kilometres (`FogSettings`).
- **`fog.inject`** (compute, a thread a froxel): the medium at a point jittered in depth inside
  the froxel (a new depth each frame on the golden ratio), lit by the key light (`sun_light`:
  the air's transmittance, the cloud's shadow) past the casters' maps (the shafts through a wood)
  and the mountains (`terrain_sun`: 16 steps toward the sun over the ground's heights, growing
  from 6 m to about 11 km, soft by the distance; near the snow the horizon maps' answer too: the
  horizon a point on the ground sees says little of what one 300 m over it sees, so a bank in a
  shaded valley lies in the shade with its floor), dimmed by the fog's own medium toward the light (a 63 m march: the floor of a bank in
  its top's shade). The orders of scattering past the first come out evenly, held to what a deep
  bank's lit top sends back (0.8 of a white face's light, so a sunlit bank is as bright as the
  snow beside it), counted only as far as the fog round the point is thick (a dust scatters once)
  and falling as one over the reduced depth into it from above. Then the sky's light through the
  fog over the point, and THE GROUND'S LIGHT from below: the sun and the sky sent back by the
  terrain's albedo under the point (the frame's even ground with no terrain), through the fog
  over and under the point. Over snow that is nearly the light from above again, and without it
  a mist over a sunlit field came out at under half the snow's brightness. THE LAMPS (M38e):
  each lamp of the cluster the froxel's point falls in (the light list in group 0, found by the
  point's pixel and depth as a surface there would find it), its irradiance on the fog's lobe,
  past its own shadow map where it has one, and dimmed by the medium between the point and the
  lamp (the extinction at the point taken as even along the way). A floodlight in a mist has a
  halo, its cone shows and the mast's shadow is a darker band through it; the air the lamps do
  not reach stays dark. Last, its glow. The
  result is blended with the
  last frame's light at the same world point (reprojected through the last camera), nine
  tenths of it, so the jitter averages to a smooth medium.
- **`fog.integrate`** (compute, a thread a column): front to back, each slice's light over its
  depth dimmed by the slice itself (energy-conserving), the transmittance multiplied on, both
  written at the slice's far edge.
- **The read**: `frame.wgsl`'s `local_fog`, called last in `haze` (after the air, the weather's
  veil and the reach's mist, since this air is the nearest), by the sky pass and, over a
  premultiplied colour, by the cloud's composite (`local_fog_over`). It is group 0's binding 11
  and `frame.fog` (the range, the slices). With no volume in reach the range is 0, nothing reads
  the volume, and the picture is the bits it was without fog (`render_fog_test`).
- **Its glow as a lamp** (M38d): a glowing volume lights what is round it. `fog_glow_light`
  makes its `LocalLight`, one point light at its heart (half its height over the ground for one
  that hugs it). An optically thin volume's intensity is its glow times its extinction times its
  volume, in cd: a column of length l through it shows glow x extinction x l of luminance, and
  the intensity is that summed over its face. The mean extinction takes the falloff over its
  height and the noise's carving; a thick volume keeps only what escapes it, (1 - e^-tau) / tau
  over its smallest half-size. The light is softened over its size and reaches a third of a lux.
  A volume's `flicker` (a flame's swing, with its rate and seed) wavers its glow in the froxels
  (`fog_glow_level`, read by `prepare_fog`) and its lamp as one. A game hands the lamp to its
  light list beside its fires' (`flame_light`) and a lava pool's (`liquid_lamps`, § Liquids),
  so all three light the walls, the floor and the fog round them.
- **A room's share of the sky** (M38g): `FogVolume::sky`, 1 under the open sky, scales the
  sky's light and the ground's light from below in the volume, so a closed room's dust is lit only
  by the sun past the casters' maps (its windows), its lamps and its glow. A game that draws its
  own orthographic sun map hands it to the fog as its casters with `ortho_shadow_params`
  (`render/shadows.hpp`'s `OrthoShadow`), read as cascade 0 with the game's own comparison.
- **Embers and drips** (M38b): an area carries particle emitters (`render/emitters.hpp`). An
  `AreaEmitter` is a box, a kind (embers, motes, drips, steam), a rate a second and a seed;
  `emit_area(e, t0, t1, out)` appends every particle born in (t0, t1], each flown on from its
  birth to t1, for the frame's `emit_particles`. Birth k draws only from `make_rng` of the seed
  and k, so a span split in two gives the same births as one span, a frame's step changes
  nothing and two areas never share a stream; a long pause keeps the latest `kMaxAreaBirths`.
  Embers rise off the floor in the hot air, glow at 1300 to 1700 K and cool and fade
  (`embers_over` sets them over a glowing volume, their rate from its lamp); motes drift in a
  lit dust; drips fall from the box's top at their rate; steam lifts off warm water. The pool
  flies, lights and hazes them as any particle (§ Particles and figures). Fall Line hands its
  frame a scene's emitters (`FrameScene::emitters`); the `fog` lab's `glow` scene puts embers
  over its fire (`--embers=0` turns them off).

On the software adapter at the default 160 x 90 x 64 froxels the inject costs 40 to 210 ms (the
march toward the light in every froxel the medium fills) and the integrate 15 to 25 ms (the `fog` lab's `gpu-ms` rows); a real GPU's figures and a ladder row
(the froxels' size) wait for M38f. The lamps cost the inject where they reach (one cluster read
and its lamps' shadows a froxel): the `lamps` scene's inject 209 ms without them, 293 ms with
them, on the software adapter.

## The valley fog

A still morning's inversion fills the valleys with fog up to a level top: from a peak a white sea
with the ridges standing out of it as islands, from under its top a grey gloom. It lies over
kilometres and its edge on a slope must stay sharp at any range, which no froxel volume of a few
hundred metres can give, so it is a layer of its own, drawn per pixel (`render/valley_fog.hpp`,
`FrameView::valley`, M38h).

- **The medium**: an even extinction under the top, thinning linearly to none over an edge above
  it. The integral of that share from a height up, G(y), is 0 over the edge, a square across it
  and a line under it, so a ray's optical depth between the eye and a surface is the extinction
  times |G(0) - G(end)| over the ray's slope: closed form, no march, no texture
  (`valley_depth`, held against a numeric march by `render_valley_fog_test`).
- **The top** rises and falls on two octaves of the cloud's tiled noise, read where the ray meets
  it, drifting on the fog's own wind; the eye's offset in the noise is folded into its tile in
  doubles on the CPU (`valley_rows`), so it stays exact at any place and hour.
- **The light**: a white face's under this sun and sky, the fog's albedo of it (0.85): the sun on
  the top's billows (the first octave's slope over two texels, with a wrapped cosine, since the
  light a fog sends back is scattered many times inside it; laid level from three tiles off to
  ten, where the waves are under a pixel) past the cloud's shadow, and the sky over them; dimmed
  under the top by the eye's depth in it, to 0.3 of the top's at the deepest.
- **The read**: `valley_fog` (wgsl/valley_fog.wgsl) first in `haze`, before the air's haze, so a
  far sea is veiled by the air in front of it; by the sky pass, so the sea reaches the horizon
  where no ground is drawn; and over the cloud's premultiplied colour (`valley_fog_over`). A
  ray that meets no fog returns its colour as it came, and with no fog (`density` 0) nothing
  reads it: the bits are the ones drawn without it.

The `valley-fog` lab draws a seed's sea from the summit, from the air, at dawn and from under it.
Not yet: the mountains' shade on the top (a sea at dawn is lit to its far shore under every
ridge's shadow). Fall Line's own seas are dealt by the map's air at the hour (next section).

## Flat fog

**The flat fog** (`render/view.hpp`'s `FlatFog`, `FrameView::flat_fog`) is the simplest kind: one
colour filling all the air alike, as a level's author sets it (a classic map's worldspawn `fog`,
`bsp/map_fog.hpp`). A surface d m from the eye is alpha x (1 - e^-(t^2)) fog, t = max(density x
d - bias, 0): nearly clear near the eye, the far walls sunk into the colour. The sky is at no
distance, so it takes a fixed share (`sky`). It is read in `frame.wgsl`'s `local_fog` (and
`local_fog_over`, for a premultiplied colour), before the fog in an area, so every material that
calls `haze` fades alike; an additive glow, drawn as `haze(c) - haze(0)`, fades to black. The
distance is the eye's to the point, not the depth along the view, so the fog does not slide as the
view turns. With `density` 0 nothing reads it: the bits are the ones drawn without it. `thick` (1)
multiplies the density: 2 closes the fog at half the distance.

### Powers on items and carriers (`shooter/app/power_skins.hpp`)

`r_powerups`: a power is told by what it does to the thing that holds it, never by a shell of colour
round it. A game hands over a body's triangles as its own drawer posed them, with the kind of the
power and two colours; the pass cuts them finer (to a few pixels, never past 24k triangles a body
nor 48k over all its layers), draws them again over the model and moves them. A crack or a vein
stays where it is on a thing that moves, because each body keeps the first pose it was seen in as
its rest. The model's paint is read off the picture under it, so any format's textures and light
carry over. The weapon in the player's own hands is drawn in the slice of the depth its own drawer
used (`PowerSkins::held_floor`, `held_near`: `render/viewmodel.hpp`'s, or `kHeldDepth` for one the
materials draw); a skin drawn at the world's depth is hidden behind the gun, only its rim showing.

| Kind | What is seen | File |
| --- | --- | --- |
| strength | plates driven off a white-hot heart by four beats, arcs to the floor | `power_skins.wgsl` |
| pact | burnt black, thorns, horns, burning eyes, a burning star on the floor | `power_hell.wgsl` |
| ward | wet black fluid that a charge stands up in needles | `power_fluid.wgsl` |
| guard | a faceted skin, long crystals grown out of it | `power_crystal.wgsl` |
| mend | a clear body, ribs, a beating heart, its beat running out along the veins | `power_heart.wgsl` |
| haste | a glowing fore side, fire torn back in threads | `power_rush.wgsl` |
| flight | two beating wings of light | `power_wings.wgsl` |
| veil | the room bent through it as through clear glass | `power_skins.wgsl` |
| film | a soap film's colours, drops running off | `power_skins.wgsl` |

It is drawn after everything solid and before what is see-through, and keeps nothing between
frames. A body farther than a few pixels loses its cuts first, then its arcs and sparks. A power
that hides a player is shown to him alone, on the weapon in his own hands; others see what the
original showed. New geometry (needles, crystals, wings, horns) is made in the vertex stage from the
instance's number: no buffers, no uploads.

### The living fog

One colour is wrong nearly everywhere: grey in a dark hall, dark over a pool of lava, the same
toward the sunset and away from it. **The living fog** (M138, `render/living_fog.hpp`,
`FlatFog::live`) keeps how much of a surface is hidden to the bit of that law and changes what
hides it: the light that lies in the air before it.

- **The air of a map** (`relight/air.hpp`, `build_air`): once, after the living light's field, a grid of
  1.6 m cells over the world. Each cell names the six lamps that matter there and the share of the
  cell each one reaches (shadow rays), the light its walls send back, how much of the round is sky
  and from where, and how far off its walls are, so a froxel by a wall never reads the room
  behind it. 0.4 to 1.6 MB and 1 to 2 s for a classic map on four cores in a debug build. A lamp
  hung far from every face is there to light a room and has nothing to see, so its near limit is
  widened and no ball of light hangs in the fog.
- **`airfog.sky`** (compute): the sky as drawn, clouds and all, read in 256 directions into two
  lobes, 24 texels a side: a narrow one, so fog under a sunset is gold toward it, and a wide one.
- **`airfog.guests`** (compute): which cells the moving lamps (rockets, flashes) see, by rays, only in the
  cells they reach. A cell new to them asks at once, the others one in four a frame; never more than
  1024 asks (a cell and a guest, three rays, each its own lane: a GPU waits for its slowest lane, so
  rays traced one after another cost their sum).
- **`airfog.light`** (compute): 96 x 54 froxels, the slices growing with the distance. Each takes the
  sky by how open its place is, the room's light, and every named lamp with a forward lobe, so a
  lamp glows more when looked toward. One froxel in four is worked out a frame, one of each
  square of four, the others carry what they had: a third of the cost, where picking them one by
  one saved nothing (the lanes of a group all wait for the busy one). A lamp that flickers takes
  the room's light in the fog with it. The guests' light is never carried over: a blast's glow
  goes when the blast does.
- **The gather** (same pass): along each column the mean light before each slice, weighted by the law, and
  how much thicker than its mean the fog is (its banks: a slow drifting noise, `banks`, `bank_m`,
  `drift`). A material reads those two at its own distance and works the law out itself, so no
  slice shows. One slice more is the sky's: a ray that has been under the sky and then
  crosses rock has left by the sky, and from there on it takes the sky's light, not that of the
  rooms it passes over.
- **Over the sky** (the gather's last slice): the fog lies `overhead_m` (28) deep over the eye, thinner
  with the height, and the sky is seen through as much of it as a ray crosses on its way up: all of
  it at the horizon, where the far walls are lost too, 28 m of it overhead. So walls and sky fade
  into the same light with no edge between them, a thicker fog hides more sky, and in clear air the
  sky is clear. `FlatFog::sky`, the share a level asks for, is the least it gets. Level files ask for none
  or little of it, which is why the sky once stood sharp behind a level full of fog. In the open the
  fog gives back all of the sky's light in the tint's hue (`FogAir::sky_tint`), as bright as the sky is
  shown: with less, the fog before a bright sky dimmed it instead of veiling it.
- **Over a frame** (`kits/bsp/app/material.wgsl`'s `flat_seen`): a third-family map's materials, its
  own sky and its glows are played over the finished frame, and read the same volume. A sky the
  engine draws in its place has the fog on it already, so nothing is laid behind it.
- **The read**: `flat_fog_seen` in `frame.wgsl`, one sample of the volume the fog in areas already
  has (binding 11), so no material gained a texture. With `live` 0 nothing is dispatched.

`tint` (0.6) is the share of the light the fog gives back: a white mist outshines a classic map's
dark walls. The lamps' part goes by the light's own `bright`, so a game that shows its lamps
brighter sets less: Shooter's Edge gives 0.24 in Quake's maps and 0.35 in the later games'
(`client/world/world_living.hpp`), leaning to the hue of the colour the map gave its fog. Where the modern look
runs without the living light (`r_raytrace`, `r_living 0`) the fog is one colour that follows the
light round the eye (`FogLight::eye`), never brighter than the map's own colour, so it is dark in a
dark room; a game's own air (`games_air`) keeps the colour the game gave it. The `living-fog` lab draws one place with one colour, living, twice as thick and with a
rocket in it; `--frames=12` times its passes. At 32 slices in the GPU-less container the fog is
35 ms beside a wall pass of 71 ms at 640 x 360; it does not grow with the picture.

## Fog from the air

`engine/render/mist_fog.hpp` (M51c) is how any world hands what its air says lies at a place
(`wind::mist_at`'s `Mist`, docs/climate.md § Fog) to the frame's fog. `mist_volume` lays a bank of
the mist over a plan box or an ellipse on a floor (a lake's surface, a pool's) or on the ground
under each point: its extinction at the floor the mist's `density`, as deep as its `depth` (4 m
at the least), carved on a 40 m tile by its `noise`, drifting on the wind it is handed. A STEAM
fog is the water's breath, not a bank: thickest on the surface and thinned e^-3 to its top,
carved into small wisps (a tile of twice its depth, 2 to 12 m) that climb at the mist's `rise`.
`mist_valley` lays a radiation or valley fog over a valley's floor as its level sea
(`FrameView::valley`), its top the floor plus the depth. Fall Line's mists (below) are built
through both.

- **Over a lake on Fall Line's map** (`mist_look.hpp`'s `water_mist`): the air on the surface
  asked over open water, with the day's climate the caller hands in. On a spring morning (a day's
  mean of 3 C, the tarn at 4 C) a still, clear dawn lays a radiation fog on the water, 0.020/m and
  7 m deep, while an 8 m/s wind leaves a fog still forming that veils almost nothing; in the
  winter's cold an open tarn steams in any wind (sea smoke). The generator lays no lakes (the
  free ride lays its tarn after it, M24l): the `lake` lab digs a tarn of its own and draws its
  `dawn-still` and `dawn-windy` shots, failing
  when the still dawn's fog changes under 10 % of the picture or the windy one's over 3 %
  (37 % and 1.4 % on seed 38).
- **Over a classic map's pools** (`bsp_fog.hpp`'s `FogRows::air` and `hour`): each pool of water
  and slime asked under the level's evening air at the share of the sky it sees, so a pool far
  warmer than a cold night's air steams in rising wisps, indoors and out, drifting on the wind
  where the sky is open. The `gpu-bsp-fog` lab's `fog-pond` view: the fog fixture's yard pond
  under a classic level's evening (2 C, 9 m/s, low cloud, the pool at 16 C).

## Fall Line's fog

The fog in areas and the valleys' sea are mechanisms; **Fall Line's fog** (M38f) is the map's
own air laying them (`games/fall_line/kits/mountain/app/mist_look.hpp`, `games/fall_line/app/mists.hpp`). The
air is `engine/wind`'s (`climate.hpp`, `mist.hpp`, docs/climate.md); the mountain only says what
its day is and where the fog is asked about.

- **The day** (`air::climate_of`, games/fall_line/kits/mountain/air): a winter's day on the map's face. Its mean falls half a
  degree for every degree of latitude and with the valley's height; the sky's kind sets the
  moisture, the cover and the swing; the map's wind is its wind, and its sun sets its sunrise and
  sunset. A FOG sky is an inversion's day: damp, still air under a clear sky.
- **The sea in the valleys**: the air at the valley's floor, in a hollow as deep as the mountain
  (to 600 m), where the night's cold pool lies. A valley or radiation fog there is the frame's
  `FrameView::valley`, its top at the floor plus the fog's depth, drifting on a fifth of the wind.
- **The ground mist** round the eye and **the cloud on the summit**: the air at the ground under
  the eye and at the summit, each a bank hugging the ground in the froxels where it fogs.
- **The hour**: the sky's (the scene's hour, else the map's), so the fog burns off as the morning
  breaks the cold pool. Seed 38 starts its clear January morning in a sea of fog 200 m deep at
  half past seven, and is clear from half past eight (the `fog` lab's `dawn` scenes).
- **The frame** (`dress_mists`, called before the uniforms): a caller that brings fog of its
  own (`FrameScene::fog`, or a `FrameView::valley` set) draws only its own, so a lab's scene is
  the scene it placed. `r_fog 0` draws no fog at all; `r_fog_quality` 0 to 3 sizes the froxels
  (80 x 45 x 32 up to 240 x 135 x 96; 2, the default, is 160 x 90 x 64).

**Fires and glow** (M38d): Fall Line's frame draws a scene's fires (`FrameScene::flames`, the
"flames" pass after the particles) and, with the lamps on, hands each fire and each glowing fog
volume to its lamps (`app/lamps.hpp`'s `glow_lights`), so a fire lights the snow and the fog
round it. The `fog` lab's `glow` scene is a camp fire under a glowing haze on seed 38 at night:
the fire 1064 cd and the haze 30 cd (deterministic rows in its caption), the snow
round them orange. The eye adapts to the fire, so the floodlit snow nearby reads darker beside
it.

Not yet: the lakes' steam and advection fog (a site's distance to open water), and the woods'
own mist (the forest's shelter keeping a radiation fog longer).

## The scene in a mirror

**Screen-space reflection** (M38c, `engine/render/mirror.hpp`, `render/wgsl/mirror.wgsl`): any
surface asks what it mirrors with one helper, `scene_reflection(rel, r, rough)`, and gets the
colour along its reflected ray and the share that colour counts for.

- **The kept scene**: the pass "mirror.keep" (after the bolts, before TAA-U) copies the frame's
  HDR colour into one RGBA16F texture and writes each pixel's distance from the eye in its alpha
  (0 where the sky is). The NEXT frame binds it at group 0's binding 15 (`frame_group`'s
  `mirror`). One texture and one binding hold both the colour and the depth, so the group's
  sampled textures grow by one, and everything the frame drew is in it: the water, the
  particles, the rain. The frame of lag is not seen at 60 Hz; the march reprojects each step
  into the last frame's view (`prev_view_proj` and the eye's move), so a turning camera mirrors
  the right pixel.
- **How much is kept** (`MirrorKeep`): the pass writes every pixel of the render, so a game asks for
  what the next frame can read: `full` for a true mirror in view or a pool, `half` (a quarter of the
  pixels) when only rough surfaces reflect, `none` when nothing in view does, which costs nothing.
  The next frame binds `mirror_view` of what was kept, so an older picture is never read.
- **The march**: 24 steps from the surface, growing with the distance out to 120 m, then five
  halvings down onto the kept surface; a step behind it by more than its thickness (half a metre,
  more far off) passes behind it. A rough surface takes four taps round the hit, spread by its
  roughness squared; the share fades toward the picture's edges and the march's end, and where
  the ray leaves the picture or meets nothing the caller's own sky stands. Not a Hi-Z march:
  the last frame's distances are read at full size, which costs at most 29 loads a pixel and only
  where a surface asks.
- **Off**: a group bound with the sky's 1 x 1 blank (every lab and test that never keeps the
  scene) mirrors nothing, so no frame changes unless its game keeps the scene; neither does the
  first frame after the targets are made (its kept scene is zeros).
- **The wet ground** (`render/wgsl/wet.wgsl`, included by the materials the rain soaks rather
  than by every draw): `wet_sheen` mirrors the scene where it is wet, sharp in a puddle and
  blurred in the film (roughness 0.6), with the sun's glint only where the sky shows. Fall Line
  keeps the scene (`r_reflections`, on by default); the `precip` lab's `--mirror=0` is the
  before.

- **A classic map's faces** (`r_reflections`, the modern look, either classic game;
  `bsp/app/bsp_draw.hpp`'s `Options::reflections`): the window keeps the scene before the
  weapon in hand, at half its size (whole under `r_raytrace 2`, which polishes the floors), and every SHINY floor (a face turned up past 0.7) mirrors it by Fresnel (4 % head
  on), its gloss and `r_reflections_strength` (0.1 the default, a hint of the room). The gloss is the enhanced textures' baked
  roughness, nothing from 0.45 up and all of it at 0; a face with no roughness map is rough, so
  rough stone and rough metal mirror nothing. The ray bounces off the face's own plane, never the
  relief's bumped normal (which scrambled the picture), and its own march in bsp.wgsl takes a hit
  only within a step and a half behind what the last frame drew, so a beam in front of a wall is
  not mirrored as the wall. Walls do not reflect: at a graze they mirrored the corridor beside them
  as a ghost copy.
- **Wet blood on a floor** (`r_blood`, the beams pass's paint, `render/marks.hpp`): a pool or a
  splash on a face turned up past 0.7 mirrors the kept scene by its gloss (0.95 wet in a pool,
  down to a faint sheen once dried), Fresnel (25 % head on, a wet film's sheen, so a pool seen from
  where a player stands reads as wet) and `r_blood_reflect` (1 the default),
  blurred a little as it dries; only where the faces' reflections are on (`r_reflections`), since
  only then is the scene kept.

- **The room round the eye** (`r_reflections_probe`, off at every quality level, on by hand;
  `render/room_probe.hpp`, `render/wgsl/room_probe.wgsl`, `bsp/app/bsp_views.hpp`'s
  `BspProbe`): the screen holds only what the picture shows, so a floor looked down on mirrored
  nothing of the wall button behind the picture's top, and the reflection vanished as the view
  tilted (M64 B104). The map is drawn into a colour cube round the eye (`bsp.probe`), a 90 degree
  face at a time at 128 texels a side, as a second view (no models, no mirror of its own), and each
  face kept with the distance to what each texel shows in its alpha. Two faces a frame in turn (all
  six the first frame on): every face from the eye of its own frame, at most two frames old, so the
  readers take the eye as the cube's centre and need none of their own. Where the
  screen's march misses, is hidden or fades at the picture's edge, the ray is marched on through
  the cube (20 steps out to 30 m, a hit where the point lies at or past the distance the cube
  keeps that way, four halvings), and the screen's share fades into the cube's: in a classic
  map's shiny faces, in wet blood (in place of its flat sheen) and on the water where a ray's
  image falls off the planar mirror (in place of the room's flat colour). Off, each reader binds a
  blank cube of a texel a face and the march returns nothing, so the pictures are as before. Cost
  (`se-blood --at=button --time=120`, e1m4, 2560x1440, M3 Max): `bsp.probe` 0.35 ms and the
  frame's GPU span +0.20 ms at two faces a frame; all six a frame cost 0.9 ms (+0.73 ms), the
  map's draw calls and vertices six times over rather than its 98 thousand texels.

Not yet: metal and slime in other games' materials (the helper is theirs to call); the figures in
the room's cube (the map alone is drawn into it).

## Glass

**Windows as real panes** (M140; `engine/glass`, `engine/render/glass.hpp`, the `gpu-glass` lab). A level
keeps a window as faces with a small painted picture: see-through ones in a hole, or a picture of a
window on a solid wall. Both are drawn as glass here, over the finished world.

- **The plan** (`glass::plan_glass`): the faces that touch in one plane are a sheet; two sheets back
  to back are one slab as thick as they lie apart; the slab's narrow sides are its rims. A length of
  the outline is free (a break or a cut edge in the air, which catches the light) or framed (set in
  a wall, where dust gathers): the level's own solidity says which (`Solid`).
- **The picture read** (`glass::read_picture`): the painted streaks, blood, wires and emblems are
  taken apart into the glass's tint, coats of paint, what is ground or carved, and dirt. An embossed
  emblem ends at its dark stroke and is cut at a slant all round, so its outline bends the light. A
  painted window's leads are found, and each piece between them gets a lean and a number of its own.
- **Two draws a pane**: one multiplies what lies behind by what the pane lets through, one adds what
  it sends itself. The mirror is Fresnel's for glass (n = 1.52), 1.6 times over (`reflect`) so it reads
  in a dark level. Both surfaces mirror, the far one shifted by the slab's thickness and the slant,
  which doubles a mirrored lamp as thick glass does.
- **What it mirrors: still rooms.** Each window has a stand inside its pane, and the level seen from
  there is kept in a cube with how near each surface is (1/m; `render/room_probe.hpp`'s `still`
  rooms). The cube says what colour a place in the room has; where along a pixel's mirrored ray that
  place lies is asked of the level itself.
- **The level's own edges** (`glass.shape`, `GlassShape`, `set_glass_level`): the level's bare
  triangles, turned over a pane's plane, are drawn from the frame's own eye into a depth picture of
  the frame's size, no colour, and only where the pane is the nearest one (its plane's number in the
  stencil). The depth at a pixel is how far its mirrored ray goes, so a silhouette in a pane is as
  sharp as one in the room, and nothing is searched for. A pane that leans (waves, carving) reads
  the depth beside its pixel, at most three times. A plane sorts the still triangles once, the first
  time it is seen; the parts that move are drawn where they stand. At most eight planes a frame, those
  that fill the most of the view, of at most 127 a level.
- **The sky's faces hide what lies behind them.** A level shows its sky on faces that have rooms
  behind them, which no eye sees. They are handed over apart (`set_glass_level`'s `sky`), drawn after
  the level and mark the stencil's top bit, which ends the ray in the sky. A game's kept rooms must
  hold them as sky too (nearness 0). Left out, the rooms behind the sky show in the pane.
- **The colour there** (`room_shown` in `glass.wgsl`): the place is looked up in the cubes of the
  pane's stands. Along an edge a cube's texels hold one thing or the other, so only those as near as
  the place is count. What no stand sees, behind a pillar or a statue, takes the colour of what is
  seen round the thing: rings of looks, softer the farther out, none with anything nearer in it
  (a softened texel keeps the nearest of what it covers; where it has, the sharp room is asked), and
  what lies far behind the place only where nothing at its own distance is found, so that the sky's
  colour stays off a wall beside it.
- **Where the level is not drawn for a pane** (a slab's rim, a ninth plane in the view, a level never
  handed over) the ray's end is guessed from the cube in four steps (`wall_near`): right on a flat
  wall, loose at its edges. A search along the ray was tried in its place: dearer, and ragged along
  far edges at 1440p all the same, since a texel of the cube is then wider than a pixel.
- **How the rooms are kept**: `GlassSettings::fine` 2 draws a room twice as finely as it is kept, which
  smooths its own edges at no cost while one looks. No second view of its colours is drawn while one looks: a new room takes a face a frame,
  then a face every 12 frames keeps it true to lamps and doors. The screen's own reflections were not
  used: from most places what a window mirrors is behind the player. A level whose sky is a painted
  picture, no brighter than its walls, has it kept brighter (`GlassSettings::sky`), as a real one is.
- **Frosted parts** look the cube's softened levels up, behind the pane and before it: an etched emblem
  glows with the lamp behind it, blurred, with no copy of the frame.
- **Who stands before it** (`GlassMirror`): the kept rooms are empty, so the pane that fills most of the
  view has the figures alone drawn as its mirror image sees them, at half size, and laid over its room
  where they stand nearer than its walls. A see-through draw that the frame shows as shifting dots
  (`shade_dir.w` in `morph.wgsl`) is laid over by its share there, since nothing blends the dots. Each of
  the four texels round a look is asked apart whether it stands before the wall, so nothing hidden
  shows its rim.
- **Painted windows** keep their picture, shine over it piece by piece, and are lit from behind
  (`GlassSettings::behind`) in their own deepened colour.
- **A still room holds only numbers**: the keep pass drops a texel that is no number, since one would be
  softened over half the room and show as black specks in the pane.

Not yet: a pane that moves (a glass door), glass seen through glass in the mirror, light coloured by a
stained window on the floor before it.

## Portal water

**A teleporter's face as standing water** (M143; `engine/water/standing`, `engine/render/portal_water.hpp`,
the `gpu-portal-water` lab). The room behind is seen through it, the room before it and the player are
mirrored on it, and it moves for whoever comes near or goes through. It is not a view of where the
teleporter leads.

- **Planned with the windows** (`glass::Face::portal`): a portal is a sheet of the glass's plan with its own
  kind, so the kept rooms, the level's true mirrored edges and the one mirror's figures (§ Glass) serve it
  as they do a pane, and a level's portals and windows compete for the same few. A slab's two faces are
  one water (`set_portals`).
- **Every portal in view is drawn**, at any distance. The nearest four within `see_m` move; the rest share one
  layer of the fields that lies flat, a single cell each, and still have the view, the mirror and the threads.
- **A round column** (`glass::add_column`, before the plan is handed to `set_glass` and `set_portals`) is the
  same sheet bent round an axis until its two edges meet; its foot and top may differ in width. To the
  kept rooms and the one mirror's figures it is a flat pane through it that turns to the eye each frame
  (`turn_column`), so they need nothing new; the water's own shader bends the grid, and round it the light's
  nets, which do not repeat, are blended over the seam. A shot splashes where it goes in and where it
  comes out.
- **The surface** (`water::StandingWater`, `docs/water.md` § Standing water) is stepped on the CPU for the
  nearest four in view and uploaded as a field of 128 x 128 at most: height, two slopes, and how far the
  water leans in toward the body it holds. The sheet is a grid of the field's own cells pushed out along
  its normal, so arms and splashes are shapes with a silhouette, and depth is written for them.
- **The view through** reads a copy of the picture, made by a compute pass over the portals' rectangle on
  the screen only (`portal.copy`). The ray is bent in at the surface and lands on what is behind at that
  thing's own distance; red, green and blue bend a little apart. A look-up that would land on something
  before the water falls back to the pixel's own.
- **The mirror** is a teleporter's, not a pond's: it gives back a third of the room straight on
  (`PortalLook::mirror`) where bare water gives a fiftieth, and two thirds of whoever stands before it
  (`mirror_who`), who is also looked up by a calmer surface than the walls are, the calmer
  the nearer and the more aslant. So a player sees himself. The rooms, mirrored and seen through, are read
  without part of the short ripples (`n_read`), or a wall seen aslant folds into rings; glints keep them all.
- **Its depth** is false and deeper than the frame (`PortalLook::deep`): twelve steps through a small
  repeating volume of threads (`portal_threads`), carried round one slow whirl. The whirl's coordinates are the
  angle and the logarithm of the distance, so it falls inward for ever and never winds up; whole numbers of
  repeats round the circle leave no seam. A step reads the volume as softly as the steps lie apart along
  the sheet, or threads show once a step in an aslant view.
- **Two nets of light** at two depths slide over each other and brighten what is seen through them.
- **Water that stands out glows at its rims**, which is what draws an arm or a crown in a dark room.
- **Drops** are small lenses, one instanced draw, flying the curve `water::drop_at` gives.
- **A carried lamp** (`GlassLamp::dir`, `cone_cos`, `core`, `reach`) lights the water and the panes only in
  its cone, and with its core it lights them from a hand's breadth about as from 3 m; a flash keeps the
  bare 1/d^2. `glass_lamp_lights` is the same sum on the CPU.
- The water writes picture and depth outright, before the glass and every other see-through draw.
- The threads' light follows the light of the rooms round the portal, down to two fifths in the dark, so
  they do not drown the mirror there.

## Anti-aliasing and resolution

**Temporal anti-aliasing with upscaling (TAA-U)** is the default. Each frame's
projection is jittered on a Halton sequence, a motion-vector target is written in the
depth prepass and the opaque pass, and the resolve pass blends the jittered frame into
a history at output resolution. The history is rejected by clamping it to the current
frame's neighbourhood in YCoCg space, and a reactive mask from particles and the snow's
glitter keeps them from smearing. Rendering at 50–100% of the output size, with this
pass reconstructing the rest, is the largest single lever on GPU time. It also removes
the shimmer of thin branches and glitter, which no amount of MSAA fixes.

The resolve is our own compact pass, written for this pass table. If it falls short of
the look, the open FSR 2 algorithm (MIT licence) is the reference to port, measured
against ours in the lab.

**MetalFX on Apple GPUs** (M105f, `render/metalfx.hpp`) takes the resolve's place where the
GPU has MetalFX's temporal scaler. It runs on the Metal side device, between two submits of
the frame. The first copies the colour into a shared IOSurface and packs the depth (as the
four bytes of its float, since an IOSurface holds no depth format) and the motion beside it.
MetalFX then scales, and the second submit's post pass reads its output. Everywhere else the
resolve stays.

**Frame generation** (`vid_framegen`, M105i, `render/frame_gen.hpp`) shows a made frame between
two drawn ones. MetalFX's interpolator makes it where the GPU has one; the engine's own compute
passes (`render/frame_interp.hpp`) make it on every other GPU, and everywhere with
`vid_framegen 2`; `frame_gen_maker` says which, and so does the window's log line.
The engine's maker throws each drawn frame's depth and motion half-way along the motion into cells
of 2 x 2 pixels, the nearest surface winning. A cell nothing reached takes the surface behind its
neighbours. Each pixel then reads both frames at its place in them: both where both show its
surface (by depth), the one that does where the other hides it, so an edge that uncovers the wall
behind is not doubled. A pixel the 2D painted is told by
which guess fits it better, staying still or moving as the world behind it does, so see-through
text and the crosshair keep their place over a moving wall, and no piece of them is carried along.
It is only as good as the motion target: a
material that writes zero motion turns the made frame into a blend of the two. A software adapter
is refused.

A frame is made only where it pays, which `loop::MadeFrames` (`loop/made_frames.hpp`) decides from
the rates the player gets: the shown rate must pass the game's own by a quarter, and the display's
refresh bounds it, so a game that draws 100 frames a second alone at 120 Hz is left alone. It
reads the rate alone over whole seconds, past the slow frames that follow a change, and starts only
after five such seconds in a row, so a turn or a load does not start it. Once it makes frames it
counts what was shown, stops where that falls short, looks at the rate alone again soon after a
start, and waits longer before each new try.
`take_line` is its log line (shown, drawn and made a second, the display's refresh, the rate
alone); `always` makes them wherever they can be shown, for pictures and for comparing makers.

**DLSS on NVIDIA GPUs** (M105k, `render/vendor_upscale.hpp`) takes the same place, the same way,
on the Vulkan side device: the colour copied into a shared RGBA16F image, the depth (reversed-z,
told to DLSS) into a shared R32F image and the motion into an RG16F one, DLSS writing its output
into a shared RGBA16F storage image the post pass reads. NVIDIA's SDK is object code under a
licence that keeps it out of the tree and out of any GPL build, so it is fetched at configure time
only when the builder asks (`-DGE_DLSS=ON`, `cmake/VendorUpscalers.cmake`), built into its own
library (`ge_vendor_upscale`) that only an MPL program may link, and registered with the side
device as a plug-in (`gpu/native/vendor_upscaler.hpp`). A program without it, a GPU it does not run
on, or a driver without shared semaphores keeps the resolve, and setting it up says why.

**On Windows** the same frame runs on the Direct3D 12 side device (`render::VendorSide` is
`gpu::D3D12Side` there): the shared images are textures in a shared heap Dawn opens by their DXGI
handles, and `D3D12Side::upscale` moves the inputs to the non-pixel-shader read state and the
output to unordered access around the vendor's commands. DLSS has a Direct3D 12 half
(`gpu/vendor/dlss_d3d12.cpp`, sharing its project id, sizes and words with the Vulkan half in
`dlss_words.hpp`), and **Intel's XeSS** (`-DGE_XESS=ON`, Windows only, `gpu/vendor/xess_d3d12.cpp`)
plugs in beside it under the same rules: fetched at a pinned commit, never in the tree, MPL
programs only. XeSS is set up for one output size and a quality mode whose range of input sizes
holds the render size (its AA mode at the same size), set up again when the sizes change, and
meters the exposure itself. Neither runs in CI (no Windows GPU); the side device's half is held by
a stand-in vendor in `gpu_d3d12_side_upscale_test` where Dawn draws with Direct3D 12.

**As built (M7c)** (`render/taa.hpp`): the jitter is the Halton (2, 3) cycle, centred, of
8 points at full size and `ceil(8 / scale²)` (at most 32) below it, applied to the projection
as a sub-pixel shift (`fill_uniforms`'s `jitter_px`). The resolve is one compute pass at the
output's size. **Every colour in it is mixed as a display shows it** (`shown` in `taa.wgsl`:
exposed by `frame.wgsl`'s `exposure`, then its peak bent below 1 past 0.76, as post's shoulder
does) and unbent only when it is stored. Mixed as light, a pixel with a sliver of a lamp several
times past white in it is all lamp, so the lamp's edge keeps its stair steps however many samples
cross it, and moving, it grows into its dark frame a little every frame. Each output pixel
reconstructs the frame from the 3 × 3 render pixels nearest it, each weighed by a Gaussian of its
sample's distance with the jitter undone; it takes the motion at the nearest depth of the 3 × 3,
samples the history Catmull-Rom (five bilinear taps; where the 3 × 3 shows something bright enough
to be bent, the 4 × 4 pixels round the place without their corners, each loaded and bent before it
is mixed, which a filtered tap cannot do, and held to what the nearest four show: twelve loads for
every moving pixel cost the M3 Max 0.8 ms a frame at 3456 × 2168) and clips it into the YCoCg box of mean ± 1.25 σ; it blends 10 % of the new frame,
more where the reactive mask asks, all of it off the screen or after a reset, and while the
history is young a plain running mean, so a still converges in one cycle. Two histories
ping-pong; post reads the one written. On a cut the game calls `reset_taa` and drops its
`FrameHistory` (`fall_line::app::cut`). The `gpu-bright-edges` lab holds the edges of a lamp three
times past white behind dark bars against 64 draws averaged, still and sliding, at full and half
size: under 1 % of the pixels an edge crosses are steps in either temporal way (mixed as light it
was 7 to 39 % for the Gaussian, 34 to 66 % for the Lanczos window). The `taa` lab flies a camera and measures the moving
frame against the converged still (on seed 38's vista at 40 m/s turning 20°/s: 0.45 levels
mean, 0.9 % of pixels off by more than 8, thin lines along moving ridges) and a single
jittered frame against it (0.78 levels, 2.3 %). At 50 % scale the `world` lab's views are
hard to tell from full size by eye; what each scale costs on a real GPU waits for `profile`.

**Shooter's Edge** draws at the window's size and smooths the modern look's edges over time by
default (`r_scale_smooth 1`, `look::resolves`); the classic look has no temporal pass there. Its `r_scale`
(`games/shooters_edge/classic/app/look.hpp`) draws the 3D picture at 1, 0.5 or 0.25 of the window a side
(any other value at the nearest of them by ratio, `render_step`): whole ratios only, so every
drawn pixel covers a whole square of the window's (2x2, 4x4). The HUD is drawn after, at the
window's size. The picture reaches the window through TAA-U's resolve, before the bloom and
post, in one of five ways (`r_scale_smooth`):

- **Crisp squares** (0): `TaaSettings::blocks`. Each window pixel takes the drawn
  pixel it lies in, as it is: no jitter, no history, no filter. The cheapest upscale, and the
  pixels stay as sharp as the classic games' own low resolutions, stair-steps and all.
- **Smoothed** (1, the default): the jittered TAA-U, then the post pass sharpens the result by its contrast
  (the CAS, `r_scale_sharpen`, 0.5 by default). The sharpen is compiled into the post pass
  always and its strength set live, 0 otherwise, where the post pass skips it.

- **Sharpened along its edges** (2, M105d): `TaaSettings::edge`. Each window pixel is made from
  the 12 drawn pixels round it by the edge-adaptive spatial upscale of the published FSR 1
  algorithm (MIT; `render/wgsl/easu.wgsl`): a lobe stretched along the local edge, clamped to the
  nearest four's range, read through a reversible tone so a highlight does not ring. No jitter
  and no history, so nothing smears and it costs one pass; then the same contrast-adaptive
  sharpen as 1. Every adapter runs it, the software one included.
- **Rebuilt over time with fine detail held** (3, M105e): `TaaSettings::temporal_fsr`, the
  jittered TAA-U with the open FSR 2 algorithm's ideas (MIT) in its resolve: each window pixel
  reconstructed from the 3x3 by a Lanczos-2 lobe and clamped to their range (no ringing; at full
  size the lobe is a little wider, `kFullSize`, for a jitter cycle holds the picture there by itself
  and the sharpening after a sharper one carves a bright edge back into steps); a
  depth history beside the colour (R32Float, ping-ponged) whose farthest depth over five pixels
  there (each the nearest of its own 3x3) tells an uncovered surface, where the colour history is dropped; thin bright features
  (contrast over 1.6 against the 3x3) locked in the history's alpha so the clamp spares them,
  fading by 0.85 a frame and broken where the depth says the surface changed; and the new frame's
  share scaled by the nearest sample's weight. A still settles in a few frames like TAA-U's, and
  the fine detail it keeps measured 15 to 21 % above TAA-U's on Quake's e1m1 at half size, and 16
  to 22 % at full size.
- **Rebuilt by MetalFX** (4, M105f): on Apple's GPUs, the jittered frame handed to MetalFX's
  temporal scaler in the resolve's place (`render/metalfx.hpp`): the inputs packed in the frame's
  encoder, that encoder submitted, the scale run on the Metal side device, and the rest of the
  frame (bloom, post, the 2D) in a second encoder reading `metalfx_output`. The side device and its
  pack are made at the load wherever it can run; where it cannot (no Metal, no temporal scaler,
  sizes refused) the console says why once and 4 runs as 3.

The resolve's pipeline is made at the load, so all five settings change live (the targets are made
again for r_scale; the history starts over for r_scale_smooth). A view that moves more than 3 m
between two frames (a teleport, a respawn, a demo's jump) is a cut: the history starts over
(`client/world/world_draw.cpp`). At r_scale 1 the ways 1, 3 and 4 run in
the modern look, for the edges alone (`r_quality` from 8, 3 at 10: the finer walls); 0 and 2 leave
the picture as it was drawn, byte for byte.

**4× MSAA with no temporal pass** is the fallback for the lowest tier, where a phone's
tile memory resolves MSAA almost for free.

## Post

One full-screen fragment pass reads the resolved HDR frame and writes the swapchain image
(a fragment pass, not a compute one: a compute shader may not store to the surface's
`BGRA8Unorm` without an optional feature, and a tile GPU keeps a full-screen fragment pass
in tile memory):

- exposure from the sky's brightness, not from a histogram, so it never pumps outdoors; the
  eye's adaptation (M43) opens it where the world is darker than the sky lights it;
- bloom from a half-resolution mip chain (dual-filter down and up), cheap and stable;
- the colour grade as a 32³ 3D lookup table the game bakes from its look (Shooter's Edge's
  classic look bakes one that pulls every colour to the nearest of its palette's 256);
- the screen's blend (`set_post_blend`): the whole picture mixed toward one colour after the
  grade, a game's hurt flash or the liquid round the eye, a uniform the game sets each frame;
- the arrival (`set_post_warp`, `arrival_warp`): the view's edges touched for 0.3 s while the
  player arrives (a spawn, a teleport's far end): outside a clear disc that holds the middle from
  the first frame, streaked toward the middle, washed out and tinted, the disc growing past the
  corners with a faint rim; no flash and no pull, so the aim is never covered or moved; a
  uniform too, its share 0 one uniform branch;
- tone mapping, a blue-noise dither against banding, and the output transfer function.
- **HDR and EDR output** (`set_post_hdr`, `vid_hdr`, M105b): on a 16-bit float swap chain the
  pass writes linear light at the display's SDR white instead of the encoded 8-bit picture. The
  tone curve's shoulder reaches the display's headroom over white (the same curve with its white
  moved), the grade reads the part under white, and the highlights keep their colour scaled past
  it; no dither (the float target has no bands to hide). The classic look is set with a headroom
  of 1, so it shows the SDR picture at the display's white. The 2D pass decodes its colours to
  linear at the same white (`UiPass::hdr_white`), and a screenshot of an HDR frame reads back as
  the SDR picture (`Target::hdr_white`). The display's white and headroom come from the platform
  each frame (`platform::hdr_display`: they move with the window and a Mac's brightness).

**As built (M7a)** (`render/post.hpp`): the exposure maps a white Lambertian surface under
the sun and the sky (read from the sky's light) to 0.78; the tone curve is the Khronos PBR
neutral operator (linear to 0.76, a smooth shoulder above, so snow keeps its colour); the
dither is interleaved gradient noise until the blue-noise texture lands; the sRGB encoding
is an `override` constant off for an `*Srgb` output. Two more constants: `toe` (on by default)
keeps the operator's toe, which takes a dark colour's least channel toward black; a world of
painted-dark textures (the classic games') turns it off, since it took their greys and blues to
brown. `display` (0 by default) shows a picture worked out in the display's values (a classic
game's look: the painted colour times its light) with no exposure and no tone: the colour over a
white face's luminance times the scale its passes wrote at, clipped at white.

**As built (M7d3)** (`render/bloom.hpp`, `render/post.hpp`). **Bloom** is a compute pass
(`bloom`) over a chain of half-size `RGBA16Float` mips of what the post pass reads (six levels
in Fall Line: half the output's size down to a 64th). Down, each level is the 13-tap filter of
the one above (four overlapping 2 × 2 boxes and a centre one, each a bilinear read); the first
level weighs each box by 1 / (1 + its brightness), so a lone glint cannot flicker into a blob.
Up, each level adds the level below through a 3 × 3 tent to its own down level, and alpha
counts the levels summed. The post pass mixes `strength` of the average in (Fall Line: 0.04):
nothing is thresholded, so the mix conserves energy (a flat field keeps its value; the test
holds it to one 8-bit level) and only what is much brighter than its surroundings visibly
glows. **The grade** is a 32³ `RGBA16Float` lookup table read trilinearly at the tone-mapped,
sRGB-encoded colour, so its steps are spent where the eye judges colour; it starts as the
identity, and the game bakes its own (`fall_line::app::bake_grade`: a little contrast
through the middle tones with the ends held, cooler shadows, warmer highlights, 5 % more
saturation). On the software adapter at 1280 × 720 the bloom costs about 11 ms and the post
pass 7 ms (the `profile` lab); the bloom's cost on a real GPU waits for the Mac's numbers.

**As built (M35a, M35b): the lens and the film** (`render/post.hpp`, `render/lens.hpp`,
`render/grade.hpp`; the `post` lab). The effects a modern game ships, each a switch and a
strength, and each chosen to cost nothing when it is off and almost nothing when it is on:

- **Folded into the post pass, no pass of their own:** contrast-adaptive sharpening (the four
  neighbours' headroom scales the negative lobe, so a flat area sharpens most and an edge already
  at full contrast barely: it undoes TAA-U's softness without halos), the lens's lateral colour
  (two extra bilinear taps), the vignette and the film grain (arithmetic), and the lens dirt (a
  small procedural picture made once at load, lit only by the glow past white and the lens pass,
  so it shows round the sun and never over the snow). Each is an `override` switch, so a game
  that leaves one at 0 compiles it out; the strengths are a 32-byte uniform (`set_post_look`).
- **Baked into the grade's table, free:** contrast (an S-curve about middle grey, the ends held),
  saturation and a white balance (temperature, tint) in linear light keeping the luminance, and
  gamma (`apply_grade_knobs` after the game's own grade).
  A menu is drawn after this pass, so a colour it shows is not graded; where it must look as the
  game would (the brightness test picture, `ui/brightness.hpp`), it takes the colour through the
  same table by `grade_through`. The 2D pass then puts it where the post pass would, on an HDR
  target too (`tests/render_post_test.cpp`).
- **One quarter-size compute pass, `lens`, after the bloom:** the sun streaming through what
  stands in front of it (a 32-step radial march toward the sun's place over the open sky round it,
  read off the depth target, started at the first step inside the sun's radius so a far texel
  costs nothing) and the sun's flare (six analytic ghosts and a ring on the line through the
  middle, scaled by how much of the sun is open sky). It reads only the post pass's input and the
  depth, so it needs no bloom; the post pass adds it in one tap. The sky's own shafts (the cloud's
  shadow across the air, § Sky) stay the sky pass's; these are the screen's half, from trunks,
  crowns, ridges and figures, and the two stack.

**As built (M35c): motion blur** (`render/motion_blur.hpp`, the gather in `post.wgsl`; the
`post` lab's `moving` and `motionblur` variants). The picture is smeared along the motion target
the opaque passes already write (the camera's and each thing's own motion), for the shutter's
share of a frame (`PostLook::motion_blur`; 0.5 is a film camera's 180-degree shutter), each streak
at most 4 % of the picture's height:

- **Two small dispatches before post, `motion_blur.tiles`:** the fastest motion of each 16 x 16
  tile (and the slowest's length), one lane a tile reading its texels in turn, then the fastest
  and slowest over each tile's 3 x 3 neighbours, so a fast thing's blur reaches into the still
  tiles round it. A first cut reduced each tile in shared memory, a workgroup a tile; its eight
  barriers cost 30.7 ms at 1280 x 720 on the software rasterizer, and one lane a tile 3.7 ms.
- **The gather, folded into post:** a pixel whose neighbourhood moves under half a pixel costs one
  load. Where the slowest motion round it is at least half the fastest (the camera turning over
  open snow: nothing to keep sharp), the fast path averages 3 to 6 bilinear taps along the streak
  (one every four pixels) and reads nothing else. Elsewhere each tap also reads its motion and
  depth and is weighted by whether its own streak reaches the pixel and which of the two stands in
  front (a scatter-as-gather reconstruction), so a figure the camera follows stays sharp against
  the streaming slope and the slope does not smear over it. The taps' offsets are a fixed
  screen-space noise, so their gaps break up instead of banding.
- **Cost** at 1280 x 720 on the software rasterizer, the eye moving at 21 m/s and turning: the
  tiles 3.7 ms and the post pass 16.1 → 27.7 ms; the first cut with eight taps and no fast path
  was +26 ms on the post pass at 960 x 540. It is the dearest of the lens and film, so Fall Line
  keeps it off (`r_motionblur 0`) and offers 0.5.

**As built (M35e): ambient occlusion** (`render/ao.hpp`, `sky_seen` in `wgsl/frame.wgsl`; the
`post` lab's `ao` variant and the `world` lab's `--cfg="r_ao …"`). How much of the sky each
surface sees, worked out from the depth alone and taken off the sky's light only (the sun keeps its
shadow maps), so the snow darkens at a trunk's foot, under the crowns' skirts and round a skier's
boots, and a figure stands on the snow instead of floating over it:

- **One half-size compute pass, `ao`, after the depth prepass:** each texel stands for one of the
  four render pixels under it (a different one each frame), rebuilds its point and its normal from
  the depth, and searches 2 slices through the view ray, 4 steps out each way, within a radius in
  metres (`r_ao_radius`, 1.5): the highest thing on each side is that side's horizon and the
  cosine-weighted arc between them is the sky the surface sees (a ground-truth horizon search). The
  slices turn and the steps shift by a noise of the texel and the frame that any 3 x 3 texels
  hold evenly, and the pass's second dispatch takes each texel's mean over the 3 x 3 round it whose
  depth is like its own. Without it TAA-U alone left the shade under a moving skier speckled: the
  history it would average is the one it rejects where a figure moves. A texel whose radius spans under two pixels (the
  far ground) stops after its first load; the few hundredths of occlusion open ground reads off
  the depth's own steps are dropped, so a flat slope is as lit as with the pass off.
- **The depth chain** (`ao_depth.wgsl`, the pass's first dispatches): each half-size texel's
  nearest surface as a scale of the near plane's point under its centre, then the same at a
  quarter and an eighth of the size, each texel the nearest of the four under it. A step under 4
  pixels reads the render-size depth; a longer one reads the level whose texel is at most half its
  stride, and rebuilds its point as that scale times the near plane's point, which is affine in
  the pixel (three matrix products a texel instead of one a step). On the Mac at 2560 x 1440 the
  search read the full depth up to 80 pixels apart and cost 0.61-0.66 ms at quality 10, a cache
  miss a load; the classic maps at quality 10 look the same through it (49-56 dB on dm2).
- **Read in the lit passes** (`sky_seen`, the frame group's binding 10): the four half-size texels
  round the pixel, each weighted by how near it is and how like the pixel's own its depth is, so
  one surface's shade does not bleed onto the one behind it. With the pass off the frame group
  binds the sky's blank and `sky_seen` is one dimension query.
- **Cost** at 1280 x 720 on the software rasterizer: the pass 22.6 ms (the search about 14.5, the
  smoothing 8) against the post pass's 16, about 4 % of the frame; one slice instead of two saved
  only a tenth of the search, so two it is. Fall
  Line keeps it on at 0.6 (`r_ao`): the snow's bounce fills the creases in life, so the full
  strength reads too dark.
- **Applied after the fact** (`encode_ao_apply`, pass `ao.apply`, `ao_apply.wgsl`; M41w): a
  renderer with no depth prepass (the classic maps', `kits/bsp`, drawing colour and depth in
  one pass) runs `ao` after its opaque passes (the map and its models) and then multiplies the
  colour drawn by the sky each pixel sees, read as `sky_seen` reads it; a pixel with no depth (the
  sky, drawn after) is left alone. Where a game's own figures are drawn by its materials
  (`encode_over`), what is solid of those goes first (`OverTurn::solids`), the rest after the sky. It
  darkens all of a pixel's light, which suits a world lit by its lightmaps, whose light is all
  bounced. Shooter's Edge's modern look runs it under `r_ao` (`r_ao_strength` 0.8, `r_ao_radius` 48
  units) where the living light is off; with it on, the figures' shade on the ground has its place
  (`ground_shades.hpp`). Cost on Quake's demo1 at 960 x 540 on the
  software rasterizer: `ao` 12.7 ms and `ao.apply` 3.8 ms; the timedemo's price for the switch
  20.2 ms of a 365 ms median frame (about 5.5 %, the run's noise 7.6 ms).

**As built (M35d): depth of field** (`render/dof.hpp`, `defocused` in `post.wgsl`; the `post`
lab's `dof` variant and the `world` lab's `--cfg="r_dof …"`). The picture blurred away from a
focus the game names, for a replay's lens or a photograph rather than for play:

- **The blur circle** (`wgsl/dof_coc.wgsl`, one copy for both passes) grows with
  |1 - focus / distance|, as a lens's does: the far field tends to the widest circle
  (`DofSettings::strength` x 1.5 % of the picture's height), the near field reaches it a little in
  front of the focus, and `sharp` (0.15) of the way either side of the focus stays sharp.
- **One half-size compute pass, `dof`, after the lens pass:** 16 taps of the post pass's input
  over a disc as wide as the widest circle, turned per texel, each counted as far as its own
  circle reaches the texel; a tap behind the texel counts no further than the texel's own circle,
  so the blurred background never takes a sharp subject's edge. A texel in focus skips the gather.
- **The mix, folded into post:** each pixel reads its own circle off the full-size depth and
  takes the gather in by it (fully past a pixel and a half), so the subject's edge is as sharp as
  its pixels. The near field's spread over the focus, which a scatter would draw, is left out: a
  blurred near thing keeps a hard edge against a sharp one behind it.
- **The focus** is live (`set_dof`, `set_post_focus`): Fall Line's `r_dof_focus`, or with 0 how far
  the camera's subject is (`camera/subject.hpp`'s `framed_point`), every frame.
- **Cost** at 1280 x 720 on the software rasterizer, into the sun focused 30 m out at full
  strength: the pass 26 ms and the post pass 15.5 → 18.6 ms. Fall Line keeps it off
  (`r_dof 0`): in play the whole picture is the road ahead.

Considered and not taken: a screen-space "god rays" occlusion pre-pass (the depth target already
says what is sky), image-based ghosts off the bloom chain (its Karis-weighted first level flattens
the sun on purpose, so the ghosts came out dim and blotchy; the sun's own analytic flare is sharper
and cheaper), a starburst (reads as a filter, not a lens) and anamorphic streaks (a film look the
game does not want). Fall Line keeps the sharpening (0.3), the vignette (0.25) and the rays (0.5)
on and the flare, fringes, grain and dirt off: those read as an effect rather than as the picture.

**As built (M43)** (`render/eye.hpp`). **The eye's adaptation** leaves the sky's exposure as
the eye AT REST, so the snow under the sky still never pumps, and opens the eye past it only
where the picture is darker than the sky lights it: a hall, a cave, the woods at dusk. A compute
pass (`eye`, after bloom) meters the post pass's input on a 128 × 72 grid of bilinear taps at
the sky's exposure into a 64-bin log2 histogram (a quarter stop a bin, the middle of the picture
weighed four times the corners), then one workgroup averages the bins between 40 % and 90 % of
the weight, takes the stops that average sits under the key (0.18) beyond a band of one stop,
scales them by the strength (0.85) and clamps them to 0..4 stops, and steps the eye toward
them with a half-life of 2.5 s opening and 0.35 s closing (the eye closes to light fast and
opens to the dark slowly). The eye is kept on the GPU in the fifth row of the sky's light buffer
(`SkyLight.eye`), which every pass already binds, so the post pass, TAA-U's weights, the
clouds' white and the moon as seen read the same exposure with no new binding and no readback.
The opened stops dim the white the eye adapts to (`exposure_at`), so the night's partial
adaptation under 14 lx still holds in the dark. A zeroed buffer is the eye at rest: a frame that
never runs the pass keeps its bits. The `gpu-eye` lab walks out of a 40 m stone corridor into a
noon and back into the dark.

Linear light is used throughout, and the conversion happens here, once.

## The 2D pass

Menus, the HUD and the console are drawn by the 2D layer (`engine/ui`, `docs/architecture.md`):
an immediate-mode draw list of rounded boxes and text runs, which a CPU raster pictures headless.
The GPU draws the same list in one pass after post, blended over the display image.

**As built (M22b)** (`render/ui_pass.hpp`, `ui_pass.wgsl`):

- **One instanced draw.** Each box is one quad, and its rounded rectangle's signed distance,
  paint (solid, or a linear or radial gradient of up to eight stops), image and border are
  worked out in the fragment shader. Each glyph is one quad that reads a glyph atlas. Every
  instance is in one storage buffer and every paint in another. The draw splits only where a
  box's image changes, because each image has its own small bind group. A menu page is one draw.
- **The glyph atlas** is a 1024² `R8Unorm` texture packed in shelves. A glyph's mask is copied
  in the first time a list draws it, and kept under the font's cached mask. A full atlas is
  emptied and refilled from the list being prepared.
- **Images** are uploaded the first time a box names them. A texture the GPU already has, such
  as the live frame under a menu, is bound to a key with `ui_texture`.
- **The CPU raster's pixels.** The pass uses the same signed distance and coverage at the
  pixel's centre, the same clip rule, and text set by the same `ui::place_glyphs` from the same
  masks. It samples images bilinearly at the same texel centres. It blends straight
  sRGB-encoded colours, folding a fill and its border into one premultiplied colour, so the
  output must be a UNORM target: an `*Srgb` one would blend in linear light. Gradients get half
  a level of dither against banding.
- **Measured.** The `menu-gpu` lab holds every page of the `menu` lab to the raster: on lavapipe,
  none is more than 3 levels off at any pixel. Preparing a 1280 × 720 page costs about 1.7 ms of
  CPU, and the software adapter draws it in 19 ms. The real GPU's cost waits for the Mac.
- **In Fall Line's frame (M21d)** it is the pass table's last row, `ui` (reads and writes
  `final`), drawn when the frame's scene hands it a list (`FrameScene::overlay`): the window
  hands it the console's every frame. With no list, the row runs empty and keeps its timing row.

**Shapes (M22e).** A HUD's instruments need more than boxes, so the draw list has five kinds of
command, every one a quad in the same instanced draw with its own signed distance:

- **Boxes turn and nine-slice.** A box turns by `rotation` (radians, clockwise) about `pivot`
  (box-local pixels, the centre by default): the quad is the turned box's bounds, and the
  fragment shader moves the pixel back into the box's own frame before the rounded rectangle,
  the paint and the image are worked out, so a needle is a box turned about its foot and a map is
  an image turned under a heading. A nine-sliced box maps each band of the box (`slice_to`) to its
  band of the image (`slice`): the corners keep their pixels at any size, the edges and the
  middle stretch.
- **Lines** are capsules of a width between two points; a polyline is a line a segment.
- **Arcs** are bands of a width round a centre, from one angle to another (0 at twelve o'clock,
  clockwise), with flat or round ends: the distance is to the ring inside the sweep and to the
  ends outside it. A gradient over an arc is in the arc's box, so a dial's band grades from one
  end to the other.
- **Convex polygons** of up to 16 points, in either winding: the distance is the largest of the
  edges' distances, the edges' outward normals worked out once on the CPU and read from a third
  storage buffer.

Every angle's sine and cosine is worked out once a command on the CPU with the engine's libm,
so the raster and the GPU read the same numbers. On lavapipe the `menu-gpu` lab's instrument
panel is within 8 levels of the raster everywhere but one pixel a picture, at the needle's
point, where an acute vertex's coverage swings on the last bit of a float.

**Layer modes (M22f).** A menu built in layers (a film playing, a darkening sheet over it, a
pulsing glow, scan lines) needs more than "over" and "add", so a box has ten blend modes
(`ui::Blend`): over, add, plus (added, its alpha ignored), premultiplied, replace, darken (only
its alpha darkens), multiply, multiply_inverse, modulate2x (mid grey keeps, lighter brightens)
and screen. `ui::blend_from_factors` names the mode a classic (source factor, destination factor)
pair is, so a game reading a shader script's blend function draws it as a mode. Each mode is exact
under partial coverage, which a fixed-function blend of an antialiased edge is not by itself: the
fragment folds coverage, opacity and alpha into what one of FOUR blend states turns into the mode
(over and its five relatives on the pass's own (one, one minus source alpha); the multiplies on
(zero, source colour), D times a factor faded toward 1; modulate2x on (destination colour,
source colour), which doubles half its factor; screen on (one minus destination colour, one)).
So the pass has four pipelines, made at load, and a list switches between them only where a
mode needs another state: one more draw a switch, nothing per pixel. A pulse is the caller's
own: the list is rebuilt every frame, so a box's fill and opacity are whatever this frame's
clock makes them. A box's image may also TILE (`Box::tile`): it repeats past `uv` instead of
stretching its edge, sampled with wrapped neighbours (`ui::sample_wrap`), so a scan-line sheet
two pixels tall covers a screen and scrolls by moving `uv`. The CPU raster draws every mode the
same way (`ui::blend_layer`), and tests/render_ui_pass_test.cpp holds each mode, a tiled sheet
multiplied over a picture and the pipeline switches against it.

## Figures through walls

A watcher's aid (`render/xray.hpp`, `xray.wgsl`; M57n): the parts of chosen figures the world
hides, drawn over the finished picture as a thin outline round their silhouette, as the wireframe
of their triangles, or both, in one colour. A game decides who may see it: Shooter's Edge draws it
on TV, in a recording and from a spectator's seat (`demo_xray`), never for a player in a live
match.

- **The bodies.** A game hands each figure as world triangles (the soup its moving shadows take)
  and a run of them a body. A body whose middle lies past the range is left out, the nearest kept
  first up to the pass's room (65536 triangles), so a long view draws the few that matter.
- **Hidden.** A fragment is hidden where the scene's depth, the nearest of the 3x3 texels under
  it, lies nearer by more than 2 % of its distance and 5 cm. The scene's depth is the frame's
  (reversed-z, infinite far) at the render size, or a picture's that keeps a far plane (a 46 map's
  classic picture); each output pixel reads the texel under it, so the pass runs after the upscale.
- **The mask.** Every body drawn into an R8 target the output's size, the larger mark kept:
  hidden 0.5, seen 1. A pixel where any part of a figure shows is seen, so a figure in the open
  draws nothing, its back faces neither.
- **The outline.** A pixel outside every figure with a hidden-only pixel among its eight
  neighbours takes the colour: a line one pixel wide round the hidden part, none where the hidden
  part meets a seen one.
- **The wireframe.** Each triangle's edges as lines, drawn where hidden and where no figure shows.
- **The order.** After post, over the output and into the view's rectangle, under the 2D pass; the
  colour is sRGB-encoded and blended by its alpha. Two passes, `xray.mask` and `xray`, both empty
  when nothing is asked.

## Particles and figures

- **Particles are simulated in compute** in fixed pools: emission appends to a ring, the
  simulation integrates and kills, and a compaction step writes the indirect draw count.
  They are drawn as camera-facing quads, softened against the depth buffer. Sorting is
  avoided by blend choice where possible; where a pool needs it, a bitonic sort in
  compute orders it.

A pool over no ground (the second `create_particles`: a world of brushes or rooms) gets
stand-ins for the terrain's heights and horizon, so nothing lands and the sun is not shaded by a
horizon.

**As built (M8d1).** `engine/render/particles.hpp` is one pool of 16384 slots of 112 bytes, a
ring: the game hands each frame's births (`emit_particles`) and `prepare_particles` writes
them into the next slots, so a full pool lets its oldest go first. There is no compaction or
indirect count yet: `particles.sim` (one thread a slot) skips a dead slot, and `particles`
draws one quad a slot with a dead one folded away in the vertex stage. The draw covers only
the ring's live window: each slot's death is known when it is written (the sim only ages a
particle or ends it early), so the window's tail steps past the slots whose time has come and
a quiet pool draws a few quads, not 16384 (in slot order, two draws where the window wraps,
so the unsorted blend lands as before). The sim steps that same window and nothing else, and a
pool with nothing alive runs no sim at all. The flight is gravity
times the particle's `fall` (1 a grain, about a tenth a fine that drifts), an exponential drag
toward the still air, and the ground off the terrain's heights: a grain coming down on the
snow is gone, a fine one settles and fades, and one under the snow and rising flies on (a ski
sinks into soft snow, and what it throws starts there). `step_particle` is the flight's CPU
twin, and `tests/render_particles_test.cpp` holds the pass to it. A particle is drawn as a
streak along its motion over `streak` s (a camera's shutter sees spray as strokes), thinned by
its length, faded in and out over its life, softened over `soft_m` against the depth, lit as
the instances are (the sun past the horizon and the shadow maps, the sky) with a forward lobe
toward the sun, hazed, blended premultiplied and unsorted, and it writes the motion target's
reactive channel so TAA does not smear it. What fills the pool is the game's: Fall Line
throws each racer's spray (`games/fall_line/kits/skier/app/spray.hpp`) over the time between two frames'
`time_s`. On the software adapter the pass pair costs about 0.6 + 0.13 ms (the `profile`
lab), the flight of all 16384 slots the larger half.

**Colour, growth and shining (M47c).** A slot is 80 bytes: `tint` is the colour its albedo reflects
(blood red, dust tan; white for snow, the default), and `grow` the metres across it gains a second,
thinning by its width as it spreads (a puff of smoke that widens behind a rocket). A particle with
a negative `kelvin` SHINES instead of being lit: an unlit speck of its tint at -kelvin times the
light of a white surface the picture is keyed to (`frame.wgsl`'s `white_luminance`, so 1 reads as
a fullbright texel of that colour at any exposure), its colour drifting toward the grey `albedo`
by e every `cool_s`. That is how a game draws a classic palette speck (an ember's yellow going to
brown, a trail's orange going to grey), and how a game lights smoke by its own light where the
sun does not reach (Shooter's Edge pre-lights each puff by the lightmap under it). A particle may carry a
FLOOR of its own (`floor_y`, world y) for a world the pool has no ground for: coming down on it, it
hops back up at `bounce` of its speed while it falls faster than `kFloorRest`, else it lies there
and fades (a chip knocked off a wall hops on the floor below). It hops twice at most, a third of
them three times (`max_hops`, off the particle's own size and life), then lies where it came down,
off its own floor and off a drawn surface alike. A slot is 112 bytes; a speck may carry a steady acceleration of its own (`accel`, m/s²) on top of gravity's share, as Quake II's boss teleport swirl pulls its specks back in and up.

**What was drawn (M47c).** A pool made with `ParticleSettings::collide` lets what falls (a grain,
a spark, debris) meet whatever the last frame drew, in a world of brushes or models with no
heightfield. The sim runs before the frame is drawn, so the depth target still holds the last
frame's, and `prepare_particles` (its view overload) keeps the camera that drew it. A particle
that has gone behind the drawn surface there by less than kSurfaceSkin plus a step's travel is put
back on the face, and its speed into the face is turned back at its `bounce` (kSurfaceBounce
without one). Too slow for a hop, it lies on a floor and fades, or slides down a wall. The face's
normal is rebuilt from the depth beside it, the nearer side each way. Nothing nearer the eye than
0.8 m is met, because the held weapon is drawn into the same depth. Only what the last frame saw
can be met: a spark flung out of the view or behind the eye flies on, so a game also gives it a
floor (Shooter's Edge: the floor under the blast, traced through the world and its brush
entities). `collide_particle` is the bounce's CPU twin (`tests/render_particles_test.cpp`).
`se-weapon-fx`'s `<look>.<launcher>-sunk` counts what still fell through.

**As built (M8d2).** The drag pulls a particle toward the AIR, not still air: the frame hands the
pool the map's wind at the view's time (`games/fall_line/kits/mountain/air/air.hpp`), so a powder cloud (the
spray's big thin puffs, hanging three to five seconds) drifts off downwind. THE FALLING SNOW is
`engine/render/precip.hpp` (named `snowfall` until M36 brought the rain into it): 24576 flakes
in a 36 m cube centred on the eye, no births and no deaths. `precip.sim` moves each at the wind
plus its own fall (0.6 to 1.4 m/s by its index) and a flutter on its phase, and wraps its offset
from the eye back into the cube, so the eye always stands in a full fall however fast it moves.
`precip` draws the first `fall` share of
them (the air's fall at the view's time: a flurry a scatter, a storm the whole box) as streaks
over a 1/60 s shutter, at least a pixel and a half wide (a far flake widened and thinned as much,
so it keeps its light and does not shimmer), thinned by the root of the streak's length, faded
toward the cube's faces and at the lens, lit by the sun past the horizon and the sky, hazed and
softened against the depth. When nothing falls the pass is an empty compute pass under its name
(`FrameRecorder::idle`: an empty render pass still loads and stores its targets; the
effects' other passes do the same). The flakes are lit as the day is: under
a clear sky that is a sunny fall; under a lid they are lit as its flat grey (M8f1, above).

**Precipitation (M36).** What falls, and how hard, is a world's to say through
`engine/wind/precip.hpp` (no GPU, golden): ONE DIAL, a fall's intensity 0..1 and its rain share
0 (dry snow) .. 1 (rain), gives the liquid-equivalent rate (rain 0.64 * 232.6^i mm/h, so 2.5 at
0.25 and 50 at 0.8; snow 0.04 * 250^i, 10 mm/h of water at the top), the TIER (rain by its rate:
light, moderate, heavy; snow by what it hides: 1 km, 500 m; either a storm when heavy in a wind
of 15 m/s or more, and rain past 50 mm/h), the visual range (rain 11.5 R^-0.63 km, snow
1.2 R^-0.9 km), the pace (a drop's terminal speed by its median size off the exponential size
spectrum, a flake's 1 m/s, sleet between), the PHASE by height (snow above a freezing level,
melting through the 300 m under it) and the WET GROUND (a 0.3 mm film and puddles to 3 mm that
drain and dry by the wind and the sun). The picture reads the same numbers:

- `engine/render/precip.hpp` turns the first `rain` share of the particles (by a rank of their
  index) into DROPS, so a sleet is flakes and drops at once and a rising share turns them one by
  one. A drop falls at 0.75 to 1.25 of the rain's pace and is drawn as a thin clear line over
  1/30 s (the eye smears a drop), at least a pixel and a half wide and never thinned below a
  faint trace, taking the sky's light with the sun caught along it. Every particle rides THE
  EDDIES, a slow field of swirls some metres across at `swirl` m/s (the wind's turbulence
  intensity times its speed, over a floor), so a storm's snow swirls in sheets; a drop shrugs off
  most of it.
- THE SPLASHES are the same draw's next instances: up to 6144 crowns at a full rain, each living
  0.16 s at a spot drawn afresh each life out of the screen and set on the surface the depth
  shows (its normal off the depth's neighbours), kept where that faces up and within 24 m, at an
  even density over the ground (a far spot kept by the share of ground its pixel covers). Off the
  depth, so a splash lands on any game's ground, roof or deck; a world with roofs binds THE
  SHELTER (below) to keep them off the floors under them.
- THE WET GROUND rides in the frame's `wet` row (`wet.xy`) (`Weather::wet`, `puddles`): every world material
  calls `wet_albedo` (a porous surface goes to half its albedo soaked, the water keeping the light
  in its pores) and adds `wet_sheen` (Schlick's Fresnel off water, the sky along the reflected ray
  and the sun's glint; on the flats the puddles lie level and mirror sharply; the scene itself where
  the last frame drew it: § The scene in a mirror). On Fall Line's snow
  that reads as slush: the glitter goes, the glare dulls, the flats pool.
- Fall Line keeps one wet ground a frame, the eye's, stepped by the frames' clock from the steady
  state its rain and drying would leave. Its rain comes from the map's SNOW LINE
  (`air::snowline_at`: `sv_snowline`'s where it is set, else `wind::snow_level` of the map's day at
  the sky's hour, M51e, so a mild day's line climbs through the afternoon; a dealt winter map's
  lies far under its base, snow to the valley). The cvars: `r_precip`, `r_precip_density`,
  `r_splashes`, `r_wet`; the labs `precip` (eight skies from a flurry to a rainstorm, a mild day's
  dawn and afternoon either side of its snow line, and a skier's breath on a cold morning) and
  `precip-air` (the numbers as charts).
- THE BREATH (`skier/app/breath.hpp`, M51e): each racer breathes out puffs at his mouth, as thick
  as the air there shows a breath (`wind::breath_of` of the map's day at the sky's hour), into the
  particles beside his spray; nothing shows above about 5-10 C. `FrameOptions::breath`.
- THE COLD ON THE VILLAGE (`mountain/app/village_look.hpp`'s `village_surfaces`, M51f): the night's
  frost on a parked car at the village (`air::frost_on` at the sky's hour, its `frost_cover`)
  whitens the parked cars and rimes their glass, and greys the streets a little; a freezing rain's
  glaze (`air::glaze_at`) darkens the carriageway to a glossy near mirror. Worked out every 30 s of
  either clock and written into the streets', the parked cars' and the traffic's materials
  (`render::set_family_surfaces`) only when a 1/32 step is crossed; the traffic takes the glaze
  and never the frost. `FrameOptions::cold`.
- LAKE ICE (`mountain/app/ice_look.hpp`, `freeze_water`, M51f): a lake whose ice is past 1 cm is
  drawn as an ice sheet in its place, a grid of 2 m cells over the water inside the shore: young
  ice under 4 cm clear and black, glossy; from 10 cm snow lying on it but for the wind's swept
  patches, a grey-blue glass. One lake a frame freezes. On ice over ground filled flat (the free
  ride's tarn when it bears a skier, M24l) only the swept patches are laid, in 1 m cells and more
  of them, since the map's own snow is the snow on the ice.
- THE MAP'S LAKES (`app/lakes.hpp`'s `show_lakes`, called by `create_frame`, M24l): every lake a
  game laid on the map (`Level::lakes`) added to the frame's water over its dug bed, and frozen by
  its ice on the map's day; the `tarn` and `tarn-high` views look over the first one.
- THE SNOW'S COVER and THE LIGHTNING are the dial's too: `step_cover` lays ten millimetres of
  snow a millimetre of snow's water and takes it with the rain (4 mm an hour a mm of rain) and
  the sun (2 mm an hour in full sun), the cover's share 1 - e^(-depth / 6 mm); `flash_at(t)`
  lights a heavy fall 1 stroke a minute and a storm up to 6 (fewer the more it is snow), each a
  main stroke and two returns, a pure function of the clock (half-second slots hashed, so a
  replay flashes at the same moments). The frame carries both in `wet.zw`: the snow on what faces
  up, the flash over the open sky and the dome.
- THE SHELTER (`PrecipShelter`, `bind_precip_shelter`): a depth map looking ALONG THE FALL (down
  and downwind, kept within 75 degrees of the vertical), the surface nearest the sky in each
  texel. A particle deeper than it is faded out and a splash whose spot is deeper is not set, so
  the rain falls in a courtyard and through a window as far as the wind slants it, and not in the
  room behind the wall. Without one everything is open. The edge comes from the fall's scatter
  (`PrecipShelter::spread`, the tangent of the cone of ways the gusts and eddies bring it on):
  `render/wgsl/fall_shelter.wgsl`'s `fall_share` marches the way back up toward the sky for
  several ways over that cone, seven steps each from 0.12 m to 10 m, and a way is open only when
  no step lies under a surface, so a window's patch scatters out from where the slant puts it
  and thins at its edge, rotated by a hash of the position. A soft shadow's filter (taps round
  the point compared against its own depth) is NOT used: under a roof its taps reach out over
  the open ground beside the building and let the weather in through the roof; a marched way
  under a roof is shut at its first step. The particles (4 ways), the splashes (6) and a BSP
  map's faces (8) all read the one function. A particle is kept by its open share against a
  hash of its own, so the edge thins rather than fades.
- THE RAIN ON WATER (M36d): `Weather::rain` (mm/h of liquid) rides in the frame's `mist.zw` as
  the drops of 2 mm and more landing a square metre a second (`wind::drops_per_m2s`) and their
  mean size (`wind::mean_drop_over`); `water.wgsl`'s `rain_rings` deals them to cells and rings
  the water under each body's open sky, and hands the crests too fine for a pixel to the
  glitter's roughness, so a lake far off in a downpour is a dull grey (`docs/water.md` § Rain
  on the water). The rain's sound by its rate is `engine/water/rain.hpp` (the `rain-audition`
  lab).

**No weather on a BSP map (M36e, removed 2026-12-09).** The classic levels keep the sky they were
made with: no rain, snow, wet faces, puddles or lightning falls on them. What stays is the air,
`kits/bsp/app/bsp_air.hpp`: the server's `sv_wind`, `sv_wind_dir` and `sv_gust` (the wind off
`engine/wind`'s field with its gusts and veer, `wind_air`), which blows a map's flames, their
sparks and the pools' waves (at -1, the default, a breeze of 4 m/s over the floors and the
clouds on the wind the map's sky dealt it; set, the clouds drift on it too, `air_over_sky`), and
`sv_hour` (0 to 24 sets the sun where that hour of a summer's day
puts it at 46 N, `bsp_sky.hpp`'s `at_hour`; past dusk the map's own classic night; -1 the map's
own pick).

A classic level is closed all round and its sky shows only through its sky faces, so its
orthographic maps (the sun's and the zenith's: `kOrthoFormat`, depth and stencil) are
drawn in three steps: the solid faces' depth; the sky faces that stand nearer the sky than them
marking the stencil; and every texel left unmarked shut at the near plane. Without the last step
a texel nothing was drawn into read as open sky: the thickness of every wall, the seams along a
wall's top and the cracks between faces, so a closed room got the sky's light in its corners and
down its walls (dm4, 2026-11-09). Now a map with no sky face over a place lets no sun or sky light
in there.

A classic map's own areas of fog (M38g, `kits/bsp/app/bsp_fog.hpp`) are read when it loads
into the engine's `FogVolume`s (§ Fog in an area): a `fog_volume` entity, a brush entity (its
model's box) or a point one (`origin` and `size`), with keys for the density, the albedo, the glow,
the falloff, the edge, the phase, the noise, the wind and the flicker; and over every pool of slime
a faint green haze. Lava is in no volume: its smoke is marched over its own pool
(`render/lava_air.hpp`), and `bsp_pool_air.hpp` gives it how high it may stand, a cell at a time:
the room over each spot of the melt, under the floors, the grates and this frame's doors and bridges
(`air_tops`, `lid_lava_air`). Each volume's share of the open sky (`FogVolume::sky`, rays straight up
from its floor through the map's faces) scales the sky's light and the ground's in it, so a closed
hall's dust is lit only by the sun through its windows: the fog's casters are the v2 renderer's
own sun map, handed over as an `OrthoShadow` (`render/shadows.hpp`) through `BspFogShadow`, and
`bsp.wgsl` sees every face but the sky's through `local_fog`. Lab `gpu-bsp-fog` draws the fog
fixture (the weather fixture's hall filled with dust by a `fog_volume` entity, and a pit of slime in
its store, and a pond in its yard steaming under an evening's air, § Fog from the air) with its
fog and without, and a pack's maps with `--pak`.

**See-through texels on a BSP map.** A map's faces are cut where their texture is see-through:
`Scene::cover` (`kits/bsp/app/draw_data.hpp`) is a one-byte-a-texel atlas in the textures'
places and mips, from a full-colour picture's alpha (`MapPicture::rgba`: a game's own PNG or TGA
standing in for a map's texture, the adapter's `map_textures` in Shooter's Edge) and a fence
texture's holes (a name starting `{`, index 255), averaged down the mips; `bsp.wgsl` reads it
nearest at the face's mip and discards under a half. A map with none binds a 1 x 1 stand-in the
shader skips, so its pictures do not move. The sun's and the lamps' shadow maps do not read it
yet: a cut face casts a whole shadow there. The living light does: `texture_holes` reads the cover
at 128 texels a side at most into the light's scene (`bake::Scene::holes`, by `map_scene`), so a
lamp or the sky shines through a fence, a grate and a branch. Lab `gpu-bsp-cutout` draws the fixture halls with their brick
handed as a lattice with alpha and their floor as a fence texture, beside the map's own.

Every shader's whole-line comments are left out of what is embedded (`cmake/WgslEmbed.cmake`), so
a material that includes `frame.wgsl` stays under the 60 KB literal cap however well it is
explained. A comment after code on the same line IS embedded: in a file many shaders include
(`render/wgsl/frame_types.wgsl`, `frame.wgsl`) put every comment on a line of its own.
- **Skinning** uses bone palettes in a storage buffer. A figure drawn in more than one
  view (the player in the main view, the sun's cascade and the shadow atlas) is skinned
  once by a compute pass into a vertex buffer that every view reads. Crowd members,
  drawn at lower detail and in larger numbers, are skinned in the vertex shader from
  their instance's palette.

**As built (M7d1, then M8e2).** Fall Line draws every racer as the skier model
(`games/fall_line/kits/skier/assets/skier/`), one skinned mesh a racer in one instance family
(`games/fall_line/app/scene.hpp`), posed every frame from his `SkierState` by
`games/fall_line/kits/skier/app/rig_pose.hpp` and placed at his figure frame (`skier/app/figure.hpp`'s
`figure_frame`), a jacket colour a racer; a cut writes the instances fresh and settles every
poser, so no motion is carried across it. The **placeholder figure** (`figure.hpp`'s 17 rigid
pieces, each a unit box, cylinder or ball posed from the `SkierState`) is no longer drawn; it
stays as the `anim` lab's comparison. The free ride's **crowd** (`sim/crowd.hpp`) is the same
model as one palette family (`scene.hpp`'s `crowd_meshes`, `crowd_instance`): an instance an
amateur at his id, each posed by his own poser from the amateur read as a skier (`crowd_skier`:
his place, heading, lean, crouch, down), sized by his body and in one of ten jackets; one on a
lift's carrier or up a lift unseen is drawn at a scale of nought, which the cull drops. The
amateurs nearest the eye cast into the figures' atlas, a tile each after the racers'; each tile
culls the crowd by its own box, so the atlas costs the figures near the tiles, not the crowd
times the tiles (on the software adapter, 2 ms of `shadows.figures` with one racer, 12 ms with
fifteen amateurs; drawing every figure into every tile had cost 385 ms). The crowd draws the
model at three **levels of detail** (`scene.hpp`'s `skier_lods`: the meshes `skier`,
`skier.lod1` and `skier.lod2` the builder makes off the same rig, 1808, 698 and 344 triangles)
by its radius on screen (`kSkierLodPx`: LOD 0 down to 40 px, LOD 1 to 16 px), the heights the
`model-views` lab's `lods` sheet shows each level keeping its silhouette at; the far crowd's
vertex stage, the most of its cost, fell from about 22 ms to 9 ms of `instances` on the software
adapter (crowd-look, three runs each, the medians). An atlas tile's casters pick their LOD at a
quarter of the tile's texels a metre (`ShadowSettings::figure_lod_share`), since a shadow needs
the silhouette, not the folds. The `crowd-look` lab
films a lift's queue, a busy run, a group and one of them down at `--hour` (11: the sun on the
runs), each with the crowd and without.

### Effects as data

A particle effect can be a few lines of text instead of code (`engine/particles/effect.hpp`,
`ge::particles`, no GPU): `effect <name>` and its emitters, each a `burst <count>` thrown at once
or a `trail <spacing>` laid along a flight, with where the specks start (`box`, `ball`), how they
leave (`speed` any way, `along` the effect's way, `rise`), how long and how big, how they fall
and slow, their colour (linear, or a run of the game's palette) and whether they shine as unlit
specks or hang as lit smoke, how they cool, grow, streak and bounce, and an effect's light.
Lengths are the game's own unit, scaled by `Throw::metres`. A file is read whole or refused with
its file, line and fix; a later effect of a name replaces it, so a mod's file wins over its game's.
`throw_effect` and `throw_trail` are pure functions of the place and a seed; `render/spark.hpp`
copies the specks into the pool. The `gpu-particle-effects` lab throws a sample book on the yard
and pictures it, and lists the faults a bad file meets. Shooter's Edge reads `particles/*.fx`
from the game's files and throws an effect of a classic effect's name in its place
(`docs/shooters-edge.md`).

### Energy balls

What a plasma gun, a blaster or a great cannon throws (`engine/render/orb.hpp`, `orbs.wgsl`): a game
hands every ball in the air to `prepare_orbs` each frame and keeps nothing. A ball is a function of
its age and seed, one card on the screen; the pixel's ray meets it in closed form, in a space
squeezed along its flight so a bolt six times as long as it is wide costs the same sums.

- **The heart** is a white bell of how near the ray passes the middle.
- **The body** is as thick as the ray's way through it, so it has no edge; where the ray goes in and
  comes out the charge's veins are ridges of the shared noise volume, turning with the ball. It
  hides a share of what is behind it, which keeps its colour before a bright wall.
- **The corona** is a few hair-thin arcs standing on it, bent, each reaching its own way out.
- Three to four noise fetches a pixel; never thinner than a pixel and a half, its light kept.
- Its trail is a strand's (`strand.plasma`, `strand.bolt`), its landing a strike's, its light the
  game's `LocalLight`; a great ball's arcs to those near it are beams. The lab `gpu-orbs` shows
  every look, a stream and the great ball, and times them.

### Cases

A gun's spent case (`render/casing.hpp`, `render/casings.hpp`) is one event. `fly_casing` follows it
through the game's own world the moment it is thrown (a trace the game hands in: about thirty short
ones), and folds the flight into at most six arcs: falls with the air's drag in closed form, each
ended by a bounce, then a slide laid along the floor that stops short of a wall and never hangs over
an edge. The record goes to the GPU once; the vertex shader stands the case where the clock says, so
a frame costs one draw however many lie about, and the CPU nothing. The landings come back with
their times and speeds, so the game plays each clink when it is due. Under water the same arcs have
a drag that stops the case in a hand's breadth and lets it sink.

The case is turned on a lathe in the vertex shader (rim, groove, body, shoulder, neck, mouth), so it
has no model: `case.pistol`, `case.rifle`, `case.heavy`, `case.steel`, and `case.shell`, a red hull
over a brass base. Brass is a mirror of the room: bright above, dark along the horizon, one hard
glint of the lamp sliding along it. A round body whose far side is culled needs no depth of its own;
its rings are laid farthest first. A soft shade under it tightens as it lands. Lab: `gpu-casings`.

### Beams

A held electric beam (a weapon's lightning gun, a machine's arc, a spell) is a channel of
glowing segments from its source to whatever it hits, redrawn many times a second, lighting the
room round it and burning where it lands (`engine/render/beam.hpp`, `beams.hpp`, `beams.wgsl`).

- **The channel is struck, not animated.** A real arc's path does not slide; it is ionised
  afresh and the eye sees one bright path, then another. `build_beam` draws a walk from the
  source to the hit in `step_m` steps, each point kicked sideways (`wander`) and pulled back to
  the line (`pull`), pinned at both ends, from a hash of the shot's seed and the strike number
  (`strike_hz` a second). Inside one strike two frames see the same channel; the next strike is
  a new one. A pull of 0.4 keeps a 15 m beam within a few centimetres of straight (a thick,
  nearly straight bar); a pull of 0.2 with a large wander is lightning's stepped
  zigzag. `filaments` strands wind round the axis on a spinning helix (`braid_m`, `twist`,
  `spin_hz`), and forks (`fork_chance`, `fork_m`) branch off, dimmer and thinner to their tips,
  never in the first 1.5 m off the source, where a fork by the eye would fill the view.
- **Its detail is a formula, not segments.** Between two points of the walk the channel is drawn
  crinkled (`crinkle_m`): each pixel of a segment's ribbon measures its distance to a line kinked by
  three octaves of closed-form noise, down to a few centimetres, pinned at the source and the hit,
  and the core pinches and swells along it. A 0.8 m segment looks as fine as ten of 8 cm.
- **The paths it left cool in the air.** The last two channels stay for `afterglow_s` as thin
  violet threads going a dull rose: a held bolt reads as one thing that writhes, not as unrelated
  pictures one after another.
- **It crawls where it lands** (`crawl` fingers up to `crawl_m` long): the charge runs out over the
  surface in the face's own plane, struck again with the channel; none when the beam ends in the
  air (`BeamShot::lands`). The light at the hit stands 0.45 m off the wall so it lights the room
  without burning the wall white under them.
- **Under water** (`wet_beam`) the same look has a thinner core in a wide green-blue glow, many
  more forks and longer fingers; what it boils is a wet strand's.
- **The light flickers by strike.** `beam_level` swells in over `attack_s`, gives each strike
  its own level (`flicker`), flashes in a strike's first `flash_s` (`flash`: a return stroke's
  peak over its glow) and fades over `release_s` when let go. Inside a strike the shader ripples
  the glow along the beam (`shimmer`).
- **The look is a core and a sheath in physical units.** The core (`core_m`, `core_cd`, cd/m²)
  is a Gaussian at least a pixel and a half wide (its light kept as it widens, so a far beam is
  a fainter line, never a gap) and at most a two hundred and fortieth of the screen's height (its
  brightness kept, so the root by the eye is a line, not a white blot), and is whitened as it
  brightens; the sheath (`glow_m`, `glow_cd`, at most a fiftieth of the screen's height across)
  is the ionised air's glow round it. Both are emissive at the frame's pre-exposure, added over
  the lit picture, depth-tested and softened against the depth behind so the beam
  sinks into the wall it hits. A segment's ribbon runs a ramp past each end and the ramps of two
  segments cross-fade, so the glow is even along a bent channel with no bead at a joint.
- **Or keyed to the eye.** A fixed luminance that reads right by day is hundreds of times the
  white of a dark room at night, where the eye has opened to the dark: the core and the sheath
  swell into a blinding blot that fills the screen, the bloom spreading it further. A look's
  `core_keys` and `glow_keys` set them instead as the eye sees them, in multiples of the white it
  is adapted to (the shader divides the frame's `exposure()` out), so the beam is as bright on
  the screen by day as at night, the way the eye sees a bright light against whatever it is set
  for. A game's weapon uses this (Shooter's Edge's bolt: a core of 6 whites, a sheath of 0.35).
- **It lights the world through the local lights.** `beam_lights` hands render/lights a row of
  steady point lights along the beam (one each `light_every_m`, the look's `light_cd` shared
  among them, each as soft as their spacing), one at its root by the source (`root_cd`: the
  muzzle's glow on the gun and the hand) and one at the hit, at this frame's level, so the
  walls, the floor and the gun flicker with the strikes. The lamps' light counts in the frame's
  pre-exposure (`night.cpp`'s `pre_exposure` adds `FrameView::lamp_lux`): a dark room exposed for
  its torches alone stores the beam's white past a half float's 65504, the target holds
  infinity and the tone curve turns it black. The pass also clamps what it writes below that.
- **It burns a line where it sweeps, and melts the wall where it stays.** `beam_burns` lays a
  burnt LINE behind the hit, not a row of round scorches: a piece from where the line ends to the
  hit once the hit has moved `line_piece_m` along its face (at most `line_most_m` a piece; the
  caller asks again until it says no, so a fast sweep is laid whole), each piece a long decal
  (engine/detail's `burn_line`, `line_m` wide) reaching half its width past both ends so it
  overlaps its neighbours and the pieces read as one unbroken line. A hit that leaves its face (a
  jump to another wall, round a corner) starts a new line there instead of drawing one through the
  air. Held still (within `kStillM` for `melt_after_s`) the line is laid on to the spot and the
  wall MELTS there: a `melt` decal `melt_m` across, pressed again every `melt_every_s` in its own
  slot (`DecalAt::slot`) and larger, up to `melt_most_m` after `melt_grow_s`. Both glow KEYED
  (`BurnVertex::glow_keys`, render/marks.hpp's `kHotGlowKeys` whites the eye is adapted to when
  fresh, so white-hot in a lit room and never a blinding ball in a dark one), cool through orange
  and red and keep as black soot; while they glow they light the room (render/marks.hpp's
  `mark_glows`: each glowing mark a light off the wall by its heat and size, the near ones merged
  into one). A scorch's ember stays dull (`ember_level`, under kEmberKeys). A slug's hit and a big
  energy ball's burst press the same melt (`press_glow`, a `GlowMark`'s size and glow time).
- **Burns under the see-through, ribbons over it.** The burns (scorches, melts, a beam's line,
  blood's paint) are part of the surface they lie on; the ribbons are light in the air. A frame
  that draws the ribbons after its particles and its smoke (so a beam is not hidden in a cloud it
  shines through) draws the burns as a pass of their own, "burns", right after the opaque world
  (`encode_beams(..., BeamParts::burns)`), and the ribbons later (`BeamParts::ribbons`). Burns drawn
  after the smoke are painted over it: a pool of blood showed through a grenade's smoke that hid
  the body that bled it. The `gpu-explosion` lab's `stain` view holds the order (blood bled before
  a blast, hidden behind its smoke and seen in front of it; `stain.behind-seen` near 0,
  `stain.before-seen` near 1).
- **Presets.** `arc` (one thick, nearly straight channel in a violet-blue sheath, struck 30
  times a second), `bolt` (a jagged forking channel, struck 14 times a second with a bright
  flash each), `braid` (three thin strands wound round each other, cyan, crackling at 40 a
  second). Every knob is named (`beam_knobs`, `set_beam_knob`) for a console or a lab's `--set`.

The `gpu-beam` lab fires each preset from a held gun down a stone corridor at night and sweeps it
over three walls, with the bloom mixed in as a game's frame mixes it and the eye adapting to the
room's light (quick to a brighter room, slow to a darker one), so the corridor falls back to its
torches when the beam is let go; `--frames=N` writes each sweep's frames
(`frame-<look>-NNN.png`) for an animation.

### Thrown fire

What a stream of flames from a nozzle looks like (`engine/particles/thrown_fire.hpp`, drawn by
`engine/render/thrown_look.hpp`). Something else flies the stream; this takes its parts as they stand
in a frame, the newest first, and gives back flat pictures and strips, with no memory of its own.

- **Three things by a part's age.** The youngest are gas still blue (`pilot_s`), the
  young a bright jet (`jet_s`, thin at the nozzle, whole after `jet_rise`, gone over `jet_fall`), and
  from `billow_s` on each part is a billow: a sprite parallel to the screen, of the part's size, that
  runs once through a film of a burst of fire over the part's life. The strips are timed from the
  newest part, so a jet starts at the nozzle whatever the frame rate. Let go, the strips fade over
  `let_go_s`.
- **Fewer where fewer do.** Two neighbours past the jet that lie close, are as large, as old and fly the
  same way are joined for good (`FireJoin`; the flight is told which to drop). A billow that
  adds nothing over its neighbour from this view is left out that frame (`crowd`), so a stream seen end on costs less
  than one from the side. A billow over the eye is a square, at most `cover_most` a frame, and fades as
  the eye goes into it (`near_fade`): the one who throws it keeps their view.
- **The film is made at load** (`fire_film`): four octaves of noise, carried outward as the ball swells,
  eaten away from its rim, coloured by the blackbody from 2900 K down to 1000 K. A pack's own film
  goes in its place. A billow shows the two frames nearest its place in the film.
- **The pass is the sprites'.** Billows and strips are added light: a strip is a run of soft discs
  close enough to read as one. A billow is drawn a little toward the eye and as much smaller (`lift`):
  the same on the screen, and a wall it burns against does not cut it in a line. A sprite has one
  scale, so `billow_ratio` is for a drawer of its own.
- **Its light.** `fire_hearts` parts the stream into runs of like age; `fire_lights` makes a flickering
  lamp of each, by what is still burning there.

The `gpu-thrown-fire` lab throws one across a night yard and into a hall's back wall, shows it from the
thrower's eye and lets it go. One stream of 157 parts costs 0.05 ms of the CPU, sanitizers on, and
draws some 380 sprites.

A shooter's flame stream becomes these parts through `genres/shooter/flame_look.hpp` (`draw_jet`), and its
bodies and map the marks of the bolts below (`shock_marks`).

### Seeking bolts

Lightning that looks for something to strike (`engine/particles/seeking_bolt.hpp`): a shock weapon, a
charged creature, a broken machine. It is the picture's half; whom a bolt harms is the game's rule.

- **The marks.** A bolt ends on somebody, on a face of the world, or in open air. A free one sends up to
  `tries` lines a frame through the game's own trace, by the source's kind: a cone round a gun's aim
  (`BoltProbe::cone`), the ground about a creature (`below`), the surroundings of a machine's spot,
  where the air will do (`around`). It keeps a face for `stay_least_s` to `stay_most_s`, sliding along
  it by `creep`, and gives it up when that is out of reach, off the aim or cut off. Every
  `look_every_s` the foes the game hands in, those close, ahead and in clear view, share the bolts
  out by distance, no foe with two.
- **The line** (`draw_bolt`, `bolt_line.hpp`, which any arc can use without the seeking): equal lengths, each bend pushed aside (`kick`), less so near the end. The
  bends come from one number fixed for the mark, so the shape lasts as long as the mark does, and
  `writhe` turns them slowly about the line: it lives and never jumps. One that holds a foe is whole
  to its end. One on a wall fades toward it and forks (`forks`, `fork_chance`).
- **The pass is the beams'.** `bolt_beam` makes one `BeamShape` of all of a source's bolts, so a source is
  one draw; the look's core and glow stand for the bolt's own width. `bolt_lights` lights the source
  and each place a bolt lands.

The `gpu-seeking-bolts` lab has a gun with nobody there, with two figures in reach and one behind a
pillar, a creature in the open yard and a machine, and one hold over time. A source's marks and lines
cost 0.02 to 0.04 ms of the CPU, sanitizers on.

## Explosions

A blast is common in the games this engine serves (a rocket, a grenade, a barrel), so it is built
to cost little and to read as fire and smoke rather than as a flat sprite.

**As built (M47a).** What a blast IS at each moment of its life is `engine/render/explosion.hpp`,
pure functions of the `Blast` (where and when it went off, its look, its scale, its seed, whether
it went off against a surface) and the clock, so a replay, a lab and two clients see the same
fireball. **One code draws every blast; what tells a rocket from a grenade, or one game's blast from
another's, is its LOOK** (`BlastLook`): 26 knobs, each named, explained and ranged in
`blast_knobs()` and set by name with `set_knob` (clamped). They cover the fireball (its radius, how
fast it swells, how much it grows as smoke, how fast it rises), the fire (how much burns, for how
long, how hot it starts, what it cools toward and how fast, how bright its light), the smoke (how
thick, how fast it builds, how long it lasts, how pale it is and its tint: soot, dust, steam), the
shape (how deep the billows cut, their size, the fray at the edge, how fast it rolls), what it throws
(sparks: how many, how fast, how long, how hot; debris: how many, how many still glowing) and what it
leaves (the scorch's size, the light's reach). The engine's presets are starting points with stable
ids a content table names them by: `explosion` (the common blast, 1.4 m), `explosion.rocket` (hot,
quick and bright, a spray of fast sparks, thin dark smoke), `explosion.grenade` (a short dull flash,
a fat cloud of pale brown dust, many chunks of debris, hanging longer), `explosion.small`,
`explosion.large` and `explosion.plasma` (a burst that glows in its own colour, `fire_rgb`, throws
nothing and is gone in a third of a second); a game copies one, turns its knobs and points its blasts at its own, and the
`gpu-explosion` lab's `--look` and `--set=knob=value,...` show any of them. The shader reads the
shape and the smoke's colour per blast, so many looks in one frame cost nothing more. The fireball swells to its radius in about a fifth of a second, grows on
slowly as smoke, rises as hot air does, and cools from about 2300 K toward a dull red while its
burning share falls and its smoke climbs and thins away over 3 to 5 s (§ One fade, below). Its colour and brightness are
a blackbody's (`engine/render/blackbody.hpp`: Planck's law against the CIE 1931 colour matching
functions, the absolute luminance a perfect radiator has), so the fire sits in the sun's units: blown
white for a few hundredths of a second, orange, then red, and far brighter against a dusk the eye
has adapted to than against a sunlit yard. The flash a game hands its local lights
(`flash_at`) is the glowing ball's own luminous intensity (its disc times a blackbody's luminance at
the heat it shows times what still burns, about 1.6 million cd at its peak), in that heat's colour. What it
throws (`blast_births`, dealt off its seed at the moment it goes off) is white-hot sparks that cool
to red as they fall and dark debris, some still glowing; off a surface they fly into the half space
it faces. The scorch it leaves (`scorch_of`) is its kind's size times its scale, turned and picked
off the seed, for a game to press with `engine/detail`'s scorch decal (none for a look whose
scorch is 0).

**One fade, not two pictures (M132).** A blackbody's light falls a hundredfold while its heat falls
by a third, so a fire cooling at an even rate is white, and then it is gone: filmed frame by frame
the fireball was one white picture for a tenth of a second and a smoke picture from a fifth on. So
the fire has its own clock (`fireball_at`): a head start of 0.03 s over the flash, which stays as
short and as white as ever, then a fourth of the blast's own pace. White, yellow, orange, red and
smoke are each on the screen for several frames, over a little under half a second for a rocket.
The shapes, the size and the smoke are untouched. The last of the fire is out by `burn_time`
(3 times the look's `fire_s`), and from one frame to the next, at 60 a second, the light never
drops by a quarter (`tests/render_explosion_test.cpp`).

A game that lays smaller blasts round a big one (puffs, a twentieth of a second apart) had each of
them flash white in front of a fire already orange: the second half of the same blink. **A small
blast that goes off inside a bigger one within 0.3 s is a part of its fire** (`fireball_among`): it
comes in over 0.08 s, its smoke over 0.3, at the big one's heat, and cools with it. One as big, later
or farther off is its own blast.

The fire lights its own smoke: what it gives the smoke round it goes with its heat and with the
share still burning, dimmed by the smoke between. A burning ball takes a quarter more steps than
smoke, and each step gives half of the last one's light too, since a fire that cools for longer
shows the march's jitter as a stipple for longer.

**How fast the smoke clears is the player's** (`r_explosions_smoke_speed`: 1 as made, 2 twice as
fast, 0.5 half as fast; `engine/render/explosion_cvars.hpp` registers it for a game, which hands it
to its blasts as `Blast::smoke_speed`). It hurries only the smoke: the fire burns as long whatever it
says, and a blast never ends before its fire does.

**No two explosions alike (M173).** A blast is its look, its own nature and what is around it, and
the last two are settled once, as it goes off.

- **Its nature** (`render/blast_nature.hpp`): `nature_of(seed, vary)` deals how much powder it
  held (size, heat, flash, sparks, together) and how clean it burned (a dirty one is duller, redder and
  gives more and blacker smoke), then plain chance on each of the rest: how long the flash holds, how
  long it burns, the smoke's tone and how long it hangs, the billows' size and depth, which side
  burns hottest, how long each side reaches, a slow turn, and the way its smoke drifts (most hardly
  drift at all). `apply_nature` puts it into the look (`made_look`). `Blast::vary` is how much of it
  shows; 0 draws every blast of a look alike.
- **The seed** is the whole of the chance, so a demo and every viewer see the same blast if they give
  the same seed: `blast_seed` makes one from numbers the server sent everyone (the place as sent, the
  moment, the shot's number). Never a client's own counter or clock.
- **What is around it** (`render/blast_room.hpp`): the fire cannot go on into a wall. `feel_room`
  sends 13 rays through the game's own trace at birth and keeps how far the nearest surfaces are along
  three square directions, the second turned to face the nearest wall, and the nearest body.
  Each frame `fit_ball` presses the ball flat where a surface is nearer than most of its radius and
  gives what it lost there to the sides with room: a dome on a floor, out of the open sides of a
  corner, wide under a low roof. The ball grows and rises, so smoke that reaches the roof a second later
  spreads along it then. Gas behind a body is thinned while the body stands there (0.9 s). A blast
  whose room was never felt knows only the surface it went off on.
- **In the classic games** (`games/shooters_edge/client/effects/world_fx_room.cpp`) every ball of a
  blast feels its own room, through the map and the doors and lifts near by, and a billow laid past a wall is
  drawn back out of it. The seed (`sent_seed`) is the place as the wire has it and how many went off
  on that very spot before it this level: no protocol of the series tells every viewer the moment alike.
  `r_explosions_bend`: 0 the struck surface, 1 the level, 2 players and monsters with a clear line to
  the blast too. Every competition ruleset holds it at 1, so a blast tells nothing of who is by it.
- **A part is made of what its whole is made of**: a puff inside a bigger blast (`whole_of`) takes
  that one's heat, tones and drift (`nature_among`) and keeps its own shape; else a pale puff sits in black
  smoke.
- **What it costs:** the ball is worked out once a frame on the CPU, a dozen numbers more a blast go to
  the GPU, and the march bends its ray once, before the first step; a step costs what it did. On the
  software adapter at 320 x 180, before and after, the best of three: one blast near by 1.45 and
  1.42 ms, 32 at once 2.80 and 2.25, one filling the screen 1.82 and 1.59; staging 32 on the CPU
  0.08 and 0.13 ms in the debug build.

`gpu-explosion`'s `unlike-early`, `unlike-fire` and `unlike-smoke` views show twenty seeds of one
rocket, and `rooms` one seed on open floor, at a wall's foot, under a roof and beside a body. Held by
`tests/render_blast_room_test.cpp`.

**The light round it (M47c).** A blast's smoke is lit by what reaches it, `Blast::light`
(`BlastLight`): the share of the sun and the sky (1 in the open air, the default) and the local
light in whites (a white surface there reads as the picture's white). A game of rooms sets both
(Shooter's Edge: the lightmap on the floor under the blast and whether a line straight up meets
the sky), so smoke in a dim corridor is dim and brown-grey rather than sunlit through the roof; a
muzzle's flame (`MuzzleFire::light`) takes the same.

`engine/render/explosions.hpp` draws them. Each live blast is ONE QUAD round its ball's outline on
the screen (the whole screen when the eye is inside it), and the pixel's ray is cut by the ball and
by the scene's depth, so a wall or the floor clips it exactly, and marched in 10 steps from a jittered
start that the TAA resolve averages away. Each step reads the cloud's tileable noise twice (the
billows and a finer fray, `render/clouds.hpp`'s texture already bound in group 0, so the pass has no
texture of its own) and carves the ball's edge into rolling billows. Gas that is deep inside and
still burning emits its temperature's blackbody light, its noise cutting dark lanes of soot through
the fire; the rest is smoke of its look's albedo and tint lit by the sun, the sky and the fire inside
it, each THROUGH THE SMOKE BETWEEN: toward the key light (the sun as far as it reaches, else straight
down, a room's lamps and the open sky) the ball's own chord that way plus two reads of the billows at
0.25 and 0.6 radii, toward the sky the chord alone, toward the core one read half way in, each
through Beer's law mixed with a softer law for the later scatterings. So the underside and the far
side sit in their own shade, the lobes shade each other and the fire glows out through the thin
parts: a cloud with depth, where light that took no account of the smoke drew a flat grey disc
(`gpu-explosion`'s `day`, `se-weapon-fx` on a real map). The edge rises from clear air to full
density over a quarter of the billows' swing, so the lobes read crisp. Emission and absorption are
integrated front to back and the march stops once the ray is opaque. At most 32 are drawn a frame, the nearest, back to
front, premultiplied, each writing the reactive channel so TAA does not smear it. The sparks are the
particle pool's (§ Particles and figures): a particle with a `kelvin` glows as a blackbody cooling
toward 700 K by e every `cool_s`.

**The cost.** The pass runs only on the pixels a ball covers, two fetches a step, and three more
where smoke shows (two toward the light, one toward the core while it burns; none in pure fire). On the software
adapter at 640 x 360 (`gpu-explosion`, the pass's own timestamps), a frame of the yard costs about
42 ms; one blast 10 m ahead (3% of the screen) costs the pass about 1 ms, 32 at once 1.2 ms (most of
them small and far), and one filling the whole screen 1.9 ms, since dense smoke ends the march early
(about 4% of the frame at most; the smoke's own shade took it from 0.4, 0.9 and 1.4 ms). A real
GPU's times need the Mac. The CPU stages 32 blasts in about 0.1 ms in the debug build.

**The march and its laying over.** Smoke has nothing as fine as a pixel to show, so from a render
640 px wide up (`ExplosionSettings::coarse_from`) the march runs one ray through the centre of each
2 x 2 block, from 2400 px a 3 x 3 and from 3600 px a 4 x 4 (under 640 px one a pixel): a bigger screen
costs the march about what a small one does. Each ray stops at its block's nearest surface, and that
depth is written beside the fire (pass `explosions`: the light and its alpha, the stop). The pass
`explosions.up` then lays it over the picture inside the staged balls' rectangles (scissors; those
that overlap grown into one). Taking fewer steps through thin or full gas instead was tried and
dropped: it blotched the smoke and gained nothing, since neighbouring rays run in step anyway.

**No dots in the fire.** Ten steps through a ball show as slices, so each ray starts at a depth of its
own (interleaved gradient noise). That alone trades the slices for a fine lattice of dots, and the
TAA cannot average it away: the fire marks itself reactive so that it does not smear, which throws
the history out. So `explosions.up` averages it within the frame: a pixel is the mean of the rays in
a box three wide round it, the tile over which that noise is spread evenly. Rays on another surface
count for nothing, so a wall in front of a fireball keeps a crisp edge. A block is held to where the
pixel's own surface would be under it (a flat surface's depth is linear on the screen), so a floor at
a slant is one surface and its rows are averaged too. Where the box has one surface behind it, nearly
everywhere, it is four filtered reads of the fire and four gathers of the stops. Keeping some history
instead (the reactive share capped) left the lattice faint and drew bright rims where the fire had
been. The mean also made the burning ball's extra quarter of steps needless. Held by
`tests/render_explosion_test.cpp`: one frame beside the mean of eight.

What that costs the software adapter, in processor time a frame over the same frame with no blast
(`gpu-explosion`'s `cpu.filling`, the range of the runs, an eye inside the ball): at 960 x 540 61 to
98 ms before and 69 to 72 after; at 1920 x 1080, where the frame itself takes about 400 ms, 315 to
319 before and 276 to 370 after. The passes' own timestamps read too low there (the adapter finishes
a pass's pixels inside the next one), so compare `cpu.*`.

**One pass for everything see-through.** Beams, particles, explosions, flames and lightning all draw
over the same picture and motion targets with the depth read only, and a pass costs its loads, its
stores and the driver's work whatever it draws. `OverPass` (`render/frame.hpp`) is that pass, opened
by the first kind with something to draw: `draw_beams`, `draw_particles`, `draw_explosions`,
`draw_flames` and `draw_bolts` go into it in the order their `encode_` twins would run, and the
picture is the same to the byte (`tests/render_over_pass_test.cpp`). The coarse march is a pass of
its own (`encode_explosion_march`), before it.

**The flash and the scorch in the world (M47b).** Each frame `flash_lights` turns every live
blast's `flash_at` into a local light (§ Local lights): a point at the fireball's centre, its
candela and colour reset from the curve, reaching out to where its light has fallen to a lux (the
look's range at least, four times it at most). A fixed range would end a white-hot flash in a lit
dome with a hard rim, and an eye outside that range would never adapt to it. The eye adapts
through `FrameView::lamp_lux` (the flash's light on a face at the eye turned to it), so at night
the yard round a blast reads lit by it instead of blown out against the dark; a game that wants a
slower eye eases that value itself. The scorch is pressed with `engine/detail`'s decals as the blast
goes off and drawn as the beams pass's burns (`engine/render/marks.hpp`: the masks' atlas,
`press_scorch`, `mark_burns`, the same glue Shooter's Edge's marks use), its embers glowing for
their first 1.5 s and the soot left. `gpu-explosion`'s `flash` view shows the yard and the wall lit
by day, at dusk and at night, and its `scorch` view a floor's mark and a wall's; every older view now
has its flash on the ground too (its march's pixel count leaves the flash out). Held by
`tests/render_marks_test.cpp`.

**Not yet:** particles colliding with anything but a heightfield (M47c); the eye's slower
adaptation to a flash.

## Muzzle fire

A gun's flash in the classic content is a few triangles in the weapon's model, drawn on the frame
it fires. The engine draws it as fire instead, with the explosions' code (§ Explosions), so the
fire is lit by its heat, the smoke is lit by the sun and the cost is the same pass's.

**As built (M47d).** `engine/render/muzzle.hpp` says what a shot's fire is at each moment: pure
functions of the `Shot` (its look, its seed, when it went off), the muzzle's pose (`MuzzlePose`:
the barrel's tip, the way it points, the gun's up) and the clock. **One code for every weapon, and
a LOOK of knobs for each** (`MuzzleLook`, 19 knobs named, explained and ranged in `muzzle_knobs()`,
set by name with `set_muzzle_knob`, clamped). Those knobs set the flame's length and width, life,
heat, the heat it cools to, glow, flash, prongs and their depth, and billows. The smoke is a whole
`BlastLook` of its own, set as `smoke.<knob>`, and `smoke_speed` sets how fast it leaves. The
sparks' knobs set their count, speed, life and heat, and the cone's spread. The light's reach is a
knob too. There are four presets by id: `muzzle.shotgun` (a wide five-petalled star for 60 ms, a
fat grey-white puff, ten sparks), `muzzle.nailgun` (a small 30 ms jet and a wisp),
`muzzle.grenade` (a cooler, dull orange thump and a brown cloud) and `muzzle.rocket` (a long
white-hot jet for 120 ms, fast sparks, white smoke thrown at 6 m/s). A game copies one and turns
it for each of its guns.

**The flame follows the gun.** A game hands the pass each live shot with the muzzle's pose THIS
frame (`MuzzleFire`), so the flame rides the firing animation's kick and the player's turn. The
flame (`flame_at`) is the explosions' ball stretched along the barrel: `stretch` is its length over
its width, and its base sits at the muzzle. It swells to its full length in a third of its life
while it cools and its burning share falls. In the shader the ray is squeezed along the axis, so
the bound is an ellipsoid round the flame and the march spends its steps on fire, not air; the
noise read in squeezed space streaks the billows along the barrel. Prongs are petals round the
axis (`cos(prongs·phi)`), cut deeper away from it, and turned per shot off its seed. The flame is
hotter at its base, pale yellow there and orange at its tips. **It only adds light.** Its gas is
far too thin to hide what is behind it, so its cover is 0 and no pixel gets darker for it, by day or
in the dark, and its brightness is a share of the picture's white (`glow` times 110 through its
heart) whatever the room's light. Drawn as an explosion's thick gas at a blackbody's true light it
was a dark smudge in every lit room. The smoke and the sparks stay in the
world. `smoke_of` is a `Blast` born where the muzzle was when the shot went off, carried by its
`v` and slowed by the air (e^(-t/0.3 s), `kBlastDragS`). `throw_shot` throws the sparks into the
particle pool in a cone down the barrel. `muzzle_flash_at` is the flame's light for the local
lights: its glowing area times its core's blackbody luminance times what burns times `flash`.

**The cost.** Flames are staged in the same list as the blasts, so at most 32 are drawn in all. On
the software adapter at 480 x 270 (`gpu-muzzle`), a shotgun's flame at its peak costs the pass about
1.2 to 2.6 ms, a nailgun's stream (seven flames and wisps in view) about 2.6 ms, and a rocket's jet
about 1.2 ms. The CPU stages a stream in about 13 us.

**On a held weapon.** `engine/viewmodel`'s `muzzle_to_world` gives a `MuzzlePose` straight off
the held model: the barrel's tip on the frames the firing animation blends (`muzzle_at`), the way
the shot leaves and the gun's up, carried into the world through the gun's own lens
(`held_to_world`), so the flame drawn in the world's pass sits on the barrel drawn in front of the
eye. The model's own flash triangles are hidden with `DrawLit::hidden = model.flame`.

The classic pack's weapons fire it this way in the `classic-weapons-fire` lab (M48b,
`docs/classic-enhance.md`). **Not yet:** the flash as a local light (M47b).

## Impacts

A round that hits something throws a burst off it, and what is thrown says what the surface is.
Concrete and stone give a grey cloud of powder blown out of the hole, with flakes thrown wide; a
steel round may strike a few sparks there. A steel plate gives almost no dust but a bright spray
of sparks carried on along the round's glance. Wood gives a tan puff and pale splinters and never
sparks. Soil kicks a dark plume nearly straight up, and clods fall back out of it. Sand fans out in
pale fines that settle fast. Glazed tile breaks into white shards. Water throws a narrow column of
beads and a little mist. A soft lead pellet strikes far fewer sparks than a hardened spike.

**As built (M47e).** `engine/render/impact.hpp` gives each surface's answer as pure functions of
the hit (`Impact`: the point, the surface's normal, the round's way, the look, the round, a seed,
the clock). **One code for every surface and a LOOK of knobs for each** (`ImpactLook`, 19 knobs
in `impact_knobs()`, set by name and clamped with `set_impact_knob`). The DUST is a whole
`BlastLook`, set as `dust.<knob>`, with `dust_speed` setting how fast it leaves. `ricochet` sets
the burst's axis between the surface's normal and the round's glance (its way mirrored in the
surface), always lifted out of the surface. Then come SPARKS (count, speed, life, heat, cone),
CHIPS (count, speed, size, life, shade, cone), GRIT (fines that hang and drift: count, speed,
shade) and DROPS (count, speed, cone). The presets are named `impact.<surface>`, using the words
engine/detail's surface classes use: stone, metal, wood, dirt, grass, sand, tile, liquid, and
unknown (stone's). `impact_look_for(word)` gives the look and returns none for the sky. The ROUND
(`ImpactRound`) sizes the burst like a blast's `scale` and says how much of the look's sparks it
strikes: `round.nail` gives all of them, and `round.pellet` gives 0.6 of the size and a third of
the sparks. A shotgun's shot is a handful of pellet hits, each with its own seed.

**Drawn by the passes already there.** `dust_of` is the puff as a `Blast` on the surface, thrown
out along the axis. The explosions pass marches it as smoke of the surface's albedo and tint.
`throw_impact` puts the sparks, chips, grit and drops into the particle pool. Each kind flies its
own way (`spark_particle`):
- A chip falls on its arc in the surface's shade (`Spark::albedo`).
- Grit is slowed by the air at once and drifts down at a seventh of gravity, half clear.
- A drop is a bright, half-clear streak.
- A spark glows and cools as a blast's does.

The MARK the hit leaves is the decals' (engine/detail's `shot_hit`, pressed at the same point and
normal), so the hole and the burst never depend on each other. A game classes the surface it hit
(engine/detail's `classify_name`) and asks `impact_look_for(surface_name(class))`.

**The cost.** The dust is staged in the same list as the blasts, so the 32 the pass draws are shared. A hit's throw is 4 to 24 things into the pool. On the software adapter at 320 x 180 (`gpu-impact`), a shotgun's spread of nine puffs filling a third of the view costs the pass about 3 ms (0.13 ms with nothing in view); the CPU throws the spread in about 0.12 ms (a debug build).

**Not yet:** hits in a real level, where the shooter's code traces the round, classes the face it
hit by its texture and hands the impact here and the hole to the decals (M18, M42f); a light for
the metal's sparks; chips tinted by the surface's own texture rather than its shade.


## Strikes

What a round does to the surface it hits, whole (M132). An impact (above) throws a burst and leaves
a dark spot; a strike breaks the surface. `engine/render/strike.hpp` says what a hit is and
`engine/render/strikes.hpp` draws it.

**One hit is one record.** `add_strike` folds the hit (the point, the normal, the round's way, the
surface's word, the round, the wall's colour and light, a seed, the clock) into 160 bytes in a ring
of 512 on the GPU, uploaded once. Everything after that is a function of the record and the clock:
no particle is born, no triangle clipped, nothing is stepped. The hits with something still in the
air are the ring's newest run, so the flying draw starts there. `prepare_strikes` asks of each
record one ball against the view (`strike_in_view`, a microsecond for a full ring), and only the runs
in sight are drawn: a frame with no crater in view opens no pass.

**The crater is a height, not a picture.** Each hit draws a box whose pixels are put on the surface
by the depth behind them, so a crater wraps the edge it lands on and needs no receivers. The eye's
ray is marched seven steps into the crater's height, and its slope is lit by the light on the wall
against how the flat wall is lit. Most of a mark is its soot and its powder on level wall, and there
the march, the slope and the shade are skipped (`untouched` in strikes.wgsl). A
mark's box is drawn by its near faces, tested against the depth, so a mark behind another wall
shades nothing; for an eye that would stand inside the box its lid is lowered to half way to the
wall. The pass multiplies the picture by the ratio, so the wall's own
texture, lightmap and shadows run on into the hole. How it breaks is the surface's
(`StrikeBreak`): stone spalls in flat knapped faces round a small deep hole, with a few cracks past
the rim and pale powder dusted round; metal dishes into a dark hole with a thin rolled lip, its bare steel no brighter than the plate;
wood tears into fibres along its grain; dirt, grass and sand slump into a pit with a crumbled rim;
tile shatters. The broken inside is pale however dark the face was (grime and paint are dark, not
stone), and it is laid over the picture rather than multiplied into it, so holes broken into one
another stay one pale hole. A round that grazes draws its crater out along its way, up to nearly twice. Fine
detail fades before it is as small as a pixel, and a crater under a pixel is not drawn.

**What flies** is placed by the vertex shader in closed form (`strike_flight`, held by its test):
up to six lumps of eight knocked-about faces and twenty crumbs round them, in the wall's colour with
the broken faces paler (a piece is never darker than the ground it came from), tumbling, hopping
twice on the floor; up to 14 sparks off metal as thin capsules laid along their own flight, two off stone, and
streaks of grit off anything but metal; and the powder, a thick heart gone in a tenth of a second with seven
ragged jets drawn out along their way and gone in a fifth, so no smoke hangs on a wall.
**A nail stays**
where it hits square, standing out along the way it came, shaking for a moment as it sticks and
hot at the wall.

**Energy rounds** (`StrikeRound::melt`) leave a glassed pool: the round's own colour for a tenth of a
second, white at its heart, then the pool cools through orange and red, skinning over in dark
plates with the light left in the seams.

**A blast** (`round.blast`; `strike_blast` makes one of an explosion that went off against a surface,
as big as its look's `scorch_m`) leaves the biggest crater: fist-sized lumps torn out of a broken
bowl, cracks running far past it, metal buckled and glowing for a second, and soot blown out in broad
tongues with finer streaks in them, thickest at the rim, so the broken inside shows paler than the
burnt wall. In stone and tile the hole lies full of slabs, each its own way up, dark gaps between
them, and it is shaded by a light that comes in low where the room's is even: without a lit side a
hole in a dark floor reads as a stain. It stands in for the painted scorch (engine/detail's), and unlike it costs the CPU
nothing a frame. The great ball's (`round.great`) is a molten pool as wide as a man's reach.
A new pool lies over the one under it, so a gun held on one spot never adds its heat up to white, and
a round's own light is out before its heat shows.

**A saw's blade** (`round.saw`, `StrikeRound::cut_m`) is held, not thrown. The game sends a strike every
0.1 s while the teeth touch, with `dir` the way they travel along the surface. All it throws goes that
way in the blade's own plane, and each piece leaves at its own moment of the tenth of a second
(`kSawBeat`), so the strikes run into one steady stream: 58 long sparks a strike off metal, a few of
them bursting on the way, skipping off the floor; dust, crumbs and chips off stone; slivers and sawdust
and no spark off wood. The mark is a straight cut 20 cm long, laid over what is there: a pale groove in
stone with its dust along it, a pale kerf in wood, bright scored steel in metal, hot while it is cut. A
strike whose blade still stands in the last cut (`strike_same_cut`) leaves none of its own: `add_strike`
keeps that cut hot and deepens it, so a blade held on one spot makes one cut that never flickers or adds
up, and one drawn along leaves a cut every few centimetres. The game adds the stream's light: a warm
lamp a hand's breadth off the contact.

**Under water** (`Strike::wet`) nothing sparks or glows: silt instead of powder, chips that sink,
a few bubbles.

The lab is `gpu-strikes`.

## Gas globes

A blast under water (M132, `engine/render/gas_globe.hpp`) has no fireball and no smoke: there is no
air to burn. Its gas pushes the water back into one globe with a knot of fire folded small in the
clear gas inside it, white and then orange for a tenth of a second; the weight round it crushes it to
a third at 0.19 s, with a blue-white spark as it is squeezed; it swells once more, ragged, and tears
at 0.32 s into eleven bubbles, the big ones wide caps that wobble up as fast as their size is worth
and burst at the surface (`surface_y`). Gas seen from the water is a mirror past the critical angle,
so each has a rippled bright rim like quicksilver and a clear middle, and finds the surface's light
in the darkest pool (`kGlobeLeast`).

One blast is one 64-byte record; the vertex shader works out the rest from its age (`globe_radius`
is the CPU's twin of the two beats, for a sound or a ring on the surface). Sixteen at once are one
draw. The lab is `gpu-globes`.

## Creatures' attacks

What a creature does to those it fights (M136), in five parts that a game puts together a creature
at a time. None of them hits anything: a game says what its own rules did, and these draw it.

**The stuff** (`engine/render/goo.hpp`, `wgsl/goo.wgsl`) is stated once: acid, phlegm, lava, flesh,
blood, a dark stuff and a cable's steel, each by its colour, how far light goes in it (`clear_m`), its
own light, how wet it is, its heat and whether it swallows light and glows at its rim (`dark`). A thing
in flight, its drops, what it leaves on the wall and a tongue are shaded by the one function
(`goo_shade`), so what lands is plainly what flew.

**Globs** (`glob.hpp`, `globs.wgsl`) are the bodies thrown, handed to `prepare_globs` each frame as
energy balls are. Each is a real body: a distance field of a few lobes on one card, marched by the
pixel's ray, wobbling as it goes (acid, phlegm), lumped and turning end over end with a bone through
it (flesh), folded into twelve spikes that breathe (the dark pod), or a rock whose crust opens and
closes over its heat (lava). Light goes through the thin of it and is lost in the thick. It sheds
drops that fall behind it on their own arcs, all worked out from its age, and those still fall when
the body has landed (`gone_s`, `glob_after_s`).

**Splats** (`splat.hpp`, `splats.wgsl`) are the landings, each one record in a ring (`event_ring.hpp`)
aged by the clock. The film lies on whatever the depth behind it holds, so it wraps an edge: a middle,
thirteen fingers drawn thin on their way to the bead that pulled each out, and beads torn loose past
them, all flung the way it came. It is a height, so its round wet edge catches the lamp, and its
skin is creased, so the lamp's glint comes in spots and never whitens a side of it. On a wall
drops run down from it and slow; acid froths, fumes and eats a pit that is there when it has dried;
lava skins over and its cracks go out; the dark stuff turns about its middle and draws itself in to
nothing; blood dries to a stain. Up to 22 drops and five puffs fly from it. `on_body` throws only
those.

**Gathers** (`gather.hpp`, `gathers.wgsl`) are the wind-up, so an attack can be read before it comes:
motes drawn in on spirals, sooner and thicker toward the end; threads of light wound into a heart that
swells; arcs jumping between two hands; heat climbing a blade in tongues of flame. The game hands its
two ends each frame with its age and how long it lasts; it lets go in a tenth of a second.

**Swipes** (`swipe.hpp`, `swipes.wgsl`) are the sheet a blade, a set of claws, a saw or a tail sweeps.
The game lays where its root and its tip are, a frame at a time, and the shader draws one curve
through them, however few the frames: a crescent of streaks that narrows back along the tip's way,
its edge bright only where the blade has just been, a glint that runs over it as it turns; claws are
each a blur as wide as the claw, drawn out to nothing behind; a burning blade's sheet tears and goes
from gold to red. A slow edge leaves nothing. When a swing ends its front, where the blade no longer
is, draws in.

**Tethers** (`tether.hpp`, `tethers.wgsl`) are what one creature holds another by: a tongue, a cable, a
tentacle, a hook's line. A round lit tube on one curve, a wave running down it as it leaps, swellings
or light passing through it toward whoever drinks, drawn back in when it lets go.

Each part is one draw in a pass that is not opened when nothing of it lives. The labs are `gpu-globs`
(bodies and landings) and `gpu-attacks` (the wind-up, the swing, the hold).

## Strands

What a moving thing leaves in the air (M132): `engine/render/strand.hpp` holds the looks (rocket,
grenade, plasma, bolt, nail, pellet, rail, ember, wisp, venom, void, fire, fuse) and `engine/render/strands.hpp` lays and
draws them. A trail made of puffs shows its puffs. A strand is a line of nodes with the gas between
them as one thing.

**Laying.** A game begins a strand for a thing in flight, lays its place every frame and ends it.
Nodes are left a fixed distance apart whatever the frame rate, with one more riding on the thing, so
the smoke always reaches it. That one node, 64 bytes, is all a flying thing writes a frame; the drift,
the spread, the breaking up and the going of all the smoke behind it are the shader's, off each
node's age. `lay_line` lays a slug's whole way at once, or a
pellet's under water: nobody sees a bullet's way through air, so there it draws nothing.

**The gas in closed form.** Between two nodes the smoke is a line smeared by a bell. Along a pixel's
ray it adds up to a bell of the ray's distance to the line times a difference of two error functions
along it. Two lengths sharing a node therefore add up to one: no seam, bead or ring, from the side or
straight down the trail as who fired it sees it. The same function fades it at the wall behind and at
the eye in front. Two reads of `cloud_noise` a pixel, where the gas was laid and stretched as it
widened, give the billows and what lies between them and the light.

**What shines in it** has its own narrower bell drawn out to a point: a rocket's flame cooling
through orange, plasma's blue, a slug's white column. `StrandLook::coil_m` winds a bright line round
the thread, found exactly per pixel (the ray through the tube it lies on, then two steps to the
nearest turn), so it reads as a coil from the side and as rings opening from behind. `tint` gives a
strand its owner's colour.

**A blast moves smoke.** `gust` keeps the last eight; smoke laid before one is thrown aside from it.

**A later flash lights it.** Smoke is born with the light of its place and keeps it, so a trail in a
dark room is dark. `FrameView::gas` is the frame's lights on what already hangs in the air: up to
eight blasts, muzzle flashes or passing shots, in the numbers of `engine/bake`'s `Light`. The gas and
the particle pool's puffs add them to the light they were born with (`render/wgsl/gas_lights.wgsl`),
brighter on the side toward the light, and are dark again the frame after. It is worked out in the
vertex stage, so a frame without a flash pays nothing. No shadow is looked up: the game leaves out a
light with a wall between it and the smoke, and ranks more than eight by `gas_light_at`. Only
`prepare_particles`'s view overload hands them to the pool. An explosion's own ball is lit by its
`BlastLight::lit`, which a game may set anew every frame.

**A burning fuse** (`strand.fuse`) also spits sparks from the thing itself (`StrandLook::fizz`): a dozen
streaks born again and again out of the clock, one small draw a fuse, nothing written. It leaves a node
every `rest_s` even where the thing lies still, so a bomb at rest smokes on.

**Under water** the smoke is a short white boil and each node lets a few bubbles go, one ball each.

The lab is `gpu-strands`.

## Heat haze

Air that something hot has just passed through bends the light crossing it, as the air over a road
in the sun does: what is behind it is seen a little displaced, the displacement wandering as the
hot cells rise and mix, and gone once the air has cooled. Nothing is added to the picture; light is
only moved. A hot nail leaves a thread of it a few centimetres wide for a fifth of a second; a
rocket motor leaves a wide wake that spreads and rises for most of a second. The bend is a few
milliradians (a road's mirage), a pixel or three on a 1080-line screen: seen moving, it is a
trail; in a still it is barely there.

**As built.** `engine/render/haze.hpp`, `haze.wgsl`, `haze_copy.wgsl`. A game lays a trail a
STRETCH a frame (`HazeTrail`: where the hot thing was, where it is, the frame's time, a look), and
each stretch ages on its own, so the trail is hottest at its head. `haze_level` is a stretch's heat
(up over 10 ms, then (1 - age/life)^2), a pure function of the moment. The LOOK (`HazeLook`,
presets `haze.nail` and `haze.rocket`) is the width laid and how fast it spreads, the bend at its
hottest, the cells' size, how fast it rises and its life. The pass copies the frame's colour so far
("haze.copy"), then draws every warm stretch as a ribbon turned to the eye ("haze"), whose pixels
read the copy pushed off by two octaves of smooth 3D noise churning in the air. The push is largest
along the ribbon's middle and zero at its edges, and is the bend in radians turned into pixels at
the ribbon's distance. The ribbon is hidden behind anything nearer (the depth, read and never
written), and a push that would land on something nearer than the air keeps the pixel's own
colour, so a hand in front never smears into the air behind it. Shooter's Edge draws it after the
explosions and the beams, so the smoke and the fire behind the hot air bend too, under `r_trails`.
`stage_haze` keeps the newest kMaxHaze (2048) stretches and allocates nothing; held by
`tests/render_haze_test.cpp`.

**Not yet:** a priced row on the software adapter; the explosions' own heat over a blast and a
muzzle's.

## Shaders

- **WGSL**, one file per pass, beside the pass's C++. A small build step resolves
  `#include` lines and embeds the result as a string. The engine never reads a shader
  file at run time.
- **Validated at build time.** `make shaders-check` compiles every WGSL file with Tint
  offline, so a shader error fails with a file and line, without a GPU.
- **Validated set by set.** `make shaders-check` compiles every SET a shader declares, entry
  point by entry point, and holds each entry to the shader's size budget.
- **Cut by feature, not folded by a constant.** A shader that serves several looks or several
  games names what varies as features and wraps each one's text in an `#if` block
  (`engine/shader/features.hpp`). A pipeline's module is made from the text with only its own
  features' blocks in it, pruned to what its entry points reach (`gpu::ShaderCut`), so the
  GPU's own compiler is handed the code of one look and nothing of another: a game added to a
  shader adds sets, never weight to the sets that were there. An `override` constant is for a
  number a pipeline tunes (a tap count, a threshold); a branch chosen by one stays in the text
  every pipeline compiles, so what a pipeline never draws goes in a feature block instead.
  Every set a game can show is declared (`#set`) and in the pipeline manifest, keyed by its
  label and its set; a load adds the pipelines its content can show, and a look switched from a
  menu is a load step.
- **Measured.** `ge shader sizes` lists, for every shader, set and entry point, the functions
  and the bytes of text the entry reaches against its `#budget`.
- **One shared library** of WGSL functions for what many passes need: the haze, the
  sun's light, shadow lookups, octahedral decoding, blue noise. Each function exists
  once.

## The quality ladder

The picture's settings are one table of ROWS in the game (Fall Line's:
`games/fall_line/app/ladder.hpp`), each a ladder of STOPS, cheapest first. A stop maps to the
frame's parameters (`FrameOptions`: the render scale, the shadow maps' size, the trail maps'
texels, the flakes, the cloud march's share of its steps, the picture's reach), never to a code path
of its own. Each row is its
own bill, because a machine can be short of pixels and rich in passes, or the other way round.

- **The price table.** Every stop carries a COST, the ms it adds to a frame over its row's
  cheapest on the table's reference machine, and a WORTH, what it adds to the look on one
  0–100 scale for every row (a judgement, argued beside the row in `ladder.cpp`). The `ladder`
  lab's `--price` fills the costs: the top picture, every row lowered alone to each of its stops,
  and the floor (every row at its cheapest), each timed under a flurry (the dearest sky: heaps
  under a sheet, and the fall) from seed 38's start looking 15 degrees up, so the sky fills the
  top of the frame and every row draws something (`--view=chase` times the camera behind him,
  where the clouds' march is a sliver of the frame). On a software adapter each picture is timed
  in rounds, keeping its least median.
- **The fit** (`render/ladder.hpp`, generic). `fit_ladder` takes the picture of most worth whose
  cost fits the budget over the floor: a knapsack with a choice in each row, solved exactly in
  hundredths of a millisecond. A greedy walk would hide a dear stop that matters behind a cheap
  one that does not, and could hand a slower machine more of the look than a faster one. A row
  marked to go first (Fall Line's RESOLUTION, since a softer picture loses nothing in it) steps
  down before any other row loses a stop.
- **One machine is the reference scaled.** `machine_scale` reads a machine as the reference made
  faster or slower: its timed frame at the picture it drew, over what the table says that
  picture costs. The automatic preset (`auto_picture`) fits, applies, times again and fits again,
  so the second reading is of the neighbourhood the answer lies in.
- **The presets** (low, medium, high, top) are fixed picks a player can choose by name; the
  automatic preset is the fit at the display's budget.
- **A game's ladder is its values over a generic concept** (`render/ladder.hpp`). A game states a
  `QualityLadder`: its rows and their stops (priced), its `PriceTable` (the reference machine,
  its size and its floor) and its named presets; and it turns a pick into its own passes' options
  (Fall Line's `apply_picture`). The fit, the machine's scale, the presets by name and the quality
  setting are the engine's, the same for every game.
- **The player's word for it** in Fall Line is `r_quality` (`quality_pick`; Fall Line
  binds it with `r_budget` in `cfg/cvars.cpp` and applies it over its individual `r_` settings in
  `frame_options`): `custom` (the default: the game's own settings as set), a preset by name, a
  number from 0 to 1 (the picture of most worth inside a budget that share of the way from every
  row's cheapest to the top), or `auto` (the picture of most worth inside `r_budget` ms). The
  table's prices are the reference machine's at its own size; another window scales them by its
  pixels. Fall Line's `profile` lab's `--quality` and its `world` lab's `--cfg="r_quality ..."`
  draw the frame at one.
- **A frame's time is its span on the GPU** (`FrameStats::gpu_span_ms`: the first pass's start to
  the end of the last pass that drew or dispatched), never the sum of its passes' times: on a
  tiled GPU one pass's vertex work runs under the last one's fragments, so the sum counts their
  overlap again and again (a chase frame on the M3 Max sums to 36.8 ms where its span is 5.2).

The table's costs are the reference machine's (an Apple M3 Max at 1920 × 1080, by the span; the
numbers and how they were measured are beside the table in `ladder.cpp`).
- **Shooter's Edge's quality** (`games/shooters_edge/menu/quality.hpp`) is a preset, not a fit:
  `r_quality 0`..`10` writes the cvars each level owns from one table (`console/preset.hpp`), and
  nothing sits over them, so every setting stays the player's to change and the menu reads the
  level back from them (the level they match, else CUSTOM). 0 is the classic look, 9 the
  defaults, 10 every enhancement; each step down gives up the dearest thing left for the least of
  the look, and the steps at the bottom draw the picture at half and a quarter of the window
  (`r_scale`). Its three dearest enhancements, SHADOWS, WATER and SKIES, each go `off` (its
  switch off, the classic original) and then on at low, medium and high (`<switch>_quality`, high
  the default and the whole look). Each stop is the passes' parameters, or a pass left out: the
  shadows' moving casters drawn into cubes or not, their edges soft (the blocker search and the
  disc of taps) or one compare, and the capsules (`bsp::app::Options`); the water's chop, the
  sun's caustics and shafts, the reflection (the map drawn again in the pool's plane, the screen
  marched, or a glance at the scene) and the wet band (`render::WaterQuality`, a uniform a body); the
  sky's cloud layer and its far land. Prices are a demo's, not a still view's: the `se-timedemo`
  lab's `--price-stops=1` plays the classic pack's demo with each row lowered alone to each stop,
  between runs with everything on; `--price-cvars` prices any set of cvars so, a quality level
  among them (`q5=r_quality 5`), which is how the parts were found (`docs/perf.md`). A stop
  changes on a live frame with no pipeline made.
- **The reach and its mist.** `FrameView::reach_m` is how far a picture draws. The ground's
  clipmap draws only the levels that cover it (`clipmap_levels_to`: 1, 2 or 4 km round the eye
  where all eight reach 8 km), the instances' cull drops every one past it (counted with the
  frustum's), and the haze closes every surface but the cloud into the sky behind its pixel from
  half the reach to all of it (`haze` in `wgsl/frame.wgsl`; the cloud's own colour goes through
  `haze_air`, the air alone, since it is sky). While there is a reach the sky under the horizon is
  drawn as the horizon's, so the land past it is lost in a bright haze, never seen as an edge or a
  dark sea beyond it. Fall Line's DISTANCE row is priced where it is seen, from over the summit
  on a clear day (`--view=vista --lift=0 --fall=0`): there the woods past 2 km are most of the
  frame's cost on the software adapter.

- **A stop changed on a live frame** (Fall Line's `set_picture`, `games/fall_line/app/frame.hpp`):
  the window watches its `r_` cvars' revisions and puts the ladder's rows on the frame it has,
  with no pipeline made after the load. The spray, the falling snow (its pool made at the
  ladder's largest at the load), the cloud's steps and the reach are each frame's;
  a new resolution makes the render-size targets again, as a resize does; a new shadow size makes
  the sun's maps again and rebinds them into the terrain, the instances, the particles and the
  fog; the bloom turns on and off by the post pass's two pipelines, one with it compiled in and
  one without (`PostSettings::bloom_switch`, `set_post_bloom`), both made at the load with the
  bloom's own; the lens turns off (its target black) and on where it was made at the load. The
  snow's material turns on and off by the terrain's two pipeline pairs, the game's material and
  the default one (`TerrainSource::plain_too`, `set_terrain_plain`), both made at the load; the
  trails' maps and stamp are made at the load whatever the stop (a few texels while off), and a
  new size or the trails turned on makes the maps again with every trail laid drawn back into
  them (`resize_snow_marks`: the stamps' blend is the larger, so a stamp drawn twice leaves what
  it left once), the snow's group rebound over them (`bind_snow_trails`). What is still kept for
  the frame made again, and said: a falling snow's count over the pool made at the load, a bloom
  share other than the one its pipelines were made for, a lens not made at the load. The
  `ladder` lab's `--live` lowers a frame made at the top to each preset, and to the top with the
  snow and with the trails off, in place, and draws it against a frame made fresh with the
  options it took over the same run: the same picture (no pixel more than one level apart),
  nothing left for later and no pipeline made.

## Measurement

- Every pass in the table is wrapped in a timestamp query pair, so GPU time per pass is
  always available when the adapter supports it.
- Each frame keeps counters: passes, draws, dispatches, culled and drawn instances
  (read back from the indirect buffers a frame late), bytes uploaded, and pipelines
  created. The developer UI and the lab tests read the same struct.
- Each pass's CPU time is kept beside its GPU time: the recorder times the encoding from one
  pass's open to the next's, and the prepare before the first pass (`FrameStats::prepare_ms`).
  The prepare's own parts are timing zones (`engine/prof`, `GE_ZONE`), which the game's
  `profile` lab folds per frame with the simulation's zones between frames; `ge profile
  --render` runs it.
- **Budgets.** On the reference desktop GPU (the M3 Max), the top of the picture ladder
  at 1440p output fits in 8.3 ms of GPU (120 Hz). On a recent phone or tablet, the
  middle of the ladder fits in 12 ms of GPU, leaving thermal headroom under a 16.6 ms
  (60 Hz) frame. The renderer's CPU half
  (every `prepare` and `encode`) stays under 1 ms on one core, whatever the instance
  counts. The `perf` skill says how a claim against these budgets is proven.
  Held on the M3 Max (2026-11-06, the frame's GPU span, 2560 × 1440, seed 38): the top is
  6.53 ms from the start looking up into a flurry (the `ladder` lab's `--price`, the heaviest
  sky), 6.44 from the chase camera and 7.62 from the vista over the whole mountain; the
  `profile` lab's chase frame 6.48 at the median and 6.96 at the p95, the middle of the ladder
  4.02, and the CPU half 0.18 ms at the median. The phone's half is M11's: no device build
  draws the frame yet.

## Where it is developed

**The main development environment is a Linux container with no GPU.** Every pass must
be buildable, runnable and verifiable by screenshot there. A secondary environment is
an Apple M3 Max laptop on macOS (Metal), used only for what the container cannot do.

**In the Linux container:**

- Dawn draws on a **software Vulkan adapter: Mesa's lavapipe** (it names itself
  `llvmpipe`), from Ubuntu 24.04's `mesa-vulkan-drivers` package, the same package the
  development container and CI's Linux x64 rows install, so a golden image made in one
  matches the other. Lavapipe was chosen over SwiftShader because it is a system package
  (no extra build of Dawn) and has the optional features the tiers test (timestamps,
  subgroups, f16). `gpu::create_device` prints the adapter a run used
  (`gpu::adapter_line`), and the golden tests compare pixels only on it.
- Software rendering is one to two orders of magnitude slower than a GPU, and the
  container has a few cores. Labs therefore render at a small default size (640×360),
  with the fewest settle frames that make a still repeatable, and a lab can name the
  views and passes it needs, so it does not draw the whole frame for one target.
- Every feature tier's fallback path runs here, since a software adapter lacks some
  optional features. A lab can also force a feature off, so both paths stay covered.
- **What it can verify:** that a pass builds and validates, every pipeline in the
  manifest, every named target, and the picture (by capture and golden comparison). It
  can count draws, instances and triangles, and check that nothing is created or
  allocated mid-run.
- **What it cannot verify:** speed. GPU milliseconds from a software adapter say
  nothing about a real GPU, so no performance claim is made from them.

**What needs the Mac**, and nothing else:

| Task | Why the container cannot do it |
| --- | --- |
| A GPU performance claim: per-pass ms, the frame budget, the quality ladder's price table, the automatic preset | Software timings do not predict a real GPU |
| A bug that shows only on Metal, or only on a real GPU (precision, filtering, driver behaviour) | The container has neither |
| The final look sign-off at full resolution and the top of the ladder, where a software render is too slow to iterate | Practical only on real hardware |
| Running the desktop app interactively (input feel, vsync, frame pacing) | No display, no GPU |
| Building, signing and running the iOS, iPadOS and Mac App Store builds on hardware | Needs Xcode and Apple devices (CI's macOS runner can build, not run on a device) |

When a task needs the Mac, the agent says so to the person, and opens a GitHub issue
labelled `needs-mac` with the exact commands to run, what to look at, and what to paste
back. Speed alone is not a reason: work that is only slower in the container stays in
the container. A check that needs a physical phone or tablet (Android or iOS) is
handled the same way, with an issue labelled `needs-device`.

## Lab hooks

The renderer is built to be photographed by the engine's labs. The labs own the
contract (scenes, captions, sheets). The renderer's half is:

- **Offscreen frames.** A frame can render into an offscreen target of a given size,
  with no window and no surface, so a lab or a test runs headless.
- **Named targets.** Every target in the pass table has a name (`final`, `depth`,
  `motion`, `shadow.atlas`, `sky.view`, `trails.fine`, …). `capture(name)` reads one back
  to the CPU after the frame, and a debug view can show any of them on screen.
- **Repeatable pictures.** The renderer reads time only from the `FrameView`, never a
  clock. TAA's jitter is indexed by frame number. `reset_history()` drops every temporal
  buffer (TAA, clouds) at a cut, and a capture renders a fixed number of settle frames
  first. The same scene, settings and frame count give the same picture on the same
  driver.
- **Distance with every capture.** `read_distance` (`render/frame.hpp`) reads the frame's
  depth back and unprojects each pixel to how far from the eye it lies (`depth_distance` in
  `render/view.hpp`: the near plane's point through the pixel, scaled by 1 / depth; infinity
  for the sky). A lab hands it with the shot, and the picture diff (`engine/lab/diff.hpp`,
  `docs/labs.md` § The picture diff) judges a change band by band, so far scenery made cheaper
  is held to a looser floor than what is at the skis.
- **The wire probe.** With `TerrainSource::wire_probe` and `create_instance_pipelines`'
  `wire_probe`, the terrain and every instance family also get a line-list pipeline over the
  same vertex stage and line index buffers made once: `encode_terrain_wire` and
  `encode_instances_wire` draw the last frame's culled tiles and lists as their triangles'
  edges into a `kWireFormat` target, their instance counts copied from the cull's indirect
  arguments, tested against the frame's depth (read only) with each fragment's depth pushed a
  hair nearer (`frag_depth`: line topologies take no depth bias), so the ground hides what is
  behind it. The ground is banded by distance in doublings from 32 m, so the clipmap's rings
  show; the instances are one colour. It is what `ge shot --gpu --mode=wireframe` draws.
- **Per-pass stats with every capture**: GPU ms, draws, instances and triangles, so a
  lab sheet can show what a picture costs beside the picture.
- **Golden captures on the software adapter.** The development container and CI's
  Linux x64 row run the same pinned software adapter, so a golden image regenerated in
  the container is the one CI compares against. The comparison is within a tolerance:
  a per-pixel delta and a cap on the share of pixels that exceed it. Pictures from
  different drivers (the Mac's Metal included) are never compared bit for bit.

## Where the code goes

| Home | Holds |
| --- | --- |
| `engine/gpu/` | The `webgpu.h` wrapper: the device and its feature tiers, RAII handles, the pipeline manifest and creation counter, timestamp queries, staging uploads, readback. The only directory that includes `webgpu.h` |
| `engine/render/` | Mechanisms any game could use: the pass table and named targets, the frame's stats, GPU-driven instance families and their culling, the depth pyramid, the heightfield clipmap renderer, the horizon map, cascaded shadows and the shadow atlas, the sky tables and aerial perspective, the cloud volume, TAA-U, post, the 2D pass, compute particles, skinning, and the shared WGSL library |
| `genres/<name>/app/`, `kits/<name>/app/` | A plugin's presentation half, shared by every game that links the plugin: `mountain/app` holds the snow material, the trail maps and their stamping, and the procedural tree shapes; `skier/app` holds the figure, the tracks' prints and the spray emitters (`docs/architecture.md` § Plugins) |
| `games/fall_line/app/` | The game's own: its pass table, its quality ladder's values, its grade, and whatever draws only this game has |

A piece goes in `engine/render` only if it carries no genre's words. A heightfield, an
instance family and a cloud volume are generic. Snow, a piste and a ski are not.

## Dependencies

Each library is added in the milestone that first needs it, pinned to a tag.

| Library | Licence | For | Milestone |
| --- | --- | --- | --- |
| Dawn | BSD-3-Clause | The GPU API on every target (the pinned release's prebuilt archives: the desktop's, and the mobile ones for iOS, iPadOS and Android); Tint for `make shaders-check` | M6 |
| SDL3 | zlib | The window and the surface (already the platform layer) | M6 |
| cgltf | MIT | Loading authored glTF models (`cmake/Cgltf.cmake`: one header, pinned by commit and SHA-256) | M8e1 |
| Dear ImGui | MIT | The developer UI, behind `GE_DEV_UI` | M10 |

Data baked into the engine as generated tables:

| Data | Licence | For | Milestone |
| --- | --- | --- | --- |
| The lunar orbiter's wide-angle camera colour mosaic, as NASA's Scientific Visualization Studio publishes it in its CGI Moon Kit (<https://svs.gsfc.nasa.gov/4720>) | Public domain; credit NASA's Scientific Visualization Studio | The moon's albedo (`engine/render/moon_data.cpp`) | M8f6 |
| NASA Scientific Visualization Studio's Deep Star Maps 2020 (<https://svs.gsfc.nasa.gov/4851>), its map of the faint stars' summed light in celestial coordinates | Free to use as NASA's imagery is; credit NASA/Goddard Space Flight Center Scientific Visualization Studio, and ESA/Gaia/DPAC for the star data | The galaxy's light (`engine/render/milky_way.png`) and where the faint stars are dealt | M135 |

Considered and not taken now: meshoptimizer (added if an authored mesh needs LOD
simplification or vertex-cache ordering that the procedural builders cannot do
themselves), Tracy (the engine's own zones, `engine/prof`, answer through `ge` headless and
need no viewer), the FidelityFX SDK (its algorithms are a reference, not a dependency),
any render-graph or scene library, and any shader cross-compiler.

## Considered and not taken

| Technique | Why not, for this workload |
| --- | --- |
| Deferred shading | A handful of lights does not repay a G-buffer's bandwidth, which tile-based GPUs pay most for; forward also keeps MSAA and transparency simple |
| Visibility buffer | Its benefit over a depth prepass with an `equal` test is small for this scene's few materials, and it needs 64-bit atomics or a large render target |
| Virtual shadow maps | They need a page table, sparse allocation and feedback; the horizon map plus cached cascades plus the figures' atlas give the same sharpness where it is seen, at a fraction of the complexity |
| Meshlet (cluster) culling | Instances are many and small, so instance-level culling removes the work; clusters would pay off only for large unique meshes, which the game does not have |
| Screen-space GI or reflections | Snow under open sky is lit by the sun and the sky's irradiance table; the look does not call for them |
| Async compute in Dawn | Dawn's API has one queue; the native side path's Vulkan device has its own compute queue instead (M105j) |

Each of these can be revisited when a measurement on this workload shows the current
technique is the bottleneck. Record the measurement in the PR that does it.
