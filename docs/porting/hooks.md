# Every hook a new game fills

A classic game is code and data in its own module, `games/shooters_edge/games/<id>/`, handed to the shared
code through ROWS: plain structs of data and function pointers. The shared code asks a row and never
the game's name. This page names every member of every row, by what it is for and by the step of the
checklist that fills it (`docs/shooters-edge.md` § Adding a classic game), so that a port can plan
all of them on its first day. What a member must do exactly is the comment over it in its header.

**A null member is not an error**: the shared code takes its plain way, and the player sees a game
with something missing. So a port keeps its own copy of this page's lists in its ledger, each
member marked filled, or left out with the reason.

`tests/shooters_edge_hooks_page_test.cpp` reads the headers and fails when a member is not named in
its section here, or when a name here is no member any more. Add the line in the pull request that
adds the member.

This page goes hook by hook. [`features.md`](features.md) goes feature by feature, with how to see each
working: a port goes down both.

## Where the rows go

The build finds a row by its file and its name (`se_module_table` in
`games/shooters_edge/CMakeLists.txt`), so no shared list is edited:

| Row | Defined in | As |
| --- | --- | --- |
| `GameModule` | `games/<id>/server/<id>_module.cpp` | `<id>_game_module` |
| `NetModule` | `games/<id>/net/<id>_module.cpp` | `<id>_net_module` |
| `ClientModule` | `games/<id>/client/<id>_module.cpp` | `<id>_client_module` |
| `FxModule` | `games/<id>/client/<id>_world_fx.cpp` | `<id>_fx_module` |
| `BotModule`, `BotTable` | `games/<id>/bots/<id>_module.cpp`, `<id>_tables.cpp` | `<id>_bot_module`, `<id>_bot_table` |
| `StageHooks` | `games/<id>/labs/stage_hooks_<id>.cpp` | a static that calls `add_stage_game` |
| `GameAdapter`, `GameScreen`, `OwnLook`, `HubBoard` | `games/<id>/client/`, `games/<id>/menu/` | reached through the rows above |
| `Profile`, `GameProfile`, `HubLook` | the shared table in the header itself | one row added |

## The game's data: `Profile` (steps 1, 2 and 10)

`games/shooters_edge/classic/content/profile.hpp`. What an install holds and how it is stored.

| Members | What for |
| --- | --- |
| `id`, `what`, `base_dir`, `multiplayer_dir`, `full_game`, `start_map` | Which game it is, its folders, the file only the full game has |
| `pack_stem`, `pack_ext`, `zip_ext`, `more_stems`, `loose_files`, `packs`, `releases` | Its packs by name and by SHA-256, its mission packs |
| `archives`, `archive_env` | A game played from one named archive instead of numbered packs: its archives, the one that wins first, with each one's maps; the environment variable naming their folder (`named_archive.hpp`) |
| `maps`, `sounds`, `models`, `sprites`, `pictures`, `more_pictures`, `wad` | Each kind of file: folder and extension. A folder added to `more_pictures` raises `more_pictures_version`, so caches draw it |
| `words` | What a texture's name says it is made of (steps, hits, marks) |
| `palette`, `colormap`, `fullbright_first` | A palette game's colours |
| `pack_things` | Its own weapons and items go past the first games', so what of ours stands for a mission pack's things (`cr_items se`) is read with no pack played |
| `light_step`, `light_brightest`, `face_alpha`, `tga_from_bottom` | How its software picture lights, blends and reads |
| `gl_gamma`, `gl_light_gain`, `gl_light_cap`, `gl_intensity`, `gl_warp_grid`, `gl_warp_centre`, `gl_warp_reach`, `gl_stretch` | How its 3D-card picture differs (`vid_ref gl`) |

## The game's facts: `GameProfile` (steps 2, 7, 9, 11 and 14)

`games/shooters_edge/profiles/game_profile.hpp`.

| Members | What for |
| --- | --- |
| `id`, `multiplayer_programs`, `single_player_programs`, `module_rules`, `rules_campaign`, `arena_rules`, `fallback_map`, `episode_maps` | What runs its matches and its campaign |
| `demo_extensions`, `demo_folder`, `attract` | Its recordings' names, and those played behind its menu |
| `tables`, `arsenal`, `words`, `weapon_groups`, `rulesets`, `place_range` | Its items, weapons, printed words, weapon keys, rulesets |
| `held_weapons`, `pack_held_weapons`, `player_model` | Its first-person weapons and its players' figure |
| `palette_look`, `skin_fullbrights`, `map_flares`, `water_lit`, `mist_as_shown`, `sky_as_shown` | Its picture's own ways |
| `menu_stays`, `board_frag_boxes`, `default_sound`, `conspeed`, `conspeed_screen` | Menu, console and board manners |

## Its files opened: `GameAdapter` (step 4, and 9 for the pictures)

`games/shooters_edge/client/module/game_adapter.hpp`.

| Members | What for |
| --- | --- |
| `game`, `modes`, `list_mods`, `find_program`, `find_config`, `menu` | The profile row, the modes, mod folders, programs, configs, its main menu |
| `list_maps`, `map_info`, `map_textures`, `material_options`, `open_locations` | Maps, their pictures and materials, place names |
| `open_model`, `pitch_down`, `held_weapons`, `glass_guns` | Models, and the guns in the player's hands |
| `pictures`, `crosshairs` | The HUD's and the menus' pictures; crosshairs lent to other games (`cr_crosshair`) |
| `open_sound`, `sound_file`, `doppler`, `sound_speed`, `drawn`, `loops`, `once` | Sounds, and how far each is heard |
| `list_demos`, `find_demo`, `demo_tries`, `open_demo` | Recordings found and opened |
| `page_files` | What its picture is read from on a hub's page, which fetches only a match's files (`PageFiles`, `client/hud/page_files.hpp`): the files and folders any picture needs, what else its recordings' lists name (figures, icons), and the folders of the sounds a live match may start (`heard`); a sound the client starts by itself is on no server's list, so it goes with the basics; null: the models and sounds a recording names, and the map. Hold it to the game: every file `strace` sees a filmed demo open is in the pack |
| `hub_board` | Its scoreboard on the hub's match cards (`HubBoard`, below); null leaves the hub's plain rows |

## Its rules: `GameModule` (steps 11, 12 and 15)

`games/shooters_edge/server/game_module.hpp`.

| Members | What for |
| --- | --- |
| `id`, `name`, `own_map`, `takes_map`, `make_rules`, `runs` | Which maps are its own, which it can run, its rules |
| `find_library`, `library_rules`, `mod_rules` | Community programs hosted |
| `save_map`, `ask_load`, `keeps_campaign`, `pack_start_map` | Saves, the campaign from level to level, mission packs |
| `match_phase`, `lobby_team`, `manual` | Its match's phase (recordings and server status read it), teams, its settings in the manual |
| `place_player` | Its player stood where a recording of his controls began (`client/window/main_controls.cpp`). Null: a play-back starts where the map puts him |
| `lends_things`, `lends_monsters` | What it lends the other games' rules. Null: only what the shared remix tables hold of it |

## Its network: `NetModule` (step 14)

`games/shooters_edge/net/net_module.hpp`, with the four small structs beside it.

| Members | What for |
| --- | --- |
| `id`, `name`, `served_id`, `served_name`, `server_game`, `scale` (its row for `sesv --scale`), `server_manual`, `release_defaults`, `rulesets`, `ladder`, `base_folder` | Its dedicated server and what it reports |
| `port`, `rcon_unjoined`, `connect_second`, `login_by_message`, `stuffed_local`, `proxy_chain` | Joining: the port and the words |
| `remote_new`, `remote_free`, `remote_start`, `remote_step`, `remote_stop`, `remote_end`, `remote_frame`, `remote_multiplayer`, `remote_fetching` | The client on a server, from the join to the goodbye |
| `remote_command`, `remote_commands`, `remote_settings`, `remote_bindings`, `remote_user_info`, `weapon_command`, `remote_status`, `remote_foot`, `remote_spectator`, `remote_live_mic` | What the player types, sets and reads while joined |
| `remote_teleporters`, `remote_world` | The level for its prediction |
| `popular_maps`, `built_in_maps` | Its maps in the order the hub's Play page shows them: most played, then those that came with it (a table in its `defs/`). Empty: by name |
| `pitch_limit` | How far up or down its move lets a view look, when less than the window's own limit |
| `record_ext`, `record_tail`, `record_stopped`, `record_warning`, `demo_convert`, `demo_export` | Its recordings written and converted |
| `tv_port`, `tv_open`, `tv_watch_web`, `tv_own_masters` | Its matches on TV; whether the hub may watch any of its servers for a page; whether a TV node of it reports to masters of its own kind |
| `served_player`, `serve_player_at` | The window's own player on its own server, read and stood somewhere for recorded controls. Null: the window's rules hold him (`GameModule::place_player`) |
| `serve_past_opening` | A level's briefing left and its opening scene skipped before a recording is played on it. Null: its levels begin at once |
| `asks`, `listen`, `forward`, `quirks` | The structs below |

`ServerAsks` (`net/server_asks.hpp`), the server browser: `query`, `routes`, `lan_first`, `lan_last`,
`master_port`, `rcon`, `read_rcon`, `filters`, `plain`, `watchable`, `plays`, `silent_port`, `install_masters`, `shipped`
([`online.md`](online.md) § The server browser says what each gives the page).

`ModuleListen` (`net/module_listen.hpp`), a match hosted in the window: `options`, `commands`,
`seats_host`.

`ModuleForward` (`net/module_forward.hpp`), its players through a forwarder: `port`, `face_new`,
`attach`, `face_free`, `counts`.

`JoinQuirks` (`net/join_quirks.hpp`), where its join is unlike the others': `client_port`,
`skins_by_look`, `counts_unanswered`, `rules_words`, `weapon_model`, `net_icon`,
`each_frame`, `account_tag`, `phase`, `facts`, `closed_line`, `level_kept`, `lobby_word`,
`rules_word`, `own_sheet`, `sheet_info`; and a broadcast watched: `watch_open`, `watch_take`,
`watch_why`, `watch_live`, `watch_close`.

## Its window: `ClientModule` (steps 6 to 9 and 13 to 17)

`games/shooters_edge/client/module/client_module.hpp`.

| Members | What for | Left null |
| --- | --- | --- |
| `id`, `adapter`, `add_cvars`, `preset`, `rules_words`, `campaign` | The adapter, its settings, its settings pack, its console words, its campaigns | |
| `demo_begin`, `demo_next`, `demo_begin_last`, `demo_next_last`, `demo_unwrap`, `demo_words`, `demo_follow`, `demo_record`, `archive`, `map_version`, `replay` | Its recordings read and played | Its recordings do not open |
| `packings` | The packings its recordings come in that hold one alone ([demos.md](demos.md) § A game's own packing) | A recording packed that way does not open |
| `demo_board` | What its recording says of scores, teams and mode, for the list on DEMOS | DEMOS lists the recording with the shared state's scores only |
| `metadata_readers` | Its recordings read into the demo metadata standard (`client/demos/demo_metadata.hpp`), for `replay metadata`, `replay index` and the hub | `replay metadata` does not know its recordings |
| `metadata_games` | The games its recordings are of, by the standard's names | DEMOS reads the whole of a `.ged` that describes itself |
| `metadata_words` | What its recordings say in its own words (when a match begins and ends, the day, the figures its servers print), told to the shared walk of a recording (`DemoWords`, `client/demos/demo_metadata.hpp`) | Its `.ged` files are not described, and its own recordings only by what the shared state holds |
| `demo_trim` | One player's recording cut to a stretch of its time (`client/demos/demo_trim.hpp`), for `replay merge --trim` | A merge of its demos cannot be trimmed, and says so |
| `demo_power` | The power a player holds whose run is worth watching ("quad"), for a recording's moments | No moment of a power's run is found in its recordings |
| `demo_sites` | The places known to keep its recordings (`client/demos/demo_sites.hpp`), for DEMOS and `secli demos find --known` | Only the sources a player added are searched for it |
| `sample_recording` | A short match of its own in code, which the tests of every game play | Its tests fail |
| `broadcast_part`, `live_eye` | Its servers' recordings and live broadcasts | |
| `listen_recording`, `recording_extension`, `joined_record`, `convert_stream`, `convert_words` | Its recordings written and converted | |
| `caption_glyphs` | Its letters in a video's captions | The engine's letters |
| `modelless_is_hidden`, `frame_things`, `view_between`, `view_late` | Who and what stands in a frame, and the picture between two | The view jumps from frame to frame |
| `effects_missile`, `effects_frame`, `effects_mark`, `flash_ejection`, `shot_colour` | What an effect bit or a flash means | |
| `missiles_at` | Beside `effects_frame`: its shots put where a picture between two frames of a recording draws them | In films and saved recordings its smoke and flames step beside models that glide |
| `listen_named`, `listen_blast`, `listen_puff`, `listen_point`, `listen_frame_fx`, `listen_team` | Its rules' events in a match of ours | |
| `told_own`, `told_round` | Another game's shot drawn as its own, and its own shots' rounds | A borrowed weapon hits without its look |
| `team_mates` | Whether two players are on one team, for whose voice is heard (M192) | The same `team` key while `teamplay` is on |
| `held`, `status`, `sent_fov`, `joined_status`, `held_view_models` | The weapon in hand and the HUD's numbers under its rules | |
| `still_player` | A player stood on a map for a hub's Settings page: its preview and its pictures (`client/tv/still_scene.hpp`, which also names the map) | The map with nobody there |
| `demo_weapon`, `demo_lit`, `demo_frame`, `demo_fires`, `demo_reload` | The weapon in hand in a recording or on a server | |
| `make_screen` | Its own 2D (`GameScreen`, below) | The classic HUD |
| `obituaries` | Its death lines for the frag feed | The profile's `words` are read, and with none the feed stays empty |
| `voice_standing` | Where its match stands, for the announcer, the awards and the hit beep | The shared reading, right for the first games only |
| `beeps_on_hit` | Whether it sounds every hit its server tells of itself, so the shared hit tick (`client/hud/hit_mark.hpp`) stays away | The shared tick plays at `cl_hit_markers 2` |
| `map_sky`, `sky_rows`, `window_rows` | Its skies; its better skies and real glass above quality 0 | Its maps' own |
| `watched` | What the player being watched does, for `controls_record` (`client/module/watched_row.hpp`): where he is, his commands as keys, the move over the map, the rules | The player you watch cannot be recorded in it; your own still can |
| `film_cast` | Who and what a film made in it can show (`client/movie/film_cast.hpp`): figures, shots, effects | A film of it is cut from its recordings alone |
| `open_guest` | One of its figures dressed for another game's window, as one model with its own pictures (`client/figures/guest_model.hpp`) | Its adapter opens the model file as it is |
| `face_marks` | Where a figure's painted mouth, jaw and neck are, in one frame of its model (`client/figures/talking_face.hpp`): it then speaks and turns its head in a film | Its figures speak with their mouths shut |
| `front_face` | Where a figure's painted eyes, brows and mouth are, in one frame of its model (`client/figures/front_face.hpp`): it then smiles, frowns, winks and glances in a film | Its face stays as painted in a film; its limbs still bend |
| `own_body` | Where its figure has its eyes, neck and skull, so your own body stands under your view (`v_body`) | The shared measure, which may not fit its figure |
| `lent_arms`, `heard_as`, `fires_q2_arms` | Its things worn, and its sounds heard, under another game's rules | It borrows or lends less |
| `q2_look_bits`, `item_turns`, `item_glows` | How its items lie, turn and glow, at home and lent | Its items lie still in another game |
| `bleeding_piece`, `corpse_marks`, `dying_acts` | Torn bodies (`r_blood_gibs`) and limp ones (`v_ragdoll`); a death that still acts stays animated until it is over | Its bodies die by their frames alone |
| `carriers` | The mark over a carrier's head | |

What strikes the player is told to his view through `client/view/head_knocks.hpp` (`knock_blow`,
`knock_landing`), and his view moves with it (`v_jolt`).

## Its effects: `FxModule` (steps 7 and 10)

`games/shooters_edge/client/effects/world_fx.hpp`. The shared effect loop draws trails, blasts, blood, marks
and light for every game; the row says what this game's events mean to it.

| Members | What for |
| --- | --- |
| `id`, `effect`, `flight`, `named_fx`, `named_trail`, `pack_hit`, `named_pack_hit`, `pack_point`, `classic_blast` | Its hits, trails and blasts |
| `beam`, `named_beam`, `cable`, `held_line`, `world_lasers` | Beams, cables, lasers |
| `model_fx`, `draw_model_fx`, `mark_fx`, `scene_fx`, `sustains`, `place_bubbles` | Effects drawn as models, and those that go on |
| `blast_says`, `lights_say`, `blast_age`, `muzzle_age` | How its blasts and flashes light the room |
| `flash_case`, `own_cases`, `own_hand_fires` | Spent cases, and the fire at a gun it draws itself |
| `piece_trail`, `gibs_its_dead`, `body_sounds` | Bodies |
| `own_arrivals`, `rules_tint`, `shots_enhanced_only`, `of_programs` | What the game does itself, so the loop does not do it twice |
| `make_things` | Its things drawn by its own materials |
| `lends`, `lend_things`, `lent_fire` | The same things under another game's rules (`cr_items`) |

## Its 2D: `GameScreen` (step 9)

`games/shooters_edge/client/module/game_screen.hpp`, a class whose calls all have a plain answer.

| Members | What for |
| --- | --- |
| `draw_recorded`, `draw_listen`, `view_size`, `chat_font`, `chat_scale` | Its HUD in a recording or on a server, and in a match hosted here |
| `says_watched` | True when the HUD just drawn tells whose eyes these are itself: the shared "watching anna, 3 frags" and team score lines stay empty |
| `aim_at` | Set by the window: where on its screen the picture's middle lies, in pixels, for a HUD that draws its own crosshair (an upright video's tall screen, where a 640 by 480 field's middle is not the screen's); unset: the middle |
| `worn_over`, `draw_over`, `worn_art` | Its bar on another game's player, and another's on its own (`cr_items`) |
| `draw_loading`, `draw_joining` | Its loading and connecting screens |
| `layout_up`, `page`, `page_input`, `draw_page`, `view_box`, `help_key`, `scores_key` | Its pages over the game, its scoreboard |
| `direct_music`, `demo_fov_y` | Its music's director, its field of view |
| `pictures`, `remix_reset`, `set_aside` | Told when pictures, the remix or the game loaded change |
| `module` | Whose screen it is |
| `muted` | Told who the player muted in the match played here: its scoreboard puts the sign on their rows (`hud/mute_sign.hpp`) |
| `pointer_worn` | Told while the system's pointer wears a picked picture: a page then draws no pointer of its own |

## Its menus: `OwnLook` and `ClassicPages` (step 9)

`games/shooters_edge/menu/own_look.hpp`. The pages are the engine's; the look says how they are drawn:
`load`, `load_enhanced`, `draw`, `figure`, `lists`, `servers`, `server_preview` (a server looked at
with SPACE), `games`, `letters`, `pointer`, `pointers`, `classic`.

**Every game offers mouse pointers** in `pointers`: a table of up to three of its status
bar's pictures (`menu/pointers.hpp`'s `PointerRow`: the name on the options row, the picture, the
columns kept, the lean, the brightness) and no code. `m_pointer` picks one; 0, which
classic mode holds, is the pointer the game was made with. A game whose original drew one also fills
`pointer`, starts on 0 (a `same` row in its cvars) and, on a page of its own over a level
(`GameScreen`), draws its pointer only while `pointer_worn` is false. A game that drew none starts on
1, and its 0 is the system's arrow.

`games/shooters_edge/menu/classic_view.hpp`, for a look in the classic picture set: `draw`, `figure`,
`title`, `label_left`, `word`, `word_width`, `board`, `columns`, `question`, `setup_still`,
`help_pages`, `rows_alt`, `roll_page` (its page that is a picture, not rows: credits that roll).

## Its bots: `BotModule` and `BotTable` (step 13)

`games/shooters_edge/bots/bot_module.hpp`: `id`, `runs`, `arsenal`, `seat_view`, `call`, `seat`,
`wanted`, `wish`, `brain`, `guest`, `full`.

With `guest`, its bots play in another game's match (`cr_bots`).

`games/shooters_edge/bots/bot_table.hpp`: `id`, `maps`, `fire_sounds`.

## Its place on the hub: `HubLook` and `HubBoard` (step 9, with the HUD)

`games/shooters_edge/hub/looks.hpp`, one row of its table (`docs/porting/online.md` § Adding a
game): `game`, `name`, `letters`, `banner`, `banner_over`, `tile`, `mode_folder`, `pictures_gain`,
`letters_gain`, `ground`, `panel`, `ink`, `dim`, `line`, `accent`, `letters_shape`,
`letters_close`, `banner_tiles`, `smooth`.

`games/shooters_edge/client/hud/hub_board.hpp`: `layout` (the game's own board code run on a server's
status record), `pictures`, `letters`, `sheet` (the letters' file, for a game without a glyph sheet).

## Its staged pictures: `StageHooks` (step 7)

`games/shooters_edge/labs/stage_hooks.hpp`. With this row, `labs se-stage --game=<id>` pictures a
burning, firing, using or breaking scene (`game-pictures` skill): `id`, `eye`, `arm`, `place`,
`burn`, `near`, `break_server`, `sign_typed`, `armour`, `word_gap`, `keep_all`, `alight`, `fixture`,
`stand`, `fixture_breaks`.

## The shared tables that gain a row

Not every part of a game fits in its module. These shared files hold a table with a row for each
game, or a list of the games by name:

| Step | Files |
| --- | --- |
| 0. The build | `CMakeLists.txt`, `Makefile` (`ONE_GAMES`, `ONE_GAME_ID_<name>`, `SE_ALONE_<id>`, the install's folder), `.github/workflows/ci.yml` and `cache.yml` (the games built alone), `games/shooters_edge/CMakeLists.txt` (the module ids, `se_netclient_<id>`), `games/shooters_edge/classic/CMakeLists.txt` (`se_defs_ids`), `bot/CMakeLists.txt`, `tools/check-plugins.mjs`, `tools/lift.mjs` |
| 2. Load order and materials | `games/shooters_edge/classic/content/load_order.cpp`, `classic/content/materials.cpp`, `client/content/install_search.hpp` |
| 5. The body | `genres/shooter/body_boxes.hpp` |
| 6. The picture | `classic/map_look.cpp` (`kMapLooks`: how its rooms are lit above quality 0, the lamps hung in its maps in its own style, its sky, air and models' light), `kits/bsp/material.hpp` (a new dialect of material script), `kits/bsp/light_sources.hpp` (what in its maps shines) |
| 7. The hand | `classic/own_arsenal.hpp` (`kOwnHeld`: which weapon of ours is held in each of its weapons' places) |
| 10. Classic enhance | `games/shooters_edge/classic/enhance_games.hpp` and `enhance_games.cpp` (`kReachGames`: each switch, whether it reaches this game, and why not) |
| 15. Remix | `profiles/remix.hpp`, `own_remix.hpp`, `lent_remix.hpp`, `remix_arsenal.hpp`, `remix_monsters.hpp`, `remix_sounds.hpp`; `client/remix/remix.cpp`, `client/remix/remix_entities.cpp`, `client/held/own_held.cpp`; `classic/own_icons.cpp`, `classic/told_shot.hpp`, `classic/held_parts.cpp`, `classic/lay_items.hpp`; the `cr_` rows of `menu/main_menu_table.cpp` and of every game's own remix page |
| 15. Each older game | Its side of the pairing: the slots, ammunition and words the new game's things take under its rules (`games/q2/server/q2_lent_arms.cpp`, `games/q3/server/q3_lent_wear.cpp`, `games/q1/server/q1_programs.cpp`), and its reading of the new game's maps (`games/q3/server/q3_foreign_map.cpp`) |

To see them all, list the shared files that name the last game ported:
`git grep -l '"<its id>"' -- kits genres tools bot games/shooters_edge`.
