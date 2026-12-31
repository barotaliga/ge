# Quake III Arena ledger: the client's game and the menus

Reference: repository niclaslindstedt/quake3, commit 7509b2878e4a1d4d3c876d75b6cb4f3c313e6333, read 2026-12-04. Our tree: origin/main at 04f53848c.

This is the half a player looks at and listens to: what the client's game shows and sounds (the HUD, the scoreboard, events and their effects, weapons' effects, figures, marks, the announcer, its console commands and `cg_` settings, the server commands it understands) and the original game's menus (every page and every row, and the single-player game the menus keep). The network client, the renderer, the server and the rules are other readers' halves.

Only the base game is listed. What the same source builds only for Team Arena (its HUD scripts, voice chats, extra weapons, items, game types, their events and settings) is left out; a base-game name that does nothing without Team Arena's code is listed and graded `not-taken`.

A row's status is `done` (ours does the same for a player; the file is named), `missing` (ours lacks it or differs where a player would notice; the note starts with its rank, 1 noticed at once, 2 sometimes, 3 rare or cosmetic; "verify:" marks what reading our code could not settle), or `not-taken` (it has no meaning in our program, or a doc of ours decides it).

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-04, against main `46493c8f7`: 434 (39 at rank 1, 148 at rank 2, 247 at rank 3; 30 of the rank 1 rows are the death lines, one cause).

## Client-game settings

Every setting the client's game registers, with its default. `ours` names where the setting is registered while Quake III Arena is the game loaded.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.cg_ignore | `cg_ignore 0` | a developer's scratch value nothing a player sees reads | not-taken | our design: no meaning in our program (nothing reads it in the original either) |
| cvar.cg_autoswitch | `cg_autoswitch 1` | a weapon picked up is taken in hand at once (never the machinegun) | done | a weapon picked up is taken in hand while it is on, never the machinegun (`q3_hand_look`; games/shooters_edge/games/q3/defs/q3_hand.cpp, tests/classic_q3_hand_test.cpp; read by the join in games/q3/net/q3_remote.cpp) |
| cvar.cg_drawgun | `cg_drawGun 1` | whether the held weapon is drawn (0 none; 2 and 3 set it left or centred) | done | the game's spelling of the shared `r_viewmodel` (`games/q3/client/q3_cvars_names.cpp`), read in `q3_things.cpp`: 0 hides the weapon, its barrel and flash, and a bolt starts 8 under the eye; any other value draws it (the left and centred places of 2 and 3 are a later client's) |
| cvar.cg_zoomfov | `cg_zoomfov 22.5` | the field of view while the zoom key is held | done | `cg_zoomfov` (22.5, 1..160) is the lens `+zoom` narrows to in this game (the controls' `zoom_lens`; every other game keeps 35) |
| cvar.cg_fov | `cg_fov 90` | the field of view, 1 to 160; a server's fixed-FOV flag holds it at 90 | done | `cg_fov` is the game's spelling of our `fov` (q3_cvars.cpp's spellings); a server's `dmflags` 16 and the match's end hold the lens at 90 (`Q3GameScreen::demo_fov_y`) |
| cvar.cg_viewsize | `cg_viewsize 100` | the share of the screen the view takes, 30 to 100, the rest tiled | done | row M87, M119: the spelling of this game's own `viewsize` (`games/q3/client/q3_cvars_screen.cpp`), stepped by the shared sizeup and sizedown; the other games' `viewsize` stays their HUD parts |
| cvar.cg_stereoseparation | `cg_stereoSeparation 0.4` | the distance between the two eyes of a stereo (3D glasses) picture | not-taken | our design: no stereo picture; one view is drawn |
| cvar.cg_shadows | `cg_shadows 1` | the shadow under a figure: 0 none, 1 a blob, 2 and 3 the renderer's own | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_effect_meshes.cpp`: 0 none, 1 the blob; 2 the body's own shape (`kits/bsp/app/cast_shadows.hpp`, what casts in `q3_things.cpp`), built from the source, its frame not yet laid beside the original's (M77el); 3 none |
| cvar.cg_gibs | `cg_gibs 1` | every piece of a body that bursts (0: the skull or brain alone) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_draw2d | `cg_draw2D 1` | whether anything is drawn over the view | done | the game's spelling of the shared `scr_draw2d` (its 1 our 2; `games/q3/client/q3_cvars_names.cpp`), read by `q3_game_screen.cpp` |
| cvar.cg_drawstatus | `cg_drawStatus 1` | whether the status bar is drawn | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawtimer | `cg_drawTimer 0` | the match clock at the upper right | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawfps | `cg_drawFPS 0` | the frame rate at the upper right | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawsnapshot | `cg_drawSnapshot 0` | a line with the snapshot's time, its number and the server commands' count | done | `cg_drawSnapshot 1` prints `time:<server time> snap:<message> cmd:<commands read>` at the upper right above the frame rate (games/shooters_edge/games/q3/hud/q3_hud.cpp `upper_right`, tests/shooters_edge_q3_hud_test.cpp) |
| cvar.cg_draw3dicons | `cg_draw3dIcons 1` | the status bar's figures as turning models (0: flat icons) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawicons | `cg_drawIcons 1` | whether the HUD's icons are drawn at all | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawammowarning | `cg_drawAmmoWarning 1` | the words when ammunition runs low or out | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawattacker | `cg_drawAttacker 1` | the head and name of whoever last hurt the player | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawcrosshair | `cg_drawCrosshair 4` | the crosshair's picture, 0 none, then one of ten | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_drawcrosshairnames | `cg_drawCrosshairNames 1` | the name of the player under the crosshair | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_crosshair_name.cpp` |
| cvar.cg_drawrewards | `cg_drawRewards 1` | a reward's medals above the middle | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_crosshairsize | `cg_crosshairSize 24` | the crosshair's side on the 640 by 480 field | done | the spelling of the shared `crosshair_size` at 24 a unit (`games/q3/client/q3_cvars_names.cpp`), drawn by `q3_game_screen.cpp` |
| cvar.cg_crosshairhealth | `cg_crosshairHealth 1` | the crosshair coloured by health | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_crosshairx | `cg_crosshairX 0` | the crosshair moved right of the middle | done | the spelling of the shared `crosshair_x` (field units) |
| cvar.cg_crosshairy | `cg_crosshairY 0` | the crosshair moved below the middle | done | the spelling of the shared `crosshair_y` (field units) |
| cvar.cg_brasstime | `cg_brassTime 2500` | how long a spent shell lies, in milliseconds (0: none thrown) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_effect_meshes.cpp` |
| cvar.cg_simpleitems | `cg_simpleItems 0` | items drawn as flat pictures in place of their models | done | `cg_simpleItems` in `q3_cvars.cpp` (`Q3FxSwitches::simple_items`): `q3_things.cpp` draws an item as its icon, 14 units to a side, facing the eye |
| cvar.cg_marks | `cg_marks 1` | whether shots leave marks on walls | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_effect_meshes.cpp`: off hides the marks made and the blob, and stamps none |
| cvar.cg_lagometer | `cg_lagometer 1` | the connection's graph at the lower right | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_railtrailtime | `cg_railTrailTime 400` | how long a rail's line stays, in milliseconds | done | `cg_railTrailTime` (400) is how long the rail's line lives (`Q3PlaySwitches`, games/q3/client/q3_cvars.cpp; q3_effects.cpp; tests/shooters_edge_q3_effects_test.cpp) |
| cvar.cg_gunx | `cg_gunX 0` | the held weapon moved forward (cheat) | done | a cheat spelling of the shared `r_viewmodel_z` (`games/q3/client/q3_cvars_names.cpp`), along the view |
| cvar.cg_guny | `cg_gunY 0` | the held weapon moved sideways (cheat) | done | a cheat spelling of `r_viewmodel_x` turned round: to the left |
| cvar.cg_gunz | `cg_gunZ 0` | the held weapon moved up (cheat) | done | a cheat spelling of `r_viewmodel_y` |
| cvar.cg_centertime | `cg_centertime 3` | how long a centred message stays, seconds | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_runpitch | `cg_runpitch 0.002` | the view pitched by the speed forward | done | `cg_runpitch`, the view's run tilt (`q3_view_motion`, games/q3/defs/q3_view.cpp; bound in q3_cvars.cpp `add_q3_view_cvars`) |
| cvar.cg_runroll | `cg_runroll 0.005` | the view rolled by the speed sideways | done | as `cg_runpitch` |
| cvar.cg_bobup | `cg_bobup 0.005` | the eye lifted by each stride | done | `cg_bobup` (starts at 0; no cheat here), the stride's lift, at most 6 units (games/q3/defs/q3_view.cpp) |
| cvar.cg_bobpitch | `cg_bobpitch 0.002` | the view pitched by each stride | done | as `cg_bobup`, tripled crouched |
| cvar.cg_bobroll | `cg_bobroll 0.002` | the view rolled by each stride | done | as `cg_bobup`, its side flipped each stride |
| cvar.cg_swingspeed | `cg_swingSpeed 0.3` | how fast a figure's torso and legs turn after its view (cheat) | done | `cg_swingSpeed` (q3_cvars.cpp) sets `Q3FigureInput::swing_rate`, the torso's and legs' yaw trails in `q3_pose_figure` |
| cvar.cg_animspeed | `cg_animspeed 1` | 0 freezes every figure's animation (cheat) | done | `cg_animspeed 0` holds every figure on frame 0 (`Q3FigureInput::still`) |
| cvar.cg_debuganim | `cg_debuganim 0` | prints each animation a figure starts (cheat) | done | `cg_debugAnim` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`, said by `add_figure` in `games/q3/client/q3_things.cpp` (`q3_things_said`) |
| cvar.cg_debugposition | `cg_debugposition 0` | prints figures' positions (cheat) | done | `cg_debugPosition` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`, said by `add_figure` in `games/q3/client/q3_things.cpp` (`q3_things_said`) |
| cvar.cg_debugevents | `cg_debugevents 0` | prints every event by name as it is played (cheat) | done | every event played prints `entity <n> event <n> <name>` (`event_line` in `games/shooters_edge/games/q3/client/q3_demo_play.cpp`) |
| cvar.cg_errordecay | `cg_errordecay 100` | milliseconds over which a prediction error is glided away | done | `games/shooters_edge/client/join/gen3_join_cvars.cpp`; the glide in a straight line over it, a miss inside one adding to what is left (`games/shooters_edge/games/q3/net/q3_predict.cpp`) |
| cvar.cg_nopredict | `cg_nopredict 0` | the player drawn as the server last had it, no run ahead | done | `games/shooters_edge/client/join/gen3_join_cvars.cpp`, read each frame by `games/shooters_edge/games/q3/net/q3_remote.cpp` (`Q3Predict::off`) |
| cvar.cg_noplayeranims | `cg_noplayeranims 0` | every figure held on one frame (cheat) | done | `cg_noplayeranims 1` holds every figure on frame 0 (`Q3FigureInput::still`) |
| cvar.cg_showmiss | `cg_showmiss 0` | prints prediction misses | done | a miss prints `Run ahead missed by <units>`, a put `Run ahead: put somewhere new` (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cvar.cg_footsteps | `cg_footsteps 1` | whether footsteps are heard (cheat) | done | `cg_footsteps` (1, a cheat): 0 drops the steps, splashes, wading and strokes (q3_demo_play.cpp `take_event`) |
| cvar.cg_tracerchance | `cg_tracerchance 0.4` | the share of machinegun bullets drawn with a tracer (cheat) | done | `cg_tracerChance` (cheat) in `q3_cvars.cpp`, read by `q3_effects.cpp`'s `tracer` |
| cvar.cg_tracerwidth | `cg_tracerwidth 1` | a tracer's width (cheat) | done | `cg_tracerWidth` (cheat): the strip's half width (`q3_effect_meshes.cpp`) |
| cvar.cg_tracerlength | `cg_tracerlength 100` | a tracer's length (cheat) | done | `cg_tracerLength` (cheat): the streak's length |
| cvar.cg_thirdpersonrange | `cg_thirdPersonRange 40` | how far behind the figure the third-person eye sits (cheat) | done | `add_q3_config_names` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`: a cheat synonym of `cam_dist`, 40 in this game |
| cvar.cg_thirdpersonangle | `cg_thirdPersonAngle 0` | the third-person eye turned round the figure (cheat) | done | `add_q3_config_names` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`: a cheat synonym of `cam_chase_angle`, turned the other way |
| cvar.cg_thirdperson | `cg_thirdPerson 0` | the player seen from behind | done | `add_q3_config_names` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`: a synonym of `cam_chase`, no cheat in this game |
| cvar.cg_teamchattime | `cg_teamChatTime 3000` | how long a team chat line stays in the lower left box | done | games/shooters_edge/games/q3/client/q3_cvars.cpp |
| cvar.cg_teamchatheight | `cg_teamChatHeight 0` | how many team chat lines the box holds (0: no box) | done | games/shooters_edge/games/q3/client/q3_cvars.cpp |
| cvar.cg_forcemodel | `cg_forceModel 0` | everyone drawn as the player's own figure | done | games/shooters_edge/games/q3/client/q3_cvars.cpp, q3_demo_play.cpp (`wear_figures`; the watched player's figure stands for the viewer's own `model`) |
| cvar.cg_predictitems | `cg_predictItems 1` | a pickup shown and heard before the server confirms it; told to the server | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, read each frame by `q3_remote.cpp` (`Q3Predict::items`) |
| cvar.cg_deferplayers | `cg_deferPlayers 1` | a newcomer's figure loaded at the next death or scoreboard, a stand-in until then | not-taken | our design: our loader reads a newcomer's figure without a stall, so nothing is put off (Niclas 12-10) |
| cvar.cg_drawteamoverlay | `cg_drawTeamOverlay 0` | the team's list of names, health, armour and places: 1 upper right, 2 lower right, 3 lower left | done | games/shooters_edge/games/q3/client/q3_cvars.cpp |
| cvar.teamoverlay | `teamoverlay 0` | tells the server to send team mates' health and places (set by the overlay's setting) | done | games/shooters_edge/games/q3/client/q3_net_cvars.cpp, games/q3/net/q3_remote.cpp (set from `cg_drawTeamOverlay`) |
| cvar.cg_stats | `cg_stats 0` | prints each frame's number and how far it was drawn between snapshots | done | each drawn frame prints `Frame <n> drawn <share> of the way` (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cvar.cg_drawfriend | `cg_drawFriend 1` | a mark over team mates' heads | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.cg_teamchatsonly | `cg_teamChatsOnly 0` | chat lines from everyone are dropped, only the team's shown | done | `cg_teamChatsOnly` (0): 1 drops every `chat` line, the team's `tchat` still printed (q3_demo_play.cpp) |
| cvar.cg_novoicechats | `cg_noVoiceChats 0` | voice chats not played (Team Arena's voices; the base game has none) | not-taken | our design: no meaning in our program: inert in the base game too (only Team Arena's code plays voice chats) |
| cvar.cg_novoicetext | `cg_noVoiceText 0` | voice chats' text not printed (Team Arena's) | not-taken | our design: as `cg_noVoiceChats` |
| cvar.com_buildscript | `com_buildScript 0` | a release build's switch: load every file and fail on a missing one | not-taken | our design: no meaning in our program (a 1999 build step) |
| cvar.cl_paused | `cl_paused 0` | read-only: the game is paused (the menu is up in a local game); hides the scoreboard | done | read by `q3_game_screen.cpp`: no board while it is 1 (set by `menupause`) |
| cvar.com_blood | `com_blood 1` | blood where a body is struck and the pieces of one that bursts | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `classic/app/q3_fx_switches.hpp` |
| cvar.g_synchronousclients | `g_synchronousClients 0` | read from the server: moves are run on the server's clock, so nothing is run ahead | done | read from the system info; on, the player is drawn as sent, never run ahead (`Q3Remote::synchronous`) |
| cvar.cg_cameraorbit | `cg_cameraOrbit 0` | the third-person eye circles the figure at this many degrees a step (cheat) | done | `add_q3_orbit` and `q3_orbit_step` in `games/shooters_edge/games/q3/client/q3_cvars.cpp` (stepped by `Q3GameScreen::draw_recorded`) |
| cvar.cg_cameraorbitdelay | `cg_cameraOrbitDelay 50` | milliseconds between the circling eye's steps | done | `add_q3_orbit` and `q3_orbit_step` in `games/shooters_edge/games/q3/client/q3_cvars.cpp` (stepped by `Q3GameScreen::draw_recorded`) |
| cvar.cg_timescalefadeend | `cg_timescaleFadeEnd 1` | the game speed a fade ends at | done | `cg_timescaleFadeEnd` in q3_cvars.cpp; read by `fade_timescale` (q3_remote.cpp) |
| cvar.cg_timescalefadespeed | `cg_timescaleFadeSpeed 0` | how fast the game speed fades to its end | done | `cg_timescaleFadeSpeed`: `q3_timescale_fade` moves the speed by game time; `hostline timescale` tells the window's own server every 50 ms and on arriving (another's server is not the player's to change) |
| cvar.timescale | `timescale 1` | the game's speed (the client game moves it during a fade) | done | the fade moves the game speed of the server the window runs (`hostline timescale`); the window's own `timescale` is the client ledger's row |
| cvar.cg_scoreplums | `cg_scorePlums 1` | the score that rises over a kill; told to the server | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_effect_meshes.cpp`; sent in the user info |
| cvar.cg_smoothclients | `cg_smoothClients 0` | other players drawn ahead along their speed between snapshots; told to the server | done | `cg_smoothClients` (userinfo) sets `scene.runs_on`: a player sent moving on (LinearStop) stands at its start unless on; on, `q3_view_late` runs it on past the last snapshot (`q3_scene_run_on`) |
| cvar.com_cameramode | `com_cameraMode 0` | a scripted camera's switch (cheat; unused by the base game) | not-taken | our design: no meaning in our program (the scripted camera was never shipped) |
| cvar.pmove_fixed | `pmove_fixed 0` | read from the server: moves run in fixed steps | done | `games/shooters_edge/games/q3/net/q3_remote.cpp`, `q3_predict.hpp` (`fixed_msec`) |
| cvar.pmove_msec | `pmove_msec 8` | the fixed step's length, held between 8 and 33 | done | `games/shooters_edge/games/q3/net/q3_remote.cpp`, `q3_predict.hpp` |
| cvar.cg_notaunt | `cg_noTaunt 0` | taunting voice chats dropped (Team Arena's) | not-taken | our design: as `cg_noVoiceChats` |
| cvar.cg_noprojectiletrail | `cg_noProjectileTrail 0` | no smoke behind rockets and grenades | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `q3_effect_meshes.cpp` |
| cvar.ui_smallfont | `ui_smallFont 0.25` | Team Arena's HUD letter size | not-taken | our design: no meaning in our program: read only by Team Arena's HUD, inert in the base game |
| cvar.ui_bigfont | `ui_bigFont 0.4` | Team Arena's HUD letter size | not-taken | our design: as `ui_smallFont` |
| cvar.cg_oldrail | `cg_oldRail 1` | 1: a rail is its core alone; 0: rings wound round it in the second colour | done | `cg_oldRail` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`; 0 winds the rings (`q3_rail_rings`, `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`) |
| cvar.cg_oldrocket | `cg_oldRocket 1` | 0 adds a sprite animation to a rocket's burst | done | `cg_oldRocket` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`; 0 plays the film `explode1` over a rocket's burst (`q3_rocket_film`, `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`) |
| cvar.cg_oldplasma | `cg_oldPlasma 1` | 0 adds sparks behind a plasma ball | done | `cg_oldPlasma` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`; 0 throws the sparks (`q3_plasma_spark`, `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`) |
| cvar.cg_truelightning | `cg_trueLightning 0.0` | how far the player's own lightning bolt follows the crosshair, 0 the server's aim to 1 the view's | done | `q3_scene_true_bolt` turns the own bolt from the server's aim toward the view by the setting, after the run ahead (`q3_remote.cpp`) |
| cvar.model | `model sarge` | the player's figure and skin, told to the server | done | `games/shooters_edge/client/window/settings.cpp`, `games/shooters_edge/games/q3/menu/q3_figures.cpp` |
| cvar.headmodel | `headmodel sarge` | the head worn, told to the server | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, told to the server; the figure's own head when empty |
| cvar.team_model | `team_model james` | the figure worn in a team game | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, told to the server |
| cvar.team_headmodel | `team_headmodel *james` | the head worn in a team game | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, told to the server |

## The menus' own settings


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.ui_ffa_fraglimit | `ui_ffa_fraglimit 20` | the frag limit GAME SERVER offers for a free for all | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_ffa_timelimit | `ui_ffa_timelimit 0` | its time limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_tourney_fraglimit | `ui_tourney_fraglimit 0` | a tournament's frag limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_tourney_timelimit | `ui_tourney_timelimit 15` | its time limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_team_fraglimit | `ui_team_fraglimit 0` | a team game's frag limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_team_timelimit | `ui_team_timelimit 20` | its time limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_team_friendly | `ui_team_friendly 1` | its friendly fire | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_ctf_capturelimit | `ui_ctf_capturelimit 8` | a flag game's capture limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_ctf_timelimit | `ui_ctf_timelimit 30` | its time limit | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.ui_ctf_friendly | `ui_ctf_friendly 0` | its friendly fire | done | kept per game type by GAME SERVER (`keep_limits` in games/q3/menu/q3_pages.cpp; registered in q3_cvars.cpp) |
| cvar.g_arenasfile | `g_arenasFile ""` | another file of arenas to read (set at start only) | done | the menus read the server's `g_arenasFile` in place of scripts/arenas.txt, then the arena files (`read_q3_arenas`, games/q3/menu/q3_arenas.cpp; CHOOSE LEVEL, the postgame) |
| cvar.g_botsfile | `g_botsFile ""` | another file of bots to read (set at start only) | done | the menus read it: `q3_bot_names(files, g_botsfile)` in `q3_pages.cpp` (ADD BOTS, SELECT BOT) |
| cvar.g_spscores | `g_spScores1` to `g_spScores5` `""` | the ladder's best places a skill | done | archived text settings of the window (`games/q3/client/q3_cvars.cpp`), kept by the end page (see `sp.scores`) |
| cvar.g_spawards | `g_spAwards ""` | the awards counted | done | an archived text setting of the window (`games/q3/client/q3_cvars.cpp`), counted on by the end page (see `sp.awards`) |
| cvar.g_spvideos | `g_spVideos ""` | the films seen | done | see `sp.videos` |
| cvar.g_spskill | `g_spSkill 2` | the ladder's skill | done | see `sp.skill` |
| cvar.ui_spselection | `ui_spSelection ""` | the arena picked | done | see `sp.selection` |
| cvar.ui_browsermaster | `ui_browserMaster 0` | the browser's list: local, internet, favourites | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| cvar.ui_browsergametype | `ui_browserGameType 0` | the browser's game type filter | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| cvar.ui_browsersortkey | `ui_browserSortKey 4` | the browser's order (4: by ping) | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| cvar.ui_browsershowfull | `ui_browserShowFull 1` | full servers shown | done | the game's spelling of `sb_hidefull`, the other way round (q3_cvars.cpp `add_q3_config_names`; tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.ui_browsershowempty | `ui_browserShowEmpty 1` | empty servers shown | done | the game's spelling of `sb_hideempty`, the other way round (as `ui_browserShowFull`) |
| cvar.server1-16 | `server1` to `server16` `""` | the favourite servers' addresses | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| cvar.ui_cdkeychecked | `ui_cdkeychecked` | whether the CD key was asked for at the first start | not-taken | our design: no CD key |
| cvar.color1 | `color1` | the player's first colour (a rail's core), set by PLAYER SETTINGS' Effects | done | games/shooters_edge/games/q3/client/q3_cvars.cpp, sent by games/q3/net/q3_remote.cpp |
| cvar.handicap | `handicap 100` | the player's handicap, set by PLAYER SETTINGS | done | games/shooters_edge/games/q3/client/q3_cvars.cpp, sent by games/q3/net/q3_remote.cpp; the menu row in games/q3/menu/q3_pages.cpp |

## Client-game console commands

The words the client's game answers itself, then the words it only registers for completion and sends on to the server.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| cmd.testgun | `testgun <model>` | a model drawn as the held weapon, to place it | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.testmodel | `testmodel <model> [skin]` | a model stood before the eye | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.nextframe | `nextframe` | the test model's next frame, printed | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.prevframe | `prevframe` | the test model's frame before | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.nextskin | `nextskin` | the test model's next skin | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.prevskin | `prevskin` | the test model's skin before | not-taken | our design: the shared models lab and weapon-stage lab place and turn models (Niclas 12-10) |
| cmd.viewpos | `viewpos` | prints the map, the eye's place and the yaw: `(x y z) : yaw` | done | `games/shooters_edge/client/chat/place_seen.cpp` (the same meaning in our words) |
| cmd.+scores | `+scores` / `-scores` | the scoreboard while held; asks the server for scores when the last are two seconds old | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: `+scores` runs our `+showscores`; the screen asks a joined server for its scores every two seconds (`games/shooters_edge/games/q3/client/q3_game_screen.cpp`) |
| cmd.+zoom | `+zoom` / `-zoom` | the view narrowed to `cg_zoomfov` over 150 ms while held | done | `genres/shooter/controls.cpp` (the lens and the slower mouse), the 150 ms ease `games/shooters_edge/games/q3/client/q3_game_screen.cpp` (`q3_zoom_lens`; the mouse slows at once, and a new `fov` typed eases too) |
| cmd.sizeup | `sizeup` | the view ten larger | done | `sizeup` steps `cg_viewsize` up by ten, held to 100, in place of the other games' status-bar size while Quake III Arena is loaded (games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| cmd.sizedown | `sizedown` | the view ten smaller | done | `sizedown` ten smaller, held to 30 (as `sizeup`) |
| cmd.weapnext | `weapnext` | the next weapon owned that has ammunition (never the gauntlet by cycling) | done | `weapnext` is impulse 10, the next weapon carried with rounds, round past the gauntlet (`q3_hand_step`; games/shooters_edge/games/q3/defs/q3_hand.cpp, tests/classic_q3_hand_test.cpp) |
| cmd.weapprev | `weapprev` | the weapon before, the same way | done | `weapprev` is impulse 12, the same backwards (`q3_hand_step`; games/shooters_edge/games/q3/defs/q3_hand.cpp, tests/classic_q3_hand_test.cpp) |
| cmd.weapon | `weapon <n>` | the weapon of that number, when owned | done | games/shooters_edge/games/q3/client/q3_cvars.cpp (`weapon_pick`; 1 to 9, the join's hand takes only a weapon carried) |
| cmd.tell_target | `tell_target <text>` | a private line to the player under the crosshair | done | `tell_target <words>` sends `tell <n> <words>` to the player the crosshair named within the last second (games/shooters_edge/games/q3/client/q3_cvars.cpp `add_q3_target_commands`, q3_hud_feed.cpp `q3_hud_target`; tests/shooters_edge_q3_game_screen_test.cpp) |
| cmd.tell_attacker | `tell_attacker <text>` | a private line to whoever last hurt the player | done | `tell_attacker <words>` to whoever last hurt the player (`q3_hud_last_attacker`); the attacker is not forgotten when the head in the corner goes |
| cmd.vtell_target | `vtell_target <id>` | a voice chat to the player under the crosshair (Team Arena's voices) | not-taken | our design: no meaning in our program: inert in the base game too (only Team Arena's code plays voice chats) |
| cmd.vtell_attacker | `vtell_attacker <id>` | a voice chat to the last attacker (Team Arena's voices) | not-taken | our design: as `vtell_target` |
| cmd.tcmd | `tcmd` | a command sent to the game with the crosshair's player as its target (`gc <n> <order>`) | done | `tcmd <order>` sends `gc <n> <order>` for the player aimed at; nobody aimed at sends nothing (also for the first client, whom the original passed over) |
| cmd.startorbit | `startOrbit` | starts the circling third-person eye (after a single-player match) | done | `add_q3_orbit` and `q3_orbit_step` in `games/shooters_edge/games/q3/client/q3_cvars.cpp` (stepped by `Q3GameScreen::draw_recorded`) |
| cmd.loaddeferred | `loaddeferred` | loads the figures put off since they joined | not-taken | our design: our loader reads a newcomer's figure without a stall, so nothing is put off (Niclas 12-10) |
| cmd.fwd.kill | `kill` | sent to the server: the player dies | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` (a word the window does not know goes to the server joined) |
| cmd.fwd.say | `say <text>` | sent to the server: a chat line to all | done | `games/shooters_edge/client/chat/team_chat.cpp`, `net/window_words.cpp` |
| cmd.fwd.say_team | `say_team <text>` | sent to the server: a chat line to the team | done | `games/shooters_edge/client/chat/team_chat.cpp`, `net/window_words.cpp` |
| cmd.fwd.tell | `tell <n> <text>` | sent to the server: a private line | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.vsay | `vsay <id>` | sent to the server: a voice chat to all | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp`; answered by `games/q3/server/q3_commands.cpp` |
| cmd.fwd.vsay_team | `vsay_team <id>` | sent to the server: a voice chat to the team | done | as `vsay` |
| cmd.fwd.vtell | `vtell <n> <id>` | sent to the server: a voice chat to one player | done | as `vsay` |
| cmd.fwd.vtaunt | `vtaunt` | sent to the server: a taunt picked by what just happened | done | as `vsay` |
| cmd.fwd.vosay | `vosay <id>` | sent to the server: a voice chat to all, no text | done | as `vsay` |
| cmd.fwd.vosay_team | `vosay_team <id>` | sent to the server: the same to the team | done | as `vsay` |
| cmd.fwd.votell | `votell <n> <id>` | sent to the server: the same to one player | done | as `vsay` |
| cmd.fwd.give | `give <item>` | sent to the server (cheats) | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.god | `god` | sent to the server (cheats) | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.notarget | `notarget` | sent to the server (cheats) | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.noclip | `noclip` | sent to the server (cheats) | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.team | `team <red, blue, free, spectator>` | sent to the server: the side joined | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` (no window command of that name: the word goes to the server joined) |
| cmd.fwd.follow | `follow <n or name>` | sent to the server: watch that player | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.levelshot | `levelshot` | sent to the server: the eye put at the intermission spot for the map's picture | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp`; the client's own part (HUD off, the picture written) is `sc.clientlevelshot` |
| cmd.fwd.addbot | `addbot <name> [skill] [team] [delay] [altname]` | a server console word offered for completion | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (`q3_own_server_line`: the server this machine started) |
| cmd.fwd.setviewpos | `setviewpos x y z yaw` | sent to the server (cheats): the player put there | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.callvote | `callvote <what> [value]` | sent to the server: a vote called | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.vote | `vote <yes or no>` | sent to the server: the player's vote | done | `games/shooters_edge/net/window_words.cpp` (sent to the server joined) |
| cmd.fwd.callteamvote | `callteamvote leader <name>` | sent to the server: a team vote called | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.teamvote | `teamvote <yes or no>` | sent to the server: the player's team vote | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.stats | `stats` | sent to the server (unused by the base game's rules) | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.teamtask | `teamtask <n>` | sent to the server: the player's task for the team overlay | done | `games/shooters_edge/games/q1/net/qw_remote_words.cpp` |
| cmd.fwd.loaddefered | `loaddefered` | sent on; the server may send it back to make every client load its put-off figures | not-taken | our design: our loader reads a newcomer's figure without a stall, so nothing is put off (Niclas 12-10) |

## Server commands the client's game handles


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| sc.cp | `cp <text>` | a centred message, at three tenths of the screen's height in big letters | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `games/q3/hud/q3_hud.cpp` |
| sc.cs | `cs <n> <text>` | a config string changed: the client reads it again (the rows below) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| sc.print | `print <text>` | a line in the console and the notify lines | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| sc.chat | `chat <text>` | a chat line printed with the talk beep (dropped under `cg_teamChatsOnly`) | done | the line is printed and beeps by the shared chat settings; `cg_teamChatsOnly` drops it (q3_demo_play.cpp) |
| sc.tchat | `tchat <text>` | a team chat line: printed, beeped, and added to the team chat box | done | games/shooters_edge/games/q3/client/q3_demo_play.cpp, q3_game_screen.cpp |
| sc.vchat | `vchat ...` | a voice chat to all (does nothing in the base game) | not-taken | our design: no meaning in our program: the base game drops it too (only Team Arena's code plays voice chats) |
| sc.vtchat | `vtchat ...` | a voice chat to the team (does nothing in the base game) | not-taken | our design: as `vchat` |
| sc.vtell | `vtell ...` | a voice chat to one player (does nothing in the base game) | not-taken | our design: as `vchat` |
| sc.scores | `scores <count> <red> <blue> <14 numbers a player>` | the scoreboard's lines: client, score, ping, minutes, flags, the powers held, accuracy, the five award counts, perfect, captures | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (client, score, ping, minutes and the powers are kept; the board draws those) |
| sc.tinfo | `tinfo <count> <6 numbers a mate>` | team mates' place, health, armour, weapon and powers for the team overlay | done | games/shooters_edge/games/q3/client/q3_demo_play.cpp |
| sc.map_restart | `map_restart` | the match starts again in place: local effects cleared, "FIGHT!" centred with the fight call, the scores' request reset | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (`restart`: effects cleared, the limits' warnings said again, the fight called), `q3_game_screen.cpp` (the centred line) |
| sc.remapshader | `remapShader <old> <new> <offset>` | one material drawn in another's place from now on | done | games/shooters_edge/games/q3/client/q3_demo_play.cpp (drawn after the shader state's swaps; a material not named by the map's entities is not loaded for it) |
| sc.loaddefered | `loaddefered` | load the figures put off | not-taken | our design: our loader reads a newcomer's figure without a stall, so nothing is put off (Niclas 12-10) |
| sc.clientlevelshot | `clientLevelShot` | the HUD is left off for the map picture about to be taken | done | `Q3DemoView::level_shot` set by the word, cleared by a new level; `Q3GameScreen` draws no HUD while it is set |
| sc.unknown | any other word | prints "Unknown client game command: <word>" | done | printed (`games/shooters_edge/games/q3/client/q3_demo_play.cpp`); the connection's own words and the quiet ones listed here are not |
| cs.serverinfo | config string 0 | the game type, the limits, the map's name, the server's flags (fixed FOV, no footsteps), max clients, the team names | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (`read_server_info`, the limits and game type in `own_view`) |
| cs.music | config string 2 | the level's music: an intro track and a loop, started when the level begins and when it changes | done | read into the recording's and the join's music line (games/shooters_edge/games/q3/client/q3_demo_play.cpp), played by `play_music_line` (games/shooters_edge/client/content/take_in.cpp) |
| cs.message | config string 3 | the level's long name (shown while loading) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (the title) |
| cs.motd | config string 4 | the server's message of the day (shown while connecting) | done | `q3_loading_told` in `games/shooters_edge/games/q3/net/q3_remote.cpp`, shown by `q3_loading_lines` (`games/q3/client/q3_loading.cpp`) |
| cs.warmup | config string 5 | the warm-up: waiting, or the moment the match starts | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `games/q3/hud/q3_hud.cpp` |
| cs.scores1 | config string 6 | the leading score (red's in a team game) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.scores2 | config string 7 | the next score (blue's) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.vote_time | config string 8 | when a vote was called; a new one beeps | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (the beep: its time or a count changed while a vote stands) |
| cs.vote_string | config string 9 | what the vote is for | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `games/q3/hud/q3_hud.cpp` |
| cs.vote_yes | config string 10 | votes for | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.vote_no | config string 11 | votes against | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.teamvote | config strings 12 to 19 | a team vote's time, text, yes and no, one set a team | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`: the player's own team's set read, its beep as the vote's |
| cs.level_start | config string 21 | the match clock's zero | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.intermission | config string 22 | the level has ended (the announcer falls silent) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (told by the player's move type instead) |
| cs.flagstatus | config string 23 | each flag at base, taken or dropped | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `games/q3/hud/q3_hud.cpp` |
| cs.shaderstate | config string 24 | the materials remapped so far, for a client that joins late | done | games/shooters_edge/classic/app/q3_map_places.cpp, games/shooters_edge/client/world/world_materials.cpp |
| cs.models | config strings 32 to 287 | the level's named models | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.sounds | config strings 288 to 543 | the level's named sounds (a name starting with `*` is a figure's own voice) | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| cs.players | config strings 544 on | a player: name, team, figure, head, two colours, bot skill, handicap, wins, losses, task, leader | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (name, team, figure, colours, skill, handicap, wins, losses; the task and leader are the overlay's, missing with it) |

## Entity events: what each shows and sounds

Every event of the base game, in the order of the game's own list. A figure's voice files are named with a leading `*`. Events only Team Arena raises are left out of this ledger.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| ev.footstep | footstep | one of four step sounds of the figure's own kind (plain, boot, flesh, mech, energy), on the body's channel | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`, `q3_adapter.cpp` |
| ev.footstep-metal | footstep on metal | one of four clanks | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.footsplash | footstep in shallow water | one of four splashes | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.footwade | wading | one of four splashes | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.swim | swimming stroke | one of four splashes | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.step | a step up of 4, 8, 12 or 16 units | the player's own eye glides up the step over 200 ms, 32 units at most, in a live game only | done | `q3_hear_ahead` (q3_demo_play.cpp) starts a step glide when the run ahead steps up (`q3_step_rise`, 32 at most with what is left); `q3_eye_glide` lowers the eye run ahead by what is left over 200 ms; a recording or a snapshot eye has none |
| ev.fall-short | a short fall | the landing sound; the player's own eye dips 8 units | done | T, the sound (`q3_event_sounds.cpp`), the dip (view.land) |
| ev.fall-medium | a medium fall | the figure's full-health pain cry; the eye dips 16 units | done | T, the sound and the dip (view.land) |
| ev.fall-far | a far fall | the figure's fall cry, and no pain cry right after; the eye dips 24 units | done | the cry and the dip (view.land); `take_event` (q3_demo_play.cpp) counts the fall as the last cry, so a pain cry within half a second is held back |
| ev.jump-pad | thrown by a jump pad | a puff of smoke at the feet, the pad's sound at the place and the figure's jump cry | done | both sounds (`q3_event_sounds.cpp`) and the puff: `Q3EffectKind::pad_puff`, drawn by `q3_effect_meshes.cpp` as `smokePuff` 32 units to a side thinning over a second |
| ev.jump | jump | the figure's jump cry | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.taunt | gesture | the figure's taunt | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.water-touch | feet enter water | the water-in sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.water-leave | feet leave water | the water-out sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.water-under | head goes under | the under-water sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.water-clear | head comes up | the figure's gasp | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.item-pickup | an item picked up | the item's own pickup sound; for the player: the item shown at the lower left, the crosshair swells, a weapon picked up is taken in hand (`cg_autoswitch`) | done | the sound, the icon and the swell as before; a weapon picked up taken in hand by `cg_autoswitch` (`q3_hand_look`; games/shooters_edge/games/q3/defs/q3_hand.cpp, tests/classic_q3_hand_test.cpp) |
| ev.item-pickup.power | a power or a flag picked up, as run ahead | the plain health pickup's sound stands for it (the item's own comes with the global event) | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` (kQ3EvItemPickup: a power or team item plays the health pickup) |
| ev.global-item-pickup | a power picked up, told to everyone | the item's own sound at full strength wherever the listener is | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.noammo | the weapon in hand ran dry | the player's best weapon with ammunition is taken in hand, highest first, never the gauntlet's turn first | done | a trigger pulled on an empty weapon moves to the highest weapon with rounds (`q3_hand_look`; games/shooters_edge/games/q3/defs/q3_hand.cpp, tests/classic_q3_hand_test.cpp) |
| ev.change-weapon | weapon changed | the change sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.fire-weapon | weapon fired | the weapon's shot sound (one of four for the machinegun), the quad's sound with it, the muzzle flash started, a shell thrown; the lightning gun sounds only on the first press | done | the shot's sounds and the quad's (`q3_event_cues`, games/shooters_edge/games/q3/client/q3_event_sounds.cpp), the flash (`q3_flash_shown`), a shell (`cg_brassTime`); a lightning gun already firing a frame ago is not heard again, only its arc hums (`Q3SoundAsk::held_beam`, q3_demo_play.cpp) |
| ev.use-item.none | use with nothing held | "No item to use" centred, the use-nothing sound | done | the sound (`q3_event_sounds.cpp`) and the centred words (`games/shooters_edge/games/q3/hud/q3_hud_feed.cpp`) |
| ev.use-item.teleporter | personal teleporter used | "Use Personal Teleporter" centred; no sound of its own | done | the centred words (`games/shooters_edge/games/q3/hud/q3_hud_feed.cpp`) |
| ev.use-item.medkit | medkit used | "Use Medkit" centred, the medkit sound; the player's own medkit time noted | done | the sound and the centred words (`games/shooters_edge/games/q3/hud/q3_hud_feed.cpp`) |
| ev.player-teleport-in | a player arrives | the teleport-in sound, the teleport flash | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`, `q3_effects.cpp`, `q3_effect_meshes.cpp` |
| ev.player-teleport-out | a player leaves | the teleport-out sound, the teleport flash | done | as `ev.player-teleport-in` |
| ev.item-pop | an item drops into the world | the respawn sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.item-respawn | an item is back | the respawn sound; the item grows from nothing over a second | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`, `q3_things.cpp` |
| ev.grenade-bounce | a grenade bounces | one of two bounce sounds | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.general-sound | a level's sound on an entity | the named sound on the voice channel (a `*` name in the figure's voice) | done | the named sound on the voice channel; a `*` name in the entity's figure's voice (the first player's for any other entity), `q3_voice_file` (`q3_demo_play.cpp`) |
| ev.global-sound | a level's sound for everyone | the named sound at full strength at the listener | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| ev.global-team-sound.red-capture | red captures | "your team" or "the enemy" capture call by the listener's side | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.blue-capture | blue captures | the same for blue | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.red-return | the blue flag is returned | the return call for the listener's side, then "blue flag returned" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.blue-return | the red flag is returned | the return call, then "red flag returned" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.red-taken | red takes the blue flag | "the enemy has your flag" or "your team has the enemy flag", silent for the carrier | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.blue-taken | blue takes the red flag | the same the other way | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.red-scores | red scores | "red scores" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.blue-scores | blue scores | "blue scores" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.red-lead | red takes the lead | "red leads" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.blue-lead | blue takes the lead | "blue leads" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.global-team-sound.tied | the teams are tied | "teams are tied" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ev.bullet-hit-flesh | a bullet strikes a player | blood at the place; a tracer from the muzzle by chance | done | blood (`q3_effects.cpp`) and a tracer by chance (`fx.mg.tracer`) |
| ev.bullet-hit-wall | a bullet strikes a wall | the bullet's flash and mark, a ricochet sound, a tracer by chance, a splash where the shot crossed a water surface | done | the flash, the mark, the ricochet, the tracer and the bubbles under water (`q3_effects.cpp`, `q3_marks.cpp`, `q3_event_sounds.cpp`, `q3_effect_meshes.cpp`); the game makes no water splash for a bullet (corrected 12-10: its "splash" is the impact) |
| ev.missile-hit | a missile strikes a player | blood; a rocket and a grenade burst as on a wall | done | `games/shooters_edge/games/q3/client/q3_effects.cpp`, `q3_event_sounds.cpp` |
| ev.missile-miss | a missile strikes a wall | the weapon's burst, sound, light and mark (the `fx.*` rows) | done | `games/shooters_edge/games/q3/client/q3_effects.cpp`, `q3_effect_meshes.cpp`, `q3_marks.cpp` |
| ev.missile-miss-metal | a missile strikes metal | the same burst (the base game sounds it no differently) | done | `games/shooters_edge/games/q3/client/q3_effects.cpp` |
| ev.railtrail | a rail is fired | the line from the muzzle in the shooter's colours; the ring, the sound and the mark where it ended unless it struck sky or a player | done | `games/shooters_edge/games/q3/client/q3_effects.cpp`, `q3_effect_meshes.cpp` |
| ev.shotgun | a shotgun is fired | eleven pellets by the event's seed, each traced here: a dent or blood where it ends, bubbles under water, smoke at the muzzle | done | the pellets, dents and blood (`q3_scene.cpp`, `q3_effect_meshes.cpp`), the muzzle smoke (`thrown`) and bubbles under water (`wet_bubbles`) |
| ev.pain | a player is hurt | the figure's pain cry by health left (25, 50, 75, 100), at most one every half second; the torso twitches | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`, `q3_demo_play.cpp`, `games/q3/defs/q3_figure.hpp` |
| ev.death1 | death, first cry | the figure's first death cry | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.death2 | death, second cry | the figure's second death cry | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.death3 | death, third cry | the figure's third death cry | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.obituary | a death is told | the death's line in the console (the `msg.obit.*` rows), "You fragged ..." centred for the killer, the killer's name kept for the board | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (`tell_death`), the words in `q3_obituary.cpp`; the frag feed reads the line back |
| ev.powerup-quad | quad damage starts | the quad's sound on the item channel | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.powerup-battlesuit | battle suit starts | the suit's sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.powerup-regen | regeneration ticks | the regeneration sound | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` |
| ev.gib-player | a body bursts | the splat sound, ten pieces thrown (the skull or brain alone with `cg_gibs` 0, none with `com_blood` 0) | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`, `q3_gibs.cpp` |
| ev.scoreplum | a score rises over a kill | the number floats up over the place for four seconds, for the scorer alone | done | `games/shooters_edge/games/q3/client/q3_plum.cpp`, `q3_effects.cpp` |
| ev.stoploopingsound | stop an entity's loop | the entity's looping sound is cut | not-taken | nothing in the game's own code sends it; a loop ends when the entity's loop field clears |
| ev.debug-line | a debugging beam | a line drawn between two points | not-taken | nothing in the game's own code sends it |

## HUD elements


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| hud.bar.ammo | the ammunition number | three big digits at the lower left for the weapon in hand; grey while it fires, red at none; none for the gauntlet | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.bar.ammo-figure | the ammunition's box | the box's model swaying beside the number (the weapon's icon when flat) | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/client/q3_hud_figures.cpp` |
| hud.bar.health | the health number | white above 100, flashing at 25 or less, red at none | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.bar.head | the player's own head | looking about, snapping toward a blow | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/hud/q3_hud_feed.cpp` |
| hud.bar.flag | the flag carried | the flag's model beside the head | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.bar.armour | the armour number and figure | the number and the spinning armour (its icon when flat) | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.bar.team | the team's band | the team's colour a third solid behind the bar | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.ammowarning | `LOW AMMO WARNING` / `OUT OF AMMO` | the words above the middle, with a click when the state changes | done | the words (`games/q3/hud/q3_hud.cpp`) and the click when the warning turns low or out (`games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `warn`) |
| hud.crosshair | the crosshair | one of ten pictures, sized, placed, coloured by health; swells for a fifth of a second on a pickup; none in third person | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.crosshairname | the name under the crosshair | the player aimed at, half solid, fading a second after | done | `games/shooters_edge/games/q3/client/q3_crosshair_name.cpp`, `games/q3/hud/q3_hud.cpp` (a figure hidden in fog is still named, `docs/goals/M65u.md`) |
| hud.weaponselect | the weapon bar | the weapons owned in a row for 1.4 s after a change, the chosen framed and named, the empty ones crossed | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.holdable | the item held for use | its icon at the right edge, mid height | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.reward | a reward's medals | up to ten medals in a row (one and a count from ten on) for three seconds, each reward waiting its turn with its call | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/hud/q3_hud_feed.cpp`, `q3_announcer.cpp` |
| hud.teamchat | the team chat box | the last few team lines over the lower left, on the team's colour, for `cg_teamChatTime` | done | games/shooters_edge/games/q3/hud/q3_hud.cpp, games/q3/hud/q3_hud_feed.cpp |
| hud.vote | the vote line | `VOTE(<seconds>):<what> yes:<n> no:<n>` at the upper left; a beep when a vote is called | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`; the beep `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| hud.teamvote | the team vote line | `TEAMVOTE(<seconds>):<what> yes:<n> no:<n>` under it | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.lagometer | the lag graph | frames against snapshots above, each snapshot's ping below (green, yellow when held back for rate, red when lost), `snc` when the server runs the moves | done | `kits/gen3/lag_graph.cpp`, `games/q3/client/q3_game_screen.cpp` |
| hud.disconnect | `Connection Interrupted` | the words and a blinking plug when the server stops answering | done | `kits/gen3/lag_graph.cpp` |
| hud.ur.teamoverlay | the team overlay, upper right | each team mate's name, place, health, armour, weapon and powers | done | games/shooters_edge/games/q3/hud/q3_hud.cpp |
| hud.ur.snapshot | the snapshot line | `time:<n> snap:<n> cmd:<n>` | done | `cg_drawSnapshot` (see `cvar.cg_drawsnapshot`) |
| hud.ur.fps | the frame rate | `<n>fps` | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.ur.timer | the match clock | minutes and seconds | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.ur.attacker | the last attacker | their head and name for ten seconds | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.lr.teamoverlay | the team overlay, lower right | the same list above the scores | done | games/shooters_edge/games/q3/hud/q3_hud.cpp |
| hud.lr.scores | the two scores and the limit | the leader's and the next (or the teams'), the player's own framed, the limit beside; the flags' states over them in a flag game | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.lr.powerups | the powers running | each with its seconds left, the soonest lowest, blinking in the last five seconds and swelling when just gained | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.powerup.wearoff | a power running out | a beep each of the last five seconds | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `warn`: `items/wearoff.wav` as each of the last five whole seconds passes |
| hud.ll.teamoverlay | the team overlay, lower left | the same list above the pickup | done | games/shooters_edge/games/q3/hud/q3_hud.cpp |
| hud.ll.pickup | the item just picked up | its icon and name fading over three seconds | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.spectator | a watcher's words | `SPECTATOR`, and `waiting to play` in a tournament or `press ESC and use the JOIN menu to play` in a team game | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.follow | watching another player | `following` and the player's name in giant letters at the top | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` (in place of the warm-up's lines, as the game draws it) |
| hud.warmup.waiting | `Waiting for players` | in the warm-up before enough have joined | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.warmup.title | the match's title | `<a> vs <b>` in a tournament, else `Free For All`, `Team Deathmatch` or `Capture the Flag` | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.warmup.count | `Starts in: <n>` | the count down, larger in its last three seconds, each with its call | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/client/q3_announcer.cpp` |
| hud.centerprint | the centred message | up to 50 letters a line, several lines, fading out after `cg_centertime`; none under the scoreboard | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` |
| hud.intermission | the level's end | the scoreboard alone, nothing else of the HUD and no lag graph (a single-player match draws no board: the winners' stand shows under the menu's own end screen) | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/client/q3_game_screen.cpp` (`solo_end`) |
| hud.dead | while dead | no bar, crosshair or weapon row; the scoreboard comes up | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp`, `games/q3/client/q3_game_screen.cpp` |
| hud.tourney-board | a tournament watcher's board | the server's message of the day (or "Scoreboard"), the clock, and the two players' or teams' scores in giant letters over a darkened view | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` `q3_watcher_board_layout`, shown by `q3_game_screen.cpp` for a watcher with the scoreboard flag (`team scoreboard`), the scores asked every 2 s |
| hud.viewblood | the blow's blood on the view | a red blob at the side the damage came from, fading over half a second | done | `games/shooters_edge/games/q3/hud/q3_hud.cpp` (laid on the HUD as the 90 degree view sees it, under the HUD; hidden with the 2D, which the game does not) |
| hud.backtile | the tiled border | the tile round a view shrunk by `cg_viewsize` | done | row M87: gfx/2d/backtile, 64 pixels a tile (games/shooters_edge/games/q3/client/q3_game_screen.cpp) |
| hud.loading.levelshot | the loading screen's picture | the level's own picture (or the unknown-map one) under a detail layer | done | `games/shooters_edge/games/q3/client/q3_loading.cpp` (drawn by the screen's `draw_loading` while a new level loads, the shared spinner over it) |
| hud.loading.icons | the loading screen's icons | each item's icon and each player's head as it is loaded, with the name being loaded as `Loading... <name>` then `Awaiting snapshot...` | not-taken | our design: a level loads too quickly for the icons to show (Niclas 12-10) |
| hud.loading.server | the loading screen's server lines | the host's name, `Pure Server`, the message of the day, the level's long name, `CHEATS ARE ENABLED` | done | `q3_loading_lines` in `games/shooters_edge/games/q3/client/q3_loading.cpp` (another machine's server only) |
| hud.loading.rules | the loading screen's rules | the game type (`Free For All`, `Single Player`, `Tournament`, `Team Deathmatch`, `Capture The Flag`, `Unknown Gametype`), `timelimit <n>`, `fraglimit <n>` or `capturelimit <n>` | done | `q3_loading_lines` in `games/shooters_edge/games/q3/client/q3_loading.cpp` |
| hud.loading.announce | the loading screen's names | each player's name spoken as its figure loads in a single-player match | done | nothing is heard while loading: the game only loads `player/announce/<name>.wav` there (corrected 12-10: the row said spoken) |

## Scoreboard parts


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| score.show | when it shows | by the scores key, on death and at the level's end; fading a fifth of a second after the key is let go; not on a death in the warm-up | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp`, `games/q3/client/q3_game_screen.cpp` |
| score.ask | the scores asked for | the server is asked when the board comes up and every two seconds while it stays | done | `games/shooters_edge/games/q3/client/q3_game_screen.cpp` |
| score.paused | hidden under the menu | no board while the game is paused | done | `q3_game_screen.cpp` hides the board while `cl_paused` is 1 |
| score.fraggedby | `Fragged by <name>` | the killer's name over the board after a death | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.place | `<place> place with <score>` | the player's own place (1st blue, 2nd red, 3rd yellow, `Tied for`) in a free for all | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.teamline | `Red leads <a> to <b>` / `Blue leads <a> to <b>` / `Teams are tied at <n>` | which team leads, in a team game | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.heads | the column heads | the pictures for score, ping, time and name | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.line | a player's line | score, ping, minutes and name; `SPECT` for a watcher, `connecting` while the ping is unknown | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.head | the head | the player's head beside the line, big or small by the list's length | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.flag | a flag carried | the flag left of the head | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.botskill | a bot's skill | one of five skill pictures left of the head | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.handicap | a handicap | the number left of the head when under 100 | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.winloss | wins and losses | `<w>/<l>` in a tournament | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.ownline | the player's own line | lit in the colour of the place (blue, red, yellow, grey), added under the rest when the list had no room | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.ready | `READY` | beside a player who pressed on at the level's end | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.sizes | the two list sizes | tall lines for up to seven players, short ones for up to seventeen | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.teams | the team lists | the leading team first, each over a band of its colour, then the watchers | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` |
| score.deferred | put-off figures loaded | the figures of late joiners are loaded once the board has been up a moment | not-taken | our design: our loader reads a newcomer's figure without a stall, so nothing is put off (Niclas 12-10) |

## Weapon effects, by weapon

`T` below is `games/shooters_edge/games/q3/client/q3_things.cpp`, `E` is `q3_effects.cpp` with `q3_effect_meshes.cpp`, `S` is `q3_event_sounds.cpp`, `M` is `q3_marks.cpp`, all under `games/shooters_edge/games/q3/client/`.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| fx.all.model | the weapon in a figure's hands | the weapon's model on the torso's tag, its barrel and flash models beside it | done | T |
| fx.all.shells | a power's shell on the weapon | the quad's, the battle suit's or the invisibility's material over the weapon and barrel | done | T |
| fx.all.flash-model | a single shot's muzzle flash | the flash model at the muzzle for a twentieth of a second after a shot, turned at random | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.all.flash-light | the muzzle's light | a light in the weapon's flash colour at the muzzle while the flash shows | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (cast from about the muzzle of a weapon held level) |
| fx.all.held | the weapon in the viewer's own hands | on the hands' tags at the eye, swaying with the stride, lowered by a wide field of view, kicking with the torso's clips | done | T, `games/shooters_edge/games/q3/defs/q3_held.hpp` (its own depth range; a hard landing lowers it a quarter of the fall's dip, `q3_land_dip`; its own flash lights it) |
| fx.all.ready-sound | a held weapon's hum | the weapon's ready loop on its holder, its firing loop while the trigger is held | done | S (`q3_weapon_hum`), `q3_demo_play.cpp` |
| fx.all.impact-water | a shot crossing water | bubbles along a bullet's or pellet's way under water | done | `Q3EffectMeshes::bubbles` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp` (`wet_bubbles`: a bullet's or pellet's stretch under water) |
| fx.gauntlet.sounds | gauntlet sounds | the blade's whirr while firing, the strike sound on a hit | done | S |
| fx.gauntlet.barrel | gauntlet blade | the blade turns while the trigger is held and coasts after | done | T |
| fx.gauntlet.flash | gauntlet flash | the flash model while it strikes; light blue-white | done | the flash model and its blue-white light while it shows (`flash_colour` in q3_things.cpp) |
| fx.mg.sounds | machinegun sounds | one of four shot sounds; one of three ricochets on a wall | done | S |
| fx.mg.barrel | machinegun barrel | the barrel spins while firing and coasts a second | done | T |
| fx.mg.brass | machinegun shells | a shell thrown from the breech, bouncing, lying for `cg_brassTime` | done | `games/shooters_edge/games/q3/client/q3_gibs.cpp` (`q3_shells_thrown`), `q3_effect_meshes.cpp`; the bounce is not heard |
| fx.mg.tracer | machinegun tracers | a streak along some bullets' way (four in ten), with a whizz past the listener | done | `q3_effects.cpp` `tracer`: by chance, 100 units somewhere from 50 out along the way from the muzzle (`muzzle_of` in `q3_demo_play.cpp`), drawn as a `gfx/misc/tracer` strip for the snapshot it came in, `buletby1.wav` at its middle |
| fx.mg.impact | machinegun impact | the bullet's small flash model on the wall, radius 8 mark | done | E, M |
| fx.mg.flash | machinegun flash | the flash model and a yellow light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.sg.sounds | shotgun sounds | the shot sound; no impact sound | done | S |
| fx.sg.brass | shotgun shells | two shells thrown, one to each side, lying three times as long as the machinegun's | done | `games/shooters_edge/games/q3/client/q3_gibs.cpp` (`q3_shells_thrown`); the puff of smoke is `fx.sg.smoke` |
| fx.sg.smoke | shotgun muzzle smoke | a puff of smoke rising from the muzzle (not under water) | done | `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp` (`q3_muzzle_smoke_look`) |
| fx.sg.impact | shotgun pellets | eleven pellets by the shot's seed, each a small flash and a radius 4 dent, or blood on a body | done | `q3_scene.cpp`, E, M |
| fx.sg.flash | shotgun flash | the flash model and a yellow light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.gl.sounds | grenade launcher sounds | the launch sound, one of two bounces, the explosion | done | S |
| fx.gl.missile | the grenade | its model, tumbling in flight, still once at rest | done | T |
| fx.gl.trail | the grenade's smoke | a puff every twentieth of a second, 32 units, seven tenths of a second; bubbles under water | done | the smoke (E) and, under water, `Q3EffectMeshes::bubbles` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp` from `trails` |
| fx.gl.impact | grenade burst | a ball of fire growing as it thins, an orange-yellow light of 300 units, a radius 64 burn | done | E, M |
| fx.gl.flash | grenade launcher flash | the flash model and an orange light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.rl.sounds | rocket launcher sounds | the launch sound, the rocket's roar in flight, the explosion | done | S |
| fx.rl.missile | the rocket | its model along its flight, spinning | done | T |
| fx.rl.light | the rocket's light | an orange light of 200 units carried with it | done | T |
| fx.rl.trail | the rocket's smoke | a puff every twentieth of a second, 64 units, two seconds; bubbles under water | done | the smoke (E) and, under water, `Q3EffectMeshes::bubbles` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp` from `trails` |
| fx.rl.impact | rocket burst | a ball of fire for a second, an orange light of 300 units, a radius 64 burn | done | E, M |
| fx.rl.flash | rocket launcher flash | the flash model and an orange light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.lg.sounds | lightning gun sounds | the start sound on the first press, the arc's hum while held, the fist's hum at rest, one of three hit sounds | done | all are played; the start sound once a press (`held_beam`), and the hits drawn from four chances with the second favoured, the ricochets likewise with the third (`WeaponRow::favoured` in `games/shooters_edge/games/q3/client/q3_event_sounds.cpp`) |
| fx.lg.beam | the bolt | a beam from the muzzle to 768 units or the first thing struck, drawn every frame while firing | done | `q3_scene.cpp`, E |
| fx.lg.impact | the bolt's end | a crackle model at the end, a radius 12 hole on a wall | done | the crackle is drawn (E); the server marks a wall the bolt ends on with a miss event of the lightning gun (`fire_beam` in `games/shooters_edge/games/q3/server/q3_weapons.cpp`), which stamps a radius 12 hole (`kBursts` in `games/shooters_edge/games/q3/client/q3_effects.cpp`) |
| fx.lg.flash | lightning gun flash | the flash model while firing; light blue-white | done | the flash model and its blue-white light while it shows (`flash_colour` in q3_things.cpp) |
| fx.rg.sounds | railgun sounds | the shot, the charge hum while held, the plasma's burst sound where it ends | done | S |
| fx.rg.core | the rail's core | a strip from the muzzle to the end in the shooter's first colour, fading over `cg_railTrailTime` | done | E |
| fx.rg.rings | the rail's rings | discs wound round the core in the second colour, with `cg_oldRail` 0 | done | `q3_rail_rings` and `Q3EffectMeshes::rail_rings` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`, with `cg_oldRail` 0 |
| fx.rg.impact | the rail's end | a ring model in the first colour, a radius 24 mark in the second | done | E, M |
| fx.rg.glow | the railgun's glow | the held railgun's own surfaces tinted in the holder's first colour, dimming after a shot and recharging | done | `q3_rail_glow` (q3_things.cpp): the held railgun's model colour is the holder's first colour (white outside 1-7), dark as it fires and back over 1.5 s; the material's entity colour stages show it |
| fx.rg.flash | railgun flash | the flash model and an orange light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.pg.sounds | plasma gun sounds | the shot, the ball's fizz in flight, the burst | done | S |
| fx.pg.missile | the plasma ball | a picture facing the eye, 16 units | done | T |
| fx.pg.trail | the plasma's sparks | sparks behind the ball, with `cg_oldPlasma` 0 | done | `q3_plasma_spark` and `Q3EffectMeshes::plasma_sparks` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`, with `cg_oldPlasma` 0 |
| fx.pg.impact | plasma burst | a ring model, a radius 16 mark that fades by growing clear | done | E, M |
| fx.pg.flash | plasma gun flash | the flash model and a blue-white light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.bfg.sounds | BFG sounds | the shot, the hum while held, a rocket's roar in flight, a rocket's explosion | done | S |
| fx.bfg.missile | the BFG ball | its model in flight | done | T |
| fx.bfg.impact | BFG burst | a ball of fire, a radius 32 burn | done | E, M |
| fx.bfg.flash | BFG flash | the flash model and a pink-white light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (`q3_flash_shown`, `flash_colour`) |
| fx.hook.missile | the grappling hook | a rocket's model as the hook, an orange light, a bolt of lightning from the holder to it once farther than 64 units | done | the hook and its light (T); `q3_scene_lines` adds the bolt from six units under the holder's eye to the hook once 64 units out, drawn end to end with the lightning material (`Q3EffectMeshes::line`) |
| fx.hook.sounds | grappling hook sounds | the fist's hum, the whirr while firing, a rocket's launch | done | S |
| fx.mark.fade | marks on walls | a mark bends round corners, lasts ten seconds, the last of it fading; 256 at most | done | M, `kits/bsp/mark_cut.hpp` |
| fx.blood.hit | blood where a body is struck | a red burst for half a second | done | E |
| fx.gibs.trail | a piece's blood | drips behind a flying piece, a stain where it first strikes | done | `q3_gibs.cpp`, E |
| fx.gibs.sound | a piece's bounce | one of three wet sounds the first time a piece strikes | done | `Q3EffectMeshes::fall`: on a piece's first strike, by chance every other piece, one of `player/gibimp1-3.wav`; `q3_effect_sound` hands it to the next frame read (`q3_take_effect_sounds`) |
| fx.missile.sound | a missile's loop | the weapon's flight sound carried by the missile, heard moving | done | S (`q3_missile_hum`), `q3_demo_play.cpp` |
| fx.missile.predicted | a missile between snapshots | drawn ahead along its path at the frame's own time | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` (each thing on its path at the frame's time) |

## Items, power-ups and other things in the world


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| vis.item.bob | an item lying about | bobs up and down and turns (health and powers a little differently) | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.item.weapon | a weapon lying about | half as large again, turning about its middle, its barrel with it | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.item.second | an item's second model | a health's sphere inside its cross, a power's ring turning the other way | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.item.grow | an item back for taking | grows from nothing over a second | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.item.hidden | an item taken | not drawn until it is back | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` |
| vis.item.simple | simple items | a flat icon facing the eye in place of the model (`cg_simpleItems`) | done | `cg_simpleItems` (PR 2277): `add_item` in q3_things.cpp draws the icon facing the eye |
| vis.item.dropped | an item at rest on a slope | a dropped item lies as the ground does, not turning | done | checked against the game: a dropped item turns and bobs as every other item does, as ours does (`q3_things.cpp`) |
| vis.item.predict | a pickup run ahead | the item vanishes and sounds at once for the player who touches it, before the server says so | done | `games/shooters_edge/games/q3/net/q3_predict.cpp` (`Q3AheadGame::takes`), the item left out of the frame in `q3_remote.cpp` |
| vis.power.quad | quad damage on a figure | a blue shell over every part and the weapon, a blue light, the quad's sound with each shot | done | `games/shooters_edge/games/q3/client/q3_things.cpp`, `q3_event_sounds.cpp` |
| vis.power.battlesuit | battle suit on a figure | a golden shell over every part and the weapon | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.power.invis | invisibility on a figure | the figure drawn as a shimmer alone; no shadow, no name under the crosshair | done | `games/shooters_edge/games/q3/client/q3_things.cpp`, `q3_crosshair_name.cpp` |
| vis.power.regen | regeneration on a figure | a red shell blinking with each tick | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.power.haste | haste on a figure | puffs of smoke at the feet while running, animations half as fast again | done | the faster animations are played (`games/shooters_edge/games/q3/defs/q3_figure.hpp`), and a figure running forward or back puffs `hastePuff` at its feet every tenth of a second, widening and clearing over half a second (`Q3EffectMeshes::hurries` in `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`) |
| vis.power.flight | flight on a figure | the flight's hum carried by the flyer | done | `q3_flight_hum` (q3_event_sounds.cpp) goes round on whoever flies, over their weapon's hum (`q3_demo_play.cpp`) |
| vis.power.redflag | the red flag carried | the flag on the carrier's back, running or standing with them, and a red light | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (the flag's own model behind the carrier, and its light) |
| vis.power.blueflag | the blue flag carried | the same in blue | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| vis.power.neutralflag | the neutral flag carried | the same in white (a one-flag game) | not-taken | the neutral flag is Team Arena's one-flag game only; Quake III Arena has no such item |
| vis.power.teamquad | quad in a team game | red team's quad shell is drawn in red | done | `Q3SceneFigure::red_team` (set in `q3_demo_play.cpp` in team games); `q3_things.cpp` draws the red quad shell (`powerups/blueflag`) |
| vis.ent.general | a placed model | a level's named model at its place and frame | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` (props) |
| vis.ent.mover | a door, lift or platform | the brush model where the game has it, with its second model riding | done | `games/shooters_edge/client/world/world_models.hpp`, `docs/goals/M65d1.md` |
| vis.ent.beam | a beam entity | a line between two points | done | `Q3SceneBeam` from the beam entity's place to its second origin; `Q3EffectMeshes::tube`: six sides 4 units out, red added in white (`*beam`) |
| vis.ent.portal | a portal's camera | the view a portal surface shows, from where its entity says | done | `games/shooters_edge/classic/app/q3_map_places.hpp`, `docs/goals/M65d1.md` |
| vis.ent.speaker | a speaker | a level sound started again at a random interval near the listener | done | `speak` in q3_demo_play.cpp: a speaker with a spread sounds again once its wait is up, the wait spread either way by a folded chance |
| vis.ent.loop | an entity's loop sound | the sound an entity carries, heard moving with it | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| vis.ent.light | an entity's own light | a colour and reach an entity carries | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` |
| vis.ent.ride | riding a mover | a thing standing on a moving platform is carried with it between snapshots | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` (`q3_scene_glide`) |
| vis.splash.wake | a figure in water | a ring on the surface round a figure wading or swimming | done | a 64-unit `wake` square on the surface over a figure with its feet in a liquid and its head out, drawn with any `cg_shadows` (`q3_wake_on` in `games/shooters_edge/games/q3/client/q3_marks.cpp`) |
| vis.spawn | a spawn or teleport flash | the teleport's model rising round the place for half a second | done | `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp` |
| vis.music | the level's music | the level's track played from its start, looping | done | the intro once, then the loop round and round (games/shooters_edge/client/content/take_in.cpp, lab se-q3-music) |

## Player figures and the view


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| fig.parts | three models | legs, torso and head, each hung on the tag of the one below | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp`, `games/q3/defs/q3_figure_files.cpp` |
| fig.files | a figure's files | the body, the head (its own, or a shared head by a `*` name), the skin files, the animation table, the icon | done | `games/shooters_edge/games/q3/defs/q3_figure_files.cpp` |
| fig.default | a figure the files lack | the default figure (sarge) stands in; in a team game in the team's skin | done | `games/shooters_edge/games/q3/defs/q3_figure_files.cpp` |
| fig.teamskin | team skins | in a team game every figure wears its side's red or blue skin | done | `games/shooters_edge/games/q3/defs/q3_figure_files.cpp` |
| fig.forcemodel | forced figures | everyone drawn as the player's own figure (`cg_forceModel`) | done | games/shooters_edge/games/q3/client/q3_demo_play.cpp (`wear_figures`) |
| fig.deferred | put-off figures | a newcomer wears another's figure until a quiet moment | done | `games/shooters_edge/games/q3/client/q3_things.hpp` (`stood_in`, the world read again later) |
| fig.table.clips | the animation table | 25 clips in the game's order (three deaths and their rests, gesture, two attacks, drop, raise, two stands; crouched walk, walk, run, back, swim, jump, land, the two backwards, idle, crouched idle, turn), six team gestures, and the made-up ones (walking back, the flag's three) | done | `games/shooters_edge/games/q3/defs/q3_figure.cpp` |
| fig.table.words | the table's settings | `footsteps`, `headoffset`, `sex`, `fixedlegs`, `fixedtorso` | done | `games/shooters_edge/games/q3/defs/q3_figure.cpp` |
| fig.anim.blend | a clip starts | blended in over one frame; a clip with no repeat holds its last frame | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.anim.haste | haste | every clip half as fast again | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.turn.head | the head | looks exactly where the view does | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.turn.torso | the torso | follows the view once left behind, a quarter of the legs' turn, three quarters of the pitch | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.turn.legs | the legs | turn toward the way the figure moves, one of eight directions | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.lean | leaning | a moving figure leans into its speed | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.paintwitch | the pain twitch | the torso rolls for a fifth of a second, to one side then the other | done | `games/shooters_edge/games/q3/defs/q3_figure.hpp` |
| fig.dead | a dead figure | keeps its last turn, plays its death clip and lies; sinks into the floor when the body is cleared | done | the death clips are played and the body queue sinks a unit a frame before it is taken out (`q3_think_body_sink` in `games/shooters_edge/games/q3/server/q3_players.cpp`); the client draws it where its state puts it |
| fig.shadow | the shadow | a dark blob on the floor up to 128 units below, darker the nearer | done | `games/shooters_edge/games/q3/client/q3_marks.cpp` |
| fig.own | the viewer's own figure | drawn only in a mirror or through a portal (and in third person) | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| fig.sprite.talk | the talk balloon | a balloon over a player who is typing or has the menu up | done | `games/shooters_edge/games/q3/client/q3_things.cpp` (drawn from the entity's flag; our client telling a server it is typing is the client's row) |
| fig.sprite.connection | the lost-connection mark | a mark over a player whose connection is interrupted | done | the server sets the mark on a player silent for a second (`games/shooters_edge/games/q3/server/q3_turn.cpp`); `add_mark` in `games/shooters_edge/games/q3/client/q3_things.cpp` draws `disconnected` over it |
| fig.sprite.awards | award marks over heads | impressive, excellent, gauntlet, defend, assist and capture medals over a player's head while the flag for it is up | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| fig.sprite.friend | the friend mark | a mark over team mates in a team game (`cg_drawFriend`) | done | `games/shooters_edge/games/q3/client/q3_things.cpp` |
| fig.voice.files | a figure's voice | thirteen sounds by fixed names in the figure's own folder: three deaths, jump, four pains, falling, gasp, drown, fall, taunt | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` (`q3_voice_file`) |
| fig.voice.standin | a figure with no voice | speaks with the default figure's | done | `games/shooters_edge/games/q3/client/q3_event_sounds.cpp` (`q3_voice_stand_in`) |
| fig.steps | a figure's steps | the step sounds of the kind its table names | done | `games/shooters_edge/games/q3/client/q3_adapter.cpp`, `q3_event_sounds.cpp` |
| fig.colours | a player's two colours | read from the player's string; a rail's line and mark wear them | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `q3_effects.cpp` |
| fig.gender | a figure's sex | read from its table; picks the words of a self-kill line | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` (`q3_figure_voice`) |
| fig.between | between snapshots | other players glide between their two last places; a teleport is never glided | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` (`q3_scene_glide`) |
| view.predict | the player run ahead | the player's own moves run here before the server answers, a wrong guess glided away | done | `games/shooters_edge/games/q3/net/q3_predict.hpp` |
| view.predict.solids | run ahead through things | doors, lifts and other players stop the run ahead as they stop the server's move | done | `games/shooters_edge/games/q3/net/q3_predict_solids.hpp` (doors, lifts and players off each snapshot) |
| view.predict.triggers | run ahead on pads | a jump pad or a teleporter's touch is run ahead | done | a jump pad stood in after a replayed move launches the run ahead by the pad's velocity, its event once (`touch_pads` in `games/shooters_edge/games/q3/net/q3_predict.cpp`); a teleporter's touch only marks the view, which ours draws at once anyway |
| view.bob | the stride in the view | the eye rises and the view tilts with each step and with speed (`cg_bob*`, `cg_run*`) | done | the stride and the run's tilt laid on the view and the eye (`q3_view_motion`; q3_demo_play.cpp, and every frame off the run ahead in q3_remote.cpp); the shared rig's own bob is off for this game (client/demos/demo_eyes.cpp) |
| view.damage | the blow in the view | the view kicks in pitch and roll away from a blow, more at low health | done | `q3_blow`: 5..10 degrees by the damage and the health, out over 100 ms and back over 400 ms, read off the state's blow count |
| view.land | the landing dip | the eye dips after a fall and comes back over 450 ms | done | T, `q3_land_dip` (`games/q3/defs/q3_held.hpp`): a snapshot's eye (`q3_demo_play.cpp`) and the eye run ahead (`q3_land_eye`, `games/q3/net/q3_remote.cpp`); the held weapon dips a quarter more |
| view.duck | crouching | the eye's height change is spread over 100 ms | done | a crouch or standing up glides the eye over 100 ms (`q3_glide_left`): the snapshot eye in `read_snapshot`, the eye run ahead in `q3_eye_glide` |
| view.dead | the view when dead | the eye lies low, rolled over, turned toward the killer | done | rolled 40, looking 15 up, turned to the state's dead yaw (`q3_view_motion`) |
| view.zoom | the zoom | the field of view narrows to `cg_zoomfov` over 150 ms and the mouse slows by the same share | done | as `cmd.+zoom` |
| view.fov.fixed | a server's fixed field of view | a server flag holds every client at 90 degrees | done | `dmflags` 16 holds the lens at 90 across (`Q3GameScreen::demo_fov_y`) |
| view.underwater | the view under water | the field of view wavers slowly | done | `q3_wet_lens` (games/q3/defs/q3_view.cpp) in `Q3GameScreen::demo_fov_y`: eye in water, slime or lava by the map read once (`level_named`); the height side only, the width follows the window |
| view.thirdperson | third person | the eye behind the figure by `cg_thirdPersonRange` and angle, kept out of walls | done | our chase camera under the game's names (`add_q3_config_names` in `games/shooters_edge/games/q3/client/q3_cvars.cpp`) |
| view.intermission | the level's end | the eye at the level's intermission spot, at 90 degrees | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (the player state's own place and angles) |
| view.follow | watching another | the eye is the followed player's; their HUD is shown | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `q3_game_screen.cpp` (the `following` words are `hud.follow`) |
| view.hyperspace | a teleport | the view jumps at once, nothing glided across it | done | `games/shooters_edge/games/q3/client/q3_scene.cpp` (`jump_mark`), `q3_demo_play.cpp` (`teleport_bit`) |

## Announcer and feedback sounds

`A` is `games/shooters_edge/games/q3/client/q3_announcer.cpp`.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| ann.hit | the hit beep | each time the player's hit count rises | done | A |
| ann.hit-teammate | the team mate hit | when the hit count falls | done | A |
| ann.impressive | "impressive" | two rails in a row | done | A |
| ann.excellent | "excellent" | two kills within two seconds | done | A |
| ann.humiliation | "humiliation" | a gauntlet kill, and for its victim | done | A |
| ann.defense | "defense" | a defend award | done | A |
| ann.assist | "assist" | an assist award | done | A |
| ann.capture | the capture award | the player captures the flag | done | A |
| ann.denied | "denied" | a reward the player just missed | done | A |
| ann.holyshit | "holy shit" | the player's flag event bit flips | done | A |
| ann.you-have-flag | "you have the flag" | the player takes a flag in a team game | done | A |
| ann.takenlead | "you have taken the lead" | the player's place becomes first, outside the warm-up, in a free for all | done | A |
| ann.tiedlead | "you are tied for the lead" | the place becomes a shared first | done | A |
| ann.lostlead | "you have lost the lead" | the place falls from first | done | A |
| ann.5-minute | "five minutes remaining" | once, with a time limit above five | done | A |
| ann.1-minute | "one minute remaining" | once | done | A |
| ann.sudden-death | "sudden death" | two seconds past the time limit | done | A |
| ann.3-frags | "three frags left" | the top score three under the limit, once, not in a flag game | done | A |
| ann.2-frags | "two frags left" | two under | done | A |
| ann.1-frag | "one frag left" | one under | done | A |
| ann.prepare | "prepare to fight" | when the count down to a match begins | done | A (`q3_count_down`) |
| ann.three | "three" | three seconds before the match | done | A |
| ann.two | "two" | two seconds before | done | A |
| ann.one | "one" | one second before | done | A |
| ann.fight | "fight" | the match starts | done | A |
| ann.queue | one word at a time | awards and lead changes wait their turn (three quarters of a second apart) so they never talk over each other | done | A (`q3_speak`) |
| ann.silent.intermission | silence at the end | no award or lead words once the level is over | done | A |
| ann.silent.teamchange | silence on a team change | nothing said in the frame the player changes side | done | A |
| ann.pain | the player's own pain | a pain cry when health falls by more than one | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` (by the player's own pain event) |
| ann.noammo | the low-ammunition click | when the warning changes state | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`, `warn`: `weapons/noammo.wav`, not when the ammunition comes back |
| ann.talk | the chat beep | with each chat line | done | `games/shooters_edge/client/chat/chat_lines.cpp` (the shared chat's sound) |
| ann.wearoff | a power running out | a beep each of its last five seconds | done | as `hud.powerup.wearoff` |
| ann.red-leads | "red leads" | by the team sound event | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.blue-leads | "blue leads" | by the team sound event | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.teams-tied | "teams are tied" | by the team sound event | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.red-scores | "red scores" | by the team sound event | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.blue-scores | "blue scores" | by the team sound event | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.flag-captured | a flag captured | the fanfare for the listener's side or the other | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.flag-returned | a flag returned | the return sound and "red flag returned" or "blue flag returned" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |
| ann.flag-taken | a flag taken | "the enemy has your flag" or "your team has the enemy flag" | done | `q3_team_call_words` (games/q3/defs/q3_voice.cpp) by the listener's side and flags held, on the announcer's line (q3_demo_play.cpp `take_event`) |

## Printed messages, quoted exactly

A death line is the victim's name, a space, the words below, and for a kill the killer's name and the tail. Our client prints them from the death event (`games/shooters_edge/games/q3/client/q3_obituary.cpp`, held by `tests/shooters_edge_q3_obituary_test.cpp`).


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| msg.obit.suicide | `<victim> suicides.` | the `kill` command | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.falling | `<victim> cratered.` | a fall | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.crush | `<victim> was squished.` | crushed by a mover | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.water | `<victim> sank like a rock.` | drowned | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.slime | `<victim> melted.` | slime | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.lava | `<victim> does a back flip into the lava.` | lava | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.laser | `<victim> saw the light.` | a level's laser | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.hurt | `<victim> was in the wrong place.` | a hurt trigger | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.self-grenade | `<victim> tripped on her own grenade.` / `its` / `his` | the player's own grenade, worded by the figure's sex | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp`, voice from `q3_figure_voice` |
| msg.obit.self-rocket | `<victim> blew herself up.` / `itself` / `himself` | the player's own rocket | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp`, voice from `q3_figure_voice` |
| msg.obit.self-plasma | `<victim> melted herself.` / `itself` / `himself` | the player's own plasma | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp`, voice from `q3_figure_voice` |
| msg.obit.self-bfg | `<victim> should have used a smaller gun.` | the player's own BFG | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.self-other | `<victim> killed herself.` / `itself` / `himself` | any other self-kill | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp`, voice from `q3_figure_voice` |
| msg.obit.grapple | `<victim> was caught by <killer>` | the hook | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.gauntlet | `<victim> was pummeled by <killer>` | the gauntlet | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.machinegun | `<victim> was machinegunned by <killer>` | the machinegun | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.shotgun | `<victim> was gunned down by <killer>` | the shotgun | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.grenade | `<victim> ate <killer>'s grenade` | a grenade's direct hit | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.grenade-splash | `<victim> was shredded by <killer>'s shrapnel` | a grenade's blast | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.rocket | `<victim> ate <killer>'s rocket` | a rocket's direct hit | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.rocket-splash | `<victim> almost dodged <killer>'s rocket` | a rocket's blast | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.plasma | `<victim> was melted by <killer>'s plasmagun` | plasma, direct or blast | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.railgun | `<victim> was railed by <killer>` | the railgun | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.lightning | `<victim> was electrocuted by <killer>` | the lightning gun | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.bfg | `<victim> was blasted by <killer>'s BFG` | the BFG, direct or blast | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.telefrag | `<victim> tried to invade <killer>'s personal space` | a telefrag | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.other | `<victim> was killed by <killer>` | any other kill | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.obit.unknown | `<victim> died.` | a death with no killer and no known cause | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` |
| msg.frag.ffa | `You fragged <victim>` then `<place> place with <score>` | centred for the killer in a free for all | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` (`q3_fragged_line`) |
| msg.frag.team | `You fragged <victim>` | centred for the killer in a team game | done | `games/shooters_edge/games/q3/client/q3_obituary.cpp` (`q3_fragged_line`) |
| msg.place | `1st`, `2nd`, `3rd`, `<n>th`, with `Tied for ` before | the place's words (1st blue, 2nd red, 3rd yellow) | done | `games/shooters_edge/games/q3/hud/q3_scoreboard.cpp` (`q3_place_words`) |
| msg.use.none | `No item to use` | centred when use is pressed with nothing held | done | `games/shooters_edge/games/q3/hud/q3_hud_feed.cpp` |
| msg.use.item | `Use <item>` | centred when a held item is used | done | `games/shooters_edge/games/q3/hud/q3_hud_feed.cpp`: the holdable's pickup name |
| msg.fight | `FIGHT!` | centred in giant letters when a match restarts without a warm-up | done | `games/shooters_edge/games/q3/client/q3_game_screen.cpp`: at 120, letters 64 wide |
| msg.unknown-command | `Unknown client game command: <word>` | a server command the client does not know | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| msg.viewpos | `(<x> <y> <z>) : <yaw>` | the `viewpos` command's answer | done | `games/shooters_edge/client/chat/place_seen.cpp` (our own words for the same) |

## Menus: every page and every row

`P` is `games/shooters_edge/games/q3/menu/q3_pages.cpp` (the game's own rows), `L` is `games/shooters_edge/games/q3/menu/q3_look.cpp` (the game's own look), `S` is the shared menu `games/shooters_edge/menu/main_menu.cpp`. A row of ours is dimmed until the setting or command it writes is known to the console; where that name is registered nowhere in our tree the row is `missing` and says "dim".


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| menu.main.banner | the main page's banner | the flaming logo's model over the rows, the emblem behind | done | `games/shooters_edge/games/q3/menu/q3_banner.cpp`, L |
| menu.main.singleplayer | `SINGLE PLAYER` | opens CHOOSE LEVEL, the tiers of the single-player game | done | SINGLE PLAYER opens CHOOSE LEVEL, the tiers from the packs' arena lists (games/q3/menu/q3_pages.cpp page `single`, q3_arenas.hpp; re-checked 12-06) |
| menu.main.multiplayer | `MULTIPLAYER` | opens ARENA SERVERS | done | P, `games/shooters_edge/menu/servers_page.cpp` (through our JOIN A GAME / NEW GAME page) |
| menu.main.setup | `SETUP` | opens SETUP | done | P |
| menu.main.demos | `DEMOS` | opens DEMOS | done | P, `games/shooters_edge/menu/demos_page.cpp` |
| menu.main.cinematics | `CINEMATICS` | opens CINEMATICS | done | CINEMATICS opens the films' page: ID LOGO, INTRO, TIER 1 to 7, END, a tier's film lit once `g_spVideos` holds it, each played over the page (`q3_fill_cinematics`; games/shooters_edge/games/q3/menu/q3_pages.cpp, tests/shooters_edge_q3_menu_test.cpp) |
| menu.main.teamarena | `TEAM ARENA` | shown when the mission pack is installed: restarts into it | done | `pack_missionpack` on the root, built only when the pack is installed beside the game (`build_menu`, its packs); picked, the game starts again over the pack folder (`GameMenu::start_pack`); M96a |
| menu.main.mods | `MODS` | opens MODS | done | P (opens SELECT GAME, which lists the install's mods, `docs/goals/M74g.md`) |
| menu.main.exit | `EXIT` | asks `EXIT GAME?`, then the credits and out | done | P (`quit` page: EXIT GAME?, YES, NO) |
| menu.main.copyright | the rights line | `Quake III Arena(c) 1999-2000, Id Software, Inc.  All Rights Reserved` at the foot | done | L |
| menu.main.error | the error box | the last error's text over the main page until a key is pressed | done | `q3_error_box.cpp`: a drop keeps its reason in `com_errorMessage` (`q3_remote.cpp`); the main page shows it in place of its rows until a key (`menu_own error`); lab `se-q3-menu` picture `error` |
| menu.confirm | the yes/no question | a framed question with `YES` / `NO`, Y and N keys, an optional warning under it | done | P (`quit` page), S (ours asks on a page of its own) |
| menu.confirm.ok | the one-button box | a framed message with `OK` (`Insert the CD`, `Bad CD Key`) | not-taken | our design: no CD and no CD key; the player's own packs are read |
| menu.credits | the credits | the makers' names on the way out, a key press quits | done | `q3_credits.cpp`: EXIT GAME?'s YES runs `menu_own credits`, any key quits; lab `se-q3-menu` picture `credits` |
| menu.sp.page | `CHOOSE LEVEL` | the single-player game's level select | done | CHOOSE LEVEL, the single-player page (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `fill_levels`) |
| menu.sp.tier | `Tier <n>` and the two arrows | steps through the training level, seven tiers of four arenas and the final | done | the TIER row: TRAINING, TIER 1 to 7 and FINAL from the ladder (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `q3_ladder`) |
| menu.sp.levels | the four arena pictures | each arena's picture and map name, the one picked framed; an arena won shows the skill it was won at | done | the picked tier's pictures beside the rows, the one picked framed, each won marked with its skill (`level_complete<n>`; `q3_won_at`, `Q3LevelsShown`, `games/shooters_edge/games/q3/menu/q3_look.cpp`) |
| menu.sp.denied | `ACCESS DENIED` | over a tier not yet opened | done | a tier past the first arena not yet won reads ACCESS DENIED, with no arena and no FIGHT (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `q3_current_level`); the look draws no pictures then |
| menu.sp.bots | the opponents | the picked arena's bots by head and name | done | the OPPONENTS row, and each bot's head (by the figure its bot list gives, `q3_bot_model`, `q3_head_picture`; a black square with `?` when none) with its name under the rows (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `games/q3/menu/q3_look.cpp`) |
| menu.sp.arena-name | `<map>: <long name>` | the picked arena's names | done | the ARENA row, its picture and name beside the rows (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `games/q3/menu/q3_look.cpp`) |
| menu.sp.player | the player's head and name | a click opens PLAYER SETTINGS | done | the head by `model` (its skin's picture, else the figure's first) with `name` beside it, cleaned of colours, under the bots; a door to PLAYER SETTINGS by mouse or keys (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `games/q3/menu/q3_look.cpp`) |
| menu.sp.awards | the six award counts | each medal with how many the player has earned (in `k` and `m` when large); a click plays its call | done | the medals won so far under the maps with their counts (`q3_medal_count`, `games/shooters_edge/games/q3/menu/q3_look.cpp`); a click on one plays nothing |
| menu.sp.back | `BACK` | to the main page | done | BACK (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.sp.reset | `RESET` | asks `RESET GAME?` with the warning "WARNING: This resets all of the single player game variables. Do this only if you want to start over from the beginning." | done | RESET opens RESET GAME? with the warning; YES runs `menu_own newgame` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `q3_ladder_command`) |
| menu.sp.custom | `SKIRMISH` (the custom button) | opens GAME SERVER for a match against bots of the player's choosing | done | P (SINGLE PLAYER opens the hosting page) |
| menu.sp.fight | `FIGHT` | opens DIFFICULTY for the picked arena | done | FIGHT opens DIFFICULTY for the arena picked (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.skill.page | `DIFFICULTY` | the bots' skill for the arena | done | DIFFICULTY, opened by CHOOSE LEVEL's FIGHT, its words in the cut frame, the skill `g_spSkill` holds in white (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `fill_skill`; `games/q3/menu/q3_look.cpp`) |
| menu.skill.1 | `I Can Win` | skill 1 | done | I CAN WIN sets `g_spSkill 1` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.skill.2 | `Bring It On` | skill 2 | done | BRING IT ON sets `g_spSkill 2` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.skill.3 | `Hurt Me Plenty` | skill 3 | done | HURT ME PLENTY sets `g_spSkill 3` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.skill.4 | `Hardcore` | skill 4 | done | HARDCORE sets `g_spSkill 4` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.skill.5 | `NIGHTMARE!` | skill 5, picked with its own sound | done | NIGHTMARE! sets `g_spSkill 5` (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) with its own sound, `misc/nightmare.wav` (`Entry::sound`, played by `GameMenu::take_hosted_sounds`; tests/shooters_edge_q3_menu_test.cpp) |
| menu.skill.picture | the skill's picture | a face a skill, changing with the row | done | the skill's mark (`level_complete<n>`) under the words (`games/shooters_edge/games/q3/menu/q3_look.cpp`) |
| menu.skill.buttons | `BACK` / `FIGHT` | back to the levels, or the arena started | done | BACK, and FIGHT as the packs' picture: `menu_own fight` starts the arena `ui_spSelection` names at `g_spSkill` (`q3_selected_level`, `games/shooters_edge/games/q3/menu/q3_postgame.cpp`) |
| menu.servers.page | `ARENA SERVERS` | the server browser | done | `games/shooters_edge/menu/servers_page.cpp` (in the game's small letters on black, `docs/goals/M74g.md`; the game's own frames are left) |
| menu.servers.master | `Servers:` `Local` / `Internet` / `Favorites` | which list is shown | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| menu.servers.gametype | `Game Type:` `All` / `Free For All` / `Team Deathmatch` / `Tournament` / `Capture the Flag` | the list held to one game type | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_mode`, the M key) |
| menu.servers.sort | `Sort By:` `Server Name` / `Map Name` / `Open Player Spots` / `Game Type` / `Ping Time` | the list's order | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_sortservers`, LEFT and RIGHT) |
| menu.servers.showfull | `Show Full:` | full servers listed or not | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_hidefull`, the F key) |
| menu.servers.showempty | `Show Empty:` | empty servers listed or not | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_hideempty`, the E key) |
| menu.servers.col.name | the host name column | 20 letters | done | `games/shooters_edge/menu/servers_page.cpp` |
| menu.servers.col.map | the map column | 12 letters | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_showmap`) |
| menu.servers.col.players | the players column | `<now>/<most>` | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_showplayers`) |
| menu.servers.col.type | the game type column | `DM`, `1v1`, `SP`, `Team DM`, `CTF`, and the known mods' names (`Rocket Arena 3`, `Q3F`, `Urban Terror`, `OSP`), `???` | done | `games/shooters_edge/games/q3/menu/q3_look.cpp` `q3_server_game`: the mod the server names (its folder, or `gamename` from `games/q3/net/q3_list.cpp`), else the game type's short name; the old mod type numbers told apart, `???` past them |
| menu.servers.col.net | the network column | `UDP` or `IPX` | not-taken | our design: one network kind; IPX has no meaning in our program |
| menu.servers.col.ping | the ping column | coloured by how high | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_showping`, `sb_colorservers`) |
| menu.servers.col.pb | the PunkBuster column | `Yes` or `No` | not-taken | our design: PunkBuster's service has no meaning in our program |
| menu.servers.mappic | the picked server's map picture | the level's picture, or the unknown-map one | done | `games/shooters_edge/games/q3/menu/q3_look.cpp` `draw_q3_servers`: the selected server's `levelshots/` picture, or `unknownmap`, in the top left corner |
| menu.servers.status | the status line | `<n> of <m> Arena Servers.`, `Scanning For Servers.`, `No Response From Master Server.`, `No Servers Found.`, `hit refresh to update`, `Press SPACE to stop` | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| menu.servers.maxping | the ping limit | servers above `cl_maxPing` are left out | done | `games/shooters_edge/menu/servers_page.cpp` (`sb_maxping`, `sb_hidehighping`) |
| menu.servers.back | `BACK` | to the main page | done | `games/shooters_edge/menu/servers_page.cpp` |
| menu.servers.specify | `SPECIFY` | opens SPECIFY SERVER | done | MULTIPLAYER's SPECIFY, and ARENA SERVERS' own SPECIFY button at 128,416 (`ServersPress::specify`, `ServersAction::door`) open SPECIFY SERVER |
| menu.servers.refresh | `REFRESH` | asks the list again | done | `games/shooters_edge/menu/servers_page.cpp` (the R key) |
| menu.servers.create | `CREATE` | opens GAME SERVER | done | ARENA SERVERS' CREATE button at 384,416 presses MULTIPLAYER's hosting row (`ServersPress::create`, `ServersAction::door`) |
| menu.servers.fight | `FIGHT` | joins the picked server | done | `games/shooters_edge/menu/servers_page.cpp` (ENTER) |
| menu.servers.remove | `DELETE` | takes the picked server off the favourites | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| menu.servers.favorites | the sixteen favourites | kept in `server1` to `server16` | not-taken | our design: the shared server browser lists LAN, masters and favourites at once and keeps favourites in `sb_servers` (Niclas 12-10) |
| menu.servers.punkbuster | `Punkbuster:` `Disabled` / `Enabled` | with `Enable Punkbuster?` / `Disable Punkbuster?` and "PunkBuster will be disabled the next time Quake III Arena is started." | not-taken | our design: PunkBuster's service has no meaning in our program |
| menu.servers.motd | the page's foot line | `Visit www.quake3world.com - News, Community, Events, Files` | not-taken | our design: an advertisement for a site of 2001; no meaning in our program |
| menu.specify.page | `SPECIFY SERVER` | a server joined by its address | done | page `specify` (#2010) |
| menu.specify.address | `Address:` | the host's name or number | done | ADDRESS, a typed row (#2010) |
| menu.specify.port | `Port:` | the port, 27960 to start with | done | PORT, a typed row starting at 27960 (#2010) |
| menu.specify.buttons | `BACK` / `FIGHT` | back, or the join | done | BACK, and FIGHT runs `connect <address>:<port>` (#2010) |
| menu.create.page | `GAME SERVER` (the map pick) | a match hosted: the game type and the map | done | S (the hosting page, titled GAME SERVER by P) |
| menu.create.gametype | `Game Type:` `Free For All` / `Team Deathmatch` / `Tournament` / `Capture the Flag` | the game type; the map list is held to the maps made for it | done | the hosting page's GAME TYPE row offers the four types by `g_gametype` (0, 1, 3, 4) in place of Quake's (games/shooters_edge/games/q3/menu/q3_pages.cpp, tests/shooters_edge_q3_menu_test.cpp); the map list is not held to the type's maps |
| menu.create.maps | the map pictures | four pictures a page with each map's name, arrows to the next four, the picked one framed; `NO MAPS FOUND` | done | the look draws four map pictures beside GAME SERVER's rows, the picked one framed (q3_look.cpp, #2015; re-checked 12-06) |
| menu.create.buttons | `BACK` / `NEXT` | back, or on to the server's options | not-taken | our design: the shared one-page host screen picks its limits from lists (Niclas 12-10) |
| menu.create.fraglimit | `Frag Limit:` | 0 to 999, typed; kept per game type (`ui_ffa_fraglimit` 20, `ui_tourney_fraglimit` 0, `ui_team_fraglimit` 0) | not-taken | our design: the shared one-page host screen picks its limits from lists (Niclas 12-10) |
| menu.create.capturelimit | `Capture Limit:` | 0 to 100 in a flag game (`ui_ctf_capturelimit` 8) | done | CAPTURE LIMIT picks `capturelimit` from a list (NONE to 100), offered in CAPTURE THE FLAG in place of FRAG LIMIT (games/shooters_edge/games/q3/menu/q3_pages.cpp `fill_host`, tests/shooters_edge_q3_menu_test.cpp); not kept per game type |
| menu.create.timelimit | `Time Limit:` | 0 to 999 minutes; kept per game type (`ui_ffa_timelimit` 0, `ui_tourney_timelimit` 15, `ui_team_timelimit` 20, `ui_ctf_timelimit` 30) | not-taken | our design: the shared one-page host screen picks its limits from lists (Niclas 12-10) |
| menu.create.nolimit | `0 = NO LIMIT` | the hint under the limits | done | S (the lists' first choice is NONE) |
| menu.create.friendlyfire | `Friendly Fire:` | in a team game (`ui_team_friendly` 1, `ui_ctf_friendly` 0) | done | FRIENDLY FIRE sets `g_friendlyfire`, offered in TEAM DEATHMATCH and CAPTURE THE FLAG (games/shooters_edge/games/q3/menu/q3_pages.cpp `fill_host`); it starts from the server's setting, not a remembered one per game type |
| menu.create.pure | `Pure Server:` | clients held to the server's packs | done | `games/shooters_edge/menu/main_menu.cpp` host row PURE SERVER (`sv_pure`, shared: any game that has the setting) |
| menu.create.dedicated | `Dedicated:` `No` / `LAN` / `Internet` | the server run without a view, told to masters or not | done | `games/shooters_edge/menu/main_menu.cpp` host row LISTED INTERNET / LAN ONLY (`sv_public`, shared; Quake III's server tells no master with 0, `games/q3/net/q3_dedicated.cpp`) beside SERVER THIS WINDOW / DEDICATED |
| menu.create.hostname | `Hostname:` | the server's name | done | S (HOST NAME, typed in the console) |
| menu.create.punkbuster | `Punkbuster:` | on the hosted server | not-taken | our design: PunkBuster's service has no meaning in our program |
| menu.create.botskill | `Bot Skill:` `I Can Win` / `Bring It On` / `Hurt Me Plenty` / `Hardcore` / `Nightmare!` | the bots' skill | done | GAME SERVER's BOTS page asks BOT SKILL in the game's five words, BRING IT ON first; every bot START seats plays at it (games/shooters_edge/games/q3/menu/q3_pages.cpp, tests/shooters_edge_q3_menu_test.cpp) |
| menu.create.slots | the twelve player slots | each `Open`, `Bot` or `----`, a bot's name beside it (a click opens SELECT BOT), a team (`Blue` / `Red`) in a team game; the first is `Human` | done | the BOTS page's eleven places beside the player's, each OPEN, ---- or a bot of the packs' lists by name, the arena's own at first, a team game's sides by halves (`fill_host_bots`, games/shooters_edge/games/q3/menu/q3_pages.cpp); a place's side is not picked by hand and the bot is picked from a list, not SELECT BOT's heads |
| menu.create.mappic | the picked map's picture and name | beside the options | done | `games/shooters_edge/games/q3/menu/q3_look.cpp` `draw_q3`: our one GAME SERVER page shows the maps' pictures beside the options, the picked one ringed and its name yellow |
| menu.create.fight | `FIGHT` | the match started: the map, then each bot added with its skill and team, the player's team joined | done | START hands the game's own server `sv_mapstart` (`MenuTable::host_rules`), run once the map is up: the last match's bots let go, each bot added at its skill and side (games/shooters_edge/games/q3/net/q3_dedicated.cpp, tests/shooters_edge_q3_dedicated_test.cpp); the player's own side is not asked |
| menu.selectbot.page | `SELECT BOT` | a grid of the bots' heads and names, sixteen a page | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (`fill_select_bot`, page `selectbot`, opened by ENTER on a place), drawn by `q3_look.cpp` (`draw_bot_row`) |
| menu.selectbot.buttons | the arrows, `BACK`, `ACCEPT` | the next page, back, or the bot taken for the slot | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (`act_q3`: a head, the arrows, ACCEPT; BACK the shared way back) |
| menu.setup.page | `SETUP` | the column of setup's rows between two frames | done | P, L |
| menu.setup.player | `PLAYER` | opens PLAYER SETTINGS | done | P |
| menu.setup.controls | `CONTROLS` | opens CONTROLS | done | P |
| menu.setup.system | `SYSTEM` | opens SYSTEM SETUP | done | P |
| menu.setup.game | `GAME OPTIONS` | opens GAME OPTIONS | done | P |
| menu.setup.cdkey | `CD Key` | opens CD KEY | not-taken | our design: no CD key; the player's own packs are read |
| menu.setup.load | `LOAD` | opens LOAD CONFIG (not while in a game) | done | SETUP's LOAD opens LOAD CONFIG, dimmed in a level (games/shooters_edge/games/q3/menu/q3_pages.cpp; the shared pages in games/shooters_edge/menu/config_pages.cpp) |
| menu.setup.save | `SAVE` | opens SAVE CONFIG (not while in a game) | done | SETUP's SAVE opens SAVE CONFIG, dimmed in a level (games/shooters_edge/games/q3/menu/q3_pages.cpp; games/shooters_edge/menu/config_pages.cpp) |
| menu.setup.defaults | `DEFAULTS` | asks `SET TO DEFAULTS?` with "WARNING: This will reset *ALL* options to their default values." | done | DEFAULTS opens SET TO DEFAULTS? with the warning; YES resets every setting and key and goes back (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.setup.back | `BACK` | back | done | P |
| menu.player.page | `PLAYER SETTINGS` | the player's name, handicap, colour and figure | done | P |
| menu.player.name | `Name` | typed in the page, colour codes shown | done | NAME is typed on the page, read when it opens and written by ENTER or on leaving it, never a key at a time (`typed_setting`, games/shooters_edge/menu/main_menu.cpp; games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.player.handicap | `Handicap` `None`, `95` to `5` | the share of health and damage kept | done | HANDICAP row over the registered `handicap` setting (q3_pages.cpp, q3_cvars.cpp; re-checked 12-06) |
| menu.player.effects | `Effects` | the colour of the player's rail, one of seven by a colour bar (`color1`) | done | EFFECTS picks one of the seven colours in the bar's order by name, written to `color1` (games/shooters_edge/games/q3/menu/q3_pages.cpp); the bar is drawn as words |
| menu.player.figure | the player's figure | the chosen figure drawn whole, turning to the mouse, with its weapon | done | `FigureBook::mesh` hook: `q3_built_figure` (games/q3/menu/q3_figure_turn.cpp) builds legs, torso, head and the held machine gun into one mesh each step, turned by the shared `PlayerView`; the head picture stands in when it cannot be built |
| menu.player.model | `MODEL` | opens PLAYER MODEL | done | P (MODEL and SKIN rows on the same page, `games/shooters_edge/games/q3/menu/q3_figures.cpp`) |
| menu.player.back | `BACK` | back, the changes kept | done | P |
| menu.model.page | `PLAYER MODEL` | a grid of every figure's and skin's head picture, sixteen a page, with arrows | done | `games/shooters_edge/games/q3/menu/q3_model_page.cpp`: PLAYER MODEL from PLAYER SETTINGS, every figure and skin by its head, sixteen a page in SELECT BOT's grid with the arrows, the worn head large beside it |
| menu.model.names | the picked model's and skin's names, the player's name | beside the figure | done | P (the two rows read the names) |
| menu.model.figure | the picked figure drawn whole | beside the grid; `LOW MEMORY` when it cannot be shown | done | the same built figure right of the grid (`FigureBook::page` = playermodel), name and skin under it; the head picture stands in when it cannot be built (no LOW MEMORY line) |
| menu.model.writes | what a pick writes | `model`, `headmodel`, `team_model` and `team_headmodel` together | done | `games/shooters_edge/menu/figures.hpp` `FigureBook::also`: a pick writes `model` and, for Quake III (`q3_figures.cpp`), `headmodel`, `team_model`, `team_headmodel` the same |
| menu.controls.page | `CONTROLS` | the keys and the mouse | done | P (the `input` page), then the tabs' pages titled CONTROLS (`PageTitle` "controls" names them), their rows about the middle |
| menu.controls.tabs | `LOOK` / `MOVE` / `SHOOT` / `MISC` | four lists of actions | done | `Control::tab` splits the shared controls page into one page a tab (`controls`, `controls_move`, ...; `controls_tab_page`), led by `tab:` rows; LOOK opens first |
| menu.controls.figure | the figure acting | the player's figure plays each action as its row is lit | not-taken | the worn figure stands beside the rows as on the player pages (`FigureBook::stands`), the player's name under them; it does not act out each move: decoration, dropped with the group answers (12-10) |
| menu.controls.twokeys | two keys an action | `<key> or <key>`; a third replaces both; `???` when none | done | S (`---` when none; "a third key replaces both") |
| menu.controls.hints | the page's hints | `Waiting for new key ... ESCAPE to cancel`, `Press ENTER or CLICK to change`, `Press BACKSPACE to clear`, `Use Arrow Keys or CLICK to change` | done | S (the same in our words: "ENTER, then the key for it. BACKSPACE clears it") |
| menu.controls.defaults | the controls' defaults | `SET TO DEFAULTS?` with "WARNING: This will reset all controls to their default values." | done | DEFAULTS under every tab opens `keydefaults` (the two warning lines, YES/NO); YES runs `bind_defaults` and resets the mouse settings (`Entry::answers` closes the question) |
| menu.controls.look.sensitivity | `mouse speed` | `sensitivity`, 2 to 30 | done | P (MOUSE SPEED) |
| menu.controls.look.smoothmouse | `smooth mouse` | `m_filter` | done | P |
| menu.controls.look.invertmouse | `invert mouse` | `m_pitch` made negative | done | P (`m_invert`) |
| menu.controls.look.lookup | `look up` | `+lookup`, PGDN | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.look.lookdown | `look down` | `+lookdown`, DEL | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.look.mouselook | `mouse look` | `+mlook`, `/` | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.look.freelook | `free look` | `cl_freelook` | done | `cl_freelook` is a synonym of `freelook` (`q3_cvars.cpp`); the row is lit |
| menu.controls.look.centerview | `center view` | `centerview`, END | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.look.zoomview | `zoom view` | `+zoom` | done | ZOOM VIEW binds `+zoom` (the game's own CUSTOMIZE CONTROLS list, `MenuTable::controls`, games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.look.joystick | `joystick` | `in_joystick` | not-taken | our design: game controllers are found and bound by the engine's input devices (`docs/input.md`); no on/off switch |
| menu.controls.look.joythreshold | `joystick threshold` | `joy_threshold`, 0.05 to 0.75 | not-taken | our design: dead zones are the engine's input devices' (`docs/input.md`) |
| menu.controls.move.alwaysrun | `always run` | `cl_run` | done | P |
| menu.controls.move.speed | `run / walk` | `+speed`, SHIFT | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.forward | `walk forward` | `+forward`, UPARROW | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.back | `backpedal` | `+back`, DOWNARROW | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.moveleft | `step left` | `+moveleft`, `,` | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.moveright | `step right` | `+moveright`, `.` | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.moveup | `up / jump` | `+moveup`, SPACE | done | `games/shooters_edge/menu/controls_page.cpp` (JUMP and SWIM UP) |
| menu.controls.move.movedown | `down / crouch` | `+movedown`, `c` | done | the game's own list reads DOWN / CROUCH (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| menu.controls.move.left | `turn left` | `+left`, LEFTARROW | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.right | `turn right` | `+right`, RIGHTARROW | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.move.strafe | `sidestep / turn` | `+strafe`, ALT | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.shoot.attack | `attack` | `+attack`, CTRL | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.shoot.weapprev | `prev weapon` | `weapprev`, `[` | done | the controls page's PREV WEAPON row binds `weapprev` (impulse 12) (games/shooters_edge/menu/controls_page.cpp) |
| menu.controls.shoot.weapnext | `next weapon` | `weapnext`, `]` | done | the controls page's NEXT WEAPON row binds `weapnext` (impulse 10), which the join reads as the next weapon (games/shooters_edge/menu/controls_page.cpp) |
| menu.controls.shoot.autoswitch | `autoswitch weapons` | `cg_autoswitch` | done | AUTOSWITCH WEAPONS on the controls' `input` page writes `cg_autoswitch` (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon1 | `gauntlet` | `weapon 1`, `1` | done | a row binding `weapon 1` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon2 | `machinegun` | `weapon 2`, `2` | done | a row binding `weapon 2` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon3 | `shotgun` | `weapon 3`, `3` | done | a row binding `weapon 3` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon4 | `grenade launcher` | `weapon 4`, `4` | done | a row binding `weapon 4` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon5 | `rocket launcher` | `weapon 5`, `5` | done | a row binding `weapon 5` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon6 | `lightning` | `weapon 6`, `6` | done | a row binding `weapon 6` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon7 | `railgun` | `weapon 7`, `7` | done | a row binding `weapon 7` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon8 | `plasma gun` | `weapon 8`, `8` | done | a row binding `weapon 8` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.shoot.weapon9 | `BFG` | `weapon 9`, `9` | done | a row binding `weapon 9` in the game's own list (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.misc.scores | `show scores` | `+scores`, TAB | done | SHOW SCORES binds `+showscores`; a key bound to the game's `+scores` shows as its key (`bound_keys` reads the command synonyms; games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.misc.useitem | `use item` | `+button2`, ENTER | done | USE ITEM binds `+use`; `+button2` is the game's spelling of it and counts (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.misc.gesture | `gesture` | `+button3`, MOUSE3 | done | GESTURE binds `+gesture`; `+button3` counts (games/shooters_edge/games/q3/menu/q3_pages.cpp) |
| menu.controls.misc.chat | `chat` | `messagemode`, `t` | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.misc.chat2 | `chat - team` | `messagemode2` | done | `games/shooters_edge/menu/controls_page.cpp` |
| menu.controls.misc.chat3 | `chat - target` | `messagemode3`: a line to the player under the crosshair | done | games/q3/menu/q3_pages.cpp: CHAT - TARGET row binds messagemode3 (tests/shooters_edge_q3_menu_test.cpp) |
| menu.controls.misc.chat4 | `chat - attacker` | `messagemode4`: a line to the last attacker | done | games/q3/menu/q3_pages.cpp: CHAT - ATTACKER row binds messagemode4 (tests/shooters_edge_q3_menu_test.cpp) |
| menu.system.page | `SYSTEM SETUP` with `GRAPHICS` / `DISPLAY` / `SOUND` / `NETWORK` | four pages by tabs at the left | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (GRAPHICS, DISPLAY, SOUND, NETWORK as pages titled SYSTEM SETUP, reached by tab rows `tab:<page>` opened in place, shared in `menu/main_menu.cpp`; the look puts them left, `games/q3/menu/q3_look.cpp`) |
| menu.graphics.preset | `Graphics Settings:` `High Quality` / `Normal` / `Fast` / `Fastest` / `Custom` | every row below set at once | not-taken | our design: the one quality slider `r_quality`, 0 the classic picture to 10 (`docs/goals/M65d1.md`) |
| menu.graphics.driver | `GL Driver:` `Default` / `Voodoo` | the OpenGL library used | not-taken | our design: no OpenGL driver; the engine's GPU device (`docs/rendering.md`) |
| menu.graphics.extensions | `GL Extensions:` `Off` / `On` | OpenGL extensions used or not | not-taken | our design: as `GL Driver` |
| menu.graphics.mode | `Video Mode:` `320x240` to `2048x1536`, `856x480 wide screen` | the screen's size | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (VIDEO MODE: `r_mode` by the game's own table, `games/q3/defs/q3_video_modes.hpp`) |
| menu.graphics.colordepth | `Color Depth:` `Default` / `16 bit` / `32 bit` | the screen's colour depth | not-taken | our design: one colour depth; 16-bit screens have no meaning in our program |
| menu.graphics.fullscreen | `Fullscreen:` | the whole screen or a window | done | S (FULLSCREEN, `vid_fullscreen`) |
| menu.graphics.lighting | `Lighting:` `Lightmap` / `Vertex` | the map lit by its lightmaps or by its corners alone | not-taken | our design: our renderer always lights by the lightmaps; no vertex-light mode (Niclas 12-10) |
| menu.graphics.geometry | `Geometric Detail:` `Low` / `Medium` / `High` | how finely curves and models are drawn | not-taken | our design: our renderer has no geometry detail setting (Niclas 12-10) |
| menu.graphics.texturedetail | `Texture Detail:` | a slider of four steps (`r_picmip`) | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (TEXTURE DETAIL: `r_picmip` 0..3, full detail at the right) |
| menu.graphics.texturequality | `Texture Quality:` `Default` / `16 bit` / `32 bit` | the textures' colour depth | not-taken | our design: one texture depth; 16-bit textures have no meaning in our program |
| menu.graphics.filter | `Texture Filter:` `Bilinear` / `Trilinear` | how textures are smoothed | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (TEXTURE FILTER: `r_texturemode` bilinear or trilinear) |
| menu.graphics.driverinfo | `Driver Info` | opens DRIVER INFO: `VENDOR`, `PIXELFORMAT`, `EXTENSIONS` and the driver's own lines | not-taken | our design: no OpenGL driver to describe |
| menu.graphics.apply | `APPLY` | the changes made at once by restarting the picture | not-taken | our design: the shared rows apply as they change (Niclas 12-10) |
| menu.graphics.back | `BACK` | back | done | S |
| menu.display.brightness | `Brightness:` | `r_gamma`, a slider from 0.5 to 2 | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (BRIGHTNESS: `r_gamma` 0.5..2) |
| menu.display.screensize | `Screen Size:` | `cg_viewsize`, a slider from 30 to 100 | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (SCREEN SIZE: `cg_viewsize` 30..100) |
| menu.sound.effects | `Effects Volume:` | `s_volume`, a slider | done | P (EFFECTS VOLUME, our `volume`) |
| menu.sound.music | `Music Volume:` | `s_musicvolume`, a slider | done | P (MUSIC VOLUME, our `bgmvolume`) |
| menu.sound.quality | `Sound Quality:` `Low` / `High` | 11 or 22 kHz samples | not-taken | our design: one sample rate, 48 kHz; a 1999 sound card's choice |
| menu.sound.a3d | `A3D:` | Aureal's 3D sound hardware | not-taken | our design: no such hardware; no meaning in our program |
| menu.network.rate | `Data Rate:` `<= 28.8K` / `33.6K` / `56K` / `ISDN` / `LAN/Cable/xDSL` | `rate` 2500, 3000, 4000, 5000 or 25000 | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (DATA RATE: `rate` 2500, 3000, 4000, 5000, 25000) |
| menu.prefs.page | `GAME OPTIONS` | what the game draws, and how | done | P |
| menu.prefs.crosshair | `Crosshair:` | the crosshair's picture, shown beside the row, stepped by a click | done | P (by letter, A to J; the picture is not shown on the row) |
| menu.prefs.simpleitems | `Simple Items:` | `cg_simpleItems` | done | `cg_simpleItems` is registered; the row is lit |
| menu.prefs.wallmarks | `Marks on Walls:` | `cg_marks` | done | `cg_marks` bound in `q3_cvars.cpp`; the row is lit |
| menu.prefs.brass | `Ejecting Brass:` | `cg_brassTime` 2500 or 0 | done | `cg_brassTime` bound in `q3_cvars.cpp`; the row is lit |
| menu.prefs.dynamiclights | `Dynamic Lights:` | `r_dynamiclight` | done | `r_dynamiclight` is a synonym of `r_dynamic` (`q3_cvars.cpp`); the row is lit |
| menu.prefs.identifytarget | `Identify Target:` | `cg_drawCrosshairNames` | done | P |
| menu.prefs.sky | `High Quality Sky:` | `r_fastsky` turned over | done | P, `games/shooters_edge/classic/app/look.cpp` |
| menu.prefs.sync | `Sync Every Frame:` | `r_finish` | not-taken | our design: `r_finish` means nothing on our GPU backend (Niclas 12-10) |
| menu.prefs.forcemodel | `Force Player Models:` | `cg_forcemodel` | done | FORCE PLAYER MODELS over `cg_forceModel` (q3_pages.cpp, q3_cvars.cpp, #2144; re-checked 12-06) |
| menu.prefs.teamoverlay | `Draw Team Overlay:` `off` / `upper right` / `lower right` / `lower left` | `cg_drawTeamOverlay` | done | games/shooters_edge/games/q3/menu/q3_pages.cpp |
| menu.prefs.download | `Automatic Downloading:` | `cl_allowDownload` (and the server's) | done | `cl_allowdownload` in `q3_net_cvars.cpp`, read by `q3_remote.cpp` before a pack is fetched |
| menu.prefs.back | `BACK` | back | done | P |
| menu.cdkey.page | `CD KEY` | `CD Key:` typed, with `Please enter your CD Key`, `The CD Key appears to be valid, thank you`, `The CD Key is not valid` | not-taken | our design: no CD key; the player's own packs are read |
| menu.loadconfig.page | `LOAD CONFIG` | the `.cfg` files listed in columns with arrows; `No Files Found.`; GO runs the picked one | done | a shared page any game may open: the configs in the player's folders and at the top of the packs, a row each in name order, "No Files Found." when none; ENTER runs one and goes back (games/shooters_edge/menu/config_pages.cpp, tests/shooters_edge_q3_menu_test.cpp); one column, not the original's columns and arrows |
| menu.saveconfig.page | `SAVE CONFIG` | `Enter filename:` and SAVE writes the settings and binds to that file | done | a shared page: the name typed after "Enter filename:", ENTER or SAVE runs `writeconfig <name>` and goes back; nothing typed writes nothing (games/shooters_edge/menu/config_pages.cpp) |
| menu.demos.page | `DEMOS` | the recordings of this protocol listed in columns with arrows; `No Demos Found.` | done | `games/shooters_edge/menu/demos_page.cpp` (the folder and the packs' own, `docs/goals/M74g.md`) |
| menu.demos.buttons | `BACK` / `PLAY` | back, or the picked recording played | done | `games/shooters_edge/menu/demos_page.cpp` |
| menu.cinematics.page | `CINEMATICS` | the game's films | done | the page lists the films; a tier lit once its film is seen (`g_spVideos`), chosen ones played over it (`q3_fill_cinematics`, `q3_pages.cpp`; lab `se-q3-menu` picture `cinematics`); the rows from y 100, 30 apart, at full size as the game's own (`q3_look.cpp` kFilmsTop; tests/shooters_edge_q3_look_test.cpp) |
| menu.cinematics.idlogo | `ID LOGO` | the maker's logo film | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.intro | `INTRO` | the opening film | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier1 | `Tier 1` | the first tier's film, lit once the tier is won | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier2 | `Tier 2` | the second tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier3 | `Tier 3` | the third tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier4 | `Tier 4` | the fourth tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier5 | `Tier 5` | the fifth tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier6 | `Tier 6` | the sixth tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.tier7 | `Tier 7` | the seventh tier's | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.cinematics.end | `END` | the closing film, lit once the game is won | done | a row of the page, played by `cinematic` (`q3_pages.cpp`) |
| menu.mods.page | `MODS` | `Quake III Arena` and each mod folder by its description file; GO restarts into it | done | `games/shooters_edge/menu/games_page.cpp` (SELECT GAME lists the install's mods by folder name, `docs/goals/M74g.md`) |
| menu.ingame.page | the in-game page | ESCAPE in an arena: a framed column over the view | done | P, L |
| menu.ingame.start | `START` | opens the side to join | done | P (lit when the console knows `team`) |
| menu.ingame.addbots | `ADD BOTS` | opens ADD BOTS; grey unless this is the local server with bots on and not a single-player match | done | the in-game ADD BOTS row opens the page, dimmed while the console has no `addbot` (games/shooters_edge/games/q3/menu/q3_pages.cpp; tests/shooters_edge_q3_menu_test.cpp) |
| menu.ingame.removebots | `REMOVE BOTS` | opens REMOVE BOTS; grey as `ADD BOTS` | done | the in-game REMOVE BOTS row opens the page, dimmed while the match joined has no bot (games/q3/menu/q3_pages.cpp `fill_in_game`; tests/shooters_edge_q3_menu_test.cpp) |
| menu.ingame.teamorders | `TEAM ORDERS` | opens TEAM ORDERS; grey unless in a team game on a team | done | dimmed outside a team game or while the player watches (games/q3/hud/q3_roster.hpp, the match joined as the game screen draws it) |
| menu.ingame.setup | `SETUP` | opens SETUP | done | P |
| menu.ingame.serverinfo | `SERVER INFO` | opens SERVER INFO | done | `games/shooters_edge/games/q3/menu/q3_pages.cpp` (opens the shared SERVER SETTINGS page, `menu/server_page.cpp`, titled SERVER INFO) |
| menu.ingame.restart | `RESTART ARENA` | asks `RESTART ARENA?`, then starts the match again; grey unless this is the local server | done | asks `RESTART ARENA?`, YES runs `map_restart` on the window's own server (`games/shooters_edge/games/q3/menu/q3_pages.cpp`); lit wherever the window can host |
| menu.ingame.resume | `RESUME GAME` | closes the page | done | P |
| menu.ingame.leave | `LEAVE ARENA` | leaves the match for the main page | done | P |
| menu.ingame.exit | `EXIT GAME` | asks `EXIT GAME?`, then quits | done | P |
| menu.team.joinred | `JOIN RED` | grey outside a team game | done | grey outside a team game, worked out at each opening (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `fill_team`) |
| menu.team.joinblue | `JOIN BLUE` | grey outside a team game | done | as `JOIN RED` |
| menu.team.joingame | `JOIN GAME` | grey in a team game | done | grey in a team game (`games/shooters_edge/games/q3/menu/q3_pages.cpp`, `fill_team`) |
| menu.team.spectate | `SPECTATE` | watch the match | done | P |
| menu.addbots.page | `ADD BOTS` | the bots' names in a list of seven with arrows | done | the bots of `g_botsFile`'s list or scripts/bots.txt and every scripts/*.bot, sorted, in a BOT choice row (games/q3/menu/q3_bot_names.cpp); one name is shown at a time, not a column of seven |
| menu.addbots.skill | `Skill:` `I Can Win` to `Nightmare!` | the skill of the bot added | done | SKILL in the five words, BRING IT ON first (q3_pages.cpp `kBotSkills`); g_spSkill does not set the first pick |
| menu.addbots.team | `Team: ` `Free`, or `Red` / `Blue` | the side of the bot added | done | TEAM: RED and BLUE when g_gametype is 3 or more, else FREE alone (q3_pages.cpp `fill_add_bots`) |
| menu.addbots.buttons | `BACK` / `ACCEPT` | back, or the bot added | done | BACK, and ACCEPT runs `addbot <name> <skill> <team>` on the server this machine started (`hostline`, the window's own matches play there) and keeps the page open for the next bot |
| menu.removebots.page | `REMOVE BOTS` | the bots in the match in a list of seven with arrows | done | the match's bots in a BOT choice row, two of one name told apart (`Sarge#2`); one name shown at a time, not a column of seven |
| menu.removebots.buttons | `BACK` / `DELETE` | back, or the picked bot sent away | done | BACK, and DELETE runs `kickbot <bot>`: `clientkick <slot>` on the server this machine started (games/q3/client/q3_cvars.cpp `add_q3_roster_commands`); the page stays for the next |
| menu.teamorders.page | `TEAM ORDERS` | first who (`Everyone` or one of the team's bots), then what | done | WHO (Everyone and the bots on the player's side) and ORDER rows, GIVE ORDER says it and closes; the original's list held only Everyone (its side test never matched), ours lists the bots |
| menu.teamorders.ctf | the flag game's orders | `I Am the Leader`, `Defend the Base`, `Follow Me`, `Get Enemy Flag`, `Camp Here`, `Report`, `I Relinquish Command` | done | games/q3/hud/q3_roster.cpp `q3_order_names` (game type 4) |
| menu.teamorders.team | the team game's orders | `I Am the Leader`, `Follow Me`, `Roam`, `Camp Here`, `Report`, `I Relinquish Command` | done | the same, any other team game |
| menu.teamorders.says | what an order says | a team chat line: `i am the leader`, `<bot> defend the base`, `<bot> follow me`, `<bot> get enemy flag`, `<bot> camp here`, `<bot> report`, `<bot> roam`, `i stop being the leader` | done | `teamorder <who> <order>` says it with `say_team` (games/q3/hud/q3_roster.cpp `q3_order_line`; tests/shooters_edge_q3_game_screen_test.cpp) |
| menu.serverinfo.page | `SERVER INFO` | the joined server's settings, a name and a value a line | done | `games/shooters_edge/games/q3/net/q3_server_sheet.cpp` (`q3_sheet_from_info`: the joined server's info, the match's settings first, every other pair by its key under SERVER; `RemoteSheet::info` set by the join) |
| menu.serverinfo.add | `ADD TO FAVORITES` | the server kept among the favourites (not for the local server) | done | `games/shooters_edge/menu/server_page.cpp` (ADD TO FAVORITES, every game) runs `sb_favourite` (`games/shooters_edge/net/game_commands.cpp`): the joined server added to `sb_servers`, never the window's own |
| menu.connect.screen | the connecting screen | `Connecting to <server>`, the server's message of the day, then `Awaiting challenge...<n>`, `Awaiting connection...<n>`, `Awaiting gamestate...`, `Loading <map>` | done | `games/shooters_edge/games/q3/client/q3_connect.cpp` (the step lines over the menus' backdrop, `Loading <map>` once named), drawn through the shared join seam (`client/join/join_shown.hpp`, `GameScreen::draw_joining`); a refusal is told by the error box (`q3_error_box`) instead of a line here; the foot's message of the day came from the game's update server, which no client asks |
| menu.connect.download | a download's progress | `Downloading:` the file and percent, `Estimated time left:`, `Transfer rate:` in `<n> KB/Sec`, `(<n> of <m> copied)` | done | `games/shooters_edge/games/q3/client/q3_connect.cpp`: the file and its share, the time left, the bytes come and the rate, for a pack fetched from the server (`gen3_join_shown`) |
| menu.connect.password | `Password:` | typed on the connecting screen | not-taken | our design: the shared `password` setting holds it (Niclas 12-10) |
| menu.sound.move | the menus' sounds | a tick moving between rows, a click going in and out, a buzz at a row that cannot be used | done | `MenuTable::sounds` (main_menu.hpp): Quake III Arena's own (q3_pages.cpp): a page opened menu1, the focus moved or a row changed menu2, a page closed menu3, a dimmed row pressed menu4 (`GameMenu::take_blocked`); played by `play_menu_frame` |
| menu.cursor | the mouse pointer | the game's own arrow moved by the mouse over every page | done | `games/shooters_edge/games/q3/menu/q3_look.cpp`: `menu/art/3_cursor2` 32 screen px centred on the mouse over every page of the look (`OwnLook::pointer`, drawn last by `GameMenu::draw`); the window hides the system pointer meanwhile (client/window/main_calls.cpp) (tests/shooters_edge_q3_look_test.cpp) |

## The single-player game

The base game's campaign is a ladder of arenas kept by the menus, not by the rules: the arenas' list, what is won and at which skill, the awards counted, the films seen.


| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| sp.arenas | the arenas' list | read from the packs' arena files: each map's long name, bots, frag limit, game types and place in the ladder | done | `games/shooters_edge/games/q3/menu/q3_arenas.cpp` (`read_q3_arenas`) |
| sp.bots | the bots' list | read from the packs' bot files: each bot's name, figure and character | done | the menus read the packs' bot lists for each bot's name and figure (`q3_bot_names`, `q3_bot_model`; games/shooters_edge/games/q3/menu/q3_bot_names.cpp); a bot's character is the server's (the brain reads it) |
| sp.tiers | the ladder | a training arena, seven tiers of four arenas, and the final arena | done | `q3_ladder` (`games/shooters_edge/games/q3/menu/q3_postgame.cpp`): whole tiers of four, the training, the final |
| sp.unlock | tiers opened | a tier opens when every arena of the tier before is won; `ACCESS DENIED` until then | done | `q3_current_level`, `q3_tier_of` (`games/q3/menu/q3_postgame.cpp`), read by CHOOSE LEVEL (`games/shooters_edge/games/q3/menu/q3_pages.cpp`) |
| sp.skill | `g_spSkill 2` | the skill picked for the ladder, 1 to 5 | done | an archived setting of the window, 1 to 5, handed to the server with the arena (`games/q3/client/q3_cvars.cpp`, `q3_arena_line`) |
| sp.start | an arena started | the map as a single-player match: the arena's bots join one by one, the frag limit is the arena's | done | CHOOSE LEVEL's FIGHT and the end page's NEXT run `hostspmap <map>`: `spmap` on this machine's own server at `g_spSkill`, which takes this machine's player alone (`q3_this_machine`, games/q3/net/q3_net_server.cpp; client/listen/host_dedicated.cpp) |
| sp.scores | `g_spScores1` to `g_spScores5` | the best place reached on each arena, kept a skill | done | the place kept for the level at the skill played when better, `l<level>` (`q3_keep_place`, `q3_best_place`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.awards | `g_spAwards` | the six awards counted over every match: accuracy, impressive, excellent, gauntlet, frags, perfect | done | each award counted on, `a<medal>`, frags by the running total (`q3_report_awards`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.videos | `g_spVideos` | which tier films have been shown | done | `g_spVideos`, kept between sessions (`games/q3/client/q3_cvars.cpp`); set by `iamacheater`, the films themselves are `sp.tiervideo` |
| sp.selection | `ui_spSelection` | the arena the level select opens on | done | `ui_spSelection`, read as CHOOSE LEVEL first opens and kept as a tier or arena is picked (`games/shooters_edge/games/q3/menu/q3_pages.cpp`; `games/q3/client/q3_cvars.cpp`) |
| sp.reset | the game reset | every score, award and film forgotten | done | `menu_own newgame` (`q3_ladder_command`): `g_spScores1-5`, `g_spAwards`, `g_spVideos` emptied |
| sp.postgame.page | the end of a single-player match | the podium with the first three, the match's places listed `#<n>: <name> <score>` with `(tie)` | done | the stand with the first three named over the level, the places `#<n>: <name> <score>` three at a time with `(tie)` under `ui_spScoreboard` (`Q3PostgameScreen`, `q3_postgame_draw`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp; lab se-q3-menu `postgame-*`) |
| sp.postgame.awards | the awards presented | each award earned shown for two seconds by name (`Accuracy`, `Impressive`, `Excellent`, `Gauntlet`, `Frags`, `Perfect`) with its call and its count or percent | done | each award two seconds by name, its medal joining the row along the top with its count or percent, its call played (`q3_postgame_step`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.postgame.rules | what earns an award | accuracy at 50 percent or better; each impressive, excellent and gauntlet counted; frags by the hundred; perfect for a win with no death | done | `q3_report_awards` (games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.postgame.music | the result's music | the win tune or the loss tune, and "you win" or the winner's name called | done | the win tune or the loss tune (`music music/win.wav`, `music music/loss.wav`, `Q3PostgameScreen::music`), round and round while the screen is up; "you win" or the winner's name called once the stand is up (`q3_postgame_step`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.postgame.menu | `MENU` | back to the level select | done | `disconnect` then the single-player page (`Q3PostgameButton::menu`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp) |
| sp.postgame.again | `REPLAY` | the same arena again | done | the match restarted on the window's server (`hostline map_restart 0`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp, client/listen/host_dedicated.cpp) |
| sp.postgame.next | `NEXT` | the next arena, or the tier's film and the next tier when the tier is won | done | the following level by the ladder (`q3_ladder`, `q3_tier_won`, `q3_next_level`; games/shooters_edge/games/q3/menu/q3_postgame.cpp, tests/shooters_edge_q3_postgame_test.cpp); the tier's film is `sp.tiervideo` |
| sp.tiervideo | a tier's film | played once when its tier is won; the closing film after the final | done | after the awards of a win that closed a tier, its film once (`g_spVideos`), then CHOOSE LEVEL on the tier after; `end.roq` after the final (`q3_tier_film`, `games/shooters_edge/games/q3/menu/q3_postgame.cpp`) |
| sp.intermission-view | the winner's circle | the eye circles the podium while the awards are presented | done | the eye stays at the intermission spot looking at the stand (`view.intermission`); the game's own view does not circle either |
| sp.cheat.unlock | `iamacheater` | every tier opened | done | `iamacheater` (`games/q3/client/q3_cvars.cpp`, `q3_ladder_command`) |
| sp.cheat.medals | `iamamonkey` | a hundred of every award | done | `iamamonkey` (`games/q3/client/q3_cvars.cpp`, `q3_ladder_command`) |
| sp.cmd.levelselect | `levelselect` | opens the level select | done | `levelselect` opens CHOOSE LEVEL (`games/q3/client/q3_cvars.cpp`) |
| sp.cmd.postgame | `postgame <numbers>` | sent by the rules at a single-player match's end: opens the end page with the match's numbers | done | sent only to the player on the server's own machine (games/q3/net/q3_serve.cpp), read by the client (games/q3/client/q3_demo_play.cpp) and opened as `menu_own` (q3_report_line in games/q3/net/q3_remote.cpp, menu/own_screen.hpp) |
| sp.cmd.ui-cache | `ui_cache` | loads every menu picture ahead | not-taken | our design: no meaning in our program (a loading aid of the original's menus) |
| sp.cmd.ui-cinematics | `ui_cinematics` | opens CINEMATICS | done | `ui_cinematics` opens CINEMATICS (`games/q3/client/q3_cvars.cpp`) |
| sp.cmd.ui-teamorders | `ui_teamOrders` | opens TEAM ORDERS | done | q3_cvars.cpp: ui_teamOrders opens TEAM ORDERS (pushmenu orders) in a team game the player plays in, nothing otherwise (tests/shooters_edge_q3_game_screen_test.cpp) |
| sp.cmd.ui-cdkey | `ui_cdkey` | opens CD KEY | not-taken | our design: no CD key |
