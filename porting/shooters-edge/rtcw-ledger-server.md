# Return to Castle Wolfenstein ledger: the server and the common layer

Reference: repository niclaslindstedt/rtcw, commit e75dabe3d20bc8e9f4fb0093dda381aefa3087a6 (RTCW-SP/ = id-Software/RTCW-SP 70951bc, single player 1.41; RTCW-MP/ = id-Software/RTCW-MP 937b209, multiplayer 1.41b). The SDL port's additions are left out.

Half read: the server (src/server/ of both releases: settings, console commands, the handshake and its refusals, snapshots and what an entity is sent to whom, the remote console, the bot interface as seen, downloads, masters, the authorize and update servers), the common layer (src/qcommon/: protocol numbers, server and client message operations, the delta-coded entity, player and command records, the channel, connectionless words, the common settings and commands, the pack files and pure servers, the collision model's contents and surface flags, the map format) and the engine half of src/botlib/ as visible settings and files.

Ours judged against barotaliga/ge origin/main 6800740. SP: marks a thing only the single player release has, MP: only the multiplayer release. Defaults are given as SP / MP where they differ. "in q3 module: lift to kit" means Quake III Arena's module (games/shooters_edge/games/q3/) has it and kits/gen3/ does not.


## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-19, against main `6800740`: 391 (169 at rank 1, 97 at rank 2, 125 at rank 3). Read with the five-way split of this game's ledger (client, client game and menus, single player rules, multiplayer rules, server); a `game` row is the module's (`games/shooters_edge/games/rtcw/`), an `engine` row the generation kit's (`kits/gen3/`).

## Settings (cvars): server, common, bots


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.sv_hostname | sv_hostname "noname" / "WolfHost", archive+serverinfo | the server's name in browsers and the status answer | engine | done | engine/server/server_cvars.cpp; the default is the game's to give |
| cvar.sv_maxclients | sv_maxclients 8 / 20 (16 on Mac), serverinfo+latch | player seats; SP forces 64 seats (enough for the AI casts) when the game type is single player, and spmap latches 32 | engine | done | engine/server/listen_console.cpp, engine/server/server.cpp; the SP forcing to 64 for casts is the game's |
| cvar.sv_maxrate | sv_maxRate 0, archive+serverinfo | caps every client's rate; a value under 1000 is raised to 1000 | engine | done | engine/net/net_cvars.cpp sv_maxrate (names are read whatever their case) |
| cvar.sv_minping | sv_minPing 0, archive+serverinfo | a connect whose challenge round trip is lower is refused (never a LAN client) | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_maxping | sv_maxPing 0, archive+serverinfo | a connect whose challenge round trip is higher is refused (never a LAN client) | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_floodprotect | sv_floodProtect 1, archive+serverinfo | an active client's game commands limited to one a second | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_allowanonymous | sv_allowAnonymous 0, serverinfo | told to the authorize server: whether players without a CD key may join; also in the info answer | game | not-taken | our design: no CD key authorization (accounts, docs/accounts.md) |
| cvar.sv_privateclients | sv_privateClients 0, serverinfo | the first N seats are kept for clients that give sv_privatePassword; browsers count seats without them | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_privatepassword | sv_privatePassword "", temp | the password that opens the private seats | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.rconpassword | rconPassword "", temp | the remote console's password; empty: no remote console | engine | done | a spelling of rcon_password on the server too: `games/rtcw/net/rtcw_server_game.cpp`; tests/rtcw_match_dedicated_test.cpp |
| cvar.sv_fps | sv_fps 20 (MP update server 60), temp | server frames a second; under 1 is set back to 10 | engine | done | engine/net/net_cvars.cpp |
| cvar.sv_timeout | sv_timeout 120 / 240, temp | seconds of silence before a client is dropped "timed out" | engine | done | engine/server/server_cvars.cpp; the default is the game's |
| cvar.sv_zombietime | sv_zombietime 2, temp | seconds a dropped client's seat is held before it is free | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_reconnectlimit | sv_reconnectlimit 3 | seconds that must pass before the same address may connect again | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_allowdownload | sv_allowDownload 1 (MP archive) | lets clients fetch missing packs from the server | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_dl_maxrate | MP: sv_dl_maxRate 42000 (update server 60000), archive | the rate cap used while a client is downloading, in place of sv_maxRate; its snapshots ignore snaps pacing then | engine | done | `kits/gen3/server_settings.hpp` `sv_download_maxrate`, `sv_dl_maxrate` its other spelling; tests/gen3_server_settings_test.cpp |
| cvar.sv_master1 | sv_master1 "master.gmistudios.com" / "wolfmaster.idsoftware.com" | the first master server heartbeats go to | engine | not-taken | our design: our own masters (games/shooters_edge/classic/protocol/masters.cpp); the id and GMI hosts are gone |
| cvar.sv_master2_5 | sv_master2 .. sv_master5 "", archive | further master servers; MP clears one whose name will not resolve | engine | done | `kits/gen3/server_settings.hpp`, looked up and told by `kits/gen3/masters.hpp`, which says one not found and keeps its name; tests/gen3_server_desk_test.cpp |
| cvar.sv_keywords | sv_keywords "", serverinfo | words for browsers; "demo" is put in front when fs_restrict is on | engine | done | `kits/gen3/server_settings.hpp`; the demo's word is left out, no restricted build is served |
| cvar.protocol | protocol 49 / 60, rom+serverinfo | the protocol number this server speaks | game | done | kits/gen3/serve and games/rtcw/net/rtcw_serve: no setting, told in the server info |
| cvar.mapname | mapname "nomap", rom+serverinfo | the running map's name | engine | done | told in the server info: `kits/gen3/serve_impl.hpp` (`mapname`); tests/shooters_edge_q3_serve_test.cpp |
| cvar.nextmap | nextmap "", temp | the line run when a map ends; set to "map_restart 0" at each spawn | engine | done | games/rtcw/net/rtcw_match_dedicated: held by the server, run as a match ends; the rotation is sv_maprotation |
| cvar.sv_cheats | sv_cheats 0 / 1, rom+systeminfo | cheats allowed; set by the map command: 1 after devmap or spdevmap, 0 after map or spmap | engine | done | engine/console/cvar.cpp |
| cvar.sv_serverid | sv_serverid 0, rom+systeminfo | the id of this run of the level, sent in the system info; changes at every spawn and restart | engine | done | told in the system info: `kits/gen3/serve_impl.hpp` (`sv_serverid`); tests/shooters_edge_q3_serve_test.cpp |
| cvar.sv_pure | sv_pure 0 / 1, systeminfo | pure server: clients must play only out of the server's packs | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_paks | sv_paks "", rom+systeminfo | checksums of every pack the server has, when pure | engine | done | kits/gen3/packs.cpp |
| cvar.sv_paknames | sv_pakNames "", rom+systeminfo | names of every pack the server has, when pure | engine | done | kits/gen3/packs.cpp |
| cvar.sv_referencedpaks | sv_referencedPaks "", rom+systeminfo | checksums of the packs this level reads from | engine | done | kits/gen3/packs.cpp |
| cvar.sv_referencedpaknames | sv_referencedPakNames "", rom+systeminfo | names of the packs this level reads from (what a client downloads) | engine | done | kits/gen3/packs.cpp |
| cvar.sv_showloss | sv_showloss 0 | prints a client's lost packets | engine | not-taken | our design: nothing reads it in the reference either; ours: `showdrop` |
| cvar.sv_padpackets | sv_padPackets 0 | pads every snapshot with that many do-nothing bytes, to test rates | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_killserver | sv_killserver 0 | set by the menus: the next frame shuts the server down ("Server was killed.") and clears it | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_mapchecksum | sv_mapChecksum "", rom | the map's collision checksum, set at spawn | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_lanforcerate | MP: sv_lanForceRate 1, archive | a LAN client gets rate 99999 and a snapshot every frame; 0 holds LAN clients to their own rate | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_onlyvisibleclients | MP: sv_onlyVisibleClients 0 | sent as a second number after the challenge; the client then counts only visible players | game | missing | rank 3: RTCW's extra challenge word; the kit's offer hook could carry it (kits/gen3/server_end.hpp) |
| cvar.sv_showaveragebps | MP: sv_showAverageBPS 0 | prints the snapshot bytes a second, per client, peak and the compression ratio over a 10-frame window | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals; ours: `status` and the packet prints (`showpackets`) |
| cvar.sv_serverrestarting | MP: sv_serverRestarting, set 1 during a spawn or map_restart, then 0 | lets the game tell a restart from a fresh load | game | missing | rank 3:  |
| cvar.dmflags | dmflags 0 (SP serverinfo) | deathmatch flags | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.fraglimit | fraglimit 20 serverinfo / 0 | frag limit | game | missing | rank 3:  |
| cvar.timelimit | timelimit 0, serverinfo | time limit | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated; what is told is what the map set |
| cvar.g_gametype | g_gametype 0 / 5, serverinfo+latch (+userinfo by the map command; SP archive at spawn) | game type; sp-prefixed map commands set single player (2); a plain map out of single player sets free for all; MP map_restart sets 5 or 7 when the map's worldspawn does not allow the asked type | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_gameskill | g_gameskill 1 (2 at spawn, archive) / 3, serverinfo+latch | the skill; in the info answer as gameskill | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_friendlyfire | MP: g_friendlyFire 1, serverinfo+archive | friendly fire; in the info answer as friendlyFire | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_maxlives | MP: g_maxlives 0, archive+latch+serverinfo | lives per player; the info answer says maxlives 1 or 0 | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_noteamswitching | MP: g_noTeamSwitching 0, archive | tournament mode; the info answer says tourney; a reset game state waits for players in place of warmup | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_usertimelimit | MP: g_userTimeLimit 0 | the time limit a player vote set | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_useralliedrespawntime | MP: g_userAlliedRespawnTime 0 | the Allied respawn time a vote set | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_useraxisrespawntime | MP: g_userAxisRespawnTime 0 | the Axis respawn time a vote set | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_altstopwatchmode | MP: g_altStopwatchMode 0, archive | the other stopwatch rule | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_mingameclients | MP: g_minGameClients 8, serverinfo | players needed before a match starts | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_complaintlimit | MP: g_complaintlimit 3, archive | team-kill complaints before a kick | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.gamestate | MP: gamestate -1, wolfinfo+rom | the match phase (initialize, waiting for players, warmup, playing, intermission, reset); map sets initialize | game | done | told as the wolfinfo line by games/rtcw/server/rtcw_match_stage |
| cvar.g_currentround | MP: g_currentRound 0, wolfinfo | the stopwatch round; map sets 0 | game | done | told as the wolfinfo line by games/rtcw/server/rtcw_match_stage |
| cvar.g_nexttimelimit | MP: g_nextTimeLimit 0, wolfinfo | the stopwatch time to beat; map sets 0 | game | done | told as the wolfinfo line by games/rtcw/server/rtcw_match_stage |
| cvar.g_axismaxlives | MP: g_axismaxlives 0 | Axis lives limit (registered for the menus) | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_alliedmaxlives | MP: g_alliedmaxlives 0 | Allied lives limit (registered for the menus) | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_fastres | MP: g_fastres 0, archive | quick revive | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_fastresmsec | MP: g_fastResMsec 1000, archive | the quick revive time | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_voteflags | MP: g_voteFlags 255, archive+serverinfo | which votes are allowed | game | done | games/rtcw/server/rtcw_match_settings, bound by games/rtcw/net/rtcw_match_dedicated |
| cvar.g_antilag | MP: g_antilag 0, archive+serverinfo | lag compensation of shots; copied into the info answer | game | done | `rtcw_match_ways_test` |
| cvar.g_reloading | SP: g_reloading 0, rom | the game is reloading after death or a save; map commands and loadgame are refused while it is set (but for next-map reloads) | game | done | `games/rtcw/net/rtcw_dedicated.cpp`; `rtcw_dedicated_test` |
| cvar.savegame_loading | savegame_loading 0, rom (SP: 1 loading a save, 2 a same-map restart; MP always set 0 by map) | tells the game and client a save is being loaded | game | done | state of the served level, not a setting; `rtcw_dedicated_test`, `rtcw_save_test` |
| cvar.savegame_filename | SP: savegame_filename | the save file being loaded | game | done | state of the served level, not a setting; `rtcw_dedicated_test` |
| cvar.g_episode | SP: g_episode, set 0 by every map command | the campaign episode | game | done | `games/rtcw/net/rtcw_serve.cpp` |
| cvar.g_dowarmup | g_doWarmup, set 0 by sp map commands | warmup on or off; map_restart's delay is skipped when it is off (SP) | game | missing | rank 3:  |
| cvar.fogreset | SP: r_mapFogColor, r_waterFogColor, r_savegameFogColor set "0" by every map command | the level's fog is cleared before a new map | game | missing | rank 3:  |
| cvar.com_expectedhunkusage | com_expectedhunkusage, from hunkusage.dat by map, -1 when unknown | the memory a map is expected to use, for the loading bar | game | missing | rank 3:  |
| cvar.version | version, rom+serverinfo | the engine's build and platform string | engine | done | kits/gen3/serve and games/rtcw/net/rtcw_serve: no setting, told in the server info |
| cvar.com_hunkmegs | com_hunkMegs 72 (least 54) / 56 (least 42), latch+archive | the big memory block's size | engine | not-taken | our design: memory grows as needed; there is no hunk to size |
| cvar.com_zonemegs | MP: com_zoneMegs 16, latch+archive | the small-allocation zone's size | engine | not-taken | our design: no fixed zone |
| cvar.journal | journal 0, init | record (1) or play back (2) every event and file read | engine | not-taken | our design: input logs and recordings (engine/play, docs/replays.md) |
| cvar.dedicated | dedicated 0, latch (dedicated build: 1, MP 2 rom) | 1 a LAN dedicated server, 2 one that reports to masters | engine | missing | rank 3: the dedicated process exists (engine/server, ge_add_server) but no dedicated 1/2 setting |
| cvar.com_maxfps | com_maxfps 85, archive (MP also latch) | frames a second cap | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/client/q3_cvars_names.cpp) |
| cvar.com_blood | com_blood 1, archive | blood on or off | game | done | a setting of the client: `games/rtcw/client/rtcw_cvars_play` |
| cvar.developer | developer 0, temp | extra prints | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.logfile | logfile 0, temp | writes the console to a log file (1 buffered, 2 flushed) | engine | missing | rank 3: engine/play/session_flags.cpp has a logfile flag, not this setting |
| cvar.timescale | timescale 1, cheat+systeminfo | game speed | engine | done | engine/loop/game_speed.hpp |
| cvar.fixedtime | fixedtime 0, cheat | fixed frame time | engine | done | engine/loop/game_speed.hpp |
| cvar.timedemo | timedemo 0, cheat | play a recording as fast as it draws | engine | done | engine/replay/timedemo.cpp |
| cvar.com_showtrace | com_showtrace 0, cheat | prints trace counts | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.com_dropsim | com_dropsim 0, cheat | drops that share of packets on purpose | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals; ours: `net_fakeloss` |
| cvar.viewlog | viewlog 0, cheat | shows the Windows console window | engine | not-taken | our design: Windows-only window |
| cvar.com_speeds | com_speeds 0 | prints time per frame part (all, server, game, client, renderer) | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.com_cameramode | com_cameraMode 0, cheat | camera mode switch | game | missing | rank 3:  |
| cvar.com_buildscript | com_buildScript 0 | touches every asset for build scripts; SP lets map commands run while reloading | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.com_noerrorinterrupt | com_noErrorInterrupt 0 | debugger break on error off | engine | not-taken | our design: debugger hook, not a setting |
| cvar.com_hunkused | com_hunkused 0 | memory used, written for the loading bar | game | missing | rank 3:  |
| cvar.cl_paused | cl_paused 0, rom | the client is paused (a menu); a server with one human client pauses with it | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/client/q3_net_cvars.cpp) |
| cvar.sv_paused | sv_paused 0, rom | the server is paused | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.sv_running | sv_running 0, rom | a server is running | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.cl_running | cl_running 0, rom | a client is running | engine | missing | rank 3:  |
| cvar.com_introplayed | com_introplayed 0, archive | the intro film has played | game | missing | rank 3:  |
| cvar.com_recommendedset | com_recommendedSet 0, archive | recommended graphics were applied | game | missing | rank 3:  |
| cvar.r_highqualityvideo | r_highQualityVideo 1, archive | films drawn at full quality | game | missing | rank 3:  |
| cvar.devdll | MP: devdll 1, rom | developer module loading | engine | not-taken | our design: modules are hosted by the game's module host |
| cvar.vm_game | vm_cgame, vm_game, vm_ui 0, archive | how each module runs; RTCW has native libraries only (MP forces native for the server module) | engine | not-taken | our design: the game's module host decides (docs/porting/rules.md) |
| cvar.cm_noareas | cm_noAreas 0, cheat | traces ignore area portals | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.cm_nocurves | cm_noCurves 0, cheat | traces ignore curved patches | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.cm_playercurveclip | cm_playerCurveClip 1, archive+cheat | player boxes collide with patches | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.cm_debugsize | cm_debugSize 2, with r_debugSurface 0 and r_debugSurfaceUpdate 1 | draws the patch collision near the crosshair | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.fs_game | fs_game "", init+systeminfo | the mod folder over main; clients switch to the server's | engine | not-taken | our design, as every classic game: `--mod` and `sv_mod` pick the mod folder (engine/server/main.cpp) |
| cvar.fs_basepath | fs_basepath (install folder), init | where main/ is | engine | not-taken | our design, as every classic game: the install is named by the server's `--root` and the window's `fs_basedir_` setting (docs/console.md) |
| cvar.fs_homepath | fs_homepath, init | where written files go | engine | not-taken | our design, as every classic game: files are written beside the install (docs/console.md) |
| cvar.fs_basegame | fs_basegame "", init | a second base folder under the mod | engine | not-taken | our design, as every classic game: a mod over a mod is named to `--mod`; `fs_basegame` is which game is loaded |
| cvar.fs_cdpath | fs_cdpath (the CD drive), init | a search path on the CD | engine | not-taken | our design: no CD |
| cvar.fs_copyfiles | fs_copyfiles 0, init | copies files read from the CD path into the base path | engine | not-taken | our design: no CD |
| cvar.fs_debug | fs_debug 0 | prints where every file is found | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.fs_restrict | fs_restrict "", init | demo mode: only the demo folder's pack, loose files only .cfg .menu .game .dat and demos | engine | not-taken | our design: no restricted demo build |
| cvar.net_qport | net_qport (random), init | this client's channel number, sent so a server finds it after a router moves its port | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/client/q3_net_cvars.cpp); kits/gen3/channel.hpp carries the qport |
| cvar.showpackets | showpackets 0, temp | prints every channel packet | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.showdrop | showdrop 0, temp | prints dropped and out-of-order packets | engine | done | `kits/gen3/server_settings.hpp`, the game's own default handed in; tests/gen3_server_settings_test.cpp |
| cvar.net_port | net_port 27960 (from the platform layer) | the server's UDP port; browsers scan four ports from 27960 | engine | done | engine/server/server_cvars.cpp |
| cvar.net_ip | net_ip "localhost" (platform layer) | the address to listen on | engine | done | engine/server/server_cvars.cpp |
| cvar.bot_enable | bot_enable 1 / 0, latch at spawn | bots and the bot library on; SP casts need it and the single player type turns it on | engine | done | `kits/gen3/bot_server.hpp`: no bot is let in from the next map on; tests/rtcw_match_dedicated_test.cpp |
| cvar.bot_developer | bot_developer 0 | bot developer mode | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_debug | bot_debug 0 | draws bot debugging (with the next ones) | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_groundonly | bot_groundonly 1 | debug drawing shows only ground faces of areas | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_reachability | bot_reachability 0 | debug drawing shows every reachability | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_highlightarea | bot_highlightarea 0 | debug drawing highlights an area | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_testhidepos | bot_testhidepos 0 | debug: tests hide spots | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_testroutevispos | SP: bot_testroutevispos 0 | debug: tests the first visible place along a route | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_thinktime | bot_thinktime 100 | milliseconds between bot thinks | engine | done | `kits/gen3/bot_server.hpp`, 50 by default; `rtcw_match_bots.cpp`; tests/rtcw_match_dedicated_test.cpp |
| cvar.bot_reloadcharacters | bot_reloadcharacters 0 | reloads bot characters every time | engine | not-taken | our design: Wolfenstein's bots are ours, and read no character files |
| cvar.bot_testichat | bot_testichat 0 | tests bot opening chats | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_testrchat | bot_testrchat 0 | tests bot reply chats | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cvar.bot_fastchat | bot_fastchat 0 | bots chat often | engine | not-taken | our design: Wolfenstein's bots are ours, and never chat |
| cvar.bot_nochat | bot_nochat 0 | bots never chat | engine | not-taken | our design: Wolfenstein's bots are ours, and never chat |
| cvar.bot_grapple | bot_grapple 0 | bots may use a grapple | engine | not-taken | our design: Wolfenstein's bots are ours, and throw no hook |
| cvar.bot_rocketjump | bot_rocketjump 1 | bots may rocket jump | engine | not-taken | our design: Wolfenstein's bots are ours, and do not blast jump |
| cvar.bot_miniplayers | bot_miniplayers 0 | least players kept in the game with bots | engine | done | `kits/gen3/bot_server.hpp`: the other spelling of `bot_minplayers`, which fills the match; tests/gen3_bot_server_test.cpp |

## Setting flags


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| flag.archive | archive (1) | written to the config file | engine | done | engine/console/cvar.hpp kArchive |
| flag.userinfo | userinfo (2) | sent to the server in the client's info | engine | done | engine/console/cvar.hpp kUserInfo |
| flag.serverinfo | serverinfo (4) | in the server info config string and the status answer | engine | done | engine/console/cvar.hpp kServerInfo |
| flag.systeminfo | systeminfo (8) | copied to every client in the system info config string (up to 8192 characters) | engine | not-taken | our design: the system info is written from what the server holds (`kits/gen3/serve_impl.hpp`, `kits/gen3/packs.hpp`), so no setting carries a flag for it |
| flag.init | init (16) | only settable on the command line | engine | missing | rank 3:  |
| flag.latch | latch (32) | a new value waits for the next map | engine | done | engine/console/cvar.hpp kLatch |
| flag.rom | rom (64) | display only | engine | done | engine/console/cvar.hpp kReadOnly |
| flag.user_created | user created (128) | made by a set command | engine | done | engine/console/cvar.hpp kCreated |
| flag.temp | temp (256) | settable without cheats, never archived | engine | missing | rank 3: not a flag of ours (anything without archive) |
| flag.cheat | cheat (512) | only while sv_cheats is 1 | engine | done | engine/console/cvar.hpp kCheat |
| flag.norestart | norestart (1024) | kept by cvar_restart | engine | missing | rank 3:  |
| flag.wolfinfo | MP: wolfinfo (2048) | a third info string for the match state, sent as config string 36 whenever one changes | game | done | `rtcw_match_stage_test` |

## Console commands: server and common


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cmd.map | map <name> | starts a map (a deathmatch-type game: out of single player the type becomes free for all); "Can't find map maps/<name>.bsp"; cheats off; MP resets gamestate, g_currentRound, g_nextTimeLimit | engine | done | read by `kits/gen3/map_line.hpp`, the change the game's; tests/gen3_server_desk_test.cpp |
| cmd.devmap | devmap <name> | as map, cheats on, bots killed | engine | done | read by `kits/gen3/map_line.hpp`, the change the game's; tests/gen3_server_desk_test.cpp |
| cmd.spmap | spmap <name> | starts a map as single player: type 2, warmup off, 32 seats latched, cheats off; SP accepts a save name (.svg) and loads it (copies it to save/current.svg first) | game | done | `rtcw_dedicated_test` |
| cmd.spdevmap | spdevmap <name> | as spmap with cheats on | game | done | `rtcw_dedicated_test` |
| cmd.map_restart | map_restart [delay] [MP: new phase] | restarts the level without a new game state; delay in seconds (SP default 0 in single player, else 5; set in the warmup config string); a changed sv_maxclients (SP also g_gametype) respawns instead ("variable change -- restarting." / MP "sv_maxclients variable change -- restarting."); SP restores the save's time when a save is loading; MP checks the map allows the game type and moves the match phase | engine | done | `kits/gen3/serve.hpp` (`restart_at`), a setting that waits for a map by `waits_for_map` (`kits/gen3/server_settings.hpp`); tests/shooters_edge_q3_serve_test.cpp |
| cmd.loadgame | loadgame <name> | loads save/<name>.svg: on the same map a restart (savegame_loading 2), else spdevmap or spmap of the save; refused while loading or reloading (SP); "You must specify a savegame to load", "Can't find savegame <file>" | game | done | `rtcw_dedicated_test` |
| cmd.killserver | killserver | shuts the server down | engine | done | `kits/gen3/server_desk.hpp`; ours: everyone is let go and the server stays up on its map; tests/gen3_server_desk_test.cpp |
| cmd.kick | kick <name> | drops a player ("was kicked" / MP "player kicked"); "kick all" drops every remote client, "kick allbots" every bot; "Cannot kick host player"; "Usage: kick <player name>" | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.clientkick | clientkick <slot> | drops a player by seat; "Bad slot number", "Bad client slot", "Client N is not active", "Usage: kicknum <client number>" | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.banuser | banUser <name> | asks the authorize server to ban the player's address ("<name> was banned from coming back") | engine | not-taken | our design: bans are ours (engine/server/bans.cpp), no authorize server |
| cmd.banclient | banClient <slot> | the same by seat | engine | not-taken | our design: engine/server/bans.cpp |
| cmd.status | status | the map and a table: seat, score, ping (CNCT connecting, ZMBI zombie), name, last message age, address, qport, rate | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.serverinfo | serverinfo | prints "Server info settings:" and every serverinfo setting | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.systeminfo | systeminfo | prints "System info settings:" and every systeminfo setting | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.dumpuser | dumpuser <name> | prints a player's info string ("Usage: info <userid>") | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.heartbeat | heartbeat | sends a heartbeat to the masters at once | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.sectorlist | sectorlist | prints how many entities each sector of the entity space holds | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cmd.say | say <text> | dedicated only: chat to all as "console: <text>" | engine | done | `kits/gen3/server_desk.hpp`, in our own words; tests/gen3_server_desk_test.cpp |
| cmd.gamecompletestatus | MP: gameCompleteStatus | sends the match result to the masters | game | not-taken | our design: match reports go to our accounts (docs/accounts.md) |
| cmd.cmdlist | cmdlist | lists commands | engine | done | engine/console/console_builtins.cpp |
| cmd.exec | exec <file> | runs a cfg | engine | done | engine/console/console_builtins.cpp |
| cmd.vstr | vstr <setting> | runs a setting's text | engine | done | kits/gen3/lines.hpp |
| cmd.echo | echo <text> | prints | engine | done | engine/console/console_builtins.cpp |
| cmd.wait | wait | holds the rest of the line a frame | engine | done | engine/console/console_builtins.cpp |
| cmd.set | set / sets / setu / seta | sets a setting; sets marks it serverinfo, setu userinfo, seta archive | engine | done | engine/console/console_builtins.cpp, console_more.cpp |
| cmd.toggle | toggle <setting> | flips 0 and 1 | engine | done | engine/console/script.cpp |
| cmd.reset | reset <setting> | back to its default | engine | done | engine/console/console_builtins.cpp |
| cmd.cvarlist | cvarlist | lists settings with their flags | engine | done | engine/console/console_builtins.cpp |
| cmd.cvar_restart | cvar_restart | every setting back to its default | engine | done | a spelling of resetall: `games/rtcw/net/rtcw_server_game.cpp` |
| cmd.writeconfig | writeconfig <file> | writes the settings and binds | engine | done | engine/console/console_more.cpp |
| cmd.quit | quit | exits | engine | done | engine/server/main_run.cpp |
| cmd.path | path | prints the search path and the server's pure packs | engine | done | with `dir`, `fdir` and `whereis`: `games/shooters_edge/net/gen3_file_words.hpp`; tests/shooters_edge_gen3_file_words_test.cpp |
| cmd.dir | dir <folder> [ending] | lists files | engine | done | games/shooters_edge/classic/content/fs_words.cpp |
| cmd.fdir | fdir <filter> | lists files matching a filter ("example: fdir *q3dm*.bsp") | engine | done | games/shooters_edge/classic/content/fs_words.cpp |
| cmd.touchfile | touchFile <file> | opens a file so its pack counts as used | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| cmd.meminfo | meminfo | memory report | engine | not-taken | our design: no hunk or zone (engine/prof reports memory) |
| cmd.zonelog | MP: zonelog | zone allocation log | engine | not-taken | our design: no zone |
| cmd.hunklog | hunklog / hunksmalllog | hunk allocation logs | engine | not-taken | our design: no hunk |
| cmd.vmprofile | vmprofile / vminfo | module profile and info | engine | done | `kits/gen3/vm_words.hpp`; the game's own rules, built in, are named and have nothing to profile; tests/gen3_vm_words_test.cpp |
| cmd.error | error / crash / freeze | developer only: forces an error, a crash, a hang | engine | not-taken | our design: test hooks, not commands |
| cmd.changevectors | changeVectors | prints the delta change-vector statistics (SP's codec) | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |

## Connectionless packet words


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| oob.getstatus | getstatus | asks the server for its info and its player lines (score, ping, name); ignored while the single-player game type runs | engine | done | kits/gen3/browse.cpp, server_end_impl.hpp (single-player hiding) |
| oob.getinfo | getinfo | asks for the short info string a browser lists; ignored in the single-player game type | engine | done | kits/gen3/browse.cpp |
| oob.getchallenge | getchallenge | asks for a challenge number before connecting; MP ignores it in the single-player game type | engine | done | kits/gen3/oob.hpp, server_end.hpp |
| oob.getchallenge.auth | getchallenge through the authorize server | a non-LAN challenge is first checked with the authorize server (getIpAuthorize); a time-out lets the client in | engine | not-taken | our design: no CD-key authorization; challenges are answered at once (kits/gen3/server_end.hpp) |
| oob.connect | connect "<userinfo>" | joins with protocol, qport and challenge in the user info | engine | done | kits/gen3/oob.hpp, server_end_impl.hpp |
| oob.connect.mp_huff | MP: connect compressed | MP's connect packet is Huffman-compressed from byte 12 | engine | done | kits/gen3/adaptive.cpp, oob.cpp |
| oob.connect.sp_plain | SP: connect plain | SP's connect user info travels uncompressed | game | done | games/shooters_edge/games/rtcw/net/rtcw_net.hpp (kConnectPacked false for single player; the kit's option) |
| oob.ipAuthorize | ipAuthorize <challenge> <demo/accept/unknown/deny> | the authorize server's answer about a client's CD key | engine | not-taken | our design: no authorize server |
| oob.rcon | rcon <password> <command> | runs a console command on the server, the output sent back as print packets | engine | done | kits/gen3/server_end.hpp (rcon, rcon_gap 500 ms) |
| oob.disconnect | disconnect | a client or server says the connection is over | engine | done | kits/gen3/oob.hpp |
| oob.getUpdateInfo | MP: getUpdateInfo | asks the update server whether a newer installer exists | engine | not-taken | our design: no auto-update |
| oob.updateResponse | MP: updateResponse 1 <installer> / 0 | the update server's answer, read from versionmap.cfg ("RTCW-VersionMap") | engine | not-taken | our design: no auto-update |
| oob.challengeResponse | challengeResponse <n> | the server's challenge number | engine | done | kits/gen3/oob.hpp |
| oob.challengeResponse.mp | MP: challengeResponse <n> <onlyVisibleClients> | MP adds a second number: whether the server sends only visible clients | game | missing | rank 2: the kit's answer has one number |
| oob.connectResponse | connectResponse | the server took the connect | engine | done | kits/gen3/oob.hpp |
| oob.print | print <text> | a line for the client's console (refusals, rcon output) | engine | done | kits/gen3/oob.hpp |
| oob.statusResponse | statusResponse | info string then one "score ping \"name\"" line a player | engine | done | kits/gen3/browse.cpp |
| oob.infoResponse | infoResponse | challenge, protocol, hostname, mapname, clients (private seats left out), sv_maxclients less private, gametype, pure, minPing, maxPing, game, sv_allowAnonymous, gameskill | engine | done | kits/gen3/browse.cpp (the game names its keys) |
| oob.infoResponse.sp_skill | SP: gameskill key | the single player skill in the info answer | game | missing | rank 3: RTCW key in infoResponse |
| oob.infoResponse.mp_keys | MP: friendlyFire, maxlives, tourney, gamename wolfmp, g_antilag | MP's extra keys in the info answer | game | done | games/rtcw/net/rtcw_match_owner; tests/rtcw_match_owner_test.cpp |
| oob.heartbeat | heartbeat Wolfenstein-1 | the server tells its masters it is up, every 300 s | game | done | games/rtcw/net/rtcw_match_owner over `kits/gen3/masters.hpp`: told to the masters the owner names |
| oob.flatline | MP: heartbeat WolfFlatline-1 | the server tells its masters it is shutting down | game | done | games/rtcw/net/rtcw_match_owner, as the server closes |
| oob.getIpAuthorize | getIpAuthorize <challenge> <ip> <game> <anonymous> | the server asks the authorize server about a client | engine | not-taken | our design: no authorize server |
| oob.banUser | banUser <ip> | the authorize server tells the server to drop an address | engine | not-taken | our design: no authorize server; bans are the server's own |
| oob.gameCompleteStatus | MP: gameCompleteStatus | at a match's end the server sends its status to the masters | game | missing | rank 3: RTCW MP master report |
| oob.getserversResponse | getserversResponse | the master's list of servers for a browser | engine | done | games/rtcw/net/rtcw_list |
| oob.getservers | getservers <protocol> [empty] [full] | a browser asks a master for servers of the game's protocol | engine | done | games/rtcw/net/rtcw_list |
| oob.getKeyAuthorize | getKeyAuthorize / keyAuthorize | the client tells the authorize server its CD key | engine | not-taken | our design: no CD keys |
| oob.getmotd | getmotd / motd | the client asks the motd server for the message of the day | engine | not-taken | our design: no motd server; the server's own motd (engine/server/server_cvars.cpp) |
| oob.echo | echo <text> | the client answers with the same text (a probe) | engine | done | `kits/gen3/client_end_impl.hpp` |

## Wire and protocol facts


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| wire.protocol.sp | SP: protocol 49 | the single player release's protocol number | game | done | games/shooters_edge/games/rtcw/defs/rtcw_release.hpp (rtcw_protocol) |
| wire.protocol.mp | MP: protocol 60 | the multiplayer release's number (a pre-release demo was 50; above 59 the mismatch text carries a tag) | game | done | games/shooters_edge/games/rtcw/defs/rtcw_release.hpp (rtcw_protocol); the pre-release 50 not taken |
| wire.gamename | MP: game name wolfmp | the name browsers and masters filter on | game | done | games/rtcw/net/rtcw_match_owner, in the info answer; tests/rtcw_match_dedicated_test.cpp |
| wire.ports | ports 27960 server, 27950 master, 27951 update, 27952 authorize, 4 scan ports | the default UDP ports | engine | done | kits/gen3 and engine/net take the port from the game (net_port) |
| wire.channel | the channel | sequence numbers, the fragment bit 31, qport, 1400-byte packets, 1300-byte fragments | engine | done | kits/gen3/channel.hpp |
| wire.channel.queue | MP: fragment queue | MP queues further messages while a fragmented one is still going out | engine | done | kits/gen3/server_end.hpp (nothing else sent until the last piece) |
| wire.mask | message mask | client and server messages XOR-masked by the challenge, the sequence and the last command text | engine | done | kits/gen3/server_message.hpp, client_message.hpp |
| wire.huffman | Huffman coding | every message body Huffman-coded with the same fixed table as Q3 | engine | done | kits/gen3/adaptive.cpp, bits.cpp |
| wire.delta.mp | MP: last-changed delta | entity and player state sent as "fields up to the last changed one", each with a changed bit | engine | done | kits/gen3/delta.hpp (covered fields, game tables) |
| wire.delta.sp_entity | SP: entity change vector | SP sends a 10-byte change vector, coded as one of 31 common 5-bit forms or whole, then the changed fields | game | done | kits/gen3/delta.hpp (change vectors) + games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (the table of 32) |
| wire.delta.sp_player | SP: player state one bit a field | SP's player state has a changed bit for every field, no last-changed count | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| wire.float | small-integer floats | a float that is a whole number in a 13-bit range goes in 13 bits, else 32 | engine | done | kits/gen3/delta.hpp |
| wire.arrays | stats, persistant, holdable, powerups masks | 16-entry arrays sent with a 16-bit mask of changed entries; powerups as 32-bit values | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (kit lists) |
| wire.ammo | ammo and ammoclip arrays | 64-entry arrays sent in 4 groups of 16 shorts, each group with its own mask | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (kit lists) |
| wire.configstrings | 2048 config strings | the number of config strings the game state holds | engine | done | kits/gen3 ends take the game's WireLimits; games/shooters_edge/games/rtcw/net/rtcw_net.hpp (both releases, joined the original multiplayer server) |
| wire.reliable | 256 reliable commands | unacknowledged server commands held before a drop (SP stores 384-character commands) | engine | done | kits/gen3 ends hold kReliableCommandsOf the game's records (256); games/shooters_edge/games/rtcw/net/rtcw_net.hpp |
| wire.snapshot_entities | 2048 snapshot entities | the server's ring of entities kept for deltas (Q3 1024); 256 a snapshot | engine | missing | rank 2: kits/gen3 kSnapshotEntities is 256 a snapshot; ring size differs |
| wire.gamestate_chars | 16000 game state characters | the room for config string text in a game state | engine | done | kits/gen3 (same limit) |
| wire.backup | 32 packet backup, 32 commands a packet | the snapshot history and usercmds a packet | engine | done | kits/gen3/client_message.hpp |
| wire.msglen | 32768-byte messages | the longest message (Q3: 16384) | engine | done | kits/gen3 ends and channel take the game's message size (32768); games/shooters_edge/games/rtcw/net/rtcw_net.hpp |
| wire.gentity_bits | 10 entity bits | entity numbers in 10 bits (1024 entities) | engine | done | kits/gen3/delta.hpp |
| wire.clients | SP: 128 clients / MP: 64 | the client slots (SP counts AI casts as clients; 64 single player casts) | game | done | 64 seats, casts among them |
| wire.areabytes | 32 area bytes | the area mask a snapshot carries | engine | done | kits/gen3/sight.hpp |
| wire.snapflags | snapshot flags | rate delayed 1, not active 2, server count 4 | engine | done | kits/gen3/server_message.hpp |
| wire.challenges | 1024 challenges | the challenges a server remembers | engine | done | kits/gen3/server_end.hpp |
| wire.download_window | download window | 8 blocks of 2048 bytes in flight | engine | done | kits/gen3/packs.hpp (a pack in blocks) |
| wire.biginfo | 8192-byte big info | the longest info string (system info) | engine | done | kits/gen3/info_lists.cpp |
| wire.usercmd_key | usercmd key | moves XOR-keyed with the server time and checksum feed | engine | done | kits/gen3/client_message.hpp |

## Server and client messages (svc / clc)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| svc.bad | svc 0 bad | never valid | engine | done | kits/gen3/server_message.hpp |
| svc.nop | svc 1 nop | does nothing | engine | done | kits/gen3/server_message.hpp |
| svc.gamestate | svc 2 gamestate | the command sequence, every config string, every baseline, the client number and checksum feed | engine | done | kits/gen3/server_message.hpp |
| svc.configstring | svc 3 configstring | one config string inside a game state | engine | done | kits/gen3/server_message.hpp |
| svc.baseline | svc 4 baseline | one entity's baseline inside a game state | engine | done | kits/gen3/server_message.hpp |
| svc.serverCommand | svc 5 serverCommand | a reliable server command with its sequence | engine | done | kits/gen3/server_message.hpp |
| svc.download | svc 6 download | a block of a file being downloaded (size first, empty block ends it) | engine | done | kits/gen3/packs.hpp |
| svc.snapshot | svc 7 snapshot | server time, delta number, flags, area mask, player state, entities | engine | done | kits/gen3/server_message.hpp |
| svc.eof | svc 8 EOF | the end of the message | engine | done | kits/gen3/server_message.hpp |
| clc.bad | clc 0 bad | never valid | engine | done | kits/gen3/client_message.hpp |
| clc.nop | clc 1 nop | does nothing | engine | done | kits/gen3/client_message.hpp |
| clc.move | clc 2 move | usercmds keyed and delta-coded from the last | engine | done | kits/gen3/client_message.hpp |
| clc.moveNoDelta | clc 3 moveNoDelta | the same, asking for a whole snapshot | engine | done | kits/gen3/client_message.hpp |
| clc.clientCommand | clc 4 clientCommand | a reliable client command with its sequence | engine | done | kits/gen3/client_message.hpp |
| clc.eof | clc 5 EOF | the end of the message | engine | done | kits/gen3/client_message.hpp |
| cmd.cs | cs <n> "<text>" | a config string changed during play | engine | done | kits/gen3/server_end.hpp |
| cmd.bcs | bcs0 / bcs1 / bcs2 | a config string too long for one command, sent in pieces | engine | done | kits/gen3/server_end.hpp |
| cmd.disconnect.sp | SP: disconnect | the server tells a client it is dropped, no reason | game | missing | rank 3: the kit sends the reason |
| cmd.disconnect.mp | MP: disconnect "<reason>" | the dropped client is told why | engine | done | kits/gen3/server_end.hpp |
| cmd.print | print "<text>" | a line on the client's console | engine | done | kits/gen3 |
| cmd.map_restart | map_restart | the clients reset for a restarted level | engine | done | `kits/gen3/serve.hpp` (`restart_at`), a setting that waits for a map by `waits_for_map` (`kits/gen3/server_settings.hpp`); tests/shooters_edge_q3_serve_test.cpp |
| clcmd.userinfo | userinfo "<info>" | the client's changed user info | engine | done | kits/gen3/server_end_impl.hpp |
| clcmd.disconnect | disconnect | the client leaves | engine | done | kits/gen3/server_end_impl.hpp |
| clcmd.cp | cp <checksums> | the client's proof of its packs on a pure server | engine | done | kits/gen3/packs.hpp |
| clcmd.vdr | vdr | the client says its packs check (verify after a pure change) | engine | done | kits/gen3/server_end_impl.hpp |
| clcmd.download | download <file> | asks for a file | engine | done | kits/gen3/packs.hpp |
| clcmd.nextdl | nextdl <block> | acknowledges a download block | engine | done | kits/gen3/packs.hpp |
| clcmd.stopdl | stopdl | stops a download | engine | done | kits/gen3/packs.hpp |
| clcmd.donedl | donedl | the download finished; send the game state | engine | done | kits/gen3/packs.hpp |
| cs.serverinfo | config string 0 server info | the server's info cvars | engine | done | kits/gen3 (kCsServerInfo) |
| cs.systeminfo | config string 1 system info | system cvars a client must take (sv_paks, sv_pure, sv_cheats, timescale) | engine | done | kits/gen3/packs.hpp |
| cs.wolfinfo | MP: config string 36 wolf info | the MP match state the clients read (warmup, round state) | game | done | `rtcw_match_stage_test` |

## Entity state fields on the wire (SP and MP order)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| ent.eType | eType (8 bits) | the entity's kind | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.eFlags | eFlags (SP 32 bits / MP 24 bits) | the entity's effect flags | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.pos.trType | pos.trType (8 bits) | how the position moves (stationary, linear, gravity, spline...) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.pos.trTime | pos.trTime (32 bits) | when the position's move started | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.pos.trDuration | pos.trDuration (32 bits) | how long the position's move lasts | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.pos.trBase | pos.trBase (3 floats) | the position's start | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.pos.trDelta | pos.trDelta (3 floats) | the position's speed or move | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.apos.trType | apos.trType (8 bits) | how the angles move | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.apos.trTime | apos.trTime (32 bits) | when the angles' move started | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.apos.trDuration | apos.trDuration (32 bits) | how long the angles' move lasts | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.apos.trBase | apos.trBase (3 floats) | the angles' start | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.apos.trDelta | apos.trDelta (3 floats) | the angles' speed | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.time | time (32 bits) | a time the entity's kind uses | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.time2 | time2 (32 bits) | a second time | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.origin | origin (3 floats) | the origin | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.origin2 | origin2 (3 floats) | a second point (a portal's far point, a beam's end) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.angles | angles (3 floats) | the angles | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.angles2 | angles2 (3 floats) | second angles | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.otherEntityNum | otherEntityNum (10 bits) | an entity it refers to | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.otherEntityNum2 | otherEntityNum2 (10 bits) | a second entity it refers to | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.groundEntityNum | groundEntityNum (10 bits) | what it stands on | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.loopSound | loopSound (8 bits) | the sound it loops | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.constantLight | constantLight (32 bits) | a light it gives (colour and radius) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.dl_intensity | dl_intensity (32 bits) | a dynamic light's strength | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.modelindex | modelindex (9 bits) | its model | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.modelindex2 | modelindex2 (9 bits) | a second model | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.frame | frame (16 bits) | its animation frame | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.clientNum | clientNum (8 bits) | the client it is or belongs to | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.solid | solid (24 bits) | its packed box for prediction | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.event | event (10 bits) | its event | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.eventParm | eventParm (8 bits) | the event's value | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.eventSequence | eventSequence (8 bits) | the count of events had | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.events | events (4 x 8 bits) | the queued events | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.eventParms | eventParms (4 x 8 bits) | the queued events' values | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.powerups | powerups (16 bits) | the powerups it shows | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.weapon | weapon (8 bits) | the weapon it carries | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.legsAnim | legsAnim (10 bits) | the legs' animation | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.torsoAnim | torsoAnim (10 bits) | the torso's animation | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.density | density (10 bits) | a count its kind uses (smoke, sparks) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.dmgFlags | dmgFlags (32 bits) | how it was damaged or deals damage | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.onFireStart | onFireStart (32 bits) | when it caught fire | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.onFireEnd | onFireEnd (32 bits) | when its fire goes out | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.aiChar | aiChar (8 bits) | the AI character it is | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.teamNum | teamNum (8 bits) | its team | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.effect1Time | effect1Time (32 bits) | the start of an effect | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.effect2Time | effect2Time (32 bits) | the start of a second effect | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.effect3Time | effect3Time (32 bits) | the start of a third effect | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.aiState | aiState (2 bits) | the AI's state (relaxed, alert, combat) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ent.animMovetype | animMovetype (SP 6 bits / MP 4 bits) | how the body moves for the animation script | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |

## Player state fields on the wire


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| ps.commandTime | commandTime (32 bits) | the time of the last move run | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.pm_type | pm_type (8 bits) | the move type (normal, dead, spectator, frozen...) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.bobCycle | bobCycle (8 bits) | the view bob's phase | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.pm_flags | pm_flags (16 bits) | the move's flags | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.pm_time | pm_time (signed 16 bits) | a move timer | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.origin | origin (3 floats) | the player's origin | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.velocity | velocity (3 floats) | the player's velocity | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weaponTime | weaponTime (signed 16 bits) | time until the weapon is ready | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weaponDelay | weaponDelay (signed 16 bits) | delay before a weapon fires | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.grenadeTimeLeft | grenadeTimeLeft (signed 16 bits) | a cooked grenade's fuse left | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.gravity | gravity (16 bits) | the gravity the move uses | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.leanf | leanf (float) | how far the player leans | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.speed | speed (16 bits) | the run speed | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.delta_angles | delta_angles (3 x 16 bits) | the view's offset from the commands | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.groundEntityNum | groundEntityNum (10 bits) | what the player stands on | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.legsTimer | legsTimer (16 bits) | the legs' animation timer | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.torsoTimer | torsoTimer (16 bits) | the torso's animation timer | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.legsAnim | legsAnim (10 bits) | the legs' animation | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.torsoAnim | torsoAnim (10 bits) | the torso's animation | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.movementDir | movementDir (8 bits) | the direction of the move for the legs | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.eFlags | eFlags (SP 16 bits / MP 24 bits) | the player's effect flags | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.eventSequence | eventSequence (8 bits) | the count of events had | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.events | events (4 x 8 bits) | the queued events | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.eventParms | eventParms (4 x 8 bits) | the queued events' values | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.clientNum | clientNum (8 bits) | the player's number | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weapons | weapons (2 x 32 bits) | the weapons owned, as bits | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weapon | weapon (7 bits) | the weapon held | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weaponstate | weaponstate (4 bits) | ready, raising, firing, reloading... | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.weapAnim | weapAnim (MP 10 bits) | MP: the held weapon's animation | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.viewangles | viewangles (3 floats) | the view's angles | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.viewheight | viewheight (signed 8 bits) | the eye's height | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.damageEvent | damageEvent (8 bits) | the count of hits taken | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.damageYaw | damageYaw (8 bits) | where the last hit came from (yaw) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.damagePitch | damagePitch (8 bits) | where the last hit came from (pitch) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.damageCount | damageCount (8 bits) | how hard the last hit was | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.mins | mins (3 floats) | the player's box, low corner | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.maxs | maxs (3 floats) | the player's box, high corner | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.crouchMaxZ | crouchMaxZ (float) | the box's top while crouching | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.crouchViewHeight | crouchViewHeight (float) | the eye while crouching | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.standViewHeight | standViewHeight (float) | the eye while standing | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.deadViewHeight | deadViewHeight (float) | the eye while dead | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.runSpeedScale | runSpeedScale (float) | the run speed's scale | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.sprintSpeedScale | sprintSpeedScale (float) | the sprint speed's scale | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.crouchSpeedScale | crouchSpeedScale (float) | the crouch speed's scale | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.friction | friction (float) | the ground friction's scale | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.viewlocked | viewlocked (8 bits) | the view held on something (a mounted gun) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.viewlocked_entNum | viewlocked_entNum (16 bits) | what the view is held on | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.aiChar | aiChar (8 bits) | the AI character the player is | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.teamNum | teamNum (8 bits) | the player's team | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.gunfx | gunfx (8 bits) | a gun effect shown | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.onFireStart | onFireStart (32 bits) | when the player caught fire | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.curWeapHeat | curWeapHeat (8 bits) | the weapon's heat (venom, mounted gun) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.sprintTime | sprintTime (16 bits) | the sprint stamina left | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.aimSpreadScale | aimSpreadScale (8 bits) | the aim's spread | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.aiState | aiState (2 bits) | the AI state | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.serverCursorHint | serverCursorHint (8 bits) | the hint icon the server shows at the crosshair | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.serverCursorHintVal | serverCursorHintVal (8 bits) | the hint's value (a bar) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.classWeaponTime | classWeaponTime (MP 32 bits) | MP: when the class's special weapon is charged | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.footstepCount | footstepCount (SP float) | SP: the footstep counter | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.stats | stats (16 x 16 bits with a mask) | the stat array (health, ...) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.persistant | persistant (16 x 16 bits with a mask) | values kept across respawns (score...) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.holdable | holdable (16 x 16 bits with a mask) | the holdable items held | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.powerups | powerups (16 x 32 bits with a mask) | the powerups' end times | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.ammo | ammo (64 shorts in 4 masked groups) | ammo by type | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |
| ps.ammoclip | ammoclip (64 shorts in 4 masked groups) | ammo in the clip by weapon | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp (checked on the original's recordings) |

## Usercmd fields on the wire


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| uc.serverTime | serverTime (8-bit difference or 32 bits) | the move's time | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.angles | angles (3 x 16 bits) | the view's angles | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.forwardmove | forwardmove (8 bits) | forward or back | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.rightmove | rightmove (8 bits) | strafe | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.upmove | upmove (8 bits) | jump or crouch | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.buttons | buttons (8 bits) | attack, use and other buttons | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.wbuttons | wbuttons (8 bits) | the weapon buttons (alt fire, reload, lean, zoom) | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.weapon | weapon (8 bits) | the weapon wanted | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.holdable | holdable (8 bits) | the holdable item to use | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.wolfkick | wolfkick (8 bits) | the kick | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.cld | cld (SP 16 bits) | SP: the client's own damage-sequence word | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.mpSetup | mpSetup (MP 8 bits) | MP: the class and weapon chosen in limbo | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |
| uc.identClient | identClient (MP 8 bits) | MP: the player under the crosshair | game | done | games/shooters_edge/games/rtcw/server/rtcw_delta.cpp |

## Server messages: refusals, drops, downloads, prints


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| msg.refuse.protocol.sp | SP: "Server uses protocol version N." | a connect with another protocol is refused | engine | done | kits/gen3/server_end_impl.hpp (same words) |
| msg.refuse.protocol.mp | MP: "ERROR: Protocol Mismatch Between Client and Server.The server you are attempting to join is running an incompatible version of the game." | MP's protocol refusal, with an "[err_prot]" tag for clients above 59 | game | not-taken | our own words: the number the server speaks is told ("Server uses protocol version N."), which says what to do about it |
| msg.refuse.challenge.sp | SP: "Bad challenge." / "No challenge for address." | a connect with a wrong or no challenge | engine | done | games/shooters_edge/classic/protocol/challenges.hpp has the words; kit uses the MP text: game picks |
| msg.refuse.challenge.mp | MP: "No or bad challenge for address." | the same, MP's one text | engine | done | kits/gen3/server_end_impl.hpp |
| msg.refuse.highping | "Server is for high pings only" | a client whose challenge ping is under sv_minPing | game | done | `kits/gen3/server_end_impl.hpp`, in our own words: "This server takes high pings only." |
| msg.refuse.lowping | "Server is for low pings only" | a client whose challenge ping is over sv_maxPing (SP also forgets the challenge's port) | game | done | `kits/gen3/server_end_impl.hpp`, in our own words: "This server takes low pings only." |
| msg.refuse.full | "Server is full." | no free slot | engine | done | kits/gen3/server_end_impl.hpp |
| msg.refuse.local_full | "server is full on local connect" | the local player finds no slot: a fatal error | engine | done | `kits/gen3/server_end_impl.hpp` (a refusal, never a fatal error) |
| msg.drop.onlybots | "only bots on server" | a bot (SP: an AI cast) is dropped to seat the local player | game | done | `kits/gen3/server_end_impl.hpp` (`make_room`: the last seat's bot goes); tests/shooters_edge_q3_net_server_test.cpp |
| msg.refuse.game | the game's refusal | the game module may refuse a connect with its own words | engine | done | kits/gen3/server_end.hpp (admit) |
| msg.refuse.reconnect | silent reconnect limit | a reconnect sooner than sv_reconnectlimit seconds is ignored | engine | done | kits/gen3/server_end.hpp (reconnect_ms) |
| msg.refuse.cdkey | "Server is not a demo server" / "Awaiting CD key authorization" / "Someone is using this CD Key" | refusals from the authorize server's answer | engine | not-taken | our design: no CD keys |
| msg.drop.broadcast | "<name>^7 <reason>" to everyone | everyone is told who left and why (SP: not for AI casts; MP: with [lof]/[lon] language tags) | engine | done | kits/gen3/server_end.hpp (everyone is told); the tags and the AI-cast exception are the game's |
| msg.drop.overflow | "Server command overflow" | too many unacknowledged commands | engine | done | kits/gen3/server_end_impl.hpp |
| msg.drop.timeout | "timed out" | nothing heard for sv_timeout | engine | done | kits/gen3/server_end_impl.hpp |
| msg.drop.disconnected | "disconnected" | the client left | engine | done | kits/gen3/server_end_impl.hpp |
| msg.drop.lost | "Lost reliable commands" | a gap in the client's commands | engine | done | kits/gen3/server_end_impl.hpp |
| msg.drop.illegal_dl | "illegal download request" | a download asked for before the client may | engine | done | `kits/gen3/server_end_impl.hpp` (`take_command`), in our own words; tests/gen3_server_end_test.cpp |
| msg.drop.broken_dl | "broken download" | a download acknowledgement out of order | engine | done | `kits/gen3/server_end_impl.hpp` ("The download lost its place"); tests/gen3_packs_test.cpp |
| msg.drop.unpure | "Unpure client detected. Invalid .PK3 files referenced!" | a pure server's client proved other packs | engine | done | `kits/gen3/server_end_impl.hpp` (`take_claim`), in our own words; tests/shooters_edge_q3_packs_test.cpp |
| msg.drop.cannot_validate | "Cannot validate pure client!" | a client sent no proof in time | engine | done | `kits/gen3/server_end_impl.hpp` (`kProofMs`), in our own words; tests/gen3_server_end_test.cpp |
| msg.drop.illegible | "DEBUG: illegible client message" | a client message that cannot be read | engine | done | `kits/gen3/server_end_impl.hpp` (`unread`): the message is passed over, and noted on the console while `showdrop` is on; tests/gen3_server_end_test.cpp |
| msg.drop.sp_gametype | SP: " gametype is Single Player" | a client that is not the local player, met while spawning a single player game | game | missing | rank 2:  |
| msg.drop.kicked | SP: "was kicked" / MP: "player kicked" | the kick reason | engine | done | engine/server/admin.cpp ("was kicked"); MP word is the game's |
| msg.dl.idpak | "Cannot autodownload id pk3 file \"<file>\"" | id's own packs are never sent | engine | done | `kits/gen3/server_end_impl.hpp` (`start_sending`), in our own words; tests/shooters_edge_q3_packs_test.cpp |
| msg.dl.ta | SP: "Cannot autodownload Team Arena file" | an inherited refusal for the other game's packs | game | not-taken | a campaign's server answers this machine alone, so nothing is downloaded from it |
| msg.dl.disabled | "Could not download \"<file>\" because autodownloading is disabled on the server..." | sv_allowDownload is off (a longer line on a pure server) | engine | done | `kits/gen3/server_end_impl.hpp` (`start_sending`), in our own words; tests/shooters_edge_q3_packs_test.cpp |
| msg.dl.notfound | "File \"<file>\" not found on server for autodownloading." | the file is not there | engine | done | `kits/gen3/server_end_impl.hpp` (`start_sending`), in our own words; tests/shooters_edge_q3_packs_test.cpp |
| msg.dl.update | MP: "Invalid download from update server" | an update server's download refused | engine | not-taken | our design: no auto-update |
| msg.dl.maxrate | MP: "'<name>' downloading at sv_dl_maxrate (N)" | a download's pace on the server console | game | not-taken | our own words: the console names the client and the file as it goes |
| msg.rcon.nopass.sp | SP: "No rconpassword set." | rcon with no password set | game | not-taken | one text for both releases ("No rconpassword set on the server.") |
| msg.rcon.nopass.mp | MP: "No rconpassword set on the server." | the same in MP | engine | done | kits/gen3/server_end_impl.hpp |
| msg.rcon.bad | "Bad rconpassword." | wrong rcon password | engine | done | kits/gen3/server_end_impl.hpp |
| msg.init | "------ Server Initialization ------" and "Server: <map>" | printed when a level starts | engine | not-taken | our own words, each game's to say as its level starts (Quake III Arena's: "Serving the map <map>.") |
| msg.shutdown | "----- Server Shutdown -----" | printed when the server stops | engine | not-taken | our own words: everyone in is told why ("Server quit", or the reason typed), and the program ends |
| msg.heartbeat | "Sending heartbeat to <master>" | printed for each heartbeat | engine | done | games/shooters_edge/classic/protocol/masters.cpp |
| msg.resolve | "Resolving <name>" / "<name> resolved to <address>" / "Couldn't resolve address: <name>" | master addresses looked up | engine | done | `kits/gen3/masters.cpp`, in our own words; tests/gen3_server_desk_test.cpp |
| msg.connecting | "Client N connecting with N challenge ping" | printed when a client is taken | engine | done | `kits/gen3/server_end_impl.hpp` (`tell_console`), in our own words; tests/shooters_edge_q3_net_server_test.cpp |
| msg.reconnect | "<address>:reconnect" | printed on a reconnect | engine | done | `kits/gen3/server_end_impl.hpp` (`tell_console`), in our own words; tests/shooters_edge_q3_net_server_test.cpp |
| msg.broadcast | "broadcast: <text>" | a server-wide print echoed on the console | engine | done | `kits/gen3/server_end.hpp` (`keep_told_all`): the lines everyone is told, for the console of a server nobody plays at |
| msg.pending | "===== pending server commands =====" and "WARNING: client N removed double pending config string" | a debug list and a warning about config string commands | engine | not-taken | our design: a debug list of the original's internals; a changed text is sent once (`server_set_string`) |
| msg.nopk3 | "WARNING: sv_pure set but no PK3 files loaded" | a pure server with no packs | engine | done | `games/shooters_edge/net/gen3_packs_told.hpp` (`unchecked`, the game's words); tests/shooters_edge_q3_dedicated_test.cpp |
| msg.cdcheck | "Game CD not in drive" / "Bypassing CD checks" | the bot library's CD check | engine | not-taken | our design: no CD checks |

## Snapshots: what each client is sent


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| snap.pvs | cluster visibility | an entity is sent when one of its clusters is visible from the eye's cluster | engine | done | kits/gen3/sight.hpp |
| snap.areas | areas joined by open doors | an entity is sent only when its area is connected to the eye's through open area portals | engine | done | kits/gen3/sight.hpp |
| snap.areamask | the area mask | the client is told which areas it must not draw | engine | done | kits/gen3/sight.hpp |
| snap.noclient | no-client flag (1) | the entity is never sent | engine | done | kits/gen3/pick.hpp; flags in games/shooters_edge/games/rtcw/server/rtcw_pick.cpp |
| snap.visdummy | vis-dummy flag (4) | an entity seen through a stand-in: the stand-in's sight sends its master instead | game | done | games/shooters_edge/games/rtcw/server/rtcw_pick.cpp over kits/gen3/pick.hpp (stand-in: its other-entity number) |
| snap.visdummy_multi | vis-dummy-multiple flag (0x400) | a stand-in that may send several masters | game | done | games/shooters_edge/games/rtcw/server/rtcw_pick.cpp over kits/gen3/pick.hpp (every entity naming it) |
| snap.bot | bot flag (8) | marks a bot client | engine | done | `ServerEnd::bots` (`kits/gen3/server_end.hpp`), a bit a slot, read by the seats, `status`, `kick` and a browser's ask; the flag on the entity is the game's, as every flag of `serve.hpp`'s `flags` |
| snap.castai | SP: AI cast flag (0x10) | an AI cast's client gets no snapshots at all | game | done | a cast is no connection, so nothing is sent for it; `rtcw_serve_test` |
| snap.broadcast | broadcast flag (0x20) | the entity is sent to every client whatever it sees | engine | done | kits/gen3/pick.hpp; flags in games/shooters_edge/games/rtcw/server/rtcw_pick.cpp |
| snap.portal | portal flag (0x40) | a seen portal adds what is visible from its far point (origin2), recursively | engine | done | kits/gen3/pick.hpp (no range); games/shooters_edge/games/rtcw/server/rtcw_pick.cpp |
| snap.current_origin | use-current-origin flag (0x80) | sight is judged from the entity's current origin | game | missing | rank 3:  |
| snap.nofootsteps | no-footsteps flag (0x100) | the entity makes no footstep sounds | game | missing | rank 3:  |
| snap.capsule | capsule flag (0x200) | the entity collides as a capsule, not a box | engine | done | games/shooters_edge/games/rtcw/server/rtcw_space.hpp: the flag clips no entity as a capsule in either release; the player's move traces as one (cm.capsule) |
| snap.singleclient | single-client flag (0x800) | sent only to one client | engine | done | kits/gen3/pick.hpp; flags in games/shooters_edge/games/rtcw/server/rtcw_pick.cpp |
| snap.noserverinfo | no-server-info flag (0x1000) | not sent to any client (server-side only) | game | done | `games/rtcw/net/rtcw_serve.cpp`: such a player hears no change of the server info |
| snap.notsingleclient | not-single-client flag (0x2000) | sent to everyone but one client | engine | done | kits/gen3/pick.hpp; flags in games/shooters_edge/games/rtcw/server/rtcw_pick.cpp |
| snap.camera | viewing-camera effect | only portal entities are considered while a client views through a camera | game | done | games/shooters_edge/games/rtcw/server/rtcw_pick.cpp (the player entity's viewing-camera flag) over kits/gen3/pick.hpp |
| snap.sp_local_events | SP: local player sees events | in the single player game the local client is also sent unseen entities with events this frame and live players, hidden | game | done | games/shooters_edge/games/rtcw/server/rtcw_pick.cpp (unseen sends; the caller marks the snapshot's copy no-draw) |
| snap.self | the client's own entity | always in its own snapshot | engine | done | kits/gen3/server_end.hpp (the game hands the list) |
| snap.rate | rate and snaps pacing | snapshots paced by the client's rate and snaps; MP uses sv_dl_maxRate while downloading | engine | done | kits/gen3/server_end.hpp; the download pace is MP's: missing in the note of sv_dl_maxRate |
| snap.not_active | empty snapshots before play | clients not yet in the game get an empty snapshot once a second | engine | done | kits/gen3/server_end.hpp |
| snap.bps | MP: average bytes a second | sv_showAverageBPS prints the snapshots' bytes a second | game | missing | rank 3:  |
| frame.fps | server frame rate | the server steps at sv_fps (below 1 taken as 10) | engine | done | engine/net/net_cvars.cpp (sv_fps) |
| frame.wrap | time wrap | near 0x70000000 ms SP runs "vstr nextmap" and MP restarts the current map | game | done | games/rtcw/net/rtcw_match_dedicated: everyone is let go and the map starts again; the campaign is one player's and saved, so it never gets there |
| frame.restart | timed map restart | a pending restart time runs "map_restart 0" | engine | done | `kits/gen3/serve.hpp` (`restart_at`); tests/shooters_edge_q3_serve_test.cpp |
| frame.pause | pause | SP only holds the paused value; MP sets the sv_paused setting and stops game frames | game | missing | rank 2:  |

## Files, packs and pure servers


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| fs.basegame | base folder main | the game data folder | game | done | the content row |
| fs.demogame | demo folder demomain | the demo release's data folder | game | missing | rank 3:  |
| fs.sp_order | SP: sp_ paks first, mp_ paks left out | SP loads its sp_pakN packs ahead of others and never reads mp_* | game | done | `classic/content/load_order.cpp` |
| fs.mp_order | MP: mp_ paks after pak, sp_ paks left out | MP sorts mp_pakN after pakN and never reads sp_* | game | done | `classic/content/load_order.cpp` |
| fs.mp_nosp_bsp | MP: no maps from pak0 | MP refuses maps from pak0 (the single player maps) | game | done | a match refuses them and does not list them: `games/rtcw/net/rtcw_packs.hpp` (`rtcw_campaign_map`); tests/rtcw_packs_test.cpp |
| fs.pk3 | pk3 packs | zip packs searched highest first, loose files over them | engine | done | engine/vfs, games/shooters_edge/classic/content |
| fs.idpaks | id packs never sent | pak0-N, mp_pakN, sp_pakN and mp_bin are never offered for download | game | done | `games/rtcw/net/rtcw_packs.hpp` (`rtcw_stock_pack`); tests/rtcw_packs_test.cpp |
| fs.pure | pure server | clients must prove they read the server's packs alone | engine | done | kits/gen3/packs.hpp |
| fs.pure_loose | loose files on a pure server | only .cfg, .menu, .game, demos and .dat may come from outside packs | engine | done | games/shooters_edge/classic/content/files.cpp |
| fs.mp_bin | MP: pure needs the client programs in packs | a pure MP server needs the cgame and ui programs from mp_bin | engine | done | the original's clients are held to theirs, and a folder without them checks nobody and says so: `games/rtcw/net/rtcw_packs.hpp`; tests/rtcw_packs_test.cpp |
| fs.checksum_feed | checksum feed | pack checksums folded with the server's random feed | engine | done | kits/gen3/packs.hpp |
| fs.paks_info | sv_paks / sv_pakNames / sv_referencedPaks / sv_referencedPakNames | the system info lists the server's packs | engine | done | kits/gen3/packs.hpp |
| fs.light_dedicated | faked pack checksums | a light dedicated build sends fixed checksums | engine | not-taken | our design: real checksums only |
| fs.invalid_game | "Invalid game folder" | a fs_game that leaves the base folder is refused | engine | missing | rank 3:  |
| fs.hunkusage | hunkusage.dat | the hunk size a map needed, kept for the next load | engine | not-taken | our design: no hunk |
| fs.download | auto-download | sv_allowDownload lets clients fetch missing packs over the connection | engine | done | kits/gen3/packs.hpp |
| fs.copy | SP: copy file | the game may copy a file (save games) | game | done | saves are files of the save store |
| fs.rename | rename file | the game may rename a file | engine | missing | rank 3:  |

## Collision model, maps, contents and surface flags


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| bsp.version | IBSP version 47 | RTCW's map version (same lumps as 46) | engine | done | kits/bsp/read_v46.cpp (version 47 as the 46 family) |
| bsp.lumps | 17 lumps | entities, shaders, planes, nodes, leafs, leaf surfaces, leaf brushes, models, brushes, brush sides, draw verts, draw indexes, fogs, surfaces, lightmaps, light grid, visibility | engine | done | kits/bsp/read_v46 (same layout) |
| bsp.surfaces | surface kinds | planar, patch, triangle soup, flare | engine | done | kits/bsp |
| bsp.models | 2048 inline models | the most brush models a map holds | engine | done | kits/bsp |
| cm.patches | curved patches collide | patch surfaces become collision facets | engine | done | kits/bsp (patches as solids) |
| cm.brushes | brush traces | box and point traces against brushes | engine | done | kits/bsp, kits/gen3/brush_collide.hpp |
| cm.capsule | capsule traces | traces and contact with a capsule shape (players and AI) | engine | done | kits/bsp trace_capsule and kits/gen3 space_trace_capsule; games/shooters_edge/games/rtcw/server/rtcw_space.cpp (contents unset when held), tests/rtcw_space_test.cpp |
| cm.areaportals | area portals | areas joined and split by doors | engine | done | kits/bsp/areas.hpp |
| cm.cvars | cm_noAreas, cm_noCurves, cm_playerCurveClip | debug settings of the collision model | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| c.solid | contents solid (1) | blocks everything | engine | done | kits/gen3/contents.hpp |
| c.lightgrid | contents lightgrid (4) | the volume the light grid covers | engine | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.lava | contents lava (8) | lava | engine | done | kits/gen3/contents.hpp |
| c.slime | contents slime (0x10) | slime | engine | done | kits/gen3/contents.hpp |
| c.water | contents water (0x20) | water | engine | done | kits/gen3/contents.hpp |
| c.fog | contents fog (0x40) | a fog volume | engine | done | kits/gen3/contents.hpp |
| c.missileclip | contents missileclip (0x80) | blocks missiles only | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.item | contents item (0x100) | an item's box | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.ai_nosight | SP: contents ai_nosight (0x1000) | AI cannot see through it | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.clipshot | SP: contents clipshot (0x2000) | blocks shots only | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.mover | contents mover (0x4000) | a moving brush | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.areaportal | contents areaportal (0x8000) | marks an area portal brush | engine | done | kits/bsp/areas.hpp |
| c.playerclip | contents playerclip (0x10000) | blocks players | engine | done | kits/gen3/contents.hpp |
| c.monsterclip | contents monsterclip (0x20000) | blocks AI | engine | done | kits/gen3/contents.hpp |
| c.teleporter | contents teleporter (0x40000) | a teleporter (bot routes) | engine | done | kits/gen3/contents.hpp |
| c.jumppad | contents jumppad (0x80000) | a jump pad (bot routes) | engine | done | kits/gen3/contents.hpp |
| c.clusterportal | contents clusterportal (0x100000) | splits bot clusters | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| c.donotenter | contents donotenter (0x200000) | bots keep out | engine | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.donotenter_large | contents donotenter_large (0x400000) | large AI keep out (the bit Q3 uses for bot clip) | game | done | games/shooters_edge/games/rtcw/defs/rtcw_contents.hpp (with the masks; MASK_SHOT takes clip-shot in single player) |
| c.origin | contents origin (0x1000000) | marks a brush entity's origin brush | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| c.body | contents body (0x2000000) | a living body | engine | done | kits/gen3/contents.hpp |
| c.corpse | contents corpse (0x4000000) | a dead body | engine | done | kits/gen3/contents.hpp |
| c.detail | contents detail (0x8000000) | a detail brush (no vis split) | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| c.structural | contents structural (0x10000000) | a structural brush | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| c.translucent | contents translucent (0x20000000) | a see-through brush | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| c.trigger | contents trigger (0x40000000) | a trigger volume | engine | done | kits/gen3/contents.hpp |
| c.nodrop | contents nodrop (0x80000000) | items are not dropped here | engine | done | kits/gen3/contents.hpp |
| s.nodamage | surface nodamage (1) | no falling damage | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.slick | surface slick (2) | slippery | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.sky | surface sky (4) | sky | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.ladder | surface ladder (8) | climbable | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.noimpact | surface noimpact (0x10) | missiles vanish without a blast | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.nomarks | surface nomarks (0x20) | no marks | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.ceramic | surface ceramic (0x40) | ceramic footsteps and impacts (Q3's flesh bit) | game | done | the material words; `rtcw_surface_words_test` |
| s.nodraw | surface nodraw (0x80) | not drawn | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.hint | surface hint (0x100) | a vis hint | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.skip | surface skip (0x200) | ignored | engine | not-taken | no word of a material script gives it and nothing reads it: a map compiler's mark |
| s.nolightmap | surface nolightmap (0x400) | no lightmap | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.pointlight | surface pointlight (0x800) | lit by point lights | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.metal | surface metal (0x1000) | metal footsteps | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.nosteps | surface nosteps (0x2000) | no footsteps | engine | done | `kits/bsp/material_general.cpp`, `kits/gen3/contents.hpp`; tests/gen3_contents_test.cpp |
| s.nonsolid | surface nonsolid (0x4000) | does not collide | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.lightfilter | surface lightfilter (0x8000) | filters light in the bake | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.alphashadow | surface alphashadow (0x10000) | shadows by its alpha | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.nodlight | surface nodlight (0x20000) | no dynamic light | engine | done | `kits/bsp/material_general.cpp` (kept, read by no rules); tests/gen3_contents_test.cpp |
| s.wood | surface wood (0x40000) | wood footsteps and impacts | game | done | the material words; `rtcw_surface_words_test` |
| s.grass | surface grass (0x80000) | grass footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.gravel | surface gravel (0x100000) | gravel footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.glass | surface glass (0x200000) | glass footsteps and impacts | game | done | the material words; `rtcw_surface_words_test` |
| s.snow | surface snow (0x400000) | snow footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.roof | surface roof (0x800000) | roof footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.rubble | surface rubble (0x1000000) | rubble footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.carpet | surface carpet (0x2000000) | carpet footsteps | game | done | the material words; `rtcw_surface_words_test` |
| s.monsterslick | surface monsterslick (0x4000000) | slippery for AI only | game | done | the material words; `rtcw_surface_words_test`, `games/rtcw/defs/rtcw_move_ways.cpp` |
| s.monslick_dirs | surface monsterslick west/north/east/south (0x8000000 to 0x40000000) | slides AI in one direction | game | done | the material words; `rtcw_surface_words_test`, `games/rtcw/defs/rtcw_move_ways.cpp` |

## Bot library (engine half): settings, files, behaviour


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| bl.g_gametype | g_gametype 0 | the game type the bot library is told | engine | done | kits/gen3/bot_settings.cpp |
| bl.itemconfig | itemconfig items.c | the bots' item config file | engine | done | kits/gen3/bot_settings.cpp |
| bl.weaponconfig | weaponconfig weapons.c | the bots' weapon config file | engine | done | kits/gen3/bot_settings.cpp |
| bl.matchfile | matchfile match.c | the chat match templates file | engine | done | kits/gen3/bot_settings.cpp |
| bl.rchatfile | rchatfile rchat.c | the reply chat file | engine | done | kits/gen3/bot_settings.cpp |
| bl.rndfile | rndfile rnd.c | the random strings file | engine | done | kits/gen3/bot_settings.cpp |
| bl.synfile | synfile syn.c | the synonyms file | engine | done | kits/gen3/bot_settings.cpp |
| bl.nochat | nochat 0 | no bot chat | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_aaslinks | max_aaslinks 4096 | the most entity links in the bot map | engine | done | kits/gen3/bot_settings.cpp (6144 the shipped default; the game sets 4096) |
| bl.max_iteminfo | max_iteminfo 256 | the most item kinds | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_levelitems | max_levelitems 256 | the most items on a level | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_messages | max_messages 1024 | the most queued bot console messages | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_projectileinfo | max_projectileinfo 32 | the most projectile kinds | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_weaponinfo | max_weaponinfo 32 | the most weapon kinds | engine | done | kits/gen3/bot_settings.cpp |
| bl.maxclients | maxclients 128 | the clients the library tracks | engine | done | kits/gen3/bot_settings.cpp |
| bl.maxentities | maxentities 1024 (SP 2048) | the entities the library tracks | engine | done | kits/gen3/bot_settings.cpp (the game sets 2048 for SP) |
| bl.sv_gravity | sv_gravity 800 | the gravity reachability uses | engine | done | kits/gen3/bot_settings.cpp |
| bl.sv_step | sv_step 18 | the step height reachability uses | engine | done | kits/gen3/bot_settings.cpp |
| bl.sv_maxbarrier | sv_maxbarrier 32 | the highest barrier a jump clears | engine | done | kits/gen3/bot_settings.cpp |
| bl.max_routingcache | max_routingcache 4096 | the routing cache's size in KB | engine | missing | rank 3:  |
| bl.laserhook | laserhook 0 | the grapple is a laser | engine | missing | rank 3:  |
| bl.log | log 0 | the library writes botlib.log | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| bl.nooptimize | nooptimize 1 | the bot map is not optimized after loading | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| bl.force | forceclustering / forcereachability / forcewrite | rebuild clusters, reachability, write the bot map | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| bl.debug | memorydump / showcacheupdates / showmemoryusage | the library's debug prints | engine | not-taken | our design, as Quake III Arena's (q3-ledger-server.md): a developer-only switch for the original's internals |
| bl.mapchecksum | sv_mapChecksum | the map checksum the bot map must match | engine | done | `kits/gen3/botmap.cpp` (`fits`): a bot map made from another map file is not used, a fresh one is built; tests/shooters_edge_q3_botmap_test.cpp |
| bl.reloadchars | bot_reloadcharacters | reload bot characters each time | engine | done | kits/gen3/mod_bots_world.cpp |
| bl.aas.version | bot map EAAS version 8 | RTCW's bot map version | game | done | kits/gen3/aas.cpp (version 8) |
| bl.aas.two | two bot maps a level | maps/<map>_b0.aas and _b1.aas: one for each body size, switched by the game | game | done | `RtcwBotMaps` |
| bl.aas.funcbob | travel type func bob | an AI rides a bobbing platform | game | missing | rank 2:  |
| bl.aas.presence | presence none / normal / crouch | the two body sizes a bot map is built for | engine | done | kits/gen3/aas.hpp |
| bl.rcd | route cache file maps/<map>.rcd (MERC, version 15) | routes worked out ahead and kept beside the map | game | done | kits/gen3/aas_cache.hpp (read, checked, written, seeds routes) |
| bl.casts | SP: AI casts are bot clients | the single player enemies join as clients driven by the bot library | game | done | `rtcw_cast_join`; `rtcw_serve_test` |
| bl.prints | "Warning: ", "Error: ", "Fatal: ", "Exit: " | the library's message prefixes on the console | engine | not-taken | our own words: the bot library tells its caller what is wrong, and the game's server says it on its console |
| bl.setup_error | "Error: SV_BotLibSetup without SV_BotInitBotLib" | the library started before it was set up | engine | not-taken | our design: the library is set up with the bots, so it cannot be started before |
| bl.frame | the library's frame | the bot library steps once a server frame with the time | engine | done | kits/gen3/mod_bots.cpp |

## Game module calls (engine services a game module uses)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| gm.native | native game modules | qagame, cgame and ui are native libraries loaded by the engine, not bytecode | engine | done | the game's rules are linked in, as Quake II's: docs/goals/M77d.md, docs/porting/rules.md |
| gm.core | the Q3-shared calls | print, error, milliseconds, cvars, arguments, files, console commands, locate and link entities, traces, point contents, area portals, PVS, config strings, user info, server commands, snapshots, usercmds, bot library | engine | done | kits/gen3/module_core.cpp, mod_bots_calls.cpp |
| gm.capsule | capsule trace calls | traces and contact tests with a capsule | engine | done | games/shooters_edge/games/rtcw/server/rtcw_space.cpp instantiates space_trace_capsule, space_clip_capsule_to_entity, space_contact_capsule |
| gm.getTag | get tag | where a tag of an entity's model is | game | done | the server poses models itself; `rtcw_game_devices_test` (attachtotag) |
| gm.modelinfo | SP: get model info | the animation data a model carries | game | done | read off the models by the server; `rtcw_anim_table_test` |
| gm.movespeeds | SP: move speeds from the client | the client's measured animation move speeds | game | done | measured off the models by the server itself, `games/rtcw/defs/rtcw_anim_table.hpp` |
| gm.endgame | SP: end game | the campaign's end | game | done | the passage to the credits |
| gm.fs_copy | SP: copy file / rename file | file copy and rename for saves | game | done | saves are files of the save store |
| gm.aas_rtcw | the RTCW bot map calls | entity visible, attack spot within range, first visible point on a route, in field of vision, hide position, show route, blocking entity, current world, visible clients | game | done | `kits/gen3` and `games/rtcw/server/rtcw_campaign_cover`: attack spot, first point seen, hiding, blocking; `rtcw_campaign_cover_test` |
| gm.ea_rtcw | the RTCW bot action calls | reload, use and drop item, use and drop inventory, avoid-reach setup | game | missing | rank 2:  |
| gm.q3_only | Q3 calls RTCW lacks | area info, box areas, routing areas, action, file seek | engine | done | kits/gen3 (present; RTCW simply does not call them) |

## Masters, authorize and update servers


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| ms.master | masters | the server sends heartbeats to its masters; browsers ask them for servers | engine | done | games/shooters_edge/classic/protocol/masters.cpp, kits/gen3/browse.cpp |
| ms.hosts.sp | SP: master, update and authorize at gmistudios.com | the addresses the SP release names | game | missing | rank 3: the game names its masters (the hosts are gone) |
| ms.hosts.mp | MP: wolfmaster, wolfmotd, wolfauthorize at idsoftware.com | the addresses the MP release names | game | missing | rank 3:  |
| ms.interval | every 300 seconds | how often heartbeats go | engine | done | games/shooters_edge/classic/protocol/masters.cpp |
| ms.authorize | authorize server | checks CD keys for the server | engine | not-taken | our design: no CD keys |
| ms.update | MP: update servers au2rtcw1-5.activision.com | offers newer installers | engine | not-taken | our design: no auto-update |
| ms.motd | motd server | the message of the day for clients | engine | not-taken | our design: no motd server |
