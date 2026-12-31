# Agent skills

Each skill is a `SKILL.md` playbook under `.agents/skills/<name>/`, with `name` and
`description` front matter and a `.lessons/` directory that `skill-reflection` fills: one
`<unix-timestamp>-<slug>.md` fragment per lesson, read back with `make lessons` and checked by
`make agents-check`. `make find Q="..."` searches skills, lessons, the code's `ge:` tags and the porting map at once.
`.claude/skills` and `.gemini/skills` are symlinks to this directory. `AGENTS.md` is the
router that says which skill to load. `tools/check-agents.sh` checks this list, the
router's Skills table and the directories against each other.

## Session workflow

| Skill | One line |
| --- | --- |
| `start-work` | The preflight: clean tree, sync with main, name the milestone row |
| `write-code` | File shape, naming, the `ge:` discovery tags, data-first design, comments, the edit loop |
| `split-big-files` | A file past 1000 lines split by subject into files of 500 to 800: the subject map, the shapes, the proof nothing moved |
| `commit` | Gates, the public-repo check, commit, PR, green then merge |
| `skill-reflection` | Read lessons first; record, fix, prune, merge, promote and re-key at the end |

## Craft

| Skill | One line |
| --- | --- |
| `determinism` | Bits, not closeness: FP flags, the libm rule, number semantics, golden failures |
| `port-module` | WORKING skill (deleted with `porting/`): carrying a module over from its reference, bottom-up, bit-exact |
| `port-game` | A whole classic game brought in, or moved to the one shape: the target per area, the steps, who reads which source, the skill each step loads |
| `clean-room` | GPL source for an MPL directory, or source not compatible with GPL-2.0-or-later anywhere: a reader in a separate session answers in a document with no code and no source names; the implementer builds from it, never reads or recalls the source, and holds every crossing to `tools/clean-room.mjs` |
| `lift` | Moving code between directories by its licence: the gate (direct, clean room or ask), the clean-room lift, the similarity gate, the whole-tree GPL audit and its manifest |
| `classic-compare` | Ours against the original game, black-box: one scenario staged in both, pictures and entities compared by script |
| `port-from-ledger` | A classic game's piece built from its checklist ledger, rows marked in the same PR; the ledger written first when there is none |
| `gap-analysis` | The occasional audit of a ported game's ledger: every row re-checked against main, missing rows added, the count reported |
| `testing` | The header harness, golden tables, CTest |
| `lean-tests` | A finished feature's proof labs and tests retired into a few regression tests; invoked to prune an area, measured before and after |
| `build` | CMake, presets, pinned dependencies, the CI matrix, workflow hygiene |
| `release` | Changeset fragments, the installed package, cutting a release to GitHub Releases + Packages |
| `sim` | Fall Line's headless simulation: mapgen, the step, the bot, the run clock |
| `platform` | SDL3: window, input, gamepad, audio device, files, focus |
| `move` | Character movement: the knobs and presets, the step, strafe jumping, steps, slopes, crouch, the trace a world answers, the `move-*` labs |
| `textures` | Procedural textures: the `.tex` recipe, the layer kinds, tileable noise, texture references, the bake and its cache, the `texgen-*` labs |
| `texture-references` | Gather techniques from reference textures: scratch-only references, sheets, the missing techniques built, recipes steered with `texgen-compare`, nothing copied or named |
| `input` | Input devices: keyboards, raw mice, gamepads, wheels and pedals, sticks, touch; actions, bindings, rebinding, feedback, the event log |
| `camera` | The camera: poses, followers, the rigs (first person, boom, mounted, orbit, planted, free), shake and comfort, transitions, the stack, the camera labs |
| `movie` | Films in the game: the `.ges` file, stills and sheets, scenes from demos, cameras and lenses, sound, subtitles, the `.gesz`, saving a video |
| `gpu` | The native GPU device over Dawn: device, feature tiers, resources, the pipeline manifest, WGSL |
| `render` | The pass table, a pass's two halves, the rules that keep a frame fast, captures and prices |
| `assets` | Authored models: the glTF loader, posing and skinning, the `models` lab, Blender exports |
| `original-assets` | An asset of our own in place of an existing one, derived from nothing in it: the wall, the brief, the specification, the design, the checks and the judge |
| `held-weapons` | First-person weapons built in Blender: the kit, the shared hands and arms, clips, the staging loop and its script |
| `audio` | The synth's DSP graph, the beds, the audio thread, checking a sound by meter |
| `ui` | The 2D layer and text, the bitmap fonts (engine/charset), the HUD and cards, the strings table, the dev UI |
| `labs` | The lab contract: write, run and read a lab; captions, digests, before-and-after |
| `debug` | Log channels and dumps, series traces, the outlier rule, the chart kit, `ge graph` |
| `perf` | Budgets, measuring, the proofs a speed-up owes, the levers |
| `agent-interface` | Diagnostics as prompts, consumer skills, the `ge` CLI |
| `save` | Saves: the save file and its chunks, the state described once, versions, the save labs, `ge save` |
| `detail` | Brush detail: solids and bevels on exposed edges, receivers, decals that age, the marks of shots and wounds, surface classes by texture name, pieces thinning out, soft shades, wading rings, the `detail-*` labs |
| `water` | Water and wind: the wind's field and sources, bodies of water, waves, floating, swimming, colour, flow, and their labs |
| `grass` | Grass: kinds and recipes, covers from a heightfield or a mesh's floors, the blade scatter, the sway in the wind, the grass drawn, and their labs |
| `bots` | What a bot decides: `engine/ai`, the decision record, `ge why`, making a bot more human |
| `snow` | Snow over any ground: the column model, the cover and tiles, `press` and imprints, the snapshot, `ge snow`, the M29 plan |
| `console` | Cvars and their tiers, cfg files, the console language, binds, the drop-down console, `ge cvar` and `ge cfg` |
| `variables` | Adding or changing a setting the games' way: its layer, its name, classic, truthful or modern, classic mode's hold (`classic_mode`), the quality rows |
| `replay` | Watching a run again: a game's clone, the keyframes, the player's seek, the transport; later the replay file, the director, spectating and the video export |
| `free-assets` | Free sounds and models: the sources, the licences we can carry, the registry, matching, converting, credits |
| `net` | Multiplayer networking: sockets, the simulated network, captures, the wire, channels, nodes, sessions and the lobby, LAN discovery, NAT traversal, port mapping, replication, fake traffic |
| `vfs` | Content files: the pack archive's checked directory and its files as views, zip archives; later search paths and directories |
| `services` | Platform services: achievements, stats, leaderboards, cloud, presence, friends, overlay, DLC and screenshots behind one interface; the simulated and offline stores; Steam's backend; Discord's presence |
| `mod` | Mods in C++: the C ABI each way and how it grows, the manifest and the loader, the state block and determinism, a game's mod seam, `ge mod`, the sample mod and the `mod` lab |
| `window-recipes` | A game's window driven by a recipe cfg: `sleep`, menu keys and ids, the page read as text, screenshots, the runner |
| `move-scripts` | A player moved by a text file: movement scripts (`ge-moves 1`: hold, turn, face, until) written from nothing or a player's recording, run with `controls_play ... log`, corrected from the console's log |
| `game-pictures` | A picture of a game that repeats: a spot staged headless, the original's, a demo's moment, one setting before and after, motion; the player's settings left alone |
| `layering` | Which rung a piece belongs on: the checklist, the baseline every game gets, the audit for code sitting too high |
| `plugins` | Engine, plugin or game: where code lives, adding a plugin, moving code between homes |

## Plugins

One skill per plugin, named after it (`docs/architecture.md` § Plugins).

| Skill | One line |
| --- | --- |
| `racing` | `genres/racing`: the control tape, the record book's policy, the standings |
| `mountain` | `games/fall_line/kits/mountain`: the generated ski mountain, its generator and its rule book |
| `skier` | `games/fall_line/kits/skier`: the skier on the snow, its limits, the body and its injuries, the hand-built maps and the ride scenarios |
| `snowmobile` | `games/fall_line/kits/snowmobile`: the snowmobile on the snow, what throws its rider, the bot's hands on it and the sled scenarios |
| `helicopter` | `games/fall_line/kits/helicopter`: the helicopter in the air and on the snow, the downwash, the bot's hands on it and the heli scenarios |
| `paramotor` | `games/fall_line/kits/paramotor`: the powered speed wing a skier flies, the air it flies in, the bot's hands on it and the para scenarios |
| `bsp` | `kits/bsp`: maps in the classic BSP families read into one view, the fixture writers that make test maps of each, and the `bsp` lab |
| `map-design` | Designing a multiplayer map: the game's movement numbers, layouts by mode, areas and tricks with an intent, and holding a map to it with bots (`map-moves`, `map-intent`) |
| `morph` | `kits/morph`: classic vertex-animated models and sprites read into one view, the fixture writers, smooth normals, and the `morph` lab |
| `gen3` | `kits/gen3`: the third engine generation's shared technology moved out of Quake III Arena's module (M114), what a game on it hands in, and how a part moves in |
| `enhance` | `games/shooters_edge/enhance`: the player's classic packs (shareware or full game) enhanced on the player's own machine into a local cache (textures, their maps, the lightmap stage), run through `ge tool` |
| `rooms` | `kits/rooms`: the engine's own level format, rooms of plain geometry grown from their seeds (reliefs, caves), its text form and its lab |
| `quakec` | `kits/quakec`: the QC VM, the progs loader and checker, the builtin table and extensions, the assembler, `ge qc` and the qc lab; the mod server (`games/shooters_edge/server`) and the se-mod lab |
| `shooter` | `genres/shooter`: the classic player move in floats, clip hulls and their trace, the recorded scenarios and the pmove lab |
| `shooterbots` | `kits/shooterbots`: the bots any shooter links: the pilot, the nav, senses, aim, dodge, team talk's meanings, recipes read off people |
| `classic` | `games/shooters_edge/classic` and each game's `defs/`: the classic games' content layer, protocol family and numbers, below their modules |
