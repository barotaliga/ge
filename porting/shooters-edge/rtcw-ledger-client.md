# Return to Castle Wolfenstein ledger: the client

Reference: niclaslindstedt/rtcw at commit e75dabe3d20bc8e9f4fb0093dda381aefa3087a6 (id-Software/RTCW-SP 70951bc in RTCW-SP/, id-Software/RTCW-MP 937b209 in RTCW-MP/), the SDL port's additions ignored.
Half read: THE CLIENT, the engine's client side of both releases: src/client (commands, cvars, keys, console, screen, cinematics, connection, demos, downloads, server browser, sound), src/renderer (cvars, commands, shader keywords, model and image formats) and the client-side parts of src/qcommon (common cvars, file system, the command and cvar console).
Ours judged against barotaliga/ge origin/main 6800740.

Conventions: SP: / MP: prefix = exists in only that release; no prefix = both. Layer `engine` = the name exists in the Quake III Arena engine too (generation technology, kits/gen3); `game` = Return to Castle Wolfenstein's own addition. An engine row is `done` when a layer every Shooter's Edge game links (engine/, kits/gen3, kits/bsp, kits/morph, genres/shooter, games/shooters_edge/classic or the Shooter's Edge shell games/shooters_edge/{client,app,menu,server,hud,view,cli}) registers that name; the note names the file. Defaults and flags are given as "default, FLAGS".


## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-19, against main `6800740`: 1173 (26 at rank 1, 271 at rank 2, 872 at rank 3, 4 unranked). Read with the five-way split of this game's ledger (client, client game and menus, single player rules, multiplayer rules, server); a `game` row is the module's (`games/shooters_edge/games/rtcw/`), an `engine` row the generation kit's (`kits/gen3/`).

## Client commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cmd.toggleconsole | toggleconsole | Drops or raises the console | engine | done | engine/console/view.cpp (verify: matched by name) |
| cmd.messagemode | messagemode | Opens the chat line to say something to everyone | engine | done | engine/console/talk.cpp (verify: matched by name) |
| cmd.messagemode2 | messagemode2 | Opens the chat line to say something to the own team | engine | done | engine/console/talk.cpp (verify: matched by name) |
| cmd.messagemode3 | messagemode3 | Opens the chat line addressed to the player under the crosshair (ends at once when nobody is there) | engine | done | classic/target_words, games/rtcw/client/rtcw_match_screen |
| cmd.messagemode4 | messagemode4 | Opens the chat line addressed to the last player who hurt you | engine | done | classic/target_words, games/rtcw/client/rtcw_match_screen |
| cmd.startlimbomode | startLimboMode | Marks the chat as typed from the limbo (team/class) menu | game | not-taken | no page of the packs runs it: a line typed on the page of sides goes the same way |
| cmd.stoplimbomode | stopLimboMode | Clears the limbo chat mark | game | not-taken | no page of the packs runs it: a line typed on the page of sides goes the same way |
| cmd.clear | clear | Empties the console's scrollback | engine | done | engine/console/view.cpp (verify: matched by name) |
| cmd.condump | condump | Writes the console's scrollback to a text file | engine | done | engine/console/view.cpp (verify: matched by name) |
| cmd.centerview | centerview | Levels the view pitch | engine | done | registered in the game's window |
| cmd.moveup | +moveup / -moveup | Held: jump or swim up | engine | done | in the game's window a spelling of +jump |
| cmd.movedown | +movedown / -movedown | Held: crouch or swim down | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.left | +left / -left | Held: turn left at cl_yawspeed | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.right | +right / -right | Held: turn right at cl_yawspeed | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.forward | +forward / -forward | Held: walk forward | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.back | +back / -back | Held: walk backward | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.lookup | +lookup / -lookup | Held: pitch the view up at cl_pitchspeed | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.lookdown | +lookdown / -lookdown | Held: pitch the view down at cl_pitchspeed | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.strafe | +strafe / -strafe | Held: turning keys and mouse sidestep instead of turn | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.moveleft | +moveleft / -moveleft | Held: sidestep left | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.moveright | +moveright / -moveright | Held: sidestep right | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.speed | +speed / -speed | Held: toggles walk and run against cl_run | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.attack | +attack / -attack | Held: fire the weapon (primary fire) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.button1 | +button1 / -button1 | Held: the talk button (shows the chat balloon) | engine | done | `add_gen3_buttons` (`classic/gen3_spellings`), into a join's move in `rtcw_remote.cpp` |
| cmd.useitem | +useitem / -useitem | Held: use the selected inventory item (SP holdables) | engine | done | games/rtcw/client/rtcw_own_hands |
| cmd.salute | +salute / -salute | Held: the salute/gesture button | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.button4 | +button4 / -button4 | Held: walk button (slow, quiet movement) | engine | done | as `+button1` |
| cmd.activate | +activate / -activate | Held: use/open what is in front (doors, buttons, pick up) | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.kick | +kick / -kick | held: kick (pushes doors and objects) | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.sprint | +sprint / -sprint | Held: sprint while stamina lasts | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.attack2 | +attack2 / -attack2 | Held: the weapon's alternate fire (scope, switch fire mode) | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.zoom | +zoom / -zoom | Held: binoculars or weapon zoom | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.quickgren | +quickgren / -quickgren | Held: quick grenade throw button | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.reload | +reload / -reload | Held: reload the weapon | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.leanleft | +leanleft / -leanleft | Held: lean left around a corner | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.leanright | +leanright / -leanright | Held: lean right around a corner | game | done | games/rtcw/client/rtcw_own_hands |
| cmd.wbutton6 | SP: +wbutton6 / -wbutton6 | held: spare weapon button 6 | game | not-taken | nothing in the original reads it |
| cmd.wbutton7 | +wbutton7 / -wbutton7 | Held: spare weapon button 7 | game | not-taken | nothing in the original reads it |
| cmd.mlook | +mlook / -mlook | Held: the mouse turns pitch too (with cl_freelook 0) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cmd.notebook | SP: notebook | opens the notebook menu and clears the new-intelligence icon | game | done | games/rtcw/menu/rtcw_pages, opened by games/rtcw/client/rtcw_window_pages |
| cmd.bind | bind | Binds a key to a command line, or shows a key's binding | engine | done | engine/console/console_binds.cpp (verify: matched by name) |
| cmd.unbind | unbind | Removes a key's binding | engine | done | engine/console/console_binds.cpp (verify: matched by name) |
| cmd.unbindall | unbindall | Removes every binding | engine | done | engine/console/console_binds.cpp (verify: matched by name) |
| cmd.bindlist | bindlist | Lists every bound key and its command | engine | done | engine/console/console_binds.cpp (verify: matched by name) |
| cmd.cmd | cmd | Sends the rest of the line to the server as a client command | engine | done | games/shooters_edge/net/game_commands.cpp (verify: matched by name) |
| cmd.configstrings | configstrings | Lists the client's copy of the config strings | engine | done | registered in the game's window |
| cmd.clientinfo | clientinfo | Prints the client's state, server address and userinfo | engine | done | registered in the game's window |
| cmd.snd_restart | snd_restart | Restarts the sound system (and the video, as id did) | engine | done | games/shooters_edge/client/sound/menu_sound.cpp (verify: matched by name) |
| cmd.vid_restart | vid_restart | Restarts the renderer so latched video settings take effect | engine | done | games/shooters_edge/client/window/window_cvars.cpp (verify: matched by name) |
| cmd.disconnect | disconnect | Leaves the server or stops the demo | engine | done | games/shooters_edge/net/game_commands.cpp (verify: matched by name) |
| cmd.record | record | Starts recording a demo, named or the next free demoNNNN | engine | done | games/shooters_edge/client/listen/listen_record.cpp (verify: matched by name) |
| cmd.demo | demo | Plays a recorded demo | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cmd.cinematic | cinematic | Plays a RoQ cinematic full screen | engine | done | games/shooters_edge/client/content/game_folder.cpp (verify: matched by name) |
| cmd.stoprecord | stoprecord | Stops recording the demo | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cmd.connect | connect | Connects to a server by address | engine | done | games/shooters_edge/net/remote_commands.cpp (verify: matched by name) |
| cmd.reconnect | reconnect | Connects again to the last server | engine | done | games/shooters_edge/net/remote_commands.cpp (verify: matched by name) |
| cmd.localservers | localservers | Pings the local network for servers | engine | done | registered in the game's window |
| cmd.globalservers | globalservers | Asks a master server for its server list | engine | done | registered in the game's window |
| cmd.rcon | rcon | Sends a command to a server's remote console with rconPassword | engine | done | engine/server/admin.cpp (verify: matched by name) |
| cmd.setenv | setenv | Sets or shows an environment variable of the process | engine | not-taken | decided for this technology: our design: no driver reads environment variables set from the console |
| cmd.ping | ping | Pings a server address and reports the round trip | engine | done | registered in the game's window |
| cmd.serverstatus | serverstatus | Asks a server for its status (rules and players) and prints it | engine | done | games/shooters_edge/net/serverstatus.cpp (verify: matched by name) |
| cmd.showip | showip | Prints the machine's network addresses | engine | done | engine/server/main_run.cpp (verify: matched by name) |
| cmd.fs_openedlist | fs_openedList | Lists the pk3 files opened so far | engine | done | in the game's window a spelling of path |
| cmd.fs_referencedlist | fs_referencedList | Lists the pk3 files referenced by the running game | engine | done | registered in the game's window |
| cmd.cache_startgather | cache_startgather | Starts gathering the list of files a level used (startup cache) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.cache_usedfile | cache_usedfile | Adds a file to the startup cache list | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.cache_setindex | cache_setindex | Sets which level slot the startup cache records | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.cache_mapchange | cache_mapchange | Notes a level change for the startup cache | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.cache_endgather | cache_endgather | Writes the gathered startup cache list | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.updatehunkusage | updatehunkusage | Writes the level's memory use into hunkusage.dat | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.updatescreen | updatescreen | Draws one screen update at once (used during loading) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cmd.cld | SP: cld | a do-nothing command registered so clients cannot send client-damage commands to the server | game | not-taken | does nothing in the original |
| cmd.startmultiplayer | SP: startMultiplayer | starts the multiplayer executable | game | not-taken | our design: one program holds both games, no second one to start |
| cmd.shellexecute | SP: shellExecute | opens a URL from the menus and may quit | game | not-taken | our design: no URL launching from menus |
| cmd.map_restart | SP: map_restart | client-side stub that prints that it no longer works and to use "loadgame current" | engine | not-taken | the original only says that it no longer works |
| cmd.setrecommended | setRecommended | Applies the recommended video settings for the detected hardware (with an argument: forced) | game | not-taken | our design: a graphics driver workaround of its day |
| cmd.dropweapon | MP: +dropweapon / -dropweapon | held: drop the carried two-handed weapon | game | done | games/shooters_edge/games/rtcw/client/rtcw_own_hands.cpp |
| cmd.help | MP: help | opens the help menu | game | not-taken | the console's own `help <name>`; the packs' help page is not opened by a word |
| cmd.ui_restart | MP: ui_restart | reloads the menu module | game | not-taken | our design: pages are read again as they open |
| cmd.savetranslations | MP: SaveTranslations | writes the translation table to scripts/translation.cfg | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cmd.savenewtranslations | MP: SaveNewTranslations | writes only new untranslated strings to the translation table | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cmd.loadtranslations | MP: LoadTranslations | reloads the translation table | game | not-taken | our design: the words are read as the game loads |
| cmd.startsingleplayer | MP: startSingleplayer | starts the single player executable | game | not-taken | our design: one program holds both games, no second one to start |
| cmd.buynow | MP: buyNow | opens the publisher's purchase web page | game | not-taken | our design: no publisher store links in the menus |
| cmd.singleplaylink | MP: singlePlayLink | opens the publisher's game web page | game | not-taken | our design: no publisher web links in the menus |

## Client cvars


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.activeaction | activeAction | Commands run once when the client enters the game, then cleared (default "", TEMP) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cg_autoactivate | cg_autoactivate | Userinfo: pick up items by walking over them (default 1, USERINFO ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_own_hands |
| cvar.cg_autoreload | MP: cg_autoReload | userinfo: reload automatically when the clip runs dry (default 1, ARCHIVE USERINFO) | game | done | registered in the game's window |
| cvar.cg_autoswitch | cg_autoswitch | Switch to a newly picked-up weapon (SP 2: only when better; MP default off) (default SP 2, ARCHIVE; MP 0, ARCHIVE) | engine | done | registered in games/rtcw/client/rtcw_own_hands |
| cvar.cg_crosshairsize | MP: cg_crosshairSize | crosshair size in virtual pixels (registered by the client so the menus see it) (default 48, ARCHIVE) | game | done | the spelling of the shared `crosshair_size` at 24 a unit (`games/shooters_edge/classic/gen3_spellings.cpp`), drawn by `rtcw_game_screen.cpp`; its row is on the VIEW page |
| cvar.cg_cursorhints | MP: cg_cursorHints | show the use/pick-up hint icons (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_descriptivetext | MP: cg_descriptiveText | show "following" and similar descriptive text (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_drawcompass | MP: cg_drawCompass | draw the compass (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_drawcrosshair | MP: cg_drawCrosshair | crosshair picture number, 0 off (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_drawgun | MP: cg_drawGun | draw the held weapon (default 1, ARCHIVE) | game | done | in the game's window a spelling of r_viewmodel |
| cvar.cg_drawnotifytext | MP: cg_drawNotifyText | draw console notify lines on screen (default 1, ARCHIVE) | game | done | registered in the game's window |
| cvar.cg_drawteamoverlay | MP: cg_drawTeamOverlay | team overlay of teammates' class, health and place (default 2, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_emptyswitch | SP: cg_emptyswitch | userinfo: switch weapon when the current one is empty (default 0, USERINFO ARCHIVE) | game | not-taken | our design: the game sends it and its server keeps it, but nothing reads it: setting it changes nothing |
| cvar.cg_novoicechats | MP: cg_noVoiceChats | do not play voice chat sounds (default 0, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_novoicetext | MP: cg_noVoiceText | do not print voice chat text (default 0, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_popuplimbomenu | MP: cg_popupLimboMenu | open the limbo menu on death (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_predictitems | cg_predictItems | Userinfo: predict item pickups on the client (default 1, USERINFO ARCHIVE) | engine | done | games/rtcw/client/rtcw_own_hands, told to the server in net/rtcw_remote |
| cvar.cg_quickmessagealt | MP: cg_quickMessageAlt | quick chat menu picks by number keys instead of letters (default 1, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_recoilpitch | cg_recoilPitch | Read-only: the weapon recoil pitch the client adds to the view (default 0, ROM) | game | not-taken | read-only state passed between the original's modules |
| cvar.cg_teamchatsonly | MP: cg_teamChatsOnly | show only team chat (default 0, ARCHIVE) | game | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.cg_uselessnostalgia | MP: cg_uselessNostalgia | the old-style option toggle (menus' "nostalgia" setting) (default 0, ARCHIVE) | game | not-taken | nothing in the shipped menus sets it |
| cvar.cg_viewsize | cg_viewsize | Size of the 3D view in percent (registered here so the client can read it) (default 100, ARCHIVE) | engine | done | `games/rtcw/client/rtcw_cvars.cpp` binds the shared view size; the border is `rtcw_game_screen.cpp`'s |
| cvar.cg_voicespritetime | MP: cg_voiceSpriteTime | how long the voice chat icon shows over a player, ms (default 6000, ARCHIVE) | game | done | registered in the game's window |
| cvar.cg_wolfparticles | cg_wolfparticles | Draw the game's particle effects (default 1, ARCHIVE) | game | done | games/rtcw/client/rtcw_effects.cpp |
| cvar.cg_zoomdefaultsniper | MP: cg_zoomDefaultSniper | the sniper scope's starting zoom (default 20, ARCHIVE) | game | done | registered in the game's window |
| cvar.cg_zoomstepsniper | MP: cg_zoomstepsniper | zoom step per wheel click with the sniper scope (default 2, ARCHIVE) | game | done | registered in the game's window |
| cvar.cl_allowdownload | cl_allowDownload | Download missing pk3s from the server (default 0, ARCHIVE) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_anglespeedkey | cl_anglespeedkey | Turn speed multiplier while +speed is held (default 1.5) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.cl_anonymous | cl_anonymous | Hide the player's name from server listings (unused flag sent to masters) (default 0, INIT SYSTEMINFO) | engine | done | `games/rtcw/net/rtcw_remote.cpp`: told to the server with the player's name |
| cvar.cl_autoupdate | MP: cl_autoupdate | check id's update server for a new version (default 1, ARCHIVE) | game | not-taken | our design: id's auto-update server replaced by our releases (docs/publishing.md) |
| cvar.cl_avidemo | cl_avidemo | Write a screenshot every frame at this rate (AVI frames) (default 0) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): a demo is exported as a video from the command line (client/demos/demo_video.cpp) |
| cvar.cl_bypassmouseinput | MP: cl_bypassMouseInput | let mouse input reach the game while a menu catches keys (default 0) | game | not-taken | read-only state between the original's modules |
| cvar.cl_cachegathering | cl_cacheGathering | Set while the startup cache list is being gathered (default 0) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.cl_conxoffset | cl_conXOffset | Left margin of the console text in pixels (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_debugmove | cl_debugMove | Graphs mouse movement for debugging (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_debugtranslation | cl_debugTranslation | Print strings that have no translation (default 0) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.cl_forceavidemo | cl_forceavidemo | Keep writing AVI frames even when nothing changed (default 0) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): as cl_avidemo |
| cvar.cl_freelook | cl_freelook | Mouse turns pitch as well as yaw (default 1, ARCHIVE) | engine | done | in the game's window a spelling of freelook |
| cvar.cl_freezedemo | cl_freezeDemo | Hold the demo at its current frame (default 0, TEMP) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.cl_language | cl_language | Language of the texts and key names (0 English, then French, German, Italian, Spanish) (default 0, ARCHIVE) | game | done | games/rtcw/client/rtcw_cvars_play.cpp, games/rtcw/hud/rtcw_language.cpp; LANGUAGE on the VIEW page |
| cvar.cl_maxpackets | cl_maxpackets | Most command packets sent per second (default 30, ARCHIVE) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_maxping | cl_maxPing | Servers slower than this ping are left out of the browser (default 800, ARCHIVE) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_motd | cl_motd | Ask the update server for a message of the day (default 1) | engine | not-taken | our design: id's update/motd server not contacted; the hub (docs/hub.md) |
| cvar.cl_motdstring | cl_motdString | Read-only: the message of the day received (default "", ROM) | engine | not-taken | our design: id's update/motd server not contacted; the hub (docs/hub.md) |
| cvar.cl_mouseaccel | cl_mouseAccel | Mouse acceleration (default 0, ARCHIVE) | engine | done | in the game's window a spelling of m_accel |
| cvar.cl_nodelta | cl_nodelta | Ask the server for full (not delta) snapshots (default 0) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_noprint | cl_noprint | Hide prints in the console (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_packetdup | cl_packetdup | Send each command this many extra times against loss (default 1, ARCHIVE) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_pitchspeed | cl_pitchspeed | Keyboard pitch speed, degrees per second (default 140, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.cl_run | cl_run | Always run (default 1, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.cl_serverstatusresendtime | cl_serverStatusResendTime | Ms between serverstatus resends (default 750) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_showmouserate | cl_showmouserate | Prints the mouse movement rate each frame (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cl_shownet | cl_shownet | Prints the size and contents of each received message (default 0, TEMP) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_shownuments | MP: cl_shownuments | prints the number of entities in each snapshot (default 0, TEMP) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.cl_showsend | cl_showSend | Prints each command packet sent (default 0, TEMP) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_showservercommands | MP: cl_showServerCommands | prints each reliable server command received (default 0) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.cl_showtimedelta | cl_showTimeDelta | Prints the client-server time adjustment (default 0, TEMP) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_timenudge | cl_timeNudge | Shifts the client's view time by ms (negative leads) (default 0, TEMP) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.cl_timeout | cl_timeout | Seconds without a packet before the client drops the connection (default 200) | engine | done | games/shooters_edge/net/remote_commands.cpp (verify: matched by name) |
| cvar.cl_updateavailable | MP: cl_updateavailable | read-only: set when an update was found (default 0, ROM) | game | not-taken | our design: id's auto-update server replaced by our releases (docs/publishing.md) |
| cvar.cl_updatefiles | MP: cl_updatefiles | read-only: the update files offered (default "", ROM) | game | not-taken | our design: id's auto-update server replaced by our releases (docs/publishing.md) |
| cvar.cl_visibleclients | MP: cl_visibleClients | number of players currently visible (set by the client) (default 0, TEMP) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.cl_waitforfire | cl_waitForFire | Read-only: after loading, wait for the fire key before the level starts (SP mission stats screen) (default 0, ROM) | game | not-taken | the level waits behind its briefing's own button |
| cvar.cl_wavefilerecord | MP: cl_wavefilerecord | records the sound mix to a wave file (default 0, TEMP) | game | not-taken | our design: a demo is exported with its sound from the command line |
| cvar.cl_yawspeed | cl_yawspeed | Keyboard turn speed, degrees per second (default 140, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.color | color | Userinfo: player colour (unused by the models) (default 4, USERINFO ARCHIVE) | game | not-taken | no model of the game takes it; the server is told the game's own default |
| cvar.con_debug | con_debug | Shows console debug text (default 0, ARCHIVE) | game | not-taken | developer-only switch for the original's internals |
| cvar.con_notifytime | con_notifytime | Seconds a console line stays on screen (SP 3, MP 7) (default SP 3; MP 7) | engine | done | in the game's window a spelling of con_notify_time |
| cvar.con_restricted | MP: con_restricted | console usable only with a password (default 0, INIT) | game | not-taken | our design: the console is the player's own |
| cvar.debuggraph | debuggraph | Draws the debug graph (default 0, CHEAT) | engine | done | in the game's window a spelling of scr_debuggraph |
| cvar.fs_game | fs_game | The mod folder loaded over main (registered again by the menus' client side) (default "", INIT SYSTEMINFO) | engine | done | `games/shooters_edge/client/window/args.cpp`: a launcher's `+set fs_game <folder>` is taken as `-game <folder>` |
| cvar.g_missionstats | g_missionStats | Read-only: the mission statistics string shown after a level (default 0, ROM) | game | not-taken | the board at a level's exit has the numbers from the server (`games/rtcw/hud/rtcw_hud_exit`), no setting between |
| cvar.graphheight | graphheight | Height of the timing graph (default 32, CHEAT) | engine | not-taken | no game has it: the settings round (M119b) dropped it everywhere, and a config that holds it still loads |
| cvar.graphscale | graphscale | Scale of the timing graph (default 1, CHEAT) | engine | not-taken | no game has it: the settings round (M119b) dropped it everywhere, and a config that holds it still loads |
| cvar.graphshift | graphshift | Shift of the timing graph (default 0, CHEAT) | engine | not-taken | no game has it: the settings round (M119b) dropped it everywhere, and a config that holds it still loads |
| cvar.handicap | handicap | Userinfo: handicap percent (default 100, USERINFO ARCHIVE) | engine | done | `games/rtcw/net/rtcw_remote.cpp`: told to the server with the player's name |
| cvar.head | head | Userinfo: head model name (default default, USERINFO ARCHIVE) | game | not-taken | the server dresses a player by side and class; it is told the game's own default |
| cvar.m_filter | m_filter | Average mouse input over two frames (default 0, ARCHIVE) | engine | done | genres/shooter/mouse_feel.cpp (verify: matched by name) |
| cvar.m_forward | m_forward | Mouse forward speed with +strafe/no freelook (default 0.25, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.m_pitch | m_pitch | Mouse pitch scale (negative inverts) (default 0.022, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.m_side | m_side | Mouse side speed with +strafe (default 0.25, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.m_yaw | m_yaw | Mouse yaw scale (default 0.022, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.model | model | Userinfo: player model (SP "bj2", MP "american") (default SP bj2, USERINFO ARCHIVE; MP american, USERINFO ARCHIVE) | engine | done | games/shooters_edge/client/window/settings.cpp (verify: matched by name) |
| cvar.mp_currentplayertype | MP: mp_currentPlayerType | the class currently played (default 0) | game | not-taken | read-only state between the original's modules |
| cvar.mp_currentteam | MP: mp_currentTeam | the team currently on (default 0) | game | not-taken | read-only state between the original's modules |
| cvar.mp_playertype | MP: mp_playerType | the class chosen in the limbo menu (default 0) | game | done | the setting of that name (games/rtcw/client/rtcw_cvars_play), kept by rtcw_match_window |
| cvar.mp_team | MP: mp_team | the team chosen in the limbo menu (default 0) | game | done | the setting of that name (games/rtcw/client/rtcw_cvars_play), kept by rtcw_match_window |
| cvar.mp_weapon | MP: mp_weapon | the weapon chosen in the limbo menu (default 0) | game | done | the setting of that name (games/rtcw/client/rtcw_cvars_play), kept by rtcw_match_window |
| cvar.name | name | Userinfo: player name (SP "Player", MP "WolfPlayer") (default SP Player, USERINFO ARCHIVE; MP WolfPlayer, USERINFO ARCHIVE) | engine | done | engine/console/view.cpp (verify: matched by name) |
| cvar.password | password | Userinfo: password to join a private server (default "", USERINFO) | engine | done | games/shooters_edge/client/window/settings.cpp (verify: matched by name) |
| cvar.r_ingamevideo | r_inGameVideo | Play cinematics on in-game surfaces (default 1, ARCHIVE) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.rate | rate | Userinfo: most bytes per second the server sends (SP 3000, MP 5000) (default SP 3000, USERINFO ARCHIVE; MP 5000, USERINFO ARCHIVE) | engine | done | engine/net/net_cvars.cpp (verify: matched by name) |
| cvar.rconaddress | rconAddress | Server address for rcon when not connected (default "") | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.rconpassword | rconPassword | Password rcon sends (default "", TEMP) | engine | done | in the game's window a spelling of rcon_password |
| cvar.scr_conspeed | scr_conspeed | Console drop/raise speed (default 3) | engine | done | games/shooters_edge/client/window/game_start.cpp (verify: matched by name) |
| cvar.sensitivity | sensitivity | Mouse sensitivity (default 5, ARCHIVE) | engine | done | genres/shooter/controls.cpp (verify: matched by name) |
| cvar.sex | sex | Userinfo: gender used for messages and sounds (default male, USERINFO ARCHIVE) | engine | done | `games/rtcw/net/rtcw_remote.cpp`: told to the server with the player's name |
| cvar.snaps | snaps | Userinfo: snapshots per second asked of the server (default 20, USERINFO ARCHIVE) | engine | done | `games/rtcw/net/rtcw_remote.cpp`: told to the server with the player's name |
| cvar.timedemo | timedemo | Play demos as fast as possible and report the frame rate (default 0) | engine | done | engine/replay/timedemo.cpp (verify: matched by name) |
| cvar.timegraph | timegraph | Draws the frame timing graph (default 0, CHEAT) | engine | done | in the game's window a spelling of scr_timegraph |

## Renderer cvars


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.cg_shadows | cg_shadows | Shadow style, registered by the renderer so it can draw stencil shadows (0 off, 1 blob, 2 stencil, 3 projected) (default 1) | engine | done | games/rtcw/client/rtcw_shade.hpp: the soft one at 1; gpu_rtcw_things.cpp: at 2 the kit's cast ones (`kits/bsp/app/cast_shadows.hpp`), as the original draws them once it is run with `r_stencilbits 8` (at its default 0 it draws none); 3 draws none, as there |
| cvar.cg_skybox | cg_skybox | Registered by the renderer: draw the sky box (default 1) | game | not-taken | developer-only switch for the original's internals |
| cvar.r_allowextensions | r_allowExtensions | Use any OpenGL extension at all (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ambientscale | r_ambientScale | Scale of the light grid's ambient light on models (default 0.5, CHEAT) | engine | done | registered in the game's window |
| cvar.r_ati_fsaa_samples | r_ati_fsaa_samples | ATI full-scene antialiasing samples (default 1, ARCHIVE) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ati_truform_normalmode | r_ati_truform_normalmode | ATI TruForm normal mode (SP QUADRATIC, MP LINEAR) (default SP QUADRATIC, ARCHIVE; MP GL_PN_TRIANGLES_NORMAL_MODE_LINEAR, ARCHIVE) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ati_truform_pointmode | r_ati_truform_pointmode | ATI TruForm point mode (SP CUBIC, MP LINEAR) (default SP CUBIC, ARCHIVE; MP GL_PN_TRIANGLES_POINT_MODE_LINEAR, ARCHIVE) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ati_truform_tess | r_ati_truform_tess | ATI TruForm tessellation level (default 1, ARCHIVE) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_bonesdebug | r_bonesDebug | Draws skeletal model bones (default 0, CHEAT) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.r_cache | r_cache | Keep renderer data between levels (default 1, LATCH) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.r_cachemodels | r_cacheModels | Keep models between levels (default 1, LATCH) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.r_cacheshaders | r_cacheShaders | Keep shaders between levels (SP 0, MP 1) (default SP 0, LATCH; MP 1, LATCH) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.r_clear | r_clear | Clear the screen to a colour each frame (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_colorbits | r_colorbits | Colour depth asked of the display (default 0, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: the display's own depth |
| cvar.r_colormiplevels | r_colorMipLevels | Tints each mip level a colour to show them (default 0, LATCH) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_compressmodels | r_compressModels | Compress md3 models to mdc on load (default 0) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_customaspect | r_customaspect | Pixel aspect for r_mode -1 (default 1, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: pixels are square |
| cvar.r_customheight | r_customheight | Height for r_mode -1 (default 1024, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_video_modes` (shared) with this game's one more size, by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_customwidth | r_customwidth | Width for r_mode -1 (default 1600, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_video_modes` (shared) with this game's one more size, by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_debuglight | r_debuglight | Prints the light on entities (default 0, TEMP) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_debugsort | r_debugSort | Shows surface sort values (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_debugsurface | r_debugSurface | Draws the collision patch debug surface (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_depthbits | r_depthbits | Depth buffer bits asked of the display (default 0, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: the frame's targets are fixed (`docs/rendering.md`) |
| cvar.r_detailtextures | r_detailtextures | Draw detail texture stages (default 1, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_directedscale | r_directedScale | Scale of the light grid's directed light on models (default 1, CHEAT) | engine | done | registered in the game's window |
| cvar.r_displayrefresh | r_displayRefresh | Display refresh rate to ask for (default 0, LATCH) | engine | done | `games/shooters_edge/classic/gen3_video_modes` (shared) with this game's one more size, by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_dlightbacks | r_dlightBacks | Light the back faces of surfaces with dynamic lights (default 1, ARCHIVE) | engine | not-taken | decided for this technology: the game registers it (archived) and nothing reads it: setting it changes nothing, so there is nothing to carry |
| cvar.r_dlightscale | SP: r_dlightScale | scale of dynamic light radius (default 1.0, ARCHIVE) | game | not-taken | our design: each effect says its own light |
| cvar.r_drawbuffer | r_drawBuffer | Which GL buffer to draw to (default GL_BACK, CHEAT) | engine | not-taken | decided for this technology: our design: no OpenGL |
| cvar.r_drawentities | r_drawentities | Draw entities (default 1, CHEAT) | engine | done | registered in the game's window |
| cvar.r_drawsun | r_drawSun | Draw the sun (default 1, ARCHIVE) | engine | done | the sun and moon are drawn (`kits/bsp/app/material_scene.hpp`); the shared setting is registered by `rtcw_cvars_map`; `rtcw_cvars_map_test` |
| cvar.r_drawworld | r_drawworld | Draw the world (default 1, CHEAT) | engine | done | engine/render/debug_views.cpp (verify: matched by name) |
| cvar.r_dynamiclight | r_dynamiclight | Dynamic lights (default 1, ARCHIVE) | engine | done | in the game's window a spelling of r_dynamic |
| cvar.r_exportcompressedmodels | r_exportCompressedModels | Write the compressed mdc of each md3 loaded (default 0) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_ext_ati_pntriangles | r_ext_ATI_pntriangles | Use ATI PN triangles (TruForm) (default 0, ARCHIVE LATCH) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_compiled_vertex_array | r_ext_compiled_vertex_array | Use compiled vertex arrays (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_compressed_textures | r_ext_compressed_textures | Use compressed textures (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_gamma_control | r_ext_gamma_control | Use hardware gamma (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_multitexture | r_ext_multitexture | Use multitexture (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_nv_fog_dist | r_ext_NV_fog_dist | Use NVIDIA radial fog distance (SP 1, MP 0) (default SP 1, ARCHIVE LATCH; MP 0, ARCHIVE LATCH) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_texture_env_add | r_ext_texture_env_add | Use the add texture environment (default 0, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ext_texture_filter_anisotropic | r_ext_texture_filter_anisotropic | Use anisotropic texture filtering (default 0, ARCHIVE) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_faceplanecull | r_facePlaneCull | Cull planar surfaces facing away (default 1, ARCHIVE) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_fastsky | r_fastsky | Draw the sky flat (default 0, ARCHIVE) | engine | done | games/shooters_edge/classic/app/look_cvars_world.cpp (verify: matched by name) |
| cvar.r_finish | r_finish | Wait for GL to finish each frame (default 0, ARCHIVE) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_flarefade | r_flareFade | How fast flares fade (default 5, CHEAT) | engine | not-taken | decided for this technology: this release never draws a flare: its flare surfaces draw nothing and the light flares are commented out, so the settings change nothing and there is nothing to carry (as r_dlightBacks); our r_flares stays classic enhance's glow switch |
| cvar.r_flares | r_flares | Draw light flares (coronas) (default 1, ARCHIVE) | engine | done | games/shooters_edge/classic/enhance_switches.cpp (verify: matched by name) |
| cvar.r_flaresize | r_flareSize | Flare size (default 40, CHEAT) | engine | not-taken | decided for this technology: this release never draws a flare: its flare surfaces draw nothing and the light flares are commented out, so the settings change nothing and there is nothing to carry (as r_dlightBacks); our r_flares stays classic enhance's glow switch |
| cvar.r_fullbright | r_fullbright | Draw without lightmaps (default 0, LATCH CHEAT) | engine | done | games/shooters_edge/classic/app/look_cvars_world.cpp (verify: matched by name) |
| cvar.r_fullscreen | r_fullscreen | Fullscreen (default 1, ARCHIVE LATCH) | engine | done | in the game's window a spelling of vid_fullscreen |
| cvar.r_gamma | r_gamma | Brightness (default 1.2, ARCHIVE) | engine | done | registered in the game's window |
| cvar.r_gldriver | r_glDriver | GL library to load (default opengl32, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_glignorewicked3d | r_glIgnoreWicked3D | Skip the Wicked3D driver workaround (default 0, ARCHIVE LATCH) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_highqualityvideo | r_highQualityVideo | Draw cinematics at full quality (default 1, ARCHIVE) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_ignore | r_ignore | Unused test cvar (default 1, CHEAT) | engine | not-taken | decided for this technology: our design: nothing reads it |
| cvar.r_ignorefastpath | r_ignoreFastPath | Skip the fast path for simple shaders (default 1, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_ignoreglerrors | r_ignoreGLErrors | Ignore GL errors instead of stopping (default 1, ARCHIVE) | engine | not-taken | decided for this technology: our design: no OpenGL |
| cvar.r_ignorehwgamma | r_ignorehwgamma | Do not use hardware gamma (default 1, ARCHIVE LATCH) | engine | done | registered in the game's window |
| cvar.r_ingamevideo | r_inGameVideo | Play cinematics on surfaces (default 1, ARCHIVE) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_intensity | r_intensity | Brighten textures by this factor (default 1, LATCH) | engine | done | `classic::bind_gen3_texture_light` (shared), by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_lightmap | r_lightmap | Draw only the lightmaps (default 0, CHEAT) | engine | done | games/shooters_edge/classic/app/look_cvars_world.cpp (verify: matched by name) |
| cvar.r_lockpvs | r_lockpvs | Freeze the visible set (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_lodbias | r_lodbias | Model detail level bias (default 0, ARCHIVE) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_lodcurveerror | r_lodCurveError | Detail level of curved surfaces (default 250, ARCHIVE) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_lodscale | r_lodscale | Distance scale of model detail levels (default 5, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_logfile | r_logFile | Log GL calls to a file for N frames (default 0, CHEAT) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_lowmemtexturesize | SP: r_lowMemTextureSize | largest texture size on low-memory cards (default 0, ARCHIVE LATCH) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_lowmemtexturethreshold | SP: r_lowMemTextureThreshold | video memory (MB) under which textures are cut down (default 15.0, ARCHIVE LATCH) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_mapfogcolor | SP: r_mapFogColor | read-only: the map's fog colour, saved with the game (default 0, ROM) | game | not-taken | read-only copy of the fog told by the level; ours keeps it in the level and the save |
| cvar.r_mapoverbrightbits | r_mapOverBrightBits | Overbright of lightmaps (default 2, LATCH) | engine | done | registered in the game's window |
| cvar.r_maxpolys | r_maxpolys | Most polygons cgame may add a frame (4096) (default 4096) | engine | not-taken | decided for this technology: our design: no fixed pool of that size |
| cvar.r_maxpolyverts | r_maxpolyverts | Most polygon vertexes a frame (8192) (default 8192) | engine | not-taken | decided for this technology: our design: no fixed pool of that size |
| cvar.r_measureoverdraw | r_measureOverdraw | Counts overdraw with the stencil buffer (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_mode | r_mode | Video mode number (3 = 640x480, -1 custom) (default 3, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_video_modes` (shared) with this game's one more size, by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_nobind | r_nobind | Skip texture binds (default 0, CHEAT) | engine | not-taken | decided for this technology: our design: no OpenGL |
| cvar.r_nocull | r_nocull | Do not cull (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_nocurves | r_nocurves | Do not draw curved surfaces (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_noportals | r_noportals | Do not draw portals and mirrors (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_norefresh | r_norefresh | Draw nothing (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_novis | r_novis | Ignore the visibility data (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_nv_fogdist_mode | r_nv_fogdist_mode | NVIDIA fog distance mode (default GL_EYE_RADIAL_NV, ARCHIVE) | game | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_offsetfactor | r_offsetfactor | Polygon offset factor for decals (default -1, CHEAT) | engine | not-taken | decided for this technology: our design: the marks' offset is the drawer's own |
| cvar.r_offsetunits | r_offsetunits | Polygon offset units for decals (default -2, CHEAT) | engine | not-taken | decided for this technology: our design: the marks' offset is the drawer's own |
| cvar.r_overbrightbits | r_overBrightBits | Overbright bits of the hardware gamma (default 1, ARCHIVE LATCH) | engine | done | registered in the game's window |
| cvar.r_picmip | r_picmip | Texture detail: halve textures this many times (default 1, ARCHIVE LATCH) | engine | done | games/shooters_edge/classic/app/look_cvars_world.cpp (verify: matched by name) |
| cvar.r_picmip2 | SP: r_picmip2 | texture detail for the character (skin) textures (default 2, ARCHIVE LATCH) | game | not-taken | our design: every picture is drawn at its full size |
| cvar.r_portalonly | r_portalOnly | Draw only the portal view (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_primitives | r_primitives | How triangles are sent to GL (default 0, ARCHIVE) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_printshaders | r_printShaders | Prints shaders as they load (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_railcorewidth | r_railCoreWidth | Rail core width (left over, no rail gun here) (default 1, ARCHIVE) | engine | not-taken | nothing in the original reads it |
| cvar.r_railsegmentlength | r_railSegmentLength | Rail segment length (left over) (default 32, ARCHIVE) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): as r_railWidth |
| cvar.r_railwidth | r_railWidth | Rail width (left over) (default 16, ARCHIVE) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): only a mod's ring rail reads it; the game's own module winds its rings itself, as ours does under cg_oldRail 0 |
| cvar.r_rmse | r_rmse | Texture compression error threshold (default 0.0, ARCHIVE LATCH) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.r_roundimagesdown | r_roundImagesDown | Round non power of two images down (default 1, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: textures keep their own size |
| cvar.r_savefontdata | r_saveFontData | Write font data files (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_savegamefogcolor | SP: r_savegameFogColor | read-only: the fog colour a savegame restores (default 0, ROM) | game | not-taken | read-only copy of the fog told by the level; ours keeps it in the level and the save |
| cvar.r_showcluster | r_showcluster | Prints the view's cluster (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_showimages | r_showImages | Draws every loaded texture on screen (default 0, TEMP) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_shownormals | r_shownormals | Draws vertex normals (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_showsky | r_showsky | Draws the sky in front (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_showsmp | r_showSmp | Shows the SMP back end's waits (default 0, CHEAT) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_showtris | r_showtris | Draws triangle outlines (default 0, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_simplemipmaps | r_simpleMipMaps | Simple box-filter mip maps (default 1, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: the GPU layer makes the mip levels |
| cvar.r_singleshader | r_singleShader | Use one shader for every surface (default 0, CHEAT LATCH) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_skipbackend | r_skipBackEnd | Skip the back end (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_smp | r_smp | Run the back end on a second CPU (default on with more than one CPU) (default 0, ARCHIVE LATCH) | engine | not-taken | our design: the GPU backend (engine/gpu over Dawn) picks device features itself (docs/rendering.md) |
| cvar.r_speeds | r_speeds | Prints renderer counters each frame (default 0, CHEAT) | engine | done | engine/render/debug_views.cpp (verify: matched by name) |
| cvar.r_stencilbits | r_stencilbits | Stencil bits asked of the display (default 0, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: the frame's targets are fixed (`docs/rendering.md`) |
| cvar.r_stereo | r_stereo | Stereo rendering (default 0, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: no stereo output |
| cvar.r_subdivisions | r_subdivisions | Curved surface subdivision (default 4, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_swapinterval | r_swapInterval | Wait for vertical sync (default 0, ARCHIVE) | engine | done | in the game's window a spelling of vid_vsync |
| cvar.r_texturebits | r_texturebits | Texture colour depth (default 0, ARCHIVE LATCH) | engine | not-taken | decided for this technology: our design: textures are always full colour |
| cvar.r_texturemode | r_textureMode | Texture filter (default GL_LINEAR_MIPMAP_NEAREST, ARCHIVE) | engine | done | games/shooters_edge/classic/app/look_cvars.cpp (verify: matched by name) |
| cvar.r_uifullscreen | r_uifullscreen | Set while a fullscreen menu covers the view (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_verbose | r_verbose | Prints renderer details (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): They switch parts of a renderer we do not have (back end skip, shader sort dumps, font data saves, near plane, face cull, sun debug, clear colour, single-shader). |
| cvar.r_vertexlight | r_vertexLight | Vertex lighting instead of lightmaps (default 0, ARCHIVE LATCH) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.r_waterfogcolor | SP: r_waterFogColor | read-only: the underwater fog colour (default 0, ROM) | game | not-taken | read-only copy of the fog told by the level; ours keeps it in the level and the save |
| cvar.r_wolffog | r_wolffog | Draw the game's distance fog (MP: a cheat) (default SP 1; MP 1, CHEAT) | game | done | games/rtcw/client/rtcw_cvars_play.cpp |
| cvar.r_zfar | r_zfar | Far clip distance (0: from the fog or visibility) (default 0, CHEAT) | game | not-taken | our design: the map and its fog say how far is drawn |
| cvar.r_znear | r_znear | Near clip distance (default 4, CHEAT) | engine | done | `games/shooters_edge/classic/gen3_map_switches` (shared), registered by `games/rtcw/client/rtcw_cvars_map.cpp` |
| cvar.sys_cpustring | sys_cpustring | The CPU type the renderer detected (default "") | engine | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |

## Renderer commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cmd.imagelist | imagelist | Lists loaded textures and their memory | engine | done | registered in the game's window |
| cmd.shaderlist | shaderlist | Lists loaded shaders | engine | done | registered in the game's window |
| cmd.skinlist | skinlist | Lists loaded skins | engine | done | registered in the game's window |
| cmd.modellist | modellist | Lists loaded models | engine | done | registered in the game's window |
| cmd.modelist | modelist | Lists the numbered video modes | engine | done | `games/shooters_edge/classic/gen3_video_modes` (shared) with this game's one more size, by `games/rtcw/client/rtcw_cvars.cpp` |
| cmd.screenshot | screenshot | Saves a TGA screenshot (shotNNNN or a name; "silent" hides the message) | engine | done | engine/capture/screenshot.cpp (verify: matched by name) |
| cmd.screenshotjpeg | screenshotJPEG | Saves a JPEG screenshot | engine | done | in the game's window a spelling of screenshotjpg |
| cmd.gfxinfo | gfxinfo | Prints the GL vendor, renderer, extensions and the video settings in use | engine | done | games/shooters_edge/client/window/main_setup.cpp (verify: matched by name) |
| cmd.taginfo | taginfo | Prints "command not functional" (tag lookup was cut) | game | not-taken | cut from the original: it only says so |
| cmd.cropimages | cropimages | Image-cropping tool; prints "This command has been disabled." in release builds | game | not-taken | our design: a disabled id art tool, not a player feature |

## Sound cvars and commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.com_soundmegs | com_soundMegs | Megabytes of memory for sounds (default 24, LATCH ARCHIVE) | engine | not-taken | decided for this technology: our design: no fixed sound pool |
| cvar.s_currentmusic | SP: s_currentMusic | read-only: name of the music track playing (default "", ROM) | game | not-taken | read-only state; the save keeps the music itself |
| cvar.s_debugmusic | SP: s_debugMusic | prints music changes (default 0, TEMP) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.s_defaultsound | s_defaultsound | Play a default beep for missing sounds (default 0, ARCHIVE) | game | not-taken | our design: a sound the packs lack is silent |
| cvar.s_doppler | s_doppler | Doppler shift on moving sounds (default 1, ARCHIVE) | engine | done | engine/audio/channels.cpp (verify: matched by name) |
| cvar.s_initsound | s_initsound | Start the sound system at all (default 1) | engine | done | in the game's window a spelling of s_enable |
| cvar.s_khz | s_khz | Mixing rate, kHz (default 22, ARCHIVE) | engine | not-taken | decided for this technology: our design: one 48 kHz mix (`engine/audio/voice.hpp`) |
| cvar.s_mixahead | s_mixahead | Seconds of sound mixed ahead (SP 0.5, MP 0.2) (default SP 0.5, ARCHIVE; MP 0.2, ARCHIVE) | engine | not-taken | no game has it: the settings round (M119b) dropped it everywhere, and a config that holds it still loads |
| cvar.s_mixprestep | s_mixPreStep | Seconds mixed per step ahead of the play position (default 0.05, ARCHIVE) | engine | not-taken | decided for this technology: our design: the audio device asks for what it needs (`engine/platform/`) |
| cvar.s_musicvolume | s_musicvolume | Music volume (default 0.25, ARCHIVE) | engine | done | engine/audio/music_console.cpp (verify: matched by name) |
| cvar.s_mute | s_mute | Silences all sound (default 0, TEMP) | game | not-taken | our design: `volume 0`, or `s_enable 0` |
| cvar.s_nocompressed | s_nocompressed | Load sounds uncompressed (default 0, INIT) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.s_separation | s_separation | Stereo separation (default 0.5, ARCHIVE) | engine | done | engine/audio/channels.cpp (verify: matched by name) |
| cvar.s_show | s_show | Lists playing sounds each frame (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Ours prints its own loading lines; s_show and s_testsound are covered by the synth and audition labs. |
| cvar.s_testsound | s_testsound | Plays a test tone (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Ours prints its own loading lines; s_show and s_testsound are covered by the synth and audition labs. |
| cvar.s_volume | s_volume | Effects volume (default 0.8, ARCHIVE) | engine | done | in the game's window a spelling of volume |
| cvar.s_wavonly | s_wavonly | Load only .wav sounds, not the compressed forms (default 0, ARCHIVE LATCH) | game | not-taken | our design: every sound is a wave file |
| cmd.play | play | Plays one or more sound files locally | engine | done | games/shooters_edge/client/sound/menu_sound.cpp (verify: matched by name) |
| cmd.music | music | Starts background music with an optional loop file | engine | done | engine/audio/music_console.cpp (verify: matched by name) |
| cmd.queuemusic | SP: queuemusic | queues the next music track (to loop or play once) | game | not-taken | our design: the level directs its music (games/rtcw/client/rtcw_music.hpp) |
| cmd.streamingsound | streamingsound | Starts a streaming sound file, optionally on an entity and channel | game | not-taken | our design: `play` plays a file |
| cmd.s_list | s_list | Lists loaded sounds with size and compression | engine | done | in the game's window a spelling of soundlist |
| cmd.s_info | s_info | Prints the sound device's format | engine | done | in the game's window a spelling of soundinfo |
| cmd.s_stop | s_stop | Stops every playing sound | engine | done | in the game's window a spelling of stopsound |

## Common and file system cvars and commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.cl_paused | cl_paused | Read-only: client is paused (default 0, ROM) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.cl_running | cl_running | Read-only: client is running (default 0, ROM) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.cm_debugsize | cm_debugSize | Size of the collision debug patch (default 2) | engine | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.cm_noareas | cm_noAreas | Ignore area portals in collision (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cm_nocurves | cm_noCurves | Ignore curved surfaces in collision (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.cm_playercurveclip | cm_playerCurveClip | Players collide with curved surfaces (default 1, ARCHIVE CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_blood | com_blood | Show blood (default 1, ARCHIVE) | engine | done | registered in games/rtcw/client/rtcw_cvars_play |
| cvar.com_buildscript | com_buildScript | Building a release script: load everything (default 0) | engine | not-taken | decided for this technology: our design: nothing is built into packs from a run |
| cvar.com_cameramode | com_cameraMode | Draw the player's own model in camera paths (default 0, CHEAT) | engine | not-taken | decided for this technology: our design: no meaning in our program (the scripted camera was never shipped) |
| cvar.com_dropsim | com_dropsim | Drops this share of packets to simulate loss (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_hunkmegs | com_hunkMegs | Megabytes of main memory (SP 72, MP 56) (default SP 72, LATCH ARCHIVE; MP 56, LATCH ARCHIVE) | engine | not-taken | decided for this technology: our design: no fixed memory pools |
| cvar.com_hunkused | com_hunkused | Memory used by the last level (written by the game) (default 0) | game | not-taken | our design: the original's own memory and start-up cache, which ours does not have |
| cvar.com_introplayed | com_introplayed | The intro cinematic was played once (default 0, ARCHIVE) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.com_maxfps | com_maxfps | Frame rate cap (85; MP also latched) (default SP 85, ARCHIVE; MP 85, ARCHIVE LATCH) | engine | done | in the game's window a spelling of cl_maxfps |
| cvar.com_noerrorinterrupt | com_noErrorInterrupt | Do not break into the debugger on errors (default 0) | engine | not-taken | decided for this technology: our design: no such break |
| cvar.com_recommendedset | com_recommendedSet | The recommended video settings were applied once (default 0, ARCHIVE) | game | not-taken | our design: a graphics driver workaround of its day |
| cvar.com_showtrace | com_showtrace | Prints trace counts (default 0, CHEAT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_speeds | com_speeds | Prints frame time by part (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.com_zonemegs | MP: com_zoneMegs | megabytes of zone memory (16) (default 16, LATCH ARCHIVE) | engine | not-taken | decided for this technology: our design: no fixed memory pools |
| cvar.dedicated | dedicated | Dedicated server mode (read-only/latched) (default SP 1, ROM; MP 1, LATCH) | engine | not-taken | our design: the dedicated server is a program of its own (`docs/servers.md`) |
| cvar.devdll | MP: devdll | read-only: game modules loaded from disk (default 1, ROM) | game | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.developer | developer | Developer prints and commands (default 0, TEMP) | engine | done | games/shooters_edge/client/window/session.cpp (verify: matched by name) |
| cvar.fixedtime | fixedtime | Advance every frame by a fixed time (default 0, CHEAT) | engine | done | engine/loop/game_speed.hpp (verify: matched by name) |
| cvar.fs_basegame | fs_basegame | Base game folder override (default "", INIT) | engine | done | registered in the game's window |
| cvar.fs_basepath | fs_basepath | Install folder (default the install path, INIT) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): the install is taken in and named by fs_basedir_q3 (docs/goals/M74g.md), as the server ledger chose |
| cvar.fs_cdpath | fs_cdpath | CD folder searched after the install (default the CD path, INIT) | engine | not-taken | decided for this technology: our design: no CD |
| cvar.fs_copyfiles | fs_copyfiles | Copy files read from the CD into the install (default 0, INIT) | engine | not-taken | decided for this technology: our design: no CD |
| cvar.fs_debug | fs_debug | Prints file system lookups (default 0) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cvar.fs_homepath | fs_homepath | Folder for written files (default the home path, INIT) | engine | not-taken | decided for this technology: our design (Niclas 2026-12-12): files are written beside the install taken in (games/shooters_edge/client/content/installs.cpp) |
| cvar.fs_restrict | fs_restrict | Restrict to the demo content (default "", INIT) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): The Quake III demo release is another protocol and folder; supporting it was ruled out. |
| cvar.journal | journal | Record (1) or play back (2) a journal of inputs (default 0, INIT) | engine | not-taken | decided for this technology: our design: a run is kept as its inputs (`docs/replays.md`) |
| cvar.logfile | logfile | Write the console to qconsole.log (2 flushes each line) (default 0, TEMP) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.net_qport | net_qport | Random port number that identifies the client behind a NAT (default a random number, INIT) | engine | done | `games/shooters_edge/client/join/gen3_join_cvars` (shared), registered by `games/rtcw/client/rtcw_cvars.cpp` |
| cvar.r_debugsurfaceupdate | r_debugSurfaceUpdate | Update the collision debug surface (default 1) | engine | not-taken | developer-only switch for the original's internals; ours answer the same questions through the labs |
| cvar.savegame_loading | SP: savegame_loading | read-only: a savegame is being loaded (default 0, ROM) | game | not-taken | read-only state of the original; ours is in the loading screen |
| cvar.showdrop | showdrop | Prints dropped packets (default 0, TEMP) | engine | done | games/shooters_edge/net/remote_commands.cpp (verify: matched by name) |
| cvar.showpackets | showpackets | Prints every packet (default 0, TEMP) | engine | done | games/shooters_edge/net/remote_commands.cpp (verify: matched by name) |
| cvar.sv_cheats | sv_cheats | Read-only: the server allows cheats (SP 0, MP 1 until a server sets it) (default SP 0, ROM SYSTEMINFO; MP 1, ROM SYSTEMINFO) | engine | done | engine/console/cvar.cpp (verify: matched by name) |
| cvar.sv_paused | sv_paused | Read-only: the server is paused (default 0, ROM) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.sv_running | sv_running | Read-only: a server is running (default 0, ROM) | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| cvar.timescale | timescale | Game speed scale (cheat) (default 1, CHEAT SYSTEMINFO) | engine | done | engine/loop/game_speed.hpp (verify: matched by name) |
| cvar.version | version | Read-only: the version string (SP "Wolf 1.41", MP "Wolf 1.41b-MP") (default the version string, ROM SERVERINFO) | engine | done | engine/server/main_run.cpp (verify: matched by name) |
| cvar.viewlog | viewlog | Show the log window (default 0, CHEAT) | engine | not-taken | decided for this technology: our design: no second window; the log is a file |
| cvar.vm_cgame | vm_cgame | Run cgame as a QVM (always native here) (default 0, ARCHIVE) | engine | not-taken | our design: this game ships native modules, no QVM switch (a ported module is our C++) |
| cvar.vm_game | vm_game | Run qagame as a QVM (always native here) (default 0, ARCHIVE) | engine | not-taken | our design: this game ships native modules, no QVM switch (a ported module is our C++) |
| cvar.vm_ui | vm_ui | Run ui as a QVM (always native here) (default 0, ARCHIVE) | engine | not-taken | our design: this game ships native modules, no QVM switch (a ported module is our C++) |
| cmd.cmdlist | cmdlist | Lists console commands, optionally matching a prefix | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.exec | exec | Runs a config file | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.vstr | vstr | Runs a cvar's value as commands | engine | done | in the game's window a spelling of setting_run |
| cmd.echo | echo | Prints its arguments to the console | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.wait | wait | Delays the rest of the command buffer a frame (or N frames) | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.meminfo | meminfo | Prints hunk and zone memory use | engine | not-taken | decided for this technology: our design: no fixed memory pools |
| cmd.hunklog | hunklog | Logs hunk allocations (debug builds only) | engine | not-taken | decided for this technology: our design: no fixed memory pools |
| cmd.hunksmalllog | hunksmalllog | Logs hunk allocations by size (debug builds only) | engine | not-taken | decided for this technology: our design: no fixed memory pools |
| cmd.error | error | Developer only: raises an error (drop with an argument, fatal without) | engine | done | genres/shooter/pmove_tool.cpp (verify: matched by name) |
| cmd.crash | crash | Developer only: crashes the program on purpose | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.freeze | freeze | Developer only: stops the program for N seconds | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.quit | quit | Quits the game | engine | done | engine/server/main_run.cpp (verify: matched by name) |
| cmd.changevectors | changeVectors | Reports the delta-compression change vectors (development) | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.writeconfig | writeconfig | Writes the archived settings and bindings to a config file | engine | done | engine/console/console_more.cpp (verify: matched by name) |
| cmd.toggle | toggle | Flips a cvar between 0 and 1 | engine | done | engine/console/script.cpp (verify: matched by name) |
| cmd.set | set | Sets a cvar, creating it if needed | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.sets | sets | Sets a cvar and marks it serverinfo | engine | done | engine/console/console_more.cpp (verify: matched by name) |
| cmd.setu | setu | Sets a cvar and marks it userinfo | engine | done | engine/console/console_more.cpp (verify: matched by name) |
| cmd.seta | seta | Sets a cvar and marks it archived | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.reset | reset | Returns a cvar to its default | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.cvarlist | cvarlist | Lists cvars with their flags, optionally matching a prefix | engine | done | engine/console/console_builtins.cpp (verify: matched by name) |
| cmd.cvar_restart | cvar_restart | Returns every non-ROM cvar to its default | engine | done | in the game's window a spelling of resetall |
| cmd.path | path | Prints the search path (folders and pk3s) | engine | done | engine/vfs/search_commands.cpp (verify: matched by name) |
| cmd.dir | dir | Lists files in a folder of the search path by extension | engine | done | engine/vfs/search_commands.cpp (verify: matched by name) |
| cmd.fdir | fdir | Lists files matching a wildcard filter | engine | done | engine/vfs/search_commands.cpp (verify: matched by name) |
| cmd.touchfile | touchFile | Opens a file so its pk3 counts as referenced | engine | not-taken | decided for this technology: our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| cmd.vmprofile | vmprofile | Profiles a QVM (no QVMs ship for this game) | engine | not-taken | the game ships no compiled modules |
| cmd.vminfo | vminfo | Prints the loaded game modules | engine | not-taken | the game ships no compiled modules |
| cmd.zonelog | MP: zonelog | logs the zone heap (debug builds only) | engine | not-taken | decided for this technology: our design: no fixed memory pools |

## Key names and key handling


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| key.tab | TAB | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.enter | ENTER | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.escape | ESCAPE | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.space | SPACE | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.backspace | BACKSPACE | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.uparrow | UPARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.downarrow | DOWNARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.leftarrow | LEFTARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.rightarrow | RIGHTARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.alt | ALT | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.ctrl | CTRL | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.shift | SHIFT | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.capslock | CAPSLOCK | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.f1 | F1 .. F12 | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.ins | INS | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.del | DEL | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.pgdn | PGDN | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.pgup | PGUP | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.home | HOME | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.end | END | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.mouse1 | MOUSE1 .. MOUSE5 | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.mwheelup | MWHEELUP | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.mwheeldown | MWHEELDOWN | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.joy1 | JOY1 .. JOY32 | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.aux1 | AUX1 .. AUX16 | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_home | KP_HOME | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_uparrow | KP_UPARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_pgup | KP_PGUP | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_leftarrow | KP_LEFTARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_5 | KP_5 | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_rightarrow | KP_RIGHTARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_end | KP_END | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_downarrow | KP_DOWNARROW | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_pgdn | KP_PGDN | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_enter | KP_ENTER | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_ins | KP_INS | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_del | KP_DEL | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_slash | KP_SLASH | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_minus | KP_MINUS | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_plus | KP_PLUS | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_numlock | KP_NUMLOCK | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_star | KP_STAR | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.kp_equals | KP_EQUALS | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.pause | PAUSE | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.semicolon | SEMICOLON | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.command | COMMAND | Key name a bind and the config use (English table) | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.chars | a..z 0..9 and marks | A printable key is its own lower-case character | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.hex | 0xNN | A key with no name is written and read as 0x and two hex digits | engine | done | kits/gen3/keys.cpp (verify: matched by name) |
| key.unnamed | POWER, F13..F15 | Keys numbered but absent from the English name table (they print as 0x hex) | engine | done | kits/gen3/keys.cpp (it names POWER and F13..F15 where this game wrote hex) (verify: matched by name) |
| key.names_de | German key names | With cl_language set to German, keys are shown by these names (TAB, EINGABETASTE, ESC, LEERTASTE, RÜCKTASTE, PFEILT.AUF, PFEILT.UNTEN, PFEILT.LINKS, PFEILT.RECHTS, ALT, STRG, UMSCHALT, ...) | game | done | games/rtcw/hud/rtcw_key_names.cpp |
| key.names_fr | French key names | With cl_language set to French, keys are shown by these names (TAB, ENTREE, ECHAP, ESPACE, RETOUR, HAUT, BAS, GAUCHE, DROITE, ALT, CTRL, MAJ, ...) | game | done | games/rtcw/hud/rtcw_key_names.cpp; the keypad's page-up is named for page-up (the original names it for page-down) |
| key.names_es | Spanish key names | With cl_language set to Spanish, keys are shown by these names (TABULADOR, INTRO, ESC, BARRA_ESPACIAD, RETROCESO, CURSOR_ARRIBA, CURSOR_ABAJO, CURSOR_IZQDA, CURSOR_DERECHA, ALT, CTRL, MAYÚS, ...) | game | done | games/rtcw/hud/rtcw_key_names.cpp |
| key.names_it | Italian key names | With cl_language set to Italian, keys are shown by these names (TAB, INVIO, ESC, SPAZIO, BACKSPACE, FRECCIASU, FRECCIAGIÙ, FRECCIASX, FRECCIADX, ALT, CTRL, MAIUSC, ...) | game | done | games/rtcw/hud/rtcw_key_names.cpp |
| key.console_key | console key (` and ~) | Hard-wired console toggle that cannot be unbound and never types into a field | engine | done | engine/console/view.cpp (verify: matched by name) |
| key.paste | shift+INS | Pastes the clipboard into the console or chat line | engine | done | engine/console/view.hpp, engine/platform/window.cpp (verify: matched by name) |
| key.scroll | PGUP/PGDN, shift+wheel | Scroll the console scrollback | engine | done | engine/console/view.cpp (verify: matched by name) |
| key.camerainterrupt | ESC / SPACE / ENTER in a cutscene | SP: while a scripted camera runs, these keys send cameraInterrupt to the server instead of opening the menu | game | done | games/shooters_edge/games/rtcw/client/rtcw_window_pages.cpp:skips_scene |
| key.waitforfire | fire to start | SP: after loading, the level starts on the fire key when cl_waitForFire is set (mission stats shown meanwhile) | game | not-taken | the level waits behind its briefing's own button |

## Shader script keywords


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| shader.alphafunc.ge128 | GE128 | alphaFunc value: keep pixels with alpha at least half | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.alphafunc.gt0 | GT0 | alphaFunc value: keep pixels with alpha above 0 | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.alphafunc.lt128 | LT128 | alphaFunc value: keep pixels with alpha below half | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_dst_alpha | GL_DST_ALPHA | blendFunc destination factor GL_DST_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_one | GL_ONE | blendFunc destination factor GL_ONE | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_one_minus_dst_alpha | GL_ONE_MINUS_DST_ALPHA | blendFunc destination factor GL_ONE_MINUS_DST_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_one_minus_src_alpha | GL_ONE_MINUS_SRC_ALPHA | blendFunc destination factor GL_ONE_MINUS_SRC_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_one_minus_src_color | GL_ONE_MINUS_SRC_COLOR | blendFunc destination factor GL_ONE_MINUS_SRC_COLOR | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_src_alpha | GL_SRC_ALPHA | blendFunc destination factor GL_SRC_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_src_color | GL_SRC_COLOR | blendFunc destination factor GL_SRC_COLOR | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blenddst.gl_zero | GL_ZERO | blendFunc destination factor GL_ZERO | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.inversesawtooth | inversesawtooth | waveform: falling sawtooth | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.noise | noise | waveform: random noise | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.sawtooth | sawtooth | waveform: rising sawtooth | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.sin | sin | waveform: sine | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.square | square | waveform: square | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.wave.triangle | triangle | waveform: triangle | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_dst_alpha | GL_DST_ALPHA | blendFunc source factor GL_DST_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_dst_color | GL_DST_COLOR | blendFunc source factor GL_DST_COLOR | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_one | GL_ONE | blendFunc source factor GL_ONE | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_one_minus_dst_alpha | GL_ONE_MINUS_DST_ALPHA | blendFunc source factor GL_ONE_MINUS_DST_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_one_minus_dst_color | GL_ONE_MINUS_DST_COLOR | blendFunc source factor GL_ONE_MINUS_DST_COLOR | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_one_minus_src_alpha | GL_ONE_MINUS_SRC_ALPHA | blendFunc source factor GL_ONE_MINUS_SRC_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_src_alpha | GL_SRC_ALPHA | blendFunc source factor GL_SRC_ALPHA | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_src_alpha_saturate | GL_SRC_ALPHA_SATURATE | blendFunc source factor GL_SRC_ALPHA_SATURATE | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.blendsrc.gl_zero | GL_ZERO | blendFunc source factor GL_ZERO | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.autosprite | autosprite | deformVertexes: quads always face the view | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.autosprite2 | autosprite2 | deformVertexes: quads turn round their long axis | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.bulge | bulge | deformVertexes: bulge along the texture | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.move | move | deformVertexes: move the whole surface by a waveform | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.normal | normal | deformVertexes: wobble the normals | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.projectionshadow | projectionShadow | deformVertexes: flatten as a projected shadow | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.text | text | deformVertexes: draw text (text0..text7) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.deform.wave | wave | deformVertexes: wave the vertexes along the normal | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.allowcompress | allowcompress | shader: allow texture compression for its images | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.back | back | cull value: cull the back side | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.backside | backside | cull value: cull the back side | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.backsided | backsided | cull value: cull the back side | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.clamptime | clampTime | shader: wrap the shader's time after N seconds | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.cull | cull | shader: which side is culled | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.deformvertexes | deformVertexes | shader: move the surface's vertexes | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.disable | disable | cull value: draw both sides | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.entitymergable | entityMergable | shader: entities with this shader may be drawn as one batch | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.fogparms | fogParms | shader: a fog volume's colour and distance | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.fogvars | fogvars | shader: the map's global distance fog (colour, distance) | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.light | light | shader: older light keyword (flare) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.lightgridmulamb | lightgridmulamb | shader: scale the light grid's ambient part on the map | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.lightgridmuldir | lightgridmuldir | shader: scale the light grid's directed part on the map | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.nocompress | nocompress | shader: never compress its images | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.nofog | nofog | shader: not fogged | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.nomipmap | MP: nomipmap | shader: no mip maps (one-word spelling) | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.nomipmaps | nomipmaps | shader: no mip maps | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.none | none | cull value: draw both sides | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.nopicmip | nopicmip | shader: ignore r_picmip | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.picmip2 | SP: picmip2 | shader: scale its images by r_picmip2 (character textures) | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.polygonoffset | polygonOffset | shader: pull the surface toward the view (decals) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.portal | portal | shader: a portal or mirror | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.q3map | q3map | shader: map compiler keywords, skipped by the renderer | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.q3map_sun | q3map_sun | shader: the sun's colour and direction (also for the flare) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.qer | qer | shader: editor keywords, skipped by the renderer | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.skyfogvars | skyfogvars | shader: fog for the sky | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.skyparms | skyparms | shader: sky box, cloud height and inner box | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.sort | sort | shader: drawing order | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.sunshader | sunshader | shader: the shader drawn as the sun | game | done | read by kits/bsp/material_*.cpp |
| shader.shader.surfaceparm | surfaceParm | shader: a surface flag or content (below) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.tesssize | tesssize | shader: compiler tessellation size, skipped | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.twosided | twosided | cull value: draw both sides | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.shader.waterfogvars | waterfogvars | shader: fog seen underwater (colour, distance) | game | done | read by kits/bsp/material_*.cpp |
| shader.sort.additive | additive | sort value additive | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.banner | banner | sort value banner | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.decal | decal | sort value decal | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.nearest | nearest | sort value nearest | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.opaque | opaque | sort value opaque | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.portal | portal | sort value portal | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.seethrough | seeThrough | sort value seeThrough | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.sky | sky | sort value sky | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.sort.underwater | underwater | sort value underwater | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.$dlight | $dlight | map name: the dynamic light image | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.$lightmap | $lightmap | map name: the surface's lightmap | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.$whiteimage | $whiteimage | map name: a plain white image | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.*white | *white | map name: a plain white image | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.add | add | blendFunc shorthand: additive (one, one) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.alphafunc | alphaFunc | stage: alpha test (GT0, LT128, GE128) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.alphagen | alphaGen | stage: where the stage's alpha comes from | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.animmap | animMap | stage: frames played at a rate (up to 8 images) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.animmapcomp | animmapcomp | stage: animMap used only when texture compression is on | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.animmapnocomp | animmapnocomp | stage: animMap used only when texture compression is off | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.base | base | tcGen value: the surface's own texture coordinates | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.blend | blend | blendFunc shorthand: alpha blend | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.blendfunc | blendfunc | stage: how the stage blends with what is below | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.clampmap | clampmap | stage: an image clamped at its edges | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.const | const | rgbGen/alphaGen value: a constant colour or alpha | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.depthfunc | depthfunc | stage: depth test (lequal or equal) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.depthwrite | depthwrite | stage: write depth even when blended | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.detail | detail | stage: a detail layer dropped when r_detailtextures is 0 | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.entity | entity | rgbGen/alphaGen value: the entity's colour or alpha | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.environment | environment | tcGen value: environment (reflection) mapping | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.equal | equal | depthfunc value: equal | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.exactvertex | exactVertex | rgbGen value: vertex colours without overbright | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.filter | filter | blendFunc shorthand: multiply (dst colour, zero) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.firerisenv | firerisenv | tcGen value: a rising fire environment mapping | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.fog | fog | stage: fog on/off for this stage | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.identity | identity | rgbGen/alphaGen value: full white/opaque | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.identitylighting | identityLighting | rgbGen value: white scaled for overbright | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.lequal | lequal | depthfunc value: less or equal | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.lightingdiffuse | lightingDiffuse | rgbGen value: lit by the light grid like a model | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.lightingspecular | lightingSpecular | alphaGen value: a specular highlight | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.lightmap | lightmap | tcGen value: the lightmap's coordinates | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.map | map | stage: the stage's image | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.map16 | map16 | stage: the image used at 16-bit texture depth | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.map32 | map32 | stage: the image used at 32-bit texture depth | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.mapcomp | mapcomp | stage: the image used when texture compression is on | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.mapnocomp | mapnocomp | stage: the image used when texture compression is off | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.normalzfade | normalzfade | alphaGen value: fade by how the normal faces the view, with ranges | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.on | on | fog value: on | game | done | read by kits/bsp/material_*.cpp |
| shader.stage.oneminusentity | oneMinusEntity | rgbGen/alphaGen value: one minus the entity's colour or alpha | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.oneminusvertex | oneMinusVertex | rgbGen/alphaGen value: one minus the vertex colour or alpha | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.portal | portal | alphaGen value: alpha by distance for portals | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.rgbgen | rgbGen | stage: where the stage's colour comes from | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.tcgen | tcGen | stage: where the texture coordinates come from | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.tcmod | tcMod | stage: change the texture coordinates over time | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.texgen | texgen | stage: older spelling of tcGen | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.texture | texture | tcGen value: the surface's texture coordinates | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.vector | vector | tcGen value: projection along two vectors | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.vertex | vertex | rgbGen/alphaGen value: the vertex colour or alpha | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.videomap | videoMap | stage: a RoQ cinematic as the image | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.stage.wave | wave | rgbGen/alphaGen value: a waveform | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.entitytranslate | entityTranslate | tcMod: scroll by the entity's texture shift | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.rotate | rotate | tcMod: rotate at degrees per second | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.scale | scale | tcMod: scale | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.scroll | scroll | tcMod: scroll at a speed | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.stretch | stretch | tcMod: stretch by a waveform | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.swap | swap | tcMod: swap s and t | game | done | read by kits/bsp/material_*.cpp |
| shader.tcmod.transform | transform | tcMod: a matrix and translation | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.tcmod.turb | turb | tcMod: turbulent warp | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.clipmissile | surfaceparm clipmissile | blocks missiles only | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.ai_nosight | SP: surfaceparm ai_nosight | AI cannot see through it | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.clipshot | SP: surfaceparm clipshot | blocks shots only | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.water | surfaceparm water | water volume | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.slag | surfaceparm slag | slag liquid volume | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.slime | surfaceparm slime | slime volume | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.lava | surfaceparm lava | lava volume | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.playerclip | surfaceparm playerclip | blocks players only | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.monsterclip | surfaceparm monsterclip | blocks AI only | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nodrop | surfaceparm nodrop | items dropped here vanish | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nonsolid | surfaceparm nonsolid | not solid | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.origin | surfaceparm origin | the brush that sets a mover's origin | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.trans | surfaceparm trans | translucent to the vis compiler | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.detail | surfaceparm detail | detail brush (not in vis) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.structural | surfaceparm structural | structural brush | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.areaportal | surfaceparm areaportal | area portal brush | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.clusterportal | surfaceparm clusterportal | cluster portal for bots | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.donotenter | surfaceparm donotenter | bots keep out | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.donotenterlarge | surfaceparm donotenterlarge | large AI keep out | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.fog | surfaceparm fog | fog volume | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.sky | surfaceparm sky | sky surface | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.lightfilter | surfaceparm lightfilter | filters light by its texture in the compiler | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.alphashadow | surfaceparm alphashadow | alpha-tested shadows in the compiler | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.hint | surfaceparm hint | vis hint brush | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.slick | surfaceparm slick | low friction | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.noimpact | surfaceparm noimpact | no impact effects, missiles vanish | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nomarks | surfaceparm nomarks | no marks | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.ladder | surfaceparm ladder | climbable ladder | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nodamage | surfaceparm nodamage | no falling damage | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.monsterslick | surfaceparm monsterslick | AI slide | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.flesh | surfaceparm flesh | flesh sounds and effects | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.glass | surfaceparm glass | glass sounds and effects | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.ceramic | surfaceparm ceramic | ceramic sounds and effects | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.metal | surfaceparm metal | metal sounds and effects | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.metalsteps | surfaceparm metalsteps | metal footsteps | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nosteps | surfaceparm nosteps | no footsteps | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.woodsteps | surfaceparm woodsteps | wood footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.grasssteps | surfaceparm grasssteps | grass footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.gravelsteps | surfaceparm gravelsteps | gravel footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.carpetsteps | surfaceparm carpetsteps | carpet footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.snowsteps | surfaceparm snowsteps | snow footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.roofsteps | surfaceparm roofsteps | roof footsteps | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.rubble | surfaceparm rubble | rubble sounds and effects | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.nodraw | surfaceparm nodraw | not drawn | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.pointlight | surfaceparm pointlight | point light only in the compiler | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nolightmap | surfaceparm nolightmap | no lightmap | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.nodlight | surfaceparm nodlight | no dynamic lights | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| shader.surfaceparm.monsterslicknorth | surfaceparm monsterslicknorth | AI slide north | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.monsterslickeast | surfaceparm monsterslickeast | AI slide east | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.monsterslicksouth | surfaceparm monsterslicksouth | AI slide south | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |
| shader.surfaceparm.monsterslickwest | surfaceparm monsterslickwest | AI slide west | game | done | read by games/shooters_edge/games/rtcw/defs/rtcw_surface_words.cpp |

## Model and image formats


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| fmt.md3 | md3 model (IDP3, version 15) | Vertex-animated model with tags and skins; up to 4 levels of detail by file name suffix _1.._3 | engine | done | kits/morph/read.hpp (gen3 lod: kits/gen3/lod_model.hpp) (verify: matched by name) |
| fmt.mdc | mdc model (IDPC, version 2) | This game's compressed md3: vertexes stored as small offsets from base frames; frames may share a base | game | done | read by kits/morph/compressed.cpp |
| fmt.mds | mds skeletal model (MDSW, version 4) | This game's skeletal model: bones, weighted vertexes, collapse-map levels of detail, torso and legs blended by the game | game | done | read by kits/morph/skeletal.cpp |
| fmt.md4 | md4 skeletal model (IDP4, version 1) | The earlier skeletal format id defined; declared but this renderer loads mds instead | engine | not-taken | our design: no model of this game uses it |
| fmt.md3tomdc | r_compressModels md3 to mdc | With r_compressModels the renderer compresses each md3 to mdc on load and can write it out (r_exportCompressedModels) | game | not-taken | our design: models are drawn as read |
| fmt.bsp47 | bsp version 47 (IBSP) | This game's map version: the Quake III layout with version 47 (fog and foliage data differ in use) | engine | done | kits/bsp/read_v46.cpp (version 47 as the 46 family) |
| fmt.tga | .tga images | Uncompressed and RLE true-colour, grey and colour-mapped TGA | engine | done | engine/assets/tga.hpp (verify: matched by name) |
| fmt.jpg | .jpg images | Baseline JPEG; a shader naming .tga falls back to the .jpg of the same name | engine | done | kits/bsp/jpeg.hpp (verify: matched by name) |
| fmt.pcx | .pcx images | 8-bit paletted PCX, expanded to 32-bit | engine | done | engine/assets/pcx.hpp (verify: matched by name) |
| fmt.bmp | .bmp images | Windows BMP | engine | not-taken | no pack of either release or of the later update holds one |
| fmt.tga_jpg_fallback | image name fallback | A missing .tga is looked for as .jpg (and the reverse in places) | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| fmt.skin | .skin files | Surface name to shader list for a model; this game's skins also name attached models (md3_ lines) | game | done | read by kits/morph/skin_file.cpp |
| fmt.font | font .dat + images | Pre-rendered fonts registered by name and size (fonts/fontImage_N.dat) | engine | done | kits/gen3/screen_module.cpp (verify: matched by name) |
| fmt.roq | .roq cinematics | RoQ video with its sound, full screen or on a surface | engine | done | kits/gen3/roq.hpp (verify: matched by name) |
| fmt.shader | scripts/*.shader | Shader scripts read from the packs at start | engine | done | kits/bsp/material.cpp (verify: matched by name) |
| fmt.lightgrid | light grid | Model lighting from the map's grid with lightgridmulamb/dir scales | engine | done | kits/bsp/read_v46.cpp (scales missing: this game's keywords above) (verify: matched by name) |
| fmt.wav | .wav sounds | 16-bit and 8-bit PCM sounds | engine | done | engine/audio (sampled voices) (verify: matched by name) |
| fmt.adpcm | ADPCM-compressed sounds | Sounds kept in memory as ADPCM (snd_adpcm.c) unless s_nocompressed | engine | not-taken | the original's memory format, no file has it |
| fmt.wavelet | wavelet-compressed sounds | Sounds kept as wavelets (snd_wavelet.c) | engine | not-taken | the original's memory format, no file has it |
| fmt.pk3 | .pk3 packs | Zip packs searched in name order; this game also reads mp_* only in multiplayer | engine | done | engine/vfs (search path); the mp_/sp_ split: game, missing (verify: matched by name) |

## Client prints, errors and connection messages


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| state.cinematic | client state: cinematic | playing a full-screen cinematic | engine | done | kits/gen3/films.hpp (verify: matched by name) |
| state.active | client state: active | playing | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| state.primed | client state: primed | level loaded, waiting for the first snapshot | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| state.loading | client state: loading | loading the level | engine | done | games/shooters_edge/client (client states) (verify: matched by name) |
| state.connected | client state: connected | connected, waiting for the game state ("Awaiting gamestate...") | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| state.challenging | client state: challenging | sending connect with the challenge | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| state.connecting | client state: connecting | sending getchallenge | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| state.authorizing | client state: authorizing | MP: waiting for the authorize server (CD key) | engine | not-taken | our design: id's authorize server and CD keys are not used (docs/accounts.md) |
| state.disconnected | client state: disconnected | not connected, menus up | engine | done | games/shooters_edge/client (client states) (verify: matched by name) |
| state.uninitialized | client state: uninitialized | client not started | engine | done | games/shooters_edge/client (client states) (verify: matched by name) |
| msg.cl_cgame.1 | "CL_GetUserCmd: %i >= %i" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.2 | "CL_GetParseEntityState: %i >= %i" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.3 | "CL_GetSnapshot: snapshotNumber > cl.snapshot.messageNum" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.4 | "CL_GetSnapshot: truncated %i entities to %i" | developer print (shown with developer 1) (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.5 | "configstring > MAX_CONFIGSTRINGS" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.6 | "MAX_GAMESTATE_CHARS exceeded" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.7 | "CL_GetServerCommand: a reliable command was cycled out" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.8 | "CL_GetServerCommand: requested a command not received" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.9 | "serverCommand: %i : %s" | developer print (shown with developer 1) (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.10 | "Server disconnected" | error: stops the level or the game (client/cl_cgame.c) | engine | done | kits/gen3/client_end_impl.hpp (verify: matched by name) |
| msg.cl_cgame.11 | "bcs exceeded BIG_INFO_STRING" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.12 | "%s%i" | console print (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.13 | "%s%f" | console print (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.14 | "Bad cgame system trap: %i" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.15 | "hunkusage.dat file is corrupt" | error: stops the level or the game (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.16 | "cannot create %s" | error: stops the level or the game (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.17 | "cannot write to %s" | error: stops the level or the game (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.18 | "cannot write to hunkusage.dat, check disk full" | error: stops the level or the game (client/cl_cgame.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.19 | "VM_Create on cgame failed" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.20 | "CL_InitCGame: %5.2f seconds" | console print (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.21 | "<RESET>" | console print (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.22 | "<FAST>" | console print (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.23 | "%i" | console print (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.24 | "CL_SetCGameTime: !cl.snap.valid" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cgame.25 | "cl.snap.serverTime < cl.oldFrameServerTime" | error: stops the level or the game (client/cl_cgame.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.1 | "CIN_HandleForVideo: none free" | error: stops the level or the game (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.2 | "HACK: approxmimating cinematic for Rage Pro or Voodoo" | console print (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.3 | SP: "S_Update: Setting rawend to %i" | developer print (shown with developer 1) (client/cl_cin.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.4 | "roq_size>65536\|\|roq_id==0x1084" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.5 | "finished cinematic" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.6 | "trFMV::stop(), closing %s" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.7 | "SCR_PlayCinematic( %s )" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.8 | "play(%s), ROQSize<=0" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.9 | "trFMV::play(), playing %s" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.10 | SP: "Setting rawend to %i" | developer print (shown with developer 1) (client/cl_cin.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.11 | "trFMV::play(), invalid RoQ ID" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_cin.12 | "CL_PlayCinematic_f" | developer print (shown with developer 1) (client/cl_cin.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_console.1 | "usage: condump <filename>" | console print (client/cl_console.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_console.2 | "Dumped console text to %s." | console print (client/cl_console.c) | engine | done | engine/console/view.cpp (verify: matched by name) |
| msg.cl_console.3 | "ERROR: couldn't open." | console print (client/cl_console.c) | engine | done | games/shooters_edge/net/match_record.cpp (verify: matched by name) |
| msg.cl_input.1 | "Three keys down for a button!" | console print (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.2 | "CL_JoystickEvent: bad axis %i" | error: stops the level or the game (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.3 | "%f : %f" | console print (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.4 | "MAX_PACKET_USERCMDS" | console print (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.5 | "(%i)" | console print (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.6 | "." | console print (client/cl_input.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.1 | "drawLen >= MAX_STRING_CHARS" | error: stops the level or the game (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.2 | "]%s" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.3 | "unbind <key> : remove commands from a key" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.4 | "\"%s\" isn't a valid key" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.5 | "bind <key> [command] : attach a command to a key" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.6 | "\"%s\" = \"%s\"" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.7 | "\"%s\" is not bound" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.8 | "%s \"%s\"" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.9 | "Switching to fullscreen rendering" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.10 | "Switching to windowed rendering" | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_keys.11 | SP: "cameraInterrupt" | command the client sends the server (client/cl_keys.c) | game | done | games/shooters_edge/games/rtcw/client/rtcw_window_pages.cpp:skips_scene |
| msg.cl_keys.12 | "%s is unbound, use controls menu to set." | console print (client/cl_keys.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.1 | "Client command overflow" | error: stops the level or the game (client/cl_main.c) | engine | done | kits/gen3/client_end_impl.hpp (verify: matched by name) |
| msg.cl_main.2 | "Not recording a demo." | console print (client/cl_main.c) | engine | done | games/shooters_edge/client/listen/listen_record.cpp (verify: matched by name) |
| msg.cl_main.3 | "Stopped demo." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.4 | "record <demoname>" | console print (client/cl_main.c) | engine | done | games/shooters_edge/net/match_record.cpp (verify: matched by name) |
| msg.cl_main.5 | "Already recording." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.6 | "You must be in a level to record." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.7 | SP: "The server must have 'g_synchronousClients 1' set for demos" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.8 | "recording to %s." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.9 | "%i frames, %3.1f seconds: %3.1f fps" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.10 | "CL_ReadDemoMessage: demoMsglen > MAX_MSGLEN" | error: stops the level or the game (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.11 | "Demo file was truncated." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.12 | "playdemo <demoname>" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.13 | "couldn't open %s" | error: stops the level or the game (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.14 | "CL_NextDemo: %s" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.15 | "disconnect" | command the client sends the server (client/cl_main.c) | engine | done | kits/gen3/server_end_impl.hpp (verify: matched by name) |
| msg.cl_main.16 | "Unknown command \"%s\"" | console print (client/cl_main.c) | engine | done | engine/server/feature.cpp (verify: matched by name) |
| msg.cl_main.17 | "Resolving %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.18 | "Couldn't resolve address" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.19 | "%s resolved to %i.%i.%i.%i:%i" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.20 | "Not connected to a server." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.21 | "%s=%s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.22 | "%s undefined" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.23 | "Disconnected from server" | error: stops the level or the game (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.24 | "Can't reconnect to localhost." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.25 | "usage: connect [server]" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.26 | "Bad server address" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.27 | SP: "You must set 'rcon_password' before" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.28 | "You must either be connected," | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.29 | "Opened PK3 Names: %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.30 | "Referenced PK3 Names: %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.31 | "%4i: %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.32 | "--------- Client Information ---------" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.33 | "state: %i" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.34 | "Server: %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.35 | "User info settings:" | console print (client/cl_main.c) | engine | done | engine/console/console_more.cpp (verify: matched by name) |
| msg.cl_main.36 | "--------------------------------------" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.37 | "donedl" | command the client sends the server (client/cl_main.c) | engine | done | kits/gen3/client_end.hpp (verify: matched by name) |
| msg.cl_main.38 | "***** CL_BeginDownload *****" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.39 | SP: "CL_CHeckForResend: bad cls.state" | error: stops the level or the game (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.40 | SP: "Server disconnected for unknown reason" | console print (client/cl_main.c) | engine | done | kits/gen3/client_end_impl.hpp (verify: matched by name) |
| msg.cl_main.41 | "CL_ServersResponsePacket" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.42 | "server: %d ip: %d.%d.%d.%d:%d" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.43 | "%d servers parsed (total %d)" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.44 | "CL packet %s: %s" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.45 | "Unwanted challenge response received.  Ignored." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.46 | "Dup connect received.  Ignored." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.47 | "connectResponse packet while not connecting.  Ignored." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.48 | "connectResponse from a different address.  Ignored." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.49 | "%s should have been %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.50 | "Unknown connectionless packet command." | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.51 | "%s: Runt packet" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.52 | "%s:sequenced packet without connection" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.53 | SP: "Server connection timed out." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.54 | "usedfile without enough parameters" | error: stops the level or the game (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.55 | "usedfile without a valid cache group" | error: stops the level or the game (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.56 | "setindex needs an index" | error: stops the level or the game (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.57 | SP: "This command is no longer functional.Use \"loadgame current\" to load the current map." | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.58 | "----- Initializing Renderer ----" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.59 | "-------------------------------" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.60 | "Couldn't initialize refresh" | error: stops the level or the game (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.61 | SP: "CL_ShellExecute_URL_f" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.62 | SP: "invalid CL_ShellExecute_URL_f syntax (shellExecute \"open\" <url> <doExit>)" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.63 | "----- Client Initialization -----" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.64 | "----- Client Initialization Complete -----" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.65 | "----- CL_Shutdown -----" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.66 | "-----------------------" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.67 | "Different protocol info packet: %s" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.68 | "ping time %dms from %s" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.69 | "MAX_OTHER_SERVERS hit, dropping infoResponse" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.70 | "%s: %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.71 | "getstatus" | connectionless packet the client sends (client/cl_main.c) | engine | done | kits/gen3/server_end_impl.hpp (verify: matched by name) |
| msg.cl_main.72 | "Server settings:" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.73 | "%-24s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.74 | "Players:" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.75 | "num: score: ping: name:" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.76 | "%-2d   %-3d    %-3d   %s" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.77 | "Scanning for servers on the local network..." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.78 | "usage: globalservers <master# 0-1> <protocol> [keywords]" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.79 | "Requesting servers from the master..." | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.80 | "usage: ping [server]" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.81 | "getinfo xxx" | connectionless packet the client sends (client/cl_main.c) | engine | done | kits/gen3/server_end_impl.hpp (verify: matched by name) |
| msg.cl_main.82 | "Usage: serverstatus [server]" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.1 | SP: "%3i %3i:%s" | console print (client/cl_parse.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.2 | "CL_ParsePacketEntities: end of message" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.3 | "%3i:  unchanged: %i" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.4 | "%3i:  delta: %i" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.5 | "%3i:  baseline: %i" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.6 | "Delta from invalid frame (not supposed to happen!)." | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.7 | SP: "Delta frame too old." | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.8 | SP: "Delta parseEntitiesNum too old." | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.9 | "snapshot:%i  delta:%i  ping:%i" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.10 | "Baseline number out of range: %i" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.11 | "CL_ParseGamestate: bad command byte" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.12 | "CL_ParseDownload: Expected block %d, got %d" | developer print (shown with developer 1) (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.13 | "Server sending download, but no download was requested" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.14 | "stopdl" | command the client sends the server (client/cl_parse.c) | engine | done | kits/gen3/server_end_impl.hpp (verify: matched by name) |
| msg.cl_parse.15 | "Could not create %s" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.16 | "------------------" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.17 | "CL_ParseServerMessage: read past end of server message" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.18 | "%3i:BAD CMD %i" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.19 | SP: "CL_ParseServerMessage: Illegible server message" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_scrn.1 | "draw screen without UI loaded" | developer print (shown with developer 1) (client/cl_scrn.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_scrn.2 | "SCR_DrawScreenField: bad cls.state" | error: stops the level or the game (client/cl_scrn.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_scrn.3 | "SCR_UpdateScreen: recursively called" | error: stops the level or the game (client/cl_scrn.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_ui.1 | "UI_CIN_PlayCinematic" | developer print (shown with developer 1) (client/cl_ui.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_ui.2 | "Bad UI system trap: %i" | error: stops the level or the game (client/cl_ui.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_ui.3 | "VM_Create on UI failed" | error: stops the level or the game (client/cl_ui.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_ui.4 | "User Interface is version %d, expected %d" | error: stops the level or the game (client/cl_ui.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.1 | "----- Sound Info -----" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.2 | "sound system not started" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.3 | "sound system is muted" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.4 | "%5d stereo" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.5 | "%5d samples" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.6 | "%5d samplebits" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.7 | "%5d submission_chunk" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.8 | "%5d speed" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.9 | "0x%x dma buffer" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.10 | "Background file: %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.11 | "No background file." | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.12 | "----------------------" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.13 | "------- sound initialization -------" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.14 | "not initializing." | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.15 | "------------------------------------" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.16 | SP: "s_channel OUT OF BOUNDS" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.17 | "Channel memory manager started" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.18 | "Sound name too long: %s" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.19 | "S_FindName: out of sfx_t" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.20 | SP: "Sound name exceeds MAX_QPATH" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.21 | "S_StartSound: bad entitynum %i" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.22 | SP: "S_StartSound: handle %i out of range" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.23 | "%i : %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.24 | SP: "S_StartLocalSound: handle %i out of range" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.25 | "S_AddLoopingSound: handle %i out of range" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.26 | "%s has length 0" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.27 | SP: "S_RawSamples: resetting minumum: %i" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.28 | "S_UpdateEntityPosition: bad entitynum %i" | error: stops the level or the game (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.29 | SP: "%f %f %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.30 | "----(%i)---- painted: %i" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.31 | "S_GetSoundtime : overflow" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.32 | "music <musicfile> [loopfile]" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.33 | "streamingsound <soundfile> [entnum channel attenuation]" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.34 | "%6i[%s] : %s[%s]" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.35 | "Total resident: %i" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.36 | SP: "MUSIC: StartBgTrack: queueing '%s' for play once" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.37 | SP: "MUSIC: StartBgTrack: queueing '%s' as new loop" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.38 | SP: "S_StartBgTrack(): queue cleared" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.39 | "Fail to start: %s" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.40 | "Couldn't open streaming sound file %s" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.41 | "No fmt chunk in %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.42 | "Not a microsoft PCM format wav: %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.43 | "WARNING: music file %s is not 22k stereo" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.44 | "No data chunk in %s" | console print (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.45 | SP: "MUSIC: StartBgTrack:   playing %s   looping %s %d" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.46 | "S_StartBackgroundTrack - Success" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.47 | SP: "MUSIC: Fade: %0.2f %d" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.48 | "S_StartStreamingSound( %s, %s, %i, %i, %i )" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.49 | "S_StartStreamingSound: No free streaming tracks" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.50 | "StreamedRead failure on stream sound" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.51 | SP: "MUSIC: looping current track" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.52 | SP: "MUSIC: Ending current track-> no loop" | console print (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.53 | SP: "S_FreeOldestSound: freeing sound %s" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.1 | "Sound memory manager started" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.2 | "Missing RIFF/WAVE chunks" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.3 | "Missing fmt chunk" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.4 | "Microsoft PCM format only" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.5 | "Missing data chunk" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.6 | "%s is a stereo wav file" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mem.7 | "%d bytes free sound buffer memory, %d total used" | console print (client/snd_mem.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mix.1 | "Error: S_GetVoiceAmplitude() called for a non-client" | console print (client/snd_mix.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_mix.2 | SP: "endtime exceeds PAINTBUFFER_SIZE %i" | developer print (shown with developer 1) (client/snd_mix.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_animation.1 | "WARNING: no shader for surface %s in skin %s" | renderer print (renderer/tr_animation.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_animation.2 | "WARNING: shader %s in skin %s not found" | renderer print (renderer/tr_animation.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_animation.3 | "Lod %.2f  verts %4d/%4d  tris %4d/%4d  (%.2f%%)" | renderer print (renderer/tr_animation.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_animation.4 | "%i: %i," | console print (renderer/tr_animation.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.1 | "GL_Bind: NULL image" | renderer print (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.2 | "GL_SelectTexture: unit = %i" | renderer error: stops the level or the game (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.3 | "GL_TexEnv: invalid env '%d' passed" | renderer error: stops the level or the game (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.4 | "GL_State: invalid src blend state bits" | renderer error: stops the level or the game (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.5 | "GL_State: invalid dst blend state bits" | renderer error: stops the level or the game (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.6 | SP: "RB_ZombieFXAddNewHit: entityNum (%i) outside allowable range (%i)" | console print (renderer/tr_backend.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.7 | SP: "RB_ZombieFX: unknown surface type" | console print (renderer/tr_backend.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.8 | SP: "RB_ZombieFX: exceeded ZOMBIEFX_MAX_VERTS" | console print (renderer/tr_backend.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.9 | "Draw_StretchRaw: size not a power of 2: %i by %i" | renderer error: stops the level or the game (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.10 | "qglTexSubImage2D %i, %i: %i msec" | renderer print (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_backend.11 | "%i msec to draw all images" | renderer print (renderer/tr_backend.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.1 | "Brightest lightmap value: %d" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.2 | "ShaderForShaderNum: bad num %i" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.3 | "WARNING: MAX_FACE_POINTS exceeded: %i" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.4 | "Bad index in triangle surface" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.5 | "stitched %d LoD cracks" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.6 | "LoadMap: funny lump size in %s" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.7 | "Bad surfaceType" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.8 | "...loaded %d faces, %i meshes, %i trisurfs, %i flares" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.9 | "fog brushNumber out of range" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.10 | "fog brush sideNumber out of range" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.11 | "WARNING: light grid mismatch" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.12 | "WARNING: no semi colon in vertexshaderremap '%s'" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.13 | "WARNING: no semi colon in shaderremap '%s'" | renderer print (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.14 | "ERROR: attempted to redundantly load world map" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.15 | "RE_LoadWorldMap: %s not found" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_bsp.16 | "RE_LoadWorldMap: %s has wrong version number (%i should be %i)" | renderer error: stops the level or the game (renderer/tr_bsp.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.1 | "%i/%i shaders/surfs %i leafs %i verts %i/%i tris %.2f mtex %.2f dc" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.2 | "(patch) %i sin %i sclip  %i sout %i bin %i bclip %i bout" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.3 | "(md3) %i sin %i sclip  %i sout %i bin %i bclip %i bout" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.4 | "viewcluster: %i" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.5 | "dlight srf:%i  culled:%i  verts:%i  tris:%i" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.6 | "flare adds:%i tests:%i renders:%i" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.7 | "Trying SMP acceleration..." | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.8 | "...succeeded." | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.9 | "...failed." | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.10 | "R" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.11 | "." | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.12 | "R_GetCommandBuffer: bad size %i" | renderer error: stops the level or the game (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.13 | "Warning: not enough stencil bits to measure overdraw: %d" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.14 | "Warning: stencil shadows and overdraw measurement are mutually exclusive" | renderer print (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.15 | "RE_BeginFrame() - glGetError() failed (0x%x)!" | renderer error: stops the level or the game (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.16 | "RE_BeginFrame: Stereo is enabled, but stereoFrame was %i" | renderer error: stops the level or the game (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmds.17 | "RE_BeginFrame: Stereo is disabled, but stereoFrame was %i" | renderer error: stops the level or the game (renderer/tr_cmds.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_cmesh.1 | "R_AddMDCSurfaces: no such frame %d to %d for '%s'" | renderer print (renderer/tr_cmesh.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.1 | "Non-outline fonts are not supported" | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.2 | "RE_RegisterFont: Too many fonts registered already." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.3 | "RE_RegisterFont: FreeType code not available" | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.4 | "RE_RegisterFont: FreeType not initialized." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.5 | "RE_RegisterFont: Unable to read font file" | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.6 | "RE_RegisterFont: FreeType2, unable to allocate new face." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.7 | "RE_RegisterFont: FreeType2, Unable to set face char size." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.8 | "RE_RegisterFont: Z_Malloc failure during output image creation." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_font.9 | "R_InitFreeType: Unable to initialize FreeType." | renderer print (renderer/tr_font.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.1 | "Refusing to set trilinear on a voodoo." | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.2 | "bad filter name" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.3 | "-w-- -h-- -mm- -TMU- -if-- wrap --name-------" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.4 | "%4i: %4i %4i  %s   %d" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.5 | "I" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.6 | "IA" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.7 | "RGB" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.8 | "RGBA" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.9 | "RGBA8" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.10 | "RGB8" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.11 | "DXT5" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.12 | "S3TC4" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.13 | "RGBA4" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.14 | "RGB5" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.15 | "????" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.16 | "rept" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.17 | "clmp" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.18 | "%4i" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.19 | "---------" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.20 | "%i total texels (not including mipmaps)" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.21 | "%i total images" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.22 | "r_rmse of %f has saved %dkb" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.23 | SP: "r_lowMemTextureSize forcing reduction from %i x %i to %i x %i" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.24 | "R_CreateImage: \"%s\" is too long" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.25 | "R_CreateImage: MAX_DRAWIMAGES hit" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.26 | "LoadBMP: only Windows-style BMP files supported (%s)" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.27 | "LoadBMP: header size does not match file size (%d vs. %d) (%s)" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.28 | "LoadBMP: only uncompressed BMP files supported (%s)" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.29 | "LoadBMP: monochrome and 4-bit BMP files not supported (%s)" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.30 | "LoadBMP: illegal pixel_size '%d' in file '%s'" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.31 | "Bad pcx file %s (%i x %i) (%i x %i)" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.32 | "PCX file %s was malformed" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.33 | "LoadTGA: Only type 2 (RGB), 3 (gray), and 10 (RGB) TGA images supported" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.34 | "LoadTGA: colormaps not supported" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.35 | "LoadTGA: Only 32 or 24 bit images supported (no colormaps)" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.36 | "LoadTGA: illegal pixel_size '%d' in file '%s'" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.37 | "WARNING: reused image %s with mixed mipmap parm" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.38 | "WARNING: reused image %s with mixed allowPicmip parm" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.39 | SP: "WARNING: reused image %s with mixed characterMIP parm" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.40 | "WARNING: reused image %s with mixed glWrapClampMode parm" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.41 | "trying %s..." | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.42 | "no" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.43 | "yes" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.44 | "Empty name passed to RE_RegisterSkin" | console print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.45 | "Skin name exceeds MAX_QPATH" | console print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.46 | "WARNING: RE_RegisterSkin( '%s' ) MAX_SKINS hit" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.47 | "------------------" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.48 | "%3i:%s" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.49 | "%s = %s" | renderer print (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.50 | "unable to find a good crop size" | console print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.51 | "no '%s' files in directory '%s'" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.52 | "%i files found, beginning processing.." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.53 | "...cropping '%s'.." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.54 | "error reading file, ignoring." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.55 | "unable to crop image." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.56 | "done." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.57 | "syntax: cropimages <dir> <extension> <maxWidth> <maxHeight> <alpha 0/1>eg: 'cropimages sprites/fire1 .tga 64 64 0'" | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.58 | "This command has been disabled." | renderer print (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.59 | "R_FindFreeTexnum: MAX_DRAWIMAGES hit" | renderer error: stops the level or the game (renderer/tr_image.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.1 | "WARNING: cvar '%s' must be integral (%f)" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.2 | "WARNING: cvar '%s' out of range (%f < %f)" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.3 | "WARNING: cvar '%s' out of range (%f > %f)" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.4 | "GL_CheckErrors: %s" | renderer error: stops the level or the game (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.5 | "Wrote %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.6 | "ScreenShot: Couldn't create a file" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.7 | "GL_VENDOR: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.8 | "GL_RENDERER: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.9 | "GL_VERSION: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.10 | "GL_EXTENSIONS: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.11 | "GL_MAX_TEXTURE_SIZE: %d" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.12 | "GL_MAX_ACTIVE_TEXTURES_ARB: %d" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.13 | "PIXELFORMAT: color(%d-bits) Z(%d-bit) stencil(%d-bits)" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.14 | "MODE: %d, %d x %d %s hz:" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.15 | "%d" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.16 | "N/A" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.17 | "GAMMA: hardware w/ %d overbright bits" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.18 | "GAMMA: software w/ %d overbright bits" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.19 | "CPU: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.20 | "rendering primitives:" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.21 | "none" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.22 | "single glDrawElements" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.23 | "multiple glArrayElement" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.24 | "multiple glColor4ubv + glTexCoord2fv + glVertex3fv" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.25 | "texturemode: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.26 | "picmip: %d" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.27 | SP: "picmip2: %d" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.28 | "texture bits: %d" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.29 | "multitexture: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.30 | "compiled vertex arrays: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.31 | "texenv add: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.32 | "compressed textures: %s" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.33 | SP: "ATI truform: %s" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.34 | SP: "Truform Tess: %d" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.35 | SP: "Truform Point Mode: %s" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.36 | SP: "Truform Normal Mode: %s" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.37 | "NV distance fog: %s" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.38 | "Fog Mode: %s" | renderer print (renderer/tr_init.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.39 | "HACK: using vertex lightmap approximation" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.40 | "HACK: ragePro approximations" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.41 | "HACK: riva128 approximations" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.42 | "Using dual processor acceleration" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.43 | "Forcing glFinish" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.44 | "----- R_Init -----" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.45 | "WARNING: tess.xyz not 16 byte aligned" | console print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.46 | "glGetError() = 0x%x" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.47 | "----- finished R_Init -----" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.48 | "RE_Shutdown( %i )" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_init.49 | "Mismatched REF_API_VERSION: expected %i, got %i" | renderer print (renderer/tr_init.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_light.1 | "amb:%i  dir:%i" | renderer print (renderer/tr_light.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.1 | "no fog - calc zFar: %0.1f" | renderer print (renderer/tr_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.2 | "farclip fog - den: %0.1f  calc zFar: %0.1f  fog zfar: %0.1f" | renderer print (renderer/tr_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.3 | SP: "density fog - den: %0.6f  calc zFar: %0.1f  fog zFar: %0.1f" | renderer print (renderer/tr_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.4 | "r_zfar value forcing farclip at: %f" | renderer print (renderer/tr_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.5 | "WARNING: recursive mirror/portal found" | renderer print (renderer/tr_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.6 | "change SWAP_DRAW_SURF macro" | renderer error: stops the level or the game (renderer/tr_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.7 | "Shader '%s'with sort == SS_BAD" | renderer error: stops the level or the game (renderer/tr_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.8 | "R_AddEntitySurfaces: Bad modeltype" | renderer error: stops the level or the game (renderer/tr_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.9 | "R_AddEntitySurfaces: Bad reType" | renderer error: stops the level or the game (renderer/tr_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_marks.1 | "bestnormal: %1.1f %1.1f %1.1f" | console print (renderer/tr_marks.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_mesh.1 | "R_AddMD3Surfaces: no such frame %d to %d for '%s'" | renderer print (renderer/tr_mesh.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.1 | "Model name exceeds MAX_QPATH" | console print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.2 | "RE_RegisterModel: R_AllocModel() failed for '%s'" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.3 | "RE_RegisterModel: unknown fileid for %s" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.4 | "Compressed %s. Old = %i, New = %i" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.5 | "R_MDC_ConvertMD3: tried to compress an unsuitable frame" | renderer error: stops the level or the game (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.6 | "R_LoadMDC: %s has wrong version (%i should be %i)" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.7 | "R_LoadMDC: %s has no frames" | renderer print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.8 | "R_LoadMDC: %s has more than %i verts on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.9 | "R_LoadMDC: %s has more than %i triangles on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.10 | "R_LoadMD3: %s has wrong version (%i should be %i)" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.11 | "R_LoadMD3: %s has no frames" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.12 | "R_LoadMD3: %s has more than %i verts on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.13 | "R_LoadMD3: %s has more than %i triangles on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.14 | "R_LoadMDS: %s has wrong version (%i should be %i)" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.15 | "R_LoadMDS: %s has no frames" | renderer print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.16 | "R_LoadMDS: %s has more than %i verts on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.17 | "R_LoadMDS: %s has more than %i triangles on a surface (%i)" | renderer error: stops the level or the game (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.18 | "%8i : (%i) %s" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.19 | "%8i : Total models" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.20 | "%8i : %s" | renderer print (renderer/tr_model.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.21 | "command not functional" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.22 | "usage: taginfo <model> <tag>" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.23 | "found model %s.." | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.24 | "cannot find model %s" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.25 | "using frame %i.." | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.26 | "%s at position: %.1f %.1f %.1f" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.27 | "R_Hunk_Begin: reserve failed" | renderer error: stops the level or the game (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.28 | "VirtualAlloc commit failed.%s" | renderer error: stops the level or the game (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.29 | "R_Hunk_Alloc overflow" | renderer error: stops the level or the game (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.30 | "R_Hunk_Reset called without a membase!" | renderer error: stops the level or the game (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.31 | SP: "FIXME: unexpected R_CacheModelAlloc call with r_cache 0" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.32 | SP: "FIXME: unexpected R_CacheModelFree call with r_cache 0" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_scene.1 | "WARNING: RE_AddPolyToScene: NULL poly shader" | renderer print (renderer/tr_scene.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_scene.2 | "WARNING: RE_AddPolysToScene: NULL poly shader" | renderer print (renderer/tr_scene.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_scene.3 | "RE_AddRefEntityToScene: bad reType %i" | renderer error: stops the level or the game (renderer/tr_scene.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_scene.4 | "R_RenderScene: NULL worldmodel" | renderer error: stops the level or the game (renderer/tr_scene.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade.1 | "ERROR: unknown texmod '%d' in shader '%s'" | renderer error: stops the level or the game (renderer/tr_shade.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade.2 | "RB_EndSurface() - SHADER_MAX_INDEXES hit" | renderer error: stops the level or the game (renderer/tr_shade.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade.3 | "RB_EndSurface() - SHADER_MAX_VERTEXES hit" | renderer error: stops the level or the game (renderer/tr_shade.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade_calc.1 | "TableForFunc called with invalid function '%d' in shader '%s'" | renderer error: stops the level or the game (renderer/tr_shade_calc.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade_calc.2 | "Autosprite shader %s had odd vertex count" | renderer print (renderer/tr_shade_calc.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade_calc.3 | "Autosprite shader %s had odd index count" | renderer print (renderer/tr_shade_calc.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade_calc.4 | "Autosprite2 shader %s had odd vertex count" | renderer print (renderer/tr_shade_calc.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shade_calc.5 | "Autosprite2 shader %s had odd index count" | renderer print (renderer/tr_shade_calc.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.1 | "WARNING: R_RemapShader: shader %s not found" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.2 | "WARNING: R_RemapShader: new shader %s not found" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.3 | "WARNING: missing parenthesis in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.4 | "WARNING: missing vector element in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.5 | "WARNING: invalid alphaFunc name '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.6 | "WARNING: unknown blend mode '%s' in shader '%s', substituting GL_ONE" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.7 | "WARNING: invalid genfunc name '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.8 | "WARNING: missing waveform parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.9 | "ERROR: too many tcMod stages in shader '%s'" | renderer error: stops the level or the game (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.10 | "WARNING: missing tcMod turb parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.11 | "WARNING: missing tcMod turb in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.12 | "WARNING: missing scale parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.13 | "WARNING: missing scale scroll parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.14 | "WARNING: missing stretch parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.15 | "WARNING: missing transform parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.16 | "WARNING: missing tcMod rotate parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.17 | "WARNING: unknown tcMod '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.18 | "WARNING: no matching '}' found" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.19 | "WARNING: missing parameter for 'map' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.20 | "WARNING: R_FindImageFile could not find '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.21 | "WARNING: missing parameter for 'clampmap' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.22 | "WARNING: missing parameter for 'animMmap' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.23 | "WARNING: missing parameter for 'videoMmap' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.24 | "WARNING: missing parameter for 'alphaFunc' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.25 | "WARNING: missing parameter for 'depthfunc' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.26 | "WARNING: unknown depthfunc '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.27 | "WARNING: missing parm for fog in shader '%s'" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.28 | "WARNING: missing parm for blendFunc in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.29 | "WARNING: missing parameters for rgbGen in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.30 | "WARNING: unknown rgbGen parameter '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.31 | "WARNING: missing parameters for alphaGen in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.32 | "WARNING: missing range parameter for alphaGen portal in shader '%s', defaulting to 256" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.33 | "WARNING: unknown alphaGen parameter '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.34 | "WARNING: missing texgen parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.35 | "WARNING: unknown texgen parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.36 | "WARNING: unknown parameter '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.37 | "WARNING: missing deform parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.38 | "WARNING: MAX_SHADER_DEFORMS in '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.39 | "WARNING: missing deformVertexes bulge parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.40 | "WARNING: missing deformVertexes parm in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.41 | "WARNING: illegal div value of 0 in deformVertexes command for shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.42 | "WARNING: unknown deformVertexes subtype '%s' found in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.43 | "WARNING: 'skyParms' missing parameter in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.44 | "WARNING: missing sort parameter in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.45 | "WARNING: expecting '{', found '%s' instead in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.46 | "WARNING: no concluding '}' in shader %s" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.47 | "WARNING: missing parm for 'fogParms' keyword in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.48 | "WARNING: missing density value for sky fog" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.49 | "WARNING: last value for skyfogvars is 'density' which needs to be 0.0-1.0" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.50 | "WARNING: missing shader name for 'sunshader'" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.51 | "WARNING: missing value for 'lightgrid ambient multiplier'" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.52 | "WARNING: missing value for 'lightgrid directional multiplier'" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.53 | "WARNING: missing density/distance value for water fog" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.54 | "WARNING: missing density value for the fog" | renderer print (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.55 | "WARNING: missing cull parms in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.56 | "WARNING: invalid cull parm '%s' in shader '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.57 | "WARNING: unknown general shader parameter '%s' in '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.58 | "WARNING: GeneratePermanentShader - MAX_SHADERS hit" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.59 | "Shader %s has a stage with no image" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.60 | "WARNING: shader '%s' has VERTEX forced lightmap!" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.61 | "WARNING: shader '%s' has lightmap but no lightmap stage!" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.62 | "*SHADER* %s" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.63 | "Couldn't find image for shader %s" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.64 | "Shader name exceeds MAX_QPATH" | console print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.65 | "R_GetShaderByHandle: out of range hShader '%d'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.66 | "-----------------------" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.67 | "%i" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.68 | "L" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.69 | "MT(a)" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.70 | "MT(m)" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.71 | "MT(d)" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.72 | "E" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.73 | "gen" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.74 | "sky" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.75 | "lmmt" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.76 | "vlt" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.77 | ": %s (DEFAULTED)" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.78 | ": %s" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.79 | "%i total shaders" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.80 | "MAX_SHADER_STRING_POINTERS exceeded, too many shaders" | renderer error: stops the level or the game (renderer/tr_shader.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.81 | "WARNING: no shader files found" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.82 | "...loading '%s'" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.83 | "Couldn't load %s" | renderer error: stops the level or the game (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_shader.84 | "Initializing Shaders" | renderer print (renderer/tr_shader.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_sky.1 | "ClipSkyPolygon: MAX_CLIP_VERTS" | renderer error: stops the level or the game (renderer/tr_sky.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_sky.2 | "SHADER_MAX_VERTEXES hit in FillCloudySkySide()" | renderer error: stops the level or the game (renderer/tr_sky.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_surface.1 | "RB_CheckOverflow: verts > MAX (%d > %d)" | renderer error: stops the level or the game (renderer/tr_surface.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_surface.2 | "RB_CheckOverflow: indices > MAX (%d > %d)" | renderer error: stops the level or the game (renderer/tr_surface.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_surface.3 | "Bad surface tesselated." | renderer print (renderer/tr_surface.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_world.1 | "R_PointInLeaf: bad model" | renderer error: stops the level or the game (renderer/tr_world.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_world.2 | "cluster:%i  area:%i" | renderer print (renderer/tr_world.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.1 | "Cbuf_AddText: overflow" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.2 | "Cbuf_InsertText overflowed" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.3 | "Cbuf_ExecuteText: bad exec_when" | error: stops the level or the game (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.4 | "exec <filename> : execute a script file" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.5 | "couldn't exec %s" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.6 | "execing %s" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.7 | "vstr <variablename> : execute a variable command" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cmd.8 | "Cmd_AddCommand: %s already defined" | console print (qcommon/cmd.c) | engine | done | engine/console/console_more.cpp (verify: matched by name) |
| msg.cmd.9 | "%i commands" | console print (qcommon/cmd.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.1 | "logfile opened on %s" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.2 | "recursive error after: %s" | fatal error: quits (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.3 | "********************ERROR: %s********************" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.4 | "Server didn't have CD" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.5 | "MISSING VALUE" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.6 | SP: "Z_TagMalloc: out of tagged allocation space" | error: stops the level or the game (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.7 | "%8i bytes total hunk" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.8 | "%8i bytes total zone" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.9 | "%8i low mark" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.10 | "%8i low permanent" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.11 | "%8i low temp" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.12 | "%8i low tempHighwater" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.13 | "%8i high mark" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.14 | "%8i high permanent" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.15 | "%8i high temp" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.16 | "%8i high tempHighwater" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.17 | "%8i total hunk in use" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.18 | "%8i unused highwater" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.19 | "Com_TouchMemory: %i msec" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.20 | "Hunk initialization failed. File system load stack not zero" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.21 | "Hunk data failed to allocate %i megs" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.22 | "Hunk_Clear: reset the hunk ok" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.23 | "Hunk_Alloc: Hunk memory system not initialized" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.24 | "Hunk_Alloc failed on %i" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.25 | "Hunk_AllocateTempMemory: failed on %i" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.26 | "Hunk_FreeTempMemory: bad magic" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.27 | "Hunk_FreeTempMemory: not the final block" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.28 | "hunk trashed" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.29 | "Journaling events" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.30 | "Replaying journaled events" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.31 | "Couldn't open journal files" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.32 | "Error reading from journal file" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.33 | "Error writing to journal file" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.34 | "WARNING: Com_PushEvent overflow" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.35 | "SV_PacketEvent time: %i" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.36 | "Com_EventLoop: bad event type %i" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.37 | "Com_EventLoop: oversize packet" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.38 | "Testing drop error" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.39 | "Testing fatal error" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.40 | "freeze <seconds>" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.41 | "Couldn't write %s." | console print (qcommon/common.c) | engine | done | engine/console/view.cpp (verify: matched by name) |
| msg.common.42 | "Found high quality video and CPU" | console print (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.43 | "Found high quality video and low quality CPU" | console print (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.44 | "Found low quality video and high quality CPU" | console print (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.45 | "Found low quality video and low quality CPU" | console print (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.46 | SP: "Found minimum memory requirement" | console print (qcommon/common.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.47 | "%s %s %s" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.48 | "Error during initialization" | fatal error: quits (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.49 | "--- Common Initialization Complete ---" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.50 | "Usage: writeconfig <filename>" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.51 | "Writing %s." | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.52 | "Hitch warning: %i msec frame time" | console print (qcommon/common.c) | engine | done | engine/server/pace.cpp (verify: matched by name) |
| msg.common.53 | "frame:%i all:%3i sv:%3i ev:%3i cl:%3i gm:%3i rf:%3i bk:%3i" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.54 | "%4i traces  (%ib %ip) %4i points" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.1 | "null name in generateHashValue" | error: stops the level or the game (qcommon/cvar.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.2 | "Cvar_Get: NULL parameter" | error: stops the level or the game (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.3 | "invalid cvar name string: %s" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.4 | "invalid cvar value string: %s" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.5 | "Warning: cvar \"%s\" given initial values: \"%s\" and \"%s\"" | developer print (shown with developer 1) (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.6 | "MAX_CVARS" | error: stops the level or the game (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.7 | "Cvar_Set2: %s %s" | developer print (shown with developer 1) (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.8 | "%s is read only." | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.9 | "%s is write protected." | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.10 | "%s will be changed upon restarting." | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.11 | "%s is cheat protected." | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.12 | "\"%s\" is:\"%s" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.13 | "latched: \"%s\"" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.14 | "usage: toggle <variable>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.15 | "usage: set <variable> <value>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.16 | "usage: setu <variable> <value>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.17 | "usage: sets <variable> <value>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.18 | "usage: seta <variable> <value>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.19 | "usage: reset <variable>" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.20 | "S" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.21 | "U" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.22 | "R" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.23 | "I" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.24 | "A" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.25 | "L" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.26 | "C" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.27 | "%s \"%s\"" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.28 | "%i total cvars" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.29 | "%i cvar indexes" | console print (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.30 | "Cvar_Update: handle out of range" | error: stops the level or the game (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.31 | "Cvar_Update: src %s length %d exceeds MAX_CVAR_VALUE_STRING" | error: stops the level or the game (qcommon/cvar.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.1 | "FS_HandleForFile: none free" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.2 | "FS_FileForHandle: out of reange" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.3 | "FS_FileForHandle: can't get FILE on zip file" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.4 | "FS_FileForHandle: NULL" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.5 | "WARNING: refusing to create relative path \"%s\"" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.6 | "Ignoring journal files" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.7 | "Short read in FS_Copyfiles()" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.8 | "Short write in FS_Copyfiles()" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.9 | "Filesystem call made without initialization" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.10 | "FS_SV_FOpenFileWrite: %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.11 | "writing to: %s" | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.12 | "FS_SV_FOpenFileRead (fs_homepath): %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.13 | "FS_SV_FOpenFileRead (fs_basepath): %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.14 | "FS_SV_FOpenFileRead (fs_cdpath) : %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.15 | "FS_SV_Rename: %s --> %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.16 | "FS_Rename: %s --> %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.17 | "FS_FOpenFileWrite: %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.18 | "FS_FOpenFileAppend: %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.19 | SP: "FS_FileCompare: %s does not exist" | error: stops the level or the game (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.20 | SP: "Short read in FS_FileCompare()" | error: stops the level or the game (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.21 | "FS_FOpenFileRead: NULL 'filename' parameter passed" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.22 | "Couldn't reopen %s" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.23 | "FS_FOpenFileRead: %s (found in '%s')" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.24 | "FS_FOpenFileRead: %s (found in '%s/%s')" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.25 | "Can't find %s" | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.26 | "FS_Read: 0 bytes read" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.27 | "FS_Read: -1 bytes read" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.28 | "FS_Write: 0 bytes written" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.29 | "FS_Write: -1 bytes written" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.30 | "ZIP FILE FSEEK NOT YET IMPLEMENTED" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.31 | "Bad origin in FS_Seek" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.32 | "FS_ReadFile with empty name" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.33 | "Loading %s from journal file." | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.34 | "Read from journalDataFile failed" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.35 | "Writing zero for %s to journal file." | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.36 | "Writing len for %s to journal file." | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.37 | "Writing %s to journal file." | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.38 | "FS_FreeFile( NULL )" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.39 | "FS_WriteFile: NULL parameter" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.40 | "Failed to open %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.41 | "usage: dir <directory> [extension]" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.42 | "Directory of %s %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.43 | "---------------" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.44 | "usage: fdir <filter>" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.45 | "example: fdir *q3dm*.bsp" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.46 | "%d files listed" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.47 | "Current search path:" | console print (qcommon/files.c) | engine | done | engine/vfs/search_commands.cpp (verify: matched by name) |
| msg.files.48 | "%s (%i files)" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.49 | "not on the pure list" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.50 | "on the pure list" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.51 | "%s/%s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.52 | "handle %i: %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.53 | "Usage: touchFile <file>" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.54 | "Need paks: %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.55 | "----- FS_Startup -----" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.56 | "%d files in pk3 files" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.57 | "Running in restricted demo mode." | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.58 | "Connected to a pure server." | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.59 | "Couldn't load default.cfg" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.60 | "Invalid game folder" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.61 | "FSH_FOpenFile: bad mode" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.huffman.1 | SP: "Illegal tree!" | error: stops the level or the game (qcommon/huffman.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.1 | "MSG_WriteBits: bad bits %i" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.2 | "can't read %d bits" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.3 | "MSG_WriteChar: range error" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.4 | "MSG_WriteByte: range error" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.5 | "MSG_WriteShort: range error" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.6 | "MSG_WriteString: MAX_STRING_CHARS" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.7 | "MSG_WriteString: BIG_INFO_STRING" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.8 | SP: "FIND_NEW_CHANGE_VECTORS not defined." | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.9 | SP: "%i%% of vectors compressed" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.10 | SP: "{ 0, {" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.11 | SP: "0x%x%x" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.12 | SP: "," | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.13 | SP: "} }, // %i uses in test" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.14 | "W\|%3i: #%-3i remove" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.15 | "MSG_WriteDeltaEntity: Bad entity number: %i" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.16 | SP: "numFields > 8 * CHANGE_VECTOR_BYTES" | error: stops the level or the game (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.17 | SP: "W\|%3i: #%-3i" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.18 | SP: "<uc>" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.19 | SP: "<%2i>" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.20 | "%s:%i" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.21 | "%s:%f" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.22 | "(%i bits)" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.23 | "Bad delta entity number: %i" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.24 | "%3i: #%-3i remove" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.25 | "%3i: #%-3i" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.26 | "W\|%3i: playerstate" | console print (qcommon/msg.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.27 | "%3i: playerstate" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.28 | "msg_hData {" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.29 | "%d,			// %d" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.30 | "};" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.1 | SP: "MAX_PACKETLEN" | error: stops the level or the game (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.2 | "%s send %4i : s=%i fragment=%i,%i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.3 | "Netchan_Transmit: length = %i" | error: stops the level or the game (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.4 | "%s send %4i : s=%i ack=%i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.5 | "%s recv %4i : s=%i fragment=%i,%i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.6 | "%s recv %4i : s=%i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.7 | "%s:Out of order packet %i at %i" | console print (qcommon/net_chan.c) | engine | done | games/shooters_edge/classic/protocol/channel.cpp (verify: matched by name) |
| msg.net_chan.8 | "%s:Dropped %i packets at %i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.9 | "%s:Dropped a message fragment" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.10 | "%s:illegal fragment length" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.11 | "%s:fragmentLength %i > msg->maxsize" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.12 | "NET_CompareBaseAdr: bad address type" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.13 | "NET_CompareAdr: bad address type" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.net_chan.14 | "send packet %4i" | console print (qcommon/net_chan.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.1 | "Couldn't load symbol file: %s" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.2 | "WARNING: incomplete line at end of file" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.3 | "%i symbols parsed from %s" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.4 | "VM_Restart()" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.5 | "Loading vm file %s." | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.6 | "VM_Restart failed." | error: stops the level or the game (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.7 | "%s has bad header" | error: stops the level or the game (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.8 | "VM_Create: bad parms" | error: stops the level or the game (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.9 | "VM_Create: no free vm_t" | error: stops the level or the game (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.10 | "Failed to load dll, looking for qvm." | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.11 | "Failed." | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.12 | "%s loaded in %d bytes on the hunk" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.13 | "VM_Call with NULL vm" | error: stops the level or the game (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.14 | "VM_Call( %i )" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.15 | "%2i%% %9i %s" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.16 | "%9.0f total" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.17 | "Registered virtual machines:" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.18 | "%s :" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.19 | "native" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.20 | "compiled on load" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.21 | "interpreted" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.22 | "code length : %7i" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.23 | "table length: %7i" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.vm.24 | "data length : %7i" | console print (qcommon/vm.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_input.7 | MP: "WARNING: unsent fragments (not supposed to happen!)" | console print (client/cl_input.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.83 | MP: "You must set 'rconpassword' before" | console print (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.84 | MP: "CL_CheckForResend: bad cls.state" | error: stops the level or the game (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.85 | MP: "challenge: %d" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.86 | MP: "Resolving AutoUpdate Server..." | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.87 | MP: "Couldn't resolve first address, trying default..." | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.88 | MP: "Failed to resolve any Auto-update servers." | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.89 | MP: "%i.%i.%i.%i:%i" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.90 | MP: "Connecting to auto-update server..." | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.91 | MP: "%s resolved to %i.%i.%i.%i:%i" | developer print (shown with developer 1) (client/cl_main.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.92 | MP: "usage: SaveNewTranslations <filename>" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.93 | MP: "Different game info packet: %s" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.94 | MP: "CL_UpdateInfoPacket:  Auto-Updater has bad address" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.95 | MP: "Auto-Updater resolved to %i.%i.%i.%i:%i" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.96 | MP: "CL_UpdateInfoPacket:  Received packet from %i.%i.%i.%i:%i" | developer print (shown with developer 1) (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.97 | MP: "Missing translation: \'%s\'" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.98 | MP: "Saved translation table.Total = %i, Translated = %i, Untranslated = %i, aveblen = %2.2f, maxblen = %i" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.99 | MP: "%i Loading: \"%s\"" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_main.100 | MP: "Loaded %i translation strings from %s" | console print (client/cl_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.20 | MP: "%3i:%s" | console print (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.21 | MP: "Entities in packet: %i" | console print (client/cl_parse.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.22 | MP: "Delta frame too old." | developer print (shown with developer 1) (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.23 | MP: "Delta parseEntitiesNum too old." | developer print (shown with developer 1) (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.24 | MP: "CL_ParseSnapshot: Invalid size %d for areamask." | error: stops the level or the game (client/cl_parse.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.25 | MP: "CL_ParseDownload: Invalid size %d for download chunk." | error: stops the level or the game (client/cl_parse.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cl_parse.26 | MP: "CL_ParseServerMessage: Illegible server message %d" | error: stops the level or the game (client/cl_parse.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.54 | MP: "Sound name exceeds MAX_QPATH" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.55 | MP: "S_StartSound: handle %i out of range" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.56 | MP: "S_StartLocalSound: handle %i out of range" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.57 | MP: "S_RawSamples: resetting minimum: %i < %i" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.58 | MP: "S_RawSamples: overflowed %i > %i" | developer print (shown with developer 1) (client/snd_dma.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.59 | MP: "%i %i %s" | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.snd_dma.60 | MP: "S_StartBackgroundTrack( %s, %s )..." | developer print (shown with developer 1) (client/snd_dma.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_image.60 | MP: "ResampleTexture: max width" | renderer error: stops the level or the game (renderer/tr_image.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_main.10 | MP: "density fog - den: %0.4f  calc zFar: %0.1f  fog zFar: %0.1f" | renderer print (renderer/tr_main.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.tr_model.33 | MP: "FIXME: unexpected R_CacheModelFree call (r_cache 0)" | console print (renderer/tr_model.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.55 | MP: "Z_Free: NULL pointer" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.56 | MP: "Z_Free: freed a pointer without ZONEID" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.57 | MP: "Z_Free: freed a freed pointer" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.58 | MP: "Z_Free: memory block wrote past end" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.59 | MP: "Z_TagMalloc: tried to use a 0 tag" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.60 | MP: "Z_Malloc: failed on allocation of %i bytes from the %s zone" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.61 | MP: "Z_CheckHeap: block size does not touch the next block" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.62 | MP: "Z_CheckHeap: next block doesn't have proper back link" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.63 | MP: "Z_CheckHeap: two consecutive free blocks" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.64 | MP: "block:%p    size:%7i    tag:%3i" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.65 | MP: "ERROR: block size does not touch the next block" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.66 | MP: "ERROR: next block doesn't have proper back link" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.67 | MP: "ERROR: two consecutive free blocks" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.68 | MP: "%8i bytes in %i zone blocks" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.69 | MP: "%8i bytes in dynamic botlib" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.70 | MP: "%8i bytes in dynamic renderer" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.71 | MP: "%8i bytes in dynamic other" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.72 | MP: "%8i bytes in small Zone memory" | console print (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.73 | MP: "Small zone data failed to allocate %1.1f megs" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.common.74 | MP: "Zone data failed to allocate %i megs" | error: stops the level or the game (qcommon/common.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.cvar.32 | MP: "Using %s instead of %s" | console print (qcommon/cvar.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.62 | MP: "copy %s to %s" | console print (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.63 | MP: "SYS_DLLNAME_QAGAME + %d: '%s'" | console print (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.64 | MP: "SYS_DLLNAME_CGAME + %d: '%s'" | console print (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.65 | MP: "SYS_DLLNAME_UI + %d: '%s'" | console print (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.66 | MP: "Corrupted pak0.pk3: %u" | error: stops the level or the game (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.67 | MP: "FS_RandChecksumFeed: %s" | console print (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.68 | MP: "FS search reorder is required" | developer print (shown with developer 1) (qcommon/files.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.files.69 | MP: "Couldn't load default.cfg - I am missing essential files - verify your installation?" | error: stops the level or the game (qcommon/files.c) | game | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.31 | MP: "MSG_Copy: can't copy into a smaller msg_t buffer" | error: stops the level or the game (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |
| msg.msg.32 | MP: "%d used %d" | console print (qcommon/msg.c) | engine | not-taken | our own words (the player-text rule); what happens then is held by its area's rows |

## Cinematics and demos


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| demo.file | demos/<name>.dm_49 (SP), .dm_60 (MP) | A demo file is named for the protocol: SP 49, MP 60 (the MP pre-release demo build used 50) | game | done | games/shooters_edge/games/rtcw/client/rtcw_demo.hpp (both releases over the kit's reader; three of the original's recordings read whole, tests/rtcw_demo_test.cpp); the extension is games/rtcw/defs/rtcw_release.hpp rtcw_demo_extension |
| demo.blocks | demo block layout | Each block: server message sequence, length, the message bytes; -1 -1 ends the file | engine | done | kits/gen3/demo_file.hpp (verify: matched by name) |
| demo.autoname | record with no name | Picks the first free demoNNNN | engine | done | games/shooters_edge/client/listen/listen_record.cpp (verify: matched by name) |
| demo.gamestate | record writes the game state first | A recording starts with the current config strings and baselines so it plays from the start | engine | done | kits/gen3/demo_file.hpp (verify: matched by name) |
| demo.notconnected | record refused when not connected or when playing a demo | "You must be in a level to record." style refusals (see the prints table) | engine | done | games/shooters_edge/client/listen/listen_record.cpp (verify: matched by name) |
| demo.play | demo <name> | Plays a demo; the extension may be left off; the client acts as if connected | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| demo.timedemo | timedemo 1 | Plays as fast as frames draw and prints frames, seconds and fps at the end | engine | done | engine/replay/timedemo.cpp (verify: matched by name) |
| demo.freeze | cl_freezeDemo | Holds a playing demo on its frame | engine | done | the window's own, by the shared spelling (`games/shooters_edge/classic/gen3_spellings`) |
| demo.avidemo | cl_avidemo N / cl_forceavidemo | Writes a screenshot every 1/N s of game time for making a video | engine | not-taken | our design: a demo is exported as a video from the command line |
| demo.wavrecord | MP: cl_wavefilerecord | While recording a demo, also writes the sound mix to a wave file beside it | game | not-taken | our design: a demo is exported with its sound from the command line |
| demo.end | demo end | At the end of a demo the client disconnects (or quits after a timedemo with a shutdown) | engine | done | games/shooters_edge/client/demos/demo_playback.cpp (verify: matched by name) |
| cin.roq | RoQ playback | Plays .roq video from video/ with its sound track | engine | done | kits/gen3/roq.hpp (verify: matched by name) |
| cin.cmd | cinematic <file> [1\|2\|3] | Full-screen cinematic; 1 holds the last frame, 2 loops, 3 letterboxes; demoend.roq and end.roq always hold | engine | done | games/shooters_edge/client/content/game_folder.cpp |
| cin.letterbox | cinematic option 3: letterbox | Draws the cinematic in a letterbox band (this game's addition) | game | not-taken | an option of the console word alone: no script, page or program of either release asks for it; the campaign's scenes have their bands (games/rtcw/client/rtcw_game_screen.cpp) |
| cin.state | client state cinematic | While a full-screen cinematic plays the client is in its own state and a key stops it | engine | done | kits/gen3/films.hpp (verify: matched by name) |
| cin.intro | intro cinematic wolfintro.RoQ | SP: runs "cinematic wolfintro.RoQ 3" at start until com_introplayed; MP: queues it as nextmap | game | done | played at start from the packs' own name (`games/shooters_edge/classic/content/load_order.cpp`, `client/content/install_configs.cpp`) |
| cin.ingame | r_inGameVideo / videoMap | Cinematics on world surfaces through a shader stage | engine | done | kits/gen3/films.hpp (verify: matched by name) |
| cin.shader | cgame/ui cinematics | The modules open, run, draw and stop cinematics by handle (menus' backgrounds) | engine | done | kits/gen3/films.hpp (verify: matched by name) |
| cin.hq | r_highQualityVideo | Full-quality cinematic drawing | game | not-taken | our design: a film is always drawn whole |
| cin.sound | cinematic sound | The RoQ sound chunks feed the streaming sound channel; sounds are faded up for the film | engine | done | kits/gen3/roq.hpp (verify: matched by name) |
| cin.camera | SP: scripted cameras (camera mode) | SP: the client plays scripted camera paths with the player hidden; keys send cameraInterrupt | game | done | games/shooters_edge/games/rtcw/client/rtcw_window_pages.cpp:skips_scene |
