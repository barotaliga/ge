# Quake and QuakeWorld ledger: the client (console commands, settings, the messages it reads)

WORKING AREA. The single source of truth for what Quake and QuakeWorld have and Shooter's Edge
lacks (Niclas, 2026-11-21): every console command and setting of both stock clients and servers,
every builtin, protocol message, menu page, entity class, item, weapon number, impulse, message a
player sees, info key, deathmatch and teamplay rule and monster, one row each, marked against our
tree. Built by three clean-room readers from the stock id release (the Quake engine, the
QuakeWorld client and server and the QuakeWorld game program); no code, facts in our words.
Modern clients and servers are inventoried apart (`client-inventory.md`, `server-inventory.md`).

Statuses: `done` (ours does it, the file named), `missing` (ours lacks it or differs noticeably;
rank 1 noticed at once, 2 sometimes, 3 rare or cosmetic), `not-taken` (left out on purpose, the
reason named). The missing count only goes down: a PR that fills rows flips them to `done` here,
and a row found later is added here first. Progress is reported as the missing count.

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

(Built 2026-11-21 against main at #1237 with 217 missing (9 / 49 / 159); the first fill, Quake's
deathmatch rules on the arena, took it to 129; one tools row found while building it makes 130.
The second, the shared settings, masters and spectator lines, took it to 120; the third, the
rest of the deathmatch rules, the server's lines and the idle sway, to 88; the fourth, joining a
NetQuake server, Quake's tell, ping and version, the runes and gates, the menu words, user and
msg, the ambience and mouse settings and the rows other threads had already built, to 46; Quake
II's console fill (sizeup, sizedown, play, playvol, stopsound, built once for every game) to 41;
the fifth, the QuakeWorld server's star keys and checks and the client's path, rerecord, fullinfo,
chase_right and old config names, to 25; the sixth, sv_mapcheck, god and give by id, the
server's terminal, the frag log and its `log` query, the look keys, the turtle and net icons
and the download bar, to 15; the seventh, zombietime, the match settings in the server info,
the setup page's hostname and figure, the old ammunition box (and one row found filling it: the
big boxes' models), localid, and a recorded demo's coloured bursts, explosion2 and grappling beam,
to 6, and `cl_sbar` found only partly done makes 7. The last seven (`r_shadows`, `gl_flashblend`,
`cl_sbar`, `cl_hudswap`, the episode and level rows, QuakeWorld's status bar rows, the quit box)
took it to 0.)

This ledger is one of four halves, each its own file: the client (`q1-ledger-client.md`: console
commands, settings, the messages it reads, the tools), the client's game and the menus
(`q1-ledger-cgame-menus.md`: menu pages, temporary entities, the screen and the view), the server
(`q1-ledger-server.md`) and the game program with Quake's monsters (`q1-ledger-game.md`). The
statuses, the counts and the history are in the client half.

Reader 1 of the ledger (questions.md). Every console command and setting both stock clients register,
enumerated from their registrations (the Quake engine as one program, so its built-in server's own
settings appear here too and point at the SERVER section for their meaning; protocol words the
client sends to the server are listed and left to SERVER). A held command and its release are one row
(`+forward` stands for `+forward` and `-forward`). `q1`: the Quake engine; `qw`: the QuakeWorld
client; `both`: both register it. Defaults are the stock values. Our side was marked by our tree's
registrations and the window's own command and setting lists at start (`se +cmdlist +cvarlist`),
and from client-gaps.md and q1-sp-gaps.md where those notes already settled a row.

## 1. Console commands

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C1 | `cd` (both) | the music: play, loop, stop, pause, resume, eject, info | done | engine/audio/music_console.cpp (the kept soundtrack in place of the CD) |  |
| C2 | `+moveup` / `-moveup` (both) | swim up while held | done | genres/shooter/controls.cpp |  |
| C3 | `+movedown` / `-movedown` (both) | swim down while held | done | genres/shooter/controls.cpp |  |
| C4 | `+left` / `-left` (both) | turn left while held, at cl_yawspeed | done | genres/shooter/controls.cpp |  |
| C5 | `+right` / `-right` (both) | turn right while held, at cl_yawspeed | done | genres/shooter/controls.cpp |  |
| C6 | `+forward` / `-forward` (both) | move forward while held | done | genres/shooter/controls.cpp |  |
| C7 | `+back` / `-back` (both) | move back while held | done | genres/shooter/controls.cpp |  |
| C8 | `+lookup` / `-lookup` (both) | look up while held, at cl_pitchspeed | done | genres/shooter/controls.cpp |  |
| C9 | `+lookdown` / `-lookdown` (both) | look down while held, at cl_pitchspeed | done | genres/shooter/controls.cpp |  |
| C10 | `+strafe` / `-strafe` (both) | the mouse and turn keys sidestep while held | done | genres/shooter/controls.cpp |  |
| C11 | `+moveleft` / `-moveleft` (both) | step left while held | done | genres/shooter/controls.cpp |  |
| C12 | `+moveright` / `-moveright` (both) | step right while held | done | genres/shooter/controls.cpp |  |
| C13 | `+speed` / `-speed` (both) | run (or walk, with always run) while held | done | genres/shooter/controls.cpp (cl_run is our always-run) |  |
| C14 | `+attack` / `-attack` (both) | fire while held (button 0) | done | genres/shooter/controls.cpp |  |
| C15 | `+use` / `-use` (both) | the use button while held (button 2 in the move; read by some mods) | done | genres/shooter/controls.cpp (+use held but never sent: the classic games send only attack and jump) | 3 |
| C16 | `+jump` / `-jump` (both) | jump (and swim up) while held | done | genres/shooter/controls.cpp |  |
| C17 | `impulse` (both) | send an impulse number with the next move (weapons, cheats, mod commands) | done | games/shooters_edge/client/window/controls.cpp (also takes a list) |  |
| C18 | `+klook` / `-klook` (both) | the forward and back keys look up and down while held | done | genres/shooter/controls.cpp |  |
| C19 | `+mlook` / `-mlook` (both) | the mouse looks up and down while held | done | genres/shooter/controls.cpp |  |
| C20 | `entities` (q1) | list the client's entities with model, frame and place | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C21 | `disconnect` (both) | leave the server or stop the demo | done | games/shooters_edge/net/remote.cpp |  |
| C22 | `record` (both) | record a demo of the game being played (a map may be named to start it) | done | games/shooters_edge/client/listen/listen_record.cpp, net/match_record.hpp |  |
| C23 | `stop` (both) | stop recording | done | games/shooters_edge/client/listen/listen_record.cpp |  |
| C24 | `playdemo` (both) | play a demo at its own pace | done | games/shooters_edge/client/demos/demo_playback.cpp |  |
| C25 | `timedemo` (both) | play a demo as fast as it draws and print the frame rate | done | games/shooters_edge/client/demos/demo_playback.cpp, client/demos/timedemo.cpp |  |
| C26 | `stuffcmds` (both) | run the command line's + words (quake.rc calls it) | not-taken | the window runs the command line's + words itself after its start configs (client/window/main.cpp) |  |
| C27 | `exec` (both) | run a config file | done | engine/console/console_builtins.cpp |  |
| C28 | `echo` (both) | print the words to the console | done | engine/console/console_builtins.cpp, client/chat/team_chat.cpp |  |
| C29 | `alias` (both) | make a command from others, or list them | done | engine/console/console_builtins.cpp |  |
| C30 | `cmd` (both) | send the rest of the line to the server as a command | done | games/shooters_edge/net/game_commands.cpp |  |
| C31 | `wait` (both) | hold the rest of the command buffer to the next frame | done | engine/console/console_builtins.cpp |  |
| C32 | `path` (both) | print the search path (folders and packs) | done | games/shooters_edge/client/content/game_folder.cpp add_path_command over games/shooters_edge/classic/content/files.cpp search_path_text: the header, the first searched at the top, an archive with its file count | 3 |
| C33 | `toggleconsole` (both) | the console down or up | done | engine/console/view.cpp |  |
| C34 | `messagemode` (both) | type a chat line to everyone | done | engine/console/talk.cpp |  |
| C35 | `messagemode2` (both) | type a chat line to the team | done | engine/console/talk.cpp |  |
| C36 | `clear` (both) | empty the console's scrollback | done | engine/console/view.cpp |  |
| C37 | `gl_texturemode` (both) | the texture filter by its GL name (nearest, linear and the mip forms) | done | games/shooters_edge/classic/app/look.cpp (a setting of ours, not a command) |  |
| C38 | `timerefresh` (both) | spin the view once round and time the frames | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C39 | `envmap` (both) | write six views of the place as an environment map | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C40 | `pointfile` (both) | draw the leak trail of a map that failed to seal | not-taken | a mapper's tool: our map compiler names leaks itself (secli map check, the map-build lab) |  |
| C41 | `screenshot` (both) | save a picture of the screen | done | engine/capture/screenshot.cpp |  |
| C42 | `sizeup` (both) | one step larger view (less status bar) | done | games/shooters_edge/hud/layout.cpp: viewsize up 10, held by its range | - |
| C43 | `sizedown` (both) | one step smaller view (more status bar) | done | games/shooters_edge/hud/layout.cpp: viewsize down 10 | - |
| C44 | `force_centerview` (both) | level the view at once | done | genres/shooter/controls.cpp |  |
| C45 | `vid_nummodes` (both) | count the video modes | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C46 | `vid_describecurrentmode` (both) | describe the current video mode | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C47 | `vid_describemode` (both) | describe one video mode | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C48 | `vid_describemodes` (both) | list every video mode | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C49 | `status` (q1) | the server's name, map and every player's frags, time and address | done | games/shooters_edge/games/q1/net/qw_admin.cpp (on a game you host) |  |
| C50 | `quit` (both) | leave the game | done | games/shooters_edge/client/window/main.cpp |  |
| C51 | `god` (q1) | cheat: take no damage | done | games/shooters_edge/client/listen/listen.cpp (campaign), games/q1/server/commands.cpp |  |
| C52 | `notarget` (q1) | cheat: monsters do not see you | done | games/shooters_edge/client/listen/listen.cpp, games/q1/server/commands.cpp |  |
| C53 | `fly` (q1) | cheat: fly | done | games/shooters_edge/client/listen/listen.cpp, games/q1/server/commands.cpp |  |
| C54 | `map` (q1) | start a game on a map (the window becomes the server) | done | games/shooters_edge/client/window/main.cpp |  |
| C55 | `restart` (q1) | start the map again | done | games/shooters_edge/client/listen/listen.cpp (campaign), games/q1/server/commands.cpp |  |
| C56 | `changelevel` (q1) | go to another map keeping the players | done | games/shooters_edge/client/listen/listen.cpp, games/q1/server/commands.cpp |  |
| C57 | `changelevel2` (q1) | the mission pack's change of level that keeps the level's state | not-taken | not in the stock build (a build switch the stock release leaves off) |  |
| C58 | `connect` (both) | join a server by address | done | games/shooters_edge/net/remote.cpp (QuakeWorld and Quake II servers) |  |
| C59 | `reconnect` (both) | join the same server again (and the next signon after a map change) | done | games/shooters_edge/net/remote.cpp |  |
| C60 | `name` (q1) | your name | done | engine/console/view.cpp (a setting; q1 has a command) |  |
| C61 | `noclip` (q1) | cheat: pass through walls | done | games/shooters_edge/client/listen/listen.cpp, games/q1/server/commands.cpp |  |
| C62 | `version` (both) | print the build's version and date | done | net/remote.cpp (`version` prints "Version ShootersEdge 0.1"; no build date, so builds stay reproducible: docs/porting/client.md) | 3 |
| C63 | `please` (q1) | id staff only: grant the god bits by address | not-taken | not in the stock build (built only with the staff switch) |  |
| C64 | `say` (both) | chat to everyone | done | engine/console/talk.cpp |  |
| C65 | `say_team` (both) | chat to your team | done | engine/console/talk.cpp |  |
| C66 | `tell` (q1) | a private line to one player by name | done | games/q1/net/q1_remote.cpp (forwarded to a NetQuake server), client/listen/listen.cpp (to the window's own Quake server) | 3 |
| C67 | `color` (both) | your shirt and pants colours in one word | done | games/shooters_edge/client/window/settings.cpp (`color`: low four bits, past 13 held at 13; a change while joined goes out as setinfo, net/remote.cpp) |  |
| C68 | `kill` (both) | suicide | done | net/remote.cpp (`remote_rules_word`: kill, pause and serverinfo go to the QuakeWorld server joined) |  |
| C69 | `pause` (both) | pause or resume the game | done | net/remote.cpp (as C68) |  |
| C70 | `spawn` (q1) | signon word the client sends; typed, it is refused | not-taken | a protocol word, not a player command (the SERVER section reads it) |  |
| C71 | `begin` (q1) | signon word the client sends | not-taken | a protocol word (SERVER section) |  |
| C72 | `prespawn` (q1) | signon word the client sends | not-taken | a protocol word (SERVER section) |  |
| C73 | `kick` (q1) | remove a player from the game you host | done | games/shooters_edge/games/q1/net/qw_admin.cpp |  |
| C74 | `ping` (q1) | every player's ping on the server | done | games/q1/net/q1_remote.cpp, client/listen/listen.cpp (forwarded as tell is) | 3 |
| C75 | `load` (q1) | load a saved game (s0..s11) | done | games/shooters_edge/client/content/game_folder.cpp |  |
| C76 | `save` (q1) | save the game to a slot | done | games/shooters_edge/client/content/game_folder.cpp |  |
| C77 | `give` (q1) | cheat: weapons, ammo, health, armour or keys | done | games/shooters_edge/client/listen/listen.cpp, games/q1/server/commands.cpp |  |
| C78 | `startdemos` (q1) | the demos the title loop plays in turn | done | games/shooters_edge/client/window/main.cpp |  |
| C79 | `demos` (q1) | go back to the title demo loop | done | games/shooters_edge/client/module/game_adapter.cpp (ours lists the recordings; kept by choice, q1-sp-gaps.md) |  |
| C80 | `stopdemo` (q1) | stop the demo playing | done | games/shooters_edge/client/window/main.cpp |  |
| C81 | `viewmodel` (q1) | point a viewthing entity at a model (model viewer) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge (our models lab views models) |  |
| C82 | `viewframe` (q1) | the viewthing's frame | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C83 | `viewnext` (q1) | the viewthing's next frame | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C84 | `viewprev` (q1) | the viewthing's previous frame | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C85 | `mcache` (q1) | list the model cache | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C86 | `toggle_auxlook` (q1) | DOS aux device look toggle | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C87 | `joyadvancedupdate` (both) | re-read the advanced joystick axes | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C88 | `bind` (both) | set or show what a key runs | done | engine/console/console_binds.cpp |  |
| C89 | `unbind` (both) | clear a key | done | engine/console/console_binds.cpp |  |
| C90 | `unbindall` (both) | clear every key | done | engine/console/console_binds.cpp |  |
| C91 | `togglemenu` (both) | the menu open or closed (Escape) | done | games/shooters_edge/menu/game_menu.cpp |  |
| C92 | `menu_main` (both) | open the main menu | done | games/shooters_edge/menu/game_menu.cpp |  |
| C93 | `menu_singleplayer` (q1) | open SINGLE PLAYER | done | menu/game_menu.cpp (menu_singleplayer) | 3 |
| C94 | `menu_load` (q1) | open LOAD | done | menu/game_menu.cpp (menu_load) | 3 |
| C95 | `menu_save` (q1) | open SAVE | done | menu/game_menu.cpp (menu_save) | 3 |
| C96 | `menu_multiplayer` (q1) | open MULTIPLAYER | done | menu/game_menu.cpp (menu_multiplayer) | 3 |
| C97 | `menu_setup` (q1) | open SETUP | done | menu/game_menu.cpp (menu_setup) | 3 |
| C98 | `menu_options` (both) | open OPTIONS | done | games/shooters_edge/menu/game_menu.cpp |  |
| C99 | `menu_keys` (both) | open CUSTOMIZE CONTROLS | done | menu/game_menu.cpp (menu_keys: the game's own key page, else CUSTOMIZE CONTROLS) | 3 |
| C100 | `menu_video` (both) | open the video page | done | menu/game_menu.cpp (menu_video) | 3 |
| C101 | `help` (both) | open the help pages (ours: what a name means) | done | menu HELP page (menu/main_menu.cpp); the console word help explains a setting instead |  |
| C102 | `menu_quit` (both) | open the quit question | done | games/shooters_edge/menu/game_menu.cpp |  |
| C103 | `net_stats` (q1) | the network layer's counters | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C104 | `ban` (q1) | ban an address on the listen server (NetQuake transport) | not-taken | the NetQuake transport is not served by the window; our server's bans are the SERVER section's |  |
| C105 | `test` (q1) | query a NetQuake server's players (network test) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C106 | `test2` (q1) | query a NetQuake server's rules (network test) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C107 | `slist` (q1) | search the LAN for NetQuake games | not-taken | covered by JOIN A GAME's server list (menu/servers_page.cpp), which finds LAN and master servers; NetQuake servers are not joined (see C-connect-nq) |  |
| C108 | `listen` (q1) | allow or forbid network players on your game | done | the host page's SERVER row (menu/main_menu.cpp) opens the game to others |  |
| C109 | `maxplayers` (q1) | the player count of the next game | done | the host page's MAX PLAYERS; `maxplayers` a synonym of `sv_maxclients` in Quake's layer (client/window/cvar_layers.cpp) |  |
| C110 | `port` (q1) | the UDP port of the next game | done | the Quake spelling of sv_port (client/window/cvar_layers.cpp): the port the next game is served on (0: nobody joins) | 3 |
| C111 | `+showscores` / `-showscores` (both) | the scoreboard while held | done | games/shooters_edge/client/window/controls.cpp |  |
| C112 | `play` (both) | play a sound file once | done | games/shooters_edge/client/sound/menu_sound.cpp: each sound once, "Couldn't load sound/<name>" when missing | - |
| C113 | `playvol` (both) | play a sound file at a volume | done | games/shooters_edge/client/sound/menu_sound.cpp | - |
| C114 | `stopsound` (both) | stop every sound | done | games/shooters_edge/client/sound/menu_sound.cpp: every sound stopped, the music plays on | - |
| C115 | `soundlist` (both) | list the loaded sounds | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C116 | `soundinfo` (both) | the sound device's format | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C117 | `sbinfo` (q1) | the DOS Sound Blaster's settings | not-taken | platform: DOS sound card |  |
| C118 | `vid_testmode` (both) | try a video mode for a few seconds | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C119 | `gamma` (both) | the brightness curve (a command on some platforms) | done | games/shooters_edge/classic/app/look.cpp (a setting) |  |
| C120 | `vid_debug` (both) | print the video driver's state | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C121 | `vid_forcemode` (both) | switch to a video mode at once | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C122 | `vid_windowed` (both) | go to the windowed mode | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays); vid_fullscreen 0 does it |  |
| C123 | `vid_fullscreen` (both) | go to the full-screen mode | done | engine/platform/window_cvars.cpp (a setting of ours, not a command) |  |
| C124 | `vid_minimize` (both) | minimize the window | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C125 | `v_cshift` (both) | a tint of the view by the console (four numbers) | done | client/window/main.cpp (`v_cshift`), app/effects.cpp (the open-air tint, Screen::air) |  |
| C126 | `bf` (both) | the bonus flash, as the server stuffs it on a pickup | done | games/shooters_edge/classic/app/effects.cpp (cl_bonusflash; read from stuffed text, client-gaps.md) |  |
| C127 | `centerview` (both) | level the view smoothly (v_centerspeed) | done | genres/shooter/controls.cpp |  |
| C128 | `flush` (both) | empty the model cache | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C129 | `changing` (qw) | the server's word before a map change: stop drawing, keep the connection | done | games/shooters_edge/games/q1/net/qw_client.cpp |  |
| C130 | `rerecord` (qw) | reconnect and record from the start | done | net/match_record.cpp: the recording stopped, the last server joined again and recorded from the start of the join | 3 |
| C131 | `skins` (qw) | fetch every player's skin again | done | games/shooters_edge/games/q1/net/qw_client.cpp (as the server stuffs it); typed, the shared `skins` (games/q2/net/q2_remote.cpp) reads every skin again |  |
| C132 | `allskins` (qw) | one skin on everyone, or each their own | done | games/shooters_edge/classic/app/look.cpp |  |
| C133 | `rcon` (qw) | a command to the server's console by password | done | games/shooters_edge/games/q1/net/qw_admin.cpp |  |
| C134 | `packet` (qw) | send a connectionless packet to an address | done | games/shooters_edge/games/q1/net/qw_client.cpp (as stuffed); not a typed word |  |
| C135 | `user` (qw) | one player's user info | done | net/remote.cpp (`user <name|id>`, from the user info the server last told; games/q1/net/qw_client.cpp keeps each slot's user id) | 3 |
| C136 | `users` (qw) | every player's user id, frags and name | done | games/shooters_edge/games/q1/net/qw_admin.cpp |  |
| C137 | `setinfo` (qw) | set or list your user info | done | engine/console/console_builtins.cpp |  |
| C138 | `fullinfo` (qw) | the whole user info in one string (the server stuffs it at connect) | done | net/remote.cpp: each pair set (a setting's key sets it, others kept for the next join); pmodel and emodel skipped, star keys refused, MISSING VALUE | 3 |
| C139 | `fullserverinfo` (qw) | the whole server info from the server | done | games/shooters_edge/games/q1/net/qw_client.cpp |  |
| C140 | `download` (qw) | download a file from the server | done | games/shooters_edge/games/q1/net/qw_client.cpp (the missing files fetched at signon); not a typed word |  |
| C141 | `nextul` (qw) | send the next piece of an upload the server asked for | not-taken | we refuse uploads (protocol.md, clc upload) |  |
| C142 | `stopul` (qw) | stop an upload | not-taken | we refuse uploads |  |
| C143 | `serverinfo` (qw) | show the server info | done | engine/console/console_builtins.cpp |  |
| C144 | `windows` (qw) | switch to the desktop | not-taken | platform: Windows only |  |
| C145 | `togglechat` (qw) | show or hide chat lines in the notify area | done | client/window/cvar_layers.cpp (Quake's synonym of toggleconsole, which it is in that game: it does not hide chat) | 3 |
| C146 | `snap` (qw) | a screenshot sent to the server (an admin asks) | not-taken | we answer no uploads (scr_allowsnap 0 in effect) |  |
| C147 | `+showteamscores` / `-showteamscores` (qw) | the team scoreboard while held | done | games/shooters_edge/client/window/controls.cpp |  |
| C148 | `connect` to a NetQuake server (q1) | join a server of the single-player protocol (version 15) by address | done | games/q1/net/q1_remote.cpp (a server on port 26000 is joined on protocol 15: signon, moves, string commands, the goodbye; tests/shooters_edge_q1_remote_test.cpp) | 2 |

## 2. Settings (cvars)

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C149 | `chase_back` (q1, 100) | the chase camera's distance behind | done | engine/camera/cvars.cpp cl_chasedist; cam_dist (client/demos/demo_playback.cpp) for the third person |  |
| C150 | `chase_up` (q1, 16) | the chase camera's height | done | `chase_up` a synonym of `cam_up` (client/demos/demo_playback.cpp): the chase camera raised above the eye, short of a ceiling, live and in demos; ours defaults to 0 |  |
| C151 | `chase_right` (q1, 0) | the chase camera's side offset | done | cam_side with Quake's spelling chase_right (client/demos/demo_playback.cpp, demo_eyes.cpp): units to the player's left | 3 |
| C152 | `chase_active` (q1, 0) | the view from a chase camera behind yourself | done | cam_thirdperson (client/demos/demo_playback.cpp) in the same meaning |  |
| C153 | `cl_upspeed` (both, 200) | swim up and down speed asked | done | genres/shooter/controls.cpp |  |
| C154 | `cl_forwardspeed` (both, 200) | forward speed asked | done | genres/shooter/controls.cpp |  |
| C155 | `cl_backspeed` (both, 200) | back speed asked | done | genres/shooter/controls.cpp |  |
| C156 | `cl_sidespeed` (both, 350) | sidestep speed asked | done | genres/shooter/controls.cpp |  |
| C157 | `cl_movespeedkey` (both, 2.0) | running multiplies the speeds by this | done | genres/shooter/controls.cpp |  |
| C158 | `cl_yawspeed` (both, 140) | turn rate of the turn keys | done | genres/shooter/controls.cpp |  |
| C159 | `cl_pitchspeed` (both, 150) | look rate of the look keys | done | genres/shooter/controls.cpp |  |
| C160 | `cl_anglespeedkey` (both, 1.5) | running multiplies the key turn rates by this | done | genres/shooter/controls.cpp |  |
| C161 | `_cl_name` (q1, player) | the saved name an old config carries | done | Quake's spelling of name (client/window/cvar_layers.cpp) | 3 |
| C162 | `_cl_color` (q1, 0) | the saved colours an old config carries | done | client/window/cvar_layers.cpp: shirt times 16 plus pants sets topcolor and bottomcolor; shown as one number | 3 |
| C163 | `cl_shownet` (both, 0) | print each message's size or name as it is read | not-taken | a developer or profiling tool: ours are framestats, the labs and ge (showpackets is ours) |  |
| C164 | `cl_nolerp` (q1, 0) | draw entities where the packet says, no smoothing | done | games/shooters_edge/net/remote.cpp |  |
| C165 | `lookspring` (both, 0) | the view recentres when mouse look is released | done | genres/shooter/controls.cpp |  |
| C166 | `lookstrafe` (both, 0) | mouse look also sidesteps | done | genres/shooter/controls.cpp |  |
| C167 | `sensitivity` (both, 3) | mouse speed | done | genres/shooter/controls.cpp |  |
| C168 | `m_pitch` (both, 0.022) | mouse up-down scale (negative inverts) | done | genres/shooter/controls.cpp |  |
| C169 | `m_yaw` (both, 0.022) | mouse turn scale | done | genres/shooter/controls.cpp |  |
| C170 | `m_forward` (both, 1) | mouse forward-back scale with mouse look off | done | genres/shooter/controls.cpp |  |
| C171 | `m_side` (both, 0.8) | mouse sidestep scale with +strafe | done | genres/shooter/controls.cpp (the mouse's sideways counts times sensitivity times m_side, 0.8) | 3 |
| C172 | `registered` (both, 0) | whether the full game's pack is loaded (the program reads it) | done | games/shooters_edge/client/content/installs.cpp, games/q1/server/qc_server.cpp |  |
| C173 | `cmdline` (q1, 0) | the command line, readable by the program | not-taken | nothing in play reads it |  |
| C174 | `con_notifytime` (both, 3) | how long the notify lines stay | done | engine/console/view.cpp |  |
| C175 | `d_subdiv16` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C176 | `d_mipcap` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C177 | `d_mipscale` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C178 | `gl_nobind` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C179 | `gl_max_size` (both, 1024) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C180 | `gl_picmip` (both, 0) | drop texture detail by mip levels | done | games/shooters_edge/classic/app/look.cpp |  |
| C181 | `gl_subdivide_size` (both, 128) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C182 | `r_norefresh` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C183 | `r_drawentities` (both, 1) | draw the models (0 hides them) | done | games/shooters_edge/classic/app/look.cpp |  |
| C184 | `r_drawviewmodel` (both, 1) | draw the held weapon | done | games/shooters_edge/view/hand.cpp |  |
| C185 | `r_speeds` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C186 | `r_fullbright` (both, 0) | draw the world with no lightmaps (cheat) | done | games/shooters_edge/classic/app/look.cpp |  |
| C187 | `r_lightmap` (both, 0) | draw the lightmaps alone | done | games/shooters_edge/classic/app/look.cpp |  |
| C188 | `r_shadows` (both, 0) | blob shadows under models | done | games/shooters_edge/client/window/cvar_layers.cpp (Quake's own, never saved) over client/figures/model_shadow.hpp's fixed light (`fixed_light`: every shadow slides toward -x by 0.707 a unit of height, half dark, a unit above the floor, on any floor); drawn by world_models.cpp as Quake II's `gl_shadows` is. The held weapon casts none (q1-qw-console-facts.md § 27.4 marks its shadow derived) | 3 |
| C189 | `r_mirroralpha` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C190 | `r_wateralpha` (both, 1) | see-through water | done | games/shooters_edge/classic/app/look.cpp |  |
| C191 | `r_dynamic` (both, 1) | dynamic lights on the world | done | games/shooters_edge/classic/app/look.cpp |  |
| C192 | `r_novis` (both, 0) | a renderer switch or diagnostic | done | a cheat on the map's cull (`games/shooters_edge/client/window/cvar_layers.cpp`'s `add_map_cheats`, with `r_nocull`, `r_drawworld` and `r_showtris`) |  |
| C193 | `gl_finish` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C194 | `gl_clear` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C195 | `gl_cull` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C196 | `gl_texsort` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C197 | `gl_smoothmodels` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C198 | `gl_affinemodels` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C199 | `gl_polyblend` (both, 1) | the screen tints drawn at all | done | games/shooters_edge/classic/app/look.cpp |  |
| C200 | `gl_flashblend` (both, 1) | dynamic lights drawn as glowing spheres instead of lighting | done | games/shooters_edge/classic/flash_blend.hpp (the disc, QuakeWorld's four colours, the eye inside tinting orange, the player's own lights none), drawn by games/shooters_edge/client/world/world_models.cpp as added sprites (render/sprite_shapes.hpp's `glow_disc_frame`); the walls, doors and lifts unlit by them (world_draw.cpp). Default 0, where the GL client's was 1: our walls take the moment's light as the software client's did (cvar_layers.cpp) | 3 |
| C201 | `gl_playermip` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C202 | `gl_nocolors` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C203 | `gl_keeptjunctions` (both, 0/1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C204 | `gl_reporttjunctions` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C205 | `gl_doubleeys` (q1, 1) | the eyes model drawn larger | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C206 | `viewsize` (both, 100) | the view size and how much status bar shows | done | games/shooters_edge/hud/layout.cpp |  |
| C207 | `fov` (both, 90) | the field of view | done | synonym of cl_fov (client/window/cvar_layers.cpp) |  |
| C208 | `scr_conspeed` (both, 300) | how fast the console slides | done | games/shooters_edge/client/window/game_start.cpp |  |
| C209 | `scr_centertime` (both, 2) | how long a centre print stays | done | games/shooters_edge/classic/app/look.cpp, client/window/cvar_layers.cpp |  |
| C210 | `showram` (both, 1) | the low-memory icon | not-taken | no fixed memory cache to run out of |  |
| C211 | `showturtle` (both, 0) | the slow-frame turtle icon | done | client/hud/trouble_icons.cpp: the turtle after three frames of 0.1 s or more, showturtle (client/window/window_cvars.cpp) | 3 |
| C212 | `showpause` (both, 1) | the pause picture | done | games/shooters_edge/client/window/window_cvars.cpp |  |
| C213 | `scr_printspeed` (both, 8) | how fast the finale text types out | done | client/window/window_cvars.cpp, client/hud/scores.cpp (characters a second, 8 by default) | 3 |
| C214 | `gl_triplebuffer` (both, 1) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C215 | `vid_mode` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C216 | `vid_redrawfull` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C217 | `vid_waitforrefresh` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C218 | `m_filter` (both, 0) | average the mouse over two frames | done | genres/shooter/mouse_feel.cpp |  |
| C219 | `gl_ztrick` (both, 1) | a depth buffer speed trick | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C220 | `in_mouse` (q1, 1) | use the mouse at all (Linux) | not-taken | platform: SDL takes the mouse (in_raw is ours) |  |
| C221 | `in_dgamouse` (q1, 1) | the X server's direct mouse (Linux) | not-taken | platform |  |
| C222 | `_vid_default_mode` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C223 | `_vid_default_mode_win` (both, 3) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C224 | `vid_wait` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C225 | `vid_nopageflip` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C226 | `_vid_wait_override` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C227 | `vid_config_x` (both, 800) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C228 | `vid_config_y` (both, 600) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C229 | `vid_stretch_by_2` (both, 1) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C230 | `_windowed_mouse` (both, 0) | take the mouse in a window | not-taken | platform: the window always takes the mouse in play |  |
| C231 | `host_framerate` (q1, 0) | fixed time per frame (slow or fast motion) | done | games/shooters_edge/client/window/window_cvars.cpp |  |
| C232 | `host_speeds` (both, 0) | print the frame's time per part | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C233 | `sys_ticrate` (q1, 0.05) | the dedicated server's frame time | not-taken | the window's server steps by its own fixed clock (SERVER section) |  |
| C234 | `serverprofile` (q1, 0) | print the server's time per frame | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C235 | `fraglimit` (q1, 0) | frags that end the match | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp, menu host page |  |
| C236 | `timelimit` (q1, 0) | minutes that end the match | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp, menu host page |  |
| C237 | `teamplay` (q1, 0) | team rules | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp, menu host page |  |
| C238 | `samelevel` (q1, 0) | stay on the same map | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp |  |
| C239 | `noexit` (q1, 0) | the exit kills in deathmatch | done | games/q1/server/qc_server.cpp's setting, the window's listen server's too | 3 |
| C240 | `developer` (both, 0) | print developer messages (the program's dprint lines) | done | games/q1/server/qc_server.cpp developer: a Quake single-player program's dprint lines only with it on (games/q1/server/bi_message.cpp) | 3 |
| C241 | `skill` (q1, 1) | the next map's skill | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_coop_game.cpp, menu SKILL |  |
| C242 | `deathmatch` (q1, 0) | deathmatch rules | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp, menu GAME TYPE |  |
| C243 | `coop` (q1, 0) | cooperative rules | done | the window's own server (the SERVER section checks the meaning): client/listen/coop_mode.cpp |  |
| C244 | `pausable` (q1, 1) | whether pause works in a network game | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp |  |
| C245 | `temp1` (q1, 0) | a spare setting some mods read | done | games/q1/server/qc_server.cpp's setting, the window's listen server's too | 3 |
| C246 | `joystick` (both, 0) | use the joystick | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C247 | `joybuttons` (q1, 4) | DOS joystick buttons | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C248 | `auxlook` (q1, 1) | DOS aux look | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C249 | `joyname` (both, joystick) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C250 | `joyadvanced` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C251 | `joyadvaxisx` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C252 | `joyadvaxisy` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C253 | `joyadvaxisz` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C254 | `joyadvaxisr` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C255 | `joyadvaxisu` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C256 | `joyadvaxisv` (both, 0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C257 | `joyforwardthreshold` (both, 0.15) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C258 | `joysidethreshold` (both, 0.15) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C259 | `joypitchthreshold` (both, 0.15) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C260 | `joyyawthreshold` (both, 0.15) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C261 | `joyforwardsensitivity` (both, -1.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C262 | `joysidesensitivity` (both, -1.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C263 | `joypitchsensitivity` (both, 1.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C264 | `joyyawsensitivity` (both, -1.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C265 | `joywwhack1` (both, 0.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C266 | `joywwhack2` (both, 0.0) | a joystick axis or threshold | not-taken | the old joystick axis table: devices, axes and bindings are engine/input (gamepads, sticks, wheels) and stronger |  |
| C267 | `net_messagetimeout` (q1, 300) | drop a silent NetQuake connection after this | not-taken | the NetQuake transport is not used by the window (SERVER section for ours) |  |
| C268 | `hostname` (q1, UNNAMED) | the server's name | done | the window's own server (the SERVER section checks the meaning): games/q1/net/qw_game.cpp |  |
| C269 | `_config_com_port` (q1, 0x3f8) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C270 | `_config_com_irq` (q1, 4) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C271 | `_config_com_baud` (q1, 57600) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C272 | `_config_com_modem` (q1, 1) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C273 | `_config_modem_dialtype` (q1, T) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C274 | `_config_modem_clear` (q1, ATZ) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C275 | `_config_modem_init` (q1, empty) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C276 | `_config_modem_hangup` (q1, AT H) | the serial or modem link's settings | not-taken | platform: DOS serial and modem play |  |
| C277 | `idgods` (q1, 0) | id staff god mode | not-taken | not in the stock build |  |
| C278 | `r_draworder` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C279 | `r_timegraph` (both, 0) | each frame's time as columns along the bottom | done | a synonym of every game's `timegraph` (`games/shooters_edge/client/hud/screen_2d.cpp`), a unit of the screen a millisecond |  |
| C280 | `r_graphheight` (both, 10/15) | the time graph's height in 10 ms steps of two rows | not-taken | every game's `graphheight` holds the graph in units of the screen (`client/hud/screen_2d.hpp`); a spelling in 10 ms steps would mean another thing by one name |  |
| C281 | `r_clearcolor` (both, 2) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C282 | `r_waterwarp` (both, 1) | the view sways under water | done | games/shooters_edge/classic/app/look.cpp |  |
| C283 | `r_polymodelstats` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C284 | `r_dspeeds` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C285 | `r_drawflat` (both, 0) | surfaces drawn in flat colours | done | games/shooters_edge/classic/app/look.cpp |  |
| C286 | `r_ambient` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C287 | `r_reportsurfout` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C288 | `r_maxsurfs` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C289 | `r_numsurfs` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C290 | `r_reportedgeout` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C291 | `r_maxedges` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C292 | `r_numedges` (both, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C293 | `r_aliastransbase` (both, 200) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C294 | `r_aliastransadj` (both, 100) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C295 | `bgmvolume` (both, 1) | music volume | done | engine/audio/music_console.cpp |  |
| C296 | `volume` (both, 0.7) | sound volume | done | engine/platform/window_cvars.cpp |  |
| C297 | `nosound` (both, 0) | no sound at all | not-taken | covered by volume 0 |  |
| C298 | `precache` (both, 1) | load every sound at map load | not-taken | sounds are loaded as the game needs them |  |
| C299 | `loadas8bit` (both, 0) | load sounds at 8 bits | not-taken | platform memory saving |  |
| C300 | `bgmbuffer` (both, 4096) | the music buffer size | not-taken | platform |  |
| C301 | `ambient_level` (both, 0.3) | how loud the water and sky ambience is | done | client/window/cvar_layers.cpp, sound/ambience.hpp (the leaf's level times ambient_level; 0 silences at once) | 3 |
| C302 | `ambient_fade` (both, 100) | how fast the ambience swells and fades | done | client/window/cvar_layers.cpp, sound/ambience.cpp (the level moves fade/255 of full a second) | 3 |
| C303 | `snd_noextraupdate` (both, 0) | mix sound only once a frame | not-taken | platform: our mixer runs on its own thread |  |
| C304 | `snd_show` (both, 0) | print the sounds playing | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C305 | `_snd_mixahead` (both, 0.1) | how far ahead sound is mixed | done | client/sound/room_ear.cpp (`s_mixahead` in the classic layer, `_snd_mixahead` its spelling; the device's lead) |  |
| C306 | `sys_linerefresh` (both, 0) | Linux refresh test | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C307 | `vid_fullscreen_mode` (both, 3) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C308 | `vid_windowed_mode` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C309 | `block_switch` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C310 | `vid_window_x` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C311 | `vid_window_y` (both, 0) | a video mode or window setting | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C312 | `pixel_multiply` (q1, 2) | Sun XIL pixel scale | not-taken | platform video modes: the window, its size and its display are engine/platform (vid_fullscreen, vid_displays) |  |
| C313 | `lcd_x` (both, 0) | stereo shutter glasses eye split | not-taken | platform: old stereo hardware |  |
| C314 | `lcd_yaw` (q1, 0) | stereo shutter glasses eye angle | not-taken | platform: old stereo hardware |  |
| C315 | `scr_ofsx` (q1, 0) | move the eye by a fixed amount across (debug) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C316 | `scr_ofsy` (q1, 0) | move the eye by a fixed amount sideways (debug) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C317 | `scr_ofsz` (q1, 0) | move the eye by a fixed amount up (debug) | not-taken | a developer or profiling tool: ours are framestats, the labs and ge |  |
| C318 | `cl_rollspeed` (both, 200) | side speed that gives the full roll | done | engine/camera/cvars.cpp |  |
| C319 | `cl_rollangle` (both, 2.0) | the view's roll when sidestepping | done | engine/camera/cvars.cpp |  |
| C320 | `cl_bob` (both, 0.02) | how much the view bobs while walking | done | engine/camera/cvars.cpp |  |
| C321 | `cl_bobcycle` (both, 0.6) | the bob's period | done | engine/camera/cvars.cpp |  |
| C322 | `cl_bobup` (both, 0.5) | the share of the bob spent rising | done | engine/camera/cvars.cpp |  |
| C323 | `v_kicktime` (both, 0.5) | how long a hit kicks the view | done | engine/camera/cvars.cpp |  |
| C324 | `v_kickroll` (both, 0.6) | how far a hit rolls the view | done | engine/camera/cvars.cpp |  |
| C325 | `v_kickpitch` (both, 0.6) | how far a hit pitches the view | done | engine/camera/cvars.cpp |  |
| C326 | `v_iyaw_cycle` (both, 2) | the idle sway's yaw period | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C327 | `v_iroll_cycle` (both, 0.5) | the idle sway's roll period | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C328 | `v_ipitch_cycle` (both, 1) | the idle sway's pitch period | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C329 | `v_iyaw_level` (both, 0.3) | the idle sway's yaw size | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C330 | `v_iroll_level` (both, 0.1) | the idle sway's roll size | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C331 | `v_ipitch_level` (both, 0.3) | the idle sway's pitch size | done | games/shooters_edge/client/view/present.cpp (bound in the classic layer onto engine/camera/first_person.hpp's idle sway axes) | 3 |
| C332 | `v_idlescale` (both, 0) | how much the view sways when idle | done | engine/camera/cvars.cpp |  |
| C333 | `crosshair` (both, 0) | draw the crosshair | done | engine/hud/crosshair.cpp |  |
| C334 | `cl_crossx` (both, 0) | crosshair offset across | done | engine/hud/crosshair.cpp |  |
| C335 | `cl_crossy` (both, 0) | crosshair offset down | done | engine/hud/crosshair.cpp |  |
| C336 | `gl_cshiftpercent` (both, 100) | how strong every tint is | done | games/shooters_edge/classic/app/look.cpp |  |
| C337 | `v_centermove` (both, 0.15) | how far you walk before the view recentres (lookspring) | done | genres/shooter/controls.cpp |  |
| C338 | `v_centerspeed` (both, 500) | how fast the view recentres | done | genres/shooter/controls.cpp |  |
| C339 | `gamma` (both, 1) | brightness | done | games/shooters_edge/classic/app/look.cpp |  |
| C340 | `cl_hightrack` (qw, 0) | a spectator tracks the top fragger | done | games/shooters_edge/client/demos/demo_playback.cpp |  |
| C341 | `cl_chasecam` (qw, 0) | a spectator tracking a player sees through his eyes | not-taken | always on: a tracked player is seen through his eyes (client/demos/demo_eyes.cpp) or from behind by `cam_thirdperson`; there is no off state to map, so the word is not registered |  |
| C342 | `cl_camera_maxpitch` (qw, 10) | the old tracking camera's pitch limit | not-taken | that camera is replaced by cam_thirdperson and the eyes |  |
| C343 | `cl_camera_maxyaw` (qw, 30) | the old tracking camera's yaw limit | not-taken | as cl_camera_maxpitch |  |
| C344 | `cl_nodelta` (qw, 0) | ask for full entity lists, never deltas | not-taken | a developer or profiling tool: ours are framestats, the labs and ge (a network debugging switch) |  |
| C345 | `rcon_password` (qw, empty) | the password rcon sends | done | games/shooters_edge/net/remote.cpp |  |
| C346 | `rcon_address` (qw, empty) | where rcon goes when not joined | done | games/shooters_edge/net/remote.cpp |  |
| C347 | `cl_timeout` (qw, 60) | drop the server after this silence | done | games/shooters_edge/net/remote.cpp |  |
| C348 | `cl_sbar` (qw, 0) | the old opaque status bar instead of the overlay | done | its spelling of `hud_sbar` (games/shooters_edge/client/window/cvar_layers.cpp, the first game's layer): 0 the bar's pieces over the world with no panels, the guns owned and the four ammunition counts out of the inventory row into a column standing on its right end, where QuakeWorld stood it at the screen's right edge over its left-aligned bar (games/shooters_edge/hud/layout.cpp, `sbar_column`: seven 24 x 16 gun slots, each a gap when not owned, flashing on pickup; four 42 x 11 boxes cut from the inventory bar with their counts; q1-qw-console-facts.md § 28.8-28.9); 1 the bar on its panels. Default 1 (Quake's bar) where QuakeWorld's was 0; the bar stays centred where QuakeWorld's stood at the left edge | 3 |
| C349 | `cl_hudswap` (qw, 0) | the status bar's side panels on the left | done | its spelling of `hud_swap` (games/shooters_edge/hud/layout.cpp): the see-through bar's column on the inventory row's left end (`sbar_column_left`); nothing else moves | 3 |
| C350 | `cl_maxfps` (qw, 0) | the frame cap (and the moves a second) | done | engine/platform/pacing.cpp; the moves are cl_physfps (client-gaps.md) |  |
| C351 | `entlatency` (qw, 20) | assumed entity lag | not-taken | our interpolation has its own rule (net/remote.cpp) |  |
| C352 | `cl_predict_players` (qw, 1) | predict the other players' moves | done | games/shooters_edge/net/remote.cpp |  |
| C353 | `cl_predict_players2` (qw, 1) | a second variant of the other players' prediction | not-taken | one rule, cl_predict_players |  |
| C354 | `cl_solid_players` (qw, 1) | other players block your predicted move | done | games/shooters_edge/net/remote.cpp |  |
| C355 | `localid` (qw, empty) | an id a local server matches to trust the client | done | a command packet ('B') from this machine runs only with the id `localid` holds once the first accept came; a wrong id clears it; one from elsewhere is ignored; the lines as the game's (games/q1/net/qw_client.cpp, net/remote.cpp; tests/shooters_edge_qw_admin_test.cpp) | 3 |
| C356 | `password` (qw, empty) | the server password sent in the user info | done | client/window/settings.cpp (`password`, user info, the classic layer), net/remote.cpp (sent at the join and again when changed) |  |
| C357 | `spectator` (qw, empty) | join as a spectator (or the spectator password) | done | games/shooters_edge/net/remote.cpp (1 only; a spectator password is not sent) |  |
| C358 | `name` (qw, unnamed) | your name (user info) | done | engine/console/view.cpp, games/q1/net/qw_client.cpp |  |
| C359 | `team` (qw, empty) | your team (user info) | done | net/remote.cpp (`remote_lobby`: setinfo team on a classic server; `team` alone says it), games/q1/net/qw_game.cpp (our server with no lobby takes it as the user info), games/q1/net/qw_client.cpp (stuffed) | corrected 2026-11-26: it was sent to the server as a command, refused |
| C360 | `skin` (qw, empty) | your skin (user info) | done | games/shooters_edge/client/window/settings.cpp |  |
| C361 | `topcolor` (qw, 0) | shirt colour (user info) | done | games/shooters_edge/client/window/settings.cpp |  |
| C362 | `bottomcolor` (qw, 0) | pants colour (user info) | done | games/shooters_edge/client/window/settings.cpp |  |
| C363 | `rate` (qw, 2500) | bytes a second the server may send (user info) | done | client/window/settings.cpp (`rate`, the classic layer, 2500; Quake II says 15000), net/remote.cpp (setinfo rate when changed) |  |
| C364 | `noaim` (qw, 0) | ask the server for no aim help (user info) | done | client/window/settings.cpp, games/q1/net/qw_client.cpp (`noaim` in the user info, told again when it changes) | 3 |
| C365 | `msg` (qw, 1) | the lowest print level you want (user info) | done | client/window/settings.cpp, games/q1/net/qw_client.cpp (`msg` 0..3, default 1, in the user info) | 3 |
| C366 | `show_fps` (qw, 0) | the frame rate in a corner | done | its spelling of scr_showfps (games/shooters_edge/client/window/cvar_layers.cpp), held by tests/shooters_edge_cvar_layers_test.cpp |  |
| C367 | `cl_nopred` (qw, 0) | no prediction of your own move | done | games/shooters_edge/net/remote.cpp |  |
| C368 | `pushlatency` (qw, -999) | how far ahead the prediction runs | not-taken | our prediction runs to the newest move by its own rule |  |
| C369 | `cl_warncmd` (qw, 0) | warn about unknown commands in configs | not-taken | our console always names an unknown word |  |
| C370 | `r_netgraph` (qw, 0) | the packet graph | done | engine/hud/net_graph.hpp |  |
| C371 | `scr_allowsnap` (qw, 1) | allow the server's screenshot request | not-taken | we never upload (as 0) |  |
| C372 | `showpackets` (qw, 0) | print each packet sent and read | done | games/shooters_edge/net/remote.cpp |  |
| C373 | `showdrop` (qw, 0) | print each dropped packet | done | games/shooters_edge/net/remote.cpp |  |
| C374 | `qport` (qw, 0) | the port number that survives a NAT rebinding | done | chosen from the name at connect (net/remote.cpp), not a setting |  |
| C375 | `r_zgraph` (qw, 0) | a renderer switch or diagnostic | not-taken | renderer internals: our renderer is its own (docs/rendering.md); nothing a player sets |  |
| C376 | `baseskin` (qw, base) | the skin used when a player's is missing | done | games/shooters_edge/classic/app/look.cpp |  |
| C377 | `noskins` (qw, 0) | do not fetch or draw skins | done | games/shooters_edge/classic/app/look.cpp |  |
| C378 | `crosshaircolor` (qw, 79) | the crosshair's colour | done | engine/hud/crosshair.cpp |  |
| C379 | `v_contentblend` (qw, 1) | strength of the water, slime and lava tint | done | games/shooters_edge/classic/app/look.cpp |  |

## 4. Server-to-client messages

The single-player protocol (q1, version 15) and the QuakeWorld protocol (qw). Ours reads qw in
games/q1/net/qw_svc.cpp and games/q1/net/qw_client.cpp; q1 recordings (.dem) are read by games/q1/client/q1_convert_single.cpp,
and the campaign on our own host hands the client the same events without the wire (client/listen/listen.cpp).

| id | item (the name a player, mapper or mod sees) | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| C405 | bad (0) (both) | never sent; an error to read | done | games/q1/net/qw_svc.cpp |  |
| C406 | nop (1) (both) | keepalive | done | games/q1/net/qw_svc.cpp, q1_convert_single.cpp |  |
| C407 | disconnect (2) (both) | the server dropped you | done | games/q1/net/qw_svc.cpp |  |
| C408 | updatestat (3) (both) | one stat (q1: a long; qw: a byte) | done | games/q1/net/qw_svc.cpp, q1_convert_single.cpp |  |
| C409 | version (4) (q1) | the protocol number | done | q1_convert_single.cpp |  |
| C410 | setview (5) (both) | the entity the view rides | done | q1_convert_single.cpp (qw never sends it) |  |
| C411 | sound (6) (both) | a sound on an entity's channel at a point, with volume and attenuation | done | games/q1/net/qw_svc.cpp, q1_convert_single.cpp |  |
| C412 | time (7) (q1) | the server time of this frame | done | q1_convert_single.cpp |  |
| C413 | print (8) (both) | console text (qw: with a level, 3 is chat) | done | games/q1/net/qw_svc.cpp |  |
| C414 | stufftext (9) (both) | a console line to run | done | games/q1/net/qw_client.cpp |  |
| C415 | setangle (10) (both) | the server sets your view | done | games/q1/net/qw_svc.cpp |  |
| C416 | serverinfo (11, q1) / serverdata (11, qw) (both) | q1: protocol, players, game type, level name, models, sounds; qw: protocol, server count, game folder, your slot, level name, movement numbers | done | games/q1/net/qw_signon.cpp, q1_convert_single.cpp |  |
| C417 | lightstyle (12) (both) | a light style's pattern of letters | done | games/q1/net/qw_svc.cpp; kept from a server or a demo (`games/q1/client/q1_demo_client.cpp`) and stepped in the window (`client/world/world_draw.cpp`) |  |
| C418 | updatename (13) (q1) | a player's name | done | q1_convert_single.cpp (into the slot's user info) |  |
| C419 | updatefrags (14) (both) | a player's frags | done | games/q1/net/qw_svc.cpp |  |
| C420 | clientdata (15) (q1) | your view height, ideal pitch, punch, velocity, items, ground and water bits, weapon frame and model, armour, health, ammo counts, active weapon | done | q1_convert_single.cpp |  |
| C421 | stopsound (16) (both) | stop an entity's channel | done | games/q1/net/qw_svc.cpp |  |
| C422 | updatecolors (17) (q1) | a player's shirt and pants | done | q1_convert_single.cpp |  |
| C423 | particle (18) (q1) | a burst of particles of a colour with a direction | done | a recorded .dem keeps every colour: blood's two as before, any other a burst of the colour's row of 8 along its way, a count of 255 an explosion; the campaign's program asks the same (games/q1/client/q1_demo_single.cpp, app/effects.cpp `burst`, games/q1/server/bi_message.cpp; tests/shooters_edge_demo_test.cpp, tests/shooters_edge_effects_test.cpp) | 3 |
| C424 | damage (19) (both) | armour and blood taken and where from (the hurt tint and kick) | done | games/q1/net/qw_svc.cpp, q1_convert_single.cpp |  |
| C425 | spawnstatic (20) (both) | a fixed model with no number | done | games/q1/net/qw_svc.cpp |  |
| C426 | spawnbaseline (22) (both) | an entity's first state | done | games/q1/net/qw_svc.cpp |  |
| C427 | temp_entity (23) (both) | an effect (table below) | done | games/q1/net/qw_svc.cpp |  |
| C428 | setpause (24) (both) | paused or not | done | games/q1/net/qw_svc.cpp |  |
| C429 | signonnum (25) (q1) | the signon stage reached | done | q1_convert_single.cpp |  |
| C430 | centerprint (26) (both) | a message in the middle of the screen | done | games/q1/net/qw_svc.cpp |  |
| C431 | killedmonster (27) (both) | one more monster killed | done | games/q1/net/qw_svc.cpp |  |
| C432 | foundsecret (28) (both) | one more secret found | done | games/q1/net/qw_svc.cpp |  |
| C433 | spawnstaticsound (29) (both) | an ambient loop at a point | done | games/q1/net/qw_svc.cpp |  |
| C434 | intermission (30) (both) | the level is over (qw: the camera's place and angles) | done | games/q1/net/qw_svc.cpp, q1_convert_single.cpp |  |
| C435 | finale (31) (both) | the episode's end text | done | games/q1/net/qw_svc.cpp |  |
| C436 | cdtrack (32) (both) | the music track (q1: and the loop track) | done | games/q1/net/qw_svc.cpp (the loop track dropped) |  |
| C437 | sellscreen (33) (both) | the shareware ordering screen | done | client/listen/campaign_view.cpp |  |
| C438 | cutscene (34, q1) / smallkick (34, qw) (both) | q1: a text screen without the intermission tally; qw: a small view kick | done | q1_convert_single.cpp (cutscene as finale); net/remote.cpp (kick) |  |
| C439 | bigkick (35) (qw) | a bigger view kick | done | net/remote.cpp |  |
| C440 | updateping (36) (qw) | a player's ping | done | games/q1/net/qw_svc.cpp |  |
| C441 | updateentertime (37) (qw) | when a player entered | done | games/q1/net/qw_svc.cpp |  |
| C442 | updatestatlong (38) (qw) | a stat of 32 bits | done | games/q1/net/qw_svc.cpp |  |
| C443 | muzzleflash (39) (qw) | a player fired: the flash light | done | games/q1/net/qw_svc.cpp |  |
| C444 | updateuserinfo (40) (qw) | a player's user id and visible info | done | games/q1/net/qw_svc.cpp |  |
| C445 | download (41) (qw) | a piece of a file with the percent done | done | games/q1/net/qw_svc.cpp, qw_client.cpp |  |
| C446 | playerinfo (42) (qw) | a player's place, move, frame, model, effects, weapon frame | done | games/q1/net/qw_client.cpp |  |
| C447 | nails (43) (qw) | the nails in flight, packed | done | games/q1/net/qw_client.cpp |  |
| C448 | chokecount (44) (qw) | packets the server held back | done | games/q1/net/qw_svc.cpp |  |
| C449 | modellist (45), soundlist (46) (qw) | the precache lists in parts | done | games/q1/net/qw_signon.cpp |  |
| C450 | packetentities (47), deltapacketentities (48) (qw) | the visible entities, whole or as a delta from a frame | done | games/q1/net/qw_client.cpp |  |
| C451 | maxspeed (49), entgravity (50) (qw) | your move's speed cap and gravity share | done | games/q1/net/qw_client.cpp |  |
| C452 | setinfo (51) (qw) | one key of a player's info | done | games/q1/net/qw_svc.cpp |  |
| C453 | serverinfo (52) (qw) | one key of the server info | done | games/q1/net/qw_svc.cpp |  |
| C454 | updatepl (53) (qw) | a player's packet loss | done | games/q1/net/qw_svc.cpp |  |
| C455 | the entity update (high bit set) (q1) | a changed entity: the bits name the fields (model, frame, colours, skin, effects, origin, angles, no-lerp) | done | q1_convert_single.cpp |  |

## TOOLS: what building the stock sources with ours shows

| id | item | what it does | status | ours | rank |
| --- | --- | --- | --- | --- | --- |
| T1 | A call with fewer arguments than declared | the stock QuakeWorld game program's source has one; its compiler took it | done | kits/quakec/qc_expressions.cpp (too few arguments warn and build; too many still refused) | 3 |
