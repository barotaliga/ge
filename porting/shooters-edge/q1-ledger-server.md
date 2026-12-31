# Quake and QuakeWorld ledger: the server

WORKING AREA. One of the four halves of Quake's and QuakeWorld's ledger; the statuses, the counts
and the ledger's history are in the client half (`q1-ledger-client.md`).

Reader 2's section of the ledger (`questions.md`). Every row is a name a player, an operator or a
mod sees, enumerated from the registrations of the stock releases: the Quake engine's server and
host (q1), the QuakeWorld dedicated server (qw). Facts in our own words. "Ours" names a file of
barotaliga/ge; a setting known under another name of ours says which.

Statuses: `done`, `missing` (rank 1 noticed at once, 2 sometimes, 3 rare or cosmetic),
`not-taken` (with the reason).

Where our server sits: network play (co-op and deathmatch alike) speaks the QuakeWorld protocol
(`games/shooters_edge/games/q1/net/qw_server.cpp`, `qw_signon.cpp`, `qw_game.cpp`); the program runs on our
QC VM (`games/shooters_edge/games/q1/server/qc_server.cpp`, `commands.cpp`, the `bi_*.cpp` builtins put at
their numbers by `catalogue.cpp`); the operator's console and settings are the engine's server core
(`engine/server/server.cpp`, `admin.cpp`, `bans.cpp`, `guards.cpp`, `main.cpp`). A console line the
core does not know goes to the rules' console (`qw_game.cpp` hands it to `commands.cpp`, which takes
`map`, `changelevel`, `restart`, `set`, `serverinfo`, `localinfo` and any setting by name). The
classic names of settings are synonyms of ours by `qw_game.cpp`'s table of setting names.

## S-A. Operator console commands (QuakeWorld server)

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S1 | `logfile` (qw) | toggles copying the console text to `qconsole.log` in the game folder ("Logging text to ...", "File logging off.") | done | `sv_logfile` names the file the server log is added to (`engine/server/admin.cpp`): a setting, not a toggle | |
| S2 | `fraglogfile` (qw) | toggles a frag log, the first unused `frag_N.log` (N 0..999); every `logfrag` line is written to it ("Logging frags to ...", "Can't open any logfiles.") | done | `games/q1/net/qw_fraglog.cpp` qw_fraglogfile: the first unused frag_<n>.log in the server's folder, a line a frag flushed; "Logging frags to <path>.", "Frag file logging off.", "Can't open any logfiles." | 3 |
| S3 | `snap <userid>` (qw) | asks one client for a screenshot, uploaded into the game folder's `snap/` as `<userid>-NN.pcx` (00..99); the operator (also over rcon) is told when it arrives | done | games/q1/net/qw_admin.cpp (qw_snap: `snap`, the blocks kept as <userid>-NN in snap_dir) | 3 |
| S4 | `snapall` (qw) | the same for every client | done | games/q1/net/qw_admin.cpp (`snapall`) | 3 |
| S5 | `kick <userid>` (both) | drops the player; everyone reads "<name> was kicked", he reads "You were kicked from the game". q1: `kick <name>` or `kick # <n>` with an optional reason, the player reads "Kicked by <who>: <reason>" | done | `engine/server/admin.cpp` and `games/q1/net/qw_admin.cpp` (`kick <id or name>`) | |
| S6 | `status` (both) | the operator's table: the server's address, CPU use, mean response time, packets a frame, then each client's frags, user id, address, name, rate, ping, loss and qport (a narrower layout over rcon, "(s)" for a spectator, CONNECTING or ZOMBIE). q1: the host name, version, map, players and each one's frags, time and address | done | `engine/server/admin.cpp`, `games/q1/net/qw_admin.cpp` (our own columns) | |
| S7 | `map <name>` (both) | refuses a map whose file is missing ("Can't find maps/<name>.bsp"), else tells clients `changing`, loads it and tells them `reconnect`. q1: also ends a running game and resets the spawn parms | done | `games/q1/server/commands.cpp` (the rules' console), reached from the operator console by `games/q1/net/qw_game.cpp` | |
| S8 | `setmaster <address...>` or `none` (qw) | sets up to the master list (port 27000 when none given), pings each ("Master server at ...", "Sending a ping.") and sends a heartbeat at once; `none` turns it off | done | games/shooters_edge/classic/protocol/masters.cpp, games/shooters_edge/games/q1/net/qw_game.cpp (`setmaster`, `heartbeat`) |  |
| S9 | `say <text>` (operator, both) | a chat line from the console, "console: <text>" to every player | done | `games/q1/server/commands.cpp` (run_console_line: "console: " in a multiplayer game, "<hostname> " in a single-player one) | 3 |
| S10 | `heartbeat` (qw) | sends the heartbeat to the masters now | done | games/q1/net/qw_game.cpp (masters_line: `heartbeat` forces the next one) | 3 |
| S11 | `quit` (both) | tells every client "server shutdown" and exits; a master is told the server is going | done | `engine/server/main.cpp` (`quit`), `games/q1/net/qw_game.cpp` (destroy: qw_shutdown, then the masters) | 3 |
| S12 | `god <userid>` (qw, needs the `-cheats` start switch) | toggles one player's godmode, he reads "godmode ON" or "godmode OFF"; without the switch "You must run the server with -cheats to enable this command." (and `*cheats ON` in the server info) | done | `games/q1/net/qw_admin.cpp` god <id|name> under cheats ("You must run the server with -cheats to enable this command." without); the player reads "godmode ON"/"OFF" (games/q1/server/commands.cpp run_cheat, sv_cheats set by cheats) | 3 |
| S13 | `give <userid> <item> <n>` (qw, cheats) | gives a weapon (2..8), shells, nails, rockets, cells or health | done | `games/q1/net/qw_admin.cpp` give <id|name> <item> <count>: weapons 2..8, s n r c, h (games/q1/server/commands.cpp run_cheat) | 3 |
| S14 | `noclip <userid>` (qw, cheats) | toggles one player's noclip, "noclip ON" or "noclip OFF" | done | `games/q1/server/commands.cpp` toggles noclip for the asking player with cheats on (the words only in the single-player form) | |
| S15 | `serverinfo [<key> <value>]` (qw) | lists the server info, or sets a key (a star key refused: "Star variables cannot be changed."), a setting of that name too, and tells every client | done | `engine/console/console_builtins.cpp`, `games/q1/server/commands.cpp` | |
| S16 | `localinfo [<key> <value>]` (qw) | the server's private key list the program reads with `infokey(world, ...)` | done | `games/q1/server/commands.cpp` (`set_local_info`, with the program's hook) | |
| S17 | `user <userid>` (qw) | prints one player's user info | done | games/q1/net/qw_admin.cpp (`user <id|name>`: a key a line, padded to 20) | 3 |
| S18 | `gamedir <dir>` (qw) | switches the game folder (a single name, no path: "Gamedir should be a single filename, not a path") and sets `*gamedir` | done | `sv_mod` (`engine/server/server.cpp`) and the `mod` command (`engine/server/main.cpp`) | |
| S19 | `sv_gamedir <dir>` (qw) | changes only the `*gamedir` the server advertises | done | games/q1/net/qw_admin.cpp: shown, set (the server info's *gamedir and what serverdata names), a path refused | 3 |
| S20 | `floodprot <msgs> <seconds> <silence>` (qw) | the chat flood rule (up to 10 messages tracked; stock 4 in 4 s, then 10 s silent) | done | `sv_floodprot`, `floodprot` a synonym (`games/q1/net/qw_game.cpp`, `engine/server/guards.cpp`); our default is "10 1 1" | |
| S21 | `floodprotmsg <text>` (qw) | the line a flooder reads instead of the default | done | `sv_floodprotmsg` (synonym) | |
| S22 | `addip <ip>` (qw) | adds an address filter; missing trailing parts match anything | done | `engine/server/bans.cpp`, `admin.cpp` | |
| S23 | `removeip <ip>` (qw) | removes a filter written the same way ("Removed.", "Didn't find ...") | done | `engine/server/bans.cpp` | |
| S24 | `listip` (qw) | prints the filters | done | `engine/server/bans.cpp` | |
| S25 | `writeip` (qw) | writes `addip` lines to `listip.cfg` in the game folder | done | `engine/server/bans.cpp` (`sv_banfile`) | |
| S26 | `edict <n>` (both) | prints one entity's fields | not-taken | developer tool: the VM's own tracing (`kits/quakec/tool.cpp`) | |
| S27 | `edicts` (both) | prints every entity | not-taken | developer tool | |
| S28 | `edictcount` (both) | counts entities by kind | not-taken | developer tool | |
| S29 | `profile` (both) | the program's busiest functions | not-taken | covered by `ge qc profile` (`kits/quakec/tool.cpp`) | |
| S30 | `stuffcmds` (both) | runs the `+` commands of the command line | done | `+set` and the command line's settings (`engine/server/main.cpp`, `config.cpp`) | |
| S31 | `exec <file>` (both) | runs a config file; `server.cfg` runs at start | done | `engine/console/console_builtins.cpp`, `engine/server/config.cpp` | |
| S32 | `echo` (both) | prints its arguments | done | `engine/console/console_builtins.cpp` | |
| S33 | `alias` (both) | names a command line | done | `engine/console/console_builtins.cpp` | |
| S34 | `wait` (both) | holds the rest of the buffer a frame | done | `engine/console/console_builtins.cpp` | |
| S35 | `path` (both) | prints the search path | not-taken | developer listing | |
| S36 | `flush` (both) | empties the model cache | not-taken | no such cache in our tree | |
| S37 | the start map (qw) | without a `map` on the command line the server loads `start`; failing that it stops ("Couldn't spawn a server") | done | `sv_map` (`engine/server/server.cpp`) | |
| S38 | the operator's console on the terminal (both) | lines typed on the server's terminal run as console commands | done | `engine/server/main.cpp`: lines typed on the dedicated server's terminal (in the foreground) run with the commands file's | 3 |

## S-B. Quake host and network commands (q1 only)

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S39 | `notarget` (q1) | toggles the no-target flag, "notarget ON/OFF" (single player or co-op) | done | `games/q1/server/commands.cpp` | |
| S40 | `fly` (q1) | toggles fly mode, "flymode ON/OFF" | done | `games/q1/server/commands.cpp` | |
| S41 | `restart` (q1) | reloads the map with the parms it started with | done | `games/q1/server/commands.cpp` | |
| S42 | `changelevel <map>` (q1) | goes to the next map keeping the players' parms ("Only the server may changelevel" from a client) | done | `games/q1/server/commands.cpp`, `bi_settings.cpp` | |
| S43 | `connect <address>` (q1) | joins a server | done | client side: `net/remote.cpp` (the client reader's row) | |
| S44 | `reconnect` (q1) | joins the server again after a level change | done | `net/remote.cpp`, `qw_client.cpp` | |
| S45 | `name <text>` (q1) | sets the player's name; on a server everyone reads "<old> renamed to <new>" | done | the `name` key of the user info (`games/q1/net/qw_signon.cpp`, `engine/server/names.hpp`) | |
| S46 | `version` (q1) | prints the build's version and date | done | engine/server/main.cpp (`version` prints the game's ServerGame::version_text) | 3 |
| S47 | `tell <name> <text>` (q1) | a private line to one player, "<sender>: <text>" | done | games/q1/server/commands.cpp (quake_tell: whole name ignoring case, the first in slot order, cut to 62 bytes; the console's refusal) | 3 |
| S48 | `color <shirt> [pants]` (q1) | sets the player's colours (0..13) | done | `topcolor` and `bottomcolor` in the user info (`games/q1/net/qw_client.cpp`) | |
| S49 | `ping` (q1) | prints "Client ping times:" and each player's ping | done | `pings` (`games/q1/net/qw_signon.cpp`) feeds the scoreboard; the client shows them | |
| S50 | `load <name>` (q1) | loads a saved game ("Loading game from ...", "Savegame is version N, not 5") | done | `client/content/game_folder.cpp`, `games/q1/server/campaign_save.cpp` | |
| S51 | `save <name>` (q1) | saves the game; refused in multiplayer, at intermission, with a dead player or with a path ("Can't save multiplayer games.") | done | `client/content/game_folder.cpp`, `games/q1/server/campaign_save.cpp` | |
| S52 | `startdemos`, `demos`, `stopdemo` (q1) | the attract loop's demos (the client reader's rows) | done | `client/window/main.cpp` | |
| S53 | `viewmodel`, `viewframe`, `viewnext`, `viewprev` (q1) | a model viewer on the map's viewthing entity | not-taken | developer tool: our models lab | |
| S54 | `mcache` (q1) | prints the model cache | not-taken | developer tool | |
| S55 | `slist` (q1) | lists the LAN's servers | not-taken | it lists NetQuake servers, which are not joined (as C107); the server browser (`games/q1/net/qw_browse.cpp`, the menu) finds LAN and master servers | |
| S56 | `listen <0 or 1>` (q1) | whether the game takes network players | done | hosting from the window (`engine/server/spawn.hpp`, `listen_console.cpp`) | |
| S57 | `maxplayers <n>` (q1) | the player count for the next map; 1 stops listening | done | `sv_maxclients` (synonyms `maxclients` and `maxplayers`, games/q1/net/qw_game.cpp) | |
| S58 | `port <n>` (q1) | the UDP port (default 26000) | done | `sv_port` (`engine/server/listen_console.cpp`) | |
| S59 | `net_stats` (q1) | the network layer's counters | not-taken | developer counters: `netstatus` | |
| S60 | `ban <address> [mask]` or `off` (q1) | one address-and-mask ban ("You have been banned." to a refused connect) | done | `ban` and the address filters (`engine/server/bans.cpp`) | |
| S61 | `test <host>`, `test2 <host>` (q1) | developer probes of a server's player and rule lists | not-taken | developer tools | |
| S62 | `cmd <text>` (both) | sends a line to the server as a client command | done | `net/game_commands.cpp`, `qw_client.cpp` | |
| S63 | `changelevel2` (q1) | the unit-based level change | not-taken | compiled out of the stock release | |
| S64 | `please` (q1) | a staff-only privilege grant | not-taken | compiled out of the stock release | |

## S-C. Settings (cvars) of both servers

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S65 | `sv_aim` (both; q1 0.93, qw 2) | the autoaim cone's cosine; 2 in qw means no autoaim | done | `games/q1/server/bi_world.cpp`: the single-player form aims by it, the multiplayer form returns the view straight (as qw's 2 does) | |
| S66 | `sv_mintic` (qw, 0.03) | the shortest physics frame | done | `genres/shooter/settings.cpp` | |
| S67 | `sv_maxtic` (qw, 0.1) | the longest physics frame | done | `genres/shooter/settings.cpp` | |
| S68 | `developer` (both, 0) | extra console messages; q1's `dprint` only shows with it | done | games/q1/server/qc_server.cpp developer: a Quake single-player program's dprint only with it on; a multiplayer program's always | 3 |
| S69 | `timeout` (qw, 65) | seconds without a packet before a client is dropped, everyone told "<name> timed out" | done | `sv_timeout` (synonym), `games/q1/net/qw_server.cpp` | |
| S70 | `zombietime` (qw, 2) | seconds a dropped slot stays taken so the last reliable message is resent | done | a dropped slot is freed at once, as ours always was, but its address keeps a goodbye list for `zombietime` seconds (default 2; 0 none): packets from it are answered with the disconnect over its own channel, and `status` lists it as ZOMBIE; a timed-out drop keeps none (`games/q1/net/qw_server.cpp`, `games/q1/net/qw_admin.cpp`; tests/shooters_edge_qw_admin_test.cpp) | 3 |
| S71 | `rcon_password` (qw) | the remote console's password; empty: no rcon | done | `engine/server/server.cpp`, `games/q1/net/qw_admin.cpp` | |
| S72 | `password` (qw) | the players' join password ("none" or empty: none) | done | `sv_password` (synonym), `games/q1/net/qw_server.cpp` | |
| S73 | `spectator_password` (qw) | the spectators' join password | done | `sv_spectatorpassword` (synonym) | |
| S74 | `allow_download` (qw, 1) | any downloads at all | done | `sv_download` (synonym), `games/q1/net/qw_signon.cpp` | |
| S75 | `allow_download_skins` (qw, 1) | files under `skins/` | done | `sv_download_skins` | |
| S76 | `allow_download_models` (qw, 1) | files under `progs/` | done | `sv_download_models` | |
| S77 | `allow_download_sounds` (qw, 1) | files under `sound/` | done | `sv_download_sounds` | |
| S78 | `allow_download_maps` (qw, 1) | files under `maps/`, never from a pack | done | `sv_download_maps` | |
| S79 | `sv_highchars` (qw, 1) | 0 strips characters outside plain printable ASCII from a joining player's user info | done | games/q1/net/qw_server.cpp (connect: plain printable bytes kept), games/q1/net/qw_signon.cpp (setinfo: high bit cleared, control bytes dropped); the game rule sv_highchars | 3 |
| S80 | `sv_phs` (qw, 1) | sounds and multicasts limited to who can hear them | done | `games/q1/server/bi_message.cpp`, `qc_server.cpp` | |
| S81 | `pausable` (both, 1) | whether players may pause | done | `games/q1/server/commands.cpp`, `qc_server.cpp` | |
| S82 | `fraglimit` (both, server info) | frags that end the match, read by the program | done | `games/q1/server/qc_server.cpp` (published in the server info) | |
| S83 | `timelimit` (both, server info) | minutes of a match | done | `games/q1/server/qc_server.cpp` | |
| S84 | `teamplay` (both, server info) | the team rules the program reads | done | `games/q1/server/qc_server.cpp`, `games/q1/net/qw_server.cpp` | |
| S85 | `samelevel` (both; server info in qw) | stay on the same map | done | `games/q1/server/qc_server.cpp` | |
| S86 | `maxclients` (qw, 8, server info) | the player slots (capped at 32) | done | `sv_maxclients` (synonym) | |
| S87 | `maxspectators` (qw, 8, server info) | the spectator slots | done | `sv_maxspectators` (synonym); not published in the server info (see S202) | |
| S88 | `deathmatch` (both; q1 0, qw 1) | the deathmatch mode the program reads | done | `games/q1/server/qc_server.cpp` | |
| S89 | `spawn` (qw, server info) | a published number nothing in the server or the stock program reads | not-taken | no reader | |
| S90 | `watervis` (qw, server info) | tells clients they may see through water | done | `sv_watervis` (synonym), `games/q1/net/qw_game.cpp` | |
| S91 | `hostname` (both) | the server's name | done | `sv_hostname` (synonym) | |
| S92 | `filterban` (qw, 1) | 1: the filters ban; 0: only filtered addresses may enter | done | `sv_banmode` (synonym), `engine/server/admin.cpp` | |
| S93 | `sv_maxvelocity` (both, 2000) | the speed cap per axis | done | `genres/shooter/settings.cpp` | |
| S94 | `sv_gravity` (both, 800) | gravity | done | `genres/shooter/settings.cpp` | |
| S95 | `sv_stopspeed` (both, 100) | the friction's floor speed | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S96 | `sv_maxspeed` (both, 320) | the run speed | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S97 | `sv_spectatormaxspeed` (qw, 500) | a spectator's speed | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S98 | `sv_accelerate` (both, 10) | ground acceleration | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S99 | `sv_airaccelerate` (qw, 0.7) | air acceleration | done | `genres/shooter/settings.cpp` | |
| S100 | `sv_wateraccelerate` (qw, 10) | water acceleration | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S101 | `sv_friction` (both, 4) | ground friction | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S102 | `sv_waterfriction` (qw, 4) | water friction | done | `genres/shooter/settings.cpp`; set on a QuakeWorld server and read by a joined client: tests/shooters_edge_qw_game_test.cpp (classic_game_the_moves_settings_reach_the_joined_client) | |
| S103 | `cl_rollspeed` (qw server, 200) | the sideways speed at which a player's model leans fully | done | fixed at the default, not a setting (`genres/shooter/server.hpp`, `framemove.hpp`) | |
| S104 | `cl_rollangle` (qw server, 2) | the lean's angle (the model shows four times it) | done | fixed at the default, as S103 | |
| S105 | `sv_spectalk` (qw, 1) | 0: a spectator's chat reaches only spectators | done | `engine/server/chat.cpp`; ours mutes only during a match | |
| S106 | `sv_mapcheck` (qw, 1) | drops a client whose map checksum differs ("Map model file does not match ...") | done | `games/q1/net/qw_signon.cpp` map_check: the first prespawn's checksum against the server's file's two; a mismatch reads "Map model file does not match (maps/x.bsp), ..." and is dropped; 0 (no map read: a bot or a tool) is let in, where the original refuses it; `sv_mapcheck 0` lets everyone in (games/q1/net/qw_game.cpp) | 3 |
| S107 | `sys_nostdout` (qw) | silences the terminal | not-taken | platform switch | |
| S108 | `sys_extrasleep` (qw) | extra sleep a frame | not-taken | platform switch | |
| S109 | `registered` (both) | 1 when the full game's pack is present; the program reads it | done | `games/q1/server/qc_server.cpp` | |
| S110 | `showpackets` (qw) | prints every packet | not-taken | developer trace: `netstatus` and our captures | |
| S111 | `showdrop` (qw) | prints dropped packets | not-taken | developer trace | |
| S112 | `qport` (qw binary) | a client's port id, unused by the server's own sends | not-taken | the server reads each client's from its packets (`games/q1/net/qw_server.cpp`) | |
| S113 | `host_framerate` (q1) | a fixed frame time (slow motion) | not-taken | the campaign steps at a fixed time so replays hold (q1-sp-gaps A20) | |
| S114 | `host_speeds` (q1) | prints the frame's time split | not-taken | developer timing: our profiler | |
| S115 | `sys_ticrate` (q1, 0.05) | the dedicated server's frame time | not-taken | `sv_mintic` sets our frame | |
| S116 | `serverprofile` (q1) | prints the server's time a frame | not-taken | developer timing | |
| S117 | `noexit` (q1, server rule) | the program reads it to block level exits in deathmatch | done | games/q1/server/qc_server.cpp (registered for programs to read) | 3 |
| S118 | `skill` (q1, 1) | the monsters' skill | done | `games/q1/server/qc_server.cpp` | |
| S119 | `coop` (q1, 0) | co-op | done | `games/q1/server/qc_server.cpp` | |
| S120 | `temp1` (q1) | a spare setting programs read | done | games/q1/server/qc_server.cpp | 3 |
| S121 | `edgefriction` (q1, 2) | extra friction at a ledge | done | `genres/shooter/settings.cpp` | |
| S122 | `sv_idealpitchscale` (q1, 0.8) | how far the view tilts on slopes | done | `games/q1/server/qc_server.cpp`, `client_data.cpp` | |
| S123 | `sv_nostep` (q1, 0) | turns off stepping up stairs | done | `genres/shooter/settings.cpp` | |
| S124 | `nomonsters` (q1) | a setting programs may read | done | games/q1/server/qc_server.cpp | 3 |
| S125 | `gamecfg` (q1) | a setting programs may read | done | games/q1/server/qc_server.cpp | 3 |
| S126 | `scratch1`..`scratch4` (q1) | four spare settings for programs | done | games/q1/server/qc_server.cpp (scratch1..scratch4) | 3 |
| S127 | `savedgamecfg` (q1, archived) | a program's setting kept in the config | done | games/q1/server/qc_server.cpp (kept in the window's config) | 3 |
| S128 | `saved1`..`saved4` (q1, archived) | four program settings kept in the config | done | games/q1/server/qc_server.cpp (saved1..saved4, kept in the window's config) | 3 |
| S129 | `net_messagetimeout` (q1, 300) | seconds of silence before a connection is closed | done | `sv_timeout` (synonym `net_messagetimeout`, games/q1/net/qw_game.cpp) | |
| S130 | `_config_com_port`, `_config_com_irq`, `_config_com_baud`, `_config_com_modem`, `_config_modem_dialtype`, `_config_modem_clear`, `_config_modem_init`, `_config_modem_hangup` (q1) | serial and modem play | not-taken | platform (serial links) | |
| S131 | `idgods` (q1) | staff privilege | not-taken | staff-only | |
| S132 | `cmdline` (q1, server info) | the command line as a readable setting | not-taken | no reader | |

## S-D. Client-to-server messages

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S133 | `clc_nop` (both) | nothing (keeps the link alive) | done | `games/q1/net/qw_server.cpp` | |
| S134 | `clc_delta` (qw) | the frame a client holds, so entities come as a delta from it | done | `games/q1/net/qw_server.cpp`, `qw_delta.cpp` | |
| S135 | `clc_move` (qw) | a checksum byte, the client's loss percent, then three commands (two older, one new) each a delta from the one before; one per packet (a second ends the packet), the checksum keyed by the sequence (a wrong one drops the rest), after a loss of fewer than 20 packets the lost commands are run first | done | `games/q1/net/qw_server.cpp` (`move_checksum`), `genres/shooter/client.hpp` | |
| S136 | the command's length (qw) | a command over 50 ms runs as two halves, the second without its impulse; the frame time capped at 0.1 s; the buttons dropped from the repeat of a lost command | done | `genres/shooter/pmove.hpp`, `client.hpp` | |
| S137 | `clc_stringcmd` (both) | a client command line (S-E) | done | `games/q1/net/qw_signon.cpp`, `games/q1/server/commands.cpp` | |
| S138 | `clc_tmove` (qw) | a spectator moves himself to a point (refused to players) | done | `games/q1/net/qw_server.cpp` | |
| S139 | `clc_upload` (qw) | a piece of an upload (a screenshot for `snap`): size, percent, bytes; the server answers `nextul` or, unasked, "Upload denied" and `stopul` | done | games/q1/net/qw_server.cpp, games/q1/net/qw_admin.cpp (a screenshot's blocks taken when asked; nextul and stopul) | 3 |
| S140 | an unknown or unreadable message (both) | the client is dropped | done | `games/q1/net/qw_server.cpp` | |
| S141 | `clc_disconnect` (q1) | the client leaves | not-taken | network play speaks the QuakeWorld protocol; protocol-15 clients reach only our TV face (`games/q1/net/q1_tv_netgame.cpp`) | |
| S142 | `clc_move` (q1) | send time, view angles, forward, side and up moves, buttons, impulse | not-taken | as S141 | |
| S143 | `clc_stringcmd` (q1) | only these lines run from a client: status, god, notarget, fly, name, noclip, say, say_team, tell, color, kill, pause, spawn, begin, prespawn, kick, ping, give, ban; anything else is ignored | not-taken | as S141; the same commands under the QuakeWorld protocol are rows of S-B and S-E | |

## S-E. A client's commands to the QuakeWorld server

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S144 | `new` | starts the signon: protocol, spawn count, game folder (`qw` when unset), player number (bit 7 for a spectator), the level's name, the ten move numbers, the CD track, and `fullserverinfo` | done | `games/q1/net/qw_signon.cpp` | |
| S145 | `modellist <count> <from>` | a page of the model list (half a message at most) and where the next starts; a stale count restarts with `new` | done | `games/q1/net/qw_signon.cpp` | |
| S146 | `soundlist <count> <from>` | the same for sounds | done | `games/q1/net/qw_signon.cpp` | |
| S147 | `prespawn <count> <n> [checksum]` | the signon pages; the first carries the map checksum (S106); the last asks the client for `spawn` | done | `games/q1/net/qw_signon.cpp` (the checksum compared under sv_mapcheck, S106) | |
| S148 | `spawn <count> <from>` | every player's frags, ping, loss, time and info, the light styles, the entity cleared, gravity and maxspeed set, the level's totals, then `skins` | done | `games/q1/net/qw_signon.cpp` | |
| S149 | `begin <count>` | the program's ClientConnect and PutClientInServer run (a spectator is put at the first player start and runs SpectatorConnect); a paused server tells him | done | `games/q1/net/qw_signon.cpp`, `games/q1/server/qc_server.cpp` | |
| S150 | `drop` | the client leaves; everyone reads "<name> dropped" (not for a spectator) | done | `games/q1/net/qw_signon.cpp` (the program's own leaving line is printed, the server's "dropped" is not) | |
| S151 | `pings` | every player's ping and loss, for the scoreboard | done | `games/q1/net/qw_signon.cpp` | |
| S152 | `rate [<n>]` | sets or shows the rate (500..10000): "Net rate set to N", "Current rate is N" | done | `games/q1/server/commands.cpp`, `games/q1/net/qw_signon.cpp` (bounds `sv_minrate`, `sv_maxrate`; no reply line) | |
| S153 | `kill` | the program's ClientKill; a dead player reads "Can't suicide -- allready dead!" | done | `games/q1/server/commands.cpp` (the words in the single-player form only) | |
| S154 | `pause` | toggles the pause (S167) | done | `games/q1/server/commands.cpp` | |
| S155 | `msg [<level>]` | sets or shows the lowest print level the player gets ("Msg level set to N") | done | games/q1/net/qw_signon.cpp ("Current msg level is N", "Msg level set to N"; no range) | 3 |
| S156 | `say <text>` | public chat, "<name>: <text>" (S179) | done | `games/q1/net/qw_signon.cpp`, `engine/server/chat.cpp` | |
| S157 | `say_team <text>` | team chat, "(<name>): <text>" to the same `team` key | done | `engine/server/chat.cpp` | |
| S158 | `setinfo [<key> <value>]` | changes a user info key (a star key refused), tells everyone; alone, lists them | done | `games/q1/net/qw_signon.cpp` | |
| S159 | `serverinfo` | lists the server info to the client | done | `games/q1/net/qw_signon.cpp` | |
| S160 | `download <path>` | starts a download (S182) | done | `games/q1/net/qw_signon.cpp` | |
| S161 | `nextdl` | the next piece, 768 bytes at most, with the percent | done | `games/q1/net/qw_signon.cpp` | |
| S162 | `ptrack [<slot>]` | a spectator follows a player ("Invalid client to track"); alone, stops | done | `games/q1/net/qw_signon.cpp` | |
| S163 | `snap` | the client refuses a screenshot asked of it: everyone reads "<name> refused remote screenshot" | done | games/q1/net/qw_signon.cpp ("<name> refused remote screenshot") | 3 |
| S164 | an unknown command | "Bad user command: <word>" | done | `games/q1/server/commands.cpp` | |

## S-F. Connectionless packets

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S165 | `ping`, or `k` alone (qw) | answered with `l` | done | `games/q1/net/qw_server.cpp` | |
| S166 | `l` (qw, an acknowledgement) | printed on the console with its sender | not-taken | nothing to answer | |
| S167 | `status` (qw) | the server info, then one line for each player (spectators left out): user id, frags, minutes connected, ping, "name", "skin", top and bottom colour (0..13) | done | `games/q1/net/qw_server.cpp` (`sv_status`, `sv_statusrate`) | |
| S168 | `log [<sequence>]` (qw) | the frag log's last full buffer ("stdlog <n>" and the lines), or `m` when the asker has it or no frag log runs; the buffer turns over at 4 KB or after ten minutes | done | `games/q1/net/qw_fraglog.cpp` qw_log_query: "stdlog <n>", the last buffer's lines and a zero byte, or `m`; the 1450-byte buffer turns over after ten minutes ("beginning fraglog sequence <n>") | 3 |
| S169 | `getchallenge` (qw) | `c` and a number kept per address | done | `games/q1/net/qw_server.cpp` | |
| S170 | `connect <version> <qport> <challenge> "<userinfo>"` (qw) | accepted with `j`; refused with a print: "Server is version 2.40.", "Bad challenge.", "No challenge for address.", "requires a spectator password", "server requires a password", "server is full"; a second connect from the same address and qport while connecting is ignored, a reconnect drops the old slot | done | `games/q1/net/qw_server.cpp` | |
| S171 | `rcon <password> <line>` (qw) | runs a console line, its output sent back; a wrong password reads "Bad rcon_password." and is logged | done | `games/q1/net/qw_admin.cpp`, `engine/server/admin.cpp` | |
| S172 | anything else (qw) | logged as a bad connectionless packet | done | ignored (`games/q1/net/qw_server.cpp`) | |
| S173 | a filtered address (qw) | every packet answered with a "banned." print and dropped | done | `engine/server/admin.cpp` ("You are banned from this server.") | |
| S174 | the heartbeat (qw, to the masters) | every 300 s and at once after `setmaster`: `a`, a sequence and the active player count; `C` when the server stops | done | games/shooters_edge/classic/protocol/masters.cpp (`a` beats every 300 s, `C` at quit) |  |
| S175 | the connect request (q1, protocol 15 control packet) | the game's name, net version 3; accepted with a new port, refused with "Incompatible version.", "You have been banned.", "Server is full."; a repeat within 2 s gets the same accept | not-taken | network play speaks the QuakeWorld protocol; our TV face takes protocol-15 viewers (`games/q1/net/q1_tv_netgame.cpp`) | |
| S176 | the server info request (q1) | address, host name, map, players, slots, net version | not-taken | as S175 | |
| S177 | the player info request (q1) | the n-th player's name, colours, frags, time and address | not-taken | as S175 | |
| S178 | the rule info request (q1) | the server's settings one by one, each after the last named | not-taken | as S175 | |

## S-G. Movement types and solids

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S179 | movetype 0 `none` | never moves, only thinks | done | `genres/shooter/entity.hpp`, `physics.cpp` | |
| S180 | movetypes 1 and 2 (the angle kinds) | unused: the physics stops the map on them | not-taken | refused alike | |
| S181 | movetype 3 `walk` | the player move (q1: the server's own step; qw: the predicted move) | done | `genres/shooter/framemove.cpp` (`sv_playermove`), `pmove` | |
| S182 | movetype 4 `step` | monsters: gravity when off the ground, else only thinks; landing plays the land sound | done | `genres/shooter/physics.cpp` | |
| S183 | movetype 5 `fly` | the toss rules without gravity | done | `genres/shooter/physics.cpp` | |
| S184 | movetype 6 `toss` | gravity, stops on the ground | done | `genres/shooter/physics.cpp` | |
| S185 | movetype 7 `push` | doors, plats, trains: no clip against the world, pushes and crushes, `blocked` called | done | `genres/shooter/physics.cpp` | |
| S186 | movetype 8 `noclip` | straight motion through everything | done | `genres/shooter/physics.cpp` | |
| S187 | movetype 9 `flymissile` | fly, with a larger box against monsters | done | `genres/shooter/physics.cpp` | |
| S188 | movetype 10 `bounce` | toss that rebounds | done | `genres/shooter/physics.cpp` | |
| S189 | solid 0 `not` | no interaction | done | `genres/shooter/entity.hpp` | |
| S190 | solid 1 `trigger` | touched, never blocks | done | `genres/shooter/entity.hpp` | |
| S191 | solid 2 `bbox` | blocks as its box | done | `genres/shooter/entity.hpp` | |
| S192 | solid 3 `slidebox` | blocks as its box, never ground to stand on | done | `genres/shooter/entity.hpp` | |
| S193 | solid 4 `bsp` | blocks by its brush model (only with movetype push, else the map stops) | done | `genres/shooter/entity.hpp` | |

## S-H. The program's entry points the server calls

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S194 | StartFrame, PlayerPreThink, PlayerPostThink, ClientKill, ClientConnect, PutClientInServer, ClientDisconnect, SetNewParms, SetChangeParms (both) | the program's hooks each frame and through a client's life | done | `kits/quakec/layout.cpp`, `games/q1/server/qc_server.cpp` | |
| S195 | SpectatorConnect, SpectatorThink, SpectatorDisconnect (qw) | a spectator's hooks, when the program has them | done | `kits/quakec/layout.cpp`, `sim/qc_program.cpp` | |

## S-I. Info keys the server reads or writes

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S196 | `*version` (server info) | the server's version | done | `games/q1/net/qw_server.cpp` | |
| S197 | `*progs` (server info) | the program's checksum | done | games/q1/net/qw_game.cpp: the program file's CRC-16 as a decimal; absent for the built-in rules | 3 |
| S198 | `*gamedir` (server info) | the game folder | done | `games/q1/net/qw_game.cpp` | |
| S199 | `*cheats` (server info) | "ON" when started with cheats | done | games/q1/net/qw_server.cpp: ON with the game rule cheats 1 | 3 |
| S200 | `map` (server info) | the map's name | done | `games/q1/net/qw_server.cpp` | |
| S201 | `needpass` (server info) | 1 a player password, 2 a spectator password, 3 both ("Updated needpass.") | done | `games/q1/net/qw_server.cpp` | |
| S202 | server settings in the server info (`hostname`, `maxclients`, `maxspectators`, `fraglimit`, `timelimit`, `teamplay`, `deathmatch`, `samelevel`, `spawn`, `watervis`) | each copied into the server info when set | done | maxspectators, teamplay, fraglimit, timelimit, samelevel and watervis copied into the server info from the start, zero or not (games/q1/net/qw_server.cpp; goldens shooters_edge_qw_server, shooters_edge_team moved by these keys alone) | 3 |
| S203 | `name` (user info) | trimmed of spaces and line ends; empty or "console" becomes "unnamed"; a taken name gets "(N)" in front; more than four changes inside 5 s kicks ("<name> was kicked for name spam", "You were kicked from the game for name spamming"); a change in play is announced "<old> changed name to <new>" | done | `games/q1/net/qw_server.cpp`, `qw_signon.cpp`, `engine/server/names.hpp` (`sv_namelimit` refuses the change instead of kicking) | |
| S204 | `rate` (user info) | the rate, held to 500..10000 | done | `games/q1/net/qw_signon.cpp` (`sv_minrate`, `sv_maxrate`) | |
| S205 | `msg` (user info) | the lowest print level sent to the player | done | `games/q1/net/qw_signon.cpp` | |
| S206 | `spectator` (user info) | joins as a spectator; its value is the spectator password; removed and replaced by `*spectator 1` | done | `games/q1/net/qw_server.cpp` | |
| S207 | `password` (user info) | the join password, removed once checked | done | `games/q1/net/qw_server.cpp` | |
| S208 | `team` (user info) | who team chat reaches | done | `engine/server/chat.cpp` | |
| S209 | `skin`, `topcolor`, `bottomcolor` (user info) | reported in the status packet | done | `games/q1/net/qw_server.cpp` | |
| S210 | `pmodel`, `emodel` (user info) | checksums of the player and eyes models; a mismatch is announced "<name> WARNING: non standard player/eyes model detected" | done | games/q1/net/qw_signon.cpp model_check: at begin, the player and eyes models' CRC-16 against the server's; the warning to everyone, the player kept | 3 |
| S211 | `noaim` (user info) | above 0, no autoaim for that player | done | the multiplayer form never autoaims (`games/q1/server/bi_world.cpp`) | |
| S212 | keys starting with `_` (user info) | kept from the other players | done | `games/q1/net/qw_signon.cpp` (`info_public`) | |
| S213 | `ip`, `ping` (`infokey` on a player) | the address and ping, not keys of the info | done | `games/q1/server/bi_settings.cpp` | |

## S-J. Builtins by number (q1 and qw)

The numbers 0..78 are shared; q1's program and qw's differ in a few argument shapes, said in the row.
Ours: `games/shooters_edge/games/q1/server/catalogue.cpp` puts each at its number and reads the shape by the
program's form.

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S214 | #0 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S215 | #1 `makevectors` | the three direction vectors from angles | done | `games/q1/server/bi_world.cpp` | |
| S216 | #2 `setorigin` | moves an entity and relinks it | done | `games/q1/server/catalogue.cpp` | |
| S217 | #3 `setmodel` | sets the model by its precache; a brush model sets the size | done | `games/q1/server/bi_world.cpp` | |
| S218 | #4 `setsize` | sets mins, maxs, size | done | `games/q1/server/bi_world.cpp` | |
| S219 | #5 | unused (an old size builtin): an error | done | `games/q1/server/catalogue.cpp` | |
| S220 | #6 `break` | a debugger stop | done | `games/q1/server/bi_world.cpp` (an error) | |
| S221 | #7 `random` | 0..1 | done | `games/q1/server/catalogue.cpp` (our seeded generator) | |
| S222 | #8 `sound` | starts a sound on an entity's channel; qw sends it only where it can be heard unless the channel's bit 8 or `sv_phs 0` | done | `games/q1/server/bi_message.cpp` | |
| S223 | #9 `normalize` | the unit vector | done | `games/q1/server/catalogue.cpp` | |
| S224 | #10 `error` | prints and stops the map | done | `games/q1/server/bi_settings.cpp` | |
| S225 | #11 `objerror` | prints, frees self, stops | done | `games/q1/server/bi_settings.cpp` | |
| S226 | #12 `vlen` | a vector's length | done | `games/q1/server/catalogue.cpp` | |
| S227 | #13 `vectoyaw` | the yaw of a vector | done | `games/q1/server/catalogue.cpp` | |
| S228 | #14 `spawn` | a new entity | done | `games/q1/server/catalogue.cpp` | |
| S229 | #15 `remove` | frees an entity | done | `games/q1/server/catalogue.cpp` | |
| S230 | #16 `traceline` | a line trace, the `trace_*` globals | done | `games/q1/server/bi_world.cpp` | |
| S231 | #17 `checkclient` | a client a monster may see, rotated every 0.1 s | done | `games/q1/server/bi_world.cpp` | |
| S232 | #18 `find` | the next entity whose string field matches | done | `games/q1/server/bi_world.cpp` | |
| S233 | #19 `precache_sound` | adds a sound while loading | done | `games/q1/server/bi_settings.cpp` | |
| S234 | #20 `precache_model` | adds a model while loading | done | `games/q1/server/bi_settings.cpp` | |
| S235 | #21 `stuffcmd` | text to one client's console; qw drops the client on exactly "disconnect" and a newline | done | `games/q1/server/bi_message.cpp` | |
| S236 | #22 `findradius` | the chain of entities within a radius | done | `games/q1/server/bi_world.cpp` | |
| S237 | #23 `bprint` | a print to everyone (qw: with a level first) | done | `games/q1/server/bi_message.cpp` | |
| S238 | #24 `sprint` | a print to one client (qw: with a level); a non-client prints "tried to sprint to a non-client" | done | `games/q1/server/bi_message.cpp` | |
| S239 | #25 `dprint` | a console print (q1: only with `developer`) | done | `games/q1/server/bi_message.cpp` (always printed, S68) | |
| S240 | #26 `ftos` | number to text | done | `games/q1/server/catalogue.cpp` | |
| S241 | #27 `vtos` | vector to text | done | `games/q1/server/catalogue.cpp` | |
| S242 | #28 `coredump` | prints every entity | done | `games/q1/server/bi_world.cpp` | |
| S243 | #29 `traceon` | statement tracing on | done | `games/q1/server/bi_world.cpp` | |
| S244 | #30 `traceoff` | tracing off | done | `games/q1/server/bi_world.cpp` | |
| S245 | #31 `eprint` | prints one entity | done | `games/q1/server/bi_world.cpp` | |
| S246 | #32 `walkmove` | a monster's step in a direction | done | `games/q1/server/bi_monster.cpp` | |
| S247 | #33 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S248 | #34 `droptofloor` | drops self up to 256 units onto ground | done | `games/q1/server/bi_world.cpp` | |
| S249 | #35 `lightstyle` | sets a light style, sent to every client | done | `games/q1/server/bi_message.cpp` | |
| S250 | #36 `rint` | rounds | done | `games/q1/server/catalogue.cpp` | |
| S251 | #37 `floor` | floor | done | `games/q1/server/catalogue.cpp` | |
| S252 | #38 `ceil` | ceiling | done | `games/q1/server/catalogue.cpp` | |
| S253 | #39 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S254 | #40 `checkbottom` | whether an entity stands on ground | done | `games/q1/server/bi_monster.cpp` | |
| S255 | #41 `pointcontents` | the contents at a point | done | `games/q1/server/bi_world.cpp` | |
| S256 | #42 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S257 | #43 `fabs` | absolute value | done | `games/q1/server/catalogue.cpp` | |
| S258 | #44 `aim` | the autoaim direction by `sv_aim` (qw: skips players with `noaim`, and team-mates in teamplay) | done | `games/q1/server/bi_world.cpp` | |
| S259 | #45 `cvar` | a setting's value | done | `games/q1/server/bi_settings.cpp` | |
| S260 | #46 `localcmd` | text to the server's own console | done | `games/q1/server/bi_settings.cpp` | |
| S261 | #47 `nextent` | the next entity in use | done | `games/q1/server/bi_world.cpp` | |
| S262 | #48 `particle` (q1) / unused (qw) | a particle burst; in qw an error | done | `games/q1/server/bi_message.cpp` | |
| S263 | #49 `changeyaw` | turns toward the ideal yaw | done | `games/q1/server/bi_monster.cpp` | |
| S264 | #50 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S265 | #51 `vectoangles` | angles of a vector | done | `games/q1/server/catalogue.cpp` | |
| S266 | #52 `WriteByte` | a byte to a message: the broadcast, one client, all reliably, the signon (only while loading), and in qw the multicast buffer | done | `games/q1/server/bi_message.cpp` | |
| S267 | #53 `WriteChar` | a signed byte | done | `games/q1/server/bi_message.cpp` | |
| S268 | #54 `WriteShort` | a short | done | `games/q1/server/bi_message.cpp` | |
| S269 | #55 `WriteLong` | a long | done | `games/q1/server/bi_message.cpp` | |
| S270 | #56 `WriteCoord` | a coordinate | done | `games/q1/server/bi_message.cpp` | |
| S271 | #57 `WriteAngle` | an angle | done | `games/q1/server/bi_message.cpp` | |
| S272 | #58 `WriteString` | a string | done | `games/q1/server/bi_message.cpp` | |
| S273 | #59 `WriteEntity` | an entity number | done | `games/q1/server/bi_message.cpp` | |
| S274 | #60 | unused in the stock tables: an error | done | ours `sin` there, an extension (`games/q1/server/catalogue.cpp`) | |
| S275 | #61 | unused: an error | done | ours `cos`, an extension | |
| S276 | #62 | unused: an error | done | ours `sqrt`, an extension | |
| S277 | #63 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S278 | #64 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S279 | #65 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S280 | #66 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S281 | #67 `movetogoal` | a monster's chase step | done | `games/q1/server/bi_monster.cpp` | |
| S282 | #68 `precache_file` | nothing, returns its argument | done | `games/q1/server/catalogue.cpp` | |
| S283 | #69 `makestatic` | the entity becomes a static one and is freed | done | `games/q1/server/bi_world.cpp` | |
| S284 | #70 `changelevel` | queues the level change once per map | done | `games/q1/server/bi_settings.cpp` | |
| S285 | #71 | unused: an error | done | `games/q1/server/catalogue.cpp` | |
| S286 | #72 `cvar_set` | sets a setting | done | `games/q1/server/bi_settings.cpp` | |
| S287 | #73 `centerprint` | a centred print to one client | done | `games/q1/server/bi_message.cpp` | |
| S288 | #74 `ambientsound` | a looping sound in the signon | done | `games/q1/server/bi_message.cpp` | |
| S289 | #75 `precache_model2` | as #20 | done | `games/q1/server/catalogue.cpp` | |
| S290 | #76 `precache_sound2` | as #19 | done | `games/q1/server/catalogue.cpp` | |
| S291 | #77 `precache_file2` | as #68 | done | `games/q1/server/catalogue.cpp` | |
| S292 | #78 `setspawnparms` | a client's saved parms into `parm1..16` | done | `games/q1/server/bi_world.cpp` | |
| S293 | #79 `logfrag` (qw) | a frag line, backslash between killer and killed, to the frag log | done | `games/q1/server/bi_settings.cpp` (the file and the `log` packet are S2, S168) | |
| S294 | #80 `infokey` (qw) | the world's server info (or local info), a player's user info, `ip`, `ping` | done | `games/q1/server/bi_settings.cpp` | |
| S295 | #81 `stof` (qw) | text to number | done | `games/q1/server/catalogue.cpp` | |
| S296 | #82 `multicast` (qw) | sends the multicast buffer to all, those who can hear, those who can see, each also reliably | done | `games/q1/server/bi_message.cpp` | |

## S-K. The server's own words to players

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S297 | "server crashed: <error>" (qw) | every client is told why the server stopped, then disconnected | not-taken | our server never stops on a fault: a mod's error is caught and the game goes on (docs/porting/server.md § Gaps), so there is no crash to tell of | 3 |
| S298 | "server shutdown" (qw) | sent to every client on `quit` | done | `games/q1/net/qw_server.cpp` (qw_shutdown) | 3 |
| S299 | "<name> timed out" (both) | everyone told after the silence of `timeout` | done | `games/q1/net/qw_server.cpp` | |
| S300 | "<name> overflowed" (qw) | a client whose reliable stream overflowed is dropped and everyone told | done | `games/q1/net/qw_server.cpp` (qw_frame) | 3 |
| S301 | "Pause not allowed.", "Spectators can not pause." (qw; q1 the first) | a refused pause | done | `games/q1/server/commands.cpp` | |
| S302 | "<name> paused the game", "<name> unpaused the game" (both) | everyone told who paused | done | `games/q1/server/commands.cpp` (request_pause; a multiplayer game words it by the state before, as QuakeWorld does) | 3 |
| S303 | "Server is paused." (qw) | a player who begins while paused | done | `games/q1/server/commands.cpp` (tell_paused, from connect) | 3 |
| S304 | "Pause released since no players are left." (qw) | the server unpauses when the last player leaves | done | `games/q1/server/commands.cpp` (request_pause) | 3 |
| S305 | chat lines (both) | "<name>: " public, "(<name>): " team, "[SPEC] <name>: " a spectator's (to spectators only with `sv_spectalk 0`, and always for his team chat), "console: " the operator's | done | `engine/server/chat.cpp` (the operator's is S9) | |
| S306 | flood protection (qw) | after the rule's count of chat lines in its seconds: "FloodProt: You can't talk for N seconds." (or the custom line), then "You can't talk for N more seconds" until it lifts; paused time does not count | done | `engine/server/guards.cpp` | |
| S307 | "Can't suicide -- allready dead!" (both) | `kill` while dead | done | `games/q1/server/commands.cpp` (every game; spectators too) | 3 |
| S308 | "godmode ON/OFF", "notarget ON/OFF", "noclip ON/OFF", "flymode ON/OFF" (both) | the cheats' answers | done | `games/q1/server/commands.cpp` (single-player form; see S12) | |
| S309 | "Kicked by <who>: <reason>" (q1) | a kick with its reason | done | `engine/server/admin.cpp` (our wording) | |
| S310 | "<name> entered the game" (q1, console) | the host's console notes a player's arrival | done | the server log (`games/q1/net/qw_server.cpp`) | |
| S311 | "Spectator <name> connected", "Client <name> removed" (qw, console) | the operator's notes | done | the server log (`games/q1/net/qw_server.cpp`) | |

## S-L. Downloads, logs and flood protection

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| S312 | the download rule (qw) | refused (an answer of size -1) when the path has "..", starts with "." or "/", has no folder, its kind is switched off, it is missing, or it is a map from a pack; the name is lowercased; "Downloading <file> to <name>" on the console | done | `games/q1/net/qw_signon.cpp` (`download_allowed`, files read from the game folder) | |
| S313 | the download's pieces (qw) | 768 bytes a piece on the reliable stream, each with its percent, the next on `nextdl` | done | `games/q1/net/qw_signon.cpp` (also the chunked form) | |
| S314 | the frag log's form (qw) | one line a frag, backslashes around killer and killed | done | `games/q1/server/bi_settings.cpp` (kept in memory: S2, S168) | |
| S315 | the address filter's check (qw) | every packet from a filtered address is refused before anything else | done | `engine/server/admin.cpp` | |
| S316 | the server's statistics (qw) | CPU use, response time and packets a frame, measured over a run of frames, shown by `status` | done | `engine/server/admin.cpp` (our own counters) | |

Rows: 316 (some rows hold a group of names). Done: 281. Missing: 0 (rank 1: 0, rank 2: 0, rank 3: 0). Not-taken: 35.
