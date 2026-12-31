---
name: shooter
description: "Use for genres/shooter in gameengine2: the first-person shooter's simulation half. The classic player move in 32-bit floats (every step in order, every move type, the server settings at the modern defaults), clip hulls (planes, clip nodes, point contents, the box hull, the line trace with its 1/32 back-off), hulls built from convex brushes, the move's list of solids and its traces, the recorded scenarios the move is held to, and the pmove lab; the classic game loop (the game-program seam, entities, the area tree, world traces, physics frames on the run clock, thinking, toss and bounce, step, pushers, touches, new missiles, a player's packet and command, the client's commands and prediction), Shooter's Edge's native program and scripted match, the thrown-entity vectors and the se-loop lab; the M18o rows. Also the bots' navigation proven by the move (nav.hpp: floor nodes off the hulls, walk, drop and jump links proven by player_move, movers tagged, routes on ai/path, plats ridden), the nav course and the se-nav lab; M18r1. Also the pilot (pilot.hpp: a route played as usercmds through ai/hands, jumps from a run-up, the strafe jump, doors waited for and barred, plats ridden), its runs on the course and the server's arena (games/shooters_edge/bots) and the se-pilot lab; M18r2. Also the bot's senses and aim (senses.hpp: what a client is sent, sight in a cone by the trace, hearing, memory; aim.hpp: skill profiles on ai/hands, turn_axes; bot.hpp: the pilot with senses and aim, a slot's command source), the watched duel and the se-senses lab; M18r3. Also the fighter on the baseline mod (bot/brain/fighter.hpp: stats, item timing, mode, goal, weapon and trigger on ai/choose; fight_run.hpp: four fighters on the arena), the se-bots lab; M18r4. Also the engine mover's classic row over brush worlds (`row.hpp`, `hull_world.hpp`) and its parity; M18e. Also the server's host, its bot slots and command sources, the input log and its replay, the stand-in bot, the sesv binary and the se-server lab; M18f. Also the loop's settings a QC server uses (first_dynamic, a full pool reusing the last entity, the command's movement); M18p's loop changes."
---

# The shooter plugin

`genres/shooter/` (`ge_shooter`, namespace `ge::shooter`) holds what any first-person shooter on
the engine moves its players with, and how its bots find their way. It depends on the engine's
core and `ai` (`ge_add_genre(shooter ENGINE core ai ...)`: the nav graph searches on `ai/path`).
The axes are the map format's (x and y across, z up); a game converts to the engine's y-up at its
edges. `docs/shooters-edge.md` is the design;
`docs/goals/M18o.md` is the row.

| File | What |
| --- | --- |
| `shooter/vec.hpp/.cpp` | `Vec3f` in float: `dot`, `length` (root in double), `normalize`, `angle_vectors` (radians rounded to float, sines through `core/libm`) |
| `shooter/hull.hpp/.cpp` | Clip hulls: `Plane`, `ClipNode`, `Hull`, `point_contents`, `trace_hull`, `make_box_hull` |
| `shooter/brush_hull.hpp/.cpp` | Hulls from convex brushes as a plane chain: `build_point_hull`, `build_box_hull`, the player's box |
| `shooter/bsp_world.hpp/.cpp` | A read brush map (29, BSP2) as the server's brush models: hull 0 from the node tree, hulls 1 and 2 from the clip nodes |
| `shooter/world.hpp/.cpp` | A move's solids (`MoveWorld`): `player_trace`, `box_free`, `water_contents`, `brush_contents` |
| `shooter/map_pack_slot.hpp/.cpp` | A map's pack for any shooter game (`docs/levels.md` § Map packs): `find_map_pack` (beside the map among the mounted files, in a mounted archive's top folder, on disk), `MapPackSlot` (the one open pack), `read_through_map_pack` (a map's file opens its pack, other names read from it; `peek`), `open_map_pack`, `refresh_map_pack`, `map_pack_files` |
| `shooter/map_repo.hpp/.cpp` | A map repository for any shooter game (`docs/levels.md` § Map repositories): `read_map_repo` (a GitHub repository or a web address), the fetch stepped a frame at a time (`map_repo_start`, `map_repo_step`) through three shapes (the map's pack, the map, a package folder listed and built as the pack), `map_repo_file` and `map_repo_keep`, and a server's use of it (`MapRepoHost`, `map_repo_hold`, what clients are told: `map_repo_told`). A game's server calls `map_repo_hold` where its map change happens and its client starts a fetch where it finds the map lacking (QuakeWorld: `games/q1/net/qw_match_rules.cpp` `repo_holds`, `qw_client.cpp` `take_map_repo`); `tests/shooter_map_repo_test.cpp`, `tests/shooters_edge_qw_map_repo_test.cpp` |
| `shooter/pmove.hpp/.cpp` | The move: `MoveCmd`, `MoveSettings`, `MoveState`, `player_move`, `run_command` (the 50 ms split) |
| `shooter/q2_move.hpp/.cpp` | Quake II's move: `Q2State` (packed eighths), `Q2Cmd`, `q2_move` over a `Q2World`; `Q2BrushWorld` over a 38 map's `BrushTracer` |
| `games/shooters_edge/games/q2/server/q2_server.hpp/.cpp` | Quake II's rules as a runner (form `"q2"`): the map from `MapSpec::brushes`, spawn points, each command through `q2_move`, the 10 Hz frame, `kill` and the respawn, `fill_rows` into the world |
| `shooter/slide.hpp/.cpp` | The slide along planes, the step-slide up stairs, `clip_velocity` |
| `shooter/recording.hpp/.cpp` | The recorded scenarios: the text format, `replay` line by line, the tolerance |
| `shooter/hull_world.hpp/.cpp` | The engine mover's world over brush models' clip hulls (`mover_world`, the axes `to_engine`/`to_map`, `contents_at`) and a hull 0's liquids laid as `engine/water` volumes (`add_liquids`) |
| `shooter/row.hpp/.cpp` | The classic row on the engine's mover and swimmer: `classic_rows` from the settings, `row_body`, `row_command` |
| `shooter/row_recording.hpp/.cpp` | The row against the recordings, one command at a time and as runs (`replay_row`, `row_covers`) |
| `shooter/app/look.hpp/.cpp` (`ge_shooter_app`) | Every shooter's picture on classic maps: `Picture` and `add_cvars` (vid_classic, the r_, gl_ and v_ cvars, skins and colours), each cvar's default the value the game's `Picture` holds at the call (`console/words.hpp`'s `values_for_default` keeps the help honest), `world_options`, `post_settings`, the palette grade, `warped_fov`; a game joins its own effects in its look (Shooter's Edge's `app/look.hpp`) |
| `labs/pmove_lab.cpp` | The `pmove` lab: every scenario's worst error, paths from above and the side |
| `flame_stream.hpp`, `flame_reach.hpp`; `labs/flame_stream_lab.cpp` | Thrown fire for any flamethrower, fire trap or breath, header only: a game hands in a nozzle with its numbers (`FlameLaw`, or `flame_law(reach, life, widest)`) once a step and its own sweep; the same fire at any step rate, so the server judges and the client draws one stream. `flame_reach.hpp`: whom it has hold of, how often it may touch him, when he catches fire. The `flame-stream` lab |
| `flame_look.hpp` | The engine's look for that fire and for a shock weapon's seeking bolts, header only. `draw_jet`: a jet as `engine/particles` fire, starting at the gun the player sees. `begin_shocks`, `shock_marks`, `end_shocks`: one source of bolts a shooter, against the game's trace and bodies. No game includes it: the owner says when one does (M77fn) |
| `gun_range.hpp`, `labs/gun_range_report.hpp`; `games/shooters_edge/games/q1/labs/gun_range_q1_lab.cpp` (`q2`, `q3` alike) | The gun range: a game hands in its guns, the original's numbers, `arm` and `step`; each gun fires at a wall and a body and its rounds, rate, muzzle, spread and damage stand beside the original's. The `gun-range-q1`, `-q2`, `-q3` labs; run the game's before and after touching a weapon |
| `antilag.hpp`, `labs/lag_report.hpp`; `games/shooters_edge/games/q1/labs/antilag_q1_lab.cpp` (`q2`, `q3` alike) | Lag compensation: a game records its bodies each frame and hands in `count`, `meets`, `at`, `put`, a shot's moment and its trace; `antilag_shot` rewinds, sweeps, and sweeps again when whoever it met has reached cover. The `antilag-q1`, `-q2`, `-q3` labs: shots that hit by ping, off and on; run the game's after touching its frames' numbers or times, its commands or its hitscan |
| `shooter/pmove_tool.hpp/.cpp`, `tool/main.cpp` | The `shooter` tool behind `ge pmove [<scenario>]` (`engine/cli/toolkit/pmove.hpp`): the recording's scenarios listed, or one replayed through the classic move and the engine's row, its lines and worst errors as JSON, `--chart=<prefix>` its path and errors as SVG and PNG |
| `genres/shooter/speedjump_assist.hpp` | `assisted_command`: the command a client sends for forward and jump on a server without `pm_speedjump` (the jump let go in the air, the side key and a sent yaw) |
| `genres/shooter/rjump_assist.hpp` | The rocket jump helpers' command: `rjump_command` (the shot 80 down or turned half round, attack and jump), the request a seat keeps (`rjump_take`, `rjump_apply` by the launcher's readiness) |
| `games/shooters_edge/server/rjump_rules.hpp` | The helpers on every runner: `sv_rjump`, `sv_rrjump`, the `*rjump` grant, `rjump_packet` before the QC and Quake II runners' frames |
| `shooter/protocol/wire.hpp`, `channel.hpp`, `info.hpp` | The classic protocol family both classic games' protocols share (`ge::classic::protocol`): sizes, quantization, field readers and writers, CRC-16; the net channel; info strings and names. A game's own version, ports, move checksum and usercmd stay in its module (`games/shooters_edge/games/q1/net/qw_wire.hpp`); `net/protocol.hpp` names these in the game's net namespace |
| `shooter/program.hpp` | The game-program seam: hooks and functions by number, the globals |
| `shooter/entity.hpp`, `server.hpp/.cpp` | The entity record and pool, linking, trigger and impact touches, sounds, `server_hash` |
| `shooter/area.hpp/.cpp`, `trace.hpp/.cpp` | The 31-node area tree and its listing; world traces and `test_entity_position` |
| `shooter/physics.hpp/.cpp`, `push.hpp/.cpp` | The physics frame: thinking, toss, bounce, fly, step, noclip, water, new missiles; pushers |
| `shooter/frame.hpp/.cpp`, `client.hpp/.cpp` | The server's frame on the run clock; a player's packet and command, the move's solids |
| `shooter/usercmd.hpp/.cpp`, `predict.hpp/.cpp` | The client's commands; its prediction from the protocol's quantized state, smoothing |
| `shooterbots/nav.hpp/.cpp` | Navigation proven by the move: floor nodes off the hulls, walk, drop and jump links proven by `player_move`, movers tagged, a mover given a travel ridden (top nodes, ride links, the ways off proven with it there), `nav_route` on `ai/path` |
| `shooterbots/pilot.hpp/.cpp` | The pilot: a route played one command at a time (pursuit, the jump's run-up, the strafe jump, the bunny hop, waits and bars, the ride), hands (human, practised), the stuck and lost checks, a slot's command source |
| `shooterbots/hops.hpp/.cpp` | A track (a demo's player, a bot's run) read as a bunny hopper's: velocity, ground, chained jumps, the air's turn against `max_turn`, the view's lag, the summary |
| `games/shooters_edge/labs/se_moves_lab.cpp`, `se_hop_lab.cpp`, `move_study.hpp`, `wire_view.hpp`, `wire_inside.hpp` | The `se-moves` and `se-hop` labs: a demo's player on a real map as wireframes (above, at an angle, from inside), his trips against the pilot's ways, tricks flagged |
| `games/shooters_edge/labs/se_kills_lab.cpp` | The `se-kills` lab: many demos of one map compiled into kill lines and rocket flights over its wireframe, gold shots (xyz) by weapon, heat of deaths and landings, `gold.tsv` for bots |
| `games/bot/runs/pilot_run.hpp`, `labs/se_pilot_lab.cpp`, `labs/nav_top.hpp` | The pilot's runs on the nav course and the server's arena, and the `se-pilot` lab: trails from above, times against proven, humanness |
| `shooterbots/senses.hpp/.cpp` | The bot's senses: what a client is sent (`client_view`), sight in the view's cone by the hull trace, the sounds heard, contacts on `ai/memory` |
| `shooterbots/aim.hpp/.cpp`, `shooterbots/bot.hpp/.cpp` | Aim by skill on `ai/hands`, `aim_angles`, `turn_axes`; the bot: the pilot with senses and aim, a slot's command source |
| `games/bot/runs/duel_run.hpp`, `labs/se_senses_lab.cpp` | The watched duel (a seer and a runner on the arena, the truth kept beside) and the `se-senses` lab |
| `bot/brain/fighter.hpp/.cpp`, `fight_run.hpp/.cpp`, `labs/se_bots_lab.cpp` | The fighter on the baseline mod (stats, items timed, mode, goal, weapon, trigger) and four of them played on the arena; the `se-bots` lab |
| `shooter/toss_recording.hpp/.cpp` | The thrown-entity vectors (`tests/golden/shooter_toss_recording.txt`) and their replay |
| `games/shooters_edge/sim/` | The native program (`rules`), the test arena, the scripted match (`run_match`) |
| `games/shooters_edge/sim/nav_course.hpp`, `labs/se_nav_lab.cpp` | The nav course (stairs, a crate, a pit, two ramps) and the `se-nav` lab: the graph from above, routes as proven |
| `games/shooters_edge/labs/se_loop_lab.cpp` | The `se-loop` lab: the match's events, counts, paths and corrections; the vectors |
| `shooterbots/cmd_source.hpp` | The bots' seam: a slot's command source, read-only on the server |
| `games/shooters_edge/server/` | The server's host (slots, bots' packets, the frame), the input log and its replay, the stand-in bot, the `sesv` binary (`bin/main.cpp`) |
| `games/shooters_edge/client/` | The `shooters_edge` window (M18h's first slice): the search path over a game folder's packs, the listen server (the baseline mod, the player as slot 0, map changes), the keys and raw mouse as commands, the HUD's status and the camera's subject, the eyes and markers, the world's frame; `tests/shooters_edge_listen_test.cpp` (a rocket jump, golden) and the `se-client` lab |
| `games/shooters_edge/client/demos/demo*.hpp`, `timedemo.hpp`, `labs/gpu_se_timedemo_lab.cpp` | Recorded games read frame by frame (the single-player demo, protocol 15, the multiplayer client's recording and the server's multiview recording, protocol 28, told apart by their first bytes, gzip unpacked; `q1_demo_single.cpp`, `q1_demo_client.cpp`, `q1_demo_multiview.cpp`), written in code for tests (`games/q1/client/q1_demo_write.hpp`), and the demo BENCHMARK (`timedemo <demo>`, `-timedemo <demo>`: one demo frame a drawn frame, vsync off; average, max, min, 1% and 0.1% low), playback at the demo's pace (`playdemo`, `demo_speed`, `demo_track`) watched like a video (`demo_playback.hpp`: the play bar, seek, pause, speeds, skips, the highlights found by `demo_scan.hpp` and `demo_highlights.hpp`, `timedemo.hpp`'s timeline and `demo_seek`); a demo turned into a video (`demo_video.hpp`, `-demovideo <demo> <file>`: the frame clock, the demo's sounds `demo_sound.hpp` and voices `demo_voice.hpp`); the voice formats `.qwdv` and `.mvdv` (the voice header) and our recorders (`games/q1/net/qw_record.hpp`); `tests/shooters_edge_demo_test.cpp`, `tests/shooters_edge_qw_record_test.cpp`, `tests/shooters_edge_demo_highlights_test.cpp`, the `se-timedemo`, `se-demo`, `se-demo-video` and `se-highlights` labs |
| `games/shooters_edge/labs/se_server_lab.cpp` | The `se-server` lab: a full server of stand-ins, its players and counts, the log replayed, the trails |

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: the move, clocks,
rules behind the runner, blows, worn arsenals, monsters, recordings, the window, labs. Each line there
cost someone a round.

## Rules

- **Floats where the move is float.** Positions, velocities and every sum are 32-bit floats in
  the order the code writes them (no contraction, the build's flags). Only a length's square
  root and the view's sines are taken in double and rounded to float; the radians are rounded
  to float before the sine. A double literal in a float expression promotes it: write `0.1f` or
  cast on purpose, and say why.
- **Held two ways.** `tests/shooter_recording_test.cpp` holds every recorded line within the
  tolerance (today all 4033 agree in every printed digit); `tests/shooter_pmove_test.cpp` holds
  the move's own bits per scenario in `tests/golden/shooter_pmove.txt`. A deliberate change
  rewrites the second (`GE_GOLDEN_WRITE=1`) and must keep the first green; say why in the PR.
- **The recordings are measurements.** `tests/golden/shooter_recording.txt` is never edited: a
  scenario runs on the scene printed before it.
- **Run the lab before and after** a change to the move or the hulls:
  `make lab LAB=pmove ARGS="--tag=before"`, then `--compare=before`; `--draw=<names>` picks the
  scenarios drawn. Rewrite its digest with `make ge ARGS="digest pmove --write"` when it moves.
- **The loop is the plugin's; the rules are the program's.** Nothing in `genres/shooter` knows a
  weapon, a door or a score: those are a program behind `Program::call` (Shooter's Edge's native
  one in `games/shooters_edge/sim/rules.cpp`; M18p's bytecode one later). Entities are addressed
  by NUMBER, never by pointer: the pool never reallocates, but any program call may free or
  reuse a slot, so check `free` after every `call_program` (and after anything that can call
  one: a link with touches, an impact, a push).
- **The server's clock is the run clock.** `server_frame` advances time as `start_time + frame x
  sv_mintic` (multiplied out, never summed), runs the packets in the order given, then physics;
  nothing reads a wall clock. The match's `server_hash` golden
  (`tests/golden/shooters_edge_match.txt`) and the `se-loop` digest hold a run to the bit.
- **Held three more ways.** `tests/shooter_toss_recording_test.cpp` holds every recorded thrown
  flight (all 454 frames exact today); `tests/shooter_physics_test.cpp` holds the spec's thinking
  examples and the physics' bits (`tests/golden/shooter_physics.txt`); the match test holds the
  whole loop. Run `make lab LAB=se-loop` before and after a change to any loop file.
- **A server replays from its input log alone.** The host logs, per frame, the slot events and
  every packet it handed `server_frame` (a bot's as well as a person's) and the hash after it;
  `replay_input_log` runs the log with no bot at all. So a command source READS the server and
  never writes it, and draws only off its own seeded stream (`core::Rng`), never the server's.
  `tests/golden/shooters_edge_host.txt` and the `se-server` digest hold a server of eight
  stand-ins; run `make lab LAB=se-server` before and after a change to the host, the log or a
  bot.
- **A QC program's server sets the pool's rules.** `ServerSettings::first_dynamic` (33: after all
  32 client slots, as a mod's entity numbers expect) and `full_reuses_last` (a full pool clears
  and reuses the last entity, counted in `spawns_full`) default off, so the native program's
  digests do not move; the mod server (`games/shooters_edge/server`, the `quakec` skill) turns
  both on. `Edict::movement` carries the command's moves to the program before each command.
- **The engine mover's row is held two ways too.** `tests/shooter_row_recording_test.cpp` holds
  every covered scenario's lines within the recordings' own tolerance, step by step and as runs;
  `tests/shooter_row_test.cpp` holds the row's own bits (`tests/golden/shooter_row.txt`). A
  change to `kits/move/step.cpp` or `engine/water/swim.cpp` can move the second: rewrite it
  only when the first stays green. A classic behaviour the row lacks is a new engine KNOB, off
  by default (the `move` skill), never a branch on the classic in `engine/`.
- **The easy jump is the client's hands, never the move's rule.** `assisted_command`
  (`speedjump_assist.hpp`) sends what a strafer would (side key, weaving yaw, jump let go in the
  air) and every server runs it with its classic move; `pm_speedjump` is only the share a server
  states (ours always do, `Setting::always_info`; 0 turns the aid off). Its memory
  (`SpeedJumpAid`) lives in the client (`Listen::jump_aid`, `Remote::jump_aid`), never in
  `MoveState`, so prediction stays exact; `cl_speedjump_view` turns only the drawn view. Another
  move passes its air law (`SpeedJumpRules`; Quake II's `q2_jump_rules`), never a copy of
  the aid.
- Still to come: the cvars bound through `engine/console` (setting `pm_airstep` sets
  `pm_pground`), a map's compiled hulls (M18b) answering `MoveWorld`, and the other entities'
  interpolation on the client (M18h).

Read this skill's lessons first: `make lessons ARGS=shooter`.
