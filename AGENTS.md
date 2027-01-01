# Agent guidance for gameengine2

This file is the single source of truth for AI coding agents in this repo. `CLAUDE.md`,
`GEMINI.md`, `.cursorrules` and `.github/copilot-instructions.md` are symlinks to it,
and `.claude/skills` and `.gemini/skills` are symlinks to `.agents/skills`.
`tools/check-agents.sh` (CI's `agents` job) checks these links.

**This file is the ROUTER, not the manual.** It says what the project is, the rules
every task follows, where things live, and which skill owns each subject. The
procedures live in `.agents/skills/<name>/SKILL.md`. Load the skill that owns your
task's subject before your first edit.

**Only agents write code here.** Optimise everything (the code, its layout, the docs and
the output it prints) for an agent that arrives with no context, has to find the one
place an answer lives, and has to change it safely.

## What this is

A C++20 game engine: fast, deterministic to the bit, and built for agents. Its first game
is **Fall Line**, a downhill skiing game, which stays in the tree as the demo game
(`games/fall_line/`). **It is not a ski engine**: generic code is in
`engine/`, what every game of a genre shares (racing, the shooter) is in `genres/<name>/`, a
kit that some games link but that is not a genre (a map format, a body's move, a VM)
is in `kits/<name>/`, and only Fall Line's own is in
`games/fall_line/` (its ski kits in `games/fall_line/kits/<name>/`) ([`docs/architecture.md`](docs/architecture.md) § Plugins). **The goal spec and the roadmap are
[`docs/goals.md`](docs/goals.md).** Every task serves one of its milestone rows and
updates that row's status file (`docs/goals/<row>.md`) in its PR.

| Doc | What it holds |
| --- | --- |
| [`docs/goals.md`](docs/goals.md) | The long-term goals (G1–G9), the non-goals and the milestone roadmap |
| [`docs/architecture.md`](docs/architecture.md) | The layers and their dependency direction, the frame, the code conventions, diagnostics, the determinism contract and the build |
| [`docs/labs.md`](docs/labs.md) | The labs: the contract every subsystem, plugin and game plugs into, the kinds (sim, scenario, picture, drive, bench), captions, digests, and the labs each milestone lands |
| [`docs/debugging.md`](docs/debugging.md) | Debugging a run: the log channels and the log spec, log dumps, series traces and spans files, the outlier rule, the charts and `ge graph` |
| `docs/lab-list.md` | GENERATED from every lab's `LabSpec` by `make index` (and `make agents-check`), never committed: each lab's kind, owner, subject, skill, the rows that land it and its file |
| `docs/roadmap.md` | GENERATED from the rows' files, `docs/goals/<row>.md`, by `make index` (and `make agents-check`), never committed: the milestone table in id order |
| `docs/index.md` | GENERATED from the code's `ge:` tags by `make index` (and `make agents-check`) in every checkout, never committed: every file's one-line summary, owning skill and test; keyword to files |
| [`docs/rendering.md`](docs/rendering.md) | The GPU backend (Dawn), the frame's pass table, every rendering technique and why, budgets, lab hooks, and what was considered and not taken |
| [`docs/perf.md`](docs/perf.md) | The performance ledger: every speed-up, before and after, and how it was measured |
| [`docs/hud.md`](docs/hud.md) | The HUD as data: elements and channels, the layout as `hud_` cvars the game sets and the player tunes, skins, the instruments, the minimap, the edit mode (M10d–M10h) |
| [`docs/menu-modern.md`](docs/menu-modern.md) | The one modern menu of every classic game (`menu_modern`, M169): the tree page by page, names, values, simple and advanced, how it goes with `cr_menu`, what left the menus |
| [`docs/input.md`](docs/input.md) | Input devices: the layers, the model, actions and bindings, raw mouse, wheels and force feedback, gamepads, touch, players, recording, the labs and the decisions |
| [`docs/camera.md`](docs/camera.md) | The camera: the pose, the followers, the subject, the rigs (first person, boom, mounted, orbit, planted, free), the modifiers, the world's queries, the transitions, the stack, the cvars, the labs and the research |
| [`docs/movement.md`](docs/movement.md) | Character movement for the first-person games (`kits/move`, GPL): the knobs and presets, the step's model (friction, the acceleration rule and strafe jumping, jumps, steps, slopes, crouch, slide), the world's trace, cvars, what a camera reads, water, the labs |
| [`docs/levels.md`](docs/levels.md) | The level formats: the engine's own room format (rooms in a few bytes, surfaces and caves grown from each room's seed, the text form an agent writes) and the classic BSP families |
| [`docs/networking.md`](docs/networking.md) | Multiplayer: what each kind of game asks of the network, the layers of `engine/net`, the decisions, the wire format, the simulated network, the tools, and Fall Line's pilot (M17) |
| [`docs/services.md`](docs/services.md) | Platform services: what a store gives a game behind one interface, the simulated and offline stores, Steam call by call, the SDK kept out of the tree (M20) |
| [`docs/publishing.md`](docs/publishing.md) | What a release is (GitHub Releases + GitHub Packages), how a game consumes it, changeset fragments, cutting a release, the credentials |
| [`docs/snow.md`](docs/snow.md) | Snow: the layer over any ground and the column model, `press` and imprints, the contact laws, snow over time, the tiers and the budget, drawing, sound, one call, Fall Line's move onto it (M29) |
| [`docs/replays.md`](docs/replays.md) | Replays, recording and broadcasting: a run kept as its inputs, keyframes and the seek, the replay file, the director, video with sound, streaming to a video service, spectating by inputs, Discord presence (M23) |
| [`docs/saves.md`](docs/saves.md) | Saves: a save is the state, never the inputs; the file and its chunks, the state described once, the run saved and loaded, slots and the store, pictures, characters carried to another world, cloud saves, the content cache (M25) |
| [`docs/shooters-edge.md`](docs/shooters-edge.md) | The second game, Shooter's Edge (M18, after Fall Line): the compatibility contract, the clean room, the homes, the protocols, the labs and the `ge` commands it needs |
| [`docs/porting-games.md`](docs/porting-games.md) | Porting a classic game into Shooter's Edge: which layer each piece and each console setting belongs to (engine, shooter plugin, classic enhance, the game's module, the shell), how far to generalize, remix, and the lessons from Quake II |
| [`docs/porting-sprite-games.md`](docs/porting-sprite-games.md) | Porting a sector-based sprite shooter (M61): the files, the map converted to 3D and played by both moves, sprite figures and weapons, classic enhance on them, the homes and the risks |
| [`docs/porting-cross-remix.md`](docs/porting-cross-remix.md) | Remix between 3D games and sprite games, both ways: what a thing does apart from its picture, weapons, monsters, death and shadows across the two, what the sprite games share |
| [`docs/porting/`](docs/porting/README.md) | Porting a classic game system by system (content, maps, picture, models, held weapons, sound, movement, network, server, rules and mods, client, settings, demos, bots, online services, small features): what is shared and where, what each game owns, the hook points, the ledger of benefits taken and drawbacks left, the gaps |
| [`docs/detail.md`](docs/detail.md) | Brush detail (M42): bevels on exposed brush edges and which edges stay sharp, decals clipped to surfaces that age in a pool, seeded props by rules, the labs |
| [`docs/ragdoll.md`](docs/ragdoll.md) | Ragdolls (M139, M94): bodies that die: marks (bone, flesh, gear), solids and joints, how muscles let go, energy that only falls, coming apart, crowds, what a game does |
| [`docs/own-textures.md`](docs/own-textures.md) | For players: their own high-resolution textures, bumps, shine and glow in every classic game (M152): the folders, texture packs in `textures/`, the endings, what is made for them |
| [`docs/blueprint.md`](docs/blueprint.md) | The texture grower (M127): a small painted texture read by a network that learned from invented ones (shapes, painted light, height, materials), and drawn again 2 to 16 times larger with its maps; the steps, training, the lab, the limits |
| [`docs/water.md`](docs/water.md) | Water and wind (M24): the bodies and the one query, the waves the wind grows, floating, swimming tuned per game, flowing water, the colour from what is in the water, the surface and the view under it, the sound, and the labs |
| [`docs/storms.md`](docs/storms.md) | Thunderstorms (M37): the cell's life cycle, the gust front and the rain, lightning's kinds, strokes, flicker and channels, the light a frame catches, thunder by distance, the picture and the labs |
| [`docs/liquids.md`](docs/liquids.md) | Liquids other than water (M30): viscosity, yield and harm on a body's stuff, the wind and the swimmer in them, lava and slime drawn, and the labs |
| [`docs/climate.md`](docs/climate.md) | Temperature and humidity (M51): the air by the hour, the height, the weather and the ground, the dew point, and what they do: fog of five kinds, snow or rain, the snow's feel, frost, rime, black ice, the breath, lake ice; who reads what |
| [`docs/grass.md`](docs/grass.md) | Grass (M34): the research, kinds and recipes, covers on a heightfield or a mesh's floors, the blade scatter, the sway in the wind, the grass drawn, and the rows |
| [`docs/mods.md`](docs/mods.md) | The engine's own mods (M52): the C ABI each way and how it grows, determinism (the state block, the game's stream, the libm), the sandbox, the loader, the platforms and the store form, the package, `ge mod` |
| [`docs/servers.md`](docs/servers.md) | Servers for every multiplayer game (M53): the one core a game plugs into, listen and dedicated, `server.cfg` in layers, meta-cvars, the lobby and the match's phases, the feature seam for admin tools, recording and match mods |
| [`docs/gamecli.md`](docs/gamecli.md) | A player's game CLI (M55): `<game>_cli` for players' agents, its layers (engine, plugin, game), the answer, settings and the catalog, servers, hosting and joining, places, the lab |
| [`docs/hub.md`](docs/hub.md) | The hub (M56): a community's website of every live game and demo; the master, the status record, the poller, the JSON API, the pages, the archive by hash, watching in a browser, the plan |
| [`docs/demo-metadata/`](docs/demo-metadata/README.md) | The standard for what a recording says about itself (M164): one JSON format for every game, for one demo or an index of a folder; its JSON Schema and examples |
| [`docs/ged/`](docs/ged/README.md) | The standard for `.ged` and `.geds` recordings, byte by byte: anyone can write a reader or a writer from it; examples; what each game puts in its own tracks is the game's; the demo metadata standard names neither |
| [`docs/movies.md`](docs/movies.md) | The movie maker (M197): films as `.ges` text files, staged or cut from demos: scenes, cameras and lenses, configs, sound, playing, saving for a video site or an editor, the `.gesz`, what a game hands in |
| [`docs/tv.md`](docs/tv.md) | TV, proxy and forward for every game (M57): the four pieces and their names, the layers, the replay file version 2 and its tracks, the field codec and what it measured, the decisions |
| [`docs/accounts.md`](docs/accounts.md) | Accounts and stats (M59): one account across every game, names reserved, tickets for our clients and codes for classic ones, the login settings, the match report, the hub's player pages |
| [`docs/sebot.md`](docs/sebot.md) | The standalone bots (M100): `sebot`, a program that joins any server as a client; the tree, a bot's world, brains, voice and teamsays, `bot.cfg`, how a game starts bots, labs and training |

**The working area.** `porting/` holds everything that only matters while modules are
being carried over from their reference sources: the porting guide (`porting/README.md`),
the research behind it, the porting map (`porting/map.md`: which reference module each
engine file reproduces), the golden-table generators (`porting/parity/`) and their make
targets (`porting/porting.mk`). It is a WORKING area, not documentation: it is deleted when
porting ends, and nothing outside it may depend on it except `make golden`.

## Rules for every task

- **A CLEAN SLATE: NO LEGACY REFERENCES.** The engine and its games stand on their own; they
  are not a continuation of the code they were carried over from. Outside `porting/`,
  nothing (code, comments, `ge:` tags, docs, skills, lessons, this file, the Makefile,
  CMake, CI, commit messages and PR titles) names the reference repositories or kit, the
  reference language or its files and identifiers, or treats the reference as the
  authority, and no file is described by where it came from; nothing justifies a choice by
  what a reference runtime does (the one exception: the copyright line of GPL code a file copies,
  which the licence requires; the LICENCE TIERS bullet below). Say what the code does and why in
  the engine's own terms: "rounds halves toward +inf", "held bit-exact by
  `tests/golden/core_num.txt`". The link from an engine file to its reference is a row in
  `porting/map.md`; porting procedure and research go elsewhere in `porting/`. `make
  agents-check` scans every tracked file outside `porting/`, the `port-module` skill and
  `tests/golden/` and fails on a reference name (`tools/agents-index.mjs`, `LEGACY`). The games
  Shooter's Edge plays are not references: call them by name (Quake, QuakeWorld, Quake II; `q1`,
  `qw`, `q2` in code), never "the sequel" (`docs/shooters-edge.md` § The games' names).
- **C++ ONLY, AND NO INHERITED ARCHITECTURE.** The engine and every game on it are written in
  C++. The only other languages allowed are the thinnest platform glue a store demands
  (Swift or Objective-C for Apple's app shell, Java or Kotlin for Android's, and the few lines
  of script a hub page needs to start a game's web viewer, `docs/hub.md`), kept as small as
  the platform allows, the small Node scripts under `tools/` that check the
  repository's structure and ship in no game, and Blender Python asset builders: offline
  sources of a model, run headless by `ge asset` (docs/goals.md M8g), whose output (a .glb)
  is committed and loaded by the engine in C++; they never run in a game, CI never needs
  Blender. The map SDK (`tools/mapsdk`, `docs/levels.md` § The map SDK) is the other Python:
  maps written as scripts by agents, standard library only, saved as `.map` text that `ge map
  export` builds in C++; it never runs in a game. The bots' net trainer (`kits/shooterbots/train`,
  `docs/goals/M82.md`) is the third: PyTorch run offline over rows read off recordings, its output a
  weights file the game runs in C++; it never runs in a game and CI never runs it. The texture
  reader's trainer (`engine/blueprint/train`, `docs/goals/M127.md`) is the fourth, the same way: PyTorch
  run offline over textures the C++ painter invents, its output a weights file. No other
  scripting enters the tree. The one
  runtime exception is Shooter's Edge's QC VM and compiled-module VM (`kits/quakec`,
  `docs/shooters-edge.md`), which execute existing mods' bytecode (a `.dat` or a `.qvm`) for
  compatibility ONLY: **no QC of our own.** Our own game rules are C++ (`engine/mod` packages,
  `docs/mods.md`; Shooter's Edge's arena and campaign in `games/shooters_edge/games/q1/server/`, M52h);
  the only QC left is the VMs' own test fixtures, built inside their tests.
  Nothing about the reference sources' architecture (their layers, module split, file layout,
  state shape, names or data formats) is assumed to carry over: each design decision is made
  here, for this engine, and recorded in `docs/architecture.md`. Where a carried-over module
  keeps a behaviour (a golden pins its bits), that is a decision about the result, not about
  the structure around it.
- **WRITE ONLY TO THIS REPOSITORY.** The reference sources (`porting/README.md` names
  them) are read-only: clone them beside this checkout, read them and run them, but never
  commit, push, open issues or comment there. If a reference has a bug, the engine
  reproduces it and you tell the user.
- **THREE LICENCE TIERS, ONE DIRECTION.** The engine, Fall Line and the genre plugins are MPL-2.0
  (`LICENSE`), so a game on the engine keeps its own licence. A directory's nearest `LICENSE.md`
  sets its tier: GPL-2.0-or-later (today the first-person games' code: the classic formats, the
  move, the shooter kit and `games/shooters_edge`; README § License lists them) or
  GPL-3.0-or-later (a game module whose source is under version 3, Doom 3's at M66); a new directory
  is MPL unless it holds one. A file never includes one of a higher tier (MPL below GPL-2.0-or-later
  below GPL-3.0-or-later), and a game module (`games/<game>/games/<id>/` with its own `LICENSE.md`,
  picked by `SE_GAMES`) never includes another module (`tools/check-plugins.mjs`); a game goes out
  under the highest tier it builds, printed at configure time and written as `BUILD-LICENCE.txt`
  (`cmake/Licence.cmake`).
  **GPL SOURCE IS READ FOR GPL CODE.** Code that lands in a GPL directory may be written by reading
  source that its tier can take (GPL-2.0-or-later: the classic games' and community clients' "GPL
  v2 or any later version", permissive code; GPL-3.0-or-later also v3 code, in its own module
  only): open it, grep it, run it, then write our own code in our own
  structure, names and standards (nothing about its architecture carries over, the rule above).
  A session that reads GPL source writes only to directories of that same licence (Quake's
  GPL-2.0-or-later source: GPL-2.0-or-later code, never a GPL-3.0 module; Doom 3's GPL-3.0 source:
  Doom 3's own module and nowhere else), so it taints nothing else. The one exception: THIS TREE'S
  OWN GPL-2.0-or-later code (never an original's source) may be read for GPL-3.0-or-later code.
  Data a format or a protocol fixes and so must match (a checksum's table, a wire's layout) keeps
  its origin's copyright line in the file's header beside ours; no routine is carried over
  (`docs/shooters-edge.md` § Licensing and the clean room).
  **CLEAN ROOM FOR EVERYTHING ELSE.** GPL source for MPL code, and any source whose licence the
  code's tier cannot take (Quake 4's game SDK, unRAR's source, GPLv2-only code, code with no
  licence, v3 code for anything below the GPL-3.0 tier), is
  read only by a READER in a separate session; the implementer never opens it, never builds it,
  and never writes from its memory of it (`clean-room` skill).
  **THE ENGINE IS NEVER TAINTED BY GPL.** Reading GPL code and writing MPL code from it without the
  clean room's walls is never allowed, however small the piece: that includes the GPL code in this
  tree. Moving or lifting code between directories starts at the licence gate (`node tools/lift.mjs
  plan <from> --to=<dir>`, `lift` skill): GPL code bound for an MPL directory is rewritten through
  the clean room, never moved, and the rewrite passes `tools/similarity.mjs compare` against it.
  **ONE LICENCE PER SESSION:** a session that reads GPL source implements nothing outside the GPL
  modules of that same licence (GPL-2.0-or-later source for GPL-2.0-or-later code, GPL-3.0-or-later
  source such as Doom 3's only for GPL-3.0-or-later modules, never MPL code); it records the read
  first (`node tools/lift.mjs read <spdx> --source=<project>`; the read hook,
  `tools/licence-guard.mjs`, records it on its own and denies the write) and precheck's `lift.mjs
  check` refuses code it changes elsewhere. A project thread has neither hook nor transcript, so
  precheck stops until it has said what it read (`lift.mjs read none` when it saw no line of GPL
  source, search results included). Stray lines of THIS TREE'S OWN GPL code in search results or test
  and build messages are not a read (`lift.mjs seen --source=ge` says them); opening or changing
  one of its files is, and so is any line of an original's source. Work elsewhere goes to another session.
  **NEVER SEARCH ALL OF `games/shooters_edge/` BLIND:** `games/shooters_edge/games/rtcw/` (with
  `bot/rtcw/` and `tests/rtcw_*`) is GPL-3.0, and one line of it read stops a session from writing any GPL-2.0 or MPL code. Before
  your first search run `node tools/licence-fence.mjs on` (`tools/session-start.sh` and `lift.mjs read
  GPL-2.0-or-later` do it too): `grep` and `rg` then pass over it unless a command names it. `timeout
  grep`, `xargs grep`, `find` with `cat`, `git grep`, `git diff` and `git log -p` do not: end the git ones
  with `-- . ':!games/shooters_edge/games/rtcw' ':!bot/rtcw' ':!tests/rtcw_*'`. The session that works in it runs `lift.mjs read GPL-3.0-or-later
  --source=ge` first, which takes the fence down.
  **A REWRITE CANNOT BE TRACED TO ITS SOURCE.** The GPL tiers are a precaution, never leave to
  carry code over: what a GPL session writes is the behaviour in our own split, order, names and
  data, vastly different from the routine it was learnt from. `make gpl-trace` (CI's `gpl-audit`
  job, and precheck) holds every file of the GPL directories against the same sources by the same
  verdicts; a new rewrite lands passing, and a known trace is listed as open under its roadmap row
  until it is rewritten (`lift` skill § 7).
  `make gpl-audit` (CI's `gpl-audit` job, and precheck) holds every MPL file, function by function,
  against every GPL source in `.agents/skills/lift/gpl-sources.json` (id Software's Quake,
  Quake II and Quake III Arena, and the community clients, servers and mods read for their ports);
  a source is listed there before it is read for this tree.
- **THIS REPOSITORY IS PUBLIC.** Nothing sensitive goes in the tree, in workflow files or
  in repository variables: no tokens, keys, passwords, e-mail addresses, account or
  device ids, or paths under a home directory. Credentials live only in **GitHub
  Actions secrets** and are referenced as `${{ secrets.NAME }}`. Locally they come from
  the environment or a gitignored `.env`. Workflows request the narrowest
  `permissions:` they need, map a secret into `env:` (never interpolate it into a
  `run:` script) and never print one. Actions **variables** and workflow logs are public
  too. An agent never handles a credential's value: a maintainer enters secrets in the
  repository settings. Releases need only the built-in `GITHUB_TOKEN`
  ([`docs/publishing.md`](docs/publishing.md) lists every credential). Write every
  comment, doc and commit message for a stranger reading it.
- **ENGINE, PLUGIN OR GAME** (G8). Before the first edit, decide each file's home with the
  `plugins` skill: any genre would use it → `engine/`; any game of one genre → `genres/<name>/`;
  a part some games share that is not a genre (a format, a body, a world) → `kits/<name>/`;
  only this game → `games/<game>/` (a kit one game owns: `games/<game>/kits/<name>/`). Genres and kits are both plugins. Dependencies run game → plugin →
  engine; `make agents-check` holds them. **Build it as generic as it can be**: a feature any
  game would want (screenshots, saves, video capture, the console) goes in the engine whole,
  its settings, cvars and console commands with it, and a game adds only its wiring (a key, a
  folder, a name: a few lines). Glue that two games would write alike is the engine's too: lift
  it there rather than copy it (`engine/capture/screenshot.hpp` and
  `engine/render/screenshot_copy.hpp` are the pattern). Porting a classic game into Shooter's
  Edge: [`docs/porting-games.md`](docs/porting-games.md) places each piece and setting.
- **ONE NAME, ONE MEANING, PER GAME.** A cvar name two games share may mean two things (a classic
  game's `crosshair` or shadow setting is not the next one's). Every game keeps its own classic
  meaning and default: a newer game's better look never reaches an older game by a shared name.
  A setting lives in the lowest layer whose games all mean the same by it (engine, genre plugin,
  game); a game that registers a name a lower layer has declares it `same` (one setting, the
  game's default) or `own` (the game's meaning, the lower one set aside while it is loaded), and
  an undeclared meeting is a clash a test fails. Settle a name's meaning in each game by reading
  its source (a GPL directory's rule) before declaring it. Two games' names for ONE thing are one setting in our
  name with each game's spelling a synonym (settings and commands alike), and a game's spellings
  and defaults exist only while it is the game loaded, so one config serves the whole series
  (`docs/porting-games.md` § One name, one meaning; `docs/console.md` § Layers).
- **ONLY WHAT THE GAME NEEDS** (G4). Before you build a component, name the Fall Line
  feature it serves. A general-purpose feature with no user is out of scope.
- **FAST, AND PROVEN FAST** (G2). Hot paths do not allocate, branch on virtuals or chase
  pointers. A performance claim carries a before-and-after measurement in the PR
  (`perf` skill).
- **DETERMINISTIC ON ITS OWN TERMS** (G1). The simulation produces the same IEEE 754
  doubles for the same seed and inputs on every compiler and OS, so replays, ghosts and
  tests reproduce everywhere; the golden tables in `tests/golden/` are the engine's own
  record of those bits. Matching a reference implementation's bits is NOT a requirement: a
  deliberate change of behaviour rewrites the affected goldens in the PR that makes it, and
  says why. No `<cmath>` transcendentals in simulation code, no FMA contraction and no
  fast-math. Randomness only from `core::Rng`. Every simulation module lands with a golden
  test (`determinism` and `testing` skills).
- **LABS, NOT GUESSES** (G9). Every subsystem, plugin and game has labs (`docs/labs.md`).
  A change in a lab's subject runs it before and after (`--tag=before`, then
  `--compare=before`) and puts both in the PR. A milestone row is done only when the labs
  in its `Labs:` line run in `make labs-smoke` (`labs` skill).
- **AGENT-ACTIONABLE OUTPUT** (G6). Every error, assert and log line says what failed,
  where, and the next action to take (`docs/architecture.md` § Diagnostics). **Players are
  people:** a line a player reads in the game (console, chat, menus, a server's refusal) reads
  like a game's words, never `next:` or backticks (§ Player text, held by a test).
- **GREEN, THEN MERGE** (G7). CI must pass on every row. A PR you open is yours to drive
  to green, and you merge it (squash) once it is green. Never skip or weaken a test to
  get there.
- **A SHARED FEATURE ENDS ON THE PORTING CHECKLIST.** A feature the classic games share is done only
  when its row is in [`docs/porting/features.md`](docs/porting/features.md) (what a new game hands in,
  even "nothing", and how to see it working) and every game already in is connected or named a gap.
- **WHEN A TASK IS DONE, NAME THE NEXT STEP.** Update the roadmap row's status file
  (`docs/goals/<row>.md`), then name the next open milestone row as the follow-up.
- **SHOW THE WORK IN PICTURES.** Every progress report and every finished PR comes with
  pictures: a lab's screenshots, before and after side by side, a chart of the numbers, a
  diagram of a design, or a table of measurements drawn as an image. Nearly all work can be
  shown this way; the labs exist to make that cheap (`labs` skill). Put the pictures on one
  page linked from the report and the PR, never as loose attachments: `ge lab publish <id>
  --before=before` writes that page for a lab's run.
- **SAY WHAT `ge` LACKED.** `ge` is the agent's whole interface (G6), so it grows from what
  agents miss. When a task would have been easier with a `ge` command or flag that does not
  exist (to build, debug, inspect, measure or optimise), say so in the PR description under
  **ge wishlist** and to whoever directs the work: the command, what it would answer, and the
  steps it would have saved. Check `ge help` and the open rows in `docs/goals.md` first, and
  add a wish that recurs to `docs/goals/ge-backlog.md`, one line under its group.
- **SKILLS LEARN.** Read each loaded skill's lessons before the first edit, and before the
  commit record what the session learned, fix what the skill got wrong, and promote what
  is always true (the `skill-reflection` skill). Lessons ship in the same PR as the work.
- **THE MAIN ENVIRONMENT IS LINUX WITH NO GPU.** Every test, lab, scenario and screenshot
  harness runs headless in a GPU-less Linux container, rendering in software. The
  secondary environment is an Apple M3 Max on macOS (Metal), used only for what the
  container cannot do (GPU timings, Metal or real-GPU-only bugs, interactive play;
  `docs/rendering.md` § Where it is developed). When a task needs the Mac, say so to the
  user and open a GitHub issue labelled `needs-mac` with the exact commands, what to look
  at and what to paste back. Never do that because the Mac would only be faster.
- **`make precheck` BEFORE EVERY PUSH.** It runs, in about 40 seconds, the gates that cost
  threads the most CI rounds (fmt-check, agents-check, libm-check, lint and Clang's warnings on the changed files,
  `cli_diagnostics_test`, the tests the change reaches and the smoke digests of the labs it
  reaches, `ge digest --affected`). A game repo's is `ge precheck`.
  **It builds only what the change reaches** (`node tools/change-scope.mjs` says which, before any
  build): a change that stays inside one game module (`games/shooters_edge/games/q3/`), one game, one
  plugin, one engine module or tests compiles those files, every file that includes one and the
  programs they link into, and no other game's tests; a build file, a shader or anything else the
  build reads builds everything. So keep a change inside its module when it can be, and working on
  one game, build and play it with `make quake3` rather than `make build`.
  Run it in the background when it is long (a tool's background mode re-invokes you when it
  exits); never poll it in a loop.
- **OPEN A PR AS A DRAFT; MARK IT READY ONLY WHEN IT CAN LAND.** A draft runs no CI (the runners
  are a small shared pool). Mark it ready for review (`gh pr ready <pr>`; for an agent,
  `POST repos/<owner>/<repo>/pulls/<n>/ccr/ready_for_review`) only when the work is finished,
  `make precheck` passes, and the branch merges cleanly with `origin/main` (merge it in first);
  that is what starts CI, and then arm auto-merge. Pushing work in progress to a draft is free.
- **AFTER PUSHING A PR, CHECK IT EVERY 15 MINUTES UNTIL IT IS MERGED.** Each check-in looks at
  the checks AND the merge state, since a branch left behind main is where threads get stuck:
  `build/<preset>/ge ci <pr>` answers both in one command. A conflict: merge `origin/main`,
  resolve it, `make precheck`, push. A red check: fix it and push. `main` merges only through
  GitHub's merge queue: right after each push, arm squash auto-merge on the PR (`gh pr merge
  <pr> --auto --squash`), which puts it in the queue once its pull-request checks pass; the
  queue then runs the whole matrix on the tree that lands and squashes it, or ejects it with
  the failing row named (fix, push, it re-queues). A direct merge is refused. The check-ins
  still catch conflicts, which auto-merge waits on forever. Schedule the check-ins; never sleep in a loop.
- **Every work session ends with the `commit` skill.**

## Build and test

```sh
sudo tools/setup-ubuntu.sh  # an Ubuntu 24.04/22.04 machine brought up to what the tree needs; a no-op when it is
tools/setup-macos.sh  # the same for a Mac, from a fresh install (Homebrew, the Command Line Tools, every tool); never sudo
powershell -ExecutionPolicy Bypass -File tools\setup-windows.ps1  # the same for Windows (MSVC's Build Tools, every tool by winget); not elevated
make help         # every make target, one line each (a bare `make` prints it too)
make install      # the games (se, quake, quake2, quake3) and the CLIs (ge, secli) on PATH as commands in INSTALL_DIR (~/.local/bin); make install:<name> one, make cli builds the CLIs
make setup        # once per machine: the setup script above that fits it (sudo on Linux)
make run:fall_line # a game's window, its executable built first on the release preset (make run lists them; ARGS go to the game)
                  # Fall Line is SWITCHED OFF by default (GE_FALL_LINE, docs/goals/M99.md): no test or lab of it or its kits; -DGE_FALL_LINE=ON brings it back
make quake3       # one classic game alone, built as its own client and opened (make quake, make quake2 the same; make build:quake3 only builds): the engine, the plugins and that one game module, in build/release-q3
make clean        # old build files removed, the player's settings, saves and recordings in build/ kept (DRY=1 only says what)
make build        # cmake --preset debug && cmake --build (PRESET=release for -O2, no sanitizers)
make build-lean   # everything but the test executables (what a cloud session's start builds: the debug tests' executables overrun its disk)
make test         # build + ctest;  make test T=cli_ builds and runs only the tests the regex names
make fmt          # clang-format in place;  make fmt-check is what CI runs
make precheck     # BEFORE EVERY PUSH: fmt, agents, libm, fragments, build, lint, the tests and the labs' digests the change reaches (~40 s, more when it reaches labs)
make lint         # clang-tidy's bug-finding checks, in parallel (BASE=origin/main: only what the change reaches)
make clang-syntax # Clang's front end (-fsyntax-only, -Werror) over every file: the warnings GCC lacks and the macOS build has, and the int-to-float conversions MSVC refuses (BASE=origin/main: only what the change reaches)
make labs         # list the labs;  make lab LAB=level ARGS="--seeds=38" runs one
make lab LAB=synth # every voice the synth can play, metered, pictured and written as WAV
make lab LAB=audition # Fall Line's bank, the skier's beds and the bot's run, metered and written as WAV
make lab LAB=trace ARGS="--seed=38 --log=course=debug" # one run step by step: trace.tsv, charts, log.txt
make lab LAB=anim ARGS="--scenario=turns" # the skier's figure frame by frame: filmstrips, onion skins, joint faults
make lab LAB=world ARGS=--diff=before # the last run's pictures against the kept run's, per distance band
make sim SEEDS=38 # the bot down a seed: the run report table and its line on the map (the sim lab)
make sim ARGS=--rivals=3  # the same with a field of four: the field table, every line drawn
make play         # an agent at the controls: the play protocol on stdio (engine/play/session.hpp)
build/debug/play why runs/fall_line-38.inputs --step=1200 --around=6   # why the bot did it (ge why)
build/release/play bench --seeds=38 --rivals=3   # Fall Line's step timed per zone (ge bench's engine half)
make labs-smoke   # every lab at its smoke flags, twice (a picture lab once), digests against tests/digests/
make agents-check # symlinks, skills ↔ this router, the line cap (warns past 1000: split into 500-800; fails past 2000), ge: tags (writing docs/index.md), lesson fragments
make index        # write docs/index.md from every file's ge: tags (gitignored: never committed)
make find Q="noise sample_field"  # files, skills, lessons and the porting map matching any word
make lessons ARGS="port --scope=engine/core"   # read a skill's lessons, filtered (no ARGS: the inventory)
make ge ARGS="new ../snow-racer"  # the ge command line (ge help): scaffold a game repo, then grow it with ge alone
make ge ARGS="asset build skier"  # a model rebuilt in headless Blender off the game's data (GE_BLENDER: a blender, or a python with bpy)
make golden       # regenerate the golden tables (working area: porting/porting.mk, porting/README.md)
make golden-libm  # the golden tables that reach a transcendental (same place)
make ledger       # every porting ledger's counts from its rows (ARGS=--missing: the missing count); no ledger keeps a total by hand
make libm-check   # no <cmath> transcendental in simulation code
make manual       # the player's reference manual: build/manual/user-manual.html from every program's own registrations
make release-check # the changeset fragments valid + tools/release.py's tests; prints the next version
make shaders-check # every embedded WGSL shader compiled by Tint offline, set by set, and held to its size budget (needs GE_GPU)
```

**A cloud session starts the build itself.** `.claude/settings.json`'s SessionStart hook runs
`tools/session-start.sh`, which runs `tools/setup-ubuntu.sh` (the one list of Linux packages, CI's
too) and then `make build-lean` (the debug preset, reusing `build/debug/`: everything but the test executables, which `make test T=` and precheck link as they run them) in the background while you read. Before you
rely on the build, `tools/session-start.sh --wait` blocks until it is done and exits with its
result; the output is `build/session-start.log`, the one-line state `build/session-start.status`.
`make build`, `make test`, `make shaders-check` and precheck wait for it on their own (`tools/configure.sh`), so
two builds never regenerate `build/debug/build.ninja` at once.
**The hook fires only when the session starts IN this checkout:** a project thread that starts
above it (several repositories side by side) never reads this tree's `.claude/settings.json`, so
there, run `tools/session-start.sh` yourself as your first command. Every build in a new cloud
container starts warm either way: `make build` installs ccache if it is missing and restores the
compiler cache and `.cache/deps/` from the shared project folder (`tools/ccache-share.sh`), and
a good build saves them back. Merging main in stays cheap: each build first takes the debug objects
GitHub compiled of the newest main (`tools/ccache-share.sh pull`).

**Linux is checked here, before the push; CI runs only what can differ elsewhere.** `make
precheck` is the Linux gate (GCC debug+ASan on Mesa's lavapipe: the build, the lint, Clang's
warnings, the shaders, the tests and the labs' digests the change reaches), and CI
(`.github/workflows/ci.yml`) runs no Linux test or lint on a pull request or in the queue. A pull
request runs the gates (fmt-check, agents-check, libm-check, release-check, the changeset rule:
cheap, and the queue's combined tree needs them) and `clang-syntax`: Clang's front end over the
changed files with the tree's warnings and -Werror, no build (`tools/clang-syntax.mjs`), which
catches what GCC lets through and Apple Clang refuses; the merge queue adds the Linux GCC release
compile (`linux-gcc`, its compiling spread over six runners: what a narrow change reaches by
`tools/change-scope.mjs`, everything
otherwise) and the same Clang check after it, and beside it Shooter's Edge with each game alone
(`se-alone`), all on the compiler cache `cache.yml` saves after each merge. THE
MATRIX RUNS ON MAIN: every push to main runs Windows (MSVC: its warnings, its CRT) and macOS (Apple
Clang on arm64: another compiler and ISA), each building everything and running the whole suite,
so the goldens and the labs' digests are held on both, plus the Linux GCC release row and
`packaging.yml` when the commits since the last tested one reach `engine/cli/ge`, `engine/play`,
`engine/lab`, the templates or the build, or it was red there; a running main run is never cancelled
(a push waiting behind it is replaced by the next, whose run answers for both), so each one answers
the `main-red` issue, and the PR that broke main fixes it first. The daily run adds the other
Linux rows (GCC debug+ASan, Clang release, arm64), the whole-tree lint and the whole packaging; the
label `full-ci` runs all of that on a pull request that fears another platform. The ruleset requires one check, `required`, which
passes when every job passed or was skipped by those rules. A golden failure on one row points at
that row's compiler or libm. GPU and window tests run where there is an adapter and skip (CTest's
exit 77) where not; the Linux rows under `full-ci` run them on lavapipe with `GE_GPU_REQUIRE=1`,
as the container does. A shipped change carries a `.changes/unreleased/` fragment (or the `no-changelog`
label). Releases are dispatched, never hand-made (`release` skill,
[`docs/publishing.md`](docs/publishing.md)).

## Where things live

Each row names a directory and what it is for, never its files: a file's entry is its own
`ge:summary` and keywords, read with `make find Q="<words>"` or the generated `docs/index.md`
(`make index`). A pull request edits a row only when it adds a directory or changes what one is
for, so parallel pull requests do not collide here; `make agents-check` holds each row to 240
characters.

| Path | What | Skill |
| --- | --- | --- |
| `engine/core/` | The deterministic pool: the PRNG, the math, the vendored libm, number semantics and text, noise, heightfields, quaternions, the sun and moon, the log channels, parallel bakes | `determinism`, `debug` |
| `engine/loop/` | The fixed-step run clock between the display's frames and the 120 Hz step | `sim` |
| `engine/lab/` | The lab contract and runner (`ge::lab`): metrics, tables, captioned shots, digests, reports, the CPU raster and PNG, picture diffs, series, stats, charts, pose tracks; `labs/` the engine's own labs | `labs`, `debug` |
| `engine/play/` | The play contract (`ge::play`): a game's spec and run, the recorded session and its protocol, input logs, shots, recordings, the bench, and the `play` executable's command line | `agent-interface` |
| `engine/prof/` | The profiler (`ge::prof`): zones, allocation counts and the counting allocator, the peak resident set; feeds no digest | `perf` |
| `engine/ai/` | The bots' layer (`ge::ai`): the decision record `ge why` reads, the hands that look human, paths, thinking on a schedule, sight and memory, steering, choosing | `bots` |
| `engine/wind/` | The wind (`ge::wind`): a pure function of place and time over a field (mean, gusts, veer, the log-law profile, shelter, local sources); a world's wind is one field of it | `water` |
| `engine/water/` | The water (`ge::water`): bodies and the one `sample` query, the sea a wind grows over a fetch, floating, swimming, the colour from what is in the water, flowing water and its tiers | `water` |
| `engine/detail/` | Brush detail (`ge::detail`, `docs/detail.md`): convex solids and bevels on their exposed edges, receivers, decals, debris that thins out, soft shades under bodies, rings round a wader, the test hall | `detail` |
| `engine/ragdoll/` | Bodies that die (`ge::ragdoll`, `docs/ragdoll.md`): the corpse (marks, jointed solids, nerves, the hide, tearing and the cut, crowds), and the human draft off a mesh's frames | `assets` |
| `engine/bake/` | The light bake (`ge::bake`): charts and the atlas, a BVH ray tracer, direct light, colour bounce and the light's direction a luxel, worked out once on the CPU | `render` |
| `engine/glass/` | Windows as glass (`ge::glass`): a level's window faces planned as panes (thickness, broken and framed rims, stands), their pictures read as tint, paint, etching and leads; drawn by `engine/render/glass.hpp` | `render` |
| `engine/relight/` | The living light (`ge::relight`): tiles on a lattice that name the lamps they see, their shadows' edges, the bounce and its links, a figure's light; the GPU half is `engine/render/relight.hpp` | `render` |
| `engine/particles/` | Particle effects as data (`ge::particles`): the effect text a game or a mod ships, a burst or a trail thrown from it on a seed; thrown fire and lightning that seeks its target; no GPU | `render` |
| `engine/grass/` | The grass (`ge::grass`): kinds and recipes, covers from a heightfield's region or a mesh's floors, every blade scattered off its triangle's seed, a blade's sway in the engine's wind | `grass` |
| `engine/cli/toolkit/` | The commands `ge` and every game's player CLI share (`ge::toolkit`, `docs/gamecli.md` § The toolkit): the answer shape, rows run under the caller's name, a plugin's tool, pak, qc, mod, map | `agent-interface` |
| `engine/cli/ge/` | The `ge` command line for game repos (`cmake/Cli.cmake`): the command catalog, the answer shape and findings, and one file per command group | `agent-interface` |
| `consumer-skills/` | The skills a game repo gets from `ge new` and `ge skills sync`, compiled into `ge`; written for a game repo, never for this one | `agent-interface` |
| `scaffold/` | The game repo `ge new` writes, as `.in` files with placeholders, compiled into `ge` | `agent-interface` |
| `templates/` | What `ge add` writes (a system, a test, a lab of each kind) and the starting games of `ge new --game=<name>`, compiled into `ge` | `agent-interface` |
| `*/assets/<name>/` | Built models (`ge asset`): the manifest, the Blender builder, the committed .glb and its data | `assets` |
| `*/labs/` | Labs beside their subject, compiled into the one `labs` executable | `labs` |
| `games/*/mods/` | A game's sample mods for its mod seam (`docs/mods.md`), each built as a package by `ge_add_mod` into `build/<preset>/mods/` | `mod` |
| `window-recipes` | Driving a game's window with no one at the keyboard: a recipe cfg (`sleep`, `menu_press`, `menu_select`, `menu_list`, screenshots, `condump`), the runner, checking menus against live or local servers |
| `engine/console/` | The console (`ge::console`, `docs/console.md`): cvars and their tiers, the console language, aliases, binds, cfg files, the drop-down console's model | `console` |
| `engine/replay/` | Replays (`ge::replay`, `docs/replays.md`): a run watched again off its input log, the keyframes a seek starts from (the game's `Run::clone`), the player's seek in a step budget, the transport | `replay` |
| `engine/face/` | Faces that act (`ge::face`, `docs/movies.md` § Faces and limbs): a face only painted on a few triangles cut fine and bent (smiles, lids, brows, a mouth that opens), its marks as text, a made-up head | `movie` |
| `engine/movie/` | The movie maker (`ge::movie`, `docs/movies.md`): a film's text file (`.ges`) as a timeline, any moment a pure function of time; its look, sounds, words and files; played from the console, saved as a video | `movie` |
| `engine/tv/` | TV (`ge::tv`, `docs/tv.md`): a match's replay file stream from a source, held by a delay in game time, fanned out to viewers and relays; chat up, the tree's count; over engine/net; the trial | `replay`, `net` |
| `engine/account/` | Player accounts (`ge::account`, `docs/accounts.md`): the store a master keeps, names reserved by a key folded per game, Argon2id secrets, one-time login codes, the throttle, its log | `net` |
| `engine/save/` | Saves (`ge::save`, `docs/saves.md`): the save file (header, meta, tagged versioned chunks, directory, XXH64), the state described once for its writer and reader | `save` |
| `engine/capture/` | Video with sound (`ge::capture`, in `ge_play`; `docs/replays.md`): the Matroska and fragmented MP4 muxers and readers, I420, the encoders, the export's A/V clock, the live capture, the sync fixture | `replay` |
| `engine/broadcast/` | Streaming to a video service (`ge::broadcast`, `docs/replays.md` § Broadcasting): the stream key and its store, RTMP and FLV, the bitrate by the send queue, reconnects, the lab's ingest | `replay`, `net` |
| `engine/net/` | Multiplayer networking (`ge::net`, `docs/networking.md`): addresses, the wire, UDP and TCP sockets, links, the simulated network, sessions, LAN discovery, replication; the only place socket headers are included | `net` |
| `engine/hops/forward/` | Forward (`ge::forward`, `docs/tv.md`): an opaque hop for any game's datagrams, chained by a route set up before the game's handshake; the dial, the allow list, alive, NAT rebinding, capped answers | `net` |
| `engine/webtransport/` | WebTransport (`ge::webtransport`, `docs/hub.md`): the session a browser page opens (QUIC by ngtcp2, TLS by picotls, the HTTP/3 it needs), its datagrams; the certificate trusted by hash | `net` |
| `engine/hops/proxy/` | Proxy (`ge::proxy`, `docs/tv.md`): a near and a far hop over a slow link: each game datagram repeated and packed against the last one the other end holds, sessions with an allow list, the trial | `net` |
| `engine/cli/game/` | A player's game CLI (`ge::gamecli`, `docs/gamecli.md`): the command table and answer, settings through the catalog, servers, players, rcon, hosting, joining, logs; `ge_add_game_cli` | `agent-interface` |
| `engine/serverlist/` | The server browser page (`ge::serverlist`, `docs/networking.md`): JOIN A GAME over the server list, masters, web lists, LAN, rendezvous and routes; `sb_` settings, sort, filters, kept lists, joins | `net`, `ui` |
| `engine/server/` | The server core (`ge::server`, `docs/servers.md`): `ServerGame` a game plugs in, the frame, the node, session and hosting round it, the dedicated process (`ge_add_server`), the sample game and trial | `net` |
| `engine/hub/` | The hub (`ge::hub`, `docs/hub.md`): a game's `HubSpec`, the poller of masters and status records, the index, the JSON API, HTTP with server-sent events, the process (`ge_add_hub`) | `net` |
| `engine/web/` | The web (`ge::web`, `docs/hub.md` § Watching in a browser): a game's viewer in the browser: its arguments from the hub's page, the page's calls (fetch, paint, canvas, status line); `ge_add_web_viewer` | `net` |
| `engine/blueprint/` | The texture grower (`ge::blueprint`, `docs/blueprint.md`): a small painted texture read by a network, drawn again large with every map; `painter/` invents what it learns from, `train/` the trainer | `textures` |
| `engine/texgen/` | Procedural textures (`ge::texgen`, `docs/textures.md`): the `.tex` recipe, tileable noise, the layer kinds, the bake to maps and its disk cache; `library/` the specimens | `textures` |
| `engine/snow/` | Snow over any ground (`ge::snow`, `docs/snow.md`): the layer and its cover, sparse fixed-point tiles, `sample`, `press` and imprint records, reference contacts, the snapshot | `snow` |
| `engine/vfs/` | Content files (`ge::vfs`): packs, zips, the search path, wads; the one file inside gzip, zstd, xz, bzip2, tar, zip, 7z, LHA or RAR; the zstd stream recordings are packed with (M18a, M23j) | `vfs` |
| `engine/input/` | Input devices (`ge::input`, `docs/input.md`): the device model, events, state, dead zones, actions and bindings, rebinding, wheels' roles, touch, players, feedback, the event log, simulated devices | `input` |
| `engine/camera/` | The camera (`ge::camera`, `docs/camera.md`): poses, followers, the rigs (first person, boom, mounted, orbit, planted, free), shake, transitions, the stack, the scripted subjects | `camera` |
| `engine/viewmodel/` | The first-person held weapon (`ge::viewmodel`, `docs/rendering.md` § The view model): its form and grip mount, its place in the view, its light from the world, the CPU reference | `render`, `camera` |
| `engine/services/` | Platform services (`ge::services`, `docs/services.md`): one interface for a store's achievements, stats, boards, cloud, presence, friends, overlay, DLC and screenshots; the simulated and offline stores | `services` |
| `engine/mod/` | Mods in C++ (`ge::mod`, `docs/mods.md`): the C ABI header, the manifest, the SHA-256, the library file, the loader; `cmake/Mods.cmake` builds a package | `mod` |
| `engine/platform/` | SDL3 (`GE_PLATFORM`): the window, the input devices as `engine/input` events, the frame clock, the audio device; the only place SDL is included | `platform`, `input` |
| `engine/gpu/` | The native GPU device over Dawn (`GE_GPU`): adapters and tiers, pipelines and the manifest, surfaces, targets, timers; the only place webgpu.h is included | `gpu` |
| `engine/shader/` | Shader text (`ge::shader`, no GPU): a shader's features as `#if` blocks, the sets it ships and its size budgets, the cut text, what an entry point reaches, the pruned text | `gpu` |
| `engine/render/` | Generic rendering mechanisms (`docs/rendering.md`): the frame and its pass table, sky, terrain, shadows, Hi-Z, TAA-U, bloom, post, meshes, instances, skinning; WGSL beside each | `render` |
| `engine/audio/` | The synth (`ge::audio`): the voice vocabulary, the DSP graph, sounds and racks, the meter, WAV; deterministic, no platform | `audio` |
| `engine/assets/` | Authored models: the glTF loader and writer, the skeletal model file (.iqm), the `Model`, posing and CPU skinning; no GPU | `assets` |
| `engine/ui/` | The 2D layer (`ge::ui`): paints, the draw list, images, fonts, the CPU raster, backdrops, menus as a model and a view; no GPU | `ui` |
| `engine/charset/` | The bitmap fonts (`ge::charset`, `docs/charsets.md`): ten ASCII charsets as committed atlases and their builder, the noise layers, the text looks, text layout | `ui` |
| `engine/overview/` | A level from above for spectators (`ge::overview`, M62): floors shaded on the CPU, liquids a layer, roofs over what is covered, a mesh drawn small as a figure or icon; readers fill it | `map-design`, `ui` |
| `engine/hud/` | The HUD kit (`ge::hud`): faces over TrueType or a charset, the frame and anchors, readouts, bars, pips, banners, the feed, the layout check | `ui` |
| `genres/` | The genres (shooter, racing): plugins every game of one genre links, built as `ge_<name>` (`cmake/Genres.cmake`, checked by `tools/check-plugins.mjs`) | `plugins` |
| `kits/` | The kits: plugins that are not a genre (formats, bodies, VMs, the bots), the same contract and build as `genres/` | `plugins` |
| `genres/racing/` | The racing primitives (`ge::racing`): the control tape, the record book's policy, the standings | `racing` |
| `games/fall_line/kits/mountain/mapgen/` | The world generator (`ge::mountain::mapgen`): the piste and the ski area by stage, the rule books, the real faces and hints, the digest; `picture/` the map on the CPU | `mountain` |
| `games/fall_line/kits/mountain/lifts/` | The lifts run (`ge::mountain::lifts`): every carrier round its loop as a pure function of the clock | `mountain` |
| `games/fall_line/kits/mountain/air/` | The air at run time (`ge::mountain::air`): the wind's gusts and veer, the fall's squalls and the visual range, as pure functions of the map and the clock | `mountain` |
| `games/fall_line/kits/mountain/app/` | The mountain as drawn (`ge_mountain_app`, with the GPU): the snow's material, the trail map, the trees, the weather's look | `mountain`, `render` |
| `games/fall_line/kits/mountain/tarn/` | A tarn a game lays on a map (`ge::mountain::tarn`): the site in a cirque, the lobed shore, the basin dug or filled flat, its ice on the map's day | `mountain` |
| `games/fall_line/kits/mountain/analysis/` | The rule book re-checked on a finished map (`ge::mountain::analysis`) | `mountain` |
| `games/fall_line/kits/mountain/village/` | The village's streets (`ge::mountain::village`): the street plan below the hub, the ground under it, the trees felled for it | `mountain` |
| `games/fall_line/kits/skier/` | The skier on the snow (`ge::skier`): the step, the snow, the limits, the skis and tuning, the trees, the body and its injuries, the hand-built maps, the ride scenarios | `skier` |
| `games/fall_line/kits/skier/app/` | The skier as seen and heard (`ge_skier_app`): the rig and figure, the wind and snow beds, the tracks | `skier`, `audio` |
| `games/fall_line/kits/snowmobile/` | The snowmobile on the snow (`ge::snowmobile`): the spec, the step, the body, the drive, the bot's hands, the scenarios | `snowmobile` |
| `games/fall_line/kits/helicopter/` | The helicopter in the air and on the snow (`ge::helicopter`): the spec, the step, the bot's hands, the downwash, the scenarios | `helicopter` |
| `games/fall_line/kits/paramotor/` | The powered speed wing a skier flies (`ge::paramotor`): the spec, the wing on its lines, the engine, the acro, the bot's hands, the scenarios | `paramotor` |
| `kits/bsp/` | The classic BSP families (`ge::bsp`, `docs/levels.md`): 29, BSP2, 38 and 46 read into one map view, refused when damaged; fixture writers for each | `bsp` |
| `kits/morph/` | Classic vertex-animated models and sprites (`ge::morph`): skins, the seam split, every frame a morph target, refused when damaged; fixture writers; smooth normals | `morph` |
| `kits/gen3/` | The third engine generation's shared technology (`ge::gen3`, M114): text, the wire, the entity space, the bot library, module hosting, recordings and TV; `app/` models drawn as meshes | `gen3` |
| `kits/rooms/` | The engine's own level format (`ge::rooms`, `docs/levels.md`): rooms, openings and solids in a few bytes, the .gelv bytes and text form, rooms grown from seeds | `rooms` |
| `kits/move/` | Character movement for the first-person games (`ge::move`, `docs/movement.md`, GPL): the knobs and presets, the step over a trace callback, the box world, the strafer, the scenarios | `move` |
| `genres/shooter/` | The first-person shooter's simulation (`ge::shooter`): the classic player move in floats, clip hulls and their trace, hulls from brushes, the recorded scenarios | `shooter` |
| `genres/shooter/app/` | What a shooter draws that other games would not (`ge_shooter_app`, with the GPU): powerups that show what they do, on the item, its carrier and the weapon in his hands | `shooter`, `render` |
| `kits/shooterbots/` | What the shooter's games read of the bots (`ge::shooterbots`): the nav proven by the move, sight, aim skills, traits, team talk, item tables, arsenals, maps' book, hot spots, nets' rows | `shooterbots`, `bots` |
| `kits/quakec/` | The QC VM and compiler (`ge::quakec`): the progs loader and checker, the interpreter, strings, builtins and extensions, the profiler, the assembler, the QC compiler, the `qc` tool, the compiled-module VM | `quakec` |
| `games/fall_line/sim/` | Fall Line's own simulation (`fall_line_sim`): the state, the step, the course, the free ride and lifts, the bot and the field, the headless run, the hunt, the play contract | `sim` |
| `games/fall_line/cfg/` | Fall Line's cvars (`fall_line_cfg`): every setting a cfg may change, bound to the Settings its app reads | `console` |
| `games/fall_line/sound/` | Fall Line's sound (`fall_line_sound`, no GPU): the bank, the route, the listener, the mix | `audio`, `sim` |
| `games/fall_line/camera/` | Fall Line's camera (`fall_line_camera`, no GPU): the ladder of engine rigs and the camera key, the skier as the subject, the trunks and posts it answers | `camera` |
| `games/fall_line/controls/` | Fall Line's controls (`fall_line_controls`, no GPU): the actions and default bindings, the player's file, the rebinding walk, what is felt, the run played by hand, scripted sessions | `input` |
| `games/fall_line/hud/` | Fall Line's HUD (`fall_line_hud`, no GPU): the free ride's snapshot, the news, the words, the view | `ui` |
| `games/fall_line/labs/` | Fall Line's labs, the headless ones and the GPU's | `sim`, `labs`, `audio` |
| `games/fall_line/hub/` | Fall Line's hub (`fall_line_hub`): the engine's hub keeping the game's runs (input logs), each row read by playing the run out headless | `net`, `sim` |
| `games/fall_line/app/` | Fall Line's presentation (`fall_line_app`): the pass table, the look, the scene, the views, the `fall_line` window; then the HUD | `platform`, `gpu`, `render`, `ui`, `audio` |
| `games/shooters_edge/view/` | Shooter's Edge's held weapons (`shooters_edge_view`, no GPU): the free set's mounts, kicks and muzzle lights, the hand that switches and fires them, the view-model cvars | `render`, `shooter` |
| `games/shooters_edge/hud/` | Shooter's Edge's HUDs (`shooters_edge_hud`, no GPU): the classic, modern and compact looks, `hud_style`, the free art, the classic set's pictures | `ui` |
| `games/shooters_edge/classic/` | The classic layer below the game modules (`ge::classic`, M73): content layer, protocol family, place names, item roles, the classic look, the classic-enhance readers | `classic`, `vfs`, `net` |
| `games/shooters_edge/games/<id>/defs/` | A classic game's numbers and pure functions (`q1`, `q2`, `q3`): its move, weapons, bodies, items, monsters' tables; built with its game, read by shared code and remix | `classic`, `shooter` |
| `games/shooters_edge/profiles/` | Shooter's Edge's game half of each classic game as header-only data: programs, fallback map, items, words, sounds; beside the content row (`games/shooters_edge/enhance`) | `shooter` |
| `games/shooters_edge/enhance/` | Classic enhance, a Shooter's Edge module (`SE_MODULES`): the pack checked, the cache and its stages, textures by `engine/blueprint`, lightmaps; `tool/` for `ge tool` | `enhance` |
| `games/shooters_edge/menu/` | Shooter's Edge's main menu (`shooters_edge_menu`, no GPU): the classic pages on ESCAPE, rows wired to cvars, the rest dimmed, the pack's own pictures, classic enhance under OPTIONS | `ui` |
| `games/shooters_edge/labs/` | Shooter's Edge's labs | `labs`, `ui` |
| `games/shooters_edge/cli/` | Shooter's Edge's player CLI (`secli`): its Spec over engine/cli/game (places, the classic protocol, launch words, settings), classic enhance's group, its demos | `agent-interface`, `shooter` |
| `games/shooters_edge/server/` | Shooter's Edge's server: the host, its slots and input log, the dedicated binary; the mod server (QC builtins and extensions, hooks, the test and baseline mods, a progs from a path) | `shooter`, `quakec` |
| `games/shooters_edge/games/q1/server/` | Quake's server: the program server (a progs, a match mod's module), the campaign host, its rules in C++ as native programs (`rules_*`, M52h: arena, campaign) | `quakec`, `shooter` |
| `games/shooters_edge/livemap/` | Shooter's Edge's live map (`shooters_edge_livemap`, M62): a match from above on TV and in demos, the map alive; the window's keys and layouts | `map-design`, `replay` |
| `games/shooters_edge/games/q1/` | The Quake and QuakeWorld module (M73): `net/` the QuakeWorld protocol, the single-player netgame and the TV, `server/` (its rules too), `client/`; left out by `SE_GAMES` | `shooter`, `net` |
| `games/shooters_edge/games/q2/` | Shooter's Edge's Quake II module (M60l): its own files beside the shared tree's layout (`net/`, `server/`, `client/`, `hud/`, `menu/`, `bots/`, `rules/`) | `shooter`, `net` |
| `games/shooters_edge/hub/` | Shooter's Edge's hub binary (`sehub`): the engine's hub with the game's modes and words | `net` |
| `bot/` | The standalone bots (`sebot`, `docs/sebot.md`, GPL): a client of any server; `brain/` the brain, `<id>/` a game's module, `runs/` runs on our servers for labs, `cli/` | `bots`, `shooterbots` |
| `games/fall_line/web/` | Fall Line's web viewer (`fall_line_viewer`, the `web` preset with `GE_WEB_GAME=fall_line`): a run's input log fetched, played again and drawn on the page's canvas | `net`, `render` |
| `games/shooters_edge/web/` | Shooter's Edge's web viewer (`shooters_edge_viewer`, the `web` preset): the packs and a demo fetched from a hub, the match played on the page's canvas | `net` |
| `tests/` | `<topic>_test.cpp`, one CTest case each, one executable a module; `check.hpp` (the harness), `golden.hpp`, `golden/` | `testing` |
| `porting/` | The WORKING AREA (above): the porting guide, the porting map, the golden-table generators. Deleted when porting ends | `port-module` |
| `tools/` | The repository's checks and scripts: `check-agents.sh`, `agents-index.mjs` (the `ge:` tags, `docs/index.md`, `make find`), `skill-lessons.mjs`, `precheck.sh`, `change-scope.mjs`, `lint.sh` | `write-code` |
| `CMakeLists.txt`, `CMakePresets.json`, `cmake/`, `Makefile`, `.github/workflows/` | The build and CI | `build` |

### Finding things

Agents find code by grep, so the tree is built to be grepped:

- **Every source file ends its leading comment with a `ge:` tag block**: `ge:summary` (one
  line), `ge:keywords` (lower-case concepts in the engine's words, kebab or snake case),
  `ge:skill`, and `ge:test` where it applies. The format is the `write-code` skill's §
  Discovery tags. `make agents-check` fails an untagged file, an unknown skill, a missing
  test path, a keyword with a capital, and the retired tag that named a file's reference.
- **`make find Q="word word"`** searches every file's tags, every skill's description,
  every lesson's title, scope and concepts, and the porting map's rows at once (so a
  reference identifier still finds the engine file while porting lasts). `grep -rn "ge:keywords.*<word>"` is the
  same search for files alone. A search that misses is fixed by adding the word you tried to
  the right file's `ge:keywords` (`skill-reflection`, question 6).
- **`docs/index.md`** is generated from the tags by `make index` (and by `make agents-check`) in
  your own checkout. It is gitignored, so it is never committed and never conflicts: run
  `make index` to read it, or `make find` to search without it.
- **One name, everywhere**: a module `engine/loop/run_clock.hpp` has its test
  `tests/loop_run_clock_test.cpp` and its golden `tests/golden/loop_run_clock.txt`; a plugin's
  test is `tests/<plugin>_<file>_test.cpp`. Names are `snake_case`.

### Stated once

- **The FP flags**: `ge_fp` in `cmake/Fp.cmake` (the root `CMakeLists.txt` and
  `cmake/Mods.cmake` include it), linked by `ge_core` (so by every target) and published with it
  as `ge::fp`. **The instruction-set baseline** (AVX2 on x86-64): `ge_isa` beside it, published
  as `ge::isa`. `ge_flags` is the tree's own warnings and sanitizers, never published.
- **The plugin contract** (homes, layout, naming, dependencies, registration):
  `docs/architecture.md` § Plugins; built by `cmake/Genres.cmake`, checked by
  `tools/check-plugins.mjs`.
- **The engine's modules**: each `engine/<module>/module.cmake` builds its target and registers it
  with one `ge_module(...)` call (`cmake/Modules.cmake`): published or not, its directories,
  simulation code or not. The package, the tests, the labs and the checks read that; a new module
  is a new directory and its row above, and edits no shared list.
- **World conventions**: the plan is x/z with y up; heading 0 = +z,
  clockwise from above; pitch tips-up positive; roll right-side-down positive; `steer`
  and `edge` positive to the right. Stated in `engine/core/math.hpp`'s header.
- **The PRNG**: `engine/core/prng.hpp`. Nothing else makes random numbers.
- **The transcendentals**: `engine/core/libm/libm.hpp` says which vendored upstream each
  function is (fdlibm, and glibc's pow). Nothing in simulation code calls `<cmath>`'s.
- **Number semantics** (rounding, `to_int32`/`to_uint32` wrap, `imul`, NaN-aware
  `max`/`min`, `sign`, `mod`): `engine/core/num.hpp`; numbers as text (`to_fixed`,
  `to_string`): `engine/core/num_text.hpp`.
- **The test harness**: `tests/check.hpp`. Bit comparison is `CHECK_BITS`.
- **The audio rate and format**: `kRate` (48 kHz) in `engine/audio/voice.hpp`, interleaved stereo
  float; the device converts to the hardware. The faders are the synth's buses (`bus_gain`).

## Commit and PR conventions

- Conventional commits (`feat(core): …`, `fix(render): …`, `docs: …`, `ci: …`), scoped by
  directory. PRs are squash-merged, and the PR title is itself a conventional subject.
- A PR states which milestone row it serves and includes its golden or perf evidence.

## Skills

Skills live in `.agents/skills/`, each one a `SKILL.md` with `name` and `description`
front matter and a `.lessons/` directory (`skill-reflection`). `.agents/skills/README.md`
lists them by group, and `tools/check-agents.sh` checks that this table, that README
and the directories agree.

| Skill | Load it when |
| --- | --- |
| `start-work` | Before any task: a clean tree, synced with `origin/main`, the milestone row named |
| `write-code` | On every code change: file shape, naming, comments, the edit loop, the line cap |
| `split-big-files` | A source file past 1000 lines (the check or the size hook names it): split by subject into files of 500 to 800, behaviour unchanged |
| `commit` | To end every session: the gates, the commit, the push, the PR, driving it to green, merging |
| `skill-reflection` | At the start and end of a session: read and record a skill's lessons |
| `determinism` | Anything in `engine/core`, any floating-point or RNG question, a golden failure |
| `port-module` | Carrying a module over from its reference source (the working area's skill: `porting/`) |
| `port-game` | Bringing a whole classic game in, or moving one to the shape every game shares: the target area by area, the steps in order, the source a session may read, the skill each step loads |
| `clean-room` | GPL source for code in an MPL directory, or source not compatible with GPL-2.0-or-later anywhere (the Quake 4 SDK): a reader in a separate session writes the facts, you never read, build or recall the source |
| `lift` | Moving or rewriting code from one directory into another (a game's or a plugin's code lifted into a plugin or the engine, code brought in from outside): the licence gate, the clean-room lift for GPL code bound for MPL, the similarity gate and the GPL audit (`make gpl-audit`) |
| `classic-compare` | Checking ours against the original Quake or Quake II black-box: the same scenario staged in the original's agent tools and in ours (`se-original`), pictures, monster places and moves compared; proved by running both, the original's GPL source read to explain a difference |
| `game-pictures` | Taking a picture of a game that repeats: a spot staged headless (`se-client --views`), the original's, a demo's moment (`-demovideo --from`), one setting before and after, a flicker; never through the player's own settings |
| `port-from-ledger` | Building any piece of a classic game from its checklist ledger; writing the ledger first for a game that has none |
| `gap-analysis` | The occasional audit of a ported game's ledger against its reference: rows re-checked, rows added, the missing count before and after |
| `testing` | Writing a test, a golden table or a golden generator |
| `lean-tests` | A feature is done and its proof labs and tests are still in the tree, or asked to prune labs and tests: retire them into a few long-standing regression tests, CI time and coverage measured before and after |
| `build` | CMake, presets, dependencies (`FetchContent`), compiler flags, CI workflows |
| `release` | A changeset fragment, `cmake/Packaging.cmake`, a public target, cutting or dry-running a release |
| `layering` | Before implementing anything: the checklist that puts each piece on its rung (engine, genre, kit, classic layer, Shooter's Edge shell, game module), the baseline every game gets, and the audit for code sitting too high |
| `plugins` | Deciding where code lives (engine, plugin or game), adding a plugin, moving code between homes |
| `racing` | `genres/racing`: the control tape, the record book's policy, the standings |
| `mountain` | `games/fall_line/kits/mountain`: the generated ski mountain (mapgen, analysis, `level_digest`) |
| `skier` | `games/fall_line/kits/skier`: the skier on the snow (`step_skier`, the snow, the limits), the body and its injuries, the hand-built maps, the ride scenarios |
| `snowmobile` | `games/fall_line/kits/snowmobile`: the snowmobile on the snow (`step_sled`, the body, the drive), what throws its rider, the bot's hands on it, the sled scenarios |
| `helicopter` | `games/fall_line/kits/helicopter`: the helicopter (`step_heli`, the rotor, the disc, the landing, the strikes), the downwash, the bot's hands on it, the heli scenarios |
| `paramotor` | `games/fall_line/kits/paramotor`: the powered speed wing a skier flies (`step_para`, the wing on its lines, the engine, the fold, the cut-away), the air it flies in, the bot's hands on it, the para scenarios |
| `vfs` | `engine/vfs`: content files and archives (the pack archive today; search paths, zips and directories in M18a), reading a file out of an archive, a refused archive |
| `enhance` | `games/shooters_edge/enhance`: the player's own classic packs (the shareware pack or the full game; known releases named by SHA-256) (the release zip and its LHA installer, an installed folder, the pack) and enhanced into a local cache (the upscale, height, normal, roughness and glow maps, the lightmap stage), the `enhance` tool, the `enhance` lab; nothing derived is committed |
| `bsp` | `kits/bsp`: maps in the classic BSP families (version 29, BSP2, 38, 46) read into one view (surfaces, lightmaps, tree, clusters, visibility, entities, 46's patches tessellated), refusing damage; the fixture writers; the `bsp` lab |
| `map-design` | Designing or improving a multiplayer map: the game's jump and blast-jump numbers (`map-moves`), layouts for duel, 2on2, 4on4, FFA and midair, a plan's `area` and `trick` intent, bots' matches held to it (`map-intent`), maps as Python scripts (`tools/mapsdk`) |
| `morph` | `kits/morph`: classic vertex-animated models and sprites read into one view (skins and groups, the seam split, frames as morph targets), refusing damage; the fixture writers; per-frame smooth normals; the `morph` lab |
| `gen3` | `kits/gen3`: the third engine generation's technology every game on it shares, moved out of Quake III Arena's module (M114): text, the wire, the entity space, the bot library, module hosting, recordings, models drawn; what a game on it hands in; moving a part in |
| `rooms` | `kits/rooms`: the engine's own level format (rooms, openings, solids, materials with a texture reference and a relief), its bytes (.gelv) and text form, growing rooms from their seeds (rock, crag, stones, ashlar, tiles, planks, corrugated, dents; caves by surface nets), the `rooms` lab |
| `quakec` | `kits/quakec`: the QC VM (`call_function`, every opcode on 32-bit floats, the call convention and its guards, faults with QC stack traces, the profile), the progs loader and checker, the classic engine-side layout, strings, the builtin table and the extension registry, the assembler and the sample program, the QC compiler (`compile_qc`, `ge qc build`), `ge qc` and the `qc` lab; the standard builtins, the entity text and the mod server (`games/shooters_edge/server`: the catalogue, the hooks, a progs from a path, the `se-mod` lab); the baseline mod and the campaign in C++ (`games/shooters_edge/games/q1/server`, the `se-baseline` lab); the M18c, M18d and M18p rows |
| `shooter` | `genres/shooter`: the classic player move in 32-bit floats (`player_move`, `run_command`, every move type and server setting), clip hulls and the line trace, hulls from brushes, the move's solids, the recorded scenarios and the `pmove` lab; the M18o rows |
| `shooterbots` | `kits/shooterbots`: the bots any shooter links (the pilot, the nav, senses, aim, dodge, temper and traits, features, team talk, the command source, recipes read off people); the `bots` skill beside it |
| `classic` | `games/shooters_edge/classic` and each game's `defs/`: what the classic games share below their modules: the content layer (search path, load orders, open calls) and the classic protocol family (channel, info strings, wire) |
| `sim` | `games/fall_line/sim`: `create_game`, the step, the bot, the headless sim CLI, the run clock |
| `platform` | `engine/platform`: SDL3, the window, input, the gamepad, the audio device, files |
| `textures` | `engine/texgen`: a procedural texture's `.tex` recipe and its layer kinds (bricks, planks, panels, noise, dirt, dust, grime, wear, rust, moss, snow, glow), tileable noise, texture references a level stores, the bake to albedo, normal, ORM, glow and height and its cache, `ge texture`, the `texgen-*` labs; the M31 rows; `engine/blueprint`, which grows a small painted texture (M127) |
| `texture-references` | Growing `engine/texgen` from reference textures as inspiration (another game's walls, photographs): fetch to scratch, sheet, name the techniques, build them, steer recipes with `texgen-compare`, publish, delete; no pixel or source name enters the tree; M31d |
| `move` | `kits/move`: a moving character's knobs, presets and step (ground and air acceleration, friction, jumps, strafe jumping, steps, slopes, crouch, slide, flight), the trace a world answers, the box world, the strafer, the scenarios, the `move-*` labs; the M28 rows |
| `input` | `engine/input`: keyboards, raw mice, gamepads, joysticks, wheels and pedals, touch; actions, contexts, the bindings file, rebinding, the device database, players and hot-plug, rumble and force feedback, the event log, the simulated backend; `play/devices`; the M19 rows |
| `move-scripts` | Making the player in a running game move from a text file: a movement script written from nothing (walk, aim, jump across lava) or a player's recording, run headless, followed in the console's log and corrected |
| `camera` | `engine/camera`: the pose and its roll, the followers, the subject and the world's queries, the rigs (first person with bob, roll and kick; the boom; the mounted head; orbit, planted, free), shake and comfort, cut, blend and inertialize, the camera stack, the scripted subjects and the camera labs; the M26 rows |
| `gpu` | `engine/gpu`: the native GPU device over Dawn (Dawn's `webgpu.h`), feature tiers, buffers, pipelines and the manifest, WGSL and `make shaders-check` |
| `render` | A draw pass, the pass table, GPU-driven instances, shadows, sky, TAA-U, post, lab captures, extraction from `GameState` |
| `assets` | `engine/assets`: an authored model (glTF), posing and skinning, the `models` lab, exporting from Blender |
| `original-assets` | Making an asset of our own (figure, creature, weapon, prop, texture, sound, map) that does an existing one's job without deriving from it, and all content of Shooter's Edge's base game: the wall, the brief, the spec template, the checks, the judge |
| `held-weapons` | A first-person held weapon: a Blender builder over the shared kit, the one pair of hands and jointed arms (IK), the `fire` clip, staging it beside the game's (`se-weapon-stage`, `scripts/stage.sh`), putting it in the game; M48e |
| `audio` | The synth, a voice, a bed, the audio thread |
| `ui` | The 2D layer, text, fonts, backdrops, menus, the HUD, a card, the dev UI |
| `labs` | Writing, running or reading a lab: a measurement, a captioned screenshot, a scenario, a drive, a bench; the before-and-after a PR owes |
| `debug` | Finding out why a run behaves as it does: log channels and `--log` dumps, series traces and spans, the outlier rule, the charts (PNG + SVG), `ge graph` |
| `perf` | Any optimisation, a benchmark, a profile, a cost claim |
| `agent-interface` | Diagnostics wording, consumer skills, the `ge` CLI (M12) |
| `detail` | `engine/detail`: bevels on brush edges (exposed, buried, thin, flat), the receivers grid, decals (scorch and its embers, bullet holes, blood; masks, the atlas, the clip, the pool, ageing), the marks of a game's events (`shot_hit`, `bleed` by health lost), a surface's class by its texture's name, the test hall and the `detail-*` labs; the M42 rows |
| `movie` | `engine/movie`: films in the game (machinima, frag movies): the `.ges` file, scenes from demos, cameras and lenses, configs, voices and music, subtitles, `movie_` commands, `.gesz`, title pages, transitions, saving an `.mp4` or a lossless `.mov`, helping a player make one, what a game hands in; the M197 to M199 rows |
| `water` | Water and wind: `engine/wind` (the field, gusts, the log-law profile, shelter, local sources), `engine/water` and its passes as M24's rows land (bodies, waves, floating, swimming, colour, flow), their labs |
| `grass` | Grass: `engine/grass` (kinds and recipes, covers from a heightfield or a mesh's floors, the blade scatter, the sway in the engine's wind) and `engine/render/grass` (the GPU scatter, thinning, the blades drawn), their labs |
| `bots` | Anything a bot decides: `engine/ai`, the decision record every bot writes, `Run::trace`, `ge why`, making a bot more human, paths and thinking on a schedule (M16) |
| `snow` | `engine/snow`: a layer of snow over any ground, `sample`, `press` and imprint records, the reference contacts, the snapshot, `ge snow`, the snow labs, the M29 plan (`docs/snow.md`) |
| `console` | `engine/console`: a setting (cvar) added or named, its tier, cfg files and the console language, aliases, scripting, binds, the drop-down console, `ge cvar` and `ge cfg`, the `console` lab (M21) |
| `variables` | Before adding or changing a setting (cvar) in Shooter's Edge or a classic game: the layer it registers in, its name and synonyms, classic, truthful or modern, classic mode (`vid_classic`) holding a modern one where it is registered, the quality rows |
| `replay` | `engine/replay`: watching a run again: a game's `Run::clone`, the keyframes and their thinning, the player's seek in a step budget, the transport; later the replay file, the instant replay, the director, spectating by inputs and the video export (M23) |
| `free-assets` | Sounds and models made free by others: the sources and the licences this repository can carry, fetching and unpacking, a game's registry of what it needs (Shooter's Edge's `games/shooters_edge/content/`), picking without listening, converting to our names, `classic.assetmap`, CREDITS.md |
| `save` | `engine/save`: saves: the save file (header, chunks, directory, checksums), the state described once (`describe`, since and until, `GE_SAVE_PLAIN`), `ge save inspect`, the save labs; the M25 rows (the run saved, slots, pictures, characters, cloud, the content cache) |
| `net` | `engine/net`: multiplayer networking: sockets, the simulated network and its conditions, captures, the wire format, connections and channels, nodes up to 32, sessions (lobby, teams, chat, kick, reconnect), LAN discovery, NAT traversal (STUN, the rendezvous, hole punching, the relay, a port opened by PCP, NAT-PMP or UPnP), fake traffic, the `net-link`, `net-session` and `net-reach` labs; the M17 plan |
| `services` | `engine/services`: platform services (achievements, stats, leaderboards, cloud, presence, friends, overlay, DLC, screenshots) behind one `Backend`, the game's catalog, the simulated and offline stores, the `services` lab; Steam and other stores' backends, the SDK kept out of the tree; Discord's presence over its local IPC and the `discord` lab (M20) |
| `mod` | `engine/mod` and a game's mod seam (Shooter's Edge's `sim/mod_api.hpp`, `mod_host`): the C ABI and its growth, the manifest and the loader, the state block and determinism, `cmake/Mods.cmake`, `ge mod`, the sample mod and the `mod` lab; the M52 rows |
