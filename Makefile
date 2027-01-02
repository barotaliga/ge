# The everyday commands. CMake is the build; this file only names its calls.
# PRESET=debug (default: sanitizers on) or PRESET=release.
PRESET ?= debug
# Tracked AND new (untracked, not ignored) files, so a file not yet `git add`ed is formatted too.
SOURCES := $(shell git ls-files --cached --others --exclude-standard '*.cpp' '*.hpp' 2>/dev/null)

.PHONY: help setup run build build-lean test fmt fmt-check lint clang-syntax agents-check dead-code odr-check test-coverage clean-room lift similarity gpl-audit gpl-trace gpl-tree index find lessons labs lab sim play labs-smoke \
	bot-video bot-why bot-judge \
	labs-digests libm-check se-games-check release-check manual mapsdk-check shaders-check precheck ge clean clean-everything

# make help (and a bare make): every target, one line each. A new target adds its line here.
define HELP_TEXT
Play
  make run                    list the games and the programs make run:<name> starts
  make run:<game>             build a game on RUN_PRESET (release) and open it: run:shooters_edge, run:fall_line
  make quake | quake2 | quake3 | doom  one classic game alone, built and opened (make build:quake3 only builds)
  make run:hub                the hub on this machine, http://localhost:28080/ (HUB_WEB=0 skips the web build)
  make run:server|tv|forward|proxy  Shooter's Edge's dedicated server, TV node, forward, proxy (build:<name> only builds)
  make build:web              the browser viewer and player (installs Emscripten once)
  make play                   an agent at the controls: the play protocol on stdio

Command lines and install (INSTALL_DIR, default ~/.local/bin)
  make cli                    build ge, secli and sebot on RUN_PRESET (make sebot: the bots alone)
  make ge ARGS="..."          run ge from the PRESET build (ge help lists its commands)
  make install                the games (se, quake, quake2, quake3) and the CLIs (ge, secli, sebot) on PATH
  make install:<name>         one: shooters_edge, quake, quake2, quake3, cli, server, tv, forward, proxy, hub, fall_line
  make uninstall              remove every command make install put in INSTALL_DIR

Build and test (PRESET=debug by default, PRESET=release)
  make setup                  this machine's setup script, once
  make build | build-lean     everything | everything but the test executables
  make test [T=<regex>]       build and run the tests (T: only those it names)
  make precheck               the gates before every push (~40 s)
  make fmt | fmt-check        clang-format in place | the check CI runs
  make lint | clang-syntax    clang-tidy | Clang's warnings (BASE=origin/main: only what the change reaches)
  make agents-check           the repository's structure, tags and skills
  make libm-check | dead-code | odr-check | test-coverage | shaders-check | se-games-check | mapsdk-check | release-check
  make clean                  remove old build files, keep settings, saves and recordings (DRY=1 only says what)
  make clean-everything       delete all of build/, your files in it too (asks for CONFIRM=yes)

Labs, bots and debugging
  make labs | lab LAB=<id> ARGS="..."   list the labs | run one
  make labs-smoke | labs-digests        every lab at its smoke flags against tests/digests/ | rewrite the digests
  make sim SEEDS=<n>          the bot down a seed (Fall Line)
  make bot-video | bot-why    a bot match video | why a bot did something (bots skill)
  make bot-judge JUDGE=+trial a change to a bot before and after, and head to head, by map

Finding things and docs
  make find Q="words"         files, skills, lessons and the porting map matching any word
  make index                  write docs/index.md, docs/lab-list.md, docs/roadmap.md
  make lessons ARGS="..."     a skill's lessons, filtered
  make manual                 the player's manual: build/manual/user-manual.html

Licences
  make lift | clean-room | similarity   the licence gate's tools (lift and clean-room skills)
  make gpl-audit | gpl-trace | gpl-tree the GPL audits

Porting (working area)
  make golden | golden-libm | ledger    regenerate the golden tables | the porting ledgers' counts
endef
export HELP_TEXT
help:
	@echo "$$HELP_TEXT"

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
	@echo "make quake, make quake2, make quake3, make doom build one classic game alone and open it (make build:quake only builds)"
	@echo "make run:hub runs the hub on this machine (games/shooters_edge/hub/hub.cfg): http://localhost:28080/"
	@echo "make run:server, run:tv, run:forward, run:proxy run Shooter's Edge's dedicated server, TV node, forward and proxy here (ARGS=--help lists each one's flags)"
	@echo "make build:web builds the web viewer and player the hub's Watch, Demo and Play pages serve (installs Emscripten once)"
	@echo "make cli builds ge, secli and sebot (make sebot the bots alone); make install puts the games and the CLIs on PATH (install:<game>, install:quake3, install:cli, install:server...; INSTALL_DIR=$(INSTALL_DIR))"

# THE HEADLESS PROGRAMS ON THIS MACHINE (docs/hub.md § Hosting it): make build:<tool> builds one on
# RUN_PRESET, make run:<tool> builds it and runs it in build/$(RUN_PRESET)/ with ARGS. With no ARGS
# each starts the way this machine's hub (make run:hub) finds it: the dedicated server on 27500
# with three bots (on dm2 of QUAKE_DIR, Quake's install, when there is one), a TV node watching it (its browser stream on TCP 27951), a forward that takes
# browsers' pages to the servers here (WebTransport on UDP 4433, WebSocket on TCP 4434), a proxy
# in front of the server on 27700; the TV node and the forward report to the hub's master
# (HUB_MASTER). The bots are clients of their own (sebot, docs/sebot.md): SERVER_BOTS of them join
# once the server is up and leave with it (0: none). ARGS=--help lists a tool's flags; any ARGS replace the defaults whole.
TOOLS := hub server tv forward proxy
TOOL_TARGET_hub := shooters_edge_hub_bin
TOOL_TARGET_server := shooters_edge_dedicated
TOOL_TARGET_tv := shooters_edge_setv
TOOL_TARGET_forward := shooters_edge_sefwd
TOOL_TARGET_proxy := shooters_edge_seproxy
TOOL_EXE_server := sesv
TOOL_EXE_tv := setv
TOOL_EXE_forward := sefwd
TOOL_EXE_proxy := seproxy
HUB_MASTER ?= 127.0.0.1:27900
# Quake's install (the folder holding id1/): the server's game and the hub's packs.
QUAKE_DIR ?= $(wildcard $(HOME)/Games/Quake)
TOOL_ARGS_server := --port=27500 $(if $(QUAKE_DIR),--root=$(QUAKE_DIR) --map=dm2)
TOOL_ARGS_tv := --port=27950 --watch=127.0.0.1:27500 --web=27951 --master=$(HUB_MASTER)
TOOL_ARGS_forward := --port=27800 --allow=127.0.0.1:27500-27505,127.0.0.1:27910,127.0.0.1:27960 \
  --webtransport=4433 --websocket=4434 --master=$(HUB_MASTER)
TOOL_ARGS_proxy := --port=27700 --server=127.0.0.1:27500
SERVER_BOTS ?= 3
.PHONY: $(addprefix build\:,$(TOOLS) web) $(addprefix run\:,$(TOOLS))

$(addprefix build\:,$(TOOLS)): build\:%:
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target $(TOOL_TARGET_$*)
	@tools/ccache-share.sh save

# The build step is a sub-make, not a prerequisite: macOS's make 3.81 does not resolve an escaped
# colon in a static pattern's prerequisite.
# The server keeps the shell's process id (exec), so the bots' --parent is the server's.
run\:server:
	@$(MAKE) --no-print-directory build:server $(if $(ARGS),,$(if $(filter-out 0,$(SERVER_BOTS)),sebot))
	cd build/$(RUN_PRESET) || exit 1; $(if $(ARGS),,$(if $(filter-out 0,$(SERVER_BOTS)),(sleep 2; \
	  exec ./sebot connect 127.0.0.1:27500 --count=$(SERVER_BOTS) --team= \
	  $(if $(QUAKE_DIR),--basedir=$(QUAKE_DIR)) --parent=$$$$) & )) \
	  exec ./sesv $(or $(ARGS),$(TOOL_ARGS_server))

$(addprefix run\:,tv forward proxy): run\:%:
	@$(MAKE) --no-print-directory build:$*
	cd build/$(RUN_PRESET) && ./$(TOOL_EXE_$*) $(or $(ARGS),$(TOOL_ARGS_$*))

# The web viewer and player (docs/hub.md § Watching in a browser, § Playing in a browser): the
# engine built by Emscripten (tools/emsdk.sh installs it once into .cache/deps/emsdk) into
# build/web/shooters_edge_viewer/, the folder a hub's hub_viewer serves.
build\:web:
	@dir=$$(tools/emsdk.sh) && EMSDK="$$dir" bash -c '. "$$EMSDK/emsdk_env.sh" >/dev/null 2>&1 && \
	  { [ -f build/web/build.ninja ] || cmake --preset web; } && cmake --build build/web'

# The hub on this machine (docs/hub.md § Hosting it): make run:hub builds Shooter's Edge's hub
# (sehub) and runs it in build/$(RUN_PRESET)/ (its archive and pictures kept there), reading
# HUB_CFG: every server hosted here and every recording the window makes show at
# http://localhost:28080/, and its master lists the TV nodes and forwards that make run:tv and
# make run:forward start. With HUB_WEB=1 (the default) it first builds the web viewer and player
# (make build:web) and serves them from build/$(RUN_PRESET)/hub-viewer/: the Watch and Demo pages
# then draw the match in the page and the Play page plays a map there. HUB_WEB=0 skips the web build.
# ITS GAMES are the ones loaded in Shooter's Edge on this machine (SELECT GAME), each read from the
# folder picked there; one not loaded there is taken from its usual folder when that is there
# (QUAKE_DIR, QUAKE2_DIR, QUAKE3_DIR, RTCW_DIR below).
# It also builds the TV node the hub starts on a community relay's match (setv, hub_relays) and,
# with HUB_FORWARD=1 (the default), runs a forward beside the hub for as long as it runs (sefwd on
# 27800, pages on 4433 and 4434, listed on the hub's master, any destination), so every server
# card, this machine's and the community's, shows Play here. HUB_FORWARD=0 leaves it out (then
# make run:forward is the one that reaches only this machine's servers).
# With HUB_LINKS=1 (the default) it builds the game and its command line too and registers the
# pages' Join, Spectate and Open in the game links with this machine (secli link register; each
# run points them at this build): without that a browser does nothing on them. HUB_LINKS=0 leaves
# the machine's links as they are.
# make run:hub HUB_CFG=~/my-hub.cfg ARGS=--http=8080 runs another.
HUB_CFG ?= games/shooters_edge/hub/hub.cfg
HUB_WEB ?= 1
HUB_FORWARD ?= 1
HUB_LINKS ?= 1
HUB_VIEWER := build/$(RUN_PRESET)/hub-viewer
# The usual folders of the games, linked by game id in HUB_CONTENT when they are there: where the
# hub takes a game that is not loaded in Shooter's Edge from (docs/hub.md § Several games on one
# hub). A game with neither is still listed, with the plain pages and nothing to draw.
QUAKE2_DIR ?= $(HOME)/Games/Quake 2
QUAKE3_DIR ?= $(HOME)/Games/Quake 3
RTCW_DIR ?= $(HOME)/Games/rtcw
HUB_CONTENT := build/$(RUN_PRESET)/hub-content
HUB_FORWARD_ARGS := --port=27800 --open --webtransport=4433 --websocket=4434 --master=$(HUB_MASTER)
run\:hub:
	@$(MAKE) --no-print-directory build:hub build:tv $(if $(filter 1,$(HUB_FORWARD)),build:forward) \
	  $(if $(filter 1,$(HUB_WEB)),build:web)
	@if [ "$(HUB_LINKS)" = 1 ]; then \
	  cmake --build --preset $(RUN_PRESET) --target shooters_edge shooters_edge_cli && \
	  { build/$(RUN_PRESET)/secli link register || \
	    echo "make run:hub: the pages' Join and Spectate links could not be registered on this machine, so they open nothing; Play here still plays in the page" >&2; }; \
	fi
	@if [ "$(HUB_WEB)" = 1 ]; then \
	  mkdir -p $(HUB_VIEWER) && find $(HUB_VIEWER) -maxdepth 1 -type l -delete && \
	  for f in $(abspath build/web/shooters_edge_viewer)/*; do ln -s "$$f" $(HUB_VIEWER)/; done; \
	fi
	@mkdir -p $(HUB_CONTENT) && find $(HUB_CONTENT) -maxdepth 1 -type l -delete; \
	hold() { if [ -d "$$2/$$3" ]; then ln -sfn "$$(cd "$$2" && pwd)" "$(HUB_CONTENT)/$$1"; fi; }; \
	hold q1 "$(QUAKE_DIR)" id1; hold q2 "$(QUAKE2_DIR)" baseq2; \
	hold q3 "$(QUAKE3_DIR)" baseq3; hold rtcw "$(RTCW_DIR)" main
	cd build/$(RUN_PRESET) && \
	  $(if $(filter 1,$(HUB_FORWARD)),{ ./sefwd $(HUB_FORWARD_ARGS) > forward.log 2>&1 & fwd=$$!; \
	    trap 'kill $$fwd 2>/dev/null' EXIT INT TERM; \
	    echo "make run:hub: a forward for Play here (sefwd, pid $$fwd, log build/$(RUN_PRESET)/forward.log)"; } &&) \
	  ./sehub --cfg=$(abspath $(HUB_CFG)) --content=local:$(abspath $(HUB_CONTENT)) \
	  $(if $(filter 1,$(HUB_WEB)),--viewer=$(abspath $(HUB_VIEWER))) $(ARGS)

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
ONE_GAMES := quake quake2 quake3 rtcw doom
ONE_GAME_ID_quake := q1
ONE_GAME_ID_quake2 := q2
ONE_GAME_ID_quake3 := q3
ONE_GAME_ID_rtcw := rtcw
ONE_GAME_ID_doom := doom
ONE_GAME_DIR = build/$(RUN_PRESET)-$(ONE_GAME_ID_$*)
.PHONY: $(ONE_GAMES)
$(ONE_GAMES): %:
	@$(MAKE) --no-print-directory run:$*

$(addprefix build\:,$(ONE_GAMES)): build\:%:
	@tools/ccache-share.sh restore
	@[ -f $(ONE_GAME_DIR)/build.ninja ] || cmake --preset $(RUN_PRESET) -B $(ONE_GAME_DIR) -DSE_GAMES=$(ONE_GAME_ID_$*)
	cmake --build $(ONE_GAME_DIR) --target shooters_edge
	@tools/ccache-share.sh save

$(addprefix run\:,$(ONE_GAMES)): run\:%:
	@$(MAKE) --no-print-directory build:$*
	$(ONE_GAME_DIR)/se $(ARGS)

# Shooter's Edge with one game's module and no other, every binary that game has (GAME=q1, q3,
# rtcw or doom), release, so no shared file comes to need a module's code: the merge queue's `se-alone`
# jobs (ci.yml), whose compiler cache cache.yml fills by the same target. Without Quake there is no
# `sebot`; Return to Castle Wolfenstein has no classic protocol module, so its shell's client links
# everything it reads itself.
SE_ALONE_q1 := shooters_edge shooters_edge_dedicated shooters_edge_setv sebot shooters_edge_hub_bin
SE_ALONE_q3 := shooters_edge shooters_edge_dedicated shooters_edge_setv shooters_edge_hub_bin shooters_edge_cli
SE_ALONE_rtcw := shooters_edge shooters_edge_dedicated
SE_ALONE_doom := shooters_edge
.PHONY: se-alone
se-alone:
	@[ -n "$(SE_ALONE_$(GAME))" ] || { echo "make se-alone: GAME='$(GAME)' names no game built alone; next: make se-alone GAME=q1 (or q3, rtcw, doom)" >&2; exit 1; }
	cmake --preset release -B build/release-alone-$(GAME) -DSE_GAMES=$(GAME)
	cmake --build build/release-alone-$(GAME) --target $(SE_ALONE_$(GAME))

# The command lines on RUN_PRESET: make cli builds ge (engine/cli/ge), Shooter's Edge's player CLI
# (secli, engine/cli/game) and the standalone bots (sebot, bot/, docs/sebot.md) at
# build/$(RUN_PRESET)/; make sebot builds sebot alone.
CLIS := ge secli sebot
CLI_TARGET_ge := ge
CLI_TARGET_secli := shooters_edge_cli
CLI_TARGET_sebot := sebot
.PHONY: cli sebot
cli:
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target $(foreach c,$(CLIS),$(CLI_TARGET_$(c)))
	@tools/ccache-share.sh save

sebot:
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target sebot
	@tools/ccache-share.sh save

# ON THE PATH: make install:<name> builds a program on RUN_PRESET and puts a command for it in
# INSTALL_DIR (default ~/.local/bin). The command is a two-line script that runs the built program
# where it lies, since the programs find their mods, sibling programs and the engine's tree beside
# the build; so rebuilding (make run:<game>, make quake) updates what is installed, and `make
# clean` breaks it until the next install. make install does the games and the CLIs; make
# uninstall removes every command it can put there.
#   install:shooters_edge  se          install:quake, install:quake2, install:quake3  quake, quake2, quake3
#   install:cli            ge, secli, sebot   install:server, :tv, :forward, :proxy, :hub    sesv, setv, sefwd, seproxy, sehub
#   install:fall_line      fall_line (needs a build with -DGE_FALL_LINE=ON)
INSTALL_DIR ?= $(HOME)/.local/bin
INSTALL_GAMES := shooters_edge $(ONE_GAMES)
TOOL_EXE_hub := sehub
# $(call install_cmd,<command>,<program>): the script INSTALL_DIR/<command> that runs <program>.
define install_cmd
	@mkdir -p "$(INSTALL_DIR)"
	@printf '#!/bin/sh\n# Installed by make install in %s\nexec "%s" "$$@"\n' "$(CURDIR)" "$(abspath $(2))" > "$(INSTALL_DIR)/$(1)"
	@chmod +x "$(INSTALL_DIR)/$(1)"
	@echo "installed $(INSTALL_DIR)/$(1) -> $(abspath $(2))"
	@case ":$$PATH:" in *":$(INSTALL_DIR):"*) ;; *) echo "make install: $(INSTALL_DIR) is not on PATH; next: add it to your shell's profile (export PATH=\"$(INSTALL_DIR):\$$PATH\")" ;; esac
endef
.PHONY: install uninstall install\:cli install\:shooters_edge install\:fall_line \
	$(addprefix install\:,$(ONE_GAMES) $(TOOLS))
install: $(addprefix install\:,$(INSTALL_GAMES)) install\:cli

install\:shooters_edge install\:fall_line: install\:%:
	@tools/ccache-share.sh restore
	@[ -f build/$(RUN_PRESET)/build.ninja ] || cmake --preset $(RUN_PRESET)
	cmake --build --preset $(RUN_PRESET) --target $*
	@tools/ccache-share.sh save
	$(call install_cmd,$(or $(RUN_EXE_$*),$*),build/$(RUN_PRESET)/$(or $(RUN_EXE_$*),games/$*/$*))

$(addprefix install\:,$(ONE_GAMES)): install\:%:
	@$(MAKE) --no-print-directory build:$*
	$(call install_cmd,$*,$(ONE_GAME_DIR)/se)

$(addprefix install\:,$(TOOLS)): install\:%:
	@$(MAKE) --no-print-directory build:$*
	$(call install_cmd,$(TOOL_EXE_$*),build/$(RUN_PRESET)/$(TOOL_EXE_$*))

install\:cli: cli
	$(call install_cmd,ge,build/$(RUN_PRESET)/ge)
	$(call install_cmd,secli,build/$(RUN_PRESET)/secli)
	$(call install_cmd,sebot,build/$(RUN_PRESET)/sebot)

uninstall:
	@for c in se fall_line $(ONE_GAMES) $(CLIS) $(foreach t,$(TOOLS),$(TOOL_EXE_$(t))); do \
	  f="$(INSTALL_DIR)/$$c"; \
	  if [ -f "$$f" ] && grep -q '^# Installed by make install' "$$f"; then rm "$$f" && echo "removed $$f"; fi; \
	done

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
# the tests it names and builds only the executables that hold them (a module's tests share one).
T ?=
test:
	@tools/ccache-share.sh restore
	tools/configure.sh $(PRESET)
	@if [ -n "$(T)" ]; then \
	  targets=$$(tools/test-targets.sh build/$(PRESET) $$(ctest --preset $(PRESET) -N -R "$(T)" | sed -n 's/^ *Test *#[0-9]*: *//p')); \
	  [ -n "$$targets" ] || { echo "make test: no test matches T=$(T); ctest --preset $(PRESET) -N lists them." >&2; exit 1; }; \
	  cmake --build --preset $(PRESET) --target $$targets; \
	else cmake --build --preset $(PRESET); fi
	@tools/ccache-share.sh save
	ctest --preset $(PRESET) $(if $(T),-R "$(T)") -j $${CTEST_PARALLEL_LEVEL:-$$(nproc 2>/dev/null || sysctl -n hw.ncpu)}

fmt:
	clang-format -i $(SOURCES)

# A batch of files a core: one process over the whole tree takes a core for a minute.
fmt-check:
	@git ls-files --cached --others --exclude-standard '*.cpp' '*.hpp' | xargs -n 100 -P "$$(nproc 2>/dev/null || sysctl -n hw.ncpu)" clang-format --dry-run --Werror

# clang-tidy's bug-finding checks, in parallel. BASE=origin/main lints only what the change since
# that ref can reach (CI's lint on a pull request): make lint BASE=origin/main.
BASE ?=
lint: build
	tools/lint.sh build/$(PRESET) $(BASE)

# Clang's front end (-fsyntax-only, the tree's warnings, -Werror) over every file, or over what
# the change since BASE reaches: the warnings GCC does not have and the macOS build does. It
# configures build/clang and builds nothing but the generated headers (tools/clang-syntax.mjs);
# HEADERS=build/debug reads those from a built directory instead, so every file is checked.
# Then the integers that become floats with no cast, which only MSVC refuses
# (tools/msvc-narrowing.mjs).
HEADERS ?=
clang-syntax:
	node tools/clang-syntax.mjs build/clang --configure \
	  $(if $(HEADERS),--headers-from=$(HEADERS),--generate) $(if $(BASE),--base=$(BASE))
	node tools/msvc-narrowing.mjs build/clang $(if $(HEADERS),--headers-from=$(HEADERS)) $(if $(BASE),--base=$(BASE))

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

# Functions the build defines and nothing calls (tools/dead-code.mjs; M97f): report only.
dead-code:
	node tools/dead-code.mjs build/$(PRESET)

# Every test executable linked by GCC's link-time optimizer with -Werror=odr, so a type of one name
# defined two ways fails (tools/odr-check.sh; M97j; the nightly odr workflow). Its own preset,
# build/odr. ARGS=--groups=classic,net or --batch=2.
odr-check:
	tools/odr-check.sh $(ARGS)

# Each test file's own coverage in a Clang build (tools/test-coverage.mjs; M97d): the files whose
# lines other tests reach too and that hold no golden, digest or pixel match are listed as
# candidates. ARGS=--groups=core,net (names in build/<preset>/test-groups.txt) or --tests=x_test.
test-coverage:
	node tools/test-coverage.mjs $(ARGS)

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

# A change to a bot judged (a feature, or `trial` for one not yet named), one table of before and
# after and one of the head to head: make bot-judge JUDGE=+trial MAPS=dm6,dm2 SIZE=2 SEEDS=1-12
# ARGS="--basedir=<a folder holding id1>" (without --basedir: on the free halls).
bot-judge:
	@$(MAKE) --no-print-directory build PRESET=release >&2
	build/release/labs se-team --judge=$(or $(JUDGE),+trial) --seeds=$(or $(SEEDS),1-6) \
	  --size=$(or $(SIZE),2) --skills=expert --minutes=$(or $(MINUTES),5) $(if $(MAPS),--map=$(MAPS)) $(ARGS)

# The play protocol on stdio (Fall Line's `play` executable, engine/play/main.hpp): the build's
# output goes to stderr, so stdout is the protocol alone. ARGS="--seed=38 --rivals=3", or a
# command: ARGS="sim --seeds=38", ARGS="replay runs/fall_line-38.inputs".
play:
	@$(MAKE) --no-print-directory build >&2
	@test -x build/$(PRESET)/play || { echo "make play: Fall Line is switched off (GE_FALL_LINE, docs/goals/M99.md); cmake --preset $(PRESET) -DGE_FALL_LINE=ON brings it back." >&2; exit 2; }
	@build/$(PRESET)/play $(ARGS)

labs-smoke: build
	$(LABS) --all --smoke --repeat=2 --repeat-picture=1 --quiet --check-digests=tests/digests

labs-digests: build
	$(LABS) --all --smoke --quiet --write-digests=tests/digests

# Discovery (docs/tree.md § Finding things). `index` writes docs/index.md (gitignored) from every file's ge:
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
# AUDIT_HTML=1 also writes each of the three audits' pages, <target>.html (CI keeps them).
gpl-audit:
	node tools/similarity.mjs audit --fetch $(if $(AUDIT_HTML),--html=$@.html) $(ARGS)

# Every file of our GPL directories against the same sources: a rewrite must not be traceable to
# what it was written from (lift skill § 7; CI's gpl-audit job, precheck on the changed files).
gpl-trace:
	node tools/similarity.mjs audit --fetch --side=gpl $(if $(AUDIT_HTML),--html=$@.html) $(ARGS)

# Our own code across the licence line: MPL-2.0 files against our GPL directories, GPL-2.0 against
# GPL-3.0 (lift skill § The tree audit; CI's gpl-audit job whole, precheck on the changed files).
gpl-tree:
	node tools/similarity.mjs tree $(if $(AUDIT_HTML),--html=$@.html) $(ARGS)

# The ge command line (engine/cli/ge, skill: agent-interface), the tool game repos run:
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

# OLD BUILD FILES REMOVED (tools/clean.mjs): every preset's build folder, leftovers of older versions
# and downloads the build no longer uses; the settings, saves, recordings and a server's or a hub's
# files that lie in a build folder stay, and are named. Run it after an update, then build as usual
# (the compiler cache is never touched, so that is quick).
#   make clean DRY=1         only says what it would remove
#   make clean DOWNLOADS=1   the libraries in .cache/deps/ too; the next build downloads them again
#   make clean-everything    all of build/, THE PLAYER'S FILES IN IT TOO: lists them and stops; with
#                            CONFIRM=yes it removes them
CLEAN = node tools/clean.mjs --install-dir="$(INSTALL_DIR)" $(if $(filter 1,$(DRY)),--dry)
clean:
	@$(CLEAN) $(if $(filter 1,$(DOWNLOADS)),--downloads)

clean-everything:
	@$(CLEAN) --everything $(if $(filter yes,$(CONFIRM)),--yes)
