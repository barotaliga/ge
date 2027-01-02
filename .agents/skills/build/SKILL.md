---
name: build
description: "Use for CMake, presets, the Makefile, compiler flags, adding a dependency, or a CI workflow in gameengine2. The determinism flags, FetchContent pinning, the CI matrix, and the public-repo rule for workflows."
---

# Build and CI

## Layout

- Root `CMakeLists.txt`: the project, `ge_fp` and `ge_isa` (the **determinism flags**, in
  `cmake/Fp.cmake`, which `cmake/Mods.cmake` includes too; linked by `ge_core` and published as
  `ge::fp`), `ge_flags` (warnings, `-Werror`, sanitizers;
  this tree only, never published), the modules, the plugins and the games, `add_subdirectory(tests)`
  when top-level, and `include(cmake/Packaging.cmake)` (the installed package, `release` skill).
- **An engine module builds itself**: `engine/<module>/module.cmake` defines its target (linking
  the layers below it, nothing above) and ends with one `ge_module(ge_<module> [EXPORT <name>]
  [SIMULATION] ...)` call (`cmake/Modules.cmake`). The root includes every such file, and the
  package, the tests, the labs, `tools/check-plugins.mjs` and `tools/check-libm.sh` read the
  registration, so a new module is a new directory plus its row in `docs/tree.md`, and no shared list is
  edited (parallel pull requests adding modules do not conflict). A change to a module's,
  plugin's or game's own build file reaches only its directory's code in `ge test --affected`,
  `ge digest --affected` and precheck; a change to the root's, `cmake/`'s or `tests/`'s reaches
  everything.
- `CMakePresets.json`: `debug` (ASan + UBSan at `-O1 -g1`, linked at a fixed address on Linux:
  the labs run at half the time and memory) and `release`. Ninja generator, `build/<preset>/`. To
  step in a debugger, `cmake --preset debug -DGE_DEBUGGER=ON` (unoptimized, full debug
  information; it rebuilds the whole tree, and `=OFF` puts it back).
- `Makefile`: names the everyday calls. The logic lives in CMake.
- `make clean` (`tools/clean.mjs`): every build folder's own files go (what Ninja's log names, so
  leftovers of moved folders and renamed targets too); anything else in there is a player's, a
  server's or a hub's, stays and is named. Never `rm -rf build` on a player's machine: the games
  started from it keep their settings in `build/<preset>/data/`. A step that makes a file no Ninja
  rule names (a `configure_file` in a new place, a folder a tool fills) adds it to that file's
  `WHOLE`, `FILES` or `MIRROR_FILE`, else `make clean` leaves it as the player's.

## One game, and only what a change reaches

- **One classic game alone**: `make quake`, `make quake2`, `make quake3` configure
  `build/$(RUN_PRESET)-<id>` with `-DSE_GAMES=<id>` (q1, q2, q3), build the `shooters_edge` target
  alone and open `se`; `make build:<game>` stops after the build. It is the game's own client
  (`games/shooters_edge/profiles/built_games.hpp`). The folders are separate because `SE_GAMES`
  changes a definition every Shooter's Edge file is compiled with; the engine's and the plugins'
  objects are the same in each and come from the compiler cache. On the Mac, with your copy of the
  game: `make quake3 ARGS="+set fs_basedir_q3 ~/Games/Quake\ 3 +map q3dm17"`.
- **`tools/change-scope.mjs`** answers how much a change needs built, from git and the sources'
  text alone (no build, so it works in a new container and in CI's checkout). It cuts the change
  into units (a game module with a `LICENSE.md` of its own, less its `defs/`; a game; a plugin; an
  engine module; one test or test rig) and reaches every file that includes a unit's file through
  any number of headers. `narrow <units>`: build that (`--targets --build=<dir>` lists the Ninja
  targets, `--sources` the files). `wide: <why>`: a changed file is not C++ in one of those homes
  (a CMake file, a shader, a template, a script), so everything is built.
- **A test links what its includes reach** (`cmake/TestLinks.cmake`, read at configure time by
  directory; `build/<preset>/test-links.txt` lists each test's libraries): a `core_` test builds
  from an empty tree in 18 steps where it took 2,345, and no test links both games. A library
  reached through no header is named in the test, `// test-links: <target>` (`testing` skill).
- **Who uses it**: precheck's build step (`PRECHECK_WIDE=1` turns it off) and the merge queue's
  `linux-gcc` compile, and `se-alone` skips the `SE_GAMES=q1` build when the change stays inside game
  modules, another game or tests (`se_shared=false`). `make build`, every push to main, the daily
  run and `full-ci` build everything: main's runs are the only ones on Windows and macOS, and a
  push there may answer for commits whose own runs were replaced, so they are never narrowed.
- **A new game module or a new include root** needs no change to it: a module is any
  `games/<game>/<id>/` with a `LICENSE.md`, and an include is matched against every file whose
  path ends with its name. `node tools/change-scope.mjs selftest` (in `make agents-check`) holds
  the rules.

## The session-start build

`tools/session-start.sh` is the cloud session's SessionStart hook (registered in
`.claude/settings.json`, the one Claude-specific config file; the script lives in `tools/` with the
other checks). It returns at once and leaves a detached worker that runs `tools/setup-ubuntu.sh --https-mirrors`
(the container's proxy passes HTTPS alone) and then `make build-lean` into `build/debug/` (every object, library and program, no test executable: the debug tests' executables together overran a container's disk and failed the build). One worker at a time (`build/session-start.lock`); the log is
`build/session-start.log`, the state `build/session-start.status`; `--wait` blocks until it ends.
It does nothing outside a cloud session unless `GE_SESSION_BUILD=1`. 

## The Ubuntu packages

`tools/setup-ubuntu.sh` is the ONE list of Linux packages (`LIB_PKGS`, checked by dpkg, and
`TOOLS`, checked by the command on PATH and its version), for a fresh Ubuntu Server 24.04 or 22.04
(which gets Kitware's, the toolchain PPA's, apt.llvm.org's, NodeSource's and GitHub's sources), a
machine that has some of it, CI's Linux jobs and the session hook. It installs or upgrades only what
is missing or too old and is a sub-second no-op with no network when nothing is, so callers run it
unconditionally. CI passes `--cache-dir=.cache/apt` under an `actions/cache` keyed on the image, the
script's hash and the week. `--check` reports without installing; `--verify` builds and runs the
whole suite as CI's Linux x64 row. A new system package a build needs goes in `LIB_PKGS` (a library)
or `TOOLS` (a command and its minimum), and CI and the hook pick it up.

## The macOS tools

`tools/setup-macos.sh` is the ONE list of macOS tools (`TOOLS`: a command, its minimum and the
Homebrew formula, `-` for what the Command Line Tools bring). It takes a freshly installed Mac to one
that builds and tests: Homebrew by its official installer (which installs the Command Line Tools
headless), `brew shellenv` in the login shell's profile, then the formulas. It runs as the user,
never root, on the system's bash 3.2 (no `mapfile`, no associative arrays, no empty-array expansion
under `set -u`), and never runs `/usr/bin/git`, `make`, `c++` or `python3` before the Command Line
Tools are in, since those are stubs that open Apple's installer. clang-format and clang-tidy 18 come
from the keg-only `llvm@18`, and only those two commands are linked into Homebrew's bin so Apple
Clang stays `c++`. A tool on PATH that fails to run (a bottle whose library was upgraded under it)
counts as broken and is reinstalled. Same flags as the Ubuntu script: `--check`, `--list`,
`--verify` (the debug preset with `GE_GPU_REQUIRE=1` on Metal), `--quiet`. CI's macOS row still
installs only `ninja ccache` (it builds release and runs no gate). On macOS `tools/lint.sh` hands
clang-tidy the SDK (`-isysroot`) and llvm@18's own libc++ headers (`-nostdinc++ -isystem`): Apple
Clang's compile database names no SDK, and the SDK's libc++ is newer than clang-tidy 18 parses.

## The Windows tools

`tools/setup-windows.ps1` is the ONE list of Windows tools (`$Tools`: a command, its minimum, the
winget package and where its installer puts it). It runs on Windows PowerShell 5.1 and 7, as the
user and not elevated (`powershell -ExecutionPolicy Bypass -File tools\setup-windows.ps1`; the
installers that need an administrator raise UAC themselves). MSVC comes first: any Visual Studio
2026+ with `VC.Tools.x86.x64` (found by vswhere) and a Windows SDK counts; otherwise Build Tools 2026
is installed with the `VCTools` workload, or an existing Build Tools is modified to add it. Not
2022: Dawn's prebuilt Windows library is built with 2026's MSVC and calls STL internals
(`__std_rotate`, `__std_min_element_4u`, ...) that 2022's `msvcprt.lib` lacks, so every link
fails. Then winget installs what is missing or too old, a tool installed but off PATH (LLVM, NASM)
gets its directory first in the user PATH, and `python3` gets a real `python3.exe` beside
`python.exe` (Windows' own is a Store alias). clang-format and clang-tidy are LLVM 18 pinned to
`18.1.8`, and nasm is 2 pinned to `2.16.03` (libaom's configure refuses NASM 3; cmake/Codecs.cmake
then builds libaom without its assembly, and hands it Git for Windows' perl when none is on PATH);
an LLVM of another major in `Program Files\LLVM` stops the script rather than being replaced. Git
Bash (Git for Windows' `bin\bash.exe`, never `System32\bash.exe`, which is WSL) is where the
Makefile and `tools/*.sh` run, so a `*.sh` checked out with CRLF (Git for Windows' default
`core.autocrlf=true`, before `.gitattributes` said `*.sh text eol=lf`) is checked out again with LF
when it has no local change. Symlinks checked out as plain files are reported, not fixed (they need
Developer Mode and `core.symlinks`). Same flags as the other two: `--check`, `--list`, `--verify`
(the release preset in vcvars64's environment with `GE_GPU_REQUIRE=1`), `--quiet`. Windows builds
the release preset only: the prebuilt Dawn is a release library (cmake/Dawn.cmake stops an MSVC
debug build with the GPU on) and the sanitizers are GCC's and Clang's. CI's Windows row installs
only ccache (the runner image has the rest).

## Adding a dependency

Only when a milestone needs it (G4). Use `FetchContent_Declare` with `GIT_TAG` set to
a **release tag or full commit hash**, never a branch. Prefer a prebuilt release
archive with `URL_HASH SHA256=…` for heavy dependencies (wgpu-native) so CI does not
spend minutes compiling them. Record why it was chosen in `porting/research.md`. Each
dependency is linked only by the layer that owns it: SDL only by `ge_platform`, and
webgpu only by `ge_gpu`.

In the cloud container the proxy refuses GitHub's source archives (`/archive/refs/tags/...`,
codeload: 403) while release assets, `raw.githubusercontent.com/<owner>/<repo>/<commit>/<file>`
and `git clone` over HTTPS work: a one-header dependency is a `file(DOWNLOAD)` from the raw URL at
the tag's commit with its SHA-256 (`cmake/Cgltf.cmake`), one with no releases is cloned at a full
commit hash with a stamp file (`cmake/Quic.cmake`'s picotls). Include such libraries' headers
`SYSTEM` (the tree builds `-Wpedantic`).

## A short disk and a cold cache

- The debug test executables are ASan and static: link only those a task reaches (`make test
  T=<regex>`, precheck does the same), and when the disk is short delete the linked tests (they
  relink from the kept objects). With almost no room, a CPU-only change builds with `-DGE_GPU=OFF`
  and only its targets; say in the report that the full build was not
  run.
- The compiler cache outlives a container only through `tools/ccache-share.sh` (200 MB parts
  behind a manifest: the shared folder drops a file past about 500 MB); a warm debug build is a
  couple of minutes, and what is left is the links. Each build also takes main's debug objects as
  GitHub compiled them after the last merge (`pull`), so merging main in compiles only your change. `ccache --zero-stats` before a build makes
  `--show-stats` that build's own hits. A worktree shares the main checkout's `.cache/deps/` and
  hits the cache (`hash_dir=false` with `-fdebug-prefix-map`; `cmake/CompilerCache.cmake`).

## Flags

- `ge_fp` (determinism, travels to consumers) and `ge_flags` (hygiene, this tree only)
  are the only places compile options are set. Never add a flag on one
  target to work around something; fix the code.
- Never add `-ffast-math`, `-Ofast` or `-march=native` (they break cross-platform bits; see the
  `determinism` skill).
- **The instruction-set baseline** is `ge_isa` (`cmake/Fp.cmake`), linked by `ge_core` and
  published as `ge::isa`: on x86-64, `-march=x86-64-v3` (MSVC `/arch:AVX2`), so AVX2 is
  required; on ARM64, the compiler's default (NEON is baseline). It moves no bits because
  `ge_fp` keeps contraction off. Raising it is a decision for the maintainer: it drops CPUs.

## CI (`.github/workflows/ci.yml`)

Jobs: `scope` (the decision what runs, half a minute; every job waits for it alone, so nothing slow
goes in it), `gates` (clang-format, `tools/check-agents.sh`, libm, release-check, the changeset
rule, beside the heavy jobs), `gpl-audit` (the three licence audits side by side), `clang-syntax`
(Clang's warnings on a pull request's changed files, below), `linux-compile` and `linux-gcc` (the queue's compile: six
  runners each a share of the objects, then the link on their cache entries, `tools/queue-build.sh`),
`se-alone` (Shooter's Edge with one game's module, a runner a game, `make se-alone GAME=q3`), `lint` (clang-tidy), `test`
(macOS Clang and Linux GCC release; in the daily run and under `full-ci` also Linux x64 GCC debug
and Clang release, and Linux arm64 GCC), `windows` (MSVC), `packaging`
(`packaging.yml`, called), and `required`, the ONE check the ruleset requires. `fail-fast:
false`, so one row's golden failure shows alongside the others.

- **The matrix runs on main, not on pull requests** (Niclas, 2026-11-12): Linux is `make
  precheck`'s, run in the container before every push, so a pull request runs the gates, the audits and `clang-syntax` only and the
  merge queue adds `linux-gcc` and `se-alone`; a push to main runs `windows`, the macOS and Linux GCC release
  rows and `packaging` when the push reaches
  `engine/cli/ge`, `engine/play`, `engine/lab`, the templates or the build. A change to prose alone
  runs `gates` only. `full-ci` on a pull request runs everything the daily run does. The daily run's test rows run two at a time (`max-parallel`), so the queue keeps its runners. `required` passes when every job passed or was
  skipped by the rules, so a skipped row never leaves a check pending: a new job joins its
  `needs:`, never the ruleset. A failure only the queue sees ejects the pull request from the
  queue; fix it, push, and auto-merge queues it again.
- **Kept off the runners when it cannot change the answer** (`ci.yml`'s header): a newer push
  to a PR cancels its older run; main's push runs are NEVER cancelled, because a cancelled main
  run tells `main-red` nothing and, with main landing faster than the matrix runs, none ever
  finished (Windows and macOS breaks piled up unseen for a day, #730): they run one behind
  another, a later push replacing the one pending. The DAILY RUN (`ci.yml`'s schedule, 05:00 in Stockholm:
  both 03:00 and 04:00 UTC fire and the one that is 05:00 there that day runs while the other
  cancels itself; every row, the whole-tree lint, the whole packaging, in a concurrency group of
  its own that nothing cancels); a draft runs nothing until it is marked ready; a label other than
  `full-ci` runs the gates alone, in its own concurrency group, so it never cancels the run going;
  each queue run's `scope` cancels the queue runs whose group ref is gone (the queue rebuilt), so
  nobody cancels stale queue runs by hand any more; the heavy jobs time out at about twice their
  usual time. GitHub cannot cap a job kind by count (a concurrency group cancels its pending
  job), so there is no cap on macOS or Windows jobs.
- **The queue's compiler cache is `cache.yml`'s.** Every push to main compiles there what the queue
  compiles (`linux-gcc`'s build and each `se-alone` game) and saves it within minutes, because
  ci.yml's own runs on main wait for one another and lag several merges behind. Four runners share
  the whole tree's compile (`tools/queue-build.sh used`) and what they hand over is one tree's cache
  exactly. **A queue run compiles only what no queue run has compiled yet**: `tools/queue-build.sh take
  <artifact>` unpacks the entries the newest four queue runs handed over under that name (each
  `linux-compile` share its own sixth, `se-alone` its game, `web` its own), since a group holds the
  changes of those ahead of it and main's saved cache lacks them. A job that compiles in the queue
  takes before its build and hands over after it. Try a change to `cache.yml` by dispatching it on your branch, where it saves nothing. The caches share
  the repository's 10 GB, so each row keeps its two newest. A size limit a build fills
  (`ccache --show-stats`: cleanups above zero, size at the limit) evicts what the next run needs:
  raise it. `debug-objects.yml` compiles the debug preset for the
  development containers (`tools/ccache-share.sh pull` takes it). An entry is found by its compile
  line, so it builds at a container's path, as `c++`, through the launcher
  `cmake/CompilerCache.cmake` writes, and the locale stays out of the key; when a pulled cache
  misses, compare `CCACHE_DEBUG=1`'s `ccache-input-text` of one file on both sides. ccache
  evicts by age and `--cleanup` decides by its counters, so files unpacked into a cache are stamped
  now and cleaned up after twice (the first call only counts them). Linux jobs share their setup, `.github/actions/linux-setup`.
- **Kept fast**: ctest runs four cases at
  once (`CTEST_PARALLEL_LEVEL`; `make test` uses every core), the labs' smoke pass is
  `GE_LABS_SHARDS` (12) CTest cases (`labs_smoke_1`..`_12`, `labs --all --smoke --shard=I/N`) and
  the slow cases carry a `COST` so they start first. The debug+ASan row is five jobs: the tests
  (`tools/test-batches.sh` with `TEST_BATCHES_SKIP` leaving the slices out) and four quarters of the
  slices, one at a time (every fourth one CTest lists, so a new slice count never drops one), because in one job
  they passed the 150-minute limit; the daily run's tests job saves that row's compiler cache. Every row compiles through ccache (Windows' MSVC too, from
  ccache's pinned release), restored on every run and saved only from main (a pull request never
  writes the cache); `ccache --zero-stats` before the build makes the row's `--show-stats` that
  run's hits. The packaging jobs restore the release row's cache of their OS and build with Ninja
  into `build/release` like it, so the compile lines match. Locally, `cmake/CompilerCache.cmake`
  picks ccache up from PATH, `cmake/Linker.cmake` links with mold or LLD on Linux, and
  `tools/ccache-share.sh` carries a cloud container's compiler cache and deps to the next one,
  in parts the shared folder keeps (docs/architecture.md § Build has the measurements). On a pull
  request `lint` checks only what the change reaches (`tools/lint.sh BUILD BASE`: each changed
  `.cpp`, and each `.cpp` whose object includes a changed header, read off Ninja's deps); a
  change to `.clang-tidy`, `tools/lint.sh` or the CMake lints everything (main is never linted
  again after the queue).
- **MSVC's int-to-float warning without MSVC** (`tools/msvc-narrowing.mjs`, run by `make
  clang-syntax` after the check below, precheck's `narrowing` gate): `return on ? 5 : 10;` as a
  float is C4244 on Windows, and no GCC or Clang flag has it, since both see that the values
  fit. A clang-query over the same changed files finds an integer worked out at run time that is
  returned, assigned, passed or initialises a float with no cast. Write `5.0f : 10.0f`. The same gate
  refuses `const auto [first, count] = runs[i]` over a pair of 32-bit numbers: MSVC compiles it and
  then reads both as one index, a crash only Windows has. Read the two apart.
- **Clang's warnings without a Clang build** (`tools/clang-syntax.mjs`, `make clang-syntax`,
  precheck's `clang-syntax` gate): the tree is compiled with GCC before a push and in the queue,
  and Apple Clang meets it only on main, so a warning GCC does not have (`-Wunused-const-variable`
  on a constant in a `.cpp`, a float read as a bool, `-Wbitwise-instead-of-logical`) used to
  break main's macOS build. The check runs Clang's front end (`-fsyntax-only`, the tree's warnings,
  `-Werror`; about a second a file) over each changed `.cpp` and, for each changed header, the
  nearest `.cpp` that includes it (found from the tree's own `#include` lines). Its flags come from
  `build/clang`, the `clang` preset CONFIGURED and never built, because targets get flags by
  compiler (`$<CXX_COMPILER_ID:Clang,AppleClang>`): a GCC compile database run through Clang
  reports warnings the Clang build turns off. Generated headers come from the built directory
  (`--headers-from`, precheck and the queue's `linux-gcc`) or are made on the spot when no
  program stands behind them (`--generate`, the pull request's job); a file that needs one that
  is missing is counted as not checked, not failed. A flag given to Clang alone in CMake is
  therefore honoured here; a new such flag needs no change to the check. A new slow test: give it a `COST`; never cut a row to save time without
  saying what it covered and where that coverage went.

- **Public repo**: workflows use `permissions:` scoped to the minimum (`contents: read`
  by default). Credentials are only `${{ secrets.NAME }}`. Never echo a secret, never
  put one in `env:` at workflow level, and never take secrets in a `pull_request_target`
  job that checks out PR code. GitHub refuses `pull_request_target` here altogether (a public
  repository with no Actions policy allowing it: every run ends in `startup_failure`); a workflow
  that acts on pull request events uses `pull_request` and skips forks (`queue.yml`).
- Pin third-party actions to a major version tag from a trusted publisher. Prefer
  `actions/*`.
- A new OS or compiler row is a promise of the same bits there too.
