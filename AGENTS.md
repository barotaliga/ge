# Agent guidance for gameengine2

For an agent that has cloned this repository and is about to work in it. This file says what the
project is, the rules every task follows, which skill to load when, and where the docs are. **How to do
a thing is in the skills**, `.agents/skills/<name>/SKILL.md`: load the one that owns your subject
before the first edit. (`CLAUDE.md`, `GEMINI.md`, `.cursorrules`, `.github/copilot-instructions.md`,
`.claude/skills` and `.gemini/skills` are symlinks to this file and to `.agents/skills`.)

Here only to play, host a server or make a film? [games/shooters_edge/README.md](games/shooters_edge/README.md).

## What this is

A C++20 game engine, fast and deterministic to the bit, and the games on it. **Shooter's Edge**
(`games/shooters_edge/`) plays the classic shooters from the player's own copies: Quake, QuakeWorld,
Quake II, Quake III Arena and Return to Castle Wolfenstein. **Fall Line** (`games/fall_line/`), a skiing
game, is switched off for now (`GE_FALL_LINE`). The engine belongs to neither: it knows no genre.

| Home | What goes there |
| --- | --- |
| `engine/` | What any game would use |
| `genres/<name>/` | What every game of one genre shares (`shooter`, `racing`) |
| `kits/<name>/` | A part some games share that is no genre: a map format, a body's move, a VM |
| `games/<game>/` | One game's own; `games/shooters_edge/games/<id>/` one classic game's |
| `bot/` | The standalone bots, a program of their own |
| `tests/`, `tools/`, `docs/`, `porting/` | Tests and goldens; the repository's checks; docs; a working area deleted when porting ends |

Every directory, with the skill that owns it: [docs/tree.md](docs/tree.md). To find a file, a skill or a
lesson: `make find Q="two words"`.

## Rules for every task

**Only agents write code here.** Write the code, the docs and every printed line for an agent that
arrives with no context.

- **START WITH `start-work`, END WITH `commit`.** A clean tree on `origin/main`, a roadmap row
  (`docs/goals/<row>.md`), then the lessons of each skill you load. Before the commit, `skill-reflection`.
- **WRITE ONLY TO THIS REPOSITORY.** Every other repository is read-only, issues and comments included.
- **THIS REPOSITORY IS PUBLIC.** No secret, e-mail address, account or device id, or path under a home
  directory in the tree, a commit, a pull request or a workflow. No game's own files, ever: packs stay outside
  the tree. Secrets live in GitHub Actions secrets and are entered by a maintainer.
- **THREE LICENCE TIERS, ONE DIRECTION.** A directory's nearest `LICENSE.md` says its tier: the engine and
  everything without one is MPL-2.0; the shooters' code is GPL-2.0-or-later; `games/shooters_edge/games/rtcw/`
  and `bot/rtcw/` are GPL-3.0-or-later. A file never includes one of a higher tier.
  **One licence per session:** who has read GPL source, this tree's own GPL files included, writes code only in
  directories of that licence, and never in the engine. So before the FIRST search run
  `node tools/licence-fence.mjs on`, and before opening GPL code or moving code between directories load
  `lift`. GPL behaviour reaches MPL code only through `clean-room`. What GPL code learns from an original is
  behaviour, written anew: `make gpl-audit` and `make gpl-trace` compare it.
- **C++ ONLY.** The exceptions are listed in `write-code` § The language. No QC of our own.
- **A CLEAN SLATE: NO LEGACY REFERENCES.** Outside `porting/` nothing names the sources code was carried
  over from, or explains a choice by them (`write-code` § A clean slate). The classic games are called by
  their names: Quake, QuakeWorld, Quake II (`q1`, `qw`, `q2` in code).
- **ENGINE, PLUGIN OR GAME.** Decide each piece's home with `layering` before the first edit. Build it as
  generic as it can be: what any game would want goes in the engine whole, and a game adds only its wiring.
  Only what a game needs is built.
- **ONE NAME, ONE MEANING, PER GAME.** A setting two games share by name may mean two things. Load
  `variables` before adding or changing one.
- **DETERMINISTIC.** A simulation gives the same bits everywhere: no `<cmath>` transcendentals, no
  randomness but `core::Rng`, a golden test for every module (`determinism`, `testing`).
- **MEASURED, NOT GUESSED.** A speed claim carries its numbers before and after (`perf`); a change in a lab's subject
  runs the lab before and after (`labs`). What a player sees is shown in pictures.
- **MESSAGES SAY WHAT TO DO.** An error names what failed, where, and the next action. What a player reads
  sounds like a game, not like a tool (`docs/architecture.md` § Diagnostics).
- **EVERYTHING RUNS ON LINUX WITH NO GPU AND NO SCREEN**, tests, labs and pictures alike. What truly needs a
  Mac becomes an issue labelled `needs-mac` with the exact commands.
- **`make precheck` BEFORE EVERY PUSH**, a pull request as a draft until it can land, then auto-merge through the
  queue, and it is yours until it has merged (`commit`). Never skip or weaken a test.
- **A SHARED FEATURE ENDS ON THE CHECKLIST**, `docs/porting/features.md`, with every game connected or
  named a gap.

## Build and test

```sh
tools/session-start.sh        # a cloud container: tools and a first build in the background; --wait waits for it
make setup                    # any other machine, once
make build                    # the debug build;  make test T=<regex> builds and runs only those tests
make lab LAB=<id>             # one lab;  make labs lists them
make quake3                   # one classic game alone, built and opened (also quake, quake2, rtcw)
make fmt                      # the formatter
make precheck                 # the gate: only what your change reaches
make help                     # everything else
```

A change kept inside one module builds and tests only that module, so keep it there when you can.
Presets, the cache, CI and its rows: `build`.

## Skills

Read a skill's lessons with it: `make lessons ARGS="<skill> --scope=<directory>"`.

**Every session**

- `start-work`: before any task
- `write-code`: every code change: names, `ge:` tags, comments, what other compilers refuse
- `layering`: before building anything: which home each piece belongs in
- `plugins`: adding a genre or a kit, moving code between homes
- `commit`: gates, pull request, merge queue, a red check
- `skill-reflection`: lessons, at both ends of a session

**Code and quality**

- `testing`: a test, a golden table
- `determinism`: `engine/core`, floating point, randomness, a golden that fails
- `labs`: measuring, staging or picturing anything
- `debug`: why does it behave so: logs, traces, charts
- `perf`: making it faster, and proving it
- `build`: CMake, the Makefile, a dependency, CI
- `release`: a changelog fragment, a release
- `split-big-files`: a file past 1000 lines
- `lean-tests`: retiring tests and labs a finished feature no longer needs
- `agent-interface`: the `ge` and `secli` commands, messages, skills for players and game repos

**Licences and porting**

- `lift`: before reading GPL source, and before moving code between directories
- `clean-room`: what you need is in source your code may not derive from
- `port-game`: a whole classic game brought in, or brought to the shape they share
- `port-from-ledger`: one piece of a classic game
- `port-module`: a module carried over with `porting/`
- `gap-analysis`: auditing how complete a ported game is
- `classic-compare`: ours beside the original game, both run
- `free-assets`: sounds and models others made free
- `original-assets`: an asset of our own in place of an existing one

**The engine**

- `render`: passes, lights, shadows, post, quality
- `gpu`: the device over Dawn, pipelines, shaders
- `assets`: models, skeletons, Blender builders, ragdolls
- `textures`: textures made from recipes, painted ones grown large
- `texture-references`: studying reference textures to grow those recipes
- `detail`: bevels, decals, bullet holes, blood, debris
- `water`: water, wind, weather, liquids
- `grass`: grass
- `snow`: snow that remembers what crossed it
- `audio`: the synth, voices, spatial sound
- `ui`: menus, HUD, fonts, 2D drawing
- `camera`: every view and its motion
- `input`: keyboards, mice, gamepads, wheels, touch, bindings
- `platform`: the window, the audio device, files, through SDL
- `console`: settings, config files, aliases, binds
- `bots`: what a bot decides, and why it did
- `net`: sockets, sessions, prediction, hosting, TV's wire, hubs
- `replay`: recordings, seeking, the director, video
- `movie`: films from `.ges` files
- `save`: saved games
- `mod`: mods in C++
- `services`: stores, achievements, Discord
- `vfs`: packs, zips, the search path

**Shooters**

- `shooter`: the player's move, hulls, the game loop
- `classic`: what the classic games share: content, protocol, look
- `gen1`: Doom's file forms: maps, pictures, sounds
- `gen3`: what games of the third engine generation share
- `sectors`: rooms and walls in one form, for games of flat rooms
- `variables`: a setting added, named or changed
- `enhance`: a player's own packs made sharper
- `shooterbots`: the bots' map, aim and team talk
- `quakec`: the VM that runs Quake's mods
- `bsp`: map files, and the map compiler
- `morph`: the classic model files
- `move`: a character's movement
- `rooms`: the engine's own level format
- `map-design`: designing a multiplayer map
- `held-weapons`: a weapon in the player's hands
- `game-pictures`: a picture of a game that repeats
- `window-recipes`: driving a game's window with nobody there
- `move-scripts`: making the player move from a text file

**Racing and Fall Line**

- `racing`: control tapes, records, standings
- `sim`: Fall Line's simulation
- `mountain`: the generated mountain
- `skier`: the skier
- `snowmobile`: the snowmobile
- `helicopter`: the helicopter
- `paramotor`: the powered wing

## Docs

What the project is for, how each part works and why it was decided. Procedures are in the skills.

| Subject | Docs |
| --- | --- |
| The project | [goals](docs/goals.md), its rows in `docs/goals/`, [architecture](docs/architecture.md), [tree](docs/tree.md), [publishing](docs/publishing.md) |
| Working | [labs](docs/labs.md), [debugging](docs/debugging.md), [perf](docs/perf.md) (measured speed-ups) |
| Generated by `make index` | `docs/index.md` (every file), `docs/roadmap.md`, `docs/lab-list.md` |
| Picture | [rendering](docs/rendering.md), [detail](docs/detail.md), [textures](docs/textures.md), [blueprint](docs/blueprint.md) (textures grown large), [ragdoll](docs/ragdoll.md), [charsets](docs/charsets.md) |
| Nature | [water](docs/water.md), [liquids](docs/liquids.md), [storms](docs/storms.md), [climate](docs/climate.md), [snow](docs/snow.md), [grass](docs/grass.md) |
| The player | [input](docs/input.md), [camera](docs/camera.md), [movement](docs/movement.md), [hud](docs/hud.md), [menu-modern](docs/menu-modern.md), [console](docs/console.md), [saves](docs/saves.md) |
| Network and servers | [networking](docs/networking.md), [servers](docs/servers.md), [tv](docs/tv.md), [hub](docs/hub.md), [accounts](docs/accounts.md), [services](docs/services.md), [gamecli](docs/gamecli.md) (`secli`) |
| Recordings and films | [replays](docs/replays.md), [ged](docs/ged/README.md) (the file, byte by byte), [demo-metadata](docs/demo-metadata/README.md), [movies](docs/movies.md) |
| Content | [levels](docs/levels.md), [mods](docs/mods.md), [own-textures](docs/own-textures.md), [classic-enhance](docs/classic-enhance.md) |
| Shooter's Edge | [shooters-edge](docs/shooters-edge.md), [sebot](docs/sebot.md) (the bots), [clean-room](docs/clean-room/README.md) |
| Porting a game | [porting](docs/porting/README.md) (system by system), [porting-games](docs/porting-games.md), [porting-sprite-games](docs/porting-sprite-games.md), [porting-cross-remix](docs/porting-cross-remix.md) |
