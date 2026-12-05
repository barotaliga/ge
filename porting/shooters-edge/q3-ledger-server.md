# Quake III Arena ledger: the server and the common layer

Reference: repository niclaslindstedt/quake3, commit 7509b2878e4a1d4d3c876d75b6cb4f3c313e6333. This half: the server program and the layer it shares with the client (the channel, the message coding, the connectionless packets, the modules' interface, the common settings and commands, the file system's rules). Ours judged at origin/main.

Notes on scope: the system calls of the client game module and the menu module, and the platform's own network settings, are registered in folders this half was told not to read; they are named as single rows, not enumerated. A `verify:` in a note is a thing reading could not settle.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-04, against main `46493c8f7`: 349 (8 at rank 1, 87 at rank 2, 254 at rank 3; 211 of them are one gap, the game's own compiled module hosted).

## Server settings


Flags: S serverinfo, Y systeminfo, A archived, L latched to the next map, R read-only, I only at start, T never archived, C cheat.

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `cvar.dmflags` | `dmflags 0` (S) | The match's rule flags, told to browsers | done | games/shooters_edge/q3/server/q3_server.cpp |
| `cvar.fraglimit` | `fraglimit 20` (S) | Frags that end a match | done | games/shooters_edge/q3/server/q3_server.cpp |
| `cvar.timelimit` | `timelimit 0` (S) | Minutes that end a match | done | games/shooters_edge/q3/server/q3_server.cpp |
| `cvar.g_gametype` | `g_gametype 0` (S L) | The mode, taken at the next map; the map words force 2 (single player) or back to 0 | done | games/shooters_edge/q3/server/q3_server.cpp |
| `cvar.sv_keywords` | `sv_keywords ""` (S) | Free words a browser filters on; `demo` is put in front on a restricted install | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.protocol` | `protocol 68` (S R) | The protocol's number, told to browsers | done | games/shooters_edge/q3/net/q3_serve.cpp (server info key) |
| `cvar.mapname` | `mapname nomap` (S R) | The map being served | done | games/shooters_edge/q3/net/q3_serve.cpp (server info key) |
| `cvar.sv_privateclients` | `sv_privateClients 0` (S) | Slots kept for clients who give the private password; browsers are told the seats without them | done | games/shooters_edge/q3/net/q3_dedicated.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `cvar.sv_hostname` | `sv_hostname noname` (S A) | The server's name in browsers | missing | rank 3: the setting is there (engine/server/server.cpp) and is told, but unset it reads `server`, not `noname` |
| `cvar.sv_maxclients` | `sv_maxclients 8` (S L) | Client slots, taken at the next map (1 at least, 64 at most) | done | games/shooters_edge/q3/net/q3_dedicated.cpp, games/shooters_edge/q3/server/q3_server.cpp |
| `cvar.sv_maxrate` | `sv_maxRate 0` (S A) | A ceiling on every client's rate (raised to 1000 when set lower) | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_minping` | `sv_minPing 0` (S A) | Clients whose handshake took less are refused | done | `games/shooters_edge/q3/net/q3_dedicated.cpp`, `games/shooters_edge/q3/net/q3_net_server.cpp` (the handshake's round trip; the own network exempt) |
| `cvar.sv_maxping` | `sv_maxPing 0` (S A) | Clients whose handshake took more are refused | done | `games/shooters_edge/q3/net/q3_dedicated.cpp`, `games/shooters_edge/q3/net/q3_net_server.cpp` (the handshake's round trip; the own network exempt) |
| `cvar.sv_floodprotect` | `sv_floodProtect 1` (S A) | An active client's game commands held to one a second | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`flood_protect`) |
| `cvar.sv_cheats` | `sv_cheats 1` (Y R) | Whether cheat settings and commands work; `map` sets 0, `devmap` 1 | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`devmap` raises it, `map` lowers it; told in the system info) |
| `cvar.sv_serverid` | `sv_serverid 0` (Y R) | A number new at every map and restart, by which a client's messages name the level they know | done | games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `cvar.sv_pure` | `sv_pure 1` (Y) | Clients must prove they play out of the server's packs | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_paks` | `sv_paks ""` (Y R) | The ids of the packs a pure server loaded | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `cvar.sv_paknames` | `sv_pakNames ""` (Y R) | Their names | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `cvar.sv_referencedpaks` | `sv_referencedPaks ""` (Y R) | The ids of the packs the level used, which a client lacking them may fetch | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `cvar.sv_referencedpaknames` | `sv_referencedPakNames ""` (Y R) | Their names with the folder | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `cvar.rconpassword` | `rconPassword ""` (T) | The password of the remote console; empty turns it off | done | games/shooters_edge/q3/net/q3_dedicated.cpp (a synonym of the core's `rcon_password`, read when the server starts) |
| `cvar.sv_privatepassword` | `sv_privatePassword ""` (T) | The password that opens the reserved slots | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_fps` | `sv_fps 20` (T) | The rules' frames a second (under 1 is put to 10) | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_timeout` | `sv_timeout 200` (T) | Seconds of silence that drop a client | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`timeout_ms`) |
| `cvar.sv_zombietime` | `sv_zombietime 2` (T) | Seconds a dropped client's slot is kept for its last message | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`zombie_ms`) |
| `cvar.nextmap` | `nextmap ""` (T) | The command run when a match ends; set to `map_restart 0` at every map start | done | games/shooters_edge/q3/server/q3_server.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_allowdownload` | `sv_allowDownload 0` (S) | Whether a client may fetch a pack it lacks from the server | done | games/shooters_edge/q3/net/q3_dedicated.cpp: 0 by default as the game ships it; told in the server info (games/shooters_edge/q3/net/q3_serve.cpp) |
| `cvar.sv_master1` | `sv_master1 master.quake3arena.com` | The first master the server beats to | missing | decided 2026-12-05: default to our own master, not the original's; rank 3: the setting is there (games/shooters_edge/q3/net/q3_dedicated.cpp) but empty by default: no master unless named |
| `cvar.sv_master2` | `sv_master2 ""` (A) | Another master | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_master3` | `sv_master3 ""` (A) | Another master | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_master4` | `sv_master4 ""` (A) | Another master | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_master5` | `sv_master5 ""` (A) | Another master | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cvar.sv_reconnectlimit` | `sv_reconnectlimit 3` | Seconds before the same client may connect again | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`reconnect_ms`) |
| `cvar.sv_showloss` | `sv_showloss 0` | Debug: prints loss per client | not-taken | our design: nothing reads it in the reference either; ours: `showdrop` |
| `cvar.sv_padpackets` | `sv_padPackets 0` | Debug: empty operations added to every snapshot to test rates | done | games/shooters_edge/q3/net/q3_net_server.cpp (`pad_packets`) |
| `cvar.sv_killserver` | `sv_killserver 0` | Set to 1 (by the menu) the server shuts down at its next frame with `Server was killed.` | done | games/shooters_edge/q3/net/q3_dedicated.cpp; ours: everyone is let go with `Server was killed.` and the server stays up on its map (a server of ours always holds one) |
| `cvar.sv_mapchecksum` | `sv_mapChecksum ""` (R) | The loaded map's checksum | done | games/shooters_edge/q3/net/q3_dedicated.cpp (`told_state`) |
| `cvar.sv_lanforcerate` | `sv_lanForceRate 1` (A) | LAN clients get rate 99999 and a snapshot every frame | done | `games/shooters_edge/q3/net/q3_dedicated.cpp`, `games/shooters_edge/q3/net/q3_net_server.cpp` (`unpaced`) |
| `cvar.sv_strictauth` | `sv_strictAuth 1` (A) | Passed to the CD key service with each challenge | not-taken | our design: no CD key; accounts by tickets and login codes (docs/accounts.md) |
| `cvar.sv_running` | `sv_running 0` (R) | 1 while a server runs | done | games/shooters_edge/q3/net/q3_dedicated.cpp (`told_state`) |
| `cvar.sv_paused` | `sv_paused 0` (R) | 1 while a local game with one client is paused | done | games/shooters_edge/q3/net/q3_dedicated.cpp; always 0: a server of its own never pauses |
| `cvar.dedicated` | `dedicated 0` (L; 1 R in the dedicated program) | 0 a client, 1 a LAN server, 2 a server that beats to masters | not-taken | our design: sesv is the dedicated program and `sv_visibility lan\|invite\|listed` says who finds it (docs/servers.md) |
| `cvar.fs_game.sv` | `fs_game ""` (I Y) | The mod folder, told to clients so they switch to it | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the top of `--mod`/`sv_mod`'s folders), told in games/shooters_edge/q3/net/q3_serve.cpp |
| `cvar.sv_rankings` | `sv_enableRankings`, `sv_rankingsActive` | The global rankings service's switches (set by its own code, never registered at start) | not-taken | our design: accounts and match reports (docs/accounts.md); that service is no part of the release's server |
| `cvar.bot_enable` | `bot_enable 1` | Whether bots may be added (latched) | missing | rank 3: the window's server takes it (latched; games/shooters_edge/q3/server/q3_server.cpp) and a hosted mod sets it to 0; the dedicated server does not yet |
| `cvar.bot_developer` | `bot_developer 0` | Bot debug prints (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_debug` | `bot_debug 0` | Bot debug drawing (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_maxdebugpolys` | `bot_maxdebugpolys 2` | Debug polygons kept | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_groundonly` | `bot_groundonly 1` | Debug: only ground faces of areas shown | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_reachability` | `bot_reachability 0` | Debug: show reachabilities | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_highlightarea` | `bot_highlightarea 0` | Debug: an area to show | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_visualizejumppads` | `bot_visualizejumppads 0` | Debug: show jump pads (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_forceclustering` | `bot_forceclustering 0` | Rebuild the area file's clusters | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_forcereachability` | `bot_forcereachability 0` | Rebuild the area file's reachabilities | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_forcewrite` | `bot_forcewrite 0` | Write the area file again | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_aasoptimize` | `bot_aasoptimize 0` | Optimise the area file | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_saveroutingcache` | `bot_saveroutingcache 0` | Save the routing cache | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_thinktime` | `bot_thinktime 100` | Milliseconds between a bot's thoughts (cheat) | not-taken | our design (triage 2026-12-05): Our bots think on their own schedule and report through ge why; these knobs steer a library we do not host. |
| `cvar.bot_reloadcharacters` | `bot_reloadcharacters 0` | Read bot characters again each time | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_testichat` | `bot_testichat 0` | Test initial chats | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_testrchat` | `bot_testrchat 0` | Test reply chats | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_testsolid` | `bot_testsolid 0` | Debug: test solid areas (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_testclusters` | `bot_testclusters 0` | Debug: test clusters (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_fastchat` | `bot_fastchat 0` | Bots chat without typing delay | not-taken | our design (triage 2026-12-05): Our bots think on their own schedule and report through ge why; these knobs steer a library we do not host. |
| `cvar.bot_nochat` | `bot_nochat 0` | Bots never chat | missing | rank 3: no setting of this name |
| `cvar.bot_pause` | `bot_pause 0` | Bots stop thinking (cheat) | missing | rank 3: no setting of this name |
| `cvar.bot_report` | `bot_report 0` | A full report in capture the flag (cheat) | not-taken | our design (triage 2026-12-05): Our bots think on their own schedule and report through ge why; these knobs steer a library we do not host. |
| `cvar.bot_grapple` | `bot_grapple 0` | Bots use the grapple | missing | rank 3: no setting of this name |
| `cvar.bot_rocketjump` | `bot_rocketjump 1` | Bots rocket jump | missing | rank 3: no setting of this name |
| `cvar.bot_challenge` | `bot_challenge 0` | Harder bots | missing | rank 3: no setting of this name |
| `cvar.bot_minplayers` | `bot_minplayers 0` | Bots fill a team or the game up to this many | missing | rank 3: the window's server fills its room every ten seconds (games/shooters_edge/q3/server/q3_bot_fill.cpp, the `se-q3-fill` lab); the dedicated server does not yet |
| `cvar.bot_interbreedchar` | `bot_interbreedchar ""` | Breeding of bot characters (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_interbreedbots` | `bot_interbreedbots 10` | Breeding: bots used (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_interbreedcycle` | `bot_interbreedcycle 20` | Breeding: cycle (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |
| `cvar.bot_interbreedwrite` | `bot_interbreedwrite ""` | Breeding: file written (cheat) | not-taken | our design: bots are genres/shooterbots on their own navigation (docs/porting/bots.md); no area file, nothing to debug or breed by these names |

## Server operator commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `cmd.map` | `map <name>` | Starts a level with cheats off, bots kept; `Can't find map maps/<name>.bsp` when no pack has it | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cmd.devmap` | `devmap <name>` | The same with cheats on and bots dropped | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (cheats on for that map, off again at the next `map`); no bots to drop |
| `cmd.spmap` | `spmap <name>` | Starts a level in single-player mode: g_gametype 2, no warm-up, 8 slots, bots dropped | done | `games/shooters_edge/q3/net/q3_dedicated.cpp`: g_gametype 2 and no warm-up from the map, cheats off; the seats stay the ones the server opened with (the core's `sv_maxclients`); `map` and `devmap` then go back to free for all |
| `cmd.spdevmap` | `spdevmap <name>` | `spmap` (cheats stay off) | done | `games/shooters_edge/q3/net/q3_dedicated.cpp`: as `spmap`, cheats off |
| `cmd.map_restart` | `map_restart [seconds]` | Restarts the match in place; with a delay (5 by default, unless warm-up is on) clients see the countdown first; a changed sv_maxclients or g_gametype reloads the level instead (`variable change -- restarting.`) | done | the wait and its count on the warm-up's clock: games/shooters_edge/q3/net/q3_serve.cpp and games/shooters_edge/q3/server/q3_server.cpp (`ask_restart`); a waiting `sv_maxclients` or `g_gametype` starts the map again from its file: games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cmd.kick` | `kick <player name>` | Drops a player by name (`was kicked`); `kick all`, `kick allbots`; usage text; `Player <name> is not on the server`; `Cannot kick host player` | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (by name for a vote, the remote console and the rules; `all`); the terminal's own `kick` is still the core's, by seat |
| `cmd.clientkick` | `clientkick <client number>` | Drops a client by slot; `Bad slot number`, `Bad client slot`, `Client <n> is not active` | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cmd.banuser` | `banUser <player name>` | Reports a player's address to the CD key service as banned; `<name> was banned from coming back` | not-taken | our design: no CD key service; bans are `addip`/`removeip`/`listip` in the rules (games/shooters_edge/q3/server/q3_commands.cpp) and the core's ban list (engine/server/bans.hpp) |
| `cmd.banclient` | `banClient <client number>` | The same by slot | not-taken | our design: as `banUser` |
| `cmd.status` | `status` | Prints `map: <name>` and a row a client: num, score, ping (CNCT or ZMBI for those not in), name, lastmsg, address, qport, rate | done | games/shooters_edge/q3/net/q3_dedicated.cpp (`say_status`) |
| `cmd.serverinfo` | `serverinfo` | Prints `Server info settings:` and every server info key | done | games/shooters_edge/q3/net/q3_dedicated.cpp by the remote console; the terminal's own `serverinfo` (engine/console) lists the console's server settings |
| `cmd.systeminfo` | `systeminfo` | Prints `System info settings:` and every system info key | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` |
| `cmd.dumpuser` | `dumpuser <player name>` | Prints a player's whole user info under `userinfo`; `Usage: info <userid>` | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (our own words when no one has the name) |
| `cmd.heartbeat` | `heartbeat` | Beats to the masters now | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` |
| `cmd.killserver` | `killserver` | Shuts the server down, clients told `killserver` | done | games/shooters_edge/q3/net/q3_dedicated.cpp (`empty_server`); ours: the server stays up on its map, empty |
| `cmd.sectorlist` | `sectorlist` | Debug: counts the entities in each sector of the world | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.say` | `say <text>` (dedicated only) | A chat line to everyone from `console:` | done | the dedicated console sends `chat "console: <text>"` to everyone; nothing said, nothing sent (games/shooters_edge/q3/net/q3_dedicated.cpp) |
| `cmd.game-console` | any other word | Offered to the game module first; taken there it never reaches the console's own commands | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the rules' words: entitylist, forceteam, addip, removeip, listip, say) |

## Common settings


The platform's own network settings (the address, the port, the socks proxy) are registered outside the folders this half read; they are not listed. Ours: `net_ip`, `net_port` (engine/server).

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `cvar.com_zonemegs` | `com_zoneMegs 16` (L A) | Megabytes of the small-block memory zone | not-taken | our design: the C++ allocator; no fixed zones |
| `cvar.com_hunkmegs` | `com_hunkMegs 56` (L A) | Megabytes of the level's memory | not-taken | our design: the C++ allocator; no fixed hunk |
| `cvar.journal` | `journal 0` (I) | 1 records every event to a file, 2 plays the file back | not-taken | our design: the server's input log (`--log`, `--replay`, docs/servers.md) |
| `cvar.com_maxfps` | `com_maxfps 85` (A) | The client's frames a second at most | done | games/shooters_edge/q3/client/q3_cvars.cpp: the game's name for the window's `cl_maxfps`, a config's line sets it |
| `cvar.com_blood` | `com_blood 1` (A) | Whether blood and gibs show | done | games/shooters_edge/q3/client/q3_cvars.cpp |
| `cvar.developer` | `developer 0` (T) | Developer prints; also adds `error`, `crash`, `freeze` | done | games/shooters_edge/client/session.cpp (the window); the server's log channels (docs/debugging.md) |
| `cvar.logfile` | `logfile 0` (T) | 1 writes the console to qconsole.log, 2 flushed at every line | done | games/shooters_edge/client/console_log.cpp; the server: `con_logfile` (engine/server/main.cpp) |
| `cvar.timescale` | `timescale 1` (C Y) | Scales the clock; told to clients | missing | lift to the engine: row M85 (clean room); rank 3: not a setting of the Quake III server and not in its system info; verify the window's |
| `cvar.fixedtime` | `fixedtime 0` (C) | Every frame is this many milliseconds | missing | lift to the engine: row M85 (clean room); rank 3: no such setting on the Quake III module; verify the window's |
| `cvar.com_showtrace` | `com_showtrace 0` (C) | Prints the frame's trace counts | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.com_dropsim` | `com_dropsim 0` (C) | Drops a share of packets, to test | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.viewlog` | `viewlog 0` (C) | Shows the system console window (1 on a dedicated server) | not-taken | our design: the terminal is the server's console (engine/server/terminal.hpp) |
| `cvar.com_speeds` | `com_speeds 0` | Prints each frame's times: all, sv, ev, cl, gm, rf, bk | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.timedemo` | `timedemo 0` (C) | Plays a recording as fast as it draws and prints the rate | missing | lift to the engine: row M85 (clean room); rank 3: the window has a `timedemo` command (games/shooters_edge/client/demo_playback.cpp), not the setting |
| `cvar.com_cameramode` | `com_cameraMode 0` (C) | Lets the clock run scaled for camera scripts | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.cl_paused` | `cl_paused 0` (R) | 1 while the client asks for a pause; a local server with one client stops | missing | rank 3: the window's console has the name (games/shooters_edge/client/session.hpp); verify a Quake III local match pauses |
| `cvar.cl_running` | `cl_running 0` (R) | 1 while a client runs | done | games/shooters_edge/client/session.hpp |
| `cvar.com_buildscript` | `com_buildScript 0` | Makes every error fatal and loads every asset, for automated builds | not-taken | our design: tests and labs (docs/labs.md) |
| `cvar.com_introplayed` | `com_introplayed 0` (A) | Whether the intro film has been shown | missing | rank 3: no such setting; verify the window plays the intro once |
| `cvar.com_noerrorinterrupt` | `com_noErrorInterrupt 0` (Windows debug builds) | Stops a debugger break at an error | not-taken | our design: no meaning outside that debugger |
| `cvar.version` | `version "<program> <cpu> <date>"` (S R) | The program's version, told to browsers | missing | rank 3: the console's `version` is a command (engine/server/main.cpp); the key is not in the Quake III server info |
| `cvar.com_errormessage` | `com_errorMessage` | The last error's text, for the menu to show | missing | rank 3: no setting of this name; ours: `lasterror` (engine/console/console_more.cpp) |
| `cvar.ui_singleplayeractive` | `ui_singlePlayerActive 0` (set at start and at shutdown) | While on, the server answers no challenge and no info ask | missing | rank 3: no such setting; the dedicated server always answers |
| `cvar.cm_noareas` | `cm_noAreas 0` (C) | Debug: every area sees every other | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.cm_nocurves` | `cm_noCurves 0` (C) | Debug: curved surfaces do not collide | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.cm_playercurveclip` | `cm_playerCurveClip 1` (A C) | Players collide with curved surfaces | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.cm_debugsize` | `cm_debugSize 2` | Debug: the size curved collision is drawn for | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.showpackets` | `showpackets 0` (T) | Prints every datagram sent and received | done | games/shooters_edge/q3/net/q3_net_server.cpp (`channel_notes`), in our own words |
| `cvar.showdrop` | `showdrop 0` (T) | Prints datagrams lost or out of order | done | games/shooters_edge/q3/net/q3_net_server.cpp (`channel_notes`), in our own words |
| `cvar.net_qport` | `net_qport <random>` (I) | The number that names this client's channel behind a router | done | games/shooters_edge/q3/client/q3_net_cvars.cpp; 0 picks a new one at each join |
| `cvar.vm_game` | `vm_game 2` (A) | How the game module runs: 0 a native library, 1 interpreted, 2 compiled | not-taken | our design: the rules are a native C++ library of the module (docs/goals/M65g.md) |
| `cvar.vm_cgame` | `vm_cgame 2` (A) | The same for the client game module | not-taken | our design: the client game is native C++ (docs/goals/M65g.md) |
| `cvar.vm_ui` | `vm_ui 2` (A) | The same for the menu module | not-taken | our design: the menus are native C++ (docs/goals/M65g.md) |
| `cvar.fs_debug` | `fs_debug 0` | Prints where every file opened was found | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cvar.fs_copyfiles` | `fs_copyfiles 0` (I) | Copies every file read off the CD path to the base path | not-taken | our design: no CD path |
| `cvar.fs_cdpath` | `fs_cdpath <cd>` (I) | A second, read-only place the game's folders are looked for | not-taken | our design: no CD path; one install folder a game (docs/console.md § fs_) |
| `cvar.fs_basepath` | `fs_basepath <install>` (I) | Where the game's folders are | missing | rank 3: ours: `fs_basedir_q3` and `--root` (docs/console.md); this name is not a synonym |
| `cvar.fs_basegame` | `fs_basegame ""` (I) | A second base folder a mod builds on | not-taken | our design (triage 2026-12-05): fs_basegame already means 'which game is loaded'; a mod over a mod is --mod=A,B. cl_anonymous was never used by a server. |
| `cvar.fs_homepath` | `fs_homepath <home>` (I) | Where files are written | missing | rank 3: ours: `fs_homedir` (games/shooters_edge/client/take_in.cpp); this name is not a synonym |
| `cvar.fs_game` | `fs_game ""` (I Y) | The mod folder searched before the base one | missing | rank 3: ours: `-game <folder>` and `sv_mod` (engine/server/main.cpp); this name is not a synonym |
| `cvar.fs_restrict` | `fs_restrict ""` (I) | Demo mode: only the demo pack's files load | not-taken | our design: no demo product; the player's own packs (docs/shooters-edge.md) |

## Common commands


Judged on the dedicated server's console (sesv on the Quake III module) and, where a word is the window's too, noted.

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `cmd.cmdlist` | `cmdlist [match]` | Lists the commands, then `<n> commands` | done | engine/console/console_builtins.cpp |
| `cmd.exec` | `exec <file>` | Runs a config file (`.cfg` added); `execing <file>` or `couldn't exec <file>` | done | engine/console/console_builtins.cpp |
| `cmd.vstr` | `vstr <variable>` | Runs a setting's text as commands | done | `games/shooters_edge/q3/server/q3_lines.hpp`, run by `games/shooters_edge/q3/net/q3_dedicated.cpp` |
| `cmd.echo` | `echo <text>` | Prints its words | done | engine/console/console_builtins.cpp |
| `cmd.wait` | `wait [frames]` | Holds the rest of the buffer for that many frames (1) | missing | lift to the engine: row M85 (clean room); rank 3: `wait` holds one frame (engine/console/console_builtins.cpp); verify: a count after it |
| `cmd.toggle` | `toggle <variable>` | Turns a setting between 0 and 1 | done | engine/console/script.cpp |
| `cmd.set` | `set <variable> <value>` | Sets a setting, making it when new | done | engine/console/console_builtins.cpp |
| `cmd.sets` | `sets <variable> <value>` | Sets it and marks it for the server info | done | engine/console/console_more.cpp |
| `cmd.setu` | `setu <variable> <value>` | Sets it and marks it for the user info | done | engine/console/console_more.cpp |
| `cmd.seta` | `seta <variable> <value>` | Sets it and marks it to be saved | done | engine/console/console_builtins.cpp |
| `cmd.reset` | `reset <variable>` | Puts a setting back to its default | done | engine/console/console_builtins.cpp |
| `cmd.cvarlist` | `cvarlist [match]` | Lists settings with flag letters S U R I A L C, then the totals | done | engine/console/console_builtins.cpp |
| `cmd.cvar_restart` | `cvar_restart` | Puts every setting back to its default and forgets those a user made | missing | rank 3: ours: `resetall` (engine/console/console_more.cpp); this name is not a synonym |
| `cmd.cvar-print` | `<variable>` alone | Prints `"name" is:"value" default:"value"` and a latched value | done | engine/console/cvar.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cmd.cvar-set` | `<variable> <value>` | Sets it; refusals: `is read only.`, `is write protected.`, `is cheat protected.`, `will be changed upon restarting.` | done | engine/console/cvar.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp (our words) |
| `cmd.path` | `path` | Prints the search path: each pack with its file count and whether it is on the pure list, each folder, the open handles | done | the dedicated server's console lists the search path, the source searched first at the top (games/shooters_edge/q3/net/q3_dedicated.cpp) |
| `cmd.dir` | `dir <directory> [extension]` | Lists a folder of the game | done | the dedicated server's console answers it over the classic file words (games/shooters_edge/classic/content/fs_words.hpp) |
| `cmd.fdir` | `fdir <filter>` | Lists the files matching a filter, then `<n> files listed` | done | the dedicated server's console answers it over the classic file words; the count line is `<n> files listed` |
| `cmd.touchfile` | `touchFile <file>` | Opens a file and closes it, so its pack counts as used | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.meminfo` | `meminfo` | Prints the memory zones' totals and marks | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.zonelog` | `zonelog` (debug builds) | Writes the zone's blocks to a log | not-taken | our design: no memory zones |
| `cmd.hunklog` | `hunklog` (debug builds) | Writes the level memory's blocks to a log | not-taken | our design: no hunk |
| `cmd.hunksmalllog` | `hunksmalllog` (debug builds) | The same, merged by caller | not-taken | our design: no hunk |
| `cmd.error` | `error [fatal]` (developer) | Raises a test error: `Testing drop error` or, with a word, `Testing fatal error` | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.crash` | `crash` (developer) | Writes through a null pointer | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.freeze` | `freeze <seconds>` (developer) | Hangs the program that long | not-taken | our design (triage 2026-12-05): Developer-only switches for the original's internals; ours answer the same questions better (engine/prof, the simulated network, whereis, gpustats, the lab kit). |
| `cmd.quit` | `quit` | Shuts the server down (`Server quit`), then the program | done | engine/server/main.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `cmd.changevectors` | `changeVectors` | Debug: prints how often each player-state field was sent | not-taken | our design: the reference counts nothing for it, so it prints nothing |
| `cmd.writeconfig` | `writeconfig <filename>` | Writes binds and saved settings to a file (`.cfg` added); `Writing <file>.` | done | engine/console/console_more.cpp |
| `cmd.vmprofile` | `vmprofile` | Prints the game module's time by function | missing | rank 3: no such word; no Quake III module runs |
| `cmd.vminfo` | `vminfo` | Lists the loaded modules: native, compiled or interpreted, and their sizes | missing | rank 3: no such word; no Quake III module runs |
| `cmd.in_restart` | `in_restart` (registered by the platform, outside this half's folders) | Starts the input devices again | done | games/shooters_edge/client/window_cvars.cpp |
| `cmd.buffer` | the command buffer | Lines split at `;` and newlines outside quotes; `//` ends a line; 16384 bytes, `Cbuf_AddText: overflow` past it | done | engine/console/lex.cpp, engine/console/console.cpp |
| `cmd.forward` | an unknown word | A setting's name is a setting; else the client game, the game, the menu get it; else a client sends it to the server | done | engine/console/console.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |

## Connectionless packets


Each is four 0xFF bytes and plain text. `getservers`, `getserversResponse` and `keyAuthorize` are sent or read by the client program, outside the folders this half read; they are listed because the task names them, judged on our tree alone.

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `oob.getchallenge` | `getchallenge` (client to server) | Asks for a challenge number for this address; ignored in single player | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `oob.challengeresponse` | `challengeResponse <number>` (server to client) | The challenge the connect must carry | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours may add `native` after it to offer the native link, games/shooters_edge/q3/net/q3_host.cpp) |
| `oob.connect` | `connect "<user info>"` (client to server) | Asks for a slot; the text after the word is packed with the adaptive code; the info carries protocol, challenge, qport | done | games/shooters_edge/q3/server/q3_oob.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `oob.connectresponse` | `connectResponse` (server to client) | The slot is taken; the channel is open | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `oob.print` | `print\n<text>` (server to client) | A refusal's words, or a remote console's output | done | games/shooters_edge/q3/net/q3_net_server.cpp (refusals); remote console output: see `oob.rcon` |
| `oob.disconnect` | `disconnect` (server to client) | Sent to an address whose channel datagram matches no client; a `disconnect` sent TO a server is ignored | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `oob.getinfo` | `getinfo [challenge]` (browser to server) | Asks for the short info | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_browse.cpp |
| `oob.inforesponse` | `infoResponse\n<info>` (server to browser) | The short info string | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `oob.getstatus` | `getstatus [challenge]` (browser to server) | Asks for the whole server info and the players | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_browse.cpp |
| `oob.statusresponse` | `statusResponse\n<info>\n<players>` (server to browser) | The server info with the challenge, then `<score> <ping> "<name>"` a line | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `oob.rcon` | `rcon <password> <command>` (admin to server) | Runs a console line on the server, its prints sent back in `print` packets; at most one every 500 ms; `No rconpassword set on the server.`, `Bad rconpassword.` | done | games/shooters_edge/q3/net/q3_net_server.cpp (`take_rcon`, `q3_server_rcon_answer`), run by games/shooters_edge/q3/net/q3_dedicated.cpp |
| `oob.heartbeat` | `heartbeat QuakeArena-1\n` (server to master) | Tells a master the server is up; the master then asks `getinfo` | done | games/shooters_edge/q3/net/q3_browse.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `oob.getipauthorize` | `getIpAuthorize <challenge> <ip> <game> 0 <strict>` (server to the CD key service) | Asks whether the client at that address holds a valid key | not-taken | our design: no CD key; accounts (docs/accounts.md) |
| `oob.ipauthorize` | `ipAuthorize <challenge> <accept\|demo\|unknown\|deny> [reason]` (CD key service to server) | The answer: accept sends the challenge, the others a refusal | not-taken | our design: no CD key |
| `oob.banuser` | `banUser <ip>` (server to the CD key service) | Reports an address as banned | not-taken | our design: no CD key service; our own ban list (engine/server/bans.hpp) |
| `oob.keyauthorize` | `getKeyAuthorize` / `keyAuthorize` (client and the CD key service) | The client's half of the key check | not-taken | our design: no CD key |
| `oob.getservers` | `getservers <protocol> [empty] [full]` (browser to master) | Asks a master for its list | done | games/shooters_edge/q3/net/q3_list.cpp |
| `oob.getserversresponse` | `getserversResponse` and packed addresses (master to browser) | The master's list, six bytes a server between `\` marks | done | games/shooters_edge/q3/net/q3_list.cpp |
| `oob.unknown` | any other word | Ignored (a developer print: `bad connectionless packet`) | done | games/shooters_edge/q3/net/q3_net_server.cpp |

## Server-to-client message kinds and the server's own commands


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `svc.bad` | operation 0 (bad) | Never sent; a reader that meets it has lost the stream | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.nop` | operation 1 (no operation) | Skipped; the padding `sv_padPackets` adds | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.gamestate` | operation 2 (game state) | The level's config strings and baselines, then the client's number and the checksum feed | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.configstring` | operation 3 (config string) | Inside a game state: an index (16 bits) and a big string | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.baseline` | operation 4 (baseline) | Inside a game state: an entity's state as a delta from zeros | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.servercommand` | operation 5 (server command) | A sequence (32) and a string for the client game; repeated until acknowledged | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.download` | operation 6 (download) | A block of a file: its number, the size with block 0 (-1 and a reason: refused), its length and bytes | done | games/shooters_edge/q3/server/q3_server_message.cpp, games/shooters_edge/q3/net/q3_packs.cpp |
| `svc.snapshot` | operation 7 (snapshot) | The server's time, the delta base, the flags, the area bits, the player's state, the entities | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.eof` | operation 8 (end) | Ends a message | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svc.head` | every message's first 32 bits | The last client command the server took | done | games/shooters_edge/q3/server/q3_server_message.cpp |
| `svcmd.print` | `print "<text>"` | A line for the client's console: a drop told to everyone as `<name>^7 <reason>`, the server's last words | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `svcmd.disconnect` | `disconnect "<reason>"` | Sent to a client being dropped; bare at shutdown | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `svcmd.cs` | `cs <index> "<text>"` | A config string that changed mid-level | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `svcmd.bcs` | `bcs0`, `bcs1`, `bcs2 <index> "<piece>"` | A config string of 1000 characters or more, in pieces: first, middle, last | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `svcmd.map_restart` | `map_restart` | Tells each client the match starts again in place | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `svcmd.chat` | `chat "console: <text>"` | The console's `say` | done | the console's `say` is the dedicated server's own word, ahead of the rules (games/shooters_edge/q3/net/q3_dedicated.cpp) |

## Client-to-server message kinds and the commands the server itself takes


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `clc.bad` | operation 0 (bad) | Never sent | done | games/shooters_edge/q3/server/q3_client_message.cpp |
| `clc.nop` | operation 1 (no operation) | Skipped | done | games/shooters_edge/q3/server/q3_client_message.cpp |
| `clc.move` | operation 2 (moves, deltas wanted) | A count (1 to 32) and that many keyed commands; the next snapshot may be a delta from the message acknowledged | done | games/shooters_edge/q3/server/q3_client_message.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `clc.movenodelta` | operation 3 (moves, no delta) | The same; the next snapshot is to be whole | done | games/shooters_edge/q3/server/q3_client_message.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `clc.clientcommand` | operation 4 (client command) | A sequence (32) and a string; repeated until acknowledged | done | games/shooters_edge/q3/server/q3_client_message.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `clc.eof` | operation 5 (end) | Ends a message; any other byte prints `WARNING: bad command byte for client <n>` | done | games/shooters_edge/q3/server/q3_client_message.cpp |
| `clc.head` | every message's first 96 bits | The server id the client knows, the newest server message it has, the newest server command it has | done | games/shooters_edge/q3/server/q3_client_message.cpp |
| `clcmd.userinfo` | `userinfo "<info>"` | The client's new user info; the server reads name, rate, snaps, handicap and keeps `ip`, then tells the game | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.disconnect` | `disconnect` | The client leaves: dropped with `disconnected` | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.cp` | `cp <server id> <client game sum> <menu sum> @ <sums...> <coded count>` | The proof of the packs on a pure server | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_packs.cpp |
| `clcmd.vdr` | `vdr` | Forgets the proof (the client restarted its files) | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.download` | `download <pack name>` | Asks for a file in blocks | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.nextdl` | `nextdl <block>` | Acknowledges a block; the wrong number drops the client | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.stopdl` | `stopdl` | Abandons the download | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.donedl` | `donedl` | Downloads are done: the game state is sent again | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `clcmd.other` | any other string | Passed to the game module once the level runs | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_serve.cpp |

## The delta-coded states: counts and rules


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `delta.bits` | the bit stream | Values low bits first; the odd low bits plain, whole bytes through a fixed prefix code | done | games/shooters_edge/q3/server/q3_bits.cpp |
| `delta.oob-plain` | connectionless text | Plain bytes, no prefix code | done | games/shooters_edge/q3/server/q3_oob.cpp |
| `delta.connect-packed` | the connect packet | From byte 12 on packed with the adaptive code, unpacked by the server before it reads the line | done | games/shooters_edge/q3/server/q3_adaptive.cpp |
| `delta.string` | strings | Up to 1024 characters with the end (8192 for a big string); a byte above 127 and a percent sign become a full stop | done | games/shooters_edge/q3/server/q3_bits.cpp |
| `delta.entity.count` | entity state: 51 fields | A fixed table ordered by how often a field changes; widths 0 (float), 8, 10, 16, 19, 24, 32 bits | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.entity.number` | entity number | 10 bits before the delta; 1023 ends a snapshot's list | done | games/shooters_edge/q3/server/q3_delta.cpp, games/shooters_edge/q3/server/q3_server_message.cpp |
| `delta.entity.remove` | the remove bit | A 1 bit after the number removes the entity | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.entity.nochange` | the no-change bit | A 0 bit says nothing changed (written only when forced); an unchanged entity is otherwise left out | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.entity.last-changed` | the field count byte | How many leading fields of the table the delta covers: up to the last that changed | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.entity.zero` | the zero bit | A changed entity field first says whether its new value is zero; a zero sends nothing more | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.float.small` | floats as small integers | A float that is a whole number from -4096 to 4095 goes as a 0 bit and 13 bits (the number plus 4096); any other as a 1 bit and its 32 bits | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.int` | integer fields | The table's bit count; a negative count in the player's table means signed | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.baseline` | baselines | An entity new to a client is a delta from its baseline, taken after the level settled | done | games/shooters_edge/q3/server/q3_server_message.cpp, games/shooters_edge/q3/net/q3_serve.cpp |
| `delta.player.count` | player state: 48 fields | A fixed table; a count byte, then a changed bit a field; no zero bit | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.player.arrays` | the four lists | One bit for any change; then for stats, persistant values, ammo and powerups a bit, a 16-bit mask of the entries that changed, and those entries (16 bits each; powerups 32) | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.player.always` | the player's state is always sent | From zeros when the snapshot has no base | done | games/shooters_edge/q3/server/q3_delta.cpp, games/shooters_edge/q3/server/q3_server_message.cpp |
| `delta.usercmd.time` | a command's time | A 1 bit and 8 bits when under 256 ms past the one before, else a 0 bit and 32 bits | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.usercmd.fields` | a command's fields | Three angles (16 bits), forward, right, up (8), buttons (16), weapon (8), each behind a changed bit | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.usercmd.keyed` | keyed commands | A client's moves: one bit for any change, each value XORed with a key that starts from the command's time | done | games/shooters_edge/q3/server/q3_delta.cpp |
| `delta.usercmd.key` | the key | The level's checksum feed, XOR the server message acknowledged, XOR a hash of the server command acknowledged | done | games/shooters_edge/q3/server/q3_client_message.cpp |
| `delta.changevectors` | field statistics | The count of sends per player-state field `changeVectors` prints | not-taken | our design: the reference counts nothing for it |

## Info string keys


Only the keys the server and the common layer set themselves; the game module adds its own (the other reader's half).

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `info.server.dmflags` | `dmflags` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.fraglimit` | `fraglimit` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.timelimit` | `timelimit` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.g_gametype` | `g_gametype` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_keywords` | `sv_keywords` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp; told when not empty |
| `info.server.protocol` | `protocol` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.mapname` | `mapname` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_privateclients` | `sv_privateClients` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_hostname` | `sv_hostname` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_maxclients` | `sv_maxclients` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_maxrate` | `sv_maxRate` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_minping` | `sv_minPing` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_maxping` | `sv_maxPing` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_floodprotect` | `sv_floodProtect` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.sv_allowdownload` | `sv_allowDownload` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.server.version` | `version` | Server info (config string 0 and `getstatus`) | done | games/shooters_edge/q3/net/q3_serve.cpp; the dedicated server tells our program's name and version |
| `info.system.sv_cheats` | `sv_cheats` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.system.sv_serverid` | `sv_serverid` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `info.system.sv_pure` | `sv_pure` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `info.system.sv_paks` | `sv_paks` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `info.system.sv_paknames` | `sv_pakNames` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `info.system.sv_referencedpaks` | `sv_referencedPaks` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `info.system.sv_referencedpaknames` | `sv_referencedPakNames` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `info.system.timescale` | `timescale` | System info (config string 1): settings every client copies | missing | lift to the engine: row M85 (clean room); rank 3: not told; a client reads 1 |
| `info.system.fs_game` | `fs_game` | System info (config string 1): settings every client copies | done | games/shooters_edge/q3/net/q3_serve.cpp; the game's own client switches to the folder and fetches its packs |
| `info.getinfo.challenge` | `challenge` | `infoResponse`: The asker's word back | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.protocol` | `protocol` | `infoResponse`: 68 | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.hostname` | `hostname` | `infoResponse`: The server's name | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.mapname` | `mapname` | `infoResponse`: The map | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.clients` | `clients` | `infoResponse`: Clients in, the reserved slots' not counted | done | games/shooters_edge/q3/net/q3_browse.cpp (no reserved slots) |
| `info.getinfo.sv_maxclients` | `sv_maxclients` | `infoResponse`: The seats without the reserved ones | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.gametype` | `gametype` | `infoResponse`: The mode's number | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.pure` | `pure` | `infoResponse`: Whether files are checked | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.minping` | `minPing` | `infoResponse`: Only when set | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.maxping` | `maxPing` | `infoResponse`: Only when set | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getinfo.game` | `game` | `infoResponse`: The mod folder, when there is one | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getstatus.challenge` | `challenge` | `statusResponse`: the asker's word added to the server info | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.getstatus.demo` | `sv_keywords` gains `demo` | `statusResponse` on a restricted install | not-taken | our design: no demo product |
| `info.getstatus.players` | `<score> <ping> "<name>"` | `statusResponse`: a line a client connected, until the datagram is full | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `info.user.protocol` | `protocol` | User info, as the server reads it: Must be 68 at connect | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.challenge` | `challenge` | User info, as the server reads it: Must be the one this address was given | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.qport` | `qport` | User info, as the server reads it: Names the client's channel | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.name` | `name` | User info, as the server reads it: The name the server prints and lists | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.rate` | `rate` | User info, as the server reads it: Bytes a second, held to 1000..90000; 3000 when absent | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.snaps` | `snaps` | User info, as the server reads it: Snapshots a second, held to 1..30; 20 when absent | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.handicap` | `handicap` | User info, as the server reads it: Put to 100 when not 1..100 or longer than four characters | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.ip` | `ip` | User info, as the server reads it: Set by the server to the client's address (`localhost` for a local one) and kept through info changes | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `info.user.password` | `password` | User info, as the server reads it: Matched against the private password for a reserved slot (the game module reads it too) | done | games/shooters_edge/q3/net/q3_net_server.cpp (the reserved slots), the rules' own password beside it |

## Refusals, drops and the server's words, quoted exactly


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `msg.refuse.protocol` | `Server uses protocol version 68.` | Connect with another protocol number | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.refuse.challenge` | `No or bad challenge for address.` | Connect without the challenge given to that address | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.refuse.minping` | `Server is for high pings only` | The handshake was faster than sv_minPing | done | games/shooters_edge/q3/net/q3_net_server.cpp; ours says `This server takes high pings only.` |
| `msg.refuse.maxping` | `Server is for low pings only` | The handshake was slower than sv_maxPing | done | games/shooters_edge/q3/net/q3_net_server.cpp; ours says `This server takes low pings only.` |
| `msg.refuse.full` | `Server is full.` | No free slot | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.refuse.game` | the game module's own words | The game refused the client (a ban, a wrong password) | done | games/shooters_edge/q3/net/q3_net_server.cpp (admit), games/shooters_edge/q3/net/q3_serve.cpp |
| `msg.refuse.too-soon` | (no answer) | The same client connecting again inside sv_reconnectlimit seconds | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.refuse.notdemo` | `Server is not a demo server` | A demo client at a full server | not-taken | our design: no demo product, no CD key |
| `msg.refuse.awaiting` | `Awaiting CD key authorization` | The key service does not know the client yet | not-taken | our design: no CD key |
| `msg.refuse.inuse` | `Someone is using this CD Key` | The key service denied the client | not-taken | our design: no CD key |
| `msg.refuse.authreason` | the key service's own reason | Sent on in place of the two above when it gives one | not-taken | our design: no CD key |
| `msg.refuse.localfull` | `server is full on local connect` (a fatal error) | The local client finds no slot and not all are bots | missing | rank 3: the window's local match is not this server end; verify it cannot happen |
| `msg.drop.broadcast` | `print "<name>^7 <reason>\n"` | Every drop is told to everyone | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.drop.overflow` | `Server command overflow` | 64 commands the client never acknowledged | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.drop.timeout` | `timed out` | Silent for sv_timeout seconds | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.drop.disconnected` | `disconnected` | The client sent `disconnect` | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.drop.kicked` | `was kicked` | `kick`, `clientkick` | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `msg.drop.lost` | `Lost reliable commands` | A gap in the client's command sequence | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.drop.download` | `broken download` | A block acknowledged out of turn | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours: `The download lost its place`) |
| `msg.drop.unpure` | `Unpure client detected. Invalid .PK3 files referenced!` | A proof that fails on a pure server | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours: `This server checks game files, and yours differ from its own. ...`) |
| `msg.drop.cannot-validate` | `Cannot validate pure client!` | A move from a client whose proof failed | done | games/shooters_edge/q3/net/q3_net_server.cpp (a failed proof drops at once; an unproved client is held out) |
| `msg.drop.illegible` | `DEBUG: illegible client message` | Debug builds: a message with impossible acknowledgements; release builds ignore the message | done | games/shooters_edge/q3/net/q3_net_server.cpp (ignored, as a release build) |
| `msg.drop.onlybots` | `only bots on server` | A local client takes the last bot's slot when every slot is a bot's | missing | lift to the engine: row M85 (clean room); rank 3: no such rule |
| `msg.drop.botmap` | (an empty reason) | Bots dropped by `devmap` and the single-player map words | not-taken | our design (triage 2026-12-05): Our bots think on their own schedule and report through ge why; these knobs steer a library we do not host. |
| `msg.drop.reconnect` | (the game hears the old client leave) | The same client connecting again takes its old slot | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_serve.cpp |
| `msg.final.quit` | `Server quit` | Told to every client at `quit`, then `disconnect`, sent twice | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `msg.final.killed` | `Server was killed.` | At sv_killserver | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `msg.final.killserver` | `killserver` | At the `killserver` command | done | games/shooters_edge/q3/net/q3_dedicated.cpp |
| `msg.final.crashed` | `Server crashed: <error>` | An error that drops the level | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the fault's own text) |
| `msg.final.fatal` | `Server fatal crashed: <error>` | An error that ends the program | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the fault's own text) |
| `msg.final.timewrap` | `Restarting server due to time wrapping` | The server clock nears 2^31 ms: clients dropped, `vstr nextmap` run | done | games/shooters_edge/q3/net/q3_dedicated.cpp (`kClockEndMs`); the next map starts the clock from nothing |
| `msg.final.entitywrap` | `Restarting server due to numSnapshotEntities wrapping` | The count of entities ever sent nears 2^31 | not-taken | our design: the count of entities sent is 64 bits a client (games/shooters_edge/q3/net/q3_net_server.hpp) and never nears its end |
| `msg.final.nocd` | `Server didn't have CD` | The bots' data asks for the CD | not-taken | our design: no CD |
| `msg.dl.idpak` | `Cannot autodownload id pk3 file "<name>"` | A client asks for one of the game's own packs | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours: `"<name>" is part of the game itself and is not sent.`) |
| `msg.dl.missionpack` | `Cannot autodownload Team Arena file "<name>"` and `The Team Arena mission pack can be found in your local game store.` | A client asks for a mission pack's own pack | done | games/shooters_edge/q3/net/q3_net_server.cpp (the same words as for the base game's) |
| `msg.dl.disabled.pure` | `Could not download "<name>" because autodownloading is disabled on the server.` and `You will need to get this file elsewhere before you can connect to this pure server.` | sv_allowDownload 0 on a pure server | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours: `This server does not send files. Get "<name>" elsewhere and put it in the game folder.`) |
| `msg.dl.disabled.unpure` | the same first line and `The server you are connecting to is not a pure server, set autodownload to No in your settings and you might be able to join the game anyway.` | sv_allowDownload 0 on a server that checks nothing | done | games/shooters_edge/q3/net/q3_net_server.cpp: a server that sends no files and checks none adds that the player may turn downloads off (cl_allowDownload 0) and join without the pack |
| `msg.dl.notfound` | `File "<name>" not found on server for autodownloading.` | The server has no such file | done | games/shooters_edge/q3/net/q3_net_server.cpp (ours: `The server does not hold "<name>".`) |
| `msg.rcon.nopassword` | `No rconpassword set on the server.` | `rcon` while rconPassword is empty | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.rcon.bad` | `Bad rconpassword.` | `rcon` with the wrong password | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `msg.con.rcon` | `Rcon from <address>:` / `Bad rcon from <address>:` and the line | Printed on the server's console for every remote line | done | games/shooters_edge/q3/net/q3_net_server.cpp (one line each, the sender and the line) |
| `msg.con.nomap` | `Can't find map maps/<name>.bsp` | `map` with a name no pack has; the match goes on | done | games/shooters_edge/q3/net/q3_dedicated.cpp (ours: `There is no map "<name>" in the game's packs.`) |
| `msg.con.notrunning` | `Server is not running.` | An operator command before any map | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the server never runs without a map) |
| `msg.con.noplayer` | `No player specified.` / `Player <name> is not on the server` | `kick`, `banUser`, `dumpuser` with no or an unknown name | done | `kick` and `dumpuser` by name say "No player here is named <name>." and `kick` with no name says which word takes a slot (games/shooters_edge/q3/net/q3_dedicated.cpp); `banUser` is not a word |
| `msg.con.badslot` | `Bad slot number: <text>` / `Bad client slot: <n>` / `Client <n> is not active` | `clientkick`, `banClient` with a bad slot | done | games/shooters_edge/q3/net/q3_dedicated.cpp (ours: `No client sits in slot <n>.`) |
| `msg.con.hostkick` | `Cannot kick host player` (told to everyone) | `kick` on the local client | missing | rank 3: no local client on the dedicated server; verify the window's |
| `msg.con.hitch` | `Hitch warning: <n> msec frame time` | A dedicated server's frame took over 500 ms | done | engine/server/pace.cpp, printed by every dedicated server's realtime loop (engine/server/main.cpp); seen on the Quake III server: a 2 s stop printed `Hitch warning: 2006 msec frame time` |
| `msg.con.master` | `Resolving <name>`, `<name> resolved to <address>`, `Couldn't resolve address: <name>`, `Sending heartbeat to <name>` | The masters' names looked up and each beat | done | games/shooters_edge/q3/net/q3_dedicated.cpp: in our words: the master looked up, where it is or that it was not found, and each beat told (`beat`) |
| `msg.con.connect` | `Client <n> connecting with <ms> challenge ping`, `<address>:reconnect` | Printed at every connect | done | games/shooters_edge/q3/net/q3_net_server.cpp: in our words, "Client <n> connecting, its challenge answered in <ms> ms." and "<address> connects again.", told to the console (games/shooters_edge/q3/net/q3_dedicated.cpp) |
| `msg.con.download` | `clientDownload: <n> : begining "<file>"`, `... completed`, `... cannot download id pk3 files`, `... download disabled`, `... file not found on server` | A download's progress on the server's console | done | games/shooters_edge/q3/net/q3_net_server.cpp: in our words: a pack's sending begun, its refusal with the reason, and the client's having it; told to the console (games/shooters_edge/q3/net/q3_dedicated.cpp) |
| `msg.con.overflow` | `WARNING: msg overflowed for <name>` | A snapshot that did not fit; the message is sent empty | not-taken | our design (triage 2026-12-05): The core runs a stall step by step and stops adding entities before a message fills, so these lines never have a cause. |
| `msg.con.purewarn` | `WARNING: sv_pure set but no PK3 files loaded` | A pure server with no packs | done | games/shooters_edge/q3/net/q3_dedicated.cpp: in our words, when no pack holds the game's two programs the console is told clients' files are not checked (`tell_packs`) |
| `msg.con.broadcast` | `broadcast: <text>` | A dedicated server prints every `print` it sends to all | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the rules' prints are said on the console) |

## System calls a game module may make


The call names as the module's public list gives them, in the server's order. A mod folder's own compiled module plays as the rules on the window's server (games/shooters_edge/q3/server/q3_mod_host.cpp, M65s); the base game's rules are ours in C++ (games/shooters_edge/q3/server).

| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `trap.g.print` | `G_PRINT` | Print text on the server's console | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.error` | `G_ERROR` | Stop the level with an error text | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.milliseconds` | `G_MILLISECONDS` | The machine's millisecond clock | done | games/shooters_edge/q3/server/q3_mod_host.cpp: the level's clock, so a run repeats |
| `trap.g.cvar_register` | `G_CVAR_REGISTER` | Register a setting with its default and flags, bound to a record in the module | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.cvar_update` | `G_CVAR_UPDATE` | Refresh a bound setting's record | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.cvar_set` | `G_CVAR_SET` | Set a setting | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.cvar_variable_integer_value` | `G_CVAR_VARIABLE_INTEGER_VALUE` | A setting's whole number | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.cvar_variable_string_buffer` | `G_CVAR_VARIABLE_STRING_BUFFER` | A setting's text | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.argc` | `G_ARGC` | How many words the current command has | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.argv` | `G_ARGV` | One word of the current command | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.send_console_command` | `G_SEND_CONSOLE_COMMAND` | Add text to the server's command buffer (now, next, or at its end) | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.fs_fopen_file` | `G_FS_FOPEN_FILE` | Open a game file to read, write or append | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.fs_read` | `G_FS_READ` | Read from an open file | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.fs_write` | `G_FS_WRITE` | Write to an open file | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.fs_fclose_file` | `G_FS_FCLOSE_FILE` | Close a file | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.fs_getfilelist` | `G_FS_GETFILELIST` | List the files of a folder with an extension | done | the host lists a folder's files ending the extension, packed each with its zero while they fit; the dedicated server lists the search path's, names in lower case (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.fs_seek` | `G_FS_SEEK` | Move in an open file | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.locate_game_data` | `G_LOCATE_GAME_DATA` | Tell the server where the module keeps its entities and clients, and their sizes | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.drop_client` | `G_DROP_CLIENT` | Drop a client with a reason | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.send_server_command` | `G_SEND_SERVER_COMMAND` | Send a command to one client or to all, until acknowledged | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.linkentity` | `G_LINKENTITY` | Put an entity in the world for traces, touches and snapshots | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.unlinkentity` | `G_UNLINKENTITY` | Take it out | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.entities_in_box` | `G_ENTITIES_IN_BOX` | The entities whose boxes touch a box | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.entity_contact` | `G_ENTITY_CONTACT` | Whether a box touches an entity's shape | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.entity_contactcapsule` | `G_ENTITY_CONTACTCAPSULE` | The same with a capsule | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trace` | `G_TRACE` | Sweep a box through the world and its entities | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.tracecapsule` | `G_TRACECAPSULE` | Sweep a capsule | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.point_contents` | `G_POINT_CONTENTS` | What a point is in | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.set_brush_model` | `G_SET_BRUSH_MODEL` | Give an entity one of the map's brush models, with its bounds | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.in_pvs` | `G_IN_PVS` | Whether two points may see each other, through open areas | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.in_pvs_ignore_portals` | `G_IN_PVS_IGNORE_PORTALS` | The same, doors ignored | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.set_configstring` | `G_SET_CONFIGSTRING` | Set a config string, told to clients | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.get_configstring` | `G_GET_CONFIGSTRING` | Read one | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.set_userinfo` | `G_SET_USERINFO` | Set a client's user info | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.get_userinfo` | `G_GET_USERINFO` | Read it | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.get_serverinfo` | `G_GET_SERVERINFO` | The server info string | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.adjust_area_portal_state` | `G_ADJUST_AREA_PORTAL_STATE` | Open or close the area portal a door stands in | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.areas_connected` | `G_AREAS_CONNECTED` | Whether two areas are joined | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.bot_allocate_client` | `G_BOT_ALLOCATE_CLIENT` | Take a client slot for a bot | missing | judged call by call in row M83a; rank 2: answers that no slot is free: the bot library is not hosted, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.bot_free_client` | `G_BOT_FREE_CLIENT` | Give it back | missing | judged call by call in row M83a; rank 2: as above: no bot slot is ever given |
| `trap.g.get_usercmd` | `G_GET_USERCMD` | A client's last command | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.get_entity_token` | `G_GET_ENTITY_TOKEN` | The next token of the map's entity text | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.debug_polygon_create` | `G_DEBUG_POLYGON_CREATE` | Debug: make a polygon to draw | done | games/shooters_edge/q3/server/q3_mod_host.cpp: answers 0, nothing is drawn on a server |
| `trap.g.debug_polygon_delete` | `G_DEBUG_POLYGON_DELETE` | Debug: remove it | done | games/shooters_edge/q3/server/q3_mod_host.cpp: nothing to remove |
| `trap.g.real_time` | `G_REAL_TIME` | The wall clock's date and time | done | games/shooters_edge/q3/server/q3_mod_host.cpp: the host's fixed date (Q3ModHost::date_seconds), so a run repeats |
| `trap.g.snapvector` | `G_SNAPVECTOR` | Round a vector's parts to whole numbers | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.botlib_setup` | `BOTLIB_SETUP` | Bot library: setup | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_shutdown` | `BOTLIB_SHUTDOWN` | Bot library: shutdown | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_libvar_set` | `BOTLIB_LIBVAR_SET` | Bot library: set | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_libvar_get` | `BOTLIB_LIBVAR_GET` | Bot library: get | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_pc_add_global_define` | `BOTLIB_PC_ADD_GLOBAL_DEFINE` | Bot library, the script reader: add global define | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_pc_load_source` | `BOTLIB_PC_LOAD_SOURCE` | Bot library, the script reader: load source | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_pc_free_source` | `BOTLIB_PC_FREE_SOURCE` | Bot library, the script reader: free source | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_pc_read_token` | `BOTLIB_PC_READ_TOKEN` | Bot library, the script reader: read token | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_pc_source_file_and_line` | `BOTLIB_PC_SOURCE_FILE_AND_LINE` | Bot library, the script reader: source file and line | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_start_frame` | `BOTLIB_START_FRAME` | Bot library: frame | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_load_map` | `BOTLIB_LOAD_MAP` | Bot library: map | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_updatentity` | `BOTLIB_UPDATENTITY` | Bot library: updatentity | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_test` | `BOTLIB_TEST` | Bot library: test | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_get_snapshot_entity` | `BOTLIB_GET_SNAPSHOT_ENTITY` | Bot library: snapshot entity | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_get_console_message` | `BOTLIB_GET_CONSOLE_MESSAGE` | Bot library: console message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_user_command` | `BOTLIB_USER_COMMAND` | Bot library: command | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_bbox_areas` | `BOTLIB_AAS_BBOX_AREAS` | Bot library, the area file: bbox areas | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_area_info` | `BOTLIB_AAS_AREA_INFO` | Bot library, the area file: area info | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_alternative_route_goal` | `BOTLIB_AAS_ALTERNATIVE_ROUTE_GOAL` | Bot library, the area file: alternative route goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_entity_info` | `BOTLIB_AAS_ENTITY_INFO` | Bot library, the area file: entity info | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_initialized` | `BOTLIB_AAS_INITIALIZED` | Bot library, the area file: initialized | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_presence_type_bounding_box` | `BOTLIB_AAS_PRESENCE_TYPE_BOUNDING_BOX` | Bot library, the area file: presence type bounding box | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_time` | `BOTLIB_AAS_TIME` | Bot library, the area file: time | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_point_area_num` | `BOTLIB_AAS_POINT_AREA_NUM` | Bot library, the area file: point area num | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_point_reachability_area_index` | `BOTLIB_AAS_POINT_REACHABILITY_AREA_INDEX` | Bot library, the area file: point reachability area index | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_trace_areas` | `BOTLIB_AAS_TRACE_AREAS` | Bot library, the area file: trace areas | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_point_contents` | `BOTLIB_AAS_POINT_CONTENTS` | Bot library, the area file: point contents | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_next_bsp_entity` | `BOTLIB_AAS_NEXT_BSP_ENTITY` | Bot library, the area file: next bsp entity | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_value_for_bsp_epair_key` | `BOTLIB_AAS_VALUE_FOR_BSP_EPAIR_KEY` | Bot library, the area file: value for bsp epair key | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_vector_for_bsp_epair_key` | `BOTLIB_AAS_VECTOR_FOR_BSP_EPAIR_KEY` | Bot library, the area file: vector for bsp epair key | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_float_for_bsp_epair_key` | `BOTLIB_AAS_FLOAT_FOR_BSP_EPAIR_KEY` | Bot library, the area file: float for bsp epair key | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_int_for_bsp_epair_key` | `BOTLIB_AAS_INT_FOR_BSP_EPAIR_KEY` | Bot library, the area file: int for bsp epair key | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_area_reachability` | `BOTLIB_AAS_AREA_REACHABILITY` | Bot library, the area file: area reachability | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_area_travel_time_to_goal_area` | `BOTLIB_AAS_AREA_TRAVEL_TIME_TO_GOAL_AREA` | Bot library, the area file: area travel time to goal area | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_enable_routing_area` | `BOTLIB_AAS_ENABLE_ROUTING_AREA` | Bot library, the area file: enable routing area | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_predict_route` | `BOTLIB_AAS_PREDICT_ROUTE` | Bot library, the area file: predict route | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_swimming` | `BOTLIB_AAS_SWIMMING` | Bot library, the area file: swimming | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_aas_predict_client_movement` | `BOTLIB_AAS_PREDICT_CLIENT_MOVEMENT` | Bot library, the area file: predict client movement | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_say` | `BOTLIB_EA_SAY` | Bot library, a bot's elementary action: say | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_say_team` | `BOTLIB_EA_SAY_TEAM` | Bot library, a bot's elementary action: say team | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_command` | `BOTLIB_EA_COMMAND` | Bot library, a bot's elementary action: command | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_action` | `BOTLIB_EA_ACTION` | Bot library, a bot's elementary action: action | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_gesture` | `BOTLIB_EA_GESTURE` | Bot library, a bot's elementary action: gesture | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_talk` | `BOTLIB_EA_TALK` | Bot library, a bot's elementary action: talk | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_attack` | `BOTLIB_EA_ATTACK` | Bot library, a bot's elementary action: attack | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_use` | `BOTLIB_EA_USE` | Bot library, a bot's elementary action: use | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_respawn` | `BOTLIB_EA_RESPAWN` | Bot library, a bot's elementary action: respawn | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_crouch` | `BOTLIB_EA_CROUCH` | Bot library, a bot's elementary action: crouch | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_up` | `BOTLIB_EA_MOVE_UP` | Bot library, a bot's elementary action: move up | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_down` | `BOTLIB_EA_MOVE_DOWN` | Bot library, a bot's elementary action: move down | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_forward` | `BOTLIB_EA_MOVE_FORWARD` | Bot library, a bot's elementary action: move forward | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_back` | `BOTLIB_EA_MOVE_BACK` | Bot library, a bot's elementary action: move back | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_left` | `BOTLIB_EA_MOVE_LEFT` | Bot library, a bot's elementary action: move left | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move_right` | `BOTLIB_EA_MOVE_RIGHT` | Bot library, a bot's elementary action: move right | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_select_weapon` | `BOTLIB_EA_SELECT_WEAPON` | Bot library, a bot's elementary action: select weapon | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_jump` | `BOTLIB_EA_JUMP` | Bot library, a bot's elementary action: jump | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_delayed_jump` | `BOTLIB_EA_DELAYED_JUMP` | Bot library, a bot's elementary action: delayed jump | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_move` | `BOTLIB_EA_MOVE` | Bot library, a bot's elementary action: move | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_view` | `BOTLIB_EA_VIEW` | Bot library, a bot's elementary action: view | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_end_regular` | `BOTLIB_EA_END_REGULAR` | Bot library, a bot's elementary action: end regular | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_get_input` | `BOTLIB_EA_GET_INPUT` | Bot library, a bot's elementary action: get input | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ea_reset_input` | `BOTLIB_EA_RESET_INPUT` | Bot library, a bot's elementary action: reset input | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_load_character` | `BOTLIB_AI_LOAD_CHARACTER` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): load character | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_character` | `BOTLIB_AI_FREE_CHARACTER` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free character | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_characteristic_float` | `BOTLIB_AI_CHARACTERISTIC_FLOAT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): characteristic float | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_characteristic_bfloat` | `BOTLIB_AI_CHARACTERISTIC_BFLOAT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): characteristic bfloat | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_characteristic_integer` | `BOTLIB_AI_CHARACTERISTIC_INTEGER` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): characteristic integer | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_characteristic_binteger` | `BOTLIB_AI_CHARACTERISTIC_BINTEGER` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): characteristic binteger | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_characteristic_string` | `BOTLIB_AI_CHARACTERISTIC_STRING` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): characteristic string | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_alloc_chat_state` | `BOTLIB_AI_ALLOC_CHAT_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): alloc chat state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_chat_state` | `BOTLIB_AI_FREE_CHAT_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free chat state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_queue_console_message` | `BOTLIB_AI_QUEUE_CONSOLE_MESSAGE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): queue console message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_remove_console_message` | `BOTLIB_AI_REMOVE_CONSOLE_MESSAGE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): remove console message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_next_console_message` | `BOTLIB_AI_NEXT_CONSOLE_MESSAGE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): next console message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_num_console_message` | `BOTLIB_AI_NUM_CONSOLE_MESSAGE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): num console message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_initial_chat` | `BOTLIB_AI_INITIAL_CHAT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): initial chat | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_num_initial_chats` | `BOTLIB_AI_NUM_INITIAL_CHATS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): num initial chats | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reply_chat` | `BOTLIB_AI_REPLY_CHAT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reply chat | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_chat_length` | `BOTLIB_AI_CHAT_LENGTH` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): chat length | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_enter_chat` | `BOTLIB_AI_ENTER_CHAT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): enter chat | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_chat_message` | `BOTLIB_AI_GET_CHAT_MESSAGE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get chat message | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_string_contains` | `BOTLIB_AI_STRING_CONTAINS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): string contains | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_find_match` | `BOTLIB_AI_FIND_MATCH` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): find match | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_match_variable` | `BOTLIB_AI_MATCH_VARIABLE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): match variable | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_unify_white_spaces` | `BOTLIB_AI_UNIFY_WHITE_SPACES` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): unify white spaces | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_replace_synonyms` | `BOTLIB_AI_REPLACE_SYNONYMS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): replace synonyms | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_load_chat_file` | `BOTLIB_AI_LOAD_CHAT_FILE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): load chat file | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_set_chat_gender` | `BOTLIB_AI_SET_CHAT_GENDER` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): set chat gender | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_set_chat_name` | `BOTLIB_AI_SET_CHAT_NAME` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): set chat name | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_goal_state` | `BOTLIB_AI_RESET_GOAL_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset goal state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_avoid_goals` | `BOTLIB_AI_RESET_AVOID_GOALS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset avoid goals | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_remove_from_avoid_goals` | `BOTLIB_AI_REMOVE_FROM_AVOID_GOALS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): remove from avoid goals | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_push_goal` | `BOTLIB_AI_PUSH_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): push goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_pop_goal` | `BOTLIB_AI_POP_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): pop goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_empty_goal_stack` | `BOTLIB_AI_EMPTY_GOAL_STACK` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): empty goal stack | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_dump_avoid_goals` | `BOTLIB_AI_DUMP_AVOID_GOALS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): dump avoid goals | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_dump_goal_stack` | `BOTLIB_AI_DUMP_GOAL_STACK` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): dump goal stack | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_goal_name` | `BOTLIB_AI_GOAL_NAME` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): goal name | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_top_goal` | `BOTLIB_AI_GET_TOP_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get top goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_second_goal` | `BOTLIB_AI_GET_SECOND_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get second goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_choose_ltg_item` | `BOTLIB_AI_CHOOSE_LTG_ITEM` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): choose ltg item | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_choose_nbg_item` | `BOTLIB_AI_CHOOSE_NBG_ITEM` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): choose nbg item | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_touching_goal` | `BOTLIB_AI_TOUCHING_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): touching goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_item_goal_in_vis_but_not_visible` | `BOTLIB_AI_ITEM_GOAL_IN_VIS_BUT_NOT_VISIBLE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): item goal in vis but not visible | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_level_item_goal` | `BOTLIB_AI_GET_LEVEL_ITEM_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get level item goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_next_camp_spot_goal` | `BOTLIB_AI_GET_NEXT_CAMP_SPOT_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get next camp spot goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_map_location_goal` | `BOTLIB_AI_GET_MAP_LOCATION_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get map location goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_avoid_goal_time` | `BOTLIB_AI_AVOID_GOAL_TIME` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): avoid goal time | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_set_avoid_goal_time` | `BOTLIB_AI_SET_AVOID_GOAL_TIME` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): set avoid goal time | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_init_level_items` | `BOTLIB_AI_INIT_LEVEL_ITEMS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): init level items | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_update_entity_items` | `BOTLIB_AI_UPDATE_ENTITY_ITEMS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): update entity items | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_load_item_weights` | `BOTLIB_AI_LOAD_ITEM_WEIGHTS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): load item weights | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_item_weights` | `BOTLIB_AI_FREE_ITEM_WEIGHTS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free item weights | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_interbreed_goal_fuzzy_logic` | `BOTLIB_AI_INTERBREED_GOAL_FUZZY_LOGIC` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): interbreed goal fuzzy logic | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_save_goal_fuzzy_logic` | `BOTLIB_AI_SAVE_GOAL_FUZZY_LOGIC` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): save goal fuzzy logic | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_mutate_goal_fuzzy_logic` | `BOTLIB_AI_MUTATE_GOAL_FUZZY_LOGIC` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): mutate goal fuzzy logic | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_alloc_goal_state` | `BOTLIB_AI_ALLOC_GOAL_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): alloc goal state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_goal_state` | `BOTLIB_AI_FREE_GOAL_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free goal state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_move_state` | `BOTLIB_AI_RESET_MOVE_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset move state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_add_avoid_spot` | `BOTLIB_AI_ADD_AVOID_SPOT` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): add avoid spot | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_move_to_goal` | `BOTLIB_AI_MOVE_TO_GOAL` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): move to goal | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_move_in_direction` | `BOTLIB_AI_MOVE_IN_DIRECTION` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): move in direction | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_avoid_reach` | `BOTLIB_AI_RESET_AVOID_REACH` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset avoid reach | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_last_avoid_reach` | `BOTLIB_AI_RESET_LAST_AVOID_REACH` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset last avoid reach | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reachability_area` | `BOTLIB_AI_REACHABILITY_AREA` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reachability area | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_movement_view_target` | `BOTLIB_AI_MOVEMENT_VIEW_TARGET` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): movement view target | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_predict_visible_position` | `BOTLIB_AI_PREDICT_VISIBLE_POSITION` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): predict visible position | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_alloc_move_state` | `BOTLIB_AI_ALLOC_MOVE_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): alloc move state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_move_state` | `BOTLIB_AI_FREE_MOVE_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free move state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_init_move_state` | `BOTLIB_AI_INIT_MOVE_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): init move state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_choose_best_fight_weapon` | `BOTLIB_AI_CHOOSE_BEST_FIGHT_WEAPON` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): choose best fight weapon | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_get_weapon_info` | `BOTLIB_AI_GET_WEAPON_INFO` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): get weapon info | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_load_weapon_weights` | `BOTLIB_AI_LOAD_WEAPON_WEIGHTS` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): load weapon weights | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_alloc_weapon_state` | `BOTLIB_AI_ALLOC_WEAPON_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): alloc weapon state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_free_weapon_state` | `BOTLIB_AI_FREE_WEAPON_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): free weapon state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_reset_weapon_state` | `BOTLIB_AI_RESET_WEAPON_STATE` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): reset weapon state | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.botlib_ai_genetic_parents_and_child_selection` | `BOTLIB_AI_GENETIC_PARENTS_AND_CHILD_SELECTION` | Bot library, a bot's mind (characters, chat, goals, moves, weapons, breeding): genetic parents and child selection | missing | judged call by call in row M83a; rank 3: the module is hosted; the bot library's calls answer 0 and `bot_enable` is 0, so a mod plays without bots (games/shooters_edge/q3/server/q3_mod_host.cpp) |
| `trap.g.trap_memset` | `TRAP_MEMSET` | Fill memory | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_memcpy` | `TRAP_MEMCPY` | Copy memory | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_strncpy` | `TRAP_STRNCPY` | Copy a string | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_sin` | `TRAP_SIN` | Sine | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_cos` | `TRAP_COS` | Cosine | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_atan2` | `TRAP_ATAN2` | Arc tangent of two | done | games/shooters_edge/q3/server/q3_mod_host.cpp: answered by the engine's own arc tangent |
| `trap.g.trap_sqrt` | `TRAP_SQRT` | Square root | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_matrixmultiply` | `TRAP_MATRIXMULTIPLY` | Multiply two 3 by 3 matrices | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_anglevectors` | `TRAP_ANGLEVECTORS` | Angles to forward, right and up | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_perpendicularvector` | `TRAP_PERPENDICULARVECTOR` | A vector at right angles to one | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_floor` | `TRAP_FLOOR` | Round down | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.g.trap_ceil` | `TRAP_CEIL` | Round up | done | games/shooters_edge/q3/server/q3_mod_host.cpp |

## The modules: loading and the calls the server makes into the game module


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `vm.g.init` | `GAME_INIT` | Start a level: the level's time, a random seed, whether it is a restart | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.shutdown` | `GAME_SHUTDOWN` | End a level, or restart it | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_connect` | `GAME_CLIENT_CONNECT` | A client asks in (first time or not, a bot or not); the answer is a refusal's words or nothing | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_begin` | `GAME_CLIENT_BEGIN` | A client enters the world | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_userinfo_changed` | `GAME_CLIENT_USERINFO_CHANGED` | A client's user info changed | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_disconnect` | `GAME_CLIENT_DISCONNECT` | A client left | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_command` | `GAME_CLIENT_COMMAND` | A client's command the server did not take itself | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.client_think` | `GAME_CLIENT_THINK` | A client's move to run | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.run_frame` | `GAME_RUN_FRAME` | A frame at the level's time | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.g.console_command` | `GAME_CONSOLE_COMMAND` | A console line the game may take | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.load.order` | `vm/qagame.qvm`, `vm/cgame.qvm`, `vm/ui.qvm` | A module loads as a native library when its setting is 0 and one is found, else from the packs as bytecode | done | a mod folder's own vm/qagame.qvm plays as the rules on the window's server and the dedicated server (games/shooters_edge/client/game_folder.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp, games/shooters_edge/q3/server/q3_mod_host.cpp); the base game's own is ours in C++; cgame and ui are the client ledger's |
| `vm.restart` | module restart at `map_restart` | The module's memory is loaded afresh and started with the restart flag | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `vm.badtrap` | `Bad game system trap: <n>` | An unknown call number stops the level | done | games/shooters_edge/q3/server/q3_mod_host.cpp: stops the match, the call's number named |
| `vm.shared-traps` | calls 100 to 111 | Memory, string and maths helpers every module kind shares | done | games/shooters_edge/q3/server/q3_mod_host.cpp |
| `trap.cg` | the client game module's system calls | What `cgame.qvm` may ask of the client | done | row M86a: a mod folder's module hosted on the compiled-module VM, every call answered (games/shooters_edge/q3/client/q3_cgame_host.cpp, q3_screen_module.cpp); sounds it starts not played yet (M86c) |
| `trap.ui` | the menu module's system calls | What `ui.qvm` may ask of the client | done | row M86b: a mod folder's module hosted in place of our pages (games/shooters_edge/q3/client/q3_ui_host.cpp, q3_hosted_menus.cpp); server lists, cinematics and the CD key answer as with none |

## Rules: the channel, the server, downloads, pure servers, files, start-up


| id | thing | what it is / does | status | ours / note |
| --- | --- | --- | --- | --- |
| `rule.chan.header` | a channel datagram | A 32-bit sequence; from a client a 16-bit qport after it | done | games/shooters_edge/q3/server/q3_channel.cpp |
| `rule.chan.pieces` | fragments | A message of 1300 bytes or more goes in pieces of 1300 that share a sequence with its top bit set, each with its start and length; a piece shorter than 1300 ends it | done | games/shooters_edge/q3/server/q3_channel.cpp |
| `rule.chan.pace` | one piece a turn | After the first, each piece goes when the client's rate allows, in place of a snapshot | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.chan.order` | old and repeated datagrams | A sequence not newer than the last is dropped; a gap is counted as lost | done | games/shooters_edge/q3/server/q3_channel.cpp |
| `rule.chan.mask` | the mask | Each message's bytes past its plain start are XORed with a key from the challenge, a sequence both ends know and the last command the other end holds | done | games/shooters_edge/q3/server/q3_channel.cpp |
| `rule.chan.qport` | a router that changes the port | A client is found by address and qport; its port is updated (`SV_PacketEvent: fixing up a translated port`) | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.chan.size` | sizes | A datagram 1400 bytes at most, a message 16384 | done | games/shooters_edge/q3/server/q3_channel.cpp, games/shooters_edge/q3/server/q3_bits.cpp |
| `rule.chan.stranger` | a channel datagram from nobody | Answered with a connectionless `disconnect` | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.chan.zombie` | a dropped client's datagrams | Its channel is kept in step so its last message can be sent again; nothing it says is read | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.challenge` | challenges | One a waiting address, 1024 remembered, the oldest replaced; a connect must carry its address's | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.challenge.lan` | LAN addresses | Answered at once; every other address waits on the CD key service, and is let in after 5 s without its answer | not-taken | our design: no CD key; every address is answered at once |
| `rule.sv.singleplayer` | single player | While g_gametype is 2 or the menu's single player is on, `getchallenge`, `getinfo` and `getstatus` are not answered | missing | rank 3: the dedicated server always answers; verify the window's local match |
| `rule.sv.reconnect` | connecting again | The same address and qport (or port) takes its old slot, at most once in sv_reconnectlimit seconds | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.private` | reserved slots | The first sv_privateClients slots go only to a connect whose `password` is sv_privatePassword | done | `games/shooters_edge/q3/net/q3_net_server.cpp` (`private_clients`, `private_password`) |
| `rule.sv.pinglimits` | ping limits | The time from challenge to connect is the client's ping for sv_minPing and sv_maxPing; LAN clients are never refused | done | a first connect is held to sv_minPing and sv_maxPing by the handshake's round trip, the server's own network never refused (games/shooters_edge/q3/net/q3_net_server.cpp) |
| `rule.sv.veto` | the game's word | The game module may refuse a connect with words, sent back as a `print` | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.beat-on-change` | beats on first and last | A heartbeat when the first client connects, when the server fills, and when the last leaves | done | games/shooters_edge/q3/net/q3_browse.cpp |
| `rule.sv.states` | a client's states | Free, connected, primed (the game state sent), active (its first move came), zombie | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.gamestate` | the game state | Sent when a connected client's message names another server id, and again when the client acknowledges messages past it yet names the old id | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.gamestate.restart` | moves from before a restart | A message naming the id before a `map_restart` is ignored, not answered with a game state | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.gamestate.download` | while downloading | A client fetching a file keeps its old server id undisturbed; `donedl` gets it the current game state | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.enter` | entering | The first move after a game state puts the client in the game | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.moves` | moves | 1 to 32 a message; one whose time is not past the last run is skipped; one later than the message's newest is from before a restart | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.commands` | client commands | Run once, in sequence; a repeat is skipped, a gap drops the client | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.flood` | flood protection | An active client's commands for the game are ignored for a second after each, the server's own words still run; off while a local client runs | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.reliable` | server commands | Kept until acknowledged, 64 at most; every message repeats the unacknowledged ones | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.cs` | config strings | 1024 of them; a change mid-level goes to every primed or active client; the server info is not sent to an entity flagged against it | done | changes go to every primed or active client, the server info's not to a player whose entity is flagged against it (games/shooters_edge/q3/net/q3_serve.cpp, q3_net_server.cpp) |
| `rule.sv.snapshot.base` | the delta base | The snapshot the client last acknowledged with a move that asked for deltas; whole when there is none, when it is 29 or more messages old, or when its entities left the ring | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.snapshot.flags` | snapshot flags | 1 held back by rate, 2 the client is not in the game, 4 flips at every level start and restart | done | games/shooters_edge/q3/server/q3_server_message.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.snapshot.areas` | area bits | The areas the player's area connects to, sent with every snapshot | done | games/shooters_edge/q3/net/q3_sight.cpp |
| `rule.sv.snapshot.vis` | what a client is sent | Linked entities in an area connected to the player's and in a cluster visible from the player's; the map's visibility decides | done | games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/net/q3_sight.cpp |
| `rule.sv.snapshot.noclient` | flag: never sent | An entity flagged so is left out | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.snapshot.single` | flags: one client only, all but one | Sent to, or kept from, the one client named | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.snapshot.mask` | flag: a mask of clients | Sent only to the clients (below 32) in a bit mask | done | an entity flagged for a mask goes only to the clients below 32 whose bits it holds (games/shooters_edge/q3/net/q3_serve.cpp) |
| `rule.sv.snapshot.broadcast` | flag: to everyone | Sent whatever the visibility | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.snapshot.portal` | flag: a portal | What is visible from the portal's far point is added, within its range when it has one | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.snapshot.order` | entity order | Rising number, each once, 1024 a snapshot at most | done | games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/server/q3_server_message.cpp |
| `rule.sv.snapshot.pace` | the pace | The next snapshot waits the longer of 1000/snaps ms and the time the last message takes at the client's rate (48 bytes of header counted, a message taken as 1500 at most) | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.snapshot.lan` | LAN and local clients | A snapshot every frame, whatever the rate | done | `games/shooters_edge/q3/net/q3_net_server.cpp` (`unpaced`: private and loopback addresses) |
| `rule.sv.snapshot.idle` | clients not in the game | An empty snapshot once a second, sooner while downloading | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.snapshot.bots` | bots | Their snapshots are built and never sent | done | games/shooters_edge/q3/net/q3_serve.cpp (a bot has no slot on the wire) |
| `rule.sv.ping` | a client's ping | The mean, over the last 32 messages acknowledged, of the time from sent to acknowledged; 999 at most and when not in the game; 0 for a bot; written into the player's state | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.timeout` | timeouts | sv_timeout seconds of silence drop a client (after five frames in a row); a zombie's slot is freed after sv_zombietime | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.sv.frame` | the server's frame | Game frames of 1000/sv_fps ms run on the time that passed; a dedicated server sleeps on its socket between them | done | games/shooters_edge/q3/net/q3_dedicated.cpp, games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.clamp` | a long frame | A dedicated server's frame is cut to 5 s (a local game's to 200 ms) | done | engine/server/pace.cpp: a dedicated server more than 5 s behind catches up 5 s and skips the rest (seen on the Quake III server: a 9 s stop left its clock 4 s behind the wall); the window's own server keeps its own step |
| `rule.sv.infostrings` | settings told as they change | A server info or system info setting changed mid-level updates config strings 0 and 1 at the next frame | done | games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `rule.sv.map` | a level's start | A new checksum feed and server id, the files restarted, the map loaded, the game started, three frames of 100 ms, baselines taken, the clients in asked again (not first time), one more frame, the packs told, a heartbeat | done | games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `rule.sv.map.clients` | clients across a map change | Kept connected and sent the new game state at their next message | done | games/shooters_edge/q3/net/q3_net_server.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `rule.sv.maxclients` | a new sv_maxclients | At the next map the slots are resized, never below the highest slot in use | done | games/shooters_edge/q3/net/q3_dedicated.cpp (latched; verify the floor) |
| `rule.sv.restart` | a restart in place | A new server id, the snapshot flag flipped, the game restarted, three frames, every client told `map_restart` and asked in again, one more frame; no new game state | done | games/shooters_edge/q3/net/q3_serve.cpp |
| `rule.sv.nextmap` | a match's end | The game runs `vstr nextmap`; `nextmap` is `map_restart 0` unless a config set another line | done | `games/shooters_edge/q3/net/q3_dedicated.cpp` (`next_map` runs what `nextmap` comes to; `sv_maprotation` wins when set) |
| `rule.sv.final` | the last words | At shutdown every client is sent a `print` and `disconnect` at once, twice | done | games/shooters_edge/q3/net/q3_dedicated.cpp, games/shooters_edge/q3/net/q3_host.cpp |
| `rule.sv.heartbeat` | heartbeats | Every 300 s to each of five masters (port 27950 unless named), only when `dedicated` is 2; two more at shutdown | done | games/shooters_edge/q3/net/q3_browse.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp (sent whenever a master is named) |
| `rule.sv.status-flood` | browser asks | Every `getinfo` and `getstatus` is answered | done | games/shooters_edge/q3/net/q3_browse.cpp (ours answers ten at once and ten a second, by design: docs/goals/M65v.md) |
| `rule.sv.rcon` | the remote console | One line every 500 ms from anyone; the output goes back in `print` packets of about 1000 bytes | done | games/shooters_edge/q3/net/q3_net_server.cpp (`rcon_gap_ms`, `kQ3RconPacket`) |
| `rule.sv.pause` | pause | A local game with one client stops while that client pauses | missing | rank 3: not this server end's; verify the window's local match |
| `rule.sv.bots` | bot clients | A bot takes a client slot with no channel; `map` keeps bots, `devmap` and the single-player words drop them | not-taken | our design (triage 2026-12-05): Our bots think on their own schedule and report through ge why; these knobs steer a library we do not host. |
| `rule.dl.blocks` | a download | Blocks of 2048 bytes numbered from 0, eight ahead of the last acknowledged; block 0 carries the file's size | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.dl.end` | the end | A block of length 0 ends the file | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.dl.again` | lost blocks | With the whole window sent and no acknowledgement for a second, the window goes again | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.dl.budget` | blocks a snapshot | As many as the client's rate allows between two snapshots, one at least | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.dl.never` | the game's own packs | `pak0` to `pak8` of `baseq3` and `missionpack` are never sent | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.dl.where` | where a file is looked for | By its name under the home, base and CD paths | done | games/shooters_edge/q3/net/q3_dedicated.cpp (the mounted packs) |
| `rule.dl.refusal` | a refusal | Block 0 with size -1 and the reason as a string | done | games/shooters_edge/q3/server/q3_server_message.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.pure.tell` | what a pure server tells | The ids and names of every pack it loaded; the packs the level used are told on every server | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.pure.referenced` | which packs count as used | A pack a file was read from, except by a shader script, a text, a config, a level picture, a bot or arena file or a menu; the game, client game and menu modules' packs marked apart | missing | rank 3: ours marks every pack that is not the game's own, the map's, and the two modules' (games/shooters_edge/q3/net/q3_packs.cpp); what was read is not followed |
| `rule.pure.touch` | the client game's pack | A dedicated pure server opens the client game module so its pack is among those told | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.pure.proof` | the proof | The client game's and the menus' pack sums first, an `@`, the sums of the packs it used, and a last number that folds them with the level's checksum feed and their count; no sum twice, none the server lacks | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.pure.stale` | an old proof | A proof naming a server id before the feed's is ignored | done | games/shooters_edge/q3/net/q3_packs.cpp, games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.pure.hold` | before the proof | A client is not let into the game until it proved itself; an active one that never did is sent the game state again | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.pure.feed` | the checksum feed | A new random number at every level start, in the game state | done | games/shooters_edge/q3/net/q3_net_server.cpp |
| `rule.pure.restart` | the server's own files | Restarted with the new feed at every level, so its packs' sums are folded with it | done | games/shooters_edge/q3/net/q3_packs.cpp |
| `rule.fs.order` | the search order | The mod folder, then the base-game setting's, then `baseq3`; in each the home path, the base path, the CD path; in a folder its `.pk3` files in falling name order before its loose files | done | games/shooters_edge/classic/content/profile.hpp, engine/vfs (no CD path) |
| `rule.fs.names` | file names | Case and slash direction ignored; `..` and `::` refused | done | engine/vfs (verify: `::`) |
| `rule.fs.pure-loose` | loose files on a pure connection | Only `.cfg`, `.menu`, `.game`, recordings and `.dat` may come from outside the packs | missing | rank 3: verify: what our client end reads loose while joined to a pure server |
| `rule.fs.restricted` | the demo's restriction | Without the product file only the demo pack loads (`Running in restricted demo mode.`, `Corrupted pak0.pk3`) | not-taken | our design: no demo product; the player's own packs (docs/shooters-edge.md) |
| `rule.fs.key` | the key file | Unreadable by the game once started | not-taken | our design: no CD key |
| `rule.fs.default` | `default.cfg` must exist | `Couldn't load default.cfg` ends the program | not-taken | our design: a missing config is skipped (docs/console.md § cfg files) |
| `rule.fs.badgame` | `Invalid game folder` | A mod folder without `default.cfg` falls back to the last good one | missing | rank 3: verify: a `-game` folder that does not exist |
| `rule.fs.write` | where files are written | Under the home path, in the mod folder | done | games/shooters_edge/client/take_in.cpp (fs_homedir), engine/server/main.cpp |
| `rule.com.plus` | the command line | `+` starts each console line; `+set` lines apply before the configs and again after | done | engine/server/main.cpp, engine/server/config.cpp |
| `rule.com.configs` | the configs at start | `default.cfg`, `q3config.cfg` (skipped by `safe`), `autoexec.cfg` | not-taken | our design: a dedicated server reads `server.cfg` in layers (docs/servers.md § The settings); the window's order is docs/console.md § cfg files |
| `rule.com.safe` | `safe` and `cvar_restart` on the command line | Start without the saved config | missing | rank 3: verify: the window's equivalent |
| `rule.com.save` | the saved config | `q3config.cfg` is written (`// generated by quake, do not modify`) whenever a saved setting changed | done | engine/console/cfg.cpp (the window; a dedicated server saves nothing, docs/console.md) |
| `rule.com.cvar.names` | setting names and values | `\`, `"` and `;` are refused (`invalid cvar name string`) | done | engine/console/cvar.cpp |
| `rule.com.cvar.cheats` | cheat settings | Go back to their defaults while cheats are off | done | engine/console/cvar.cpp |
| `rule.com.cvar.latch` | latched settings | Keep the new value aside until the next map | done | engine/console/cvar.cpp, games/shooters_edge/q3/net/q3_dedicated.cpp |
| `rule.com.cvar.limit` | 1024 settings | One more is a fatal error | not-taken | our design: no fixed limit |
| `rule.com.error.drop` | an error that drops | `********************`, `ERROR: <text>`, the clients told `Server crashed: <text>`, the level shut down, the program goes on | done | games/shooters_edge/q3/net/q3_dedicated.cpp (drop_error, crash), engine/server/server.cpp |
| `rule.com.error.storm` | errors in a row | A fourth dropping error within 100 ms of the one before is made fatal | missing | lift to the engine: row M85 (clean room); rank 3: verify: what the core does with a fault that repeats |
| `rule.com.error.fatal` | a fatal error | Clients told, everything shut down, the program ends with the text | done | engine/server/server.cpp |
| `rule.com.dedicated-switch` | `dedicated` changed | The client is started or shut down in the same program | not-taken | our design: two programs (docs/servers.md) |
| `rule.com.logfile` | the console log | `logfile opened on <date>` at its top | done | engine/server/console_log.cpp |
