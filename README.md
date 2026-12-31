# gameengine2

A genre-agnostic C++20 game engine that is fast, deterministic to the bit, and built for
agents. The engine holds what any game would use, plugins hold what one genre or world
shares, and a game links the engine and the plugins it needs.

The code is written by AI agents, for AI agents. Start at [AGENTS.md](AGENTS.md): it is the
router to every rule, doc and skill in the tree.

## Run a game

On a fresh macOS, Ubuntu (24.04 or 22.04) or Windows machine:

```sh
git clone https://github.com/barotaliga/ge.git && cd ge
make setup                  # once per machine: the compiler, CMake, Ninja and the other tools
make run:fall_line          # build Fall Line if needed, then open its window
make run:shooters_edge      # the same for Shooter's Edge
make quake3                 # one classic game alone (also: make quake, make quake2)
```

- **`make setup`** runs the platform's setup script (below, § Build and test). It installs only
  what is missing or too old, so it is safe to run again. Open a new terminal afterwards so the
  shell finds the new tools. On a fresh Mac the first `git` or `make` asks to install Xcode's
  Command Line Tools: accept, then go on. On Windows, run `make` from Git Bash inside "x64 Native
  Tools Command Prompt for VS" (`make setup` installs both).
- **`make run:<game>`** builds only that game, on the optimized release preset, and opens its
  window. The first build downloads SDL3 and Dawn and takes a while; later runs rebuild only what
  changed. `make run` lists the games. `ARGS` goes to the game: `make run:fall_line ARGS=--bot`
  lets the bot ski, and `RUN_PRESET=debug` builds with the sanitizers instead.
- **`make clean`** removes old build files, those of older versions too, and says how much space
  that gave. Your settings, saves, screenshots and recordings stay, also when they lie in `build/`,
  and it lists them. Run it when a build acts up after an update, then build as usual. Commands from
  `make install` stop working until they are installed again; it names the command.
- **Shooter's Edge** opens in its built-in test arena. For the classic maps, point it at the
  folder holding your own copy of Quake's packs: `make run:shooters_edge ARGS="+set fs_basegame
  q1 +set fs_basedir_q1 ~/Games/classic +map dm6"` ([docs/shooters-edge.md](docs/shooters-edge.md)
  § Playing it has the keys, the console and the flags).
- **One classic game alone**: `make quake`, `make quake2` and `make quake3` build Shooter's Edge
  with only that game's module, as the game's own client, and open it; the window starts the game
  at once. Each builds the engine, the plugins and that one game, in a folder of its own
  (`build/release-q3`), so it is faster than the whole tree and switching games rebuilds nothing.
  Point it at your copy of the game: `make quake3 ARGS="+set fs_basedir_q3 ~/Games/Quake\ 3 +map
  q3dm17"` (macOS and Linux; on Windows the path as Git Bash spells it). `make build:quake3` only
  builds.
- **Fall Line** starts at its menu over a generated mountain; the keys are A and D (or the
  arrows) to steer, W to tuck, S to brake, SPACE to jump and C for the camera.

## Troubleshooting

**On a Mac the view stops for a moment each time I click.** A program that snaps windows into place,
such as Magnet, looks at every click before the game gets it, and the mouse's movement waits behind
it. Quit that program while you play. If it can ignore single programs, telling it to ignore the game
may be enough. The game's console says so when your clicks keep arriving late.

## What it is

- **Deterministic.** The simulation produces the same IEEE 754 doubles for the same seed and
  inputs on every compiler and OS. It has its own vendored libm, its own number semantics and
  one PRNG, builds with no FMA contraction and no fast-math, and every simulation module is
  held by a golden table in `tests/golden/`. Replays, ghosts and generated worlds reproduce
  everywhere.
- **Genre-agnostic, with compile-time plugins.** Code lives in one of three homes:
  `engine/` (any game of any genre), `genres/<name>/` (any game of one genre),
  `kits/<name>/` (a kit some games link that is not a genre) and
  `games/<game>/` (one game). Dependencies run game → plugin → engine. A plugin is a static
  library declared with one `ge_add_genre` call, exposing plain functions and data; there is
  no run-time registry and nothing loaded at run time.
- **Measured, not guessed.** Every subsystem, plugin and game has labs on one engine-level
  contract: simulation runs, scenarios, captioned screenshots, sound renders, bot and agent
  drives, and cost benches. Every lab runs headless and doubles as a determinism test through
  its digest.
- **Built for agents.** Every source file carries a `ge:` tag block (summary, keywords,
  owning skill, test), so `make find` and the generated file index route a question to the
  one file that answers it. Every subsystem has a skill under `.agents/skills/`, and the
  skills keep lessons. Every error, assert and log line says what failed, where, and what to
  do next.

## What is in the tree

| Path | What |
| --- | --- |
| `engine/core/` | The deterministic pool: the PRNG, math, the vendored libm, number semantics, noise, heightfields, quaternions, the sun and the moon, the diagnostic output channel |
| `engine/loop/` | The fixed-step run clock between the display's frames and the simulation's steps |
| `engine/platform/` | SDL3: the window, input, the frame clock and the audio device |
| `engine/gpu/` | The GPU device over Dawn: feature tiers, pipelines and their manifest, offscreen targets and readback, GPU timers, WGSL embedded at build time |
| `engine/render/` | GPU-driven rendering: the frame's pass table and named targets, a GPU-culled heightfield clipmap, horizon-map terrain shadows, a physically based sky with aerial perspective, a Hi-Z depth pyramid, instance families with two-phase occlusion culling and LODs, TAA-U and post |
| `engine/audio/` | A deterministic synthesizer: tones, noise and layered voices on a DSP graph (polyBLEP oscillators, state-variable filters, buses, echo, a limiter), sound definitions, racks and a meter |
| `engine/lab/` | The lab contract and runner: metrics, tables, captioned pictures, sounds as WAV, digests, before-and-after comparison, contact sheets |
| `engine/cli/ge/` | The `ge` command line for game repos built on the engine |
| `genres/` | The genres: `racing` (control tapes for ghosts and replays, the record book, a field's standings), `shooter` (the first-person shooter's simulation) |
| `kits/` | The kits, plugins that are not a genre: `mountain` (a generated mountain and its ski area, and the rule book that checks it), `skier` (a skier on snow), the vehicles, the classic map and model formats, the move, the QC VM, the shooter's bots |
| `games/` | An example game built on the engine and its plugins |
| `consumer-skills/`, `scaffold/` | The skills and the repo layout `ge` gives a new game repo |
| `tests/` | One test executable per topic, the golden tables and the lab digests |

## Rendering

The GPU layer is [Dawn](https://dawn.googlesource.com/dawn), compiled natively through its
`webgpu.h` header, translating to Metal on Apple, Vulkan on Linux and Android, and D3D12 or
Vulkan on Windows. Shaders are WGSL, compiled by Tint to each backend and validated offline
by `make shaders-check`. There is no web build.

Everything that draws also runs headless on a Linux machine with no GPU: Dawn renders on
Mesa's lavapipe, a software Vulkan driver, so tests and screenshot labs are verified by
capture and golden images in a container and on CI. Performance is only ever claimed from
a real GPU. [docs/rendering.md](docs/rendering.md) has the pass table, the techniques and
why each was chosen.

## Platforms

| Platform | Status |
| --- | --- |
| Linux (x64, arm64) | Built and tested on CI; the GPU runs on lavapipe on x64 |
| macOS (Apple silicon) | Built and tested on CI |
| Windows (x64, MSVC) | Built and tested on CI |
| iOS, iPadOS, Mac App Store | Planned (milestone M11) |
| Android | Planned (milestone M11) |

The web is not a target.

## The `ge` command line

`ge` is what a game repo built on the engine uses. Every message it prints is a finding
(what, where, next) and its exit code says what happened.

```sh
ge new <dir>        # scaffold a game repo pinned to this engine: AGENTS.md, CMake, tests, labs, skills
ge skills sync      # copy the engine's consumer skills into .agents/skills/, pinned to this engine
ge doctor           # check the repo against the engine's rules
ge lessons <skill>  # read a skill's lessons back
ge version          # the engine version this ge belongs to
```

In this tree, `make ge ARGS="new ../my-game"` builds and runs it.

## Build and test

Requires CMake 3.25+, Ninja and a C++20 compiler (GCC 13+, Clang 17+, Apple Clang or
MSVC 2022). SDL3 and Dawn are downloaded and pinned by CMake into `.cache/deps/`. On Ubuntu
24.04 or 22.04, [`tools/setup-ubuntu.sh`](tools/setup-ubuntu.sh) installs everything else from a
minimal server install (the toolchain, clang-format and clang-tidy 18, the X11, Wayland and audio
development packages, Mesa's software Vulkan driver and Xvfb for the GPU tests, Node.js and
Python 3 for the checks); rerun it any time, since it installs only what is missing or too old.

On a Mac, [`tools/setup-macos.sh`](tools/setup-macos.sh) does the same from a freshly installed
macOS: it installs Homebrew (and with it Xcode's Command Line Tools, so Apple Clang and the Metal
SDK), puts Homebrew on PATH for new shells, then installs CMake, Ninja, ccache, bash 4+,
clang-format and clang-tidy 18, Node.js, Python 3 and gh. Run it as yourself, never with sudo.

On Windows (10 or 11, x64), [`tools/setup-windows.ps1`](tools/setup-windows.ps1) installs Visual
Studio 2026's Build Tools with the C++ workload (MSVC and the Windows SDK), then by winget Git for
Windows (its Git Bash runs `make` and `tools/*.sh`), CMake, Ninja, ccache, GNU make, LLVM 18's
clang-format and clang-tidy, Python 3 (with a real `python3`), Node.js, gh and nasm. Run it from an
ordinary PowerShell; the installers that need an administrator ask. Build in MSVC's x64
environment ("x64 Native Tools Command Prompt for VS") on the release preset, as CI's Windows
row does.

`make setup` picks the right one of the three for the machine it runs on.

```sh
sudo tools/setup-ubuntu.sh   # once per machine; --check reports, --verify also builds and tests
tools/setup-macos.sh         # the same on a Mac (no sudo; it asks for your password once)
powershell -ExecutionPolicy Bypass -File tools\setup-windows.ps1   # the same on Windows
```

```sh
make test                 # debug build with ASan/UBSan, then ctest
make test PRESET=release  # optimized, no sanitizers
make labs                 # list every lab
make lab LAB=<id>         # run one lab; ARGS="--tag=before" / ARGS="--compare=before" to compare runs
make labs-smoke           # every lab at its smoke flags, twice, digests checked
make fmt                  # clang-format in place
make lint                 # clang-tidy
make agents-check         # the repo's structure: symlinks, skills, ge: tags, plugins, legacy scan
make find Q="word word"   # files, skills and lessons matching any word
```

`-DGE_GPU=OFF` and `-DGE_PLATFORM=OFF` build without the GPU and the platform layer; the
simulation, the plugins and their tests never need either.

## Using the engine in a game

A release is a tag plus CMake packages for Linux, macOS and Windows (headers, static
libraries and `ge`) and a source archive, on GitHub Releases and GitHub Packages. A game
takes it with `FetchContent` or `find_package(gameengine2)` and links `ge::core`,
`ge::audio`, `ge::lab`, and a `ge::<plugin>` per plugin. [docs/publishing.md](docs/publishing.md)
has the details.

## Docs

- [docs/goals.md](docs/goals.md): the goals, the non-goals and the milestone roadmap
- [docs/architecture.md](docs/architecture.md): the layers, plugins, the frame, diagnostics, the determinism contract and the build
- [docs/rendering.md](docs/rendering.md): the GPU backend and every rendering technique
- [docs/labs.md](docs/labs.md): the lab contract and how to run labs
- [docs/publishing.md](docs/publishing.md): releases and how a game consumes one

## License

Copyright 2026 Niclas Lindstedt (https://github.com/barotaliga/ge)

The tree has three licence tiers, split by directory so that a game built on the engine stays its own:

| Directories | Licence | SPDX |
| --- | --- | --- |
| Everything not listed below: `engine/`, `games/fall_line/`, the plugins `helicopter`, `mountain`, `paramotor`, `racing`, `skier`, `snowmobile`, the tools, docs, templates and scaffold | [Mozilla Public License 2.0](LICENSE) | `MPL-2.0` |
| The first-person games' code: `kits/bsp/`, `kits/morph/`, `kits/move/`, `kits/rooms/`, `genres/shooter/`, `kits/shooterbots/`, `games/shooters_edge/classic/`, `kits/quakec/`, `games/shooters_edge/` (classic enhance with it) and their tests (`tests/<name>_*`): each holds a `LICENSE.md` | [GNU GPL, version 2 or any later version](LICENSES/GPL-2.0.txt) | `GPL-2.0-or-later` |
| A game module of Shooter's Edge whose source is under version 3 (Doom 3's, M66; Return to Castle Wolfenstein's, M77; Wolfenstein: Enemy Territory's, M78): its own `LICENSE.md` | [GNU GPL, version 3 or any later version](LICENSES/GPL-3.0.txt) | `GPL-3.0-or-later` |

**A game may use the engine under any licence of its own, closed or commercial.** MPL-2.0 is
file-level: changes to the engine's files are shared under MPL-2.0, and a game's own files are
the game's. A game that links a GPL plugin (the classic shooter kit) becomes GPL-2.0-or-later as a
whole. MPL-2.0 is compatible with the GPL, so Shooter's Edge links the engine and is GPL. The
classic map and model formats, the first-person move and its trace are on the GPL side: a game of
another kind writes its own movement (Fall Line's skier, sled and others already do).

**The tiers hold by a check.** No file includes one of a higher tier (MPL-2.0 below
GPL-2.0-or-later below GPL-3.0-or-later), no MPL-2.0 plugin lists a GPL plugin, and no game module
(`games/<game>/<id>/` with a `LICENSE.md` of its own) includes another (`tools/check-plugins.mjs`,
in `make agents-check`); the engine never depends on a plugin at all. Shooter's Edge builds the
modules `SE_GAMES` lists, so a build's licence follows the games it includes: each game's licence
is printed at configure time and written as `BUILD-LICENCE.txt` (`cmake/Licence.cmake`), which the
package installs beside the licence texts.
The GPL directories are where the classic games are ported: their code may be written by reading
the games' GPL source directly, and code copied from it keeps its copyright line. MPL-2.0 code
never takes GPL code, so GPL source reaches it only through the clean room (AGENTS.md). And every
MPL-2.0 file is compared, function by function, with every GPL source the tree knows (id
Software's Quake and Quake II, listed in `.agents/skills/lift/gpl-sources.json`) on every pull
request: `make gpl-audit`, CI's `gpl-audit` job, which fails a change that resembles one.

Files do not repeat their licence in a header: the directory says it. Vendored code keeps its own
(compatible) licence beside it (`engine/core/libm/LICENSE.md`). Data baked into the engine is
listed with its source and terms in [docs/rendering.md](docs/rendering.md) § Dependencies, and
the licence of every game the engine plays and what the licences mean for stores and SDKs are in
[docs/shooters-edge.md](docs/shooters-edge.md) § Licensing and the clean room.
