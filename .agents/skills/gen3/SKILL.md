---
name: gen3
description: "Use for kits/gen3 in gameengine2: the third engine generation's technology that every game on it shares (worlds of shader-scripted surfaces and curved patches, the compiled-module VM, the snapshot network), moved out of Quake III Arena's module by row M114: text, the script tokenizer, info lists, key names, the wire and its delta codec, the server and client ends, the entity space and sight, the bot library and the bot map, module hosting, the recordings and the broadcast, 2D stages and models drawn as meshes. Load it before a new game on this technology links the kit, before adding to it, or before moving another part out of games/shooters_edge/games/q3/."
---

# The gen3 kit

`kits/gen3/` (`ge_gen3`, namespace `ge::gen3`, GPL-2.0-or-later) holds what any game on the third
engine generation needs unchanged, so the next game on it (M77) links the kit and never Quake III
Arena's module (`games/shooters_edge/games/q3/`). It also has a drawn half, `kits/gen3/app/`
(`ge_gen3_app`, with the GPU). The kit is built and tested without any game module: a build with
`SE_GAMES` empty of `q3` compiles `tests_gen3` and `ge_gen3_app` alone (M114 step 6). The kit is named by its generation, never by the
engine it plays (`docs/porting/README.md` § The next games, in order).

The survey that says which part is engine and which is game, the cuts each part needs first and the
order of the move is `docs/goals/M114.md` § Survey. A part moves only when it reads nothing of a
game: a game's numbers, records or tables are handed in (a field table, a body record, a link
record), never included.

| File | What |
| --- | --- |
| `gen3/text.hpp` | Numbers read and written as the games read them, info texts (`info_get`, `info_set`, `info_remove`), names compared and cleaned, words split |
| `gen3/lines.hpp` | A server's console line run: commands between semicolons, `vstr` chains (`run_line`) |
| `gen3/script_reader.hpp/.cpp` | Script files read as tokens through their preprocessor (`ScriptReader`) |
| `gen3/words.hpp/.cpp` | Plain text files read word by word (level scripts, arena and bot lists): quoted runs, comments, the rest of a line (`WordReader`) |
| `gen3/info_lists.hpp/.cpp` | Brace blocks of key and value (`read_info_lists`, `info_value`) |
| `gen3/keys.hpp/.cpp` | Key numbers and their names both ways (`key_name`, `key_number`) |
| `gen3/bits.hpp/.cpp` | The bit stream every in-band message is written in: values low bits first, whole bytes as fixed prefix codes (`BitWriter`, `BitReader`) |
| `gen3/adaptive.hpp/.cpp` | The adaptive code a connect packet's info is packed with (`adaptive_pack`, `adaptive_unpack`) |
| `gen3/browse.hpp/.cpp` | A server's answers to a browser and its heartbeats to masters, the game's word handed in (`info_answer`, `status_answer`, `BrowseBucket`, `beats_due`, `heartbeat_text`) |
| `gen3/server_list.hpp/.cpp` | The engine's server list asked and answered for a game: `listed_query<kGame>()` over a `ListedGame` (protocol, kinds of match, own names, whether the short info is asked too) |
| `gen3/channel.hpp/.cpp` | The channel: sequences, a client's qport, long messages in pieces, the mask (`Channel`, `channel_transmit`, `channel_process`) |
| `gen3/server_message.hpp/.cpp`, `server_message_impl.hpp` | A server's message: game state, server commands, snapshots, downloads, what a client keeps (`ServerStream`), over the game's `Records` (entity and player state, their codecs); the templates are instantiated by the game in one file |
| `gen3/packs.hpp/.cpp` | Packs told to clients: ids (MD4 words, `bsp/md4.hpp`), the pure claim and judge, a client held to the packs a checking server names (`packs_listed` for the claim, `packs_unlisted` for its files), the system info's pairs, map pack aliases, a pack sent in blocks; the game's `PackGame` (own packs, program files, which reads count) |
| `gen3/server_end.hpp/.cpp`, `server_end_impl.hpp` | A server end: the handshake and refusals, slots, the game state, commands until acknowledged, snapshots as deltas, the remote console, client messages into events; over the game `G` (records, move, protocol, seats, single-player type, own packs, keyed move codec), instantiated by the game in one file |
| `gen3/serve.hpp`, `serve_impl.hpp` | A match served: the rules behind the server end, levels (settle frames, baselines, clients connected again, seated players back in), frames on the game's step, the rules' asks carried, each client's view by its eyes and the game's pick, restarts, a level resumed from a save (the game's optional `rules_restore` between the settle frames and the baselines, the clock's one jump, `ServeBegin::resumed`), the menu's pause and resting; over a CRTP derived type `D` that answers the rules' table of calls (`Serve<D, G, Text>`, `ServeView`, `serve_pair`), instantiated by the game in one file |
| `gen3/server_settings.hpp/.cpp` | The settings a served match's owner keeps, over the game's `ServerDefaults` (its values, and `without`: the ones it has not): slots kept by a password, ping limits, rates, packs, masters; put to the server end each pass (`server_settings_apply`), and a typed line that names one (`setting_line`) |
| `gen3/server_desk.hpp`, `map_line.hpp` | The console lines every served match answers alike (`server_line`: status, kick, say, info texts, killserver; `server_run_rcons`), the game's few answers in `ServerDesk`; the line that names a map, read and left to the game (`read_map_line`), and the rotation, moved only when asked |
| `gen3/bot_server.hpp/.cpp`, `server_names.hpp`, `vm_words.hpp/.cpp` | The bots' settings of a served match over a game's `BotServerDefaults`, read as one `BotServerSettings`; the generation's spellings of the core's settings and commands (`rconpassword`, `cvar_restart`); `vminfo` and `vmprofile` (`vm_line`). `path`, `dir` and `whereis` are `games/shooters_edge/net/gen3_file_words.hpp` |
| `gen3/masters.hpp/.cpp`, `match_log.hpp/.cpp` | The masters looked up when named and told when it is time (`masters_beat`); the match log written to its file as it grows (`keep_match_log`) |
| `gen3/spots.hpp` | A level's start spots: the walk over a class through the game's find (`each_of_class`) and whether a body's box on a spot meets a player (`space_spot_free`); the game keeps its own pick |
| `gen3/push.hpp` | A mover's push: one part's move carrying riders and shoving bodies, put back when one will not give way, crushing, a pusher that carries only riders, a team that loses the frame (`push_part`, `push_team`), an optional search round a landing, bodies tested by their capsule where the game says so (`capsule`: a rider on a floor that tilts); the game keeps every place, the view's turn, the ground and what may be pushed |
| `gen3/client_end.hpp/.cpp`, `client_end_impl.hpp` | A client end: the handshake's steps, messages out with moves repeated, the server's stream in, events, a pack fetched, a recording of what it plays; over the same game `G` (plus its keyed move writer and the player's `command_time`), instantiated by the game in one file |
| `gen3/run_ahead.hpp` | A client's own player run ahead of the server: unanswered moves replayed on the game's move with what it keeps beside the state (`RunAhead<G>`, `run_ahead_step`), misses glided away, a put taken at once, the snapshot's solids in the way and a lift that carries (`SolidWorld`, `solids_trace`, `solids_from`), things walked over taken by the game's rule (`run_ahead_take`) |
| `gen3/own_events.hpp` | The player's own events heard and seen when made: what the run ahead raised kept and each told once, a different answer from the server told as news (`own_events_ahead`, `own_events_answered`) |
| `gen3/space.hpp`, `space_impl.hpp` | The entity space: sectors, links (the box a predicting client reads), box queries, traces and contents through the map and the entities together; over a game `G` (its entity's link record, its trace, its marks), the map's half a `Collide` seam, instantiated by the game in one file |
| `gen3/brush_collide.hpp`, `brush_collide_impl.hpp` | The space's map half over a brush tracer: brush models moved and turned, boxes by the space's own clip, the version 38 ladder bit; the game's trace also names `surface_flags` |
| `gen3/pick.hpp` | What a client is sent: the snapshot's entities picked by its eyes and portals, the flag word (the game's bits in `PickRules`), camera mode, stand-ins, entities sent unseen, the cap (`sight_pick` over a `PickEnt` reader and `SightLook`) |
| `gen3/sight.hpp/.cpp` | A server's sight: areas joined while doors between them are open (each opening counted), an entity's areas and clusters, what an eye sees, the areas' mask a client is sent |
| `gen3/aas.hpp/.cpp`, `aas_sample`, `aas_route`, `aas_detours` | The bot map (`.aas`, versions 4, 5 and 8; `aas_marks` says which area bits mean what in each): the file read, checked and written, a point's area; a body's line, the areas a line crosses, entities linked into areas; routes by clusters and portals and the `tfl` bits a way needs; detour spots. Plain code: the game keeps its names as aliases |
| `gen3/aas_cache.hpp/.cpp` | The route cache shipped beside a version 8 bot map (`.rcd`): read, checked against its bot map by counts and CRCs, written; its area and portal tables seed the routes (`aas_cache_seed`), its rows say which areas see which (`aas_cache_sees`) |
| `gen3/bot_seen_route.hpp/.cpp` | The first point on the route from a place toward a viewer that the viewer's area sees by the route cache's sight rows (`bot_first_seen`): where a character that cannot reach what it looks into faces |
| `gen3/bot_walls.hpp/.cpp` | Movable walls on a bot map: a game's rule for which (`BotWallRule` in `BotSettings::walls`), their ground shut while they stand (`bot_walls_add`, `bot_walls_see`), the gap one leaves when moved only part of the way, the routes with every wall open and the wall met first on them (`bot_wall_on_way`), false ground |
| `gen3/bot_ground.hpp/.cpp` | The same for walls no table names: marked ground tested by a body put in it (`bot_ground_look`), the way beside a wall by the game's own sweep (`bot_way_beside`), places under a point and round a thing with a box |
| `gen3/bot_spots.hpp/.cpp` | Where a character goes in a fight, searched over the bot map by the route cache's sight rows: the soonest area to hide in from an enemy (`bot_hiding_area`) and to attack one from round a place (`bot_attack_spot`), the game's own questions of an area handed in (`BotSpotAsk`) |
| `gen3/aas_move.hpp/.cpp` | The bot's move foreseen frame by frame over the bot map and a world seam (`AasWorld`), with the body's movement numbers (`AasPhysics`) the game fills; the small tests (on the ground, ladder, swimming, a jump's run-up and run speed) |
| `gen3/bot_settings.hpp/.cpp` | The bot library's named settings (`phys_`, `rs_`, sizes, files) with their shipped values, and the body a bot map is built for (`BotSettings::body`); `aas_physics_from` turns them into the move's numbers |
| `gen3/bot_character.hpp/.cpp`, `bot_chat`, `bot_weights`, `bot_record` | The bot library's data files: characters (traits by skill, blended), chat (synonyms, random lines, match templates, replies, the bots' console), fuzzy weights (switches on inventory, breeding) and `{ field value }` records. Plain code: the game keeps its names as aliases |
| `gen3/bot_world.hpp/.cpp`, `bot_hands`, `bot_goals`, `bot_weapons`, `bot_move*` | The bot library at play: the world the game hands it each frame (entities, brush models, links), a bot's hands, goals (item kinds, level items, goal stacks, choosing), weapons (the list, the best by weights) and moving along the ways (each kind's hands, avoid spots, the grappling hook; a game's options: a goal run past at full speed, `BotGoal::no_slow_approach`, and a view round the next corner, `BotMoveState::look_ahead` → `BotMoveResult::look`) |
| `gen3/angles.hpp` | A direction as pitch, yaw and roll in degrees, and its yaw alone |
| `gen3/mod_bots.hpp/.cpp`, `mod_bots_calls`, `mod_bots_world` | The bot library as a hosted rules module calls it: every library call by the library's own call numbers, records in the module's layout, state slots; and the same library stepped by a game's own brain (`ModBots`, `mod_bots_call`); the game lends its files, world and blast gear |
| `gen3/module_core.hpp/.cpp` | What every hosted module (compiled rules, client game, menus) asks its host, answered once: settings, files, the words handed, script sources, the map's entity text, the date, memory and arithmetic (`ModuleCore`, `ModHost`, `hosted::`); each game's host keeps the table of call numbers |
| `gen3/screen_module.hpp/.cpp` | What a hosted client game and menu module share: the screen's record, names by handle (pictures, models, skins, sounds), pictures with their tint (`ScreenTint`), scenes and their things, sounds, fonts, tags, collected in a `ScreenFrame` (`ScreenModule`, `screen::`); each game's host answers its call numbers through it |
| `gen3/films.hpp/.cpp` | The films a hosted module plays in a square: opened by name, stepped by the wall clock, looped or ended, placed, their pictures kept (`Films`, `film_play`, `film_run`) |
| `gen3/roq.hpp/.cpp` | The generation's `.roq` films read (chunks, cells, block codes, motion, colour, sound) and written for fixtures (`open_roq`, `next_roq_frame`, `roq_sound`, `write_roq`) |
| `gen3/stages.hpp/.cpp` | A 2D material's stages drawn as layered boxes: the stage, its blend factors as the 2D layer's mode, which materials need drawing stage by stage, a wave's value, the boxes over a clock and a white the caller hands in (`Stage`, `stage_blend`, `material_layered`, `wave_at`, `draw_stages`) |
| `gen3/body_move.hpp/.cpp` | A body's move, the arithmetic every game's player move is built from: the view's turn and axes, the water's depth and the bank ahead, friction (`Friction`: the ground's brakes, water, extra rates), the wish (flat, on the ground plane, in three dimensions) and its worth by the command (in double too: `command_scale_wide`, `wade_scale_wide`), the pull, the air's capped pull and the pull by a body's grip, the run along a slope and the slope's keep by the game's rule (`SlopeKeep`), the legs' way and their turn toward where the body went (`legs_turn`), the corpse, the snap, a step up's size for the view (`step_size_class`); a game keeps its step's order and hands in its rates, caps and boxes |
| `gen3/spawn_text.hpp/.cpp` | A map's entity text read: the token rules, a block's pairs and its damage in words, keys by name (the first match, case ignored or kept), the field table (a repeated key's last value), the drop keys by game type (`SpawnDrops`), the class table; a game hands in its tables, its key case and its own drop keys |
| `gen3/level_script.hpp/.cpp` | A level's event scripts: blocks named for a thing, events with an argument and a match rule (any, text, a pain range), actions with the rest of their line, faults by line; the runner (done goes on, not yet waits a frame, a quick event gives the earlier place back), the wait; a game names its events and actions and performs them (`gen3-script` lab) |
| `gen3/screen_parts.hpp/.cpp` | The screen pieces every game shares: the crosshair marks read `a` to `j` through the game's picture opener with their density by the drawn size (`crosshair_marks`), a picture sampled between texels in repeats (`sample_picture`), the console's colours with the foot named by the game (`console_style`, `kConsoleGlyphWidth`) |
| `gen3/menu_file.hpp/.cpp` | The menu language read: a list file, its menus and items as plain data, scripts as text, faults by line; a game adds its own words by table (`read_menu_list`, `read_menu`, `MenuSet`, `MenuWords`, `later_menu_words`) |
| `gen3/menu_font.hpp/.cpp` | The shipped font sheets, which sheet a size takes, a text as boxes of letters (`open_menu_fonts`, `MenuFonts`, `menu_letters`) |
| `gen3/menu_draw.hpp/.cpp` | A menu as an ordered list of pieces on the 640 x 480 field: fills, pictures, texts, films, models, the game's own by number; settings, values, holdings and list rows asked of the game (`draw_menu`, `draw_menus`, `MenuFrame`, `MenuPiece`; `gen3-menu` lab over the player's packs) |
| `gen3/menu_stage.hpp`, `menu_stage.cpp`, `menu_script.cpp`, `menu_input.cpp`, `menu_list.cpp` | A game's menus running: open, close, focus, pointer, keys, scripts, fades and moves, lists, typing, key binding; the game's own words, sounds and settings asked of it (`MenuStage`, `MenuHost`, `MenuRules`, `MenuArgs`; `gen3-menu --keys` walks through them) |
| `gen3/picture_book.hpp/.cpp` | A screen's pictures by name, each found once: a script's material (its layers, what it does with the caller's colour, added light) or a picture file, opened as the game hands in (`PictureBook`, `named_picture`, `draw_named_picture`; a classic game's opener is `classic/picture_opener.hpp`, enhanced copies included) |
| `gen3/screen_field.hpp` | The 640 x 480 field on a screen of any shape: stretched, or in shape with each thing held to a side, a tall screen's HUD split or its page kept together, a square thing about its centre (`ScreenField`, `FieldFit`, `FieldSide`) |
| `gen3/lag_graph.hpp/.cpp` | The graph of a joined game's frames and snapshots and its "Connection Interrupted" (`LagFeed` fed a frame at a time from the join's `NetHistory`, `lag_graph` as marks, `kLagUnanswered`); the game hands in the corner and its pictures' names (`LagLook`) |
| `gen3/menu_show.hpp/.cpp` | A menu's or HUD's pieces drawn through the two above, the game's own handed to it in their turn (`draw_menu_pieces`, `draw_menu_text`) |
| `gen3/figure.hpp/.cpp` | A figure in motion: clips with their own blend-in (`FigureClip`), part clocks (`run_part`: frames timed from the clip's start plus its blend, held or going round its last frames), the swing that follows an angle once left behind, the tag chain (`place_figure`, a figure scaled by one number with its feet kept down); a game hands in its clips, turning rules and tag names |
| `gen3/path.hpp` | A thing on a path: a place and a rate at a time for each kind (`path_at`, `path_rate_at`: still, interpolated, paused, linear, linear for a duration, sine, gravity, low gravity, floating, accelerate, decelerate); a game numbers its kinds (`PathKinds`) and sets its falls (`PathRules`) |
| `gen3/lod_model.hpp/.cpp` | A model at each level of detail: the full model, then each coarser copy (`LodModel`); `open_lod_model` opens them by name, a level's `.mdc` first when the game asks |
| `gen3/app/model_meshes.hpp/.cpp` | The drawn half (`ge_gen3_app`, with the GPU): models as CPU-built meshes of the classic picture: a model's look by its skin file, the mesh list (`MeshList::casts`: each body added then casts a shadow, brush's `cast_shadows.hpp`), a model on a frame lit by the grid and the lights that move, in its fog, its level of detail, by the frame's eyes, the viewer's own body cut (`ModelLook`, `model_look`, `MeshList`, `ModelOnFrame`, `add_model`, `model_detail_level`, `FrameEyes`, `add_model_by_eye`, `OwnCut`) |
| `gen3/demo_file.hpp/.cpp`, `demo_file_impl.hpp` | The client recording (`.dm_68`): blocks of server messages, the opening check, the reader into a game's server stream, the facts and their digest, the fixture writer (`DemoReader<Records>`, `demo_next`, `demo_facts`); a game instantiates the reader in one file |
| `gen3/tv.hpp/.cpp`, `tv_impl.hpp` | A match's multi-view broadcast over a game's `G` (records, most players): keyframes, frames, the one-byte frame, who an entity is for, a player's view (`TvState<G>`, `tv_write_frame`, `tv_read`, `tv_view`); a game instantiates it in one file |
| `gen3/serve_tv.hpp` | A served match (`serve.hpp`) broadcast: taken off the rules' calls (`serve_tv_capture`), written as frames and keyframes for the server core's `tv_frame` and `tv_keyframe` (`ServeTv<G>`), a player's live view, and the core's watch hooks (`tv_watch_hooks<G>`); the game adds `rules_state(n) const` and its `watch_place` |
| `gen3/tv_demo.hpp`, `tv_demo_impl.hpp` | A broadcast to and from the program's own recording, over a game's traits `C` (title, file ending, where players' names are, its dedicated server, its scores line for an eye, and `Told`, what that line is compared with, when its scoreboard says more than scores): `tv_from_demo`, `tv_to_demo`, `tv_demo_export` (one recording a player a level), `tv_demo_players`, and `TvEye<C>`, one eye of a growing stream (the window's `gen3_live_eye`, `games/shooters_edge/client/tv/gen3_live_eye.hpp`). A server's replay file opened in the window as one eye, and the eye changed at the same moment: `Gen3DemoEyes<E>` (`games/shooters_edge/client/demos/gen3_demo_eyes.hpp`), whose functions the game's client module row takes as they stand; its network module hands both makers in (`hand_over`) |
| `gen3/tv_face.hpp`, `tv_face_impl.hpp` | A broadcast shown to the game's own clients: `TvFace<C>`, a server end with no rules behind it, each viewer following one player (fire for the next); `C` says the fire bit, how a followed state is marked, the lines left out and the chat line. Over it in the shell (`games/shooters_edge/net/`): `gen3_tv_relay.hpp` (a server's broadcast, a server of the game as a spectator, or a recording, delayed, to the face and our windows) and `gen3_tv_node.hpp` (`&gen3_tv_open<C>` in a module's row) |
| `gen3/tv_wire.hpp/.cpp` | A TV node's match on the engine's TV wire: keyframe and frame blocks of the replay file version 2, the header naming the game and its level (`TvWire`, `tv_wire_keyframe`) |
| `gen3/botmap.hpp/.cpp`, `botmap_space`, `botmap_areas`, `botmap_ways`, `botmap_spots`, `botmap_movers`, `botmap_clusters` | The bot map built from any map file over a body record: the grown space, the areas, the ways (movers and blast jumps through the game's `BlastGear`: which items are worth one, the blast's reach), the clusters; the one a match plays on (shipped, kept by checksum, or built); a build on a thread of its own is a `core::SideJob` (`engine/core/side_work.hpp`): given up and followed through it, its threads giving way to the game's (its own thread calls `core::give_way()` first); the same bytes on any number of threads |
| `gen3/contents.hpp` | This generation's brush contents bits (solid, liquids, clips, pads, bodies); a game names them as its own |
| `gen3/client_message.hpp/.cpp` | A client's message: the head, reliable commands, the moves' key; moves through the game's keyed command codec (`write_client_moves`, `read_client_moves`, `move_key`) |
| `gen3/delta.hpp/.cpp` | The delta codec: a record as the fields that changed, by a table the game hands in; lists of 16 (or 32-bit entries), keyed values, times, the change-vector form with a game's table of common vectors, and the entity and player frames round them (number, remove bit, body; fields, then the lists behind one bit) (`Field`, `write_fields`, `read_fields`, `write_vector_fields`, `ChangeVectors`, `EntityFrame`, `PlayerFrame`, `ListGroup`, `same_bits`) |
| `gen3/oob.hpp/.cpp` | Connectionless packets: the handshake, words of a line, the packet's info strings (`read_oob`, `OobPacket`, `packet_info_value`) |

## A game on the kit

A game links `ge_gen3` (and `ge_gen3_app` for its drawn half) and hands the kit its own numbers
and records; the kit never includes the game. The pattern (which half a piece is in, the forms a
hand-in takes, the order, how to ask for a part) is `port-game` § 7. What a game hands in here:

| Part | What the game hands in |
| --- | --- |
| The delta codec | Its field tables (entity, player state, command) and frames (the number's word and bits, the body's form, the player's lists), as data (`Field`, `EntityFrame`, `PlayerFrame`) |
| Server and client messages, the recording, the broadcast | A `Records` struct: its entity and player state types, their width and codec functions; its wire limits when they differ from the kit's (`static constexpr WireLimits kLimits`: config strings, reliable commands, message bytes; read by `limits_of<Records>()`); the broadcast adds its most players |
| The server and client ends | A game struct `G`: the records, its keyed move codec, its protocol number, most seats, single-player game type, own packs (`PackGame`) and, for the client, the player's `command_time` |
| The entity space | Its entity's link record and wire state (number, model, solid), its trace with `surface_flags`, its marks; the map half through the `Collide` seam |
| The bot library and the bot map | Its body record (`BotSettings::body`), its move numbers (`AasPhysics`), its world each frame, its `BlastGear`; the contents bits named as its own |
| Module hosting | Its own table of call numbers per module (rules, client game, menus); `ModuleCore` and `ScreenModule` answer the calls they share |
| What a client is sent | Its flag bits and switches (`PickRules`, 0 for a bit it lacks) over a reader of its entities (`gen3/pick.hpp`) |
| A body's move | Its rates, caps and boxes, and the order of its step; the pieces are `gen3/body_move.hpp`'s, each keeping its operand order (a reordered product moves a golden) |
| A map's entities and scripts | Its field, class and drop-key tables and which key match it uses (`KeyCase`, `SpawnDrops`); its events, their match rule and its actions (`ScriptWords`) |
| Figures | Which files make a character and what hangs on which tag; a `gen3::LodFind` (bytes by name) through which the kit and `kits/morph` read them |
| Menus and HUD files | Its script words, settings and lists (`MenuHost`, `MenuWords`), its picture opener |
| The browser's answers | Its heartbeat word, its own pairs in the short answer (`ServerConfig::info_more`), its `ListedGame`; the master and LAN ports stay the game's |
| The served match | A type deriving from `Serve<D, G, Text>` that answers the rules' calls (`rules_start`, `rules_connect`, `rules_move`, the asks read and emptied, the world's entities and players, its info and system pairs, a slot's score and name), its transport (`serve_end`, `serve_admit`, `pump_in`, `pump_out`), its settings (`config.frame_ms`, seed, host name) and its `kPick`; seated players (bots, a campaign's characters) come back through `rejoin` and send commands as clients do |
| What typed words and leaving read like | Its words that never wait and the wait's length (`ServerConfig::words`, a `WordPace`; off with `flood_protect`), and the line everyone reads when a client leaves (`ServerEnd::leave_line`, set after the end is started, as `admit` is). Unset, both are the kit's: a second's wait for every word, `<name>^7 <reason>` |
| A mover's push | A game value whose members keep its places (`body_at`, `body_push`, `body_put`), the view's turn, the ground, what may be pushed, the stop flag and the crush, and for a team the chain, each part's move, the frame lost and the blocked call (`gen3/push.hpp`; Quake III Arena's `Q3Pushes`) |
| The ends on a socket with the native link | Nothing more than its end game: `Gen3Host<EG>` and `Gen3Join<EG>` (`games/shooters_edge/net/gen3_host.hpp`, the shell's, header-only) put the server and client ends on a transport, offer the link in the handshake and honour `sv_protocol`; the game keeps its own names as aliases (`using Q3Host = Gen3Host<Q3EndGame>`) |
| The window's join of its servers | A `Gen3RemoteGame<EG, State>` (`games/shooters_edge/net/gen3_remote.hpp`): its packs, the player's user info, its recording reader, the hands as its command, the turn held for the player, its scene between two snapshots; and hooks it may answer (a snapshot, a game state, a weapon key, settings told, the player run ahead). Its state derives from `Gen3Remote<EG>`; the network row calls `gen3_remote_start`, `_step`, `_stop` and `_settings` over it. Quake III Arena's is `games/q3/net/q3_remote.cpp` |
| Its checks on live servers | A table of words for the script player (`games/shooters_edge/labs/gen3_script_player.hpp`): what a player joins with, his keys, his state as text, which told lines count, his run ahead over the packs' maps. The lab is `interop_flags` and `play_on_server` (`gen3_interop.hpp`). Quake III Arena's is `games/q3/labs/q3_play_game.hpp` |
| Its material scripts' rules | A `bsp::MaterialRules` (which word a name finds, which words a definition holds) and its own `surfaceparm` numbers (`MaterialOptions::surface_words`), picked from its content row and the map's name by `content::material_rules_of_map(profile, map)` when the window reads a map, its own words, colour bits and compression handed in by its adapter's `material_options` (`games/shooters_edge/client/module/game_adapter.hpp`); the reader itself is `kits/bsp`'s |

**One file instantiates each template.** A part over a game's types keeps its definitions in an
`_impl.hpp`. Only the game's one file includes it, followed by explicit instantiations at global
scope (`template bool ge::gen3::read_server_message<Q3Records>(...);`). Everyone else includes
the declaring header. The game keeps its old names as aliases (`using Q3ServerStream =
ge::gen3::ServerStream<Q3Records>`), so its callers do not change. Quake III Arena's instantiating
files are the pattern: `games/q3/net/q3_server_message.cpp`, `q3_space.cpp`, `q3_brush_collide.cpp`,
`games/q3/net/q3_net_server.cpp`, `q3_serve.cpp` (a class template: `template struct ge::gen3::Serve<...>;`), `q3_net_client.cpp`, `q3_tv.cpp` and `games/q3/client/q3_demo_dm68.cpp`.
A game whose releases differ on the wire (Return to Castle Wolfenstein's single player and
multiplayer) keeps one set of records and one `Records` template over the release
(`RtcwRecords<RtcwRelease::kSingle>`, `games/rtcw/server/rtcw_server_message.hpp`), each release
instantiated in the same one file. For the served match the
instantiation stands at the END of the file, after the calls' definitions, and the rules are free
functions over the game's own state, each call one line onto them; test it with a pipe transport at
loopback, since a single player server answers only this machine. Its tables are proved on the original's own recordings: every
message read is written again byte for byte (`rewrite_server_message`). The original records only
with `g_synchronousClients 1`; hold the messages that read with `news.unchanged_sends == 0`, and only
the bits our writer wrote (`w.bit`), since the last byte's unused bits are junk. Recordings stay out
of the tree.
A forward declaration of an aliased name (`struct Q3ServerStream;`) breaks: declare the kit
template and the records struct, then the alias. A function that a seam points at by address
from another file stays a plain function in the instantiating file and forwards to the template.

**What stays the game's** (M114 § Game): its numbers and records' meaning (`defs/`), the player
move and view, weapons and items, the player figure (the next game's figures are skeletal), the
rules, the runner and a hosted rules module's mirror, its own bots' brain, serving the match and
prediction, its client, HUD and menus, its labs. A part reads nothing of a game before it moves:
the game's numbers, records or tables are handed in, never included. A GPL-3.0 game on this kit
(M77) links it, and a session that read the game's v3 source never writes to the kit (the kit is
GPL-2.0-or-later; `port-game` § 2).

## When the next game needs more of a format

A game on the kit whose files are a later version of a format (its maps, its bot maps, its
recordings) gets the difference in the kit, said in the format's own terms, never in the game's:

- **By the file's version** when the file says it: the version 47 map reads as the 46 family,
  the version 8 bot map switches its record size, its area bits (`aas_marks(version)`), its run
  rule (steepness, rounding up) and its goal run by `Aas::version`. Nothing asks which game.
- **By what the game hands in** when the file does not: a game's wire limits (`Records::kLimits`),
  its table of common change vectors (`ChangeVectors`), its field tables. A missing piece is a
  default that keeps the earlier games' bits (`limits_of` falls back to the kit's own limits).
- **The earlier games' digests do not move.** A version switch keeps the old arithmetic on the old
  version (a version 5 run still drops its fraction); a test that pinned the new version as
  unknown is changed in the same PR and says so.
- **Proved on the real files**: the `gen3-formats` lab reads a game's packs (`--content=<dir or
  pk3>`) and checks every map, bot map and route cache against each other and against the kit's
  own routes; its fixture run keeps a digest. A kit test builds toy records (`WideToy` in
  `tests/gen3_demo_file_test.cpp`), never the game's.
- **The kit is GPL-2.0-or-later**, so a game of a higher tier gets its formats through the clean
  room: a session that never read the game's source asks a reader (`clean-room` skill), measures
  the game's data itself, and keeps the crossing in `docs/clean-room/<topic>/`.

## Moving a part in

1. Check the part's includes: nothing under `games/` (`tools/check-plugins.mjs` refuses it).
2. `git mv` the files to `kits/gen3/<name>`, dropping the game's prefix from the file and its names
   (`q3_read_float` is `ge::gen3::read_float`), namespace `ge::gen3`, `ge:skill gen3 ...`.
3. Rename the uses across the tree with each call site's qualifier in mind: two parts may share a
   name in different namespaces (the wire's `q3_info_value` over an info text is not the info
   lists' over a block). Let the compiler find the unqualified ones.
4. A test of the part alone is `tests/gen3_<file>_test.cpp`; Quake III Arena's digests and tests
   must not move.
5. A part over the game's types becomes templates in an `_impl.hpp` (§ A game on the kit). The
   game file's helpers from an unnamed namespace go into a named detail namespace, and every call
   to one from a public template names it (`server_end_detail::send_snapshot`), constants too:
   argument-dependent lookup never searches it. Types nested in the old structs that callers name
   are hoisted to plain types with a `using` inside the template. Only the public templates need
   explicit instantiation. A `std::span(array)` deduces a fixed extent that `std::span<T>` will
   not take: name the type.
6. A helper the part calls from the game modules' shared folders (`games/shooters_edge/server/`)
   moves down first, to the lowest GPL kit every user already links (MD4 went to `kits/bsp`),
   with its own test and the kit's `PLUGINS` line updated. A forward declaration of a kit type
   inside another namespace declares nothing: open `namespace ge::gen3 { ... }` above it.
7. What differs between two games becomes data: a table, a record, a switch. Ask first which match a
   helper uses (first or last, case or not) and in what order a walk tests. A frame over raw words
   lets `to` be `from`. A test never asserts a width in bits: whole bytes are prefix codes.
8. A part no game of ours uses yet, built from the clean room's answers, gets a fixture lab whose
   table shows each step with its time (`gen3-script`), before the game moves onto it.
9. Rerun `cmake --preset debug` after adding kit files, and `node tools/similarity.mjs tree`
   after writing a kit test: a GPL test that checks the same cases as an MPL one fails CI's
   `gpl-tree`.
