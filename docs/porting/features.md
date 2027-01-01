# Every shared feature, and where a new game connects it

THE ONE CHECKLIST for a game being ported. Each row is a feature the games share: what it is, where
its shared part lives, what the game hands in, and how to see that it works. The new game goes down
the whole page, big rows and small, and for each row either connects it and has looked at it
working, or names it a gap with the reason in its own row file (`docs/goals/<row>.md`). A feature
left out breaks no test: the player only finds a game with less in it than the others.

**How to go down it.** Read it on the first day beside [`hooks.md`](hooks.md) and copy both into the
ledger: many rows are decided by the first map, figure or recording read ([README](README.md)
§ From the first day). Go down it again before the port is called done.
`node tools/port-features.mjs --game=<id>` lists the row members named here that the game's module
never fills, and `make agents-check` holds this page to the finished rows (M146 on), so one missing
here fails.

**How to read a row.**
- *A game connects it by*: `Row::member` is a member of a row in [`hooks.md`](hooks.md), left null by
  default. "Nothing" means that the shared code does it once the steps of the checklist are done;
  look at it all the same.
- *See that it works*: the lab, command or test that shows it. Where the cell says "its test", it
  is the `ge:test` of the shared file: give it the new game's case. Paths without a folder in front
  (`client/`, `classic/`, `hud/`, `menu/`, `hub/`, `net/`, `server/`) are under
  `games/shooters_edge/`.
- Every setting is also a letter in `classic/enhance_games.cpp` when it is a picture or sound switch:
  a row a switch, a letter a game.

**Whoever builds a shared feature adds its row here in the same pull request**, with the milestone's
id, even when a new game has nothing to do (§ Nothing to connect). The feature is not done before
that, nor before every game already in is connected or named as a gap. A feature one game had
and another did not is on in its own game and off in the others
(`docs/porting-games.md` § Improvements one game had).

## Play

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| The easy jump (`cl_speedjump`) | `genres/shooter/speedjump_assist.hpp` | its move's air law; the share by `speedjump-share` | its test; `speedjump-share` | off |
| The blast-jump helper (`sv_rjump`) | `genres/shooter/rjump_assist.hpp`, `server/rjump_rules.hpp` | its rocket's numbers | its test; lab `se-rj` | off |
| Aim help (`sv_aimhelp`) | `genres/shooter/aim_help.hpp`, `aim_turn.hpp`, `server/shot_help.hpp` | its hitscan weapons; `aim-bend` | lab `se-aimhelp` | off |
| Player aids granted by vote or admin | `engine/server/aids.hpp` | which aids it has | its test | none granted |
| The quick weapon (`cl_quickweapon`) | `genres/shooter/quick_weapon.hpp`, `client/held/quick_fire.hpp` | its weapon keys (`hud::KeyedWeapons`) | its test | off |
| Weapon groups (`cl_weapongroups`) | `genres/shooter/weapon_groups.hpp`, `client/held/weapon_groups.hpp` | `GameProfile::weapon_groups` | its test | off |
| Weapon preselection | `client/held/weapon_choice.hpp` | its weapon commands (`NetModule::weapon_command`) | its test | as the game |
| Midair scoring | `genres/shooter/midair.hpp` | its blast weapons | lab `se-midair` | a mode |
| Lag compensation (`sv_antilag` 1 or 2, `sv_antilag_projectiles`, `sv_antilag_max`, `sv_antilag_cover`, `cl_antilag`) | `genres/shooter/antilag.hpp` | its bodies by slot, the moment a shot names, its trace; its hitscan and, with 2 and projectiles, its missiles (`lag_place`, the rewound box; Quake III Arena: hitscan, `games/q3/server/q3_antilag.hpp`); its server's frame times, `sv_antilag_interp` | its test, on the game's own server | off |
| Other players run forward (`cl_predict_players`) | `genres/shooter/predict.hpp`, `other-moves` | its move | its test | on |
| Co-op companions | `bot/brain/companion.hpp` | its rules' buttons and exits | lab `se-coop` | in co-op |
| A view that turns freely after a teleporter (M157) | `client/window/`, `classic/teleporters.hpp` | `NetModule::pitch_limit`, when its move lets a view look less far than the window does; `NetModule::remote_teleporters` | `shooters_edge_view_turns_test` | always |
| Remixed monsters as hard as those they replace (`cr_monsters_match`, M159) | `classic/monster_might.hpp` | its monsters' health and attack tables; the sum is counted off them, never written by hand | `shooters_edge_monster_might_test`; a level with `cr_monsters <id>` | on |
| Controls recorded, played back and written as scripts (`controls_record`, `controls_play`, M186) | `engine/input/controls_*`, `engine/input/move_script.hpp`, `client/window/main_controls.cpp` | `GameModule::place_player`; on its own server `NetModule::served_player`, `NetModule::serve_player_at`; levels that open with a briefing or a scene, `NetModule::serve_past_opening` | `controls_play <file> log fast quit report=` of a recording made in it (`move-scripts` skill); lab `input-controls` | a command |
| Crouch, walk and zoom held or toggled (`cl_crouch_toggle`, `cl_walk_toggle`, `cl_zoom_toggle`, M189) | `genres/shooter/controls.hpp` (§ HOLD OR TOGGLE), `client/window/controls.hpp` (`key_footing`) | nothing where its crouch, walk and zoom are `+movedown`, `+speed` and `+zoom` and its body is in `shooter/body_boxes.hpp`; a game where nobody crouches leaves the crouch row out (`ModernParts::without`, `mouse/cl_crouch_toggle`) | `cl_crouch_toggle 1`, one tap of the crouch key; `shooter_key_toggles_test` | on |
| Hit markers: a mark, and a tick if wanted, when your shot lands (`cl_hit_markers`, `scr_hit_marker_time`, M195) | `genres/shooter/hit_marks.hpp`, `client/hud/hit_mark.hpp` | `DemoState::hits` going up when its server SAYS a shot of his landed, never a guess from blood or sounds (a server that says nothing shows none); `ClientModule::beeps_on_hit` where the game sounds a hit itself; its rulesets checked (`classic/rulesets.cpp`) | `cl_hit_markers 2` and a shot at a bot on our server; `shooters_edge_hit_mark_test`, `shooters_edge_remote_play_test` | on; Wolfenstein is a gap (its count of hits is not read yet) |
| The player you watch recorded, off a demo, a server or a TV stream (`controls_record`, `+controls_record`, M204) | `client/demos/watched_moments`, `client/module/watched_row.hpp` | `ClientModule::watched`: where he is, his commands as keys, the move over the map, the match's rules as console lines; its server's answer to a spectator (`kGeWatchedCommands`; on `kits/gen3`, `rules_watches`) | watch a demo in it, `controls_record`, then `controls_play <file> log fast quit report=`: on his path | a command; Wolfenstein: matches, not a run through its campaign |
| A way cut out of a demo and found in one by the map's items (`controls find`, `controls cut`, M209) | `client/demos/demo_controls`, `cli/controls_ways`, `classic/way_map` | the row above, and its `item`: an item's class and flags to the name its players use ("Megahealth"); a demo ending of its own, in `cli/controls_ways.cpp` | `secli controls find <demo> --start=quad --end=rocket`, its first line cut, then `controls_play <file> log fast quit report=`: `lost` false | a command; Wolfenstein: out of `.ged` recordings, the endings of its own not yet |
| Films from recordings and staged scenes (`movie_play`, FILMS in the menu, M197) | `engine/movie/`, `client/movie/`, `client/window/main_movie.cpp`, `menu/films_page.*` | `ClientModule::film_cast`: its figures with their paces and firing frames, its weapons' shots, its effects; figures of several models hand in `read` and `put`, a recorder's own view `outside`; where its players look is `player_look` (`client/demos/demo_players.hpp`), so a format that sends the body's lean or nothing of its recorder says so there, and figures of several models hand in `face`, which turns one. Who can die how: `Figure::deaths`, `limp` and `gibs`, and `ActorMoment::dead` drawn: a game whose figures are models hands in `FilmCast::pieces` (what it throws of one blown apart) and `FilmFigure::lo`, `hi`, `torn`, its bodies with marks fall limp and tear by themselves; one with a `put` of its own draws `FilmBody::death`, and what flies at `FilmShown::at` along `vel`. What one throws by hand is `FilmShot::thrown`. A figure whose face speaks: `ClientModule::face_marks` (the mouth's line, the jaw's hinge, the neck, in one frame of its model). What is shot: `Footage::flights` (each rocket's way in a recording), and its effects drawn along `Under::vel` and `what->flight`. What a player of the film walks over is taken: `FilmCast::taken`. Title pages, transitions, `movie_has`' lists and the map from above (`movie_map`; M198, M199, M206) need nothing more. | `movie_has <film>`, then `movie_sheet` of a staged scene, a demo from outside and through a player's eyes; `shooters_edge_movie_set_test` | a command |
| People and monsters whose faces act in films, and whose limbs bend or grow (M230) | `engine/face/`, `engine/ragdoll/posture.hpp`, `engine/movie/faces.hpp` | each figure's marks as a line of text (`engine/face/marks.hpp`), `Figure::face` and `Figure::limbs` in its film's cast, and `ActorMoment::face` and `limbs` drawn: `bend_body` first, then the face posed on that frame. A gap in every game until their half lands (`docs/goals/M230.md`) | `labs face --model=<figure.glb> --marks=<file>`; a film with `smiles` in a close-up | a film's words |

## Seeing

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| Weapons in other players' hands (`r_drawvweps`, `cl_novweps`) | `kits/morph/carry.hpp`, `classic/vweps.hpp`, `client/world/world_models.cpp` | its model list and weapon index; stand-ins from its pack | labs `se-vweps`, `se-vweps-fit` | on |
| Arrivals: spawn, respawn, teleport effects | `client/view/warps.hpp`, `app/effects.hpp`, `engine/render/morph.hpp`'s `MorphWarp` | its own arrival effect (Quake II's lattice of specks, never another game's fog; `FxModule::own_arrivals`); `r_warps` adds dust, and builds up whoever comes out on a dry pad once `teleport_exits` (`classic/teleporters.hpp`) tells the exits (M142) | lab `se-teleport` | the game's own |
| An item's return | `app/effects.hpp` | its item-return event. Now: Quake II (a burst of greens) | its respawn in the window | the game's own |
| A power's shell, an item's pulse (`r_powershells`, `r_itempulse`) | `games/q2/defs/q2_look.hpp` | its powers' bits | lab `se-stage` | on in Quake II, off in the first |
| Powers that change their item and their carrier (`r_powerups`, M156) | `genres/shooter/powers.hpp`, `genres/shooter/app/power_skins.hpp`, `client/world/world_draw_powers.cpp` | a row a power in `classic/power_looks.cpp` (its model's file, the kind of power, two linear colours) and its carriers' bits as `WornPower` (`games/q3/defs/q3_worn_powers.hpp`); a game that draws its own things names them on its casters (`ThingsCaster::powers`, `power`). Its own shells, pulses and power lights stand down while it is drawn. Now: every game but Wolfenstein, whose players hide | lab `se-stage`; `shooters_edge_power_looks_test` | the switch |
| Signs over players' heads (`r_player_signs`) | `genres/shooter/signs.hpp`, `client/hud/signs.hpp` | what its protocol tells of a player: who calls out, types, went quiet, cannot be hurt, waits for help (`demo_signs`, `listen_signs`). Now: every game (Quake II: calls only) | lab `se-signs` | off; always on in Quake III Arena |
| A mark over a flag's carrier (`r_carrier_mark`) | `client/hud/signs.hpp` | `ClientModule::carriers`: the effect bit, the picture, its size and height. Now: every game with a flag | lab `se-signs` | off |
| Blasts, blows and hard landings move the view (`v_jolt`) | `engine/camera/jolt.hpp`, `client/view/view_jolt.hpp`, `client/view/head_knocks.hpp` | its rules' blows and landings told (`knock_blow`, `knock_landing`), its blasts by kind; its own kick and dip left out while `view_jolt_strength()` is above 0 | `shooters_edge_view_jolt_test`; a rocket at the feet in `se-client` | 1; 0 in classic mode |
| Your own body in your eyes (`v_body`) | `engine/camera/own_body.hpp`, `client/figures/own_body.hpp` | its figure's build: eyes, neck, chin (`ClientModule::own_body`) | look down in `se-client`; `shooters_edge_own_body_test` | the switch |
| Bodies that fall limp (`v_ragdoll`) | `engine/ragdoll/`, `client/figures/fallen*.cpp` (`client/figures/fallen_meshes.hpp`: a game that draws its figures as meshes) | `ClientModule::corpse_marks`, `ClientModule::dying_acts`, `FxModule::body_sounds` ([models](models.md)) | lab `se-deaths` | the switch |
| Rooms lit by their lamps, lamps hung (`r_living`, `r_lamps`) | `kits/bsp/living.hpp`, `client/world/world_living.hpp`, `client/world/hung_lamps.hpp` | [picture](picture.md) § The rooms' light and their lamps | lab `se-client` at `--quality=10`; `shooters_edge_living_test`, `shooters_edge_lamps_test` | the switch |
| The landing dip (`v_landdip`) | `engine/camera/first_person.hpp` | its fall kick | its test | 0 in Quake |
| Gib, body and flame filters (`cl_gibfilter`, `cl_deadbodyfilter`) | `client/figures/model_filters.hpp`, `classic/app/look.hpp` | its gib bit and death frames | its test | off |
| Bodies burning in lava and slime (`r_burning`) | `client/effects/burning.hpp`, `engine/render/body_burn.hpp` | its contents codes through `bsp::cell_at` | lab `se-burn` | the switch |
| A round's hit and its hole, a blast's crater (`r_hits`, `r_decals`) | `engine/render/strike.hpp`, `client/effects/world_fx_strikes.cpp` | its shots' events, the round each stands for (`Effect::round`) | lab `se-weapon-fx` | the switches |
| Trails, energy balls, a barrel's smoke (`r_trails`) | `engine/render/strand.hpp`, `orb.hpp`, `client/effects/world_fx_trails.cpp`, `world_fx_orbs.cpp` | its missiles by kind (`Missile`) | lab `se-weapon-fx` | the switch |
| Spent cases (`r_shells`) | `engine/render/casing.hpp`, `client/effects/shells.hpp` | which gun throws which, and when (`Ejection`) | lab `se-weapon-fx`; `shooters_edge_shells_test` | the switch |
| Blood on walls and floors (`r_blood`) | `engine/detail/decals.hpp`, `hits.hpp` | its shots' events | lab `se-blood` | the switch |
| A burst body's blood (`r_blood_gibs` under `r_blood`) | `app/gib_blood.hpp`, `client/effects/world_fx_blood.cpp` | its pieces bleeding (a model's trail flag or its gib bit), or its own burst event and marks (Quake III Arena's `games/q3/client/q3_effect_meshes_kept.cpp`) | lab `se-blood` | 1 (a body's worth) |
| Crosshair, its colour, size, ten shared styles (`r_crosshair`) | `engine/hud/crosshair.hpp`, `hud/crosshair.hpp` | its own crosshair meaning (`own` in its cvars) and, for the other games, `GameAdapter::crosshairs` | `shooters_edge_menu_crosshair_test`; the preview on its page | the game's own |
| Crosshair gap, thickness, outline, and a code to share it (M190) | `engine/hud/crosshair.hpp`, `engine/hud/crosshair_code.hpp` | nothing for the shape; for the code `add_crosshair_code_command` with its palette, and `plain_colour` when it colours the crosshair itself; the rows and the preview come with the modern menu (`menu/crosshair_page.hpp`) | `crosshair_gap 6` with `r_crosshair 2`; `crosshair_code`, then that code in another game | the style's own shape. every game is connected |
| Speed, clock, frame rate, net graph (`scr_showspeed`, `scr_clock`, `scr_showfps`, `scr_netgraph`) | `engine/hud/corner_readouts.hpp`, `frame_graph.hpp`, `net_graph.hpp` | nothing | lab `se-hud` | off |
| The HUD's layout and looks (`hud_style`, `hud_` cvars) | `engine/hud/layout.hpp`, `hud/layout.hpp` | its status snapshot | lab `se-hud` | its classic bar |
| Screenshots and the gallery | `engine/capture/screenshot.hpp`, `gallery.hpp` | a key and a folder | its test; a key press in the window | on |

## The picture above quality 0

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| The quality ladder, the renderer switch, classic mode (`r_quality`, `vid_ref`, `vid_classic`) | `classic/app/look.hpp`, `classic/enhance_switches.hpp` | 0 pixel-matched first ([picture](picture.md) § The quality setting); its letter for every switch in `classic/enhance_games.cpp` | lab `ce-games`; `shooters_edge_enhance_games_test`; the game's `se-original` comparison | 10 |
| How its rooms, sky, air and models are lit | `classic/map_look.cpp` (`kMapLooks`) | a row | lab `ce-games` | above 0 |
| Better skies and real glass (M135, M140, M141) | `engine/render/`, `engine/glass/` | `ClientModule::map_sky`, `ClientModule::sky_rows`, `ClientModule::window_rows` | its windows and skies in `se-client --views` | the switch |
| Lava, slime and fog that live (M130, M131, M137, M138) | `docs/liquids.md`, `docs/rendering.md` | its contents codes and texture names in the material words (`Profile::words`) | a pool of each, lit and unlit, in `se-client` | the switches |
| Rings at every step of a wader, and a swimmer's wake (`r_wade`, M24m) | `kits/morph/feet.hpp`, `genres/shooter/footfalls.hpp`, `client/world/world_extras_steps.cpp` | nothing for morph figures; a game that draws its own figures tells their feet on its casters, and every game its own footstep sounds | labs `se-wade` and `se-client --swim=... --watch=12` | the switch |
| The chest flashlight (`r_flashlight`, M154) | `client/view/flashlight.hpp` | nothing in the shared drawing; a game that draws its own figures or meshes lets them take the moment's lights | `labs se-stage --stand=1 --walk=... --film=... --cvars="r_flashlight 1"`; `shooters_edge_flashlight_test` | auto |
| Teleporters as standing water (`r_teleports`, M143) | `client/world/`, `classic/teleporters.hpp` | its teleporters' surfaces and exits (`teleport_exits`) | lab `se-teleport` | the switch |
| No two explosions alike, each shaped by the room it goes off in (`r_explosions`, `r_explosions_bend`, M173) | `engine/render/blast_nature.hpp`, `engine/render/blast_room.hpp`; the feeling of the room and the shot's seed are shared too, in `client/effects/world_fx_room.cpp` | every blast listed in `FxScene::explosions` at exactly the place the server sent (the seed is made of it), its code in `explosion_codes`, its kind by `FxModule::blast_says`; its players in `FxScene::bodies` (`game_bodies` where it draws its own figures), its monsters AND doors in `FxScene::models`, or its blasts do not feel them. A blast drawn by a list of its own goes through the same call | `labs se-stage --game=<id> --weapon=<rocket launcher> --fire=1`, on open floor and in a corner; one demo watched twice gives the same blasts | the switch |
| What a fire burns on shades its own light: the stick, the bracket, the bowl (M196) | `kits/bsp/app/`, `client/world/world_draw_shades.cpp` | nothing for torches built into its maps, when its reader marks a painted flame as fire (the texture's `.fire`); a torch that is a model has a particle effect whose name starts with `fire`; hung lamps count by themselves | a torch on a wall in `labs se-client --views` with `r_quality 9`: a shadow that sways with the flame | with `r_living` |
| A torch's flame bends in the wind of what goes by, and its shadow with it (M174) | `client/world/passing_flames.hpp`, `kits/bsp/app/bsp_flames.hpp`, `engine/wind/passing.hpp` | nothing for figures, monsters and shots drawn as models; a game that draws its own figures and shots lists them as casters (`ThingsDrawn::casters`; what throws no shadow as `ThingsDrawn::touches`), and its blasts in `FxFrame::blows` or `ThingsDrawn::strikes` | `labs se-stage --body=... --march=320,0,0 --film=...` past a wall torch; `shooters_edge_passing_flames_test` | with `r_wind` and `r_flames`; off under `r_mirrors 2` |
| Every moving light throws the level's shadows, and how far (M175) | `client/world/`, `classic/enhance_switches.hpp` | a shot, blast or power of its own drawing is told as a `DynamicLight` with its own width (`wide_m`) | a rocket past a pillar in `se-client` | the switch |
| Rockets, blasts, shots, flashes and powers bright enough to throw long shadows of whom they pass, by `r_quality` (`r_fx_lights_bold`, M213) | `app/effects.hpp` (`kBold*`), `client/effects/world_fx_lights.cpp` (`bolden_lights`), the seats in `client/figures/figures_living.cpp` | the `group` of each light it tells (a rocket, a shot, a blast, a flash, a power): one with none is raised least; a light told off the wall's own (`of_wall`) needs nothing | a rocket past a player in `labs se-stage --game=<id> --weapon=<rocket launcher> --fire=1`, against `--cvars="r_fx_lights_bold 0"` | the switch |
| The player's own textures, with bumps, shine and glow (M152) | `classic/content/own_pictures.hpp`, `classic/content/own_maps.hpp`, `client/world/own_thing_maps.hpp` | its pictures opened through `classic/content/open.hpp`; a game that draws its own meshes says their light (`PlacedMesh::light`) | a picture put in `textures/` and seen on a wall, a model and the HUD (`docs/own-textures.md`); `shooters_edge_own_thing_maps_test` | on |
| Another game's things whole, at home and lent (M144, M145) | `docs/porting-games.md` § Remix | one function a part, played by the game itself: `ClientModule::item_turns`, `ClientModule::item_glows`, `ClientModule::q2_look_bits`, `ClientModule::told_own`, `ClientModule::told_round`, `FxModule::lends`, `FxModule::lend_things` | its home-against-borrowed test; labs `se-remix-items`, `se-remix-hits` | itself |
| Its weapon follows the lens and the sway (M48d) | `client/held/`, `engine/viewmodel/` | nothing for the shared hand; a weapon it draws itself takes the same lens and sway | lab `se-viewmodel` | the game's own |

## Menus, settings and pointers

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| One modern menu (`menu_modern`; `menu_scale`, `menu_fill`, `menu_padding`, `menu_align`, M169) | `menu/modern/` (`modern_menu.hpp`, the `*_pages.cpp`) | `games/<id>/menu/<id>_modern.cpp`, handed in as `MenuTable::modern` (`menu/modern/modern_parts.hpp`): its own rows and keys, the shared rows it does without, its own pages kept. Its look draws it (`docs/menu-modern.md` § Where it lives) | lab `se-menu`; `shooters_edge_menu_modern_test`; each page once in the window (`window-recipes` skill) | on |
| Aspect ratio, resolution and refresh rate from the display's lists, a choice asked about before it is kept (M188) | `engine/ui/screen_rows.hpp`, `engine/platform/screen_settings.hpp` | nothing: the shared video page has the rows (`games/shooters_edge/menu/screen_page.hpp`); a classic page of its own may add them by `ScreenRows::add` | lab `menu`; `ui_screen_rows_test`, `platform_screen_settings_test`; `vid_try` in the console | on |
| Its classic menus in its own look, in every game (`cr_menu`) | `menu/own_look.hpp` | `GameAdapter::menu`, `OwnLook::load`, `OwnLook::draw`, `OwnLook::lists` | lab `se-menu` | its own |
| Mouse pointers in its style (`m_pointer`, M151) | `menu/pointers.hpp` | `OwnLook::pointers`; a game whose original drew one also `OwnLook::pointer` and `GameScreen::pointer_worn` | lab `pointers`; `shooters_edge_menu_pointers_test` | 1; 0 where the original drew one |
| The loading and connecting screens (M176) | `client/window/loading_screen.hpp`, `menu/loading_page.hpp` | nothing for ours; its original's at quality 0 by `GameScreen::draw_loading`, `GameScreen::draw_joining` | lab `se-loading` | ours above 0 |
| Settings each game keeps for itself (M153) | `client/content/install_configs.cpp` (`kPerGame`) | its own settings registered in its module (`ClientModule::add_cvars`, `ClientModule::preset`), each meeting declared `same` or `own` | `shooters_edge_install_configs_test`; change one, load another game, come back | - |
| Its settings in our names, its own words kept as spellings | `docs/porting/settings.md` | its spellings, defaults and commands; `NetModule::release_defaults` | a config of the original's runs with no unknown name; the shared settings are found in the menu under one name | - |
| Its bar worn in another game (`cr_items`) | `client/module/game_screen.hpp` | `GameScreen::worn_over`, `GameScreen::draw_over`, `GameScreen::worn_art` | lab `se-remix` | its own |

## Talking

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| Place names (`loc_dist`) | `classic/locs.hpp`, `client/chat/place_names.hpp` | its loc files, else named off its items | its test; lab `se-said-places` | the game row's reach |
| Team chat's codes and canned lines (`%w`, `%b`, `tp_name_*`, `f_` triggers) | `client/chat/team_chat.hpp`, `team_point.hpp` | its weapon names by its keys | its test; lab `se-talk` | on |
| What team messages mean, for bots and people | `kits/shooterbots/team_talk.hpp` | its wording (`say_text`, `parse_say`) | its test | on |
| Whose voice is heard, and the muted players' sign (`cl_voice_from`, M192) | `genres/shooter/voice_from.hpp`, `client/chat/voices_heard.hpp`, `hud/mute_sign.hpp` | `ClientModule::team_mates` where a team is not the `team` key; its scoreboard drawing the sign for `DemoState::muted`; gaps: Quake III has no voice chat to filter, Wolfenstein hands in neither | `ignore` a player and hold the scoreboard; `shooters_edge_voices_heard_test` | everyone |
| Chat ignore lists | `engine/console/chat_ignore.hpp`, `client/chat/chat_ignore.hpp` | its chat lines, hooked into its remote path | its test | empty |
| Voice chat and `say_near` (`sv_voip`) | `engine/net/voice.hpp`, `games/q1/net/qw_talk.hpp` | its protocol ids, what a team is | its test; lab `se-lobby` | off |
| The microphone: chosen, echo-free, and hearing yourself (`voice_device`, `voice_echo`) | `engine/platform/microphone.hpp`, `engine/ui/mic_rows.hpp` | one `Microphone` followed each frame with the device and the voices' bus, `MicRows` on its audio page, `read` in place of its own capture (a game in the window of Shooter's Edge: nothing, `menu/mic_page.hpp` and `mic_frame` do it for all) | `platform_microphone_test`, `shooters_edge_menu_mic_test`, `shooters_edge_talk_gate_test`; lab `mic-test` | on |

## Fair play

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| Rulesets: `competition` and the leagues' (M175) | `classic/rulesets.cpp` (`kOurs`: the level alone is mirrored and throws shadows) | its RULESET row, its server's `sv_ruleset`, the ruleset in its player's info, its own leagues' lists (`NetModule::rulesets`; [settings](settings.md) § Rulesets). An effect of its own that shows a player, an item or a shot asks `r_mirrors`, `r_water_clear` and `r_shadows_live` first; water it draws itself mirrors nothing off the screen at `r_mirrors 2` and has no window from below at `r_water_under 0` | `rulesets competition` in the console names no unknown setting; `classic_rulesets_test`; a player behind a corner seen in no mirror and by no shadow | off |
| The speed check and its score | `genres/shooter/client.hpp`, `games/q1/net/qw_cheats.hpp`, `engine/net/guard.hpp` | its command timing | lab `se-cheats` | on |
| Fast clocks warned and kicked (`sv_speedcheck_warn`, `sv_speedcheck_kick`) | `engine/server/skew.hpp` | its command clock | its test | the game's |
| Inputs off range, off grid, floods, future views | `engine/net/guard.hpp` | its input fields' ranges. Now: engine protocol | its test; lab `se-cheats` | on |
| The map's checksums | `games/q1/net/qw_mapsum.hpp`, `kits/bsp/md4.hpp` | its checksum rule | a join on a stock server that checks maps | on |
| A flagged player named in the match report, banned by account | `engine/account/matches.hpp` | its report | its test | on trusted servers |
| Chat floods, rename limits, idle drops, IP limits | `engine/server/guards.hpp`, `names.hpp`, `idle.hpp`, `admission.hpp` | nothing | its test; lab `se-admin` | the game's |

## Watching

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| The live map (`demo_map_timers`) | `engine/overview/`, `livemap/live_map.hpp`, `kits/bsp/app/overview_floors.hpp`, `kits/morph/overview_mesh.hpp` | items and respawn times, players' colours, a demo's entities; `ClientModule::sample_recording`, which proves its players show (`client/demos/demo_players.hpp`) | lab `se-live-map`; `shooters_edge_live_map_games_test` | on TV and demos |
| Kill highlights on the seek bar | `engine/replay/highlights.hpp`, `client/demos/demo_highlights.hpp`, `demo_scan.hpp` | every player's stats in its multiview; `ClientModule::demo_power`, the power whose run is worth watching | lab `se-highlights` | on |
| A demo drawn between its frames, uneven players and rockets evened out (`demo_lerp`, M205) | `client/demos/demo_lerp.hpp`, `demo_pace.hpp` | nothing: its recording read into `DemoState` (players, entities, the eye); a picture of its own between two snapshots, as the third engine generation's games draw, keeps its own curve | lab `se-demo-smooth`; `shooters_edge_demo_pace_test` | on (not in classic mode) |
| Autotrack | `client/demos/demo_autotrack.hpp` | the same stats | its test | on in multiview |
| Action replays (`demo_replays`), a live match rewound (M146) | `engine/replay/live_view.hpp`, `moment_feed.hpp`, `action_replay.hpp` | moments from the match's state, when each began, two weights a kind, a live recording it can seek ([demos](demos.md) § Action replays and autotrack) | lab `se-replays` | on |
| Brightness set against a test picture (M193) | `engine/ui/brightness.hpp` | its Brightness row through `brightness_row` (a game on the shared menu: nothing, `games/shooters_edge/menu/brightness_row.hpp` does it for a row of `gamma`), with its renderer's tone for the look drawn now (`render::grade_through` over the table it graded with, or its own way), and a word while a look holds the setting; a game with its own pages calls `draw_brightness` | labs `menu`, `menu-gpu`; the slider moved with the picture in sight, on an HDR display too | on |
| JOIN A GAME over the whole window: the servers, their columns, the selected one's players and settings (M150) | `engine/serverlist/server_browser.hpp`, `menu/servers_page.hpp`, `menu/servers_letters.hpp`, `menu/letter_sheet.hpp` | `ServerAsks::query`, `ServerAsks::filters`, `ServerAsks::watchable`, `ServerAsks::plays`, `ServerAsks::lan_first`; `GameAdapter::hub_board` for SPACE; `OwnLook::servers` and `OwnLook::server_preview` for its letters, map pictures and mode names. Joining from another game opens the server's (`net/join_game.hpp`); a game of two programs also `NetModule::remote_multiplayer` | lab `se-browser`; `shooters_edge_join_game_test`; one live server joined | on |
| DEMOS: every recording by map, mode, players, teams and final score (M149) | `engine/replay/library.hpp`, `engine/replay/recordings_page.hpp`, `client/demos/demo_board.hpp` | what its shared state lacks: `ClientModule::demo_board`; the page in its own look: `OwnLook::letters` | labs `recordings`, `se-demos` | on |
| Demos found at home and on the net, fetched and played from the CLI (M221) | `cli/demo_finder.hpp`, `engine/replay/net_recordings.hpp` | `ClientModule::demo_sites`: the sites known to keep its recordings, and a kind of site only it has; nothing else | `secli demos find --known --game=<word>`, then `secli demos play 1 --dry-run`; `shooters_edge_cli_demos_find_test` | a command; Return to Castle Wolfenstein names no known site yet |
| Its look and its scoreboard on the hub (M148, M170, M172) | `engine/hub/`, `hub/looks.hpp`, `client/hud/hub_board.hpp` | a row in `hub/looks.hpp`, `GameAdapter::hub_board` ([online](online.md)) | labs `hub-pages`, `se-hub-cards` | on |
| The hub's radar | `engine/replay/radar.hpp`, `client/demos/demo_radar.hpp` | its multiview read | its test | on |
| Following the top player as a spectator | `games/q1/net/qw_follow.hpp` | its spectator commands | its test | a command |
| A demo as a video, captions | `engine/capture/`, `client/demos/demo_video.hpp`, `demo_caption.hpp` | its recording | lab `se-demo-video` | a command |
| The demo benchmark | `client/demos/timedemo.hpp` | its recording | lab `se-timedemo` | a command |
| What a recording says about itself, in the file or beside it (M164, M165, M166, M184) | `engine/replay/metadata.hpp`, `client/demos/demo_metadata.hpp`, `demo_facts.hpp`, `demo_beside.hpp`, `demo_embed.hpp` | `ClientModule::metadata_readers`, `ClientModule::metadata_games`, `ClientModule::metadata_words`; its server names the game in its recordings by `ServerGame::recorded_game` and `plays_recording_of` (one of `metadata_games`) and gives its statistics by `ServerGame::demo_match`; its own format carrying it by an `<id>_metadata_embed` ([demos](demos.md) § Adding a game) | `replay metadata <demo>`, `replay index <folder>`; `shooters_edge_demo_metadata_test`, `shooters_edge_demo_embed_test` | on |
| Demos found on the net: an archive's page listed and kept, a zip inside it opened, `9 vs dr` asks for the two against each other (M221a) | `engine/replay/net_recordings.hpp`, `engine/replay/library_versus.hpp` | its demos' endings: `SiteReading::endings`, and its names as plain text (`PlainName`), as DEMOS has them | `replay_net_archive_test`, `replay_library_versus_test` | on |
| Small pictures inside a `.ged`: the closing scores and the best moments, in DEMOS and on the hub (M201) | `engine/replay/pictures.hpp`, `engine/replay/picture_shelf.hpp`, `engine/hub/demo_pictures.hpp` | nothing to show them; to add them, frames drawn from its finished recording, given to `make_picture` and `put_pictures`. Now: no game adds them yet | labs `recordings` (`demos-pictures`); `replay_pictures_test`, `hub_demo_pictures_test` | shown where a file has them |
| The standard for `.ged` and `.geds` recordings: what a game puts in its own tracks is told in a page of its own beside it (M202) | `docs/ged/README.md` | its tracks (names, kinds, packing), its own words, its numbers and buttons, in words anyone can read, naming the game and nothing of ours. Now: no game has its page yet | `replay_ged_document_test` | a reader written from the page reads its recordings |
| A game's own packing of a recording (M23o, M183) | `client/demos/demo_archive.hpp`, `demo_pack.hpp` (`unwrap_recording`) | `ClientModule::packings`, when its recordings come in one ([demos](demos.md) § A game's own packing); else nothing. Now: QuakeWorld's `.mvdz`, and its `.qwz` with the player's own Qizmo | `secli demos convert final.mvd final.mvdz`; `shooters_edge_q1_mvdz_test`, `shooters_edge_q1_qwz_test` | on where there is one |
| Recordings merged and trimmed (`replay merge --trim`, M161) | `client/demos/demo_trim.hpp` | `ClientModule::demo_trim` | lab `se-replay-merge`; `shooters_edge_demo_trim_test` | a command |
| A picture of every match in a demo or a folder of them: the map's intermission view with the final scores over it (`-demopictures`, `secli demos pictures`, M167) | `client/demos/demo_pictures.hpp`, `client/content/map_still.hpp`, `menu/recorded_board.hpp`, `client/hud/board_draw.hpp` | nothing beyond what DEMOS asks: its metadata's words, a scoreboard (`ClassicBoard`, or `GameAdapter::hub_board`). Tried in every game (Return to Castle Wolfenstein: two players' `record`ings of a match on mp_beach join, `demo_view` goes between them) | `secli demos pictures <folder> --out=<dir>`; `shooters_edge_demo_pictures_test` | when run |
| A recording's own pictures: the final scores and up to three of a match's best moments inside a `.ged` or `.geds` (`secli demos pictures --embed`, `demo_pictures`, M201) | `client/demos/demo_own_pictures.hpp`, `picture_jobs.hpp`; the format `engine/replay/pictures.hpp` | nothing beyond the row above and its demos drawn as a video (`demo_video`). Tried in Quake, QuakeWorld, Quake II and Quake III Arena | `secli demos pictures <folder> --embed`, then DEMOS; `shooters_edge_demo_own_pictures_test` | on for what the window records; when run for older ones |
| Several players' demos of one match watched as one: jump to the next player (`playdemo <demo> <demo> ...`, `demo_view`, M168); a player's name clicked in DEMOS starts in his view | `client/demos/demo_together.hpp`, `client/demos/together_play.hpp`, `client/demos/demo_timeline.hpp` | nothing beyond its demo reader: whose eyes, the names, the map, and the server's time a frame or the lines and frags every player saw. A scoreboard of its own (`ClassicBoard`) lights the line `BoardView::lit` and tells each name's box in `BoardView::names`. Tried in every game (Return to Castle Wolfenstein: two players' `record`ings of a match on mp_beach join, `demo_view` goes between them) | labs `se-replay-merge`, `se-demos`; `shooters_edge_demo_together_test`, `shooters_edge_menu_demos_test` | when named, or a merged `.geds` |
| A jump in time that leaves nobody frozen, the scores at the end (M161) | `client/demos/` | a drawer of its own that keeps a figure's state forgets it when the count of jumps moves | a demo sought back and forward in `se-demos` | always |
| Watched on the hub, live and recorded (M162), and heard (M208) | `net/tv_pages.hpp`, `hub/plays.hpp` | `NetModule::tv_open`, `NetModule::tv_watch_web`; `GameAdapter::page_files` (its sounds too: the ones the client starts by itself, and the folders a live match starts as `heard`); `ServerGame::fill_status`; on our server and on a stock one | lab `hub-viewer` | on |
| The log and the scores beside the picture on the hub (M207) | `client/demos/match_told.hpp`, `web/page_panel.hpp` | nothing: the lines are `DemoState::prints` (one kept off the picture as `DemoPrint::quiet` is told too) and the scores `ClientModule::demo_board` | `shooters_edge_match_told_test`; a demo's page on the hub, its Log and Scores tabs | on |
| Auto tracking by a button and a player followed by his name, on the hub (M232) | `engine/hub/follow.hpp`, `engine/web/follow.hpp` | its watching viewer each frame: `page_auto_track`, `page_following`, and `page_follow` answered; its board on the hub names its players already | `hub_follow_test`, `web_follow_test` | all five: one viewer answers for every game (`client/demos/demo_follow.hpp`); a game's own half is its `live_eye` and `demo_follow` |
| Its upscaled files under the names other clients read, and all of them in one pack for a friend (M200) | `classic/enhance/layout.hpp`, `enhance/share.hpp` | nothing: its content row; a kind of picture the older clients look for under another name goes in `layout.hpp`, and what to tell whoever gets the pack in `share_words` | `secli upscale <game> --out=up.pak`, loaded in the client people play it with; `classic_enhance_layout_test`, `shooters_edge_enhance_share_test` | a command |
| Sharper graphics on the hub (M185) | `hub/enhancer.hpp`, `hub/fine.hpp`, `hub/finer.hpp`, `web/finer_look.hpp` | its pictures through the shared readers; its own drawing takes the finer ones as they come | lab `hub-viewer` with the hub's cache filled; `shooters_edge_hub_finer_test` | on |
| Its files locked, and a visitor's own copy (M203) | `engine/hub/lock.hpp`, `engine/hub/files_page.hpp`, `engine/web/own_files.hpp` | the lock: nothing; `HubGame::own_folders`; `FileStore::own_walk` in its page; a new game hands in nothing more: the folders come from its content row and its look (`hub/plays.cpp`), the walk from its `page_files` rows, whose `match` names the folders its items, weapons and sounds lie in | the hub's `/files`, then a page with `hub_download 2` | every game |
| The crosshair, the quality and classic graphics picked on the hub's Settings page (M211) | `client/window/page_look.hpp`, `client/window/page_settings.hpp`, `client/tv/watched_player.hpp` | nothing: its own bar takes the crosshair given to `draw_recorded`, its world reads `Picture::classic` | `shooters_edge_page_look_test`, `shooters_edge_watched_player_test`; a demo's page with each setting | the dot; quality 9 |
| The hub's settings seen in the game: the preview beside them, each HUD and crosshair by its picture (M226) | `client/tv/still_scene.hpp` (the spot and the player who stands there), `hub/setting_pictures.hpp`, `web/preview.hpp` | a row of `kStillPlaces`; `ClientModule::still_player`: its numbers, weapon and bar. None: its map and the crosshair alone (Wolfenstein's gap) | `shooters_edge_still_scene_test`; the Settings page at `?game=<id>&map=<map>` | on |
| Playing in the browser: settings, bots and ready by a button, its own scoreboard (M171, M179) | `hub/settings.hpp`, `client/window/page_settings.hpp`, `client/hud/page_letters.hpp`, `client/tv/watched_player.hpp` | its settings' names in the page's list, its bots' command, its letters | lab `hub-viewer`; `shooters_edge_page_settings_test`, `shooters_edge_watched_player_test` | on |

## Servers, services and files

| Feature | Shared | A game connects it by | See that it works | Default |
| --- | --- | --- | --- | --- |
| Its master servers, shared by every program (M155) | `net/shared_masters.hpp` | `ServerAsks::shipped` (a table in its `defs/`), `ServerAsks::install_masters`, `ServerAsks::master_port` | lab `server-browser`; `shooters_edge_shared_masters_test` | on |
| Maps from the web's map sites, in the server's version (`cl_map_sources`, M181) | `net/download_cvars.cpp` | `ClientModule::map_version`, and a server's refusal of the map read by its client. Now: QuakeWorld | a join on a server that hands out no map | on |
| Its own data folder (`fs_data`, `fs_data_game`) | `client/content/data_folders.hpp` | nothing: `Profile::id` names it | `shooters_edge_data_folders_test` | the library |
| Found on a player's disk by what its files hold, each pack checked, and added (`secli games find`, `games add`, M217) | `classic/content/find_games.hpp`, `classic/content/known_packs.hpp`, `cli/games.cpp` | its rows in `known_packs.cpp`: the released packs by SHA-256, and the parts with their maps. Now: every game | `secli games find <folder>`; `classic_content_find_games_test`, `shooters_edge_cli_games_test` | - |
| Everything written for it kept in `se/` inside the player's own folder, which starts on its own when copied (M177) | `classic/content/game_homes.hpp`, `client/content/game_home_setup.hpp` | passing each folder its module writes in through `content::kept_path` (its server's logs, bans, recordings). Now: every game | `shooters_edge_game_homes_test`, `rtcw_dedicated_test` | on, for a folder outside the data folder |
| Discord presence, a stream, a demo saved as video (M23) | `client/window/discord_presence.hpp`, `client/window/window_stream.hpp`, `client/demos/video_save.hpp` | nothing; its map and mode names are read off its profile | lab `discord`; `shooters_edge_window_stream_test`, `shooters_edge_video_save_test` | off |
| Its server's facts for lists, reports and accounts | `engine/server/`, `docs/servers.md` | `GameModule::match_phase`, `GameModule::lobby_team`, `ServerGame::fill_status` | lab `se-dedicated` | on |
| Servers found over every game and joined from the CLI (M220) | `engine/cli/game/server_finder.hpp`, `engine/serverlist/server_browser.hpp` | `Spec::browser_game`: the filters, words, `has_map` and `needs` its window gives its page; the password in `join_words` and `spectate_words` | `secli servers filters --game=<word>`; `secli servers find` with a local server; `gamecli_servers_test`, `shooters_edge_cli_servers_test` | every game in the build: one function fills the page and the command (`net/game_browse.hpp`, `browse_game`); Return to Castle Wolfenstein's not tried |
| A player's config looked at, traced, tried and changed from the CLI (M212) | `engine/cli/game/config_ask.hpp`, `engine/console/report.hpp` | its word for `--game` (`Spec::game_words`), and its server's rules made with no map (`GameModule::manual` or `make_rules`) for their real defaults; a mode that holds a setting does it by `Cvars::lock`, which the trace then names. Now: every game | `secli settings trace fov`, `secli config list`, `secli settings trace timelimit --side=server`, each with `--game=<its word>`; `shooters_edge_settings_report_test` | on |
| The standalone bots play it | `bot/`, `docs/sebot.md` | its module `bot/<id>/` and its [`BotModule`](hooks.md) | `sebot connect --game=<id>` | - |

## Nothing to connect: look, and tick it off

These reach a game by themselves once the steps before them are done. Open each once in the new game.

- The player's agent's skill (`secli install-skills`, M210, M222): one skill with a file for each topic. A
  topic that says what each game does gets the new game's line. To see it: `secli install-skills
  --path=<an empty folder>`.
- The hosting guide for a player's agent (`games/shooters_edge/cli/skills/hosting/`, M216): a new game's words, port,
  play table and TV line go in. To see it: an agent with only the skill, asked to host the game.
- A server, TV, proxy, forwarder or hub kept running by the system (`secli service add`, M216a): any
  program beside the CLI. To see it: `secli service add try --dry-run -- <program>`.
- An agent reports a bug to the engine's GitHub (`secli bug find`, `secli bug report`, M235): the game is
  named by its id in the report. To see it without sending: `secli bug report "try" --what=try
  --expected=try --game=<id>` shows the whole text and stops there.
- The console shows the work going on in the background, and finds a name by any part of it (M180).
- Theatre and full screen on the hub's pages (M179).
- The hub's own sliders, checkboxes and dropdowns (M226); a game's choices picked by their pictures
  come with its rows (`HubSpec::setting_pictures`). The game standing beside the settings as they
  change: `HubSpec::preview_map`, `preview_files` (what it draws, so a visitor does not wait for a whole match's files) and a viewer that knows `--preview` (`docs/hub.md`).
- The hub sends a page the files its browser lacks in a few paks, never one by one (M218).
- A demo taken while it was recorded gives way to the whole, and a server that never answers is named in the log (M233): a game hands in nothing.
- The hub's buttons on the picture, in the play bar's row and shown with it, for every game that draws
  the engine's play bar (M219).
- A live match reaches the page through the hub's own port, on http and https alike (M223).
- Search in the menu's settings (M187): its rows are found by the settings they write and by the
  console synonyms it registers. A name its players know that is no synonym goes in
  `menu/modern/old_names.cpp`. To see it: Settings, Search, type `gamma`.
- The rocket, rail and nail looks (M158) and natural slime, flashlight and lamps (M160): fixes in the
  shared drawing, seen in the rows above.
- The pointer hides with the play bar (M161).
- Joining through the near and far proxies (M224): the hops carry any game's packets, up to the
  largest. To see it: several players join a server through `seproxy near` and `seproxy far`.
- Quake II's capture the flag (M147): one game's own mode. A game with flags has its own rows above
  (the mark over a carrier, the signs).
- The games' folder under `games/shooters_edge/games/` (M163): where the module is put.

## Gaps (rows a game lacks today)

- Quake: footsteps (it ships no step sounds; remix carries them).
- Quake II: an item's return as an event in its recordings.
- Return to Castle Wolfenstein: its powers' looks (left out on purpose: its players hide).
- Every game: maps from the web outside QuakeWorld (M181).
