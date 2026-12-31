---
name: gpu
description: "Use for engine/gpu in gameengine2: the native GPU device over Dawn (its webgpu.h header) (device, feature tiers, surface, buffers, textures, bind groups, pipelines and the pipeline manifest, the frame encoder, timestamp queries, staging uploads, readback), WGSL embedding and make shaders-check, Dawn built for desktop, iOS and Android, mobile tiers, and Dawn on a software adapter in the GPU-less container and CI."
---

# GPU (Dawn, native)

`engine/gpu/` is the only directory that includes `webgpu.h`. The plan, and the reasons
for each choice, are in `docs/rendering.md`. Read § The backend and § Feature tiers
there before the first edit.

## The backend

- **Dawn native on every target**: macOS, Linux, Windows, iOS, iPadOS, the Mac App
  Store and Android. There is no web build. Desktop links Dawn's prebuilt GitHub
  release, pinned to its tag; iOS, iPadOS and Android link the same release's mobile
  archives (the Apple xcframework, the Android libraries, the headers), declared as
  `dawn::webgpu_dawn` by `cmake/Dawn.cmake` (docs/rendering.md § Where Dawn is built). Moving
  the pin moves their three SHA-256s too.
- **Debug validates, release does not.** Debug builds keep Dawn's validation. Release
  builds set `skip_validation` and `disable_robustness`.
- **Keep to the standard header.** Use a Dawn-only entry point only behind a feature
  tier, with a path for when it is missing. Code that keeps to `webgpu.h` could still
  run on wgpu-native.
- **Dawn first, the native side path for what it lacks.** A feature Dawn reaches is built on
  Dawn behind a tier. What it does not reach (mesh shaders, variable rate shading, a second queue,
  the vendors' SDKs, the swap chain itself) goes on the native side path, `engine/gpu/native`
  (docs/rendering.md § What Dawn does not reach): a Metal, Vulkan or D3D12 device on the same GPU,
  sharing textures and fences with Dawn's. Native API code lives there and nowhere else; a feature
  asks the side path's verdicts (`gpu/modern.hpp`) and turns itself off where they say no.
- Rows without a Dawn build yet use `GE_GPU=OFF` (everything except
  `engine/gpu`, `engine/render` and the app).
- **On Windows, Dawn's DLLs load only from a path named in full.** Dawn opens a library at
  each runtime search path plus its name, and Windows refuses its last try, the bare name, with
  error 87. So `create_device` names System32 (`d3dcompiler_47.dll`, `vulkan-1.dll`), and CMake
  copies the Windows SDK's `dxcompiler.dll` and `dxil.dll` (D3D12's shader compiler and its
  validator, which the archive lacks) beside every executable (`ge_dxc_beside_executables`,
  cmake/Dawn.cmake). A device that fails with `DynamicLib.Open: <name> Windows Error` has lost
  one of them.
- **`GE_GPU_OFF=1` makes no device** (`create_device` returns null, so GPU tests and labs skip).
  CI's Windows row sets it: the runner has no GPU, and the adapter Dawn finds there draws on the
  CPU, running the GPU labs past the row's 60 minutes. A first try refused only adapters typed CPU
  and changed nothing there (0 tests skipped), so the switch is all or nothing. Never set it on
  Linux, where lavapipe is the adapter the goldens are made on.

## What is built (M6), and where

| File | What |
| --- | --- |
| `cmake/Dawn.cmake` | `GE_GPU`, THE PIN (tag, commit, three SHA-256s), the download into `.cache/deps/`, `GE_DAWN_DIR`, `GE_TINT` |
| `cmake/Wgsl.cmake`, `WgslEmbed.cmake` | `ge_embed_wgsl`, `#include` resolution, `shaders_check` (every set and entry point through `ge shader check` and Tint) |
| `engine/shader/features.hpp`, `reach.hpp` | A shader's features (`#if` blocks, `#set`, `#budget`), `cut`, what an entry reaches, `pruned`; text only, no Dawn |
| `engine/gpu/device.hpp` | `create_device` (adapter, limits, tiers, toggles, error lines), `Features`, `end_load`, `wait`, `adapter_line` |
| `engine/gpu/pipeline.hpp` | `create_shader` (compile messages as lines; `ShaderCut`: a module cut to features and entries), `PipelineSet` (the manifest, async, counted, `find` by label) |
| `engine/gpu/target.hpp` | `Target`, `Readback` (frame-late), `read_now` (blocking, tests and labs), `Image` |
| `engine/gpu/timer.hpp` | `PassTimer`: GPU ms per pass, inert without `timestamp-query` |
| `engine/gpu/surface.hpp` | `Surface` from `platform::NativeWindow`: configure, acquire, present at FIFO |
| `engine/gpu/test_scene.hpp` | The golden capture's frame; the demo window's frame until M7 |

## The wrapper's job

- **Dawn's `webgpu_cpp.h` handles are the RAII handles** (`wgpu::Buffer`, `wgpu::Texture`,
  …, reference-counted, released on destruction). The engine adds no second handle layer:
  it adds the decisions (the device's choices, the manifest, readback, timing). An agent
  reading Dawn's API recognises every call.
- **Device creation** asks for the adapter's own limits and turns on every feature in
  `docs/rendering.md` § Feature tiers that the adapter has. `gpu::Features` records
  which ones are on, and a pass branches on that struct, never on a vendor string.
- **Device loss and validation errors** go through `core/output` as agent-actionable
  lines: the object's label, the call, and the next action.
- **Label every object** (`label = "terrain.ring3.indirect"`). Dawn's errors quote the
  label, and the labels are the names lab captures use.

## Pipelines

- Every pipeline is listed in the game's **pipeline manifest** and created with
  `createRenderPipelineAsync` / `createComputePipelineAsync` at load: `PipelineSet::add_*`
  starts each one, `finish` waits for them all. Do not move a `PipelineSet` while it is
  loading (its callbacks hold its address).
- `gpu::Device` counts creations. After `end_load()`, a creation is an error:
  `gpu: pipeline 'x' created mid-run; add it to the manifest`. Never silence it.
- A number a pipeline tunes is a WGSL `override` constant set at creation. What a pipeline never
  draws is NOT behind an override: it is in a feature block the pipeline's cut drops
  (§ Features).
- The manifest is keyed by label: `PipelineSet::find(label)` before an add, with the cut in the
  label (`cut_label("world.draw", features)` is `world.draw[fog+taps=8]`), so a load adds only
  what its content can show. A setting that needs other pipelines mid-game (another look) is a
  load step: `begin_load`, add what `find` misses, `finish`, `end_load`, behind a loading screen.

## Shaders

- WGSL, one file per pass, beside the pass's C++. A CMake step resolves `#include`
  and embeds the result as a string. No shader is read from disk at run time.
- The embedded text is counted after the includes are resolved. Comments (whole-line and after
  code), blank lines and indents are left out as it is embedded and never count, so comment and
  indent a shader as fully as any C++ file. Up to 60 000 bytes (MSVC's cap on one literal) it is a
  `constexpr std::string_view`; past that, cmake/WgslEmbed.cmake writes it as several literals
  joined once at start-up into a `std::string` the `string_view` of the same name looks at, so a
  big pass needs no split (1 MB is the hard stop).
- `make shaders-check` compiles every WGSL file with Tint offline, set by set (§ Features), so
  a shader error fails with its file and line, without a GPU, and holds each entry point to
  its shader's `#budget`.
- Work in linear light. The post pass is the one place that encodes for the display.

## Features

A shader that serves several looks or several games is CUT per pipeline, so a GPU's compiler is
handed one look's code and a game added later costs the others nothing. A branch folded by a
constant does not do that: the folded text is still parsed, laid out and compiled, and a
compiler's fault in it still fails the pipeline.

- **In the `.wgsl`** (`engine/shader/features.hpp` has the whole grammar): `#feature fog
  lightmaps` declares names; `#value taps = 4` a number (the cut text gets `const taps = 4;`);
  `#if fog && taps >= 8` / `#elif` / `#else` / `#endif` wrap anything a line can hold (a
  function, a binding, a struct field, one statement); `#set lit = fog taps=8` declares a set
  the shader ships; `#budget lit:fs_main 20000` caps the bytes an entry may reach.
- **In C++**: `gpu::create_shader(device, wgsl::name, {features, entries}, "pass.name")`. The
  features are the names on and the values changed; with `entries`, the module is also pruned to
  what those entry points reach. `create_shader` without a cut gives the empty set.
- **Declare every set a pipeline can ask for** with `#set`: `make shaders-check` compiles the
  declared sets (each entry, whole and pruned) and nothing else, so an undeclared combination
  is first compiled on a player's GPU.
- **An `#include` stays outside `#if` blocks** (the embed refuses it): a file is included once,
  so put the `#if` inside the included file.
- **Entry points cut functions; features cut everything else.** Looks that share bindings and
  vertex outputs can be separate fragment entries in plain WGSL (a pipeline compiles what its
  entry reaches). A binding, a struct field or a vertex output only one look has needs a block.
- **Read it back**: `ge shader sizes` (every shader, set, entry: functions, bindings and bytes
  reached, against the budget; `--json` lists the functions and bindings by name), `ge shader
  cut <resolved.wgsl> --set=lit --entries=fs_main` (the text a pipeline gets). The resolved
  files are `build/<preset>/gen/**/<name>.wgsl`.
- **In a test**: `shader::cut` then `shader::reach(text, "fs_gl")` gives the functions,
  bindings and overrides an entry reaches; fail on one that belongs to another look.
- `shader::pruned` keeps every `override` (a pipeline may set any by name) and reads a name as a
  use wherever it stands, so it can keep too much, never too little. If a pruned entry fails
  `shaders-check` while the whole text compiles, the reader split a declaration wrongly: fix
  `engine/shader/reach.cpp`, and make the module without `entries` until then.

## Memory let go

- **Drop the handles; never call `Destroy()` in a pass or a game.** A texture or buffer goes when
  its last handle, view and bind group do, after the frames that still draw it. Dawn counts them;
  on a page `engine/gpu/web_release.cpp` counts the same way over the browser's objects and
  destroys at once, since the browser alone waits for its garbage collector and a server changing
  maps filled the GPU process (3.8 GB after 60 maps of 64 MB, 0.3 GB with it).
- A new kind of object that holds a texture or buffer (a render bundle, an external texture) has to
  be counted there too, or what it holds is destroyed under it.
- To see it on a page: link `tests/gpu_release_test.cpp` with `em++` and read the browser's
  `--type=gpu-process` VmRSS while it runs; leave out `-Wl,--wrap=emwgpuDelete` for the "before".

## Uploads and readback

- One `queue.WriteBuffer` per changed buffer per frame, from a staging array that a
  pass's `prepare` filled. Instance families send only the changed ranges. That is the
  whole upload path: the queue stages the copy, so there is no wrapper to call.
- Readback (lab captures, the culling counters) maps a buffer one or more frames
  later. Never stall a frame waiting for a map.

## Timing

- The pass table wraps every pass in a timestamp query pair when `timestamp-query` is
  on. The resolved times feed the frame's stats one frame late.

## Moving the Dawn pin

1. Pick a release tag on github.com/google/dawn whose release has all three desktop archives
   (`Dawn-<commit>-{ubuntu,macos,windows}-latest-Release.tar.gz`) and the three mobile ones
   (`dawn-apple-<commit>.xcframework.tar.gz`, `dawn-android-<commit>.tar.gz`,
   `dawn-headers-<commit>.tar.gz`); not every nightly does.
2. Set `GE_DAWN_TAG`, `GE_DAWN_COMMIT` and the six SHA-256s in `cmake/Dawn.cmake` together.
3. Rebuild from a clean `build/` and run every `gpu_` and `platform_` test, `make
   shaders-check` and the GPU labs. A header change shows as a compile error in
   `engine/gpu` only (nothing else includes webgpu.h). On a Mac, build the iOS presets too
   (`cmake --preset ios-sim && cmake --build --preset ios-sim --target fall_line`).

## Testing

- CI has no GPU. Every pass's `prepare` is testable without a device.
- **The main environment has no GPU.** The development container and CI's Linux x64
  row run Dawn on the same pinned software Vulkan adapter (SwiftShader or lavapipe):
  the device smoke test, every pipeline in the manifest, and the lab captures against
  golden images within a tolerance. A capture from another driver is never compared
  bit for bit.
- **The Mac (M3 Max, Metal) is for what software cannot show**: GPU timings, Metal-only
  or real-GPU-only bugs, the full-resolution look. `docs/rendering.md` § Where it is
  developed lists them. When a task needs it, tell the person and open a `needs-mac`
  GitHub issue with the commands, what to look at and what to paste back. Never for
  speed alone.
- Test both sides of every feature tier: a test can create the device with a feature
  forced off (`DeviceOptions::force_off`).
- **`tests/gpu_support.hpp`**: `test_device()` (validation on; skip without an adapter, fail
  under `GE_GPU_REQUIRE=1`), and golden images as binary PPM under `tests/golden/`,
  compared within a tolerance (`check_golden_image`) on the pinned adapter only
  (`pinned_adapter`: lavapipe). `GE_UPDATE_GOLDEN=1` rewrites one; open it (convert it to
  PNG to view it) and say in the PR what changed.
- `gpu_` and `platform_` tests exit 77 (CTest's skip) when the machine cannot run them, and
  run without LeakSanitizer (the software driver's worker threads keep allocations past
  exit).
- The window: `xvfb-run -a ctest -R platform` (or `xvfb-run -a fall_line --frames=60`) in the
  container. Xvfb has no vsync, so FIFO there is unthrottled: frame pacing is a Mac check.

## Labs

- **`gpu-capture`** (`engine/lab/labs/gpu_capture_lab.cpp`): the test scene drawn into an
  offscreen target, read back with `read_now` and handed to `Lab::shot` as a `Picture`. That
  is the pattern every renderer lab follows (`docs/labs.md` § Pictures before and after the
  renderer). On the pinned adapter at 96x64 it holds the frame to the golden and fails when
  it is off; with no adapter it draws a placeholder and notes it.
- **A GPU frame is a `measured` shot**: `lab.shot(shot, picture, Det::measured)`. Each
  adapter rasterises in its own way, so its pixels never enter the lab's digest (the id
  does). Whatever must hold across rows goes in a deterministic metric, and a pixel check
  is the lab's own, on the pinned adapter.
- GPU and window labs are named `gpu_*_lab.cpp` and `platform_*_lab.cpp` in
  `engine/lab/labs/`; the root `CMakeLists.txt` drops them from the `labs` executable when
  `GE_GPU` (or `GE_PLATFORM`) is off, so every lab's digest must be the same whether or not
  an adapter or a display is there.
