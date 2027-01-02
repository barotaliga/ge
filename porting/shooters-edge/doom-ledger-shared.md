# Doom ledger: every hook and every shared feature

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is a game of its own on the same kit; the original's source is one program for both, so its items are here too.

This half: each hook of `docs/porting/hooks.md` and each shared feature of `docs/porting/features.md`, one row each, so that none is forgotten. The docs say how each is connected; the port is not done while one is missing here.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `doom` for `games/shooters_edge/games/doom/`, `doom2` for `games/shooters_edge/games/doom2/`, `module` for a row each of the two games' modules fills in for itself); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 242 (59 at rank 1, 114 at rank 2, 69 at rank 3).

## Hook: The game's data: `Profile` (steps 1, 2 and 10)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.profile.id | `id`, `what`, `base_dir`, `multiplayer_dir`, `full_game`, `start_map` | Which game it is, its folders, the file only the full game has | module | M61f | missing | rank 1 |
| hook.profile.pack_stem | `pack_stem`, `pack_ext`, `zip_ext`, `more_stems`, `loose_files`, `packs`, `releases` | Its packs by name and by SHA-256, its mission packs | module | M61f | missing | rank 1 |
| hook.profile.maps | `maps`, `sounds`, `models`, `sprites`, `pictures`, `more_pictures`, `wad` | Each kind of file: folder and extension. A folder added to `more_pictures` raises `more_pictures_version`, so caches draw it | module | M61f | missing | rank 1 |
| hook.profile.words | `words` | What a texture's name says it is made of (steps, hits, marks) | module | M61f | missing | rank 1 |
| hook.profile.palette | `palette`, `colormap`, `fullbright_first` | A palette game's colours | module | M61f | missing | rank 1 |
| hook.profile.pack_things | `pack_things` | Its own weapons and items go past the first games', so what of ours stands for a mission pack's things (`cr_items se`) is read with no pack played | module | M61f | missing | rank 1 |
| hook.profile.light_step | `light_step`, `light_brightest`, `face_alpha`, `tga_from_bottom` | How its software picture lights, blends and reads | module | M61f | missing | rank 1 |
| hook.profile.gl_gamma | `gl_gamma`, `gl_light_gain`, `gl_light_cap`, `gl_intensity`, `gl_warp_grid`, `gl_warp_centre`, `gl_warp_reach`, `gl_stretch` | How its 3D-card picture differs (`vid_ref gl`) | module | M61f | missing | rank 1 |

## Hook: The game's facts: `GameProfile` (steps 2, 7, 9, 11 and 14)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.gameprofile.id | `id`, `multiplayer_programs`, `single_player_programs`, `module_rules`, `rules_campaign`, `arena_rules`, `fallback_map`, `episode_maps` | What runs its matches and its campaign | module | M61f | missing | rank 1 |
| hook.gameprofile.demo_extensions | `demo_extensions`, `demo_folder`, `attract` | Its recordings' names, and those played behind its menu | module | M61f | missing | rank 1 |
| hook.gameprofile.tables | `tables`, `arsenal`, `words`, `weapon_groups`, `rulesets`, `place_range` | Its items, weapons, printed words, weapon keys, rulesets | module | M61f | missing | rank 1 |
| hook.gameprofile.held_weapons | `held_weapons`, `pack_held_weapons`, `player_model` | Its first-person weapons and its players' figure | module | M61f | missing | rank 1 |
| hook.gameprofile.palette_look | `palette_look`, `skin_fullbrights`, `map_flares`, `water_lit`, `mist_as_shown`, `sky_as_shown` | Its picture's own ways | module | M61f | missing | rank 1 |
| hook.gameprofile.menu_stays | `menu_stays`, `board_frag_boxes`, `default_sound`, `conspeed`, `conspeed_screen` | Menu, console and board manners | module | M61f | missing | rank 1 |

## Hook: Its files opened: `GameAdapter` (step 4, and 9 for the pictures)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.gameadapter.game | `game`, `modes`, `list_mods`, `find_program`, `find_config`, `menu` | The profile row, the modes, mod folders, programs, configs, its main menu | module | M61i | missing | rank 1 |
| hook.gameadapter.list_maps | `list_maps`, `map_info`, `map_textures`, `material_options`, `open_locations` | Maps, their pictures and materials, place names | module | M61i | missing | rank 1 |
| hook.gameadapter.open_model | `open_model`, `pitch_down`, `held_weapons`, `glass_guns` | Models, and the guns in the player's hands | module | M61i | missing | rank 1 |
| hook.gameadapter.pictures | `pictures`, `crosshairs` | The HUD's and the menus' pictures; crosshairs lent to other games (`cr_crosshair`) | module | M61i | missing | rank 1 |
| hook.gameadapter.open_sound | `open_sound`, `sound_file`, `doppler`, `sound_speed`, `drawn`, `loops`, `once` | Sounds, and how far each is heard | module | M61i | missing | rank 1 |
| hook.gameadapter.list_demos | `list_demos`, `find_demo`, `demo_tries`, `open_demo` | Recordings found and opened | module | M61i | missing | rank 1 |
| hook.gameadapter.page_files | `page_files` | What its picture is read from on a hub's page, which fetches only a match's files (`PageFiles`, `client/hud/page_files.hpp`): the files and folders any picture needs, what else its recordings' lists name (figures, icons), and the folders of the sounds a live match may start (`heard`); a sound the client starts by itself is on no server's list, so it goes with the basics; null: the models and sounds a recording names, and the map. Hold it to the game: every file `strace` sees a filmed demo open is in the pack | module | M61i | missing | rank 1 |
| hook.gameadapter.hub_board | `hub_board` | Its scoreboard on the hub's match cards (`HubBoard`, below); null leaves the hub's plain rows | module | M61i | missing | rank 1 |

## Hook: Its rules: `GameModule` (steps 11, 12 and 15)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.gamemodule.id | `id`, `name`, `own_map`, `takes_map`, `make_rules`, `runs` | Which maps are its own, which it can run, its rules | module | M61m | missing | rank 1 |
| hook.gamemodule.find_library | `find_library`, `library_rules`, `mod_rules` | Community programs hosted | module | M61m | missing | rank 1 |
| hook.gamemodule.save_map | `save_map`, `ask_load`, `keeps_campaign`, `pack_start_map` | Saves, the campaign from level to level, mission packs | module | M61m | missing | rank 1 |
| hook.gamemodule.match_phase | `match_phase`, `lobby_team`, `manual` | Its match's phase (recordings and server status read it), teams, its settings in the manual | module | M61m | missing | rank 1 |
| hook.gamemodule.place_player | `place_player` | Its player stood where a recording of his controls began (`client/window/main_controls.cpp`). Null: a play-back starts where the map puts him | module | M61m | missing | rank 1 |
| hook.gamemodule.lends_things | `lends_things`, `lends_monsters` | What it lends the other games' rules. Null: only what the shared remix tables hold of it | module | M61m | missing | rank 1 |

## Hook: Its network: `NetModule` (step 14)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.netmodule.id | `id`, `name`, `served_id`, `served_name`, `server_game`, `scale` (its row for `sesv --scale`), `server_manual`, `release_defaults`, `rulesets`, `ladder`, `base_folder` | Its dedicated server and what it reports | module | M61u | missing | rank 2 |
| hook.netmodule.port | `port`, `rcon_unjoined`, `connect_second`, `login_by_message`, `stuffed_local`, `proxy_chain` | Joining: the port and the words | module | M61u | missing | rank 2 |
| hook.netmodule.remote_new | `remote_new`, `remote_free`, `remote_start`, `remote_step`, `remote_stop`, `remote_end`, `remote_frame`, `remote_multiplayer`, `remote_fetching` | The client on a server, from the join to the goodbye | module | M61u | missing | rank 2 |
| hook.netmodule.remote_command | `remote_command`, `remote_commands`, `remote_settings`, `remote_bindings`, `remote_user_info`, `weapon_command`, `remote_status`, `remote_foot`, `remote_spectator`, `remote_live_mic` | What the player types, sets and reads while joined | module | M61u | missing | rank 2 |
| hook.netmodule.remote_teleporters | `remote_teleporters`, `remote_world` | The level for its prediction | module | M61u | missing | rank 2 |
| hook.netmodule.pitch_limit | `pitch_limit` | How far up or down its move lets a view look, when less than the window's own limit | module | M61u | missing | rank 2 |
| hook.netmodule.record_ext | `record_ext`, `record_tail`, `record_stopped`, `record_warning`, `demo_convert`, `demo_export` | Its recordings written and converted | module | M61u | missing | rank 2 |
| hook.netmodule.tv_port | `tv_port`, `tv_open`, `tv_watch_web`, `tv_own_masters` | Its matches on TV; whether the hub may watch any of its servers for a page; whether a TV node of it reports to masters of its own kind | module | M61u | missing | rank 2 |
| hook.netmodule.served_player | `served_player`, `serve_player_at` | The window's own player on its own server, read and stood somewhere for recorded controls. Null: the window's rules hold him (`GameModule::place_player`) | module | M61u | missing | rank 2 |
| hook.netmodule.serve_past_opening | `serve_past_opening` | A level's briefing left and its opening scene skipped before a recording is played on it. Null: its levels begin at once | module | M61u | missing | rank 2 |
| hook.netmodule.asks | `asks`, `listen`, `forward`, `quirks` | The structs below | module | M61u | missing | rank 2 |

## Hook: Its window: `ClientModule` (steps 6 to 9 and 13 to 17)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.clientmodule.id | `id`, `adapter`, `add_cvars`, `preset`, `rules_words`, `campaign` | The adapter, its settings, its settings pack, its console words, its campaigns | module | M61r | missing | rank 2 |
| hook.clientmodule.demo_begin | `demo_begin`, `demo_next`, `demo_begin_last`, `demo_next_last`, `demo_unwrap`, `demo_words`, `demo_follow`, `demo_record`, `archive`, `map_version`, `replay` | Its recordings read and played | module | M61v | missing | rank 2 |
| hook.clientmodule.packings | `packings` | The packings its recordings come in that hold one alone ([demos.md](../../docs/porting/demos.md) § A game's own packing) | module | M61v | missing | rank 2 |
| hook.clientmodule.demo_board | `demo_board` | What its recording says of scores, teams and mode, for the list on DEMOS | module | M61v | missing | rank 2 |
| hook.clientmodule.metadata_readers | `metadata_readers` | Its recordings read into the demo metadata standard (`client/demos/demo_metadata.hpp`), for `replay metadata`, `replay index` and the hub | module | M61v | missing | rank 2 |
| hook.clientmodule.metadata_games | `metadata_games` | The games its recordings are of, by the standard's names | module | M61v | missing | rank 2 |
| hook.clientmodule.metadata_words | `metadata_words` | What its recordings say in its own words (when a match begins and ends, the day, the figures its servers print), told to the shared walk of a recording (`DemoWords`, `client/demos/demo_metadata.hpp`) | module | M61v | missing | rank 2 |
| hook.clientmodule.demo_trim | `demo_trim` | One player's recording cut to a stretch of its time (`client/demos/demo_trim.hpp`), for `replay merge --trim` | module | M61v | missing | rank 2 |
| hook.clientmodule.demo_power | `demo_power` | The power a player holds whose run is worth watching ("quad"), for a recording's moments | module | M61v | missing | rank 2 |
| hook.clientmodule.demo_sites | `demo_sites` | The places known to keep its recordings (`client/demos/demo_sites.hpp`), for DEMOS and `secli demos find --known` | module | M61v | missing | rank 2 |
| hook.clientmodule.sample_recording | `sample_recording` | A short match of its own in code, which the tests of every game play | module | M61v | missing | rank 2 |
| hook.clientmodule.broadcast_part | `broadcast_part`, `live_eye` | Its servers' recordings and live broadcasts | module | M61v | missing | rank 2 |
| hook.clientmodule.listen_recording | `listen_recording`, `recording_extension`, `joined_record`, `convert_stream`, `convert_words` | Its recordings written and converted | module | M61v | missing | rank 2 |
| hook.clientmodule.caption_glyphs | `caption_glyphs` | Its letters in a video's captions | module | M61v | missing | rank 2 |
| hook.clientmodule.modelless_is_hidden | `modelless_is_hidden`, `frame_things`, `view_between`, `view_late` | Who and what stands in a frame, and the picture between two | module | M61aa | missing | rank 3 |
| hook.clientmodule.effects_missile | `effects_missile`, `effects_frame`, `effects_mark`, `flash_ejection`, `shot_colour` | What an effect bit or a flash means | module | M61aa | missing | rank 3 |
| hook.clientmodule.missiles_at | `missiles_at` | Beside `effects_frame`: its shots put where a picture between two frames of a recording draws them | module | M61v | missing | rank 2 |
| hook.clientmodule.listen_named | `listen_named`, `listen_blast`, `listen_puff`, `listen_point`, `listen_frame_fx`, `listen_team` | Its rules' events in a match of ours | module | M61aa | missing | rank 3 |
| hook.clientmodule.told_own | `told_own`, `told_round` | Another game's shot drawn as its own, and its own shots' rounds | module | M61aa | missing | rank 3 |
| hook.clientmodule.team_mates | `team_mates` | Whether two players are on one team, for whose voice is heard (M192) | module | M61aa | missing | rank 3 |
| hook.clientmodule.held | `held`, `status`, `sent_fov`, `joined_status`, `held_view_models` | The weapon in hand and the HUD's numbers under its rules | module | M61m | missing | rank 1 |
| hook.clientmodule.still_player | `still_player` | A player stood on a map for a hub's Settings page: its preview and its pictures (`client/tv/still_scene.hpp`, which also names the map) | module | M61v | missing | rank 2 |
| hook.clientmodule.demo_weapon | `demo_weapon`, `demo_lit`, `demo_frame`, `demo_fires`, `demo_reload` | The weapon in hand in a recording or on a server | module | M61v | missing | rank 2 |
| hook.clientmodule.make_screen | `make_screen` | Its own 2D (`GameScreen`, below) | module | M61aa | missing | rank 3 |
| hook.clientmodule.obituaries | `obituaries` | Its death lines for the frag feed | module | M61aa | missing | rank 3 |
| hook.clientmodule.voice_standing | `voice_standing` | Where its match stands, for the announcer, the awards and the hit beep | module | M61aa | missing | rank 3 |
| hook.clientmodule.beeps_on_hit | `beeps_on_hit` | Whether it sounds every hit its server tells of itself, so the shared hit tick (`client/hud/hit_mark.hpp`) stays away | module | M61p | missing | rank 1 |
| hook.clientmodule.map_sky | `map_sky`, `sky_rows`, `window_rows` | Its skies; its better skies and real glass above quality 0 | module | M61aa | missing | rank 3 |
| hook.clientmodule.watched | `watched` | What the player being watched does, for `controls_record` (`client/module/watched_row.hpp`): where he is, his commands as keys, the move over the map, the rules | module | M61v | missing | rank 2 |
| hook.clientmodule.film_cast | `film_cast` | Who and what a film made in it can show (`client/movie/film_cast.hpp`): figures, shots, effects | module | M61v | missing | rank 2 |
| hook.clientmodule.open_guest | `open_guest` | One of its figures dressed for another game's window, as one model with its own pictures (`client/figures/guest_model.hpp`) | module | M61aa | missing | rank 3 |
| hook.clientmodule.face_marks | `face_marks` | Where a figure's painted mouth, jaw and neck are, in one frame of its model (`client/figures/talking_face.hpp`): it then speaks and turns its head in a film | module | M61v | missing | rank 2 |
| hook.clientmodule.front_face | `front_face` | Where a figure's painted eyes, brows and mouth are, in one frame of its model (`client/figures/front_face.hpp`): it then smiles, frowns, winks and glances in a film | module | M61v | missing | rank 2 |
| hook.clientmodule.own_body | `own_body` | Where its figure has its eyes, neck and skull, so your own body stands under your view (`v_body`) | module | M61aa | missing | rank 3 |
| hook.clientmodule.lent_arms | `lent_arms`, `heard_as`, `fires_q2_arms` | Its things worn, and its sounds heard, under another game's rules | module | M61p | missing | rank 1 |
| hook.clientmodule.q2_look_bits | `q2_look_bits`, `item_turns`, `item_glows` | How its items lie, turn and glow, at home and lent | module | M61aa | missing | rank 3 |
| hook.clientmodule.bleeding_piece | `bleeding_piece`, `corpse_marks`, `dying_acts` | Torn bodies (`r_blood_gibs`) and limp ones (`v_ragdoll`); a death that still acts stays animated until it is over | module | M61aa | missing | rank 3 |
| hook.clientmodule.carriers | `carriers` | The mark over a carrier's head | module | M61aa | missing | rank 3 |

## Hook: Its effects: `FxModule` (steps 7 and 10)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.fxmodule.id | `id`, `effect`, `flight`, `named_fx`, `named_trail`, `pack_hit`, `named_pack_hit`, `pack_point`, `classic_blast` | Its hits, trails and blasts | module | M61m | missing | rank 1 |
| hook.fxmodule.beam | `beam`, `named_beam`, `cable`, `held_line`, `world_lasers` | Beams, cables, lasers | module | M61m | missing | rank 1 |
| hook.fxmodule.model_fx | `model_fx`, `draw_model_fx`, `mark_fx`, `scene_fx`, `sustains`, `place_bubbles` | Effects drawn as models, and those that go on | module | M61m | missing | rank 1 |
| hook.fxmodule.blast_says | `blast_says`, `lights_say`, `blast_age`, `muzzle_age` | How its blasts and flashes light the room | module | M61m | missing | rank 1 |
| hook.fxmodule.flash_case | `flash_case`, `own_cases`, `own_hand_fires` | Spent cases, and the fire at a gun it draws itself | module | M61m | missing | rank 1 |
| hook.fxmodule.piece_trail | `piece_trail`, `gibs_its_dead`, `body_sounds` | Bodies | module | M61m | missing | rank 1 |
| hook.fxmodule.own_arrivals | `own_arrivals`, `rules_tint`, `shots_enhanced_only`, `of_programs` | What the game does itself, so the loop does not do it twice | module | M61m | missing | rank 1 |
| hook.fxmodule.make_things | `make_things` | Its things drawn by its own materials | module | M61m | missing | rank 1 |
| hook.fxmodule.lends | `lends`, `lend_things`, `lent_fire` | The same things under another game's rules (`cr_items`) | module | M61m | missing | rank 1 |

## Hook: Its 2D: `GameScreen` (step 9)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.gamescreen.draw_recorded | `draw_recorded`, `draw_listen`, `view_size`, `chat_font`, `chat_scale` | Its HUD in a recording or on a server, and in a match hosted here | module | M61j | missing | rank 1 |
| hook.gamescreen.says_watched | `says_watched` | True when the HUD just drawn tells whose eyes these are itself: the shared "watching anna, 3 frags" and team score lines stay empty | module | M61j | missing | rank 1 |
| hook.gamescreen.aim_at | `aim_at` | Set by the window: where on its screen the picture's middle lies, in pixels, for a HUD that draws its own crosshair (an upright video's small screen); unset: the middle | module | M61j | missing | rank 1 |
| hook.gamescreen.worn_over | `worn_over`, `draw_over`, `worn_art` | Its bar on another game's player, and another's on its own (`cr_items`) | module | M61j | missing | rank 1 |
| hook.gamescreen.draw_loading | `draw_loading`, `draw_joining` | Its loading and connecting screens | module | M61j | missing | rank 1 |
| hook.gamescreen.layout_up | `layout_up`, `page`, `page_input`, `draw_page`, `view_box`, `help_key`, `scores_key` | Its pages over the game, its scoreboard | module | M61j | missing | rank 1 |
| hook.gamescreen.direct_music | `direct_music`, `demo_fov_y` | Its music's director, its field of view | module | M61j | missing | rank 1 |
| hook.gamescreen.pictures | `pictures`, `remix_reset`, `set_aside` | Told when pictures, the remix or the game loaded change | module | M61j | missing | rank 1 |
| hook.gamescreen.module | `module` | Whose screen it is | module | M61j | missing | rank 1 |
| hook.gamescreen.muted | `muted` | Told who the player muted in the match played here: its scoreboard puts the sign on their rows (`hud/mute_sign.hpp`) | module | M61j | missing | rank 1 |
| hook.gamescreen.pointer_worn | `pointer_worn` | Told while the system's pointer wears a picked picture: a page then draws no pointer of its own | module | M61j | missing | rank 1 |

## Hook: The shared tables that gain a row

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hook.the_shared_tables_that_gain_a_row.0_the_build | 0. The build | `CMakeLists.txt`, `Makefile` (`ONE_GAMES`, `ONE_GAME_ID_<name>`, `SE_ALONE_<id>`, the install's folder), `.github/workflows/ci.yml` and `cache.yml` (the games built alone), `games/shooters_edge/CMakeLists.txt` (the module ids, `se_netclient_<id>`), `games/shooters_edge/classic/CMakeLists.txt` (`se_defs_ids`), `bot/CMakeLists.txt`, `tools/check-plugins.mjs`, `tools/lift.mjs` | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.2_load_order_and_materials | 2. Load order and materials | `games/shooters_edge/classic/content/load_order.cpp`, `classic/content/materials.cpp`, `client/content/install_search.hpp` | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.5_the_body | 5. The body | `genres/shooter/body_boxes.hpp` | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.6_the_picture | 6. The picture | `classic/map_look.cpp` (`kMapLooks`: how its rooms are lit above quality 0, the lamps hung in its maps in its own style, its sky, air and models' light), `kits/bsp/material.hpp` (a new dialect of material script), `kits/bsp/light_sources.hpp` (what in its maps shines) | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.7_the_hand | 7. The hand | `classic/own_arsenal.hpp` (`kOwnHeld`: which weapon of ours is held in each of its weapons' places) | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.10_classic_enhance | 10. Classic enhance | `games/shooters_edge/classic/enhance_games.hpp` and `enhance_games.cpp` (`kReachGames`: each switch, whether it reaches this game, and why not) | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.15_remix | 15. Remix | `profiles/remix.hpp`, `own_remix.hpp`, `lent_remix.hpp`, `remix_arsenal.hpp`, `remix_monsters.hpp`, `remix_sounds.hpp`; `client/remix/remix.cpp`, `client/remix/remix_entities.cpp`, `client/held/own_held.cpp`; `classic/own_icons.cpp`, `classic/told_shot.hpp`, `classic/held_parts.cpp`, `classic/lay_items.hpp`; the `cr_` rows of `menu/main_menu_table.cpp` and of every game's own remix page | module | M61f | missing | rank 1 |
| hook.the_shared_tables_that_gain_a_row.15_each_older_game | 15. Each older game | Its side of the pairing: the slots, ammunition and words the new game's things take under its rules (`games/q2/server/q2_lent_arms.cpp`, `games/q3/server/q3_lent_wear.cpp`, `games/q1/server/q1_programs.cpp`), and its reading of the new game's maps (`games/q3/server/q3_foreign_map.cpp`) | module | M61f | missing | rank 1 |

## Feature: Play

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.play.cl_speedjump | The easy jump (`cl_speedjump`) | its move's air law; the share by `speedjump-share` | classic | M61aa | missing | rank 3 |
| feature.play.sv_rjump | The blast-jump helper (`sv_rjump`) | its rocket's numbers | classic | M61u | missing | rank 2 |
| feature.play.sv_aimhelp | Aim help (`sv_aimhelp`) | its hitscan weapons; `aim-bend` | classic | M61u | missing | rank 2 |
| feature.play.player_aids_granted_by_vote | Player aids granted by vote or admin | which aids it has | classic | M61u | missing | rank 2 |
| feature.play.cl_quickweapon | The quick weapon (`cl_quickweapon`) | its weapon keys (`hud::KeyedWeapons`) | classic | M61aa | missing | rank 3 |
| feature.play.cl_weapongroups | Weapon groups (`cl_weapongroups`) | `GameProfile::weapon_groups` | classic | M61aa | missing | rank 3 |
| feature.play.weapon_preselection | Weapon preselection | its weapon commands (`NetModule::weapon_command`) | classic | M61aa | missing | rank 3 |
| feature.play.midair_scoring | Midair scoring | its blast weapons | classic | M61aa | missing | rank 3 |
| feature.play.sv_antilag | Lag compensation (`sv_antilag` 1 or 2, `sv_antilag_projectiles`, `sv_antilag_max`, `sv_antilag_cover`, `cl_antilag`) | its bodies by slot, the moment a shot names, its trace; its hitscan and, with 2 and projectiles, its missiles (`lag_place`, the rewound box; Quake III Arena: hitscan, `games/q3/server/q3_antilag.hpp`); its server's frame times, `sv_antilag_interp` | classic | M61u | missing | rank 2 |
| feature.play.cl_predict_players | Other players run forward (`cl_predict_players`) | its move | classic | M61u | missing | rank 2 |
| feature.play.co_op_companions | Co-op companions | its rules' buttons and exits | classic | M61w | missing | rank 3 |
| feature.play.a_view_that_turns_freely_aft | A view that turns freely after a teleporter (M157) | `NetModule::pitch_limit`, when its move lets a view look less far than the window does; `NetModule::remote_teleporters` | classic | M61aa | missing | rank 3 |
| feature.play.cr_monsters_match | Remixed monsters as hard as those they replace (`cr_monsters_match`, M159) | its monsters' health and attack tables; the sum is counted off them, never written by hand | classic | M61aa | missing | rank 3 |
| feature.play.controls_record | Controls recorded, played back and written as scripts (`controls_record`, `controls_play`, M186) | `GameModule::place_player`; on its own server `NetModule::served_player`, `NetModule::serve_player_at`; levels that open with a briefing or a scene, `NetModule::serve_past_opening` | classic | M61aa | missing | rank 3 |
| feature.play.cl_crouch_toggle | Crouch, walk and zoom held or toggled (`cl_crouch_toggle`, `cl_walk_toggle`, `cl_zoom_toggle`, M189) | nothing where its crouch, walk and zoom are `+movedown`, `+speed` and `+zoom` and its body is in `shooter/body_boxes.hpp`; a zoom of its own (Wolfenstein's binoculars) reads `KeyToggles::zoom`; a game where nobody crouches leaves the crouch row out (`ModernParts::without`, `mouse/cl_crouch_toggle`) | classic | M61aa | missing | rank 3 |
| feature.play.cl_hit_markers | Hit markers: a mark, and a tick if wanted, when your shot lands (`cl_hit_markers`, `scr_hit_marker_time`, M195) | `DemoState::hits` going up when its server SAYS a shot of his landed, never a guess from blood or sounds (a server that says nothing shows none); `ClientModule::beeps_on_hit` where the game sounds a hit itself; its rulesets checked (`classic/rulesets.cpp`) | classic | M61aa | missing | rank 3 |
| feature.play.controls_record.2 | The player you watch recorded, off a demo, a server or a TV stream (`controls_record`, `+controls_record`, M204) | `ClientModule::watched`: where he is, his commands as keys, the move over the map, the match's rules as console lines; its server's answer to a spectator (`kGeWatchedCommands`; on `kits/gen3`, `rules_watches`) | classic | M61aa | missing | rank 3 |
| feature.play.a_way_cut_out_of_a_demo_and | A way cut out of a demo and found in one by the map's items (`controls find`, `controls cut`, M209) | the row above, and its `item`: an item's class and flags to the name its players use ("Megahealth"); a demo ending of its own, in `cli/controls_ways.cpp` | classic | M61aa | missing | rank 3 |
| feature.play.movie_play | Films from recordings and staged scenes (`movie_play`, FILMS in the menu, M197) | `ClientModule::film_cast`: its figures with their paces and firing frames, what a player holds when the film does not say (`FilmFigure::holds`) and how he stands with nothing (`arms_hang` lets his arms down; `empty_stands` and `empty_runs` name clips that have them down already), its weapons' shots, its effects; figures of several models hand in `read` and `put`, a recorder's own view `outside`; where its players look is `player_look` (`client/demos/demo_players.hpp`), so a format that sends the body's lean or nothing of its recorder says so there, and figures of several models hand in `face`, which turns one. Who can die how: `Figure::deaths`, `limp` and `gibs`, and `ActorMoment::dead` drawn: a game whose figures are models hands in `FilmCast::pieces` (what it throws of one blown apart) and `FilmFigure::lo`, `hi`, `torn`, its bodies with marks fall limp and tear by themselves; one with a `put` of its own draws `FilmBody::death`, and what flies at `FilmShown::at` along `vel`. What one throws by hand is `FilmShot::thrown`. A figure whose face speaks: `ClientModule::face_marks` (the mouth's line, the jaw's hinge, the neck, in one frame of its model). What is shot: `Footage::flights` (each rocket's way in a recording), and its effects drawn along `Under::vel` and `what->flight`. What a player of the film walks over is taken: `FilmCast::taken`. Title pages, transitions, `movie_has`' lists and the map from above (`movie_map`; M198, M199, M206) need nothing more, nor does the wait of a still, a sheet and a saved film for files still being enhanced (`WindowFilms::unfinished`, `MovieReel::read_again`). | classic | M61v | missing | rank 2 |
| feature.play.every_game_s_people_monsters | Every game's people, monsters, weapons and effects in any game's film (`figure quake:player`, M234) | nothing where its figures are one model each; figures of several models hand in `FilmCast::lend`; its player figure comes before a roster figure of the same model. Gaps: the faces of a lent figure of several models (M230); the flame of Wolfenstein's flamethrower, and its people's fall as they die | classic | M61v | missing | rank 2 |
| feature.play.films_on_the_hub_s_page_m236 | Films on the hub's page (M236) | nothing past the row above, its `GameAdapter::page_files` and the cast it lends (`film_guests.hpp`): the hub reads the film, lists what its scenes, figures, words and recordings draw from, and records the level of its own scenes (`record_set`) for a page that has no server | classic | M61v | missing | rank 2 |
| feature.play.people_and_monsters_whose_fa | People and monsters whose faces act in films, and whose limbs bend or grow (M230) | `ClientModule::front_face`: each figure's marks as a line of text (`engine/face/marks.hpp`) for its model file, read off a picture of the head from in front; its limbs bend as soon as it has bones for its falls (`corpse_marks`). A game whose figures go through the vertex models' pass needs nothing more; one with a `put` or meshes of its own sets `FilmFigure::face`, draws `FilmBody::moved` and takes a recording's players by `FilmCast::moved` (Quake III Arena's `q3_moved.hpp`). Return to Castle Wolfenstein's heads are models of their own on a skeleton, so it wears them itself (`gpu_rtcw_moved`) | classic | M61v | missing | rank 2 |

## Feature: Seeing

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.seeing.r_drawvweps | Weapons in other players' hands (`r_drawvweps`, `cl_novweps`) | its model list and weapon index; stand-ins from its pack | classic | M61aa | missing | rank 3 |
| feature.seeing.arrivals_spawn_respawn_telep | Arrivals: spawn, respawn, teleport effects | its own arrival effect (Quake II's lattice of specks, never another game's fog; `FxModule::own_arrivals`); `r_warps` adds dust, and builds up whoever comes out on a dry pad once `teleport_exits` (`classic/teleporters.hpp`) tells the exits (M142) | classic | M61aa | missing | rank 3 |
| feature.seeing.an_item_s_return | An item's return | its item-return event. Now: Quake II (a burst of greens) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_powershells | A power's shell, an item's pulse (`r_powershells`, `r_itempulse`) | its powers' bits | classic | M61aa | missing | rank 3 |
| feature.seeing.r_powerups | Powers that change their item and their carrier (`r_powerups`, M156) | a row a power in `classic/power_looks.cpp` (its model's file, the kind of power, two linear colours) and its carriers' bits as `WornPower` (`games/q3/defs/q3_worn_powers.hpp`); a game that draws its own things names them on its casters (`ThingsCaster::powers`, `power`). Its own shells, pulses and power lights stand down while it is drawn. Now: every game but Wolfenstein, whose players hide | classic | M61aa | missing | rank 3 |
| feature.seeing.r_player_signs | Signs over players' heads (`r_player_signs`) | what its protocol tells of a player: who calls out, types, went quiet, cannot be hurt, waits for help (`demo_signs`, `listen_signs`). Now: every game (Quake II: calls only) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_carrier_mark | A mark over a flag's carrier (`r_carrier_mark`) | `ClientModule::carriers`: the effect bit, the picture, its size and height. Now: every game with a flag | classic | M61aa | missing | rank 3 |
| feature.seeing.v_jolt | Blasts, blows and hard landings move the view (`v_jolt`) | its rules' blows and landings told (`knock_blow`, `knock_landing`), its blasts by kind; its own kick and dip left out while `view_jolt_strength()` is above 0 | classic | M61aa | missing | rank 3 |
| feature.seeing.v_body | Your own body in your eyes (`v_body`) | its figure's build: eyes, neck, chin (`ClientModule::own_body`) | classic | M61aa | missing | rank 3 |
| feature.seeing.v_ragdoll | Bodies that fall limp (`v_ragdoll`) | `ClientModule::corpse_marks`, `ClientModule::dying_acts`, `FxModule::body_sounds` ([models](../../docs/porting/models.md)) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_living | Rooms lit by their lamps, lamps hung (`r_living`, `r_lamps`) | [picture](../../docs/porting/picture.md) § The rooms' light and their lamps | classic | M61aa | missing | rank 3 |
| feature.seeing.v_landdip | The landing dip (`v_landdip`) | its fall kick | classic | M61aa | missing | rank 3 |
| feature.seeing.cl_gibfilter | Gib, body and flame filters (`cl_gibfilter`, `cl_deadbodyfilter`) | its gib bit and death frames | classic | M61aa | missing | rank 3 |
| feature.seeing.r_burning | Bodies burning in lava and slime (`r_burning`) | its contents codes through `bsp::cell_at` | classic | M61aa | missing | rank 3 |
| feature.seeing.r_hits | A round's hit and its hole, a blast's crater (`r_hits`, `r_decals`) | its shots' events, the round each stands for (`Effect::round`) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_trails | Trails, energy balls, a barrel's smoke (`r_trails`) | its missiles by kind (`Missile`) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_shells | Spent cases (`r_shells`) | which gun throws which, and when (`Ejection`) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_blood | Blood on walls and floors (`r_blood`) | its shots' events | classic | M61aa | missing | rank 3 |
| feature.seeing.r_blood_gibs | A burst body's blood (`r_blood_gibs` under `r_blood`) | its pieces bleeding (a model's trail flag or its gib bit), or its own burst event and marks (Quake III Arena's `games/q3/client/q3_effect_meshes_kept.cpp`) | classic | M61aa | missing | rank 3 |
| feature.seeing.r_crosshair | Crosshair, its colour, size, ten shared styles (`r_crosshair`) | its own crosshair meaning (`own` in its cvars) and, for the other games, `GameAdapter::crosshairs` | classic | M61aa | missing | rank 3 |
| feature.seeing.crosshair_gap_thickness_outl | Crosshair gap, thickness, outline, and a code to share it (M190) | nothing for the shape; for the code `add_crosshair_code_command` with its palette, and `plain_colour` when it colours the crosshair itself; the rows and the preview come with the modern menu (`menu/crosshair_page.hpp`) | classic | M61aa | missing | rank 3 |
| feature.seeing.scr_showspeed | Speed, clock, frame rate, net graph (`scr_showspeed`, `scr_clock`, `scr_showfps`, `scr_netgraph`) | nothing | classic | M61aa | missing | rank 3 |
| feature.seeing.the_connection_s_sign_only_w | The connection's sign, only when it is poor (`scr_netgraph 2`, M194) | a `NetWatch` beside its packets' record, `watch_net` a frame while it plays on a server, `draw_net_sign` beside the net graph; `net_choked` with the packets its server says it held back. Now: Quake, QuakeWorld, Quake II and Quake III (the window does it for every game joined, `client/hud/corners.hpp`); Quake's own protocol says nothing of delay or of packets held back, so there it names loss and silence; Wolfenstein's Always is its own graph (`cg_lagometer 1`) | classic | M61aa | missing | rank 3 |
| feature.seeing.hud_style | The HUD's layout and looks (`hud_style`, `hud_` cvars) | its status snapshot | classic | M61aa | missing | rank 3 |
| feature.seeing.screenshots_and_the_gallery | Screenshots and the gallery | a key and a folder | classic | M61aa | missing | rank 3 |

## Feature: The picture above quality 0

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.the_picture_above_quality_0.r_quality | The quality ladder, the renderer switch, classic mode (`r_quality`, `vid_ref`, `vid_classic`) | 0 pixel-matched first ([picture](../../docs/porting/picture.md) § The quality setting); its letter for every switch in `classic/enhance_games.cpp` | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.how_its_rooms_sky_air_and_mo | How its rooms, sky, air and models are lit | a row | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.better_skies_and_real_glass | Better skies and real glass (M135, M140, M141) | `ClientModule::map_sky`, `ClientModule::sky_rows`, `ClientModule::window_rows` | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.lava_slime_and_fog_that_live | Lava, slime and fog that live (M130, M131, M137, M138) | its contents codes and texture names in the material words (`Profile::words`) | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.r_wade | Rings at every step of a wader, and a swimmer's wake (`r_wade`, M24m) | nothing for morph figures; a game that draws its own figures tells their feet on its casters, and every game its own footstep sounds | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.r_flashlight | The chest flashlight (`r_flashlight`, M154) | nothing in the shared drawing; a game that draws its own figures or meshes lets them take the moment's lights | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.r_teleports | Teleporters as standing water (`r_teleports`, M143) | its teleporters' surfaces and exits (`teleport_exits`) | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.r_explosions | No two explosions alike, each shaped by the room it goes off in (`r_explosions`, `r_explosions_bend`, M173) | every blast listed in `FxScene::explosions` at exactly the place the server sent (the seed is made of it), its code in `explosion_codes`, its kind by `FxModule::blast_says`; its players in `FxScene::bodies` (`game_bodies` where it draws its own figures), its monsters AND doors in `FxScene::models`, or its blasts do not feel them. A blast drawn by a list of its own goes through the same call | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.what_a_fire_burns_on_shades | What a fire burns on shades its own light: the stick, the bracket, the bowl (M196) | nothing for torches built into its maps, when its reader marks a painted flame as fire (the texture's `.fire`); a torch that is a model has a particle effect whose name starts with `fire`; hung lamps count by themselves | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.a_torch_s_flame_bends_in_the | A torch's flame bends in the wind of what goes by, and its shadow with it (M174) | nothing for figures, monsters and shots drawn as models; a game that draws its own figures and shots lists them as casters (`ThingsDrawn::casters`; what throws no shadow as `ThingsDrawn::touches`), and its blasts in `FxFrame::blows` or `ThingsDrawn::strikes` | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.every_moving_light_throws_th | Every moving light throws the level's shadows, and how far (M175) | a shot, blast or power of its own drawing is told as a `DynamicLight` with its own width (`wide_m`) | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.r_quality.2 | Rockets, blasts, shots, flashes and powers bright enough to throw long shadows of whom they pass, by `r_quality` (`r_fx_lights_bold`, M213) | the `group` of each light it tells (a rocket, a shot, a blast, a flash, a power): one with none is raised least; a light told off the wall's own (`of_wall`) needs nothing | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.the_player_s_own_textures_wi | The player's own textures, with bumps, shine and glow (M152) | its pictures opened through `classic/content/open.hpp`; a game that draws its own meshes says their light (`PlacedMesh::light`) | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.a_downloaded_pack_checked_pu | A downloaded pack checked, put in and taken out, and which file is drawn told (`secli files`, M228) | its table of the kinds of files it loads (`asset_kinds`), its letters' place (`letters_place`), the places a picture of the player's may lie (`places_of` in `cli/files.cpp`), and its pictures' names where they are not simply the files in its packs (`known_pictures`); its row in `cli/skills/files/files-names.md` | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.another_game_s_things_whole | Another game's things whole, at home and lent (M144, M145) | one function a part, played by the game itself: `ClientModule::item_turns`, `ClientModule::item_glows`, `ClientModule::q2_look_bits`, `ClientModule::told_own`, `ClientModule::told_round`, `FxModule::lends`, `FxModule::lend_things` | classic | M61y | missing | rank 3 |
| feature.the_picture_above_quality_0.its_weapon_follows_the_lens | Its weapon follows the lens and the sway (M48d) | nothing for the shared hand; a weapon it draws itself takes the same lens and sway | classic | M61y | missing | rank 3 |

## Feature: Menus, settings and pointers

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.menus_settings_and_pointers.lines_for_one_game_in_any_co | Lines for one game in any config (`scope qw { ... }`, M231) | its content row's id and folders, which `know_scopes` tells the console (every game, M231b); `ServerGame::scope_names` for its server | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.menu_modern | One modern menu (`menu_modern`; `menu_scale`, `menu_fill`, `menu_padding`, `menu_align`, M169) | `games/<id>/menu/<id>_modern.cpp`, handed in as `MenuTable::modern` (`menu/modern/modern_parts.hpp`): its own rows and keys, the shared rows it does without, its own pages kept. Its look draws it (`docs/menu-modern.md` § Where it lives) | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.aspect_ratio_resolution_and | Aspect ratio, resolution and refresh rate from the display's lists, a choice asked about before it is kept (M188) | nothing: the shared video page has the rows (`games/shooters_edge/menu/screen_page.hpp`); a classic page of its own may add them by `ScreenRows::add` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.cr_menu | Its classic menus in its own look, in every game (`cr_menu`) | `GameAdapter::menu`, `OwnLook::load`, `OwnLook::draw`, `OwnLook::lists` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.m_pointer | Mouse pointers in its style (`m_pointer`, M151) | `OwnLook::pointers`; a game whose original drew one also `OwnLook::pointer` and `GameScreen::pointer_worn` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.the_loading_and_connecting_s | The loading and connecting screens (M176) | nothing for ours; its original's at quality 0 by `GameScreen::draw_loading`, `GameScreen::draw_joining` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.settings_each_game_keeps_for | Settings each game keeps for itself (M153) | its own settings registered in its module (`ClientModule::add_cvars`, `ClientModule::preset`), each meeting declared `same` or `own` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.its_settings_in_our_names_it | Its settings in our names, its own words kept as spellings | its spellings, defaults and commands; `NetModule::release_defaults` | classic | M61r | missing | rank 2 |
| feature.menus_settings_and_pointers.cr_items | Its bar worn in another game (`cr_items`) | `GameScreen::worn_over`, `GameScreen::draw_over`, `GameScreen::worn_art` | classic | M61r | missing | rank 2 |

## Feature: Talking

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.talking.loc_dist | Place names (`loc_dist`) | its loc files, else named off its items | classic | M61u | missing | rank 2 |
| feature.talking.f_ | Team chat's codes and canned lines (`%w`, `%b`, `tp_name_*`, `f_` triggers) | its weapon names by its keys | classic | M61u | missing | rank 2 |
| feature.talking.what_team_messages_mean_for | What team messages mean, for bots and people | its wording (`say_text`, `parse_say`) | classic | M61u | missing | rank 2 |
| feature.talking.cl_voice_from | Whose voice is heard, and the muted players' sign (`cl_voice_from`, M192) | `ClientModule::team_mates` where a team is not the `team` key; its scoreboard drawing the sign for `DemoState::muted`; a game with its own chat on the screen keeps a muted player's lines off it | classic | M61u | missing | rank 2 |
| feature.talking.chat_ignore_lists | Chat ignore lists | its chat lines, hooked into its remote path | classic | M61u | missing | rank 2 |
| feature.talking.say_near | Voice chat and `say_near` (`sv_voip`) | its protocol ids, what a team is, where players stand | classic | M61u | missing | rank 2 |
| feature.talking.voice_device | The microphone: chosen, echo-free, and hearing yourself (`voice_device`, `voice_echo`) | one `Microphone` followed each frame with the device and the voices' bus, `MicRows` on its audio page, `read` in place of its own capture (a game in the window of Shooter's Edge: nothing, `menu/mic_page.hpp` and `mic_frame` do it for all) | classic | M61u | missing | rank 2 |

## Feature: Fair play

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.fair_play.competition | Rulesets: `competition` and the leagues' (M175) | its RULESET row, its server's `sv_ruleset`, the ruleset in its player's info, its own leagues' lists (`NetModule::rulesets`; [settings](../../docs/porting/settings.md) § Rulesets). An effect of its own that shows a player, an item or a shot asks `r_mirrors`, `r_water_clear` and `r_shadows_live` first; water it draws itself mirrors nothing off the screen at `r_mirrors 2` and has no window from below at `r_water_under 0` | classic | M61u | missing | rank 2 |
| feature.fair_play.the_speed_check_and_its_scor | The speed check and its score | its command timing | classic | M61u | missing | rank 2 |
| feature.fair_play.sv_speedcheck_warn | Fast clocks warned and kicked (`sv_speedcheck_warn`, `sv_speedcheck_kick`) | its command clock | classic | M61u | missing | rank 2 |
| feature.fair_play.inputs_off_range_off_grid_fl | Inputs off range, off grid, floods, future views | its input fields' ranges. Now: engine protocol | classic | M61u | missing | rank 2 |
| feature.fair_play.the_map_s_checksums | The map's checksums | its checksum rule | classic | M61u | missing | rank 2 |
| feature.fair_play.a_flagged_player_named_in_th | A flagged player named in the match report, banned by account | its report | classic | M61u | missing | rank 2 |
| feature.fair_play.chat_floods_rename_limits_id | Chat floods, rename limits, idle drops, IP limits | nothing | classic | M61u | missing | rank 2 |

## Feature: Watching

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.watching.demo_map_timers | The live map (`demo_map_timers`) | items and respawn times, players' colours, a demo's entities; `ClientModule::sample_recording`, which proves its players show (`client/demos/demo_players.hpp`) | classic | M61v | missing | rank 2 |
| feature.watching.kill_highlights_on_the_seek | Kill highlights on the seek bar | every player's stats in its multiview; `ClientModule::demo_power`, the power whose run is worth watching | classic | M61v | missing | rank 2 |
| feature.watching.demo_lerp | A demo drawn between its frames, uneven players and rockets evened out (`demo_lerp`, M205) | nothing: its recording read into `DemoState` (players, entities, the eye); a picture of its own between two snapshots, as the third engine generation's games draw, keeps its own curve | classic | M61v | missing | rank 2 |
| feature.watching.autotrack | Autotrack | the same stats | classic | M61v | missing | rank 2 |
| feature.watching.demo_replays | Action replays (`demo_replays`), a live match rewound (M146) | moments from the match's state, when each began, two weights a kind, a live recording it can seek ([demos](../../docs/porting/demos.md) § Action replays and autotrack) | classic | M61v | missing | rank 2 |
| feature.watching.brightness_set_against_a_tes | Brightness set against a test picture (M193) | its Brightness row through `brightness_row` (a game on the shared menu: nothing, `games/shooters_edge/menu/brightness_row.hpp` does it for a row of `gamma`), with its renderer's tone for the look drawn now (`render::grade_through` over the table it graded with, or its own way), and a word while a look holds the setting; a game with its own pages calls `draw_brightness` | classic | M61v | missing | rank 2 |
| feature.watching.join_a_game_over_the_whole_w | JOIN A GAME over the whole window: the servers, their columns, the selected one's players and settings (M150) | `ServerAsks::query`, `ServerAsks::filters`, `ServerAsks::watchable`, `ServerAsks::plays`, `ServerAsks::lan_first`; `GameAdapter::hub_board` for SPACE; `OwnLook::servers` and `OwnLook::server_preview` for its letters, map pictures and mode names. Joining from another game opens the server's (`net/join_game.hpp`); a game of two programs also `NetModule::remote_multiplayer` | classic | M61v | missing | rank 2 |
| feature.watching.demos_every_recording_by_map | DEMOS: every recording by map, mode, players, teams and final score (M149) | what its shared state lacks: `ClientModule::demo_board`; the page in its own look: `OwnLook::letters` | classic | M61v | missing | rank 2 |
| feature.watching.demos_found_at_home_and_on_t | Demos found at home and on the net, fetched and played from the CLI (M221) | `ClientModule::demo_sites`: the sites known to keep its recordings, and a kind of site only it has; nothing else | classic | M61v | missing | rank 2 |
| feature.watching.a_match_asked_for_by_one_pla | A match asked for by one player's demo played through everybody's (`secli demos play`, M221b) | nothing: its demo reader's `recorder`, map, players and scores | classic | M61v | missing | rank 2 |
| feature.watching.its_look_and_its_scoreboard | Its look and its scoreboard on the hub (M148, M170, M172) | a row in `hub/looks.hpp`, `GameAdapter::hub_board` ([online](../../docs/porting/online.md)) | classic | M61v | missing | rank 2 |
| feature.watching.the_hub_s_radar | The hub's radar | its multiview read | classic | M61v | missing | rank 2 |
| feature.watching.following_the_top_player_as | Following the top player as a spectator | its spectator commands | classic | M61v | missing | rank 2 |
| feature.watching.a_demo_as_a_video_captions | A demo as a video, captions | its recording | classic | M61v | missing | rank 2 |
| feature.watching.a_demo_saved_upright_1080x19 | A demo saved upright (1080x1920) for Instagram, TikTok and YouTube Shorts: `demo_video upright`, U while watching, `secli demos video --size=upright` (M241) | nothing: its HUD is drawn on a small screen stood in the clear part, so it must place itself by the size it is given | classic | M61v | missing | rank 2 |
| feature.watching.a_demo_s_best_moments_listed | A demo's best moments listed, and one saved as a video a phone plays, from the CLI (`secli demos moments`, `secli demos video`, M221c) | nothing: its recording | classic | M61v | missing | rank 2 |
| feature.watching.the_demo_benchmark | The demo benchmark | its recording | classic | M61v | missing | rank 2 |
| feature.watching.what_a_recording_says_about | What a recording says about itself, in the file or beside it (M164, M165, M166, M184) | `ClientModule::metadata_readers`, `ClientModule::metadata_games`, `ClientModule::metadata_words`; its server names the game in its recordings by `ServerGame::recorded_game` and `plays_recording_of` (one of `metadata_games`) and gives its statistics by `ServerGame::demo_match`; its own format carrying it by an `<id>_metadata_embed` ([demos](../../docs/porting/demos.md) § Adding a game) | classic | M61v | missing | rank 2 |
| feature.watching.demos_found_on_the_net_an_ar | Demos found on the net: an archive's page listed and kept, a zip inside it opened, `9 vs dr` asks for the two against each other (M221a) | its demos' endings: `SiteReading::endings`, and its names as plain text (`PlainName`), as DEMOS has them | classic | M61v | missing | rank 2 |
| feature.watching..ged | Small pictures inside a `.ged`: the closing scores and the best moments, in DEMOS and on the hub (M201) | nothing to show them; to add them, frames drawn from its finished recording, given to `make_picture` and `put_pictures`. Now: no game adds them yet | classic | M61v | missing | rank 2 |
| feature.watching..ged.2 | The standard for `.ged` and `.geds` recordings: what a game puts in its own tracks is told in a page of its own beside it (M202) | its tracks (names, kinds, packing), its own words, its numbers and buttons, in words anyone can read, naming the game and nothing of ours. Now: no game has its page yet | classic | M61v | missing | rank 2 |
| feature.watching.a_game_s_own_packing_of_a_re | A game's own packing of a recording (M23o, M183) | `ClientModule::packings`, when its recordings come in one ([demos](../../docs/porting/demos.md) § A game's own packing); else nothing. Now: QuakeWorld's `.mvdz`, and its `.qwz` with the player's own Qizmo; one that needs another program's files names them in `DemoPacking::files`, and the game offers to fetch them | classic | M61v | missing | rank 2 |
| feature.watching.recordings_merged_and_trimme | Recordings merged and trimmed (`replay merge --trim`, M161) | `ClientModule::demo_trim` | classic | M61v | missing | rank 2 |
| feature.watching.a_picture_of_every_match_in | A picture of every match in a demo or a folder of them: the map's intermission view with the final scores over it (`-demopictures`, `secli demos pictures`, M167) | nothing beyond what DEMOS asks: its metadata's words, a scoreboard (`ClassicBoard`, or `GameAdapter::hub_board`). Tried in every game (Return to Castle Wolfenstein: two players' `record`ings of a match on mp_beach join, `demo_view` goes between them) | classic | M61v | missing | rank 2 |
| feature.watching..ged.3 | A recording's own pictures: the final scores and up to three of a match's best moments inside a `.ged` or `.geds` (`secli demos pictures --embed`, `demo_pictures`, M201) | nothing beyond the row above and its demos drawn as a video (`demo_video`). Tried in Quake, QuakeWorld, Quake II and Quake III Arena | classic | M61v | missing | rank 2 |
| feature.watching.demo_view | Several players' demos of one match watched as one: jump to the next player (`playdemo <demo> <demo> ...`, `demo_view`, M168); a player's name clicked in DEMOS starts in his view | nothing beyond its demo reader: whose eyes, the names, the map, and the server's time a frame or the lines and frags every player saw. A scoreboard of its own (`ClassicBoard`) lights the line `BoardView::lit` and tells each name's box in `BoardView::names`. Tried in every game (Return to Castle Wolfenstein: two players' `record`ings of a match on mp_beach join, `demo_view` goes between them) | classic | M61v | missing | rank 2 |
| feature.watching.a_jump_in_time_that_leaves_n | A jump in time that leaves nobody frozen, the scores at the end (M161) | a drawer of its own that keeps a figure's state forgets it when the count of jumps moves | classic | M61v | missing | rank 2 |
| feature.watching.watched_on_the_hub_live_and | Watched on the hub, live and recorded (M162), and heard (M208) | `NetModule::tv_open`, `NetModule::tv_watch_web`; `GameAdapter::page_files` (its sounds too: the ones the client starts by itself, and the folders a live match starts as `heard`); `ServerGame::fill_status`; on our server and on a stock one | classic | M61v | missing | rank 2 |
| feature.watching.the_log_and_the_scores_besid | The log and the scores beside the picture on the hub (M207) | nothing: the lines are `DemoState::prints` (one kept off the picture as `DemoPrint::quiet` is told too) and the scores `ClientModule::demo_board` | classic | M61v | missing | rank 2 |
| feature.watching.auto_tracking_by_a_button_an | Auto tracking by a button and a player followed by his name, on the hub (M232) | its watching viewer each frame: `page_auto_track`, `page_following`, and `page_follow` answered; its board on the hub names its players already | classic | M61v | missing | rank 2 |
| feature.watching.its_upscaled_files_under_the | Its upscaled files under the names other clients read, and all of them in one pack for a friend (M200) | nothing: its content row; a kind of picture the older clients look for under another name goes in `layout.hpp`, and what to tell whoever gets the pack in `share_words` | classic | M61v | missing | rank 2 |
| feature.watching.sharper_graphics_on_the_hub | Sharper graphics on the hub (M185) | its pictures through the shared readers; its own drawing takes the finer ones as they come | classic | M61v | missing | rank 2 |
| feature.watching.its_files_locked_and_a_visit | Its files locked, and a visitor's own copy (M203) | the lock: nothing; `HubGame::own_folders`; `FileStore::own_walk` in its page; a new game hands in nothing more: the folders come from its content row and its look (`hub/plays.cpp`), the walk from its `page_files` rows, whose `match` names the folders its items, weapons and sounds lie in | classic | M61v | missing | rank 2 |
| feature.watching.the_crosshair_the_quality_an | The crosshair, the quality and classic graphics picked on the hub's Settings page (M211) | nothing: its own bar takes the crosshair given to `draw_recorded`, its world reads `Picture::classic` | classic | M61v | missing | rank 2 |
| feature.watching.the_hub_s_settings_seen_in_t | The hub's settings seen in the game: the preview beside them, each HUD and crosshair by its picture (M226) | a row of `kStillPlaces`; `ClientModule::still_player`: its numbers, weapon and bar; every game gives it | classic | M61v | missing | rank 2 |
| feature.watching.playing_in_the_browser_setti | Playing in the browser: settings, bots and ready by a button, its own scoreboard (M171, M179) | its settings' names in the page's list, its bots' command, its letters | classic | M61v | missing | rank 2 |

## Feature: Servers, services and files

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| feature.servers_services_and_files.its_sounds_and_soundtrack_as | Its sounds and soundtrack as FLAC, OGG or MP3 (M240) | its sounds opened through `content::find_sound` and `read_sound_mono`, its music through `content::music_kept`, what its server hands out through `content::served_file` (`classic/content/sound_files.hpp`) | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.its_master_servers_shared_by | Its master servers, shared by every program (M155) | `ServerAsks::shipped` (a table in its `defs/`), `ServerAsks::install_masters`, `ServerAsks::master_port` | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.cl_map_sources | Maps from the web's map sites, in the server's version (`cl_map_sources`, M181) | its sites (`add_map_sources_cvar` in its layer); how its client knows the server's version (a checksum, a pack's id) and where in the join it looks (`q2_client_maps.cpp`, `gen3_remote_versions.hpp`). Now: QuakeWorld, Quake II, Quake III Arena; a gap in Return to Castle Wolfenstein: no sites named, its multiplayer map packs are then fetched as Quake III Arena's | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.fs_data | Its own data folder (`fs_data`, `fs_data_game`) | nothing: `Profile::id` names it | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.found_on_a_player_s_disk_by | Found on a player's disk by what its files hold, each pack checked, and added (`secli games find`, `games add`, M217) | its rows in `known_packs.cpp`: the released packs by SHA-256, and the parts with their maps. Now: every game | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.its_install_copied_whole_on | Its install copied whole on the first run, a copy made before topped up, and a join that waits for the copy (M242) | its content row: `more_stems`, `loose_files` and `releases`, which name every pack of its own without a number. The join: nothing | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.r_skyname | A player's own sky over every map (`r_skyname`), and the packs of both its programs known to `secli files` (M243) | nothing; a game with two programs says so by its load orders (`two_programs`) | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.everything_written_for_it_ke | Everything written for it kept in `se/` inside the player's own folder, which starts on its own when copied (M177) | passing each folder its module writes in through `content::kept_path` (its server's logs, bans, recordings). Now: every game | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.discord_presence_a_stream_a | Discord presence, a stream, a demo saved as video (M23) | nothing; its map and mode names are read off its profile | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.servers_that_start_as_they_a | Servers that start as they are needed, on its one port (`sesv --scale`, M227) | its row in `NetModule::scale` (`games/shooters_edge/net/scale_games.hpp`, M227b; every game has its own; Wolfenstein's port is 27963, since its own is Quake III Arena's too) with its `SleepTalk`, so no server runs until somebody joins (M229); the words of its TV, forwarder and proxy there; `ServerGame::people` leaving the game's own bots out and `joined_bots` counting those that came over the network; `scope_names` | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.a_server_for_a_competition_f | A server for a competition from a template (`secli host new`, M237) | a file for each mode its leagues play, in its own `templates/` folder, with the sources (every game has its own) | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.its_server_s_facts_for_lists | Its server's facts for lists, reports and accounts | `GameModule::match_phase`, `GameModule::lobby_team`, `ServerGame::fill_status` | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.servers_found_over_every_gam | Servers found over every game and joined from the CLI (M220) | `Spec::browser_game`: the filters, words, `has_map` and `needs` its window gives its page; the password in `join_words` and `spectate_words` | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.a_player_s_config_looked_at | A player's config looked at, traced, tried and changed from the CLI (M212) | its word for `--game` (`Spec::game_words`), and its server's rules made with no map (`GameModule::manual` or `make_rules`) for their real defaults; a mode that holds a setting does it by `Cvars::lock`, which the trace then names. Now: every game | classic | M61u | missing | rank 2 |
| feature.servers_services_and_files.the_standalone_bots_play_it | The standalone bots play it | its module `bot/<id>/` and its [`BotModule`](../../docs/porting/hooks.md) | classic | M61w | missing | rank 3 |

## The campaign bot (`bot.campaign.*`)

Asked for by the owner on 2027-01-02, to test the campaigns. The bot itself is there: `kits/shooterbots/solo_*.hpp`, run by
`engine/play/level_run.hpp` in the lab `campaign-play`. These are what Doom hands in, and what the bot lacks.

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| bot.campaign.level | a Doom level as the bot is shown it | himself, things, doors, lifts, switches, harming floors and exits as the shared bot's rows (`SoloView`) | gen1 | M61am | missing | rank 2 |
| bot.campaign.way | where he can stand and go | his box tried against the map's own lines by Doom's own move, as the answers of `WayLevel` | gen1 | M61am | missing | rank 2 |
| bot.campaign.nojump | a body that cannot jump | climbs 24, drops any height, runs over gaps; the way search of every game takes it | classic | M61am | missing | rank 2; `kits/shooterbots` |
| bot.campaign.links | what opens what | lines used, crossed or shot, their tags and rooms, lifts that wait and go back, teleports | gen1 | M61am | missing | rank 2; read from M61k's machine |
| bot.campaign.keys | keys | three colours, as card or skull, and the lines that ask for them | gen1 | M61am | missing | rank 2 |
| bot.campaign.guns | his guns | each with its reach, spread, splash and ammunition; auto-aim does the height | gen1 | M61am | missing | rank 2 |
| bot.campaign.foes | his foes | monsters by danger and reach, those that shoot first, barrels beside him | gen1 | M61am | missing | rank 2 |
| bot.campaign.commands | his keys as Doom's commands | 35 a second, turns in Doom's own steps, run held | gen1 | M61am | missing | rank 2 |
| bot.campaign.keep | a level kept and set back | in memory, chance and timers too; the same commands then give the same level | gen1 | M61am | missing | rank 2; needs no save file |
| bot.campaign.carry | level after level | health, guns and ammunition carried on, or a pistol start when asked | gen1 | M61am | missing | rank 2 |
| bot.campaign.report | what it tells | ended or stuck for each level, time, deaths, the place, and the door or key that shut off the rest | gen1 | M61am | missing | rank 2 |
| bot.campaign.freedoom | the automatic test | Freedoom's E1M1 to E1M5 and E1M9 in CI, held to a trail | doom | M61am | missing | rank 2 |
| bot.campaign.episode1 | episode 1 ended | E1M1 to E1M9; E1M8 ends on its harming floor | doom | M61am | missing | rank 2 |
| bot.campaign.ultimate | the other three episodes ended | bosses whose death ends a level, four secret levels in all | doom | M61am | missing | rank 2; needs M61q |
| bot.campaign.doom2.ends | new ends of a level | deaths that open MAP07, the target behind the wall of MAP30 | doom2 | M61an | missing | rank 3 |
| bot.campaign.doom2 | Doom II ended | 32 levels, both secret ones too | doom2 | M61an | missing | rank 3 |
| bot.campaign.final | Final Doom ended | TNT's and Plutonia's 64 levels | doom2 | M61ao | missing | rank 3; with `sv_mapfix` on |
