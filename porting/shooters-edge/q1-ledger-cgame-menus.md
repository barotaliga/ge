# Quake and QuakeWorld ledger: the client's game and the menus (menu pages, effects, the screen)

WORKING AREA. One of the four halves of Quake's and QuakeWorld's ledger; the statuses, the counts
and the ledger's history are in the client half (`q1-ledger-client.md`).

The rows are Reader 1's, as the client half says (its section 3 and 5 and the temporary
entities), split off so each half matches the other games' ledgers.

## 3. Menu pages and their rows

Quake's menu (q1); the QuakeWorld client keeps main, options, keys, video, help and quit, and its
SINGLE PLAYER and MULTIPLAYER pages are only notices that it plays on the Internet. Ours: games/shooters_edge/menu/.

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C380 | Main (q1, qw) | SINGLE PLAYER, MULTIPLAYER, OPTIONS, HELP, QUIT | done | menu/main_menu.cpp, classic_view.cpp (the pack's own pictures); ours adds SELECT GAME and DEMOS |  |
| C381 | Single player: NEW GAME (q1) | start the campaign on start (asks first when a game runs) | done | menu/main_menu.cpp (newgame question, q1-sp-gaps.md B18) |  |
| C382 | Single player: LOAD, SAVE (q1) | twelve slots with the level name and kills | done | menu/main_menu.cpp, client/content/game_folder.cpp (B17 landed) |  |
| C383 | QW single player and multiplayer notices (qw) | pages that say QuakeWorld is for Internet play and where to find servers | not-taken | our pages do the real thing (servers page, host page) |  |
| C384 | Multiplayer: JOIN A GAME (q1) | the transport page, then the LAN or serial page, then the found games | done | menu/servers_page.cpp (LAN, masters and named servers) |  |
| C385 | Multiplayer: NEW GAME (q1) | host a game | done | menu/main_menu.cpp host page |  |
| C386 | Multiplayer: SETUP (q1) | Hostname, Your name, Shirt color, Pants color with the player picture, Accept Changes | done | menu/main_menu.cpp setup page (name, colours; applied at once) |  |
| C387 | Setup: Hostname row (q1) | the server name typed in setup | done | the setup page's first row shows sv_hostname (Quake's `hostname`, a synonym) beside it and opens the console (menu/main_menu.cpp; tests/shooters_edge_menu_test.cpp) | 3 |
| C388 | Setup: the coloured player picture (q1) | the figure in the chosen shirt and pants beside the rows | done | the figure (`gfx/menuplyr.lmp`) in its box (`gfx/bigbox.lmp`) under the rows, its shirt and pants ranges in the rows' colours as they change (menu/classic_art.cpp `player_in`, menu/classic_view.cpp; tests/shooters_edge_menu_test.cpp) | 3 |
| C389 | Net page: serial, modem, IPX, TCP/IP (q1) | choose a transport | not-taken | platform: one transport (UDP) |  |
| C390 | Serial and modem config pages (q1) | port, IRQ, baud, dial | not-taken | platform: DOS serial and modem |  |
| C391 | LAN config page (q1) | the port, search for local games, join a game at an address | done | menu/servers_page.cpp, connect |  |
| C392 | Game options: begin game, max players (q1) | start the hosted game, its size | done | host page START, MAX PLAYERS |  |
| C393 | Game options: game type, teamplay, skill (q1) | cooperative or deathmatch, team rule, difficulty names | done | host page GAME TYPE, TEAMPLAY, SKILL |  |
| C394 | Game options: frag limit, time limit (q1) | in steps, none at 0 | done | host page FRAG LIMIT, TIME LIMIT |  |
| C395 | Game options: episode and level (q1) | the map chosen by episode then level name, mission packs' lists too | done | games/shooters_edge/menu/episodes.hpp (the base game's seven, both mission packs' lists, long names; the list and its episodes by the maps the packs hold) and main_menu.cpp (EPISODE and LEVEL over the host page's MAP row, kept together: a new episode at its first level, a level sets the map, a map in a list sets them) | 3 |
| C396 | Search and server list (q1) | searching for LAN games, then the list to pick | done | menu/servers_page.cpp |  |
| C397 | Options (q1, qw) | Customize controls, Go to console, Reset to defaults, Screen size, Brightness, Mouse Speed, CD Music Volume, Sound Volume, Always Run, Invert Mouse, Lookspring, Lookstrafe, Video Options, Use Mouse | done | menu/main_menu.cpp options page (every row but Use Mouse) |  |
| C398 | Options: Use Mouse (q1, qw) | take the mouse in a window | not-taken | platform: the window always takes the mouse in play |  |
| C399 | Options: Use old status bar, HUD on left side (qw) | cl_sbar and cl_hudswap | done | games/shooters_edge/menu/main_menu.cpp: USE OLD STATUS BAR (`hud_sbar`) and HUD ON LEFT SIDE (`hud_swap`) toggles after LOOKSTRAFE on the options page; the side row toggles the column alone (docs/porting/client.md § Brought and left behind) | 3 |
| C400 | Keys (q1, qw) | attack, change weapon, jump / swim up, walk forward, backpedal, turn left, turn right, run, step left, step right, sidestep, swim up, swim down; two keys each, Enter to set, Backspace to clear | done | menu/controls_page.cpp |  |
| C401 | Keys: look up, look down, center view, mouse look, keyboard look (q1, qw) | five more rows of the classic page | done | menu/controls_page.cpp: LOOK UP, LOOK DOWN, CENTER VIEW, MOUSE LOOK, KEYBOARD LOOK; the classic look scrolls a page longer than the screen (menu/classic_view.cpp) | 3 |
| C402 | Video (q1, qw) | the mode list and test | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays); our video page holds the looks |  |
| C403 | Help (q1, qw) | the help pictures page by page, and the ordering screens | done | menu/classic_view.cpp (help0 to help5 from the pack) |  |
| C404 | Quit (q1, qw) | a box with one of the joke lines and y or n; the shareware ordering screen | done | games/shooters_edge/menu/main_menu.hpp (`quit_joke`: the eight jokes word for word), game_menu.cpp (one picked at random each time the box opens with a game loaded in its own look, Y quits, N or ESCAPE back), classic_view.cpp (the 24 x 4 box at 56, 76, the lines gold at x 64); the credits box and the text-mode ordering screen left behind (docs/porting/client.md § Brought and left behind) | 3 |

## Temporary entities (svc temp_entity)

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C456 | spike, superspike (0, 1) (both) | a nail hits a wall: sparks and a ricochet sound | done | games/q1/net/qw_client.cpp, world_draw.cpp |  |
| C457 | gunshot (2) (both) | bullet puffs (qw: with a count) | done | games/q1/net/qw_client.cpp |  |
| C458 | explosion (3) (both) | a rocket blast: particles, light, sound | done | client/world/world_draw.cpp |  |
| C459 | tarexplosion (4) (both) | the spawn's blast | done | client/world/world_draw.cpp |  |
| C460 | lightning1, lightning2, lightning3 (5, 6, 9) (both) | a bolt from an entity between two points (the shambler, the gun, Chthon) | done | client/world/world_draw.cpp (beams) |  |
| C461 | wizspike, knightspike (7, 8) (both) | the scrag's and the death knight's hits | done | client/world/world_draw.cpp |  |
| C462 | lavasplash (10) (both) | Chthon's lava splash | done | client/world/world_draw.cpp |  |
| C463 | teleport (11) (both) | the teleport sparkle | done | client/world/world_draw.cpp |  |
| C464 | explosion2 (12) (q1) | a blast in a range of palette colours (mission packs) | done | 512 specks taking the colour run in turn for 0.3 s and the blast's light, no sprite; in a .dem and the campaign (app/effects.cpp `explosion2`, client/effects/world_fx.cpp; tests as C423) | 3 |
| C465 | beam (13) (q1) | a grappling beam between two points | done | read in a .dem and the campaign and drawn as a bolt of the game's own `progs/beam.mdl` when its model list has it (a mission pack's), else the lightning's (client/effects/world_fx.cpp) | 3 |
| C466 | implosion, railtrail (14, 15) (q1) | effects behind a build switch the stock release leaves off | not-taken | not in the stock build |  |
| C467 | blood (12) (qw) | blood with a count | done | games/q1/net/qw_client.cpp |  |
| C468 | lightningblood (13) (qw) | blood where the bolt hits | done | games/q1/net/qw_client.cpp |  |

## 5. The screen and the view

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C469 | Status bar (both) | health with the face and its pain and power looks, armour, ammo, the weapons owned with the one in hand lit, the four ammo counts, keys, powerups, the sigils | done | games/shooters_edge/hud (hud_style classic, the pack's pictures) |  |
| C470 | Status bar in deathmatch (both) | the frag boxes of the top players beside the bar | done | games/shooters_edge/hud |  |
| C471 | Solo panel on TAB (q1) | monsters, secrets, time and level name in single player | done | client/hud/scores.cpp (q1-sp-gaps.md B10, B16) |  |
| C472 | Deathmatch scoreboard (both) | every player's colours, frags and name (qw: ping, loss, time, team, spectators) | done | menu/scoreboard.cpp, score_modern.cpp |  |
| C473 | Team scoreboard (qw) | teams with their total frags and players | done | menu/scoreboard.cpp (+showteamscores) |  |
| C474 | Intermission screen (both) | COMPLETED, time, secrets and kills pictures; the scoreboard in deathmatch | done | menu/level_screens.cpp (B7 landed) |  |
| C475 | Intermission camera (both) | the view at the level's camera with the idle sway, no weapon | done | client/listen/listen.cpp (B9 landed) |  |
| C476 | Finale screen (both) | the episode's text typed out over the view, the finale title | done | menu/level_screens.cpp (B8 landed) |  |
| C477 | Centre print (both) | centred lines, a third of the way down, held scr_centertime | done | games/shooters_edge/classic/app/look.cpp (B11 landed) |  |
| C478 | Notify lines (both) | the newest console lines at the top for con_notifytime | done | engine/console/view.cpp |  |
| C479 | Chat input line (both) | say: or say_team: typed at the top | done | engine/console/talk.cpp |  |
| C480 | Console (both) | slides down, scrollback with Page Up and Down, history, Tab completion, the pack's console background and version | done | engine/console/view.cpp, menu/classic_console.cpp |  |
| C481 | Loading plaque (both) | LOADING over the screen while a map loads | done | client/listen/campaign_view.cpp (B21 landed) |  |
| C482 | Pause picture (both) | PAUSED in the middle | done | client/hud/scores.cpp (showpause) |  |
| C483 | Net and turtle icons (both) | a warning when the server is silent, and a slow-frame turtle | done | client/hud/trouble_icons.cpp: the turtle and the net picture in the view's corner; net/remote.cpp remote_net_trouble (Quake 0.3 s silent, QuakeWorld 63 unacknowledged) | 3 |
| C484 | Disc icon (q1) | shown while reading files | not-taken | files load in the background |  |
| C485 | Crosshair (both) | a plus in the middle | done | engine/hud/crosshair.cpp |  |
| C486 | Frame rate (qw) | show_fps in the corner | done | scr_showfps |  |
| C487 | Net graph (qw) | per-packet bars of lag and loss | done | engine/hud/net_graph.hpp |  |
| C488 | Download progress (qw) | the file name and a bar while downloading | done | net/remote.cpp remote_foot: the file's name, its share and size and a bar at the console's foot while it downloads | 3 |
| C489 | Damage tint (both) | a red to amber flash by how much armour took | done | games/shooters_edge/classic/app/effects.cpp (B5 landed) |  |
| C490 | Bonus flash (both) | a gold flash on a pickup | done | games/shooters_edge/classic/app/effects.cpp (B3 landed) |  |
| C491 | Contents tints (both) | water, slime and lava colour the view | done | games/shooters_edge/classic/app/effects.cpp (B6 landed) |  |
| C492 | Powerup tints (both) | quad blue, pentagram red, ring grey, suit green | done | games/shooters_edge/classic/app/effects.cpp (B2 landed) |  |
| C493 | View bob, roll, kick (both) | the stride's bob, the side roll, the hit kick | done | engine/camera/cvars.cpp |  |
| C494 | Idle sway (both) | the view drifts in three axes by v_idlescale (the intermission's too) | done | engine/camera/cvars.cpp (the shape fixed, see the v_i rows) |  |
| C495 | Weapon bob and drift (both) | the held weapon bobs and lags the turn | done | engine/viewmodel, client/view/present.cpp |  |
| C496 | Step smoothing (both) | the eye eases up a stair instead of jumping | done | engine/camera (first-person rig) |  |
| C497 | Pitch drift (q1) | walking with keys levels the view toward the slope | done | genres/shooter/controls.cpp (B20 landed) |  |
| C498 | Death view (both) | the view rolls 80 and drops, the weapon gone | done | client/view/present.cpp (B10 landed) |  |
| C499 | Chase camera (q1) | chase_active behind yourself | done | cam_thirdperson |  |
| C500 | Spectator tracking (qw) | a spectator rides a player (jump cycles), tracks the top fragger | done | client/demos/demo_eyes.cpp, demo_autotrack.hpp; joined to a server, attack and jump pick by hand: games/q1/net/qw_follow.cpp `follow_by_hand` (M64 B95) |  |
| C501 | Dynamic lights and trails (both) | rocket, grenade and blood trails; muzzle, quad and pentagram glows; flag glows (qw) | done | client/world/world_draw.cpp, games/shooters_edge/classic/app/effects.cpp |  |
| C502 | Skins (qw) | player skins downloaded, colour-translated by top and bottom colour | done | games/shooters_edge/classic/app/look.cpp, games/q1/net/qw_client.cpp |  |
| C503 | Prediction (qw) | your own move predicted, the others' run ahead | done | net/remote.cpp |  |
| C504 | Ambient sound (both) | water and sky loops by the leaf you stand in | done | games/shooters_edge/sound/ambience.cpp |  |
| C505 | Demo loop at start (q1) | demo1 to demo3 played full screen until a key brings the menu | done | client/window/main.cpp (B15 landed) |  |
| C506 | Demos: .dem recorded and played (q1) | a single-player recording with its signon | done | games/q1/client/q1_convert_single.cpp, q1_convert_single_out.cpp |  |
| C507 | Demos: .qwd recorded and played (qw) | a client recording of a QuakeWorld game | done | net/match_record.hpp, client/demos/demo_playback.cpp |  |
| C508 | Screenshot files (both) | quakeNN.pcx (GL: .tga) in the game folder | done | engine/capture/screenshot.cpp (our own format and folder) |  |
| C509 | Static loops of one file merged (both) | every torch or hum of one sound heard as one voice, its ears summed and each held to full | done | client/demos/demo_sound.cpp, games/shooters_edge/games/q1/defs/q1_static_merge.hpp (q1_static_merge) |  |
| C510 | Stuffed lines run in the console (qw) | what a server stuffs that the client does not answer itself (an alias, `echo`, a setting) runs in the console as the server's: only the commands a game lets a server run and the server's own settings; found while C414 read done with the lines dropped | done | games/q1/net/qw_client.cpp (`to_run`), net/remote.cpp (`remote_run_stuffed`) |  |

Count: 510 rows, 349 done, 0 missing, 161 not-taken.
