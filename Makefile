# The everyday commands. CMake is the build; this file only names its calls.
# PRESET=debug (default: sanitizers on) or PRESET=release.
PRESET ?= debug
# Tracked AND new (untracked, not ignored) files, so a file not yet `git add`ed is formatted too.
SOURCES := $(shell git ls-files --cached --others --exclude-standard '*.cpp' '*.hpp' 2>/dev/null)

.PHONY: setup run build build-lean test fmt fmt-check lint clang-syntax agents-check clean-room lift similarity gpl-audit gpl-trace gpl-tree index find lessons labs lab sim play labs-smoke \
	bot-video bot-why \
	labs-digests libm-check se-games-check release-check manual mapsdk-check shaders-check precheck ge clean

# A new machine, once: the platform's setup script installs every tool the build needs
# (tools/setup-macos.sh, tools/setup-ubuntu.sh with sudo, tools/setup-windows.ps1); rerunning it
# installs only what is missing or too old.
setup:
	@case "$$(uname -s)" in \
	  Darwin) tools/setup-macos.sh ;; \
	  Linux) if [ "$$(id -u)" = 0 ]; then tools/setup-ubuntu.sh; else sudo tools/setup-ubuntu.sh; fi ;; \
	  MINGW*|MSYS*|CYGWIN*) powershell -ExecutionPolicy Bypass -File tools/setup-windows.ps1 ;; \
	  *) echo "make setup: no setup script for $$(uname -s); README.md § Run a game lists what the build needs." >&2; exit 1 ;; \
	esac

# A game in its window: make run:<game> builds only that game's executable, on the release preset
# (RUN_PRESET=debug for the sanitizers), then runs it with ARGS: make run:fall_line ARGS=--bot,
# make run:shooters_edge ARGS="+set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic +map dm6".
# `make run` lists the games.
# A game whose window has a short name of its own sits at the build's root under it (RUN_EXE_<game>).
GAMES := $(notdir $(wildcard games/*))
RUN_EXE_shooters_edge := se
RUN_PRESET ?= release
run:
	@echo "make run:<game> builds a game and opens its window; the games: $(GAMES)"
	@echo "make quake, make quake2, make quake3 build one classic game alone and open it (make build:quake only builds)"
	@echo "make run:hub runs the hub on this machine (games/shooters_edge/hub/hub.cfg): http://localhost:28080/"

# The hub on this machine (docs/hub.md § Hosting it): make run:hub builds Shooter's Edge's hub
# (sehub) and runs it in build/$(RUN_PRESET)/ (its archive and pictures kept there), reading
# HUB_CFG: every server hosted here and every recording the window makes show at
# http://localhost:28080/. make run:hub HUB_CFG=~/my-hub.cfg ARGS=--http=8080 runs another.
HUB_CFG ?= games/shooters_edge/hub/hub.cfg
run\:hub:
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target shooters_edge_hub_bin
	@tools/ccache-share.sh save
	cd build/$(RUN_PRESET) && ./sehub --cfg=$(abspath $(HUB_CFG)) $(ARGS)

run\:%:
	@[ -d games/$* ] || { echo "make run:$*: no game named $*; the games: $(GAMES)." >&2; exit 1; }
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target $*
	@tools/ccache-share.sh save
	build/$(RUN_PRESET)/$(or $(RUN_EXE_$*),games/$*/$*) $(ARGS)

# One classic game alone, as its own client (Shooter's Edge built with only that game's module,
# SE_GAMES: the window starts the game at once, with no SELECT GAME): make quake, make quake2,
# make quake3 build it and open its window; make build:quake only builds it. Each has a build
# folder of its own (build/$(RUN_PRESET)-<id>), so switching games rebuilds nothing, and its
# engine objects come from the compiler cache. ARGS goes to the game:
#   make quake3 ARGS="+set fs_basedir_q3 ~/Games/Quake\ 3 +map q3dm17"
ONE_GAMES := quake quake2 quake3
ONE_GAME_ID_quake := q1
ONE_GAME_ID_quake2 := q2
ONE_GAME_ID_quake3 := q3
ONE_GAME_DIR = build/$(RUN_PRESET)-$(ONE_GAME_ID_$*)
.PHONY: $(ONE_GAMES)
$(ONE_GAMES): %: run\:%

$(addprefix build\:,$(ONE_GAMES)): build\:%:
	@tools/ccache-share.sh restore
	@[ -f $(ONE_GAME_DIR)/build.ninja ] || cmake --preset $(RUN_PRESET) -B $(ONE_GAME_DIR) -DSE_GAMES=$(ONE_GAME_ID_$*)
	cmake --build $(ONE_GAME_DIR) --target shooters_edge
	@tools/ccache-share.sh save

$(addprefix run\:,$(ONE_GAMES)): run\:%: build\:%
	$(ONE_GAME_DIR)/se $(ARGS)

# A new cloud container first takes the shared build caches (tools/ccache-share.sh: the compiler
# cache and .cache/deps; a no-op elsewhere and once the local caches have entries), and a good
# build puts them back for the next container (in the background, at most every half hour).
build:
	@tools/ccache-share.sh restore
	tools/configure.sh $(PRESET)
	cmake --build --preset $(PRESET)
	@tools/ccache-share.sh save

# Everything but the test executables: every object, every library and every program, as
# precheck's wide build has it. The debug preset's test executables are about 200 MB each under
# ASan, more than a cloud container's disk holds at once; `make test T=<regex>` and precheck link
# the ones they run. The session's start (tools/session-start.sh) builds this.
build-lean:
	@tools/ccache-share.sh restore
	tools/configure.sh $(PRESET)
	ninja -C build/$(PRESET) -t targets all | awk -F': ' \
	  '$$2 ~ /^(C|CXX)_COMPILER|_LIBRARY_LINKER/ { print $$1 } $$2 ~ /_EXECUTABLE_LINKER/ && $$1 !~ /^tests\// { print $$1 }' | \
	  grep -v '^/' | xargs ninja -C build/$(PRESET)
	@tools/ccache-share.sh save

# Every test case in parallel, one per core (CTEST_PARALLEL_LEVEL overrides). T=<regex> runs only
# the tests it names and builds only their targets (each test is its own executable).
T ?=
test:
	@tools/ccache-share.sh restore
	tools/configure.sh $(PRESET)
	@if [ -n "$(T)" ]; then \
	  targets=$$(ctest --preset $(PRESET) -N -R "$(T)" | sed -n 's/^ *Test *#[0-9]*: *//p' | sed 's/^labs_smoke.*/labs/' | sort -u); \
	  [ -n "$$targets" ] || { echo "make test: no test matches T=$(T); ctest --preset $(PRESET) -N lists them." >&2; exit 1; }; \
	  cmake --build --preset $(PRESET) --target $$targets; \
	else cmake --build --preset $(PRESET); fi
	@tools/ccache-share.sh save
	ctest --preset $(PRESET) $(if $(T),-R "$(T)") -j $${CTEST_PARALLEL_LEVEL:-$$(nproc 2>/dev/null || sysctl -n hw.ncpu)}

fmt:
	clang-format -i $(SOURCES)

fmt-check:
	clang-format --dry-run --Werror $(SOURCES)

# clang-tidy's bug-finding checks, in parallel. BASE=origin/main lints only what the change since
# that ref can reach (CI's lint on a pull request): make lint BASE=origin/main.
BASE ?=
lint: build
	tools/lint.sh build/$(PRESET) $(BASE)

# Clang's front end (-fsyntax-only, the tree's warnings, -Werror) over every file, or over what
# the change since BASE reaches: the warnings GCC does not have and the macOS build does. It
# configures build/clang and builds nothing but the generated headers (tools/clang-syntax.mjs);
# HEADERS=build/debug reads those from a built directory instead, so every file is checked.
HEADERS ?=
clang-syntax:
	node tools/clang-syntax.mjs build/clang --configure \
	  $(if $(HEADERS),--headers-from=$(HEADERS),--generate) $(if $(BASE),--base=$(BASE))

# Every embedded WGSL shader compiled by Tint offline, every entry point (cmake/Wgsl.cmake): a
# shader error fails here with its file and line, no GPU needed. Needs GE_GPU (Dawn's tint).
shaders-check:
	tools/configure.sh $(PRESET)
	cmake --build --preset $(PRESET) --target shaders_check

agents-check:
	tools/check-agents.sh

# Before every push: CI's cheap gates in order, stopping at the first red one (format, agents,
# libm, fragments, build, lint and the tests the change reaches since BASE, default origin/main).
precheck:
	tools/precheck.sh build/$(PRESET) $(PRESET) $(or $(BASE),origin/main)

libm-check:
	tools/check-libm.sh

# The labs (docs/labs.md, skill: labs). `labs` lists them; `lab` runs one:
#   make lab LAB=level ARGS="--seeds=38,7"     (ARGS=--help for its flags)
# `labs-smoke` is CI's labs_smoke case; `labs-digests` rewrites its baseline (a reviewed change).
LABS = build/$(PRESET)/labs
LAB ?=
labs: build
	$(LABS)

lab: build
	$(LABS) $(LAB) $(ARGS)

# Fall Line's headless sim CLI is the `sim` lab: make sim SEEDS=1,2,38 (empty: the reference seeds).
# Fall Line is switched off by default (GE_FALL_LINE, docs/goals/M99.md): configure with
# -DGE_FALL_LINE=ON for `sim`, `play` and `run:fall_line`.
SEEDS ?=
sim: build
	$(LABS) sim $(if $(SEEDS),--seeds=$(SEEDS)) $(ARGS)

# A 4on4 of Shooter's Edge's bots played, recorded and rendered as an .mkv (~/Downloads by
# default): make bot-video ARGS="--map=e1m2 --seed=2 --features-red=-hop" (tools/bot-match-video.sh).
bot-video:
	tools/bot-match-video.sh $(ARGS)

# Why a bot did something at a moment of a match video, from its decision log (the newest one by
# default): make bot-why ARGS="--bot=red2 --at=4:12 [--video=<name>]" (tools/bot-why.sh).
bot-why:
	tools/bot-why.sh $(ARGS)

# The play protocol on stdio (Fall Line's `play` executable, engine/play/main.hpp): the build's
# output goes to stderr, so stdout is the protocol alone. ARGS="--seed=38 --rivals=3", or a
# command: ARGS="sim --seeds=38", ARGS="replay runs/fall_line-38.inputs".
play:
	@$(MAKE) --no-print-directory build >&2
	@test -x build/$(PRESET)/play || { echo "make play: Fall Line is switched off (GE_FALL_LINE, docs/goals/M99.md); cmake --preset $(PRESET) -DGE_FALL_LINE=ON brings it back." >&2; exit 2; }
	@build/$(PRESET)/play $(ARGS)

labs-smoke: build
	$(LABS) --all --smoke --repeat=2 --quiet --check-digests=tests/digests

labs-digests: build
	$(LABS) --all --smoke --quiet --write-digests=tests/digests

# Discovery (AGENTS.md § Finding things). `index` writes docs/index.md (gitignored) from every file's ge:
# tags; `find` searches the files, the skills and their lessons: make find Q="noise heightfield".
# `lessons` reads the skills' lessons: make lessons ARGS="port --scope=engine/core". `index` also
# writes docs/lab-list.md (gitignored), the labs' table, from every LabSpec, and docs/roadmap.md
# (gitignored), the milestone table, from the rows' files in docs/goals/.
index:
	node tools/agents-index.mjs --write
	node tools/check-labs.mjs
	node tools/check-goals.mjs

find:
	node tools/agents-index.mjs --find $(Q)

lessons:
	node tools/skill-lessons.mjs $(ARGS)

# The clean room's checks (skill: clean-room): ARGS="screen --source=<source.md> <answers.md>",
# "questions <questions.md>", "guard", "check", "licence <path>" or "selftest".
clean-room:
	node tools/clean-room.mjs $(ARGS)

# Lifting code between directories (skill: lift): ARGS="plan <from>... --to=<dir>" says whether
# it moves directly or only through a clean room; similarity ARGS="compare --source=<path>
# --ours=<path>" scores a rewrite against the code it replaces, function by function.
lift:
	node tools/lift.mjs $(ARGS)
similarity:
	node tools/similarity.mjs $(ARGS)

# Every MPL-2.0 file against every GPL source in .agents/skills/lift/gpl-sources.json, fetched
# into .cache/gpl-sources/ (CI's gpl-audit job; precheck when the change reaches MPL C or C++).
gpl-audit:
	node tools/similarity.mjs audit --fetch $(ARGS)

# Every file of our GPL directories against the same sources: a rewrite must not be traceable to
# what it was written from (lift skill § 7; CI's gpl-audit job, precheck on the changed files).
gpl-trace:
	node tools/similarity.mjs audit --fetch --side=gpl $(ARGS)

# Our own code across the licence line: MPL-2.0 files against our GPL directories, GPL-2.0 against
# GPL-3.0 (lift skill § The tree audit; CI's gpl-audit job whole, precheck on the changed files).
gpl-tree:
	node tools/similarity.mjs tree $(ARGS)

# The ge command line (engine/cli, skill: agent-interface), the tool game repos run:
#   make ge ARGS="new ../snow-racer"     scaffold a game repo against this engine's version
# A game repo runs its own (`make agents-check` there is `ge doctor`).
ge: build
	build/$(PRESET)/ge $(ARGS)

# The porting working area's targets (make golden, make golden-libm), while it exists.
-include porting/porting.mk

# The player's reference manual (docs/console.md § The reference manual): build/manual/user-manual.html
# from the window's and the dedicated server's own registrations (tools/manual.sh: GE_MANUAL_GAME
# the game the window loads, by default Quake's shareware release; MANUAL_OUT another folder).
manual:
	PRESET=$(PRESET) tools/manual.sh

# The release plumbing (docs/publishing.md): fragments valid, tools tested,
# and the version the next release would get (none right after a release).
release-check:
	python3 -m unittest tools/release_test.py
	python3 tools/release.py check
	@echo "next release: $$(python3 tools/release.py bump 2>/dev/null || echo 'none (no fragments in .changes/unreleased/)')"

# The map SDK's tests (tools/mapsdk, docs/levels.md § The map SDK): its geometry, .map text and
# whole-map changes, and the example built by `ge map export` when a ge is built.
mapsdk-check:
	python3 -m unittest discover -s tools/mapsdk -p 'test_*.py'

# Shooter's Edge's licence for every SE_GAMES subset (no module, each alone, all), held to each
# module's SPDX line, in CMake's script mode: nothing is configured or built.
se-games-check:
	cmake -P tools/check-se-games.cmake

clean:
	rm -rf build
