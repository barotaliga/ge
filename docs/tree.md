# Where things live

The tree, a directory a row: what it is for and the skill that owns it. Load that skill before the
first edit. Which home a NEW piece belongs in is the `layering` skill's question.

## The directories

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
| `kits/gen1/` | The first engine generation's file forms (`ge::gen1`, M61): maps of flat rooms, pictures in columns, wall pictures of patches, sounds, refused when damaged; fixture writers | `gen1` |
| `kits/gen3/` | The third engine generation's shared technology (`ge::gen3`, M114): text, the wire, the entity space, the bot library, module hosting, recordings and TV; `app/` models drawn as meshes | `gen3` |
| `kits/rooms/` | The engine's own level format (`ge::rooms`, `docs/levels.md`): rooms, openings and solids in a few bytes, the .gelv bytes and text form, rooms grown from seeds | `rooms` |
| `kits/sectors/` | Rooms and walls in one neutral form (`ge::sectors`, M61al), for every game of flat rooms: lines, sides, rooms, hanging pictures, its check, and the news of what changes in play | `sectors` |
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
| `games/shooters_edge/sim/` | The shell's own match: the built-in arena the headless tests and labs play, and the seam a C++ mod plugs into | `shooter`, `mod` |
| `games/shooters_edge/net/` | The network code the classic games share above the protocol: joining, downloads, queries, routes, the client's stages | `net`, `classic` |
| `games/shooters_edge/client/` | The window's shared half: chat, content, demos, effects, remix, the map drawn | `classic`, `render` |
| `games/shooters_edge/app/` | Classic models, particles and looks as the engine draws them | `render`, `classic` |
| `games/shooters_edge/bots/`, `games/shooters_edge/sound/` | What the shell hands bots that visit another game; a map's ambient sound | `shooterbots`, `audio` |
| `games/shooters_edge/content/` | The free sounds, models and maps the tree carries, the asset map, CREDITS.md | `free-assets`, `original-assets`, `held-weapons` |
| `games/shooters_edge/games/q1/` | The Quake and QuakeWorld module (M73): `net/` the QuakeWorld protocol, the single-player netgame and the TV, `server/` (its rules too), `client/`; left out by `SE_GAMES` | `shooter`, `net` |
| `games/shooters_edge/games/q2/` | Shooter's Edge's Quake II module (M60l): its own files beside the shared tree's layout (`net/`, `server/`, `client/`, `hud/`, `menu/`, `bots/`, `rules/`) | `shooter`, `net` |
| `games/shooters_edge/games/q3/` | Shooter's Edge's Quake III Arena module, Team Arena with it, in the same layout; what its generation shares is in `kits/gen3/` | `gen3`, `shooter` |
| `games/shooters_edge/games/rtcw/` | Shooter's Edge's Return to Castle Wolfenstein module, GPL-3.0-or-later: never opened or searched by a session that writes anything else | `gen3`, `lift` |
| `games/shooters_edge/games/doom/` | Shooter's Edge's Doom module (M61): its install found and its maps named so far; what Doom's engine generation shares goes in a kit | `classic`, `port-game` |
| `games/shooters_edge/hub/` | Shooter's Edge's hub binary (`sehub`): the engine's hub with the game's modes and words | `net` |
| `bot/` | The standalone bots (`sebot`, `docs/sebot.md`, GPL): a client of any server; `brain/` the brain, `<id>/` a game's module, `runs/` runs on our servers for labs, `cli/` | `bots`, `shooterbots` |
| `games/fall_line/web/` | Fall Line's web viewer (`fall_line_viewer`, the `web` preset with `GE_WEB_GAME=fall_line`): a run's input log fetched, played again and drawn on the page's canvas | `net`, `render` |
| `games/shooters_edge/web/` | Shooter's Edge's web viewer (`shooters_edge_viewer`, the `web` preset): the packs and a demo fetched from a hub, the match played on the page's canvas | `net` |
| `tests/` | `<topic>_test.cpp`, one CTest case each, one executable a module; `check.hpp` (the harness), `golden.hpp`, `golden/` | `testing` |
| `porting/` | A WORKING AREA, no documentation: the porting guide, the porting map, the golden-table generators. Deleted when porting ends | `port-module` |
| `tools/` | The repository's checks and scripts: `check-agents.sh`, `agents-index.mjs` (the `ge:` tags, `docs/index.md`, `make find`), `skill-lessons.mjs`, `precheck.sh`, `change-scope.mjs`, `lint.sh` | `write-code` |
| `CMakeLists.txt`, `CMakePresets.json`, `cmake/`, `Makefile`, `.github/workflows/` | The build and CI | `build` |

## Finding things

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

## Stated once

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
- **Whole-number arithmetic** (16.16 fixed point, angles that wrap at 2^32, what happens past
  their edges): `engine/core/fixed_point.hpp`.
- **The test harness**: `tests/check.hpp`. Bit comparison is `CHECK_BITS`.
- **The audio rate and format**: `kRate` (48 kHz) in `engine/audio/voice.hpp`, interleaved stereo
  float; the device converts to the hardware. The faders are the synth's buses (`bus_gain`).
