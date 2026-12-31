# Quake III Arena ledger: the client engine

Reference: repository niclaslindstedt/quake3, commit 7509b2878e4a1d4d3c876d75b6cb4f3c313e6333.

This half: THE CLIENT ENGINE. The client (console, keys and binds, input, connection, demos, the
film player, the screen), the renderer's settings and commands (not its drawing), the client-facing
parts of the common layer (the console command and setting systems, the file system, the key
names) and the sound system's settings and commands. The client game, the menus, the game rules
and the server are other readers' halves.

Ours is judged at origin/main with Quake III Arena the game loaded (`fs_basegame q3`): the shared
console and client plus the game's own layer (`games/shooters_edge/games/q3/client/q3_cvars.cpp`). A
name another game's layer has (Quake's or Quake II's) does not count: it is not there while this
game is loaded. Names are matched without regard to case, as the game does.

Status: `done` (found in our tree, the file named), `missing` (the note starts with its rank: 1
noticed at once, 2 sometimes, 3 rare or cosmetic), `not-taken` (a doc decides it, or it has no
meaning in our program).

Not in the folders this half read, so not listed here: the platform layers' settings and
commands (`in_mouse`, `in_joystick`, `in_midi`, `in_restart`, the joystick's settings, the
network's `net_` settings, the system's `sys_` and `vid_` ones), and the game's default key
layout, which is the `default.cfg` inside the game's first pack and not part of the program.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-04, against main `46493c8f7`: 278 (1 at rank 1, 32 at rank 2, 245 at rank 3).

## Client settings

Every setting the client itself registers (the renderer's, the sound's, the common layer's and the
file system's have their own tables below).


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.cl_yawspeed | `cl_yawspeed 140` | Degrees a second the turn keys turn | done | `genres/shooter/controls.cpp` |
| cvar.cl_pitchspeed | `cl_pitchspeed 140` | Degrees a second the look-up and look-down keys pitch | done | 140 with this game loaded (games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.cl_anglespeedkey | `cl_anglespeedkey 1.5` | How much faster the turn keys turn while the speed key is held | done | `genres/shooter/controls.cpp` |
| cvar.cl_run | `cl_run 1` | Always run; the speed key then walks | done | `genres/shooter/controls.cpp` |
| cvar.sensitivity | `sensitivity 5` | Mouse speed | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting's default is 5 while this game is loaded |
| cvar.cl_mouseaccel | `cl_mouseAccel 0` | Mouse acceleration: sensitivity grows with the mouse's speed | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `m_accel`, read by the game's own rule (`genres/shooter/mouse_feel.cpp`, `AccelRule::per_whole_ms`: the counts over the frame's whole milliseconds, added to the sensitivity) while this game is loaded (tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.cl_freelook | `cl_freelook 1` | The mouse always looks up and down, no look key needed | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `freelook`; the menu's FREE LOOK row is live |
| cvar.cl_showmouserate | `cl_showmouserate 0` | Prints the mouse's rate and the accelerated sensitivity each frame | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.m_pitch | `m_pitch 0.022` | Degrees of pitch a mouse count at sensitivity 1; negative inverts | done | `genres/shooter/controls.cpp` |
| cvar.m_yaw | `m_yaw 0.022` | Degrees of yaw a mouse count at sensitivity 1 | done | `genres/shooter/controls.cpp` |
| cvar.m_forward | `m_forward 0.25` | How far the mouse's up and down moves you when it does not look | done | games/q3/client/q3_cvars_names.cpp add_q3_mouse_moves: the game's own (0.25, a 127th of a held key a step), written to the move's m_forward in its unit |
| cvar.m_side | `m_side 0.25` | How far the mouse's sideways move sidesteps while the strafe key is held | done | as m_forward: the game's own (0.25), written to the move's m_side |
| cvar.m_filter | `m_filter 0` | Each frame's mouse move averaged with the last | done | `genres/shooter/mouse_feel.cpp` |
| cvar.cl_maxpackets | `cl_maxpackets 30` | The most packets a second sent to the server (held to 15..125) | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (the game's spelling of `cl_c2spps`), read by `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cvar.cl_packetdup | `cl_packetdup 1` | How many earlier moves each packet repeats against loss (0..5) | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, read by `games/shooters_edge/games/q3/net/q3_remote.cpp` (held to 0..5) |
| cvar.cl_timenudge | `cl_timeNudge 0` | Milliseconds the drawn time is moved against the server's (-30..30) | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, the drawn time moved in `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cvar.cl_timeout | `cl_timeout 200` | Seconds of a server's silence before the connection is dropped | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (200 with this game loaded; 0 never), read by `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cvar.cl_nodelta | `cl_nodelta 0` | Asks the server for whole snapshots, never deltas | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, read by `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cvar.cl_allowdownload | `cl_allowDownload 0` | Whether files the server names and the client lacks are fetched from it | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; off, a level lacked ends the join naming the setting (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cvar.cl_maxping | `cl_maxPing 800` | The highest ping a server may have to be listed by the browser | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; servers slower are left out of the console's lists (`games/shooters_edge/games/q3/net/q3_remote_words.cpp`) |
| cvar.cl_serverstatusresendtime | `cl_serverStatusResendTime 750` | Milliseconds before a server's status is asked again | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; `serverstatus` asks again at that gap while no answer has come (`games/shooters_edge/net/serverstatus.cpp`) |
| cvar.cl_motd | `cl_motd 1` | Whether the message of the day is asked of the update server on a connect | not-taken | our design (triage 2026-12-05): id's update server is gone; nothing to ask. |
| cvar.cl_motdstring | `cl_motdString ""` | The message of the day received, read-only | not-taken | our design (triage 2026-12-05): id's update server is gone; nothing to ask. |
| cvar.cl_anonymous | `cl_anonymous 0` | Sent with the key check and in user info | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; sent in the join's user info (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cvar.rconpassword | `rconPassword ""` | The password `rcon` sends | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `rcon_password` |
| cvar.rconaddress | `rconAddress ""` | The server `rcon` goes to while not connected | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (the game's spelling of `rcon_address`) |
| cvar.activeaction | `activeAction ""` | A command line run once, on the first frame the game is active | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; run as the player's own once the player is in the level, then emptied (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cvar.timedemo | `timedemo 0` | With 1, a demo plays every frame as fast as it can and reports frames a second at its end | done | `games/shooters_edge/client/demos/demo_playback.cpp`: `timedemo 1` times every demo played after it until `timedemo 0`; `timedemo <demo>` still times that one; no word says which it is |
| cvar.cl_avidemo | `cl_avidemo 0` | Frames a second a demo is stepped at while every frame is written as a screenshot | not-taken | our design (Niclas 2026-12-12): a demo is exported as a video from the command line (client/demos/demo_video.cpp) |
| cvar.cl_forceavidemo | `cl_forceavidemo 0` | The same stepping and screenshots while playing live | not-taken | our design (Niclas 2026-12-12): as cl_avidemo |
| cvar.cl_freezedemo | `cl_freezeDemo 0` | Holds a playing demo on its frame | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting holds the demo through our `demo_pause 1`/`0` (`genres/shooter/demo_transport.cpp`) |
| cvar.nextdemo | `nextdemo ""` | A command run when a demo or film ends (the demo loop) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`; run and cleared when a recording plays to its end (`games/shooters_edge/client/chat/team_chat.cpp` `demo_event`; tests/shooters_edge_team_chat_test.cpp) |
| cvar.cl_shownet | `cl_shownet 0` | Prints each server message's size (1), its parts (2) or its entities (3) | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; the lines are the client end's notes (`kits/gen3/client_end_impl.hpp`: "in: message N, B bytes", what it carried at 2, its entities at 3) |
| cvar.cl_showsend | `cl_showSend 0` | Prints each packet sent and the moves in it | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; `kits/gen3/client_end_impl.hpp` ("out: message N, B bytes, M moves") |
| cvar.cl_showtimedelta | `cl_showTimeDelta 0` | Prints the drift between the client's clock and the server's | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`; `games/shooters_edge/games/q3/net/q3_remote.cpp` ("time delta <ms>" as each snapshot comes) |
| cvar.cl_debugmove | `cl_debugMove 0` | Draws the mouse's moves on the debug graph (1 yaw, 2 pitch) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_noprint | `cl_noprint 0` | Nothing is printed to the console | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_conxoffset | `cl_conXOffset 0` | Moves the console's and the notify lines' text right | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.con_notifytime | `con_notifytime 3` | Seconds a line stays at the top of the screen | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `con_notify_time`, 3 by default while this game is loaded (tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.scr_conspeed | `scr_conspeed 3` | How fast the console slides | done | `games/shooters_edge/client/window/game_start.cpp` (each game's own default) |
| cvar.r_ingamevideo.client | `r_inGameVideo 1` | Whether films play on surfaces inside a level | done | the same setting as cvar.r_ingamevideo (games/shooters_edge/classic/gen3_map_cvars.cpp) |
| cvar.cg_autoswitch | `cg_autoswitch 1` | Registered early for the menus: switch to a weapon picked up | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting `cg_autoswitch` (1), read by the join's own hand and told to the server in the player's info |
| cvar.cg_viewsize | `cg_viewsize 100` | Registered early for the menus: the view's share of the screen | done | row M87: the spelling of the game's own `viewsize` (games/q3/client/q3_cvars_screen.cpp), the view drawn smaller by the shared view_rect |
| cvar.timegraph | `timegraph 0` | Draws the frame time on the debug graph (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `scr_timegraph`, drawn over the game's own screen (`games/shooters_edge/games/q3/client/q3_game_screen.cpp`; tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.debuggraph | `debuggraph 0` | Draws the debug graph (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `scr_debuggraph`, drawn over the game's own screen (`q3_game_screen.cpp`) |
| cvar.graphheight | `graphheight 32` | The debug graph's height (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `scr_debuggraph_height` |
| cvar.graphscale | `graphscale 1` | The debug graph's scale (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `scr_debuggraph_scale` |
| cvar.graphshift | `graphshift 0` | The debug graph's zero line (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `scr_debuggraph_shift` |
| cvar.cl_currentserveraddress | `cl_currentServerAddress` | Set to the address a `connect` names, for the menus | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (only the game writes it), written by `games/shooters_edge/games/q3/net/q3_remote.cpp` as a join starts |
| cvar.cl_downloadname | `cl_downloadName` | The file being fetched, for the connect screen | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (only the game writes it), written by `games/shooters_edge/games/q3/net/q3_remote.cpp` (`tell_fetch`) while a pack comes, empty after |
| cvar.cl_downloadsize | `cl_downloadSize` | The fetched file's size, for the connect screen | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (only the game writes it), written by `games/shooters_edge/games/q3/net/q3_remote.cpp` once the first block told it |
| cvar.cl_downloadcount | `cl_downloadCount` | Bytes fetched so far, for the connect screen | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (only the game writes it), written by `games/shooters_edge/games/q3/net/q3_remote.cpp` as blocks come |
| cvar.cl_downloadtime | `cl_downloadTime` | When the fetch began, for the connect screen's rate | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (only the game writes it), written by `games/shooters_edge/games/q3/net/q3_remote.cpp` (the game clock's milliseconds when the fetch began) |
| cvar.com_errormessage | `com_errorMessage` | The last drop's reason, shown by the menu after a drop | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` (the setting), set on a drop by `games/shooters_edge/games/q3/net/q3_remote.cpp`, shown over the main page until a key by `games/shooters_edge/games/q3/menu/q3_error_box.cpp` |
| cvar.ui_singleplayeractive | `ui_singlePlayerActive 0` | Set to 0 by connect, reconnect and disconnect: leaves the single-player ladder | not-taken | our design: in Quake III Arena nothing on the client sets it or reads it (only the Team Arena menus do); the window's server holds it, `ui_singlePlayerActive` on the dedicated server (cvar.ui_singleplayeractive in the server ledger) |
| cvar.sv_killserver | `sv_killserver 1` | Set by connect and by playing a demo: ends the local server first | done | joining or playing a demo ends the window's own game (`games/shooters_edge/net/remote.cpp`, `games/shooters_edge/client/demos/demo_playback.cpp`); no setting by the name |

## Client commands

Each held button is one row: `+name` starts it and `-name` ends it.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cmd.centerview | `centerview` | Levels the view's pitch | done | `genres/shooter/controls.cpp` |
| cmd.moveup | `+moveup` / `-moveup` | Jump, swim up | done | `genres/shooter/controls.cpp` |
| cmd.movedown | `+movedown` / `-movedown` | Crouch, swim down | done | `genres/shooter/controls.cpp`; sent as the game's down move (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.left | `+left` / `-left` | Turn left (sidestep while the strafe key is held) | done | `genres/shooter/controls.cpp` |
| cmd.right | `+right` / `-right` | Turn right | done | `genres/shooter/controls.cpp` |
| cmd.forward | `+forward` / `-forward` | Move forward | done | `genres/shooter/controls.cpp` |
| cmd.back | `+back` / `-back` | Move back | done | `genres/shooter/controls.cpp` |
| cmd.lookup | `+lookup` / `-lookup` | Pitch the view up by key | done | `genres/shooter/controls.cpp` |
| cmd.lookdown | `+lookdown` / `-lookdown` | Pitch the view down by key | done | `genres/shooter/controls.cpp` |
| cmd.strafe | `+strafe` / `-strafe` | While held the turn keys and the mouse sidestep | done | `genres/shooter/controls.cpp` |
| cmd.moveleft | `+moveleft` / `-moveleft` | Sidestep left | done | `genres/shooter/controls.cpp` |
| cmd.moveright | `+moveright` / `-moveright` | Sidestep right | done | `genres/shooter/controls.cpp` |
| cmd.speed | `+speed` / `-speed` | Walk while held (run when `cl_run` is 0) | done | `games/shooters_edge/games/q3/net/q3_remote.cpp`: a move at a walk carries the walking bit and asks for half the run at most; the walk read off `cl_run` and `+speed` (`games/shooters_edge/net/remote.cpp`) |
| cmd.attack | `+attack` / `-attack` | Fire | done | `genres/shooter/controls.cpp`, `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cmd.button0 | `+button0` / `-button0` | Fire, by its button number | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `+attack` |
| cmd.button1 | `+button1` / `-button1` | The talk button: the chat balloon over the player | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` registers `+button1`; and the move sent while the console, a menu or a chat line has the keys carries the talk bit, with no any-key bit (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button2 | `+button2` / `-button2` | Use the held item (the medkit, the teleporter) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: `+button2` runs our `+use` |
| cmd.button3 | `+button3` / `-button3` | Gesture (taunt) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: `+button3` runs our `+gesture`; a join's moves carry the bit (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button4 | `+button4` / `-button4` | The walking bit, by its number | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button5 | `+button5` / `-button5` | Button bit 5 (the mission pack's "affirmative") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button6 | `+button6` / `-button6` | Button bit 6 ("negative") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button7 | `+button7` / `-button7` | Button bit 7 ("get the flag") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button8 | `+button8` / `-button8` | Button bit 8 ("guard the base") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button9 | `+button9` / `-button9` | Button bit 9 ("patrol") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button10 | `+button10` / `-button10` | Button bit 10 ("follow me") | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button11 | `+button11` / `-button11` | Button bit 11, free for a mod | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button12 | `+button12` / `-button12` | Button bit 12, free for a mod | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button13 | `+button13` / `-button13` | Button bit 13, free for a mod | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.button14 | `+button14` / `-button14` | Button bit 14, free for a mod | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the numbered button held in every join's moves; one pressed and let go between two moves still reaches the next (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| cmd.mlook | `+mlook` / `-mlook` | Mouse look while held (when free look is off) | done | `genres/shooter/controls.cpp` |
| cmd.any-key-bit | (any key down) | A key held with no menu up sets the "any key" bit in the move, which respawns a dead player and leaves an intermission | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (a button or a movement key held) |
| cmd.toggleconsole | `toggleconsole` | Opens or closes the console | done | `engine/console/view.cpp` |
| cmd.messagemode | `messagemode` | Opens a chat line to everyone (prompt `say:`) | done | `engine/console/talk.cpp` |
| cmd.messagemode2 | `messagemode2` | Opens a chat line to the team (prompt `say_team:`) | done | `engine/console/talk.cpp` |
| cmd.messagemode3 | `messagemode3` | Opens a chat line to the player under the crosshair (sent as `tell <number>`) | done | games/q3/client/q3_cvars_names.cpp: messagemode3 is Quake III's own (add_command_own -> chat_target): ConsoleView::open_chat_to(<client>, <name>) for the HUD's crosshair target within the last second; Enter sends tell <client> "text" (net/window_words.cpp ChatTo::one) (tests/shooters_edge_q3_game_screen_test.cpp) |
| cmd.messagemode4 | `messagemode4` | Opens a chat line to the player who last hurt you | done | games/q3/client/q3_cvars_names.cpp: messagemode4 (synonym of chat_attacker) opens the chat line to q3_hud_last_attacker, sent as tell <client> (tests/shooters_edge_q3_game_screen_test.cpp) |
| cmd.clear | `clear` | Empties the console | done | `engine/console/view.cpp` |
| cmd.condump | `condump <filename>` | Writes the console's text to a file | done | `engine/console/view.cpp` (ours names it `condump.txt` when no name is given) |
| cmd.bind | `bind <key> [command]` | Binds a key, or prints its bind | done | `engine/console/console_binds.cpp` |
| cmd.unbind | `unbind <key>` | Clears a key | done | `engine/console/console_binds.cpp` |
| cmd.unbindall | `unbindall` | Clears every key | done | `engine/console/console_binds.cpp` |
| cmd.bindlist | `bindlist` | Lists every bound key | done | `engine/console/console_binds.cpp` |
| cmd.cmd | `cmd <line>` | Sends the line to the server as a client command | done | `games/shooters_edge/net/game_commands.cpp`, sent by `games/shooters_edge/games/q3/net/q3_module.cpp` |
| cmd.unknown-forward | (a word no command or setting has) | While connected it is sent to the server as a client command (`team red`, `kill`, `follow`); otherwise `Unknown command "<word>"` | done | `engine/console/console.hpp` (`set_unknown`), `games/shooters_edge/games/q3/net/q3_module.cpp` |
| cmd.configstrings | `configstrings` | Lists the config strings the server sent, numbered | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (each set string numbered, then their count) |
| cmd.clientinfo | `clientinfo` | Prints the connection state, the server and the user info | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (the state, the server, the user info a pair a line) |
| cmd.snd_restart | `snd_restart` | Starts the sound system again | done | `games/shooters_edge/client/sound/menu_sound.cpp` (says it is not needed: sound settings apply at once) |
| cmd.vid_restart | `vid_restart` | Starts the renderer again so latched video settings apply | done | `games/shooters_edge/client/window/window_cvars.cpp` (says it is not needed: video settings apply at once) |
| cmd.disconnect | `disconnect` | Leaves the server or stops the demo | done | `games/shooters_edge/net/remote.cpp` |
| cmd.record | `record [demoname]` | Starts recording; with no name the first free of demo0000..demo9999 | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, `games/shooters_edge/client/listen/listen_record.cpp` |
| cmd.stoprecord | `stoprecord` | Stops recording | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` (a synonym of `stop`) |
| cmd.demo | `demo <demoname>` | Plays a demo | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` (a synonym of `playdemo`) |
| cmd.cinematic | `cinematic <file.roq> [1 or 2]` | Plays a film full screen | done | `games/shooters_edge/client/content/game_folder.cpp`: `cinematic <file>` plays a film of the game's through the window's player (`games/shooters_edge/client/content/cinematic.cpp`); the words 1 and 2 after the name are the rows `cin.hold` and `cin.loop` |
| cmd.connect | `connect <server>` | Joins a server, port 27960 when none is given | done | `games/shooters_edge/net/remote.cpp`, `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| cmd.reconnect | `reconnect` | Joins the last server again | done | `games/shooters_edge/net/remote.cpp` |
| cmd.localservers | `localservers` | Broadcasts for servers on the local network and lists them to the menus | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (the LAN on the game's four ports; each server that answers a line, then the count) |
| cmd.globalservers | `globalservers <master# 0-1> <protocol> [keywords]` | Asks a master server for its list | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (the master numbered in `sb_masters`; "No master server address given." when there is none) |
| cmd.rcon | `rcon <command>` | Sends a command to the server's console by the password set | done | `games/shooters_edge/games/q1/net/qw_admin.cpp` |
| cmd.setenv | `setenv <name> [value]` | Sets or prints an environment variable of the process (for 3D card drivers) | not-taken | our design: no driver reads environment variables set from the console |
| cmd.ping | `ping <server>` | Pings one server for the menus' list | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (one server, a line with its ping) |
| cmd.serverstatus | `serverstatus [server]` | Prints a server's settings and its players (number, score, ping, name) | done | `games/shooters_edge/net/serverstatus.cpp` (asked with `getstatus` when this game is loaded, `statusResponse` read) |
| cmd.showip | `showip` | Prints this computer's addresses | done | `engine/net/net_commands.cpp` |
| cmd.fs_openedlist | `fs_openedList` | Prints the names of the packs opened | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `path`, which lists the packs opened |
| cmd.fs_referencedlist | `fs_referencedList` | Prints the names of the packs the game has read from | done | `games/shooters_edge/games/q3/net/q3_remote_words.cpp` (the packs the level joined is played out of) |
| cmd.model | `model [name]` | Sets the figure and the head together, or prints "model is set to <name>" | done | the `model` setting (`games/shooters_edge/client/window/settings.cpp`); the head always follows it (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |

## Renderer settings

Every `r_` setting the renderer registers, with its default. "Latched" ones take effect at the
next `vid_restart`. Ours draws through one GPU layer (`docs/rendering.md`), so the settings of
the 1999 OpenGL driver have nothing to set; a setting that changes the picture a player sees is
`missing` until ours answers the name.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.r_gldriver | `r_glDriver <the system's OpenGL library>` | Which OpenGL driver library is loaded (latched) | not-taken | our design: one GPU layer picks the backend (`docs/rendering.md`, `engine/gpu/`) |
| cvar.r_allowextensions | `r_allowExtensions 1` | Whether any OpenGL extension is used (latched) | not-taken | our design: no OpenGL extensions (`docs/rendering.md`) |
| cvar.r_ext_compressed_textures | `r_ext_compressed_textures 0` | Textures compressed on the card (latched) | not-taken | our design: no OpenGL extensions (`docs/rendering.md`) |
| cvar.r_ext_gamma_control | `r_ext_gamma_control 1` | Brightness set through the display's gamma ramp (latched) | not-taken | our design: `vid_hwgamma` chooses that (`engine/platform/window_cvars.cpp`) |
| cvar.r_ext_multitexture | `r_ext_multitexture 1` | Two textures a pass (latched) | not-taken | our design: no OpenGL extensions (`docs/rendering.md`) |
| cvar.r_ext_compiled_vertex_array | `r_ext_compiled_vertex_array 1` | Locked vertex arrays (latched) | not-taken | our design: no OpenGL extensions (`docs/rendering.md`) |
| cvar.r_ext_texture_env_add | `r_ext_texture_env_add 1` | Additive texture blending in one pass (latched; 0 on Linux) | not-taken | our design: no OpenGL extensions (`docs/rendering.md`) |
| cvar.r_picmip | `r_picmip 1` | How many times the textures are halved (0..16, latched) | done | row M87: the classic look's r_picmip at the game's default 1 (games/shooters_edge/games/q3/client/q3_cvars.cpp); past 4 it draws as 4 |
| cvar.r_roundimagesdown | `r_roundImagesDown 1` | Odd-sized textures rounded down to a power of two, not up (latched) | not-taken | our design: textures keep their own size |
| cvar.r_colormiplevels | `r_colorMipLevels 0` | Tints each mip level a colour, to see them (latched) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_detailtextures | `r_detailtextures 1` | Whether shader stages marked as detail are drawn (latched) | done | gen3_map_cvars.cpp -> MaterialOptions::detail_stages: detail stages dropped as read |
| cvar.r_texturebits | `r_texturebits 0` | Texture colour depth, 16 or 32 (latched) | not-taken | our design: textures are always full colour |
| cvar.r_colorbits | `r_colorbits 0` | The screen's colour depth (latched) | not-taken | our design: the display's own depth |
| cvar.r_stereo | `r_stereo 0` | A stereo (3D glasses) picture (latched) | not-taken | our design: no stereo output |
| cvar.r_stencilbits | `r_stencilbits 8` | Stencil buffer depth, needed by stencil shadows (latched; 0 on Linux) | not-taken | our design: the frame's targets are fixed (`docs/rendering.md`) |
| cvar.r_depthbits | `r_depthbits 0` | Depth buffer depth (latched) | not-taken | our design: the frame's targets are fixed (`docs/rendering.md`) |
| cvar.r_overbrightbits | `r_overBrightBits 1` | How far the picture is brightened past full by the gamma ramp (latched) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: read with the next map into MaterialLook::display_bits and light_scale, at most 2 (q3_material_look) |
| cvar.r_ignorehwgamma | `r_ignorehwgamma 0` | Never touch the display's gamma ramp (latched) | done | `vid_hwgamma` the other way round, by this name while the game is loaded (games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.r_mode | `r_mode 3` | The video mode by number, 3 is 640x480, -1 the custom size (latched) | done | the game's table onto `vid_geometry` in a window and the display's mode of that size in full screen (`games/shooters_edge/classic/gen3_video_modes.hpp`, games/shooters_edge/classic/video_modes.cpp, tests/classic_video_modes_test.cpp) |
| cvar.r_fullscreen | `r_fullscreen 1` | Full screen or a window (latched) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `vid_fullscreen` |
| cvar.r_customwidth | `r_customwidth 1600` | Width when `r_mode` is -1 (latched) | done | the size `r_mode -1` takes (games/shooters_edge/classic/video_modes.cpp, tests/classic_video_modes_test.cpp) |
| cvar.r_customheight | `r_customheight 1024` | Height when `r_mode` is -1 (latched) | done | the size `r_mode -1` takes (games/shooters_edge/classic/video_modes.cpp, tests/classic_video_modes_test.cpp) |
| cvar.r_customaspect | `r_customaspect 1` | The pixels' shape when `r_mode` is -1 (latched) | not-taken | our design: pixels are square |
| cvar.r_simplemipmaps | `r_simpleMipMaps 1` | Mip levels made by a plain box filter (latched) | not-taken | our design: the GPU layer makes the mip levels |
| cvar.r_vertexlight | `r_vertexLight 0` | Walls lit by their corners only, no lightmaps (latched) | done | gen3_map_cvars.cpp -> MaterialLook::vertex_light: surfaces lit by vertex colours, no lightmaps; materials folded to one stage (bsp/material.cpp vertex_collapse) |
| cvar.r_uifullscreen | `r_uifullscreen 0` | Set while a menu covers the whole screen, so the level is not drawn | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_subdivisions | `r_subdivisions 4` | How finely curved surfaces are cut (latched) | done | gen3_map_cvars.cpp -> Q3FxSwitches::subdivisions -> ReadOptions::patch_error through brush/app load_scene (world_draw_read.cpp), from the next map |
| cvar.r_smp | `r_smp 0` | The renderer's back end on a second processor (latched) | not-taken | our design: the frame's threads are the engine's own |
| cvar.r_ignorefastpath | `r_ignoreFastPath 1` | Skips the single-pass fast path (latched) | not-taken | our design: no such path |
| cvar.r_displayrefresh | `r_displayRefresh 0` | The display's refresh rate asked for, 0 the system's (0..200, latched) | done | picks the display's mode at that rate in full screen (games/shooters_edge/classic/video_modes.cpp, tests/classic_video_modes_test.cpp) |
| cvar.r_fullbright | `r_fullbright 0` | Everything at full light (cheat, latched) | done | `games/shooters_edge/classic/app/look.cpp` |
| cvar.r_mapoverbrightbits | `r_mapOverBrightBits 2` | How far the map's light is brightened when loaded (latched) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: read with the next map into MaterialLook::light_bits (client/world/world_materials.cpp q3_material_look) |
| cvar.r_intensity | `r_intensity 1` | Brightens every texture as it loads (latched) | done | the maps' light times two of it, the same brightening of the walls (`r_intensity 1` our 2; games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.r_singleshader | `r_singleShader 0` | Every wall drawn with the default shader (cheat, latched) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_lodcurveerror | `r_lodCurveError 250` | How far away a curve loses detail (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: read with the next map into MaterialLook::patch_detail (q3_material_look) |
| cvar.r_lodbias | `r_lodbias 0` | Shifts which detail level of a model is drawn (the menus' geometric detail) | done | gen3_map_cvars.cpp -> MaterialLook::lod_bias -> gen3::model_detail_level (morph::detail_level bias) |
| cvar.r_flares | `r_flares 0` | Light flares drawn | not-taken | this release never draws a flare: its flare surfaces draw nothing and the light flares are commented out, so the settings change nothing and there is nothing to carry (as r_dlightBacks); our r_flares stays classic enhance's glow switch |
| cvar.r_znear | `r_znear 4` | The near clipping distance (cheat, 0.001..200) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: Q3FxSwitches::near_units, the classic picture's near plane (client/world/world_draw.cpp classic_view_switches) |
| cvar.r_ignoreglerrors | `r_ignoreGLErrors 1` | OpenGL errors not checked | not-taken | our design: no OpenGL |
| cvar.r_fastsky | `r_fastsky 0` | The sky drawn in one colour; portals are not drawn either | done | `games/shooters_edge/classic/app/look.cpp` |
| cvar.r_ingamevideo | `r_inGameVideo 1` | Films playing on surfaces in a level | done | games/shooters_edge/classic/gen3_map_cvars.cpp: Q3FxSwitches::wall_films; 0 holds each wall film on its first frame (client/world/world_materials.cpp) |
| cvar.r_drawsun | `r_drawSun 0` | The sun's flare in the sky | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_dynamiclight | `r_dynamiclight 1` | Shots and blasts light the walls | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `r_dynamic`; the menu's DYNAMIC LIGHTS row is live |
| cvar.r_dlightbacks | `r_dlightBacks 1` | Moving lights also light faces turned away | not-taken | the game registers it (archived) and nothing reads it: setting it changes nothing, so there is nothing to carry |
| cvar.r_finish | `r_finish 0` | Wait for the card to finish each frame (the menus' sync every frame) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_texturemode | `r_textureMode GL_LINEAR_MIPMAP_NEAREST` | How textures are filtered, by the OpenGL name | done | `games/shooters_edge/classic/app/look.cpp` (takes the same names) |
| cvar.r_swapinterval | `r_swapInterval 0` | Wait for the display's refresh (vsync) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `vid_vsync` |
| cvar.r_gamma | `r_gamma 1` | Brightness, higher brighter (held to 0.5..3) | done | `gamma` one over it while the game is loaded (games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| cvar.r_faceplanecull | `r_facePlaneCull 1` | Faces turned away are skipped | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_railwidth | `r_railWidth 16` | The rail trail's spiral width | not-taken | our design (Niclas 2026-12-12): only a mod's ring rail reads it; the game's own module winds its rings itself, as ours does under cg_oldRail 0 |
| cvar.r_railcorewidth | `r_railCoreWidth 6` | The rail trail's core width | done | q3_cvars_screen.cpp binds it to Q3FxSwitches::rail_core: the rail core's half width in q3_effect_meshes.cpp; 0 hides the core |
| cvar.r_railsegmentlength | `r_railSegmentLength 32` | The rail trail's segment length | not-taken | our design (Niclas 2026-12-12): as r_railWidth |
| cvar.r_primitives | `r_primitives 0` | Which OpenGL drawing call is used | not-taken | our design: no OpenGL |
| cvar.r_ambientscale | `r_ambientScale 0.6` | How much of the light grid's ambient light models get (cheat) | done | gen3_map_cvars.cpp -> MaterialLook::ambient_scale in grid_light (brush/app), read each frame |
| cvar.r_directedscale | `r_directedScale 1` | How much of the light grid's directed light models get (cheat) | done | gen3_map_cvars.cpp -> MaterialLook::directed_scale in grid_light, read each frame |
| cvar.r_showimages | `r_showImages 0` | Draws every loaded texture on the screen | done | r_showImages 0|1|2 -> MaterialView::show_images: kits/bsp/app/material_sheet.cpp draws every picture the frame holds in a 20x15 grid over black in place of the frame, 2 scaled by its size over 512 |
| cvar.r_debuglight | `r_debuglight 0` | Prints the light a model is given | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_debugsort | `r_debugSort 0` | Draws only surfaces up to one sort order (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_printshaders | `r_printShaders 0` | Prints each shader as it is used | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_savefontdata | `r_saveFontData 0` | Writes a font's built data to a file | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_nocurves | `r_nocurves 0` | Curved surfaces not drawn (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: SceneSight::no_patches leaves curved patches out (kits/bsp/app/material_scene_sky.cpp run_drawn) |
| cvar.r_drawworld | `r_drawworld 1` | The level drawn (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: MaterialView::no_world, the world's runs and sky left out; brush models and things still drawn |
| cvar.r_lightmap | `r_lightmap 0` | Only the light on the walls drawn | done | `games/shooters_edge/classic/app/look.cpp` |
| cvar.r_portalonly | `r_portalOnly 0` | Only what a portal shows is drawn (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_flaresize | `r_flareSize 40` | A flare's size (cheat) | not-taken | this release never draws a flare: its flare surfaces draw nothing and the light flares are commented out, so the settings change nothing and there is nothing to carry (as r_dlightBacks); our r_flares stays classic enhance's glow switch |
| cvar.r_flarefade | `r_flareFade 7` | How fast a flare fades in and out (cheat) | not-taken | this release never draws a flare: its flare surfaces draw nothing and the light flares are commented out, so the settings change nothing and there is nothing to carry (as r_dlightBacks); our r_flares stays classic enhance's glow switch |
| cvar.r_showsmp | `r_showSmp 0` | Marks when the two processors wait on each other (cheat) | not-taken | our design: no such split |
| cvar.r_skipbackend | `r_skipBackEnd 0` | Nothing is drawn (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_measureoverdraw | `r_measureOverdraw 0` | Counts how often each pixel is drawn (cheat) | done | r_measureOverdraw (cheat): material_lines.cpp sums the screen area every draw's triangles cover (culled faces none, every stage again) over the screen's; client/world/world_draw.cpp says "<n> overdraw" once a second (q3dm6: 1.33) |
| cvar.r_lodscale | `r_lodscale 5` | How model detail falls with distance (cheat) | done | gen3_map_cvars.cpp -> MaterialLook::lod_scale -> gen3::model_detail_level (morph::detail_level scale) |
| cvar.r_norefresh | `r_norefresh 0` | The scene is not drawn (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_drawentities | `r_drawentities 1` | Models drawn (cheat) | done | `games/shooters_edge/classic/app/look.cpp` |
| cvar.r_ignore | `r_ignore 1` | A spare switch for testing (cheat) | not-taken | our design: nothing reads it |
| cvar.r_nocull | `r_nocull 0` | Nothing is culled by the view (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: MaterialView::no_cull, the view's edges cull nothing (kits/bsp/app/material_draw_prepare.cpp) |
| cvar.r_novis | `r_novis 0` | The map's visibility is not used (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: MaterialView::no_vis, the map's visibility unread (kits/bsp/app/material_draw_prepare.cpp) |
| cvar.r_showcluster | `r_showcluster 0` | Prints the view's cluster and area (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: 'cluster:N  area:N' printed when either changes (client/world/world_draw.cpp, after_world_frame) |
| cvar.r_speeds | `r_speeds 0` | Prints the renderer's counts each frame (cheat) | done | `games/shooters_edge/client/window/main_setup.cpp`, `main_own.cpp`: engine/render's `r_speeds` (`debug_views.hpp`: 1 the frames, mean frame, CPU, GPU span, draws and dispatches once a second; 2 the dearest passes) in every game's window |
| cvar.r_verbose | `r_verbose 0` | More printed while loading (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_logfile | `r_logFile 0` | Writes every OpenGL call to a file (cheat) | not-taken | our design: no OpenGL |
| cvar.r_debugsurface | `r_debugSurface 0` | Draws the collision of the curve looked at (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_nobind | `r_nobind 0` | No textures bound (cheat) | not-taken | our design: no OpenGL |
| cvar.r_showtris | `r_showtris 0` | Triangle outlines drawn (cheat) | done | r_showtris (cheat) in classic/gen3_map_cvars.cpp -> MaterialView::show_tris; kits/bsp/app/material_lines.cpp gathers every drawn triangle's edges (once a surface, the sky left out) and draws them white over the classic picture, depth not read (tests/bsp_material_lines_test.cpp; se-q3-world --look=classic --fx="r_showtris 1") |
| cvar.r_showsky | `r_showsky 0` | The sky drawn in front of everything (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_shownormals | `r_shownormals 0` | Surface normals drawn (cheat) | done | r_shownormals (cheat) -> MaterialView::show_normals: a white line two units along each drawn vertex's normal, over everything (material_lines.cpp) |
| cvar.r_clear | `r_clear 0` | The screen cleared to a colour each frame (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_offsetfactor | `r_offsetfactor -1` | The depth offset's factor for marks on walls (cheat) | not-taken | our design: the marks' offset is the drawer's own |
| cvar.r_offsetunits | `r_offsetunits -2` | The depth offset's units (cheat) | not-taken | our design: the marks' offset is the drawer's own |
| cvar.r_drawbuffer | `r_drawBuffer GL_BACK` | Which OpenGL buffer is drawn into (cheat) | not-taken | our design: no OpenGL |
| cvar.r_lockpvs | `r_lockpvs 0` | Keeps the visible set of where you stood (cheat) | done | games/shooters_edge/classic/gen3_map_cvars.cpp: MaterialView::sight_at, sight read from where the eye stood when set (client/world/world_draw.cpp) |
| cvar.r_noportals | `r_noportals 0` | Portals and mirrors not drawn (cheat) | not-taken | our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.cg_shadows | `cg_shadows 1` | The players' shadows: 0 none, 1 a blob, 2 stencil, 3 projected (read by the renderer) | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the blob at 1, `kits/bsp/app/cast_shadows.hpp` at 2 (no stencil bits needed; not yet laid beside the original's frame, M77el); 3 casts nothing |
| cvar.r_maxpolys | `r_maxpolys 600` | The most marks and effect polygons a frame | not-taken | our design: no fixed pool of that size |
| cvar.r_maxpolyverts | `r_maxpolyverts 3000` | The most corners of those polygons a frame | not-taken | our design: no fixed pool of that size |
| cvar.r_mode.list | `Mode  0: 320x240` .. `Mode 11: 856x480 (wide)` | The twelve video modes `r_mode` names: 320x240, 400x300, 512x384, 640x480, 800x600, 960x720, 1024x768, 1152x864, 1280x1024, 1600x1200, 2048x1536, 856x480 | not-taken | our design: the modes are the display's own (`vid_modelist`, `engine/platform/window_cvars.cpp`) |

## Renderer commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cmd.imagelist | `imagelist` | Lists every texture loaded with its size and format | done | engine/render/debug_views.hpp add_asset_list_commands over the window's world (client/world/world_draw_build.cpp world_asset_lists): the map's pictures, their sizes and bytes |
| cmd.shaderlist | `shaderlist` | Lists every shader loaded | done | the same lists: the map's materials and their stages (client/world/world_materials.cpp materials_list) |
| cmd.skinlist | `skinlist` | Lists every skin loaded and its surfaces | done | the same lists: each figure's skins and their surfaces (games/q3/client/q3_things_lists.cpp) |
| cmd.modellist | `modellist` | Lists every model loaded with its size | done | the same lists: the figures, items and weapons read (games/q3/client/q3_things_lists.cpp) |
| cmd.modelist | `modelist` | Lists the video modes | done | prints the game's table, `Mode  N: WxH` (games/shooters_edge/classic/video_modes.cpp, tests/classic_video_modes_test.cpp) |
| cmd.screenshot | `screenshot` | Writes the frame as `screenshots/shotNNNN.tga`, the first free number, and says `Wrote <file>` | done | `engine/capture/screenshot.cpp` (our own names and format, `scr_format`; the file is said when written) |
| cmd.screenshot.name | `screenshot <name>` | Writes `screenshots/<name>.tga` | done | `engine/capture/screenshot.cpp` |
| cmd.screenshot.silent | `screenshot silent` | The numbered file, nothing printed (used by the frame-by-frame capture) | done | `engine/capture/screenshot.cpp` (`screenshot silent [name]`: the file written, no line), the window's `screenshot` (`games/shooters_edge/client/window/main.cpp`) |
| cmd.screenshot.levelshot | `screenshot levelshot` | Writes a small picture of the view as `levelshots/<map>.tga`, the picture a map's menu row shows | done | `games/shooters_edge/games/q3/client/q3_game_screen.cpp`: the server's `clientLevelShot` (its `levelshot` cheat) takes the next frame as `levelshots/<map>.jpg` (`levelshot <map>`, `games/shooters_edge/client/window/main.cpp`, engine/capture's `request_levelshot`), only from the server this window runs; the HUD is left off that frame. The menus read `.tga` then `.jpg` (`games/q3/menu/q3_look_internal.hpp`). A typed `levelshot` asks the server (`games/q3/client/q3_cvars_speed.cpp`) |
| cmd.screenshotjpeg | `screenshotJPEG [name, silent or levelshot]` | The same as a JPEG, `shotNNNN.jpg` | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `screenshotjpg` (the words `silent` and `levelshot` are the rows above) |
| cmd.gfxinfo | `gfxinfo` | Prints the card (`GL_VENDOR`, `GL_RENDERER`, `GL_VERSION`, `GL_EXTENSIONS`), the pixel format, the `MODE`, the `GAMMA`, the `CPU` and each texture setting | done | client/window/gpu_debug.cpp gfx_info_lines: the card, its driver and API, the mode, the picture's settings (main_setup.cpp) |

## Sound settings and commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.s_volume | `s_volume 0.8` | How loud the effects are | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `volume` (ours starts at 0.7) |
| cvar.s_musicvolume | `s_musicvolume 0.25` | How loud the music is | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `bgmvolume` (ours starts at 1) |
| cvar.s_separation | `s_separation 0.5` | How far apart left and right are mixed | not-taken | our design: the game registers it but its own mix never reads it (the pan is always full width); a setting that changes nothing is not added |
| cvar.s_doppler | `s_doppler 1` | The pitch of a flying rocket's sound shifts as it passes | done | `games/shooters_edge/games/q3/client/q3_cvars_speed.cpp` (1, archived), heard through the game's adapter (`q3_adapter.cpp`: 13 500 units a second) by `games/shooters_edge/client/demos/demo_sound.cpp` (`doppler_from`: a sound riding an entity at its speed between frames, engine/audio's `set_doppler`). The game shifts only a moving loop very near you; ours every moving sound as sound does |
| cvar.s_khz | `s_khz 22` | The mixing rate: 11, 22 or 44 kHz | not-taken | our design: one 48 kHz mix (`engine/audio/voice.hpp`) |
| cvar.s_mixahead | `s_mixahead 0.2` | Seconds mixed ahead of the playing point | done | `games/shooters_edge/client/sound/room_ear.cpp` (kept for a player's config; the device mixes on its own clock) |
| cvar.s_mixprestep | `s_mixPreStep 0.05` | Seconds mixed in each step | not-taken | our design: the audio device asks for what it needs (`engine/platform/`) |
| cvar.s_show | `s_show 0` | Prints each sound as it starts (1) and each channel's volumes (2) (cheat) | not-taken | our design (triage 2026-12-05): Ours prints its own loading lines; s_show and s_testsound are covered by the synth and audition labs. |
| cvar.s_testsound | `s_testsound 0` | Plays a test tone in place of the mix (cheat) | not-taken | our design (triage 2026-12-05): Ours prints its own loading lines; s_show and s_testsound are covered by the synth and audition labs. |
| cvar.s_initsound | `s_initsound 1` | With 0 the sound system is never started | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `s_enable` (0 no sound at all) |
| cvar.com_soundmegs | `com_soundMegs 8` | Megabytes kept for loaded sounds (latched) | not-taken | our design: no fixed sound pool |
| cmd.play | `play <sound> [...]` | Plays each named sound file once; `.wav` is added when the name has no extension | done | `games/shooters_edge/client/sound/menu_sound.cpp` |
| cmd.music | `music <musicfile> [loopfile]` | Plays a music file, then loops the second (or the first) | done | `music_line`, the game's `music` while it is loaded (games/shooters_edge/games/q3/client/q3_music.cpp, tests/shooters_edge_q3_music_test.cpp) |
| cmd.s_list | `s_list` | Lists every sound loaded with its size, and the total | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `soundlist` |
| cmd.s_info | `s_info` | Prints the sound device's channels, sample bits, speed and the music file playing | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `soundinfo` |
| cmd.s_stop | `s_stop` | Stops every sound | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `stopsound` |
| snd.music-format | (music files) | Music is a 22 kHz stereo PCM `.wav` streamed from the packs; another kind is refused with a warning | done | the pack's WAV kept once as FLAC in the cache; another kind refused with the reason (games/shooters_edge/games/q3/client/q3_music.cpp, lab se-q3-music) |
| snd.default-sound | `WARNING: could not find <name> - using default` | A missing sound file plays the default beep and warns | done | a hosted module asking for a sound the files lack prints the yellow warning and gets handle 0, which plays sound/feedback/hit.wav (kits/gen3/screen_module.cpp, kDefaultSound); our own screen plays the same beep for a level sound the packs lack (GameProfile::default_sound, client/demos/demo_sound.cpp relist) and soundlist says 'not found <name> - using default' |

## Common settings

The common layer's own settings a player or a config can touch.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.com_maxfps | `com_maxfps 85` | The most frames a second | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name for our `cl_maxfps`; ours starts with no cap, and a config's 85 sets it |
| cvar.com_blood | `com_blood 1` | Blood and gibs shown | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` |
| cvar.developer | `developer 0` | Developer lines reach the console | done | `games/shooters_edge/client/window/session.cpp` |
| cvar.logfile | `logfile 0` | The console is also written to `qconsole.log` (2: flushed every line) | done | `games/shooters_edge/client/console_log.cpp` (the file is named by `logfile_name`) |
| cvar.timescale | `timescale 1` | The game's speed (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars_speed.cpp`: a cheat, told to the server this window runs (`hostline timescale`), whose game speed is the engine's (`engine/loop/game_speed.hpp`, the server ledger's row) |
| cvar.fixedtime | `fixedtime 0` | Every frame advances this many milliseconds (cheat) | done | `games/shooters_edge/games/q3/client/q3_cvars_speed.cpp`: a cheat, told to the server this window runs (`hostline fixedtime`), the engine's fixed frame (`engine/loop/game_speed.hpp`) |
| cvar.com_showtrace | `com_showtrace 0` | Prints the traces run each frame (cheat) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_dropsim | `com_dropsim 0` | Drops a share of incoming packets, to test (cheat) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.viewlog | `viewlog 0` | Shows the system's own console window (cheat) | not-taken | our design: no second window; the log is a file |
| cvar.com_speeds | `com_speeds 0` | Prints how the frame's time was spent | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_cameramode | `com_cameraMode 0` | With 1 a key pressed during a demo or film does not end it (cheat) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_paused | `cl_paused 0` | Read-only: the client is paused | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (read-only), written by the session each frame (`games/shooters_edge/client/window/session.cpp`) |
| cvar.sv_paused | `sv_paused 0` | Read-only: the local server is paused | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (read-only), written by the session each frame (`games/shooters_edge/client/window/session.cpp`) |
| cvar.sv_running | `sv_running 0` | Read-only: a local server is running | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (read-only), written by the session each frame (`games/shooters_edge/client/window/session.cpp`) |
| cvar.cl_running | `cl_running 0` | Read-only: the client is running | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp` (read-only), written by the session each frame (`games/shooters_edge/client/window/session.cpp`) |
| cvar.com_buildscript | `com_buildScript 0` | For the build's own scripts: every error is fatal, every file is touched | not-taken | our design: no content build runs through the game |
| cvar.com_introplayed | `com_introplayed 0` | Kept once the intro film has played, so it plays only at the first start | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`, set by the first start's films (`games/shooters_edge/client/content/install_configs.cpp` `start_films`) |
| cvar.journal | `journal 0` | Records (1) or replays (2) every input event of a session, for finding bugs | not-taken | our design: a run is kept as its inputs (`docs/replays.md`) |
| cvar.dedicated | `dedicated 0` | 1 or 2 runs as a server with no window | not-taken | our design: the dedicated server is a program of its own (`docs/servers.md`) |
| cvar.version | `version <the build's name, CPU and date>` | Read-only, also told in the server's info | done | `games/shooters_edge/net/remote.cpp` (the `version` command prints the build's) |
| cvar.com_zonemegs | `com_zoneMegs 16` | Megabytes of the small-allocation zone (latched) | not-taken | our design: no fixed memory pools |
| cvar.com_hunkmegs | `com_hunkMegs 56` | Megabytes of the level's memory (latched); the famous one a big map needs raised | not-taken | our design: no fixed memory pools |
| cvar.sv_cheats | `sv_cheats 1` | Read-only switch that lets cheat settings change | done | `engine/console/cvar.cpp` |
| cvar.showpackets | `showpackets 0` | Prints every packet sent and received | done | the window's setting (`games/shooters_edge/net/remote.cpp`) read by `games/shooters_edge/games/q3/net/q3_remote.cpp`: a line a message each way, as `cl_shownet 1` with `cl_showsend` |
| cvar.showdrop | `showdrop 0` | Prints every packet dropped or out of order | done | the window's setting read by `games/shooters_edge/games/q3/net/q3_remote.cpp`: a snapshot thrown away is named (`kits/gen3/client_end_impl.hpp`) |
| cvar.net_qport | `net_qport <a number picked at start>` | The number a server tells apart clients behind one router by | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`, read by `games/shooters_edge/games/q3/net/q3_remote.cpp` at the join (1..65535; 0 picks one) |
| cvar.vm_cgame | `vm_cgame 2` | How the client game's module runs: 0 native, 1 interpreted, 2 compiled | not-taken | our design: the client game is our own code (`docs/porting/client.md`) |
| cvar.vm_game | `vm_game 2` | The same for the server's rules | not-taken | our design: our rules are C++; mods' modules run on our VM (`docs/porting/rules.md`) |
| cvar.vm_ui | `vm_ui 2` | The same for the menus | not-taken | our design: the menus are our own code (`docs/porting/client.md`) |
| cvar.cm_noareas | `cm_noAreas 0` | Doors never close off areas (cheat) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cm_nocurves | `cm_noCurves 0` | Curves are not solid (cheat) | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cm_playercurveclip | `cm_playerCurveClip 1` | Players collide with curves | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_noerrorinterrupt | `com_noErrorInterrupt 0` | Debug builds on Windows: no debugger break on an error | not-taken | our design: no such break |

## Console and common commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cmd.cmdlist | `cmdlist [match]` | Lists every command, or those matching a pattern, and their count | done | `engine/console/console_builtins.cpp` |
| cmd.exec | `exec <filename>` | Runs a config file (`.cfg` added); says `execing <file>` or `couldn't exec <file>` | done | `engine/console/console_builtins.cpp` |
| cmd.vstr | `vstr <variablename>` | Runs a setting's text as a command line; the way the game's configs cycle and toggle | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: `vstr` runs our `setting_run`, the setting's value put at the front of the buffer; held by `tests/shooters_edge_q3_game_screen_test.cpp` |
| cmd.echo | `echo <text>` | Prints the text | done | `engine/console/console_builtins.cpp` |
| cmd.wait | `wait [frames]` | Holds the rest of the line for one frame, or the number given | done | `engine/console/console_builtins.cpp` (`wait [frames]`, M85) |
| cmd.toggle | `toggle <variable>` | Flips a setting between 0 and 1 | done | `engine/console/script.cpp` |
| cmd.set | `set <variable> <value>` | Sets a setting, making it when it is new | done | `engine/console/console_builtins.cpp` |
| cmd.seta | `seta <variable> <value>` | Sets it and marks it saved in the config | done | `engine/console/console_builtins.cpp` |
| cmd.sets | `sets <variable> <value>` | Sets it and marks it told in the server's info | done | `engine/console/console_more.cpp` |
| cmd.setu | `setu <variable> <value>` | Sets it and marks it told in the user info | done | `engine/console/console_more.cpp` |
| cmd.reset | `reset <variable>` | Puts a setting back to its default | done | `engine/console/console_builtins.cpp` |
| cmd.cvarlist | `cvarlist [match]` | Lists every setting with its flags (S U R I A L C) and value, then the count | done | `engine/console/console_builtins.cpp` (our own columns) |
| cmd.cvar_restart | `cvar_restart` | Puts every setting back to its default and forgets those a config made | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the game's name runs our `resetall` |
| cmd.cvar.print | `<variable>` | A setting's name alone prints `"<name>" is:"<value>" default:"<default>"`, and `latched: "<value>"` when one waits | done | `engine/console/console.cpp`, `engine/console/console_builtins.cpp` |
| cmd.cvar.set | `<variable> <value>` | A setting's name with a value sets it | done | `engine/console/console.cpp` |
| cmd.quit | `quit` | Leaves the game | done | `games/shooters_edge/client/window/main.cpp` |
| cmd.writeconfig | `writeconfig <filename>` | Writes the binds and the saved settings to a config (`.cfg` added) | done | `engine/console/console_more.cpp` |
| cmd.meminfo | `meminfo` | Prints the memory pools' use | not-taken | our design: no fixed memory pools |
| cmd.zonelog | `zonelog` | Writes the zone's blocks to the log (debug builds) | not-taken | our design: no fixed memory pools |
| cmd.hunklog | `hunklog` | Writes the level memory's blocks to the log (debug builds) | not-taken | our design: no fixed memory pools |
| cmd.hunksmalllog | `hunksmalllog` | The same, merged by who asked (debug builds) | not-taken | our design: no fixed memory pools |
| cmd.error | `error [text]` | With `developer` on at start: raises a drop error, or a fatal one with two words, to test | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.crash | `crash` | With `developer` on at start: crashes the program, to test | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.freeze | `freeze <seconds>` | With `developer` on at start: hangs for that long, to test | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.changevectors | `changeVectors` | Prints how often each field of an entity changed in the network's deltas | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.vmprofile | `vmprofile` | Prints the running module's profile | done | games/q3/client/q3_vm_window.cpp: `vmprofile [cgame|ui]` counts a mod's HUD or menus by function (games/q3/server/q3_vm_words.cpp) |
| cmd.vminfo | `vminfo` | Lists the loaded modules and how each runs | done | games/q3/client/q3_vm_window.cpp: the window's hosted cgame and ui (a mod's own, with sizes) or ours built in; qagame named as the server's |
| start.plus | `+<command>` on the command line | Each `+` word starts a console line run at start; `+set` lines first, before the configs | done | `games/shooters_edge/classic/content/load_order.cpp` (`command_sets`, `command_rest`) |
| start.configs | `default.cfg`, `q3config.cfg`, `autoexec.cfg` | Run in that order at start, the packs' `default.cfg` first | done | `games/shooters_edge/classic/content/load_order.cpp`, `games/shooters_edge/client/content/install_configs.cpp` |
| start.safe | `+safe` on the command line | Skips `q3config.cfg`, so a broken config cannot stop the start | done | `games/shooters_edge/client/content/install_configs.cpp` (`take_safe_line`, the game's load order's `safe_start` in `games/shooters_edge/classic/content/load_order.cpp`): `+safe` or `+cvar_restart` skips `q3config.cfg` and the window's saved settings, the line taken off (tests/shooters_edge_install_configs_test.cpp) |
| start.q3config | `q3config.cfg` | Written whenever a saved setting or a bind changes; opens with `// generated by quake, do not modify` | not-taken | our design (Niclas 2026-12-12): one config of our own for the whole series (cfg_save); q3config.cfg is only read |
| start.banner | `<name> <cpu> <date>` | The version line printed at start | done | `games/shooters_edge/net/remote.cpp` (`version`) |
| start.hitch | `Hitch warning: <n> msec frame time` | A frame over 500 ms is noted (developer) | not-taken | our design (triage 2026-12-05): The core runs a stall step by step and stops adding entities before a message fills, so these lines never have a cause. |

## The console and the chat line: keys and typing


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| con.key.toggle | `` ` `` and `~` | Always open and close the console; they can never be bound to anything else | done | `engine/console/view.hpp` (bound to `toggleconsole` by default) |
| con.key.enter | `ENTER`, `KP_ENTER` | Runs the line and echoes it as `]<line>` | done | `engine/console/view.cpp` |
| con.line.slash | `\<command>` or `/<command>` | A line starting with a slash is always a command | done | `engine/console/view.hpp` |
| con.line.chat | (a line with no slash) | Disconnected it is a command; in a game it is said to everyone | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: while this game is loaded a bare line is a command when its first word is a command, an alias or a setting, else said to everyone (the console's own third way, `engine/console/view.hpp`); the game itself says every bare line in a match |
| con.key.tab | `TAB` | Completes a command's or a setting's name; lists the matches when there are several | done | `engine/console/view.hpp` |
| con.key.history | `UPARROW`, `DOWNARROW`, `KP_UPARROW`, `KP_DOWNARROW`, `CTRL-P`, `CTRL-N`, `SHIFT-MWHEELUP`, `SHIFT-MWHEELDOWN` | Walk the lines typed before | done | `engine/console/view.cpp`: the arrows; Ctrl-P, Ctrl-N and Shift-wheel in `engine/ui/console_keys.cpp` (M85) |
| con.key.page | `PGUP`, `PGDN` | Scroll the console's text | done | `engine/console/view.hpp` |
| con.key.wheel | `MWHEELUP`, `MWHEELDOWN` (with `CTRL` faster) | Scroll the console's text | done | `engine/ui/console_keys.cpp`: three lines a notch, a page with Ctrl (M85) |
| con.key.top | `CTRL-HOME`, `CTRL-END` | Jump to the oldest and the newest line | done | `engine/ui/console_keys.cpp`: Ctrl-Home, Ctrl-End (M85) |
| con.key.clear | `CTRL-L` | Clears the console | done | `engine/ui/console_keys.cpp`: Ctrl-L (M85) |
| con.key.edit | `LEFTARROW`, `RIGHTARROW`, `HOME`, `END`, `CTRL-A`, `CTRL-E`, `DEL`, `BACKSPACE`, `CTRL-H` | Move and delete in the line | done | `engine/console/view.hpp` (left, right, home, end, backspace, delete); verify: the Ctrl spellings |
| con.key.paste | `CTRL-V`, `SHIFT-INS` | Pastes the clipboard | done | `engine/ui/console_keys.cpp`: Ctrl-V, Command-V, Shift-Insert (M85) |
| con.key.clearline | `CTRL-C` | Empties the line | done | `engine/ui/console_keys.cpp`: Ctrl-C with nothing selected (M85) |
| con.key.overstrike | `INS` | Switches between inserting and typing over | done | `engine/console/view.cpp`: Insert (M85) |
| con.notify | (notify lines) | The newest lines show at the top of the screen for `con_notifytime` seconds; a line starting `[skipnotify]` goes to the console only | done | `games/shooters_edge/client/window/main.cpp`: a line marked `[skipnotify]` goes to the console alone (`Console::print_quiet`), never to the lines on screen |
| con.chat.prompt | `say:` / `say_team:` | The chat line's prompt, drawn big at the top left | done | `engine/console/view.hpp` (the chat line, our own prompt) |
| con.chat.send | `ENTER` / `ESCAPE` on the chat line | Enter sends `say`, `say_team` or `tell <number>`; Escape closes it unsent | done | `engine/console/view.hpp` |
| con.full | (no game running) | With no level and no menu the console covers the whole screen | done | the original never leaves the screen bare with nothing loaded: a closed main menu is forced up again the next frame (its console then drops over the menu), so the full-screen console only shows in passing; ours: GameProfile::menu_stays (Quake III) reopens the main menu at once with no level, server, demo or film (games/shooters_edge/client/window/main_menu.cpp) |
| key.escape | `ESCAPE` | Always special: closes the chat line, opens the game's menu in a match, the main menu otherwise (dropping the connection or demo) | done | `games/shooters_edge/menu/game_menu.cpp` |
| key.alt-enter | `ALT-ENTER` | Switches between full screen and a window, saying `Switching to fullscreen rendering` or `Switching to windowed rendering` | done | `engine/platform/window_cvars.cpp` |
| key.unbound | `<key> is unbound, use controls menu to set.` | Said when a key numbered 200 and up (JOY16 on, AUX1 on) with no bind is pressed in the game | done | of ours the pad's hat, as AUX1..AUX4 (`q3_unbound_line` over the console's unbound-key hook; games/shooters_edge/games/q3/client/q3_cvars.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| key.button-args | (a `+command` bound to a key) | The key's number and the press's time are passed along, so two keys on one button release right and a short tap counts for its true length | done | each key's edge reaches its `+` command at the key's own time (the console's `at_ns`; mouse buttons at their events' times, `mouse_to_binds`); a button held by two keys stays down until both are up (the engine's held count); the move and turn keys count the share of each frame they were held (`Controls::held_parts`, on for Quake III Arena only), so a tap shorter than a frame moves by its length (`genres/shooter/controls.cpp`) |
| key.demo-any | (any key while a demo or film plays) | Ends it and opens the menu | not-taken | Niclas 12-13: our play-bar keys stay (pause, seek, speed); Escape opens the menu |

## File system settings and commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.fs_game | `fs_game ""` | The mod folder read over the base game's (set at start, told to clients) | done | `games/shooters_edge/client/window/args.cpp`: a launcher's `+set fs_game <folder>` is taken as `-game <folder>`; held by `tests/shooters_edge_args_test.cpp`. Inside the window the mod is picked on SELECT GAME's MODS |
| cvar.fs_basepath | `fs_basepath <the install's folder>` | Where the game is installed (set at start) | not-taken | our design (Niclas 2026-12-12): the install is taken in and named by fs_basedir_q3 (docs/goals/M74g.md), as the server ledger chose |
| cvar.fs_homepath | `fs_homepath <the user's folder>` | Where files are written: configs, demos, screenshots, downloads | not-taken | our design (Niclas 2026-12-12): files are written beside the install taken in (games/shooters_edge/client/content/installs.cpp) |
| cvar.fs_cdpath | `fs_cdpath <the CD's folder>` | A read-only copy of the game on a CD, read after the install | not-taken | our design: no CD |
| cvar.fs_copyfiles | `fs_copyfiles 0` | Copies each file read from the CD into the install | not-taken | our design: no CD |
| cvar.fs_basegame | `fs_basegame ""` | Another base folder read under the mod's | not-taken | our design (triage 2026-12-05): fs_basegame already means 'which game is loaded'; a mod over a mod is --mod=A,B. cl_anonymous was never used by a server. |
| cvar.fs_debug | `fs_debug 0` | Prints every file opened and where it was found | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.fs_restrict | `fs_restrict ""` | Set in the demo version: only the demo's own packs are read | not-taken | our design (triage 2026-12-05): The Quake III demo release is another protocol and folder; supporting it was ruled out. |
| cmd.path | `path` | Lists the search path: each pack with its file count and whether it is on the server's pure list, each folder, then the open files | done | `games/shooters_edge/client/content/game_folder.cpp` (packs and folders; no pure mark) |
| cmd.dir | `dir <directory> [extension]` | Lists the files in a folder of the search path | done | `engine/vfs/search_commands.cpp` |
| cmd.fdir | `fdir <filter>` | Lists every file whose path matches a wildcard (`fdir *q3dm*.bsp`) and their count | done | `engine/vfs/search_commands.cpp` |
| cmd.touchfile | `touchFile <file>` | Opens and closes a file, so it counts as used | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| fs.pk3-order | (`.pk3` files) | Every `.pk3` in a game folder is a zip read in name order, the later name winning, all of them over loose files when a server is pure | done | `games/shooters_edge/classic/content/load_order.cpp` |
| fs.search-order | (folders) | The mod's folder over `baseq3`, the user's folder over the install's, the CD's last | not-taken | our design (Niclas 2026-12-12): the mod over the base is kept (classic/content/load_order.cpp); no separate user's folder |
| fs.pure | (a pure server) | On a server with `sv_pure 1` only the packs the server names are read, and the client proves by checksums which it loaded | done | `kits/gen3/packs.cpp` (`packs_listed`, `packs_unlisted`), `games/shooters_edge/net/gen3_remote.hpp` (`hold_files`) |
| fs.pak0-check | `Corrupted pak0.pk3: <checksum>` | A full game whose first pack is not the released one is refused at start | not-taken | our design: a known release is named by its hash and any other pack is taken unverified (`games/shooters_edge/enhance/`) |
| fs.demo-mode | `Running in restricted demo mode.` | The demo release says so and reads only its own packs | not-taken | our design (triage 2026-12-05): The Quake III demo release is another protocol and folder; supporting it was ruled out. |
| fs.no-default | `Couldn't load default.cfg` | Fatal at start when the packs hold no `default.cfg`: the game is not installed | done | `games/shooters_edge/client/content/install_ask.cpp` (the game's folder is asked for when it is not found) |
| fs.bad-game | `Invalid game folder` | A server's mod folder the client cannot use ends the join | not-taken | our design: the window never switches to a server's game folder on a join (fs_game, like the folder rows Niclas ruled ours 12-12); a join to a mod server fetches the packs it lacks or says which it cannot get (games/q3/net/q3_remote.cpp), so there is no unusable folder to fall back from |
| fs.relative | `WARNING: refusing to create relative path "<path>"` | A write outside the game's folders is refused | done | `engine/core/safe_path.hpp` (`stays_inside`): `exec` and `cfg_save` named by a config's line or a server refuse a path outside the game's folders and say why (engine/console); downloads are off in this game |
| fs.download-tmp | (`<name>.tmp`) | A file being fetched is written under a temporary name and renamed when whole | done | a fetched pack is written as `<name>.part` beside the game's packs and renamed when whole; a write cut short removes the part (`games/shooters_edge/net/window_words.cpp`, tests/shooters_edge_q3_remote_test.cpp: no `yard.pk3.part` is left). Ours holds the pack in memory until it has all come, so a broken fetch leaves nothing on disk at all |

## Key names

The names `bind` takes. Any case is taken. Ours names keys in lower case and takes the older
spellings (`engine/console/binds.cpp`).


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| key.tab | `TAB` | The tab key | done | `engine/console/binds.cpp` |
| key.enter | `ENTER` | The enter key | done | `engine/console/binds.cpp` |
| key.escape.name | `ESCAPE` | The escape key | done | `engine/console/binds.cpp` |
| key.space | `SPACE` | The space bar | done | `engine/console/binds.cpp` |
| key.backspace | `BACKSPACE` | Backspace | done | `engine/console/binds.cpp` |
| key.uparrow | `UPARROW` | Up arrow | done | `engine/console/binds.cpp` (`up`, the old spelling taken) |
| key.downarrow | `DOWNARROW` | Down arrow | done | `engine/console/binds.cpp` |
| key.leftarrow | `LEFTARROW` | Left arrow | done | `engine/console/binds.cpp` |
| key.rightarrow | `RIGHTARROW` | Right arrow | done | `engine/console/binds.cpp` |
| key.alt | `ALT` | Either Alt | done | `engine/console/binds.cpp` |
| key.ctrl | `CTRL` | Either Ctrl | done | `engine/console/binds.cpp` |
| key.shift | `SHIFT` | Either Shift | done | `engine/console/binds.cpp` |
| key.command | `COMMAND` | The Mac's command key | done | `engine/console/binds.cpp`: `command` (M85) |
| key.capslock | `CAPSLOCK` | Caps Lock | done | `engine/console/binds.cpp` |
| key.f1-f12 | `F1` .. `F12` | The function keys | done | `engine/console/binds.cpp` |
| key.ins | `INS` | Insert | done | `engine/console/binds.cpp` |
| key.del | `DEL` | Delete | done | `engine/console/binds.cpp` |
| key.pgdn | `PGDN` | Page Down | done | `engine/console/binds.cpp` |
| key.pgup | `PGUP` | Page Up | done | `engine/console/binds.cpp` |
| key.home | `HOME` | Home | done | `engine/console/binds.cpp` |
| key.end | `END` | End | done | `engine/console/binds.cpp` |
| key.mouse1-5 | `MOUSE1` .. `MOUSE5` | The mouse's buttons | done | `engine/console/binds.cpp` (`mouse1`..`mouse8`) |
| key.mwheelup | `MWHEELUP` | The wheel turned up | done | `engine/console/binds.cpp` |
| key.mwheeldown | `MWHEELDOWN` | The wheel turned down | done | `engine/console/binds.cpp` |
| key.joy1-32 | `JOY1` .. `JOY32` | A joystick's buttons | done | JOY1..JOY12 the pad's buttons (a b x y, bumpers, back, start, sticks, triggers); a pad has no more (`gen3_key_spelling`, games/shooters_edge/classic/gen3_spellings.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| key.aux1-16 | `AUX1` .. `AUX16` | More controller buttons | done | AUX1..AUX4 the pad's hat, clockwise from up; a pad has no more (`gen3_key_spelling`, games/shooters_edge/classic/gen3_spellings.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |
| key.kp_home | `KP_HOME` | Keypad 7 | done | `engine/console/binds.cpp` (`kp_7`, the old spelling taken) |
| key.kp_uparrow | `KP_UPARROW` | Keypad 8 | done | `engine/console/binds.cpp` |
| key.kp_pgup | `KP_PGUP` | Keypad 9 | done | `engine/console/binds.cpp` |
| key.kp_leftarrow | `KP_LEFTARROW` | Keypad 4 | done | `engine/console/binds.cpp` |
| key.kp_5 | `KP_5` | Keypad 5 | done | `engine/console/binds.cpp` |
| key.kp_rightarrow | `KP_RIGHTARROW` | Keypad 6 | done | `engine/console/binds.cpp` |
| key.kp_end | `KP_END` | Keypad 1 | done | `engine/console/binds.cpp` |
| key.kp_downarrow | `KP_DOWNARROW` | Keypad 2 | done | `engine/console/binds.cpp` |
| key.kp_pgdn | `KP_PGDN` | Keypad 3 | done | `engine/console/binds.cpp` |
| key.kp_enter | `KP_ENTER` | Keypad Enter | done | `engine/console/binds.cpp` |
| key.kp_ins | `KP_INS` | Keypad 0 | done | `engine/console/binds.cpp` |
| key.kp_del | `KP_DEL` | Keypad dot | done | `engine/console/binds.cpp` |
| key.kp_slash | `KP_SLASH` | Keypad slash | done | `engine/console/binds.cpp` |
| key.kp_minus | `KP_MINUS` | Keypad minus | done | `engine/console/binds.cpp` |
| key.kp_plus | `KP_PLUS` | Keypad plus | done | `engine/console/binds.cpp` |
| key.kp_numlock | `KP_NUMLOCK` | Num Lock | done | `engine/console/binds.cpp`: `kp_numlock` (M85) |
| key.kp_star | `KP_STAR` | Keypad star | done | `engine/console/binds.cpp` |
| key.kp_equals | `KP_EQUALS` | Keypad equals (a Mac's keypad) | done | `engine/console/binds.cpp`: `kp_equals` (M85) |
| key.pause | `PAUSE` | Pause | done | `engine/console/binds.cpp` |
| key.semicolon | `SEMICOLON` | The `;` key, named because a `;` splits commands | done | `engine/console/binds.cpp` |
| key.char | `<one printable character>` | Any other key by the character on it (`a`, `1`, `[`, `=`) | done | `engine/console/binds.cpp` |
| key.hex | `0x<two hex digits>` | A key by its number | done | read as the key with that number (`gen3_key_spelling`, games/shooters_edge/classic/gen3_spellings.cpp, tests/shooters_edge_q3_game_screen_test.cpp) |

## Default binds

The game's default layout is not in the program: it is the `default.cfg` inside the game's first
pack, run at every start before the player's own config. The program itself fixes only the keys
below. The menus' own default list is the menus' reader's.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| bind.default-cfg | `exec default.cfg` | The pack's own layout and settings are run first at every start | done | `games/shooters_edge/client/content/install_configs.cpp` runs the pack's `default.cfg`; its `+button2`, `+scores` and `vstr` words are known (`games/shooters_edge/games/q3/client/q3_cvars.cpp`). The window's own move keys are kept over it, our design; `weapongrabbed` on its backslash is a word the game itself lacks |
| bind.console | `` ` `` / `~` | The console, fixed in the program | done | `engine/console/view.hpp` |
| bind.escape | `ESCAPE` | The menu, fixed in the program | done | `games/shooters_edge/menu/game_menu.cpp` |
| bind.alt-enter | `ALT` + `ENTER` | Full screen or a window, fixed in the program | done | `engine/platform/window_cvars.cpp` |
| bind.unbindall-safe | (after `unbindall`) | The console and the menu keys still work | done | `engine/console/view.hpp`, `games/shooters_edge/menu/game_menu.cpp`; verify after an `unbindall` |

## User info

What the client tells a server about its player: every setting flagged as user info, sent in
the connect and again whenever one changes.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| info.name | `name UnnamedPlayer` | The player's name | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: this game's `name` starts as UnnamedPlayer; told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.rate | `rate 3000` | Bytes a second the server may send | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: this game's `rate` starts at 3000, never under 1000 to the server; told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.snaps | `snaps 20` | Snapshots a second asked of the server | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting `snaps` (ours starts at 40), told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.model | `model sarge` | The figure and skin | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (sarge when unset) |
| info.headmodel | `headmodel sarge` | The head and its skin | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `headmodel`, the figure's own head when empty; told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.team_model | `team_model james` | The figure worn in a team game | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `team_model` (james); told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.team_headmodel | `team_headmodel *james` | The head worn in a team game | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `team_headmodel` (*james); told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.color1 | `color1 4` | The rail trail's colour | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting `color1`, told at the join and when it moves |
| info.color2 | `color2 5` | The rail trail's second colour | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting `color2`, told at the join and when it moves |
| info.handicap | `handicap 100` | The share of health and harm the player plays with | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: the setting `handicap` (5 to 100), told at the join and when it moves; the menu's HANDICAP row is live |
| info.teamtask | `teamtask 0` | The player's task in a team (offence, defence, ...), not saved | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `teamtask` (0, not saved); told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.sex | `sex male` | Which voice lines and words the player gets | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `sex` (male); told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`); the figure's own file still decides its voice |
| info.cl_anonymous | `cl_anonymous 0` | Asks not to be tracked | done | sent from the setting `cl_anonymous` (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| info.password | `password ""` | The password a closed server asks for | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| info.cg_predictitems | `cg_predictItems 1` | Whether the client picks items up ahead of the server | done | `games/shooters_edge/games/q3/client/q3_net_cvars.cpp`: the setting `cg_predictItems` (1); told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`); the server reads it (`games/shooters_edge/games/q3/server/q3_players.cpp`) |
| info.protocol | `protocol 68` | Added to the connect: the network protocol's number | done | `kits/gen3/client_end_impl.hpp` |
| info.qport | `qport <number>` | Added to the connect: tells apart clients behind one router | done | `kits/gen3/client_end_impl.hpp` |
| info.challenge | `challenge <number>` | Added to the connect: the number the server handed out | done | `kits/gen3/client_end_impl.hpp` |
| info.resend | `userinfo "<info>"` | Sent again as a command whenever a user info setting changes while connected | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (the name, the rate, the figure and the password) |
| info.setu | (a setting made by `setu`) | Any setting flagged as user info is sent, a mod's own included | done | every user info setting the player made (`setu`, or `set` on a name flagged so) is told at the join and when it moves (`games/shooters_edge/games/q3/net/q3_remote.cpp`, listed by `games/shooters_edge/net/remote.cpp`) |
| info.g_redteam | `g_redTeam Stroggs` | Registered by the client as server info: the red team's name | not-taken | the client game registers these two only in the team game's build (Team Arena); the base game's client never makes them |
| info.g_blueteam | `g_blueTeam Pagans` | Registered by the client as server info: the blue team's name | not-taken | the client game registers these two only in the team game's build (Team Arena); the base game's client never makes them |

## Connection states and the way in

The states `clientinfo` prints by number and the connect screen names, and each step of a join.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| state.uninitialized | state 0, uninitialized | Before the client has started | done | no separate state is shown; `kits/gen3/client_end_impl.hpp` starts idle |
| state.disconnected | state 1, disconnected | Not talking to a server | done | `kits/gen3/client_end_impl.hpp` (idle) |
| state.authorizing | state 2, authorizing | Not used by the connect; kept for the CD key's check | not-taken | our design: no CD key and no authorize server |
| state.connecting | state 3, connecting | Asking the server for a challenge (`getchallenge`), again every 3 seconds | done | `kits/gen3/client_end_impl.hpp` (asking, every 3 s) |
| state.challenging | state 4, challenging | Sending the `connect` with the user info, again every 3 seconds; a local address starts here | done | `kits/gen3/client_end_impl.hpp` (connecting) |
| state.connected | state 5, connected | The channel is up; waiting for the game state | done | `kits/gen3/client_end_impl.hpp` |
| state.loading | state 6, loading | The game state came; the level is loading | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (the loading screen's foot names the map) |
| state.primed | state 7, primed | Loaded; waiting for the first snapshot | done | `kits/gen3/client_end_impl.hpp` |
| state.active | state 8, active | In the game | done | `kits/gen3/client_end_impl.hpp` |
| state.cinematic | state 9, cinematic | A film is playing full screen, no server | done | `games/shooters_edge/client/content/cinematic.cpp`: a film plays full screen over the title, shown 4 by 3, the menu put away while it does |
| join.port | port 27960 | The server port a `connect` assumes when none is given | done | `games/shooters_edge/games/q3/net/q3_remote.hpp` |
| join.authorize | `getKeyAuthorize <anonymous> <key>` | Before a connect to a remote server the CD key is sent to the authorize server | not-taken | our design: no CD key and no authorize server |
| join.motd-ask | `getmotd "<info>"` | A connect asks the update server for the message of the day | not-taken | our design (triage 2026-12-05): id's update server is gone; nothing to ask. |
| join.system-cheats | `sv_cheats` in the system info | The server's cheat switch becomes the client's: off holds every cheat setting at its default | done | `games/shooters_edge/games/q3/net/q3_remote.cpp`: held while joined, let go with the join; on lets them move |
| join.keepalive | (while loading) | Empty moves keep the connection alive while the level loads | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (a move every 50 ms while loading, docs/goals/M74h.md) |
| join.downloads | `download <file>`, `nextdl <block>`, `donedl` | Files the server names and the client lacks are fetched block by block over the game's connection, then the level is asked for again | done | `kits/gen3/client_end_impl.hpp`, `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| join.pure-proof | `cp <server id> <checksums>` | On a pure server the client sends checksums of the packs it loaded its modules from | done | `kits/gen3/packs.cpp` |
| join.restart-proof | `vdr` | After a video restart the client tells a pure server to forget its proof | not-taken | our design: no video restart reloads the packs |
| join.oob.echo | `echo <text>` out of band | A server's echo is answered with the text | done | kits/gen3/client_end_impl.hpp (`take_out_of_band`) |
| join.oob.print | `print <text>` out of band | The text is printed in the console (a refusal's reason, an rcon's answer) and kept for the connect screen | done | `kits/gen3/client_end_impl.hpp` |
| join.oob.disconnect | `disconnect` out of band | From the server's own address it ends the connection | done | `kits/gen3/client_end_impl.hpp` |
| join.timeout | (silence) | A server silent for `cl_timeout` seconds drops the client, counted over several frames so one hitch does not | done | `kits/gen3/client_end_impl.hpp` |
| join.drop-flood | (errors) | Four drop errors within 100 ms of each other turn fatal and end the program | not-taken | our design: a drop never ends the program |

## Messages a player reads

Quoted exactly. A row is `done` when ours says the same thing in its own words.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| msg.connect.usage | `usage: connect [server]` | `connect` with no server | done | `games/shooters_edge/net/remote.cpp` |
| msg.connect.bad-address | `Bad server address` | The name does not resolve | done | `games/shooters_edge/net/remote.cpp` (the join's own failure line) |
| msg.connect.resolved | `<server> resolved to <a.b.c.d>:<port>` | Printed as the connect starts | done | the connect says "<server> resolved to <address>" (`games/shooters_edge/games/q3/net/q3_remote.cpp`) |
| msg.connect.localhost | `Can't reconnect to localhost.` | `reconnect` with no earlier server, or after a local game | done | `games/shooters_edge/net/remote.cpp` ("you haven't joined a server yet") |
| msg.connect.not-connected | `Not connected to a server.` | `cmd`, `configstrings` or `serverstatus` with no server | done | `games/shooters_edge/net/game_commands.cpp` |
| msg.connect.unwanted-challenge | `Unwanted challenge response received.  Ignored.` | A challenge that was not asked for | done | "A challenge nobody asked for came. Ignored." (`kits/gen3/client_end_impl.hpp`) |
| msg.connect.dup | `Dup connect received.  Ignored.` | A second connect answer | done | `kits/gen3/client_end_impl.hpp` ("A second connect answer came. Ignored.") |
| msg.connect.not-connecting | `connectResponse packet while not connecting.  Ignored.` | A connect answer out of turn | done | `kits/gen3/client_end_impl.hpp` ("A connect answer came while not connecting. Ignored.") |
| msg.connect.other-address | `connectResponse from a different address.  Ignored.` then `<address> should have been <address>` | A connect answer from another address | done | `kits/gen3/client_end_impl.hpp` ("A connect answer came from <address>, not from <address>. Ignored.") |
| msg.connect.runt | `<address>: Runt packet` | A packet too short to be one | done | `kits/gen3/client_end_impl.hpp` ("<address> sent a packet too short to be one. Ignored.") |
| msg.drop.timeout | `Server connection timed out.` | The server went silent | done | `kits/gen3/client_end_impl.hpp` |
| msg.drop.unknown | `Server disconnected for unknown reason` | The server's out-of-band disconnect | done | `kits/gen3/client_end_impl.hpp` |
| msg.drop.reason | `Server Disconnected - <reason>` | The server dropped the client and said why (kicked, the server quit, ...) | done | `kits/gen3/client_end_impl.hpp` (the reason itself), shown by `games/shooters_edge/games/q3/net/q3_remote.cpp` |
| msg.drop.plain | `Server disconnected` | The server dropped the client with no reason | done | `kits/gen3/client_end_impl.hpp` |
| msg.drop.disconnected | `Disconnected from server` | The player's own `disconnect` | done | `games/shooters_edge/net/remote.cpp` ("disconnected from <server>") |
| msg.drop.banner | `********************` / `ERROR: <text>` / `********************` | Every drop's reason, printed between two rows of stars | done | a link the game breaks off itself (a message it cannot read, commands overflowing, a level's file it cannot have) is told as the reason between two rows of 20 stars, "ERROR: <text>"; a server's own goodbye, a timeout and a failed route keep our one line (`games/shooters_edge/games/q3/net/q3_remote.cpp`, `Q3ClientEvent::broken`) |
| msg.drop.overflow | `Client command overflow` | Too many commands to the server went unanswered | done | `kits/gen3/client_end_impl.hpp` |
| msg.drop.illegible | `CL_ParseServerMessage: Illegible server message` | A server message that does not read | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` ("The server's message could not be read: ...") |
| msg.drop.read-past | `CL_ParseServerMessage: read past end of server message` | A server message cut short | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (the same line, with the reason) |
| msg.drop.cycled | `CL_GetServerCommand: a reliable command was cycled out` | The client fell too far behind the server's commands | not-taken | our design: the window reads every server command as its message arrives (`kits/gen3/client_end_impl.hpp`), so none waits unread to be cycled out |
| msg.drop.server-error | (the server's own text) | A server's error text sent to the client is the drop's reason | done | `kits/gen3/client_end_impl.hpp` |
| msg.net.delta-invalid | `Delta from invalid frame (not supposed to happen!).` | A snapshot built on one the client never had | done | "A snapshot was thrown away: it was built on a snapshot that was never good" (`kits/gen3/client_end_impl.hpp`) |
| msg.net.delta-old | `Delta frame too old.` | A snapshot built on one the client no longer holds | done | "A snapshot was thrown away: the snapshot it was built on is too old" |
| msg.net.entities-old | `Delta parseEntitiesNum too old.` | The same for its entities | done | "A snapshot was thrown away: the things it was built on are too old" |
| msg.download.missing | `WARNING: You are missing some files referenced by the server:` then the files, `You might not be able to join the game` and `Go to the setting menu to turn on autodownload, or get the file elsewhere` | With downloads off, the packs the client lacks are listed and the join goes on | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (the level not at hand: the join ends naming the pack and `cl_allowdownload`; at hand: "The server reads packs this game does not have: <list>. ..." and "Set cl_allowdownload to 1 to fetch them, or get them elsewhere.") |
| msg.download.need | `Need paks: <list>` | With downloads on, the packs about to be fetched | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` (one "Fetching" line a pack, then "Fetched <pack> (<n> KiB)") |
| msg.download.unasked | `Server sending download, but no download was requested` | A block nobody asked for | done | `kits/gen3/client_end_impl.hpp` ("The server began sending a file nobody asked it for. Ignored.") |
| msg.download.create | `Could not create <file>` | The fetched file cannot be written | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` ("<pack> came but was not kept: <why>") |
| msg.download.refused | (the server's text) | A server that will not send a file says why, and the join ends | done | `games/shooters_edge/games/q3/net/q3_remote.cpp` ("The server will not send <pack>: <why>"; a level the window already holds is played without it) |
| msg.rcon.no-password | `You must set 'rconpassword' before` / `issuing an rcon command.` | `rcon` with no password set | done | `games/shooters_edge/games/q1/net/qw_admin.cpp` (its usage line names `rcon_password`) |
| msg.rcon.no-address | `You must either be connected,` / `or set the 'rconAddress' cvar` / `to issue rcon commands` | `rcon` while not connected and no address set | done | `games/shooters_edge/games/q1/net/qw_admin.cpp` |
| msg.record.usage | `record <demoname>` | `record` with too many words | done | `games/shooters_edge/client/listen/listen_record.cpp` |
| msg.record.already | `Already recording.` | `record` while recording | done | `games/shooters_edge/client/listen/listen_record.cpp` ("Recording to <file>.") |
| msg.record.not-in-level | `You must be in a level to record.` | `record` outside a game | done | `games/shooters_edge/client/listen/listen_record.cpp` (its own reason) |
| msg.record.sync | `WARNING: You should set 'g_synchronousClients 1' for smoother demo recording` | `record` while the server does not run clients in step | done | NetModule::record_warning: q3_module warns as record begins on a joined server whose g_synchronousClients is 0 |
| msg.record.to | `recording to demos/<name>.dm_68.` | The recording began | done | `games/shooters_edge/client/listen/listen_record.cpp` ("Recording to <path>.") |
| msg.record.open | `ERROR: couldn't open.` | The file cannot be written | done | `games/shooters_edge/client/listen/listen_record.cpp` (the reason) |
| msg.record.not | `Not recording a demo.` | `stoprecord` while not recording | done | `games/shooters_edge/client/listen/listen_record.cpp` (the same words) |
| msg.record.stopped | `Stopped demo.` | The recording ended | done | `games/shooters_edge/client/listen/listen_record.cpp` |
| msg.record.hud | `RECORDING <name>: <n>k` | Drawn on the screen while recording, with the file's size | done | `games/shooters_edge/games/q3/client/q3_game_screen.cpp` (`q3_recording_line`: the joined game's file and size, small letters centred at the top; tests/shooters_edge_q3_game_screen_test.cpp) |
| msg.demo.usage | `playdemo <demoname>` | `demo` with no name | done | `games/shooters_edge/client/demos/demo_playback.cpp` |
| msg.demo.found | `Demo file: demos/<name>.dm_<n>` / `Not found: demos/<name>.dm_<n>` | Each protocol's extension tried in turn | done | a bare name's search prints "Not found: demos/<name>.dm_<n>" for each protocol tried and "Demo file: ..." for the one played, after "Protocol <n> not supported for demos" for another protocol's name (`q3_demo_tries` in `games/shooters_edge/games/q3/client/q3_adapter.cpp`; the window prints them before the playdemo line); tried newest protocol first |
| msg.demo.protocol | `Protocol <n> not supported for demos` | A name ending `.dm_<n>` of a protocol the game cannot play | done | `games/shooters_edge/games/q3/client/q3_adapter.cpp`: a name ending `.dm_<n>` of a protocol other than 66, 67 or 68 is looked for under the game's own extensions instead (the game's own walk, after it says the protocol is not supported); only when none is there are these words the reason, so the line is not said when the walk finds one |
| msg.demo.open | `couldn't open demos/<name>.dm_68` | No such demo: a drop error | done | `games/shooters_edge/client/demos/demo_playback.cpp` (its own line) |
| msg.demo.truncated | `Demo file was truncated.` | The file ends mid-message; the demo ends there | done | `kits/gen3/demo_file_impl.hpp` (refused or ended with the reason) |
| msg.demo.timed | `<n> frames, <s> seconds: <f> fps` | A timed demo's result | done | `games/shooters_edge/client/demos/timedemo.cpp` (its own report) |
| msg.bind.usage | `bind <key> [command] : attach a command to a key` | `bind` alone | done | `engine/console/console_binds.cpp` |
| msg.bind.invalid | `"<key>" isn't a valid key` | An unknown key name | done | `engine/console/console_binds.cpp` |
| msg.bind.shows | `"<key>" = "<command>"` / `"<key>" is not bound` | `bind <key>` alone | done | `engine/console/console_binds.cpp` |
| msg.unbind.usage | `unbind <key> : remove commands from a key` | `unbind` alone | done | `engine/console/console_binds.cpp` |
| msg.cvar.readonly | `<name> is read only.` | Setting a read-only setting | done | `engine/console/cvar.cpp` |
| msg.cvar.init | `<name> is write protected.` | Setting one that only the command line may set | done | `engine/console/cvar.cpp` (said as read-only) |
| msg.cvar.latched | `<name> will be changed upon restarting.` | Setting a latched setting | done | `engine/console/console.cpp` |
| msg.cvar.cheat | `<name> is cheat protected.` | Setting a cheat setting with cheats off | done | `engine/console/cvar.cpp` |
| msg.cvar.usage | `usage: set <variable> <value>` (and for `seta`, `sets`, `setu`, `toggle`, `reset`) | Each command alone | done | `engine/console/console_builtins.cpp`, `engine/console/console_more.cpp` |
| msg.cmd.unknown | `Unknown command "<word>"` | A word nothing knows, while not connected | done | `engine/console/console.cpp` |
| msg.exec.ran | `execing <file>` / `couldn't exec <file>` | `exec` | done | `engine/console/console_builtins.cpp` |
| msg.condump | `Dumped console text to <file>.` | `condump` | done | `engine/console/view.cpp` |
| msg.writeconfig | `Writing <file>.` | `writeconfig` | done | `engine/console/console_more.cpp` |
| msg.servers.scan | `Scanning for servers on the local network...` | `localservers` | done | `localservers` says "Scanning for servers on the local network..." as it starts (`games/shooters_edge/games/q3/net/q3_remote_words.cpp`) |
| msg.servers.master | `Requesting servers from the master...` then `<n> servers parsed (total <n>)` | `globalservers` | done | `globalservers` says "Requesting servers from the master..." and, as each list comes in, "<n> servers parsed (total <n>)" (`games/shooters_edge/games/q3/net/q3_remote_words.cpp`) |
| msg.status.block | `Server settings:` / `Players:` / `num: score: ping: name:` | `serverstatus`'s answer | done | `games/shooters_edge/net/serverstatus.cpp` (`format_status`: the same block; checked against the original game's server) |
| msg.init | `----- Client Initialization -----` .. `----- Client Initialization Complete -----` | The start-up's banners in the console (the renderer's, the sound's and the file system's too) | not-taken | our design (triage 2026-12-05): Ours prints its own loading lines; s_show and s_testsound are covered by the synth and audition labs. |

## Demos


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| demo.record | `record <name>` | Records what the client receives to `demos/<name>.dm_68` | done | `games/shooters_edge/client/listen/listen_record.cpp`, `kits/gen3/client_end_impl.hpp` (docs/goals/M74c.md) |
| demo.record.auto | `record` | The first free of `demo0000` .. `demo9999` | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp` (`record_next`) |
| demo.record.midgame | (a recording begun mid-match) | Opens with a game state written from what the client holds, then waits for a whole snapshot | done | `kits/gen3/client_end_impl.hpp` |
| demo.record.end | (the file's end) | Two closing words mark the end, written by `stoprecord` or a disconnect | done | `kits/gen3/client_end_impl.hpp` |
| demo.record.level | (a new level while recording) | The recording runs on through a level change | done | `kits/gen3/client_end_impl.hpp` |
| demo.record.sp | `ui_recordSPDemo` | When set by the single-player menu, a second `record` is silently ignored | done | match_record: a recording begun with ui_recordSPDemo set (the hosted menu's cvar) is quiet: a second record is ignored, no RECORDING line (q3_recording_line) |
| demo.play | `demo <name>` | Plays `demos/<name>.dm_68` | done | `games/shooters_edge/client/demos/demo_playback.cpp`, `games/shooters_edge/games/q3/client/q3_demo_play.cpp` |
| demo.play.ext | `.dm_66`, `.dm_67`, `.dm_68` | With no extension each protocol's is tried in turn; a name with one is opened as named | done | `games/shooters_edge/games/q3/client/q3_demo_dm68.hpp` (docs/goals/M74g.md plays a pack's `.dm_66`) |
| demo.play.packs | (demos inside packs) | A demo is read through the search path, so one inside a pack plays | done | `games/shooters_edge/client/demos/demo_playback.cpp` (docs/goals/M74g.md) |
| demo.play.end | (the demo's end) | The client disconnects and runs `nextdemo` | done | the window leaves the recording and runs `nextdemo` (`games/shooters_edge/client/chat/team_chat.cpp` `demo_event`) |
| demo.play.key | (a key during a demo) | Any key or the first mouse button ends it and opens the menu | not-taken | Niclas 12-13: our play-bar keys stay, as key.demo-any |
| demo.timedemo | `timedemo 1` | The demo plays every frame once, as fast as it can, and prints frames, seconds and frames a second | done | `games/shooters_edge/client/demos/demo_playback.cpp` (`timedemo 1`, then `demo x`), the report from `games/shooters_edge/client/demos/timedemo.cpp` |
| demo.freeze | `cl_freezeDemo 1` | Holds the demo on its frame | done | `games/shooters_edge/games/q3/client/q3_cvars.cpp`: `cl_freezeDemo 1` holds the demo through our `demo_pause` (the `cvar.cl_freezedemo` row) |
| demo.avi | `cl_avidemo <fps>` | Steps the demo at that rate and writes a screenshot every frame | not-taken | our design (Niclas 2026-12-12): as cl_avidemo |
| demo.loop | `d1` | Closing the main menu with nothing loaded starts the demo loop again by the alias `d1` | not-taken | our design (Niclas 2026-12-12): ours has startdemos |
| demo.commands | (commands while a demo plays) | `cmd` and the user info are not sent anywhere while a demo plays | done | `games/shooters_edge/client/demos/demo_playback.cpp` |
| demo.first-frame | (the first frame) | The first snapshot is held a frame so the load's long frame does not skip the demo's start | done | `games/shooters_edge/games/q3/client/q3_demo_play.cpp`; verify: nothing of a demo's first second is skipped |

## Films

The game's films are `.roq` files in the packs' `video/` folder.


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| cin.command | `cinematic <file>` | Plays `video/<file>` full screen with its sound; the game's own sounds stop | done | `kits/gen3/roq.cpp` reads the film (held to the game's own films beside another decoder: every picture within 2 levels, the sound within one step); `games/shooters_edge/client/content/cinematic.cpp` plays it; lab `se-q3-film` |
| cin.hold | `cinematic <file> 1` | Holds the last frame when the film ends | done | `games/shooters_edge/client/content/cinematic.cpp`: the word 1 after a film's name holds its last picture until a key skips it; held by `tests/shooters_edge_cinematic_test.cpp` |
| cin.loop | `cinematic <file> 2` | Plays it again and again | done | `games/shooters_edge/client/content/cinematic.cpp`: the word 2 plays the film round and round until a key skips it |
| cin.end-hold | `demoend.roq`, `end.roq` | These two always hold their last frame | done | `games/shooters_edge/client/content/cinematic.cpp` (`always_holds`: until a key) |
| cin.logo | `cinematic idlogo.RoQ` | Played at every start with no other command given | done | `games/shooters_edge/client/content/install_configs.cpp` (`start_films`; the q3 load order's `start_films`): a start with no command on the command line plays `idlogo.RoQ` (tests/shooters_edge_install_configs_test.cpp) |
| cin.intro | `cinematic intro.RoQ` | Queued after the logo at the first start only (`com_introplayed`) | done | `games/shooters_edge/client/content/install_configs.cpp` (`start_films`): `intro.RoQ` after the logo while `com_introplayed` is 0, which is then set (the `cinematic` command takes a `+` chain, `games/shooters_edge/client/content/game_folder.cpp`) |
| cin.skip | (a key during a film) | Ends it and runs `nextdemo` | done | `games/shooters_edge/client/content/cinematic.cpp`: fire, jump or use in a game, and space, enter, escape or the first mouse button on the title (`film_keys`), held past a film's first second, skip it |
| cin.next | (the film's end) | Runs `nextdemo`; the menu comes back | done | `games/shooters_edge/client/content/cinematic.cpp`: at the film's end the chain's next file plays, and after the last the menu is back |
| cin.ingame | (a film on a wall) | A shader's video map plays a film on a surface in a level, with `r_inGameVideo` on | done | a material's video map plays its film on the wall (client/world/world_films.cpp), held by r_inGameVideo 0 |
| cin.menu | (a film in a menu) | The menus play films in a box (the CINEMATICS page, the level select's fly-throughs) | done | the CINEMATICS page plays each film (games/q3/menu/q3_pages_table.cpp); a hosted menu module's films play in its boxes (kits/gen3/films.cpp) |
| cin.sound | (a film's sound) | The film's own 22 kHz sound is fed to the mixer in step with the picture | done | `kits/gen3/roq.cpp`'s `roq_sound`: mono and stereo at 22,050 a second, played as the film's own recording |
| cin.slow-card | `HACK: approxmimating cinematic for Rage Pro or Voodoo` | On two old 3D cards the film is drawn at half size | not-taken | our design: no such cards |
