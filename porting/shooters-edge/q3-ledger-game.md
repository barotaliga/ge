# Quake III Arena ledger: the game rules

Reference: repository niclaslindstedt/quake3, commit 7509b2878e4a1d4d3c876d75b6cb4f3c313e6333, folder `code/game/` (the rules a server runs and the code it shares with the client: items, weapons, the move's constants, means of death). Not read: the bot files and the bot chat (one row, `bots.all`, read in `q3-ledger-bots.md`), everything compiled only for Team Arena (one row, `ta.all`).

This half: THE GAME RULES. Ours are `games/shooters_edge/games/q3/server/` and `games/shooters_edge/games/q3/defs/`, with the hosts in `games/shooters_edge/games/q3/net/`. Our rules are held to the game step by step (seven recorded matches, `tests/golden/shooters_edge_q3_game.txt`, `docs/goals/M65j.md`), so a rule's row is `done` where the code was found in our tree; what the recorded matches never reach (`porting/parity/q3-game/README.md`) and what a host must wire is judged row by row.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-04, against main `46493c8f7`: 47 (3 at rank 1, 14 at rank 2, 30 at rank 3).

## Settings the rules register (`cvar.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| cvar.sv_cheats | `sv_cheats ""` | read only: whether the cheat commands (give, god, notarget, noclip, setviewpos) are allowed | done | held as `Q3Settings::cheats`: the dedicated server's `devmap` turns it on and `map` off (games/shooters_edge/games/q3/net/q3_dedicated.cpp); the window's own server takes its console's `sv_cheats` at each map's start, set by `devmap` and `map` the same way (games/shooters_edge/games/q3/server/q3_server.cpp) |
| cvar.gamename | `gamename baseq3` (server info, read-only) | the game's name a browser reads | done | a pair of the server info: games/shooters_edge/games/q3/net/q3_serve.cpp (`own_server_info`) |
| cvar.gamedate | `gamedate <build date>` (read-only) | the day the rules were built | done | read-only, set by the program: the program's version, not a build day, so a build repeats bit for bit; told at each map's start: games/shooters_edge/games/q3/server/q3_server.cpp, q3_frame.cpp |
| cvar.g_restarted | `g_restarted 0` (read-only) | set by the rules when a warm-up ends so the restarted match has no second warm-up | done | a field the rules set and the next start clears, no console name: games/shooters_edge/games/q3/server/q3_game.hpp (`restarted`), games/shooters_edge/games/q3/server/q3_match.cpp |
| cvar.sv_mapname | `sv_mapname ""` (server info, read-only) | the map's name in the server info | done | told as `mapname`: games/shooters_edge/games/q3/net/q3_serve.cpp |
| cvar.g_gametype | `g_gametype 0` (server info, user info, latched) | which game is played from the next map: 0 free for all, 1 tournament, 2 single player, 3 team deathmatch, 4 capture the flag | done | games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.g_gametype.range | `g_gametype` out of range | a number outside the game types is put back to 0 with a console line | done | put back to 0 with the line as a map starts: games/shooters_edge/games/q3/server/q3_frame.cpp |
| cvar.sv_maxclients | `sv_maxclients 8` (server info, latched, kept) | seats, from the next map | done | games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.g_maxGameClients | `g_maxGameClients 0` (server info, latched, kept) | most players in the match; the rest may only watch (0: no limit) | done | `g_maxgameclients`, from the next map: games/shooters_edge/games/q3/server/q3_server.cpp; told in the server info: games/shooters_edge/games/q3/net/q3_serve.cpp |
| cvar.dmflags | `dmflags 0` (server info, kept) | rule switches added together (8, 16, 32) | done | games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.fraglimit | `fraglimit 20` (server info, kept) | the score that ends a match (0: none) | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cvar.timelimit | `timelimit 0` (server info, kept) | the minutes a match lasts (0: none) | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cvar.capturelimit | `capturelimit 8` (server info, kept) | the captures that end a capture the flag match | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cvar.limits.announce | a changed limit told to all | changing dmflags, a limit, g_friendlyFire, g_warmup, g_doWarmup, g_speed, g_gravity, g_knockback, g_quadfactor, the weapon respawn times, g_forcerespawn or g_inactivity prints `Server: <name> changed to <value>` to everyone | done | each watched rule compared with what was last told, every frame of the rules: games/shooters_edge/games/q3/server/q3_frame.cpp (`tell_changes`); a level's first frame only takes note |
| cvar.g_synchronousClients | `g_synchronousClients 0` (system info) | players' moves run in the server's frame, not as their commands arrive (for recording) | done | `g_synchronousclients`: games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.g_friendlyFire | `g_friendlyFire 0` (kept) | whether a teammate's shots hurt | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| cvar.g_teamAutoJoin | `g_teamAutoJoin 0` (kept) | a new player in a team game joins the smaller team at once | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| cvar.g_teamForceBalance | `g_teamForceBalance 0` (kept) | joining a team already two up is refused | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp |
| cvar.g_warmup | `g_warmup 20` (kept) | the seconds a warm-up counts down | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cvar.g_doWarmup | `g_doWarmup 0` | whether a match starts with a warm-up (a tournament always does) | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cvar.g_log | `g_log games.log` (kept) | the file the match log is written to; empty: no log | done | the dedicated server adds the rules' log to the file in the base folder: games/shooters_edge/games/q3/net/q3_dedicated.cpp (`keep_log`); the window's own server keeps no file |
| cvar.g_logSync | `g_logSync 0` (kept) | whether the log file is flushed after every line | done | `g_logsync`: games/shooters_edge/games/q3/net/q3_dedicated.cpp (`keep_log`) |
| cvar.g_password | `g_password ""` (user info) | the word a player must give to be let in | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| cvar.g_banIPs | `g_banIPs ""` (kept) | the address filters kept between maps | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp |
| cvar.g_filterBan | `g_filterBan 1` (kept) | 1: listed addresses are kept out; 0: only listed addresses are let in | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| cvar.g_needpass | `g_needpass 0` (server info, read-only) | 1 while a password is set, for browsers | done | games/shooters_edge/games/q3/net/q3_serve.cpp |
| cvar.dedicated | `dedicated 0` | read: a dedicated server echoes chat to its console and says what its console types | done | set by the dedicated host: games/shooters_edge/games/q3/net/q3_dedicated.cpp, read in games/shooters_edge/games/q3/server/q3_commands.cpp |
| cvar.g_speed | `g_speed 320` | running speed | done | games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.g_gravity | `g_gravity 800` | gravity; a map's own value replaces it at each start | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cvar.g_knockback | `g_knockback 1000` | how hard a hit pushes | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| cvar.g_quadfactor | `g_quadfactor 3` | what Quad Damage multiplies damage by | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| cvar.g_weaponrespawn | `g_weaponrespawn 5` | seconds before a taken weapon lies there again | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| cvar.g_weaponTeamRespawn | `g_weaponTeamRespawn 30` | the same in a team game | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| cvar.g_forcerespawn | `g_forcerespawn 20` | seconds after which a dead player is put back without pressing (0: never) | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| cvar.g_inactivity | `g_inactivity 0` | seconds a player may stand idle before he is dropped (0: for ever) | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| cvar.g_debugMove | `g_debugMove 0` | prints the move's inner steps | done | `g_debugmove`: a line for each thing a move met (stuck, a drop walked off, thrown, steep, landed, a step climbed), numbered by the map's moves; the move notes them in `Q3Move::met` (games/shooters_edge/games/q3/defs/q3_move_carry.cpp), the rules print them (q3_turn.cpp `tell_met`) |
| cvar.g_debugDamage | `g_debugDamage 0` | prints each hit's client, health, damage and armour | done | `g_debugdamage`: a line a hit on a player, the time, the client, the health before, the damage and the armour's share: games/shooters_edge/games/q3/server/q3_combat.cpp |
| cvar.g_debugAlloc | `g_debugAlloc 0` | prints each allocation from the rules' pool | not-taken | our design: no fixed pool, the rules allocate from the program's heap |
| cvar.g_motd | `g_motd ""` | a line every player reads on joining | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cvar.com_blood | `com_blood 1` | read by the rules: 0 and nobody is gibbed | done | another name for `g_blood` on the server: games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.g_podiumDist | `g_podiumDist 80` | how far in front of the intermission view the winners' stand is put | done | the rules' setting, read as the stand is put up and every tenth of a second after (games/shooters_edge/games/q3/server/q3_podium.cpp, the `se-q3-single` lab) |
| cvar.g_podiumDrop | `g_podiumDrop 70` | how far below the view it is put | done | as above (games/shooters_edge/games/q3/server/q3_podium.cpp) |
| cvar.g_allowVote | `g_allowVote 1` (kept) | whether players may call votes | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp |
| cvar.g_listEntity | `g_listEntity 0` | set to 1: the rules print every entity's number and class once and set it back | done | `g_listentity`: the whole table at the next frame, then the host sets it back to 0 (`q3_settle_settings`): q3_frame.cpp, q3_server.cpp |
| cvar.g_smoothClients | `g_smoothClients 1` | other players are told a predicted place between their commands | done | `g_smoothclients`: games/shooters_edge/games/q3/server/q3_server.cpp |
| cvar.pmove_fixed | `pmove_fixed 0` (system info) | every player's move runs in steps of one length | done | games/shooters_edge/games/q3/server/q3_turn.cpp; told in the system info: games/shooters_edge/games/q3/net/q3_serve.cpp |
| cvar.pmove_msec | `pmove_msec 8` (system info; held to 8..33) | the length of a fixed step, ms | done | games/shooters_edge/games/q3/server/q3_turn.cpp; told in the system info: games/shooters_edge/games/q3/net/q3_serve.cpp |
| cvar.g_rankings | `g_rankings 0` | switches on reporting to the makers' ranking service | not-taken | our design: the service no longer exists; accounts and stats are `docs/accounts.md` |
| cvar.disable_item | `disable_<classname> 0` | a server setting per item class that keeps that item out of every map | done | every `disable_<class>` setting that is not 0 is read as a map starts, on both hosts: games/shooters_edge/games/q3/server/q3_server.cpp (`q3_read_item_settings`) |
| cvar.session | `session`, `session<n>` | where each player's team, queue place, followed player, wins, losses and leader flag are kept across a map restart | done | kept in memory beside the match, dropped when the game type changes: games/shooters_edge/games/q3/server/q3_frame.cpp, games/shooters_edge/games/q3/server/q3_game.hpp |
| cvar.nextmap | `nextmap` (read) | the console line run when a match ends | done | games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| cvar.showevents | `showevents` (read) | prints each predictable event as it is added | not-taken | our design: only the original's debug build printed it; the events a player state carries are read in the prediction labs |
| cvar.com_buildScript | `com_buildScript` (read) | registers every item's pictures and sounds for a pack build | not-taken | our design: nothing is built into packs from a run |
| cvar.g_arenasFile | `g_arenasFile ""` (start-up only) | another file of arena descriptions | done | read as a single-player level starts, `scripts/*.arena` after it (games/shooters_edge/games/q3/server/q3_arenas.cpp, games/shooters_edge/games/q3/server/q3_bot_fill.cpp) |
| cvar.bot_ | `g_botsFile`, `bot_minplayers 0` (server info), `bot_enable`, `g_spSkill` | the bots' settings the rules register or read | done | `bot_enable`, `g_botsFile`, `bot_minplayers` and `g_spSkill` are the rules' (games/shooters_edge/games/q3/server/q3_server.cpp, q3_bot_fill.cpp), read on the window's server and the dedicated one (games/shooters_edge/games/q3/net/q3_serve_bots.cpp); single player's arena bots join at `g_spSkill` (games/shooters_edge/games/q3/server/q3_arenas.cpp) |

## Client commands the rules answer (`cmd.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| cmd.say | `say <text>` | chat to everyone (at most 150 characters); logged | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.say_team | `say_team <text>` | chat to the team, the speaker's place added; in a game without teams it goes to all | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.tell | `tell <client number> <text>` | chat to one player (and echoed to the speaker); logged | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.say.spectator | chat from a spectator in a tournament | reaches only other spectators | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.say.intermission | any other command at intermission | is said aloud as chat, command word and all | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vsay | `vsay <id>` | a voice chat to everyone | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vsay_team | `vsay_team <id>` | a voice chat to the team | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vtell | `vtell <client number> <id>` | a voice chat to one player; logged | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vosay | `vosay <id>` | the same as vsay, voice only (no text) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vosay_team | `vosay_team <id>` | the same to the team | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.votell | `votell <client number> <id>` | the same to one player | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vtaunt | `vtaunt` | picks a taunt by what just happened: an insult to whoever killed you, to whom you just killed (a gauntlet one for a gauntlet kill), praise for a teammate's award, else a plain taunt | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.score | `score` | asks for the scoreboard's numbers | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give | `give <what>` (cheat) | all, health, weapons, ammo, armor, an award name, or any item's class name | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.all | `give all` | full health, every weapon but the hook, 999 of each ammo, 200 armour | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.health | `give health` | health to the player's maximum | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.weapons | `give weapons` | every weapon but the grappling hook | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.ammo | `give ammo` | 999 of every ammo | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.armor | `give armor` | 200 armour | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.awards | `give excellent`, `impressive`, `gauntletaward`, `defend`, `assist` | adds one of that award | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.give.item | `give <item class>` | spawns that item on the player and picks it up | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.god | `god` (cheat) | no damage taken; answers `godmode ON` / `godmode OFF` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.notarget | `notarget` (cheat) | bots do not see the player; answers `notarget ON` / `notarget OFF` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.noclip | `noclip` (cheat) | moves through walls; answers `noclip ON` / `noclip OFF` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.cheats.gate | the cheat gate | cheat commands need cheats on and a living player | done | games/shooters_edge/games/q3/server/q3_commands.cpp; cheats come on by `devmap` (`cvar.sv_cheats`) |
| cmd.kill | `kill` | the player kills himself (not as a spectator, not when dead); health goes to -999 and the body is gibbed | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.teamtask | `teamtask <n>` | sets the player's task (0 none, 1 offense, 2 defense, 3 patrol, 4 follow, 5 retrieve, 6 escort, 7 camp) in his info, told to all | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.levelshot | `levelshot` (cheat, game type 0 only) | goes to intermission and asks the client to take the level's picture | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.follow | `follow <name or number>` | watch that player (becomes a spectator first; not oneself, not another spectator; a tournament player loses) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.follownext | `follownext` | watch the next player | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.followprev | `followprev` | watch the previous player | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team | `team` | with no word: prints the team the player is on | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.join | `team red`/`r`, `blue`/`b`, `free`/`f`/anything else (auto) | joins a side; in a team game anything else picks the smaller or losing side | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.spectator | `team spectator`/`s` | becomes a free spectator | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.scoreboard | `team scoreboard`/`score` | becomes a spectator who sees the scoreboard | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.follow | `team follow1`, `team follow2` | becomes a spectator following whoever is first or second | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.limits | joining refused | once every 5 seconds only; a tournament seat only when one is free; over `g_maxGameClients` only watching; a side two up refused under `g_teamForceBalance` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.team.cost | changing sides | a living player who leaves his side dies by his own hand first; a tournament player who steps out is given a loss | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.where | `where` | prints the player's place as `(x y z)` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote | `callvote <what> [value]` | starts a vote; the caller votes yes | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.map_restart | `callvote map_restart` | restart the match | done | games/shooters_edge/games/q3/server/q3_commands.cpp, run by games/shooters_edge/games/q3/net/q3_serve.cpp |
| cmd.callvote.nextmap | `callvote nextmap` | run the next map (refused when none is set) | done | games/shooters_edge/games/q3/server/q3_commands.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| cmd.callvote.map | `callvote map <mapname>` | change to that map, keeping what the next map was | done | games/shooters_edge/games/q3/server/q3_commands.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| cmd.callvote.g_gametype | `callvote g_gametype <n>` | change the game type (not single player, not out of range); shown by its name | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.kick | `callvote kick <player>` | kick a player by name | done | the passed vote's `kick <name>` is run by both hosts: games/shooters_edge/games/q3/net/q3_dedicated.cpp, games/shooters_edge/games/q3/server/q3_server.cpp (`kick_named`) |
| cmd.callvote.clientkick | `callvote clientkick <clientnum>` | kick a player by slot | done | games/shooters_edge/games/q3/server/q3_commands.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| cmd.callvote.g_doWarmup | `callvote g_doWarmup <0 or 1>` | switch the warm-up | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.timelimit | `callvote timelimit <time>` | set the time limit | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.fraglimit | `callvote fraglimit <frags>` | set the frag limit | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.semicolon | a vote with `;` in it | refused as an invalid vote string | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callvote.pending | a vote called while a passed one waits | the passed one is run at once | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.vote | `vote <y or n>` | casts the player's ballot (yes for a first letter y, Y or 1) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.callteamvote | `callteamvote leader [player]` | a team's vote for its leader, by name or number; with no name the caller | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.teamvote | `teamvote <y or n>` | casts a ballot in the team's vote | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.gc | `gc <client number> <order 0..7>` | a team order by number to one teammate, said to him as a tell (`msg.order`) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.setviewpos | `setviewpos x y z yaw` (cheat) | moves the player there, facing yaw | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.stats | `stats` | does nothing (its body is switched off) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cmd.unknown | any other word | answers `unknown cmd <word>` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |

## Server console commands of the rules (`svcmd.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| svcmd.entitylist | `entitylist` | prints every entity in use: its number, its kind's name (ET_GENERAL, ET_PLAYER, ET_ITEM, ET_MISSILE, ET_MOVER, ET_BEAM, ET_PORTAL, ET_SPEAKER, ET_PUSH_TRIGGER, ET_TELEPORT_TRIGGER, ET_INVISIBLE, ET_GRAPPLE, else the number) and its class | done | each kind in words (general, player, item, missile, mover, beam, portal, speaker, push trigger, teleport trigger, invisible, grapple), past them its number: games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.forceteam | `forceteam <player> <team>` | puts a player (by name or slot) on a team | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.game_memory | `game_memory` | prints how much of the rules' memory pool is used | not-taken | our design: no fixed pool to report |
| svcmd.addbot | `addbot <botname> [skill 1-5] [team] [msec delay] [altname]` | adds a bot | done | the window's server and the dedicated one seat a roster bot by name and skill 1 to 5 with its player info, team and name (games/shooters_edge/games/q3/bots/q3_module.cpp, games/shooters_edge/games/q3/server/q3_bot_roster.cpp, games/shooters_edge/games/q3/net/q3_serve_bots.cpp); the delay is not kept (the bot joins at once) |
| svcmd.botlist | `botlist` | lists the bots that can be added | done | the window's server and the dedicated one print the roster (games/shooters_edge/games/q3/server/q3_server.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp) |
| svcmd.abort_podium | `abort_podium` | single player: stops the winner's celebration on the stand | done | the server console's word cuts the winner's gesture short (games/shooters_edge/games/q3/server/q3_podium.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp) |
| svcmd.addip | `addip <ip-mask>` | adds an address filter (`*` for any byte) and writes the list back to `g_banIPs` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.removeip | `removeip <ip-mask>` | removes one | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.listip | `listip` | shows the filter list | done | printed by our rules as `Filters: <list>`: games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.say | `say <text>` on a dedicated server | everyone reads `server: <text>` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| svcmd.other | anything else typed on a dedicated server | is said to everyone as `server: <the whole line>` | done | games/shooters_edge/games/q3/server/q3_commands.cpp |

## The spawn table: what a map may hold (`ent.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| ent.key.common | keys every entity reads: `classname`, `origin`, `model`, `model2`, `spawnflags`, `speed`, `target`, `targetname`, `message`, `team`, `wait`, `random`, `count`, `health`, `dmg`, `angles`, `angle`, `targetShaderName`, `targetShaderNewName` (`light` ignored) | the fields the map's text fills; `angle` is a yaw, with -1 up and -2 down for movers | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.key.notsingle | `notsingle 1` | the entity is left out of a single-player game | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.key.notteam | `notteam 1` | left out of team games | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.key.notfree | `notfree 1` | left out of games without teams | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.key.notq3a | `notq3a 1` | left out of Quake III Arena (a Team Arena-only thing) | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.key.gametype | `gametype "<names>"` | spawned only when the list holds the game type's name: ffa, tournament, single, team, ctf, oneflag, obelisk, harvester | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.limits | the entity text's limits | 64 keys and 4096 bytes an entity; a map must open with the world; faults stop the map with a reason | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.unknown | an unknown class | is dropped with a console line | done | "No rule makes anything of a map entity of class <name>.": games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.target.shader | `targetShaderName` + `targetShaderNewName` on anything that fires targets | swaps one material for another on every client when it fires (the shader state text) | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| ent.target.fire | `target` / `targetname` | firing: every entity of that name is used; the user must not target itself | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| ent.team.chain | `team "<name>"` on movers and items | movers of one team move as one; items of one team take turns to appear | done | games/shooters_edge/games/q3/server/q3_frame.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ent.worldspawn | `worldspawn`: `music`, `message`, `gravity` (800) | the map's music, its name shown while loading, its gravity | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.worldspawn.dust | `worldspawn`: `enableDust`, `enableBreath` | read into two settings a Team Arena client uses | not-taken | `docs/goals/M65j.md` ("the host's, not the rules'": the dust settings); they mean nothing without Team Arena (`ta.all`) |
| ent.info_player_start | `info_player_start` | the same as `info_player_deathmatch` | done | games/shooters_edge/games/q3/server/q3_spawn.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| ent.info_player_deathmatch | `info_player_deathmatch`; keys `nobots`, `nohumans`, `target` | a place players appear; its targets fire when someone spawns on it | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| ent.info_player_deathmatch.initial | spawnflag 1 `initial` | a player's first spawn in a match is at an initial spot | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| ent.info_player_intermission | `info_player_intermission`; `target` | where the intermission is seen from, looking at its target | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| ent.info_null | `info_null` | a place the map tools used; removed | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.info_notnull | `info_notnull` | a place others point at (a jump pad's apex) | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.info_camp | `info_camp` | a place for bots to camp | done | kept as a place: games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.func_group | `func_group` | brushes grouped for the editor; removed | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.light | `light` | used by the map tools; removed | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.misc_model | `misc_model` | baked into the map by the tools; removed | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.misc_teleporter_dest | `misc_teleporter_dest` | where a teleporter leads | done | games/shooters_edge/games/q3/server/q3_spawn.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_position | `target_position` | a place others point at | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.path_corner | `path_corner`; `target`, `speed`, `wait` | a stop on a train's way: the next corner, the speed to it, the wait there | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.item_botroam | `item_botroam` | a hint for bots; nothing in the match | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| ent.mover.common | every mover: `model2`, `color`, `light`, `dmg` | an extra model drawn with it, a steady light, the harm to what blocks it | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.mover.push | movers push | a mover carries or pushes players, items and missiles; what cannot give way blocks it (or is crushed) | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_door | `func_door`; `angle`, `speed` (100), `wait` (3, -1 never), `lip` (8), `dmg` (2), `health`, `targetname`, `team` | a door that opens when touched (a touch field is made round it), used, or shot open | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_door.start_open | spawnflag 1 `START_OPEN` | the door starts at its far end and works in reverse | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_door.crusher | spawnflag 4 `CRUSHER` | a blocked door keeps pressing and hurting instead of going back | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_door.spectator | a door and spectators | a spectator touching a door's field is carried through to its other side | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_plat | `func_plat`; `lip` (8), `height` (the model's), `speed` (200), `dmg` (2) | a lift: waits at the bottom, rises when stepped on, goes back after a second | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_button | `func_button`; `angle`, `speed` (40), `wait` (1, -1 never), `lip` (4), `health`, `target` | moves in when touched (or shot when it has health), fires its targets, comes back | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_train | `func_train`; `target`, `speed` (100), `dmg` (2), `noise` | rides between path corners for ever, starting at the first | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_train.block_stops | spawnflag 4 `BLOCK_STOPS` | a blocked train stops and does no harm instead of killing what blocks it | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_train.flags | spawnflags 1 `START_ON`, 2 `TOGGLE` | named for the editor; the rules give them no effect | done | no effect in ours either: games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_static | `func_static` | a brush model that stands still (may be pushed by its team) | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_rotating | `func_rotating`; `speed` (100), `dmg` (2) | turns for ever about z | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_rotating.axes | spawnflags 4 `X_AXIS`, 8 `Y_AXIS` | turns about that axis instead | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_bobbing | `func_bobbing`; `height` (32), `speed` (4 s a cycle), `phase` (0..1), `dmg` (2) | bobs up and down on a sine | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_bobbing.axes | spawnflags 1 `X_AXIS`, 2 `Y_AXIS` | bobs along that axis instead | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_pendulum | `func_pendulum`; `speed` (30 degrees each way), `phase`, `dmg` (2) | swings; its period comes from its length and gravity | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ent.func_timer | `func_timer`; `wait` (1), `random` (0; must be below wait) | fires its targets every wait +/- random seconds; used: switched on or off | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.func_timer.start_on | spawnflag 1 `START_ON` | runs from the map's start | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_always | `trigger_always` | fires its targets once, 300 ms after the map starts | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_multiple | `trigger_multiple`; `wait` (0.5, -1 once), `random` (0) | fires its targets when a player touches it, then rests | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_multiple.teams | spawnflags 1 red only, 2 blue only | only that team's players set it off | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_push | `trigger_push`; `target` | a jump pad: throws a player so that he passes its target as the top of the leap; predicted by the client | done | games/shooters_edge/games/q3/server/q3_triggers.cpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| ent.target_push | `target_push`; `speed` (1000), `angle` or `target` | when used, throws its user that way or toward the target | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_push.bouncepad | spawnflag 1 `bouncepad` | plays the jump pad's noise instead of the wind's | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_teleport | `trigger_teleport`; `target` | a player who touches it appears at its target, thrown forward at 400, his view turned | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_teleport.spectator | spawnflag 1 `SPECTATOR` | only spectators may use it (and it is not shown to clients) | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_hurt | `trigger_hurt`; `dmg` (5) | hurts what touches it, each server frame | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_hurt.start_off | spawnflag 1 `START_OFF` | off until used; using it toggles it | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_hurt.silent | spawnflag 4 `SILENT` | no sound | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_hurt.no_protection | spawnflag 8 `NO_PROTECTION` | nothing stops the damage (armour, the battle suit, god mode) | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.trigger_hurt.slow | spawnflag 16 `SLOW` | hurts once a second | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_give | `target_give`; `target` | gives its user every item it targets | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_remove_powerups | `target_remove_powerups` | takes away its user's timed powers; a carried flag goes home | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_delay | `target_delay`; `wait` or `delay` (1), `random` | fires its targets after the wait | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_score | `target_score`; `count` (1) | gives its user that many points | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_print | `target_print`; `message` | centre-prints the message to everyone | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_print.teams | spawnflags 1 `redteam`, 2 `blueteam` | only that team reads it | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_print.private | spawnflag 4 `private` | only its user reads it | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_speaker | `target_speaker`; `noise` (needed; a leading `*` plays the user's own voice), `wait`, `random` | plays a sound when used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_speaker.looped | spawnflags 1 `looped-on`, 2 `looped-off` | a looping sound, on or off at the start; using it toggles it | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_speaker.global | spawnflag 4 `global` | heard everywhere at full volume | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_speaker.activator | spawnflag 8 `activator` | heard only by its user | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_laser | `target_laser`; `target` or `angle`, `dmg` | a beam that hurts what it ends on, 10 times a second; used: on or off | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_laser.start_on | spawnflag 1 `START_ON` | on from the start | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_teleporter | `target_teleporter`; `target` | teleports its user to its target | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_relay | `target_relay` | fires its targets when used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_relay.teams | spawnflags 1 `RED_ONLY`, 2 `BLUE_ONLY` | only for a user of that team | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_relay.random | spawnflag 4 `RANDOM` | fires one of its targets, picked at random | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_kill | `target_kill` | kills its user (100000 damage, nothing protects) | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.target_location | `target_location`; `message`, `count` (0..7 the colour) | names the place round it for team chat and the team overlay | done | games/shooters_edge/games/q3/server/q3_triggers.cpp, games/shooters_edge/games/q3/server/q3_team.cpp |
| ent.misc_portal_surface | `misc_portal_surface`; `target` | the nearest portal surface shows the view from its target camera, or a mirror with none | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.misc_portal_camera | `misc_portal_camera`; `roll`, `angles` or `target` | a portal's eye | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.misc_portal_camera.rotate | spawnflags 1 `slowrotate`, 2 `fastrotate`, 4 `noswing` | the camera's view turns slowly or fast; no swing | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.shooter_rocket | `shooter_rocket`; `target` or `angle`, `random` (1 degree) | fires a rocket when used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ent.shooter_grenade | `shooter_grenade` | fires a grenade when used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.shooter_plasma | `shooter_plasma` | fires a plasma ball when used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ent.team_CTF_redplayer | `team_CTF_redplayer` | where red players appear at a capture game's start | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| ent.team_CTF_blueplayer | `team_CTF_blueplayer` | the same for blue | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| ent.team_CTF_redspawn | `team_CTF_redspawn` | where red players respawn in a capture game | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| ent.team_CTF_bluespawn | `team_CTF_bluespawn` | the same for blue | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| ent.item.common | every item class: `wait`, `random`, `team`, `targetname`, `target` | an item's own respawn time and its spread; items of a team take turns; a named item stays away until used; picking it up fires its targets | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ent.item.suspended | spawnflag 1 `suspended` on any item | the item hangs where it was placed instead of dropping to the floor | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ent.item.drop-to-floor | an item's start | dropped to the floor under it two frames after the start; one that starts inside a wall is removed with a console line | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ent.item.noglobalsound | `noglobalsound 1` on a power-up | its pickup sound is heard only nearby | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ent.item.powerup-delay | a power-up at the map's start | first appears 45 +/- 15 seconds into the match | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |

## The item list (`item.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| item.item_armor_shard | `item_armor_shard` "Armor Shard" | 5 armour, up to twice the player's maximum; back after 25 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_armor_combat | `item_armor_combat` "Armor" | 50 armour; back after 25 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_armor_body | `item_armor_body` "Heavy Armor" | 100 armour; back after 25 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.armor.rule | armour's pickup rule | not taken at twice the maximum (200); never raised past it | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_health_small | `item_health_small` "5 Health" | 5 health, up to twice the maximum; back after 35 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_health | `item_health` "25 Health" | 25 health, up to the maximum only; back after 35 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_health_large | `item_health_large` "50 Health" | 50 health, up to the maximum only; back after 35 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_health_mega | `item_health_mega` "Mega Health" | 100 health, up to twice the maximum; back after 35 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.health.rule | health's pickup rule | the 5 and the 100 may be taken until twice the maximum; the others only below the maximum | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.weapon_gauntlet | `weapon_gauntlet` "Gauntlet" | the gauntlet; no ammo | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_shotgun | `weapon_shotgun` "Shotgun" | with 10 shells | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_machinegun | `weapon_machinegun` "Machinegun" | with 40 bullets | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_grenadelauncher | `weapon_grenadelauncher` "Grenade Launcher" | with 10 grenades | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_rocketlauncher | `weapon_rocketlauncher` "Rocket Launcher" | with 10 rockets | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_lightning | `weapon_lightning` "Lightning Gun" | with 100 lightning | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_railgun | `weapon_railgun` "Railgun" | with 10 slugs | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_plasmagun | `weapon_plasmagun` "Plasma Gun" | with 50 cells | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_bfg | `weapon_bfg` "BFG10K" | with 20 shots | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon_grapplinghook | `weapon_grapplinghook` "Grappling Hook" | the hook; never runs dry | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.weapon.rule | a weapon's pickup rule | always taken; a player who holds less ammo than the weapon's amount is topped up to it, one who holds more gets 1; a dropped weapon and any weapon in team deathmatch give the full amount; ammo never passes 200; a `count` from the map replaces the amount (below 0: none) | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.weapon.respawn | a weapon's return | after `g_weaponrespawn` (5 s), in team deathmatch `g_weaponTeamRespawn` (30 s) | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.ammo_shells | `ammo_shells` "Shells" | 10 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_bullets | `ammo_bullets` "Bullets" | 50 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_grenades | `ammo_grenades` "Grenades" | 5 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_cells | `ammo_cells` "Cells" | 30 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_lightning | `ammo_lightning` "Lightning" | 60 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_rockets | `ammo_rockets` "Rockets" | 5 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_slugs | `ammo_slugs` "Slugs" | 10 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo_bfg | `ammo_bfg` "Bfg Ammo" | 15 | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.ammo.rule | ammo's pickup rule | not taken at 200; never raised past 200; back after 40 s | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.holdable_teleporter | `holdable_teleporter` "Personal Teleporter" | carried until used: takes the player to a spawn point, dropping a flag he carries where he stood; back after 60 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| item.holdable_medkit | `holdable_medkit` "Medkit" | carried until used: health set to the maximum + 25 (only usable below that); back after 60 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| item.holdable.rule | a holdable's pickup rule | only one may be carried; not taken while one is held | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.item_quad | `item_quad` "Quad Damage" | 30 s of damage times `g_quadfactor`; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.item_enviro | `item_enviro` "Battle Suit" | 30 s; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.item_haste | `item_haste` "Speed" | 30 s; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.item_invis | `item_invis` "Invisibility" | 30 s; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.item_regen | `item_regen` "Regeneration" | 30 s; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.item_flight | `item_flight` "Flight" | 60 s; back after 120 s | done | games/shooters_edge/games/q3/defs/q3_items.cpp |
| item.powerup.rule | a power-up's pickup rule | always taken; the time adds to what is left (a fresh one starts on a whole second); its `count` from the map replaces the seconds; a dropped one gives what was left | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.powerup.denied | a power-up taken in front of someone | a living player within 192 units who was looking at it and could see it hears "denied" | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.powerup.global-sound | a power-up's pickup sound | heard by everyone (unless `noglobalsound`) | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.team_CTF_redflag | `team_CTF_redflag` "Red Flag" | the red flag (capture the flag only) | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/server/q3_team.cpp |
| item.team_CTF_blueflag | `team_CTF_blueflag` "Blue Flag" | the blue flag | done | games/shooters_edge/games/q3/defs/q3_items.cpp, games/shooters_edge/games/q3/server/q3_team.cpp |
| item.flag.rule | a flag's pickup rule | the enemy's flag is always taken; one's own is touched only when dropped (to return it) or while carrying the enemy's (to capture); outside capture the flag flags are not spawned | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_team.cpp |
| item.touch | touching an item | the player within a box round the item's place where it is now: 44 ahead and 50 behind on x, 36 each way on y and z | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| item.predicted | a predicted pickup | a client that predicts its pickups (`cg_predictItems`) is not sent the pickup event twice | done | games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| item.dead | the dead and spectators | pick up nothing | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.dropped | a dropped item | thrown from the dead at 150 units a second with 200 +/- 50 upward, bounces at half speed, comes to rest, gone after 30 s; never returns | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.dropped.flag | a dropped flag | lies for 30 s, then goes home | done | games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/server/q3_team.cpp |
| item.nodrop | an item dropped where nothing may lie | is removed (a flag goes home) | done | games/shooters_edge/games/q3/server/q3_pickups.cpp; the recorded matches do not reach it (`porting/parity/q3-game/README.md`) |
| item.registered | the items a map uses | told to clients as a text of 0s and 1s so they load only those | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| item.respawn.event | an item's return | told with an event (a sound; a power-up's is heard everywhere) | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |

## Weapons' numbers (`wpn.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| wpn.muzzle | where a shot starts | the eye (the place raised by the view height), 14 units along the aim, cut to whole units | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.clock | the weapon clock | a shot adds the weapon's time; haste divides it by 1.3; a dry weapon clicks and adds 500 ms; a shot takes 1 ammo unless the weapon never runs dry | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| wpn.switch | changing weapon | 200 ms to lower, 250 ms to raise; a dead player's weapon is none | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| wpn.quad | Quad Damage on a shot | every damage and blast damage is multiplied by `g_quadfactor`; firing with it plays its sound | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.accuracy | accuracy counted | a shot counts (not the gauntlet's, not the hook's); a hit on an enemy counts once a shot | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.gauntlet.damage | Gauntlet: 50 damage | a hit on what stands within 32 units of the muzzle, while attack is held | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.gauntlet.reload | Gauntlet: 400 ms | between hits; the clock only starts when something is hit | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| wpn.gauntlet.award | Gauntlet kill | the "humiliation" award | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| wpn.machinegun.damage | Machinegun: 7 damage (5 in team deathmatch) | one bullet a shot | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.machinegun.spread | Machinegun: spread 200 | the bullet's end is thrown within a disc round the aim (200 x 16 units at 131072) | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.machinegun.reload | Machinegun: 100 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.machinegun.ammo | Machinegun: 100 bullets at spawn (50 in team deathmatch) | the ammo a spawn starts with | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| wpn.shotgun.damage | Shotgun: 11 pellets of 10 | what a hit costs | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.shotgun.spread | Shotgun: spread 700 | each pellet thrown in a square round the aim from a seed the client shares, so both draw the same pattern | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.shotgun.reload | Shotgun: 1000 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.grenade.damage | Grenade Launcher: 100 direct, 100 blast, radius 150 | what a hit costs | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.grenade.flight | Grenade: 700 units a second, falls, bounces keeping 0.65 of its speed, rests on a floor below 40 units a second, goes off after 2.5 s or on a body | thrown a little above the aim | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.grenade.reload | Grenade Launcher: 800 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.rocket.damage | Rocket Launcher: 100 direct, 100 blast, radius 120 | what a hit costs | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.rocket.flight | Rocket: 900 units a second, straight, goes off after 15 s | the missile's flight | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.rocket.reload | Rocket Launcher: 800 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.lightning.damage | Lightning Gun: 8 damage a shot | a beam of 768 units that hurts what it ends on | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.lightning.reload | Lightning Gun: 50 ms | the firing flag is held while it fires | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.railgun.damage | Railgun: 100 damage | a line of 8192 units through up to 4 bodies, until something solid | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.railgun.reload | Railgun: 1500 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.railgun.award | Railgun: two hits in a row | the "impressive" award; a miss starts the count again | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.plasma.damage | Plasma Gun: 20 direct, 15 blast, radius 20 | what a hit costs | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.plasma.flight | Plasma: 2000 units a second, straight, gone after 10 s | the missile's flight | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.plasma.reload | Plasma Gun: 100 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.bfg.damage | BFG10K: 100 direct, 100 blast, radius 120 | what a hit costs | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.bfg.flight | BFG: 2000 units a second, straight, gone after 10 s | the missile's flight | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.bfg.reload | BFG10K: 200 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.hook.flight | Grappling Hook: 800 units a second, gone after 10 s | sticks in what it hits (follows a player it hits), pulls its owner at 800 while attack is held; let go when released or the owner dies | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| wpn.hook.reload | Grappling Hook: 400 ms | the weapon clock one shot adds | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.hook.sky | a hook thrown at the sky | is removed | done | games/shooters_edge/games/q3/server/q3_weapons.cpp; the recorded matches do not reach it (`porting/parity/q3-game/README.md`) |
| wpn.missile.prestep | a missile's start | 50 ms on its way already when fired | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| wpn.missile.sky | a missile at the sky | vanishes without a blast | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.missile.owner | a missile and its owner | passes through whoever fired it | done | kits/gen3/space_impl.hpp, games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.missile.direct | a direct hit | the one hit takes the direct damage and none of the blast; the blast is counted from the impact | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| wpn.blast | a blast | damage falls evenly with the distance to the victim's box, to nothing at the radius; needs a line of sight to the victim's middle or one of four corners 15 units out; pushes from 24 units below | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| wpn.knockback | knockback | a hit pushes by its damage (at most 200) times `g_knockback` over a mass of 200, and holds the victim's steering for 50 to 200 ms | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| wpn.bullet.pass | a bullet's line | cut to whole units toward the shooter so the mark is never inside the wall | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |

## Means of death (`mod.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| mod.unknown | 0 `MOD_UNKNOWN` | no cause known | done | games/shooters_edge/games/q3/defs/q3_arms.hpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| mod.shotgun | 1 `MOD_SHOTGUN` | a shotgun pellet | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.gauntlet | 2 `MOD_GAUNTLET` | the gauntlet | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.machinegun | 3 `MOD_MACHINEGUN` | a bullet | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.grenade | 4 `MOD_GRENADE` | a grenade's direct hit | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.grenade-splash | 5 `MOD_GRENADE_SPLASH` | a grenade's blast | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.rocket | 6 `MOD_ROCKET` | a rocket's direct hit | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.rocket-splash | 7 `MOD_ROCKET_SPLASH` | a rocket's blast | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.plasma | 8 `MOD_PLASMA` | a plasma ball's hit | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.plasma-splash | 9 `MOD_PLASMA_SPLASH` | a plasma ball's blast | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.railgun | 10 `MOD_RAILGUN` | the railgun | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.lightning | 11 `MOD_LIGHTNING` | the lightning gun | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.bfg | 12 `MOD_BFG` | a BFG ball's hit | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.bfg-splash | 13 `MOD_BFG_SPLASH` | a BFG ball's blast | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.water | 14 `MOD_WATER` | drowning | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| mod.slime | 15 `MOD_SLIME` | slime | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| mod.lava | 16 `MOD_LAVA` | lava | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| mod.crush | 17 `MOD_CRUSH` | crushed by a mover | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| mod.telefrag | 18 `MOD_TELEFRAG` | someone appeared where the victim stood | done | games/shooters_edge/games/q3/server/q3_players.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp |
| mod.falling | 19 `MOD_FALLING` | a fall | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| mod.suicide | 20 `MOD_SUICIDE` | the kill command | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| mod.target-laser | 21 `MOD_TARGET_LASER` | a map's laser | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| mod.trigger-hurt | 22 `MOD_TRIGGER_HURT` | a map's hurt field | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| mod.grapple | 23 `MOD_GRAPPLE` | the hook | done | games/shooters_edge/games/q3/defs/q3_arms.hpp |
| mod.log-names | the names in the log | a kill's log line ends with the cause's name as written above (`MOD_ROCKET_SPLASH`), or `<bad obituary>` | done | games/shooters_edge/games/q3/server/q3_combat.cpp |

## Game types and their rules (`gt.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| gt.ffa | `g_gametype 0` Free For All | everyone against everyone; the first to the frag limit wins | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.ffa.score | scoring a kill | +1 for a kill, -1 for killing oneself or dying to the world, -1 for killing a teammate; nothing counts in a warm-up; a score plum shows at the kill | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| gt.ranks | ranks | players sorted by score (spectators last, those still connecting after them); each is told his rank, with a tied flag; a team game tells each the side's standing (0 leading, 1 behind, 2 tied) | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_rank_sort.hpp |
| gt.lead-sounds | the lead changing in free for all | a player whose rank changes to or from first hears it (the client plays "taken the lead" and the like off his rank) | done | the rank told: games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.tourney | `g_gametype 1` Tournament | two play, the rest wait in line | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.tourney.queue | the tournament queue | a joiner goes to the line's end; when a seat is free the one who has waited longest plays | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp |
| gt.tourney.end | a tournament match's end | the winner is given a win and the loser a loss (shown on the scoreboard); the loser goes to the line's end; the match restarts on the same map | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.tourney.forfeit | a tournament player leaving | the other is given the win; a player who steps out or disconnects mid-match takes a loss; leaving during the countdown stops it | done | games/shooters_edge/games/q3/server/q3_players.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.tourney.warmup | a tournament's warm-up | always: waits for two players, then counts down | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.sp | `g_gametype 2` Single Player | a free for all against bots on the ladder: its own intermission (the winners' stand), no log file, no waiting at intermission, cannot be voted for | done | the rules' branches (games/shooters_edge/games/q3/server/q3_match.cpp, q3_frame.cpp), the arena's limits and bots and the winners' stand (`rule.sp.*`); tests/shooters_edge_q3_single_test.cpp, the `se-q3-single` lab |
| gt.team | `g_gametype 3` Team Deathmatch | red against blue; a kill is a point for the side; the side at the frag limit wins | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| gt.team.weapons | team deathmatch's weapons | a weapon picked up always gives its full ammo and returns after 30 s; the machinegun does 5 and starts with 50 bullets | done | games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| gt.team.powerups | team deathmatch's dead | team deathmatch's dead keep their timed powers to themselves: only the weapon is dropped (`rule.death.drop`) | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| gt.team.sounds | a team's score changing | everyone hears red scores, blue scores, red takes the lead, blue takes the lead, teams are tied, as it happens | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.team.pick | which side an undecided player joins | the smaller; with equal sizes the one behind on points; else red | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| gt.team.leader | a team's leader | one player a side is the leader (told in his info); when none is, the first human of the side becomes it; a team vote may name another | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| gt.team.overlay | the team overlay | once a second each player who asked for it (`teamoverlay`) is sent his teammates' place name, health, armour, weapon and powers | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.team.location | a player's place name | the nearest named place he can see, else none; used in team chat | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf | `g_gametype 4` Capture the Flag | red and blue each guard a flag; a capture is a point for the side; the side at the capture limit wins | done | games/shooters_edge/games/q3/server/q3_team.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| gt.ctf.spawns | where capture players appear | at the match's start at their side's player starts, afterwards at their side's respawn spots; with none, an ordinary start | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.take | taking the enemy's flag | touching it picks it up; everyone reads who got it and hears it; no points for it | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.capture | capturing | touching one's own flag at its base while carrying the enemy's: +1 to the side, +5 to the carrier, the capture award, everyone told | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.return | returning one's flag | touching one's own dropped flag sends it home: +1 and everyone told | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.timeout | a dropped flag left alone | goes home by itself after 30 s; everyone told | done | games/shooters_edge/games/q3/server/q3_team.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp |
| gt.ctf.carrier-death | a carrier dying | drops the flag where he fell (it goes home when that is where nothing may lie) | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| gt.ctf.frag-carrier | killing the enemy carrier | +2 on top of the kill, everyone told; the enemy's notes of who hurt their carrier are cleared | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.carrier-danger | killing whoever hurt your carrier in the last 8 s | +2 and the defend award | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.flag-defense | a kill near your own flag | when killer or victim is within 1000 units of the flag's base and it is seen from there: +1 and the defend award | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.carrier-protect | a kill near your carrier | when killer or victim is within 1000 units of your carrier and he is seen: +1 and the defend award | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.return-assist | returning your flag within 10 s before your side captures | +1 and the assist award | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.frag-assist | killing their carrier within 10 s before your side captures | +2 and the assist award | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.status | the flags' state | told to clients as two digits (at base, taken, dropped) whenever it changes | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.sounds | the flags' sounds | everyone hears a flag taken, returned and captured; a taken call is not repeated within 10 s | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| gt.ctf.near-capture | a carrier killed within 200 units of the base he was running to | he and his killer are flagged for the announcer's exclamation | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| gt.ctf.missing-flag | a capture map without a flag | a console warning naming the missing flag | done | "The map has no <flag>: nobody can capture it.": games/shooters_edge/games/q3/server/q3_frame.cpp |
| gt.oneflag | `g_gametype 5, 6, 7` | Team Arena's game types: named in the vote list and the entity `gametype` key only | not-taken | `ta.all` |

## Player rules (`rule.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| rule.connect.ban | a banned address | is refused with a reason | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.password | a wrong password | is refused; "none" as the password and a local client are let in | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.name | a player's name | cleaned: leading spaces and runs of more than three spaces dropped, black never the colour, at most 35 bytes; an empty one becomes `UnnamedPlayer` | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.info | a player's info told to all | name, team, model, head model, colours, handicap, wins, losses, skill (a bot's), task, leader flag | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.model | the model in a team game | read from `team_model` and `team_headmodel` instead of `model` and `headmodel` | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.session | what a player keeps across a restart | team, queue time, spectator state and the watched player, wins, losses, leader flag; forgotten when the game type changed | done | games/shooters_edge/games/q3/server/q3_frame.cpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.connect.first-team | a new player's seat | free for all: plays (or watches when the match is full); tournament: the line; a team game: watches, or the smaller side under `g_teamAutoJoin`; `team s` in his info: watches | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.loadout | a spawn's loadout | gauntlet and machinegun with 100 bullets (50 in team deathmatch), the hook's ammo endless, health the maximum + 25, no armour | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.health | health limits | the maximum is 100 (the handicap); pickups raise it to at most 200; above the maximum it falls 1 a second | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.spawn.armor | armour limits | at most 200; above the maximum (100) it falls 1 a second | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.handicap | `handicap` in a player's info (1..100) | his maximum health, and his damage dealt is scaled by it over 100 | done | games/shooters_edge/games/q3/server/q3_players.cpp, games/shooters_edge/games/q3/defs/q3_body.hpp |
| rule.spawn.select | where a player respawns | the map's starts that nobody stands on, sorted by distance from where he died; one of the farther half at random | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.initial | a first spawn | at a start marked initial when there is one, else as any respawn | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.bots-humans | starts for bots or for people only | `nobots` and `nohumans` starts are skipped for the other kind | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.telefrag | appearing on someone | kills whoever is in the box (100000 damage, nothing protects) | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.event | appearing | a teleport-in effect and sound (not for spectators); the spot's targets fire; the weapon is raised; 100 ms before moving | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.spawn.none | a map with no start | stops with a reason | done | "the map has no player start": games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.respawn | respawning | not before 1.7 s after death; then on attack or use; forced after `g_forcerespawn` seconds | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.fall | falling damage | a far landing costs 10, a medium one 5 (the move decides which by the landing speed; none into water or on a no-damage surface); off under `dmflags 8` | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| rule.drown | drowning | 12 s of air; then every second a hurt that starts at 2 and grows by 2 to 15, past armour; surfacing gives the air back | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.lava-slime | lava and slime | lava 30 and slime 10 for each level of depth (feet, waist, head), at the pain timer's pace | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.armor.absorb | armour's share | armour takes 66 % of a hit, rounded up, as far as it lasts; the rest is health; some harm goes past armour (drowning) | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| rule.damage.min | least damage | a hit that lands does at least 1 | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| rule.damage.self | one's own blast | costs half | done | games/shooters_edge/games/q3/defs/q3_body.hpp |
| rule.damage.friendly | friendly fire | with `g_friendlyFire 0` a teammate's hit does no damage (it still pushes); a hit on a teammate counts against the hit beeps | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.damage.god | god mode and no-clip | take no damage | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.damage.feedback | what the victim is told | the direction and amount of the hits of a frame (a blend and a view kick on his client), his last attacker, a pain event with his health at most every 700 ms | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.damage.hits | what the attacker is told | a hit counter the client beeps on, and the victim's health and armour | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.power.quad | Quad Damage | damage times `g_quadfactor` (3) | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| rule.power.haste | Speed | runs 1.3 times as fast and fires 1.3 times as often | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/defs/q3_arms.hpp |
| rule.power.regen | Regeneration | each second +15 health below the maximum (to at most 1.1 times it), else +5 up to twice the maximum; no decay while held | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.power.suit | Battle Suit | no harm from blasts, falls, lava, slime or drowning; direct hits cost half | done | games/shooters_edge/games/q3/defs/q3_body.hpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.power.invis | Invisibility | others' clients draw the player nearly unseen (told as a power bit) | done | games/shooters_edge/games/q3/defs/q3_player_entity.hpp |
| rule.power.flight | Flight | the player flies while it lasts | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| rule.power.expire | a power running out | ends at its time; the client warns before | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.death.score | a death | counts the victim's deaths; scores the killer (`gt.ffa.score`); remembers the last kill for the excellent award | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.death.drop | what the dead drop | the weapon in hand with its ammo (never the gauntlet, machinegun or hook; a weapon being lowered counts as the next one); timed powers with the time left, 45 degrees apart, in every game type but team deathmatch; a carried flag always | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.death.gib | gibs | a body at -40 health or less is gibbed (not where nothing may lie, not with blood off); the kill command always gibs; a corpse can still be gibbed | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.death.view | the dead player's view | turns toward his killer; he sees the scoreboard | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.death.corpse | corpses | a respawning player leaves his body behind: 8 bodies at most, the oldest reused; a body sinks into the floor after 5 s and is gone at 6.5 s | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| rule.death.anim | the death animation | one of three, in turn | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.award.excellent | "excellent" | two kills within 3 s | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.award.impressive | "impressive" | two railgun hits in a row | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| rule.award.gauntlet | "humiliation" | a kill with the gauntlet; the victim is told too | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| rule.award.defend | "defend" | the capture game's defence bonuses | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| rule.award.assist | "assist" | the capture game's assists | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| rule.award.capture | "capture" | capturing the flag | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| rule.award.sprite | an award's mark | shown over the player for 2 s; a newer award replaces it | done | games/shooters_edge/games/q3/server/q3_combat.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.use.holdable | the use button | uses the carried item once a press | done | games/shooters_edge/games/q3/defs/q3_move.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.gesture | the gesture button | a taunt animation and event | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| rule.talk | typing | a player with the talk button down shows a balloon and cannot fire | done | games/shooters_edge/games/q3/defs/q3_move.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.lag | a player whose commands stop | shows the connection mark after a second | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.inactivity | idling | a player who presses nothing for `g_inactivity` seconds is warned 10 s before and then dropped; a local client never | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.command.window | a command's time | held to within 200 ms ahead and 1000 ms behind the server's clock; a step is at most 200 ms | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/server/q3_server.cpp |
| rule.spectator.move | a free spectator | flies at 400 through nothing solid, touches only teleporters and doors' fields | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.spectator.follow | a following spectator | sees through the watched player's eyes; attack steps to the next player; a watched player who leaves or turns spectator frees him | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/server/q3_commands.cpp |
| rule.spectator.scoreboard | a scoreboard spectator | sees the scoreboard only | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.intermission.start | a match's end | a second after the limit is hit everyone is moved to the intermission spot (the dead are respawned first) and sent the scores | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.intermission.spot | the intermission's view | the map's intermission spot looking at its target; with none, a player start | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.intermission.ready | leaving the intermission | not before 5 s; then when every human has pressed attack or use; else 10 s after the first did; the ready ones are marked on the scoreboard | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.exit.next | what follows | a tournament restarts with the next in line; else the server runs `vstr nextmap`; scores are cleared and players put back | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| rule.exit.tied | a tied score | no limit ends the match while the two best (or the sides) are tied: sudden death | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.exit.timelimit | the time limit | ends the match after `timelimit` minutes of play (not in a warm-up) | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.exit.fraglimit | the frag limit | needs two players; a side's or a player's score reaching it ends the match (not in capture the flag) | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.exit.capturelimit | the capture limit | a side's captures reaching it ends a capture game | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.warmup | the warm-up | with `g_doWarmup`: waits until two players (a side each in capture the flag) are in, counts down `g_warmup` seconds, then restarts the match; kills score nothing meanwhile; changing `g_warmup` restarts the count | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| rule.vote.time | a vote | lasts 30 s; passes at once when yes is more than half of the voters, fails when no is half or more, fails at the time-out; a passed vote is run 3 s later | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.vote.voters | who votes | connected humans who are not spectators; a player leaving or changing sides is counted out | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.vote.max | three votes a player | a player who has called three is refused | not-taken | our design: nothing ever raises the count in the original, so the refusal can never be read; ours has no count |
| rule.vote.team | a team's vote | the same among one side; `leader` makes the named player the leader | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| rule.frame.missiles | the frame's order | movers, then missiles and items, then the players' ends; a think runs when its time comes | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| rule.items.gravity | free things | dropped items and bodies fall and come to rest on floors; whatever falls where nothing may lie is removed | done | games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/server/q3_frame.cpp |
| rule.crush | being crushed | what blocks a mover takes its damage each try; bodies and dropped items in its way are removed (99999 damage to what will not go) | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| rule.jump-pad | a jump pad's throw | the velocity that reaches its target as the top of the arc under the map's gravity; the player's own jump is held off | done | games/shooters_edge/games/q3/server/q3_triggers.cpp, games/shooters_edge/games/q3/defs/q3_move.cpp |
| rule.teleport | being teleported | lifted 1 unit, thrown forward at 400, the view set, 160 ms held; kills whoever is there; an effect at both ends | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| rule.footsteps | footsteps | none under `dmflags 32` | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| rule.fov | field of view | held at 90 on clients under `dmflags 16` | done | the flag told in the server info: games/shooters_edge/games/q3/net/q3_serve.cpp; the hold is the client's |
| rule.sp.podium | single player: the winners' stand | at intermission the three best are stood on a stand in front of the view, the winner celebrates, and the results are handed to the menu (`postgame ...`) | done | the stand and the first three on it facing the view, the winner's gesture and taunt two seconds in, the report asked of the console (games/shooters_edge/games/q3/server/q3_podium.cpp); the window's server keeps the report for the menu (`Q3Server::postgame`); drawn from the intermission's view in the `se-q3-single` lab |
| rule.sp.arena-limits | single player: the arena's limits | the frag and time limits come from the arena's description (10 frags when it names none); a training arena delays the bots 10 s more | done | the arena's limits asked of the server as a level starts, 10 frags when it names none, its bots joining 2 s in and 1.5 s apart (10 s more on the training level) at `g_spSkill` held to 1..5 (games/shooters_edge/games/q3/server/q3_arenas.cpp, games/shooters_edge/games/q3/server/q3_bot_fill.cpp) |
| rule.log | the match log | every start, connect, info change, begin, kill, item, chat line, exit and score written with the match clock (`  m:ss `) | done | games/shooters_edge/games/q3/server/q3_pool.cpp makes the lines, games/shooters_edge/games/q3/net/q3_dedicated.cpp (`keep_log`) writes them |

## Messages the rules print or centre-print (`msg.*`)

`<name>` stands for a player's name, `^7` for the white colour mark the rules put after it. "print" lines go to the player's console and notify area, "centre" lines to the middle of the screen, "log" lines to the match log, "console" lines to the server's console.

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| msg.connect | print to all: `<name>^7 connected` | a player's first connect | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.enter | print to all: `<name>^7 entered the game` | a player begins (not in a tournament) | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.rename | print to all: `<old name>^7 renamed to <name>` | a name changed | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.refuse.banned | connect refused: `You are banned from this server.` | a filtered address | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.refuse.password | connect refused: `Invalid password` | a wrong password | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.refuse.bot | connect refused: `BotConnectfailed` | a bot that could not be set up | done | a Quake III bot that cannot get its own mind is refused with "Fatal: couldn't set up <name>: <why>." in red and is not added (`games/shooters_edge/games/q3/bots/q3_module.cpp`) |
| msg.drop.inactive | drop: `Dropped due to inactivity` | the idle player put out | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| msg.inactive.warn | centre: `Ten seconds until inactivity drop!` | the warning before it | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| msg.join.red | centre to all: `<name>^7 joined the red team.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.join.blue | centre to all: `<name>^7 joined the blue team.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.join.spectators | centre to all: `<name>^7 joined the spectators.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.join.battle | centre to all: `<name>^7 joined the battle.` | joining a game without teams | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.full.red | centre: `Red team has too many players.` | joining refused under force balance | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.full.blue | centre: `Blue team has too many players.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.is.blue | print: `Blue team` | the answer to `team` with no word | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.is.red | print: `Red team` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.is.free | print: `Free team` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.is.spectator | print: `Spectator team` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.team.too-soon | print: `May not switch teams more than once per 5 seconds.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.chat.say | chat: `<name>^7: ^2<text>` | chat to all, the text green | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.chat.team | team chat: `(<name>^7) (<place>): ^5<text>` | team chat, cyan; the place only when one is known | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.chat.tell | chat: `[<name>^7] (<place>): ^6<text>` | a tell, magenta; the place only for a teammate in a team game | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.chat.console | console of a dedicated server: `<name>: <text>` | chat echoed | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.voice.console | console of a dedicated server: `voice: <name> <id>` | a voice chat echoed | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.cheat.off | print: `Cheats are not enabled on this server.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.cheat.dead | print: `You must be alive to use this command.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.god | print: `godmode ON` / `godmode OFF` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.notarget | print: `notarget ON` / `notarget OFF` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.noclip | print: `noclip ON` / `noclip OFF` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.levelshot.gametype | print: `Must be in g_gametype 0 for levelshot` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.setviewpos.usage | print: `usage: setviewpos x y z yaw` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.where | print: `(<x> <y> <z>)` | the player's place in whole units | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.client.bad-slot | print: `Bad client slot: <n>` | a player named by a number out of range | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.client.not-active | print: `Client <n> is not active` | an empty slot named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.client.not-here | print: `User <name> is not on the server` | a name nobody has | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.unknown-cmd | print: `unknown cmd <word>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.not-allowed | print: `Voting not allowed here.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.running | print: `A vote is already in progress.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.max | print: `You have called the maximum number of votes.` | never shown: nothing counts a player's votes | not-taken | our design: `rule.vote.max` |
| msg.vote.spectator-call | print: `Not allowed to call a vote as spectator.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.invalid | print: `Invalid vote string.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.commands | print: `Vote commands are: map_restart, nextmap, map <mapname>, g_gametype <n>, kick <player>, clientkick <clientnum>, g_doWarmup, timelimit <time>, fraglimit <frags>.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.gametype | print: `Invalid gametype.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.nextmap | print: `nextmap not set.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.called | print to all: `<name> called a vote.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.none | print: `No vote in progress.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.already | print: `Vote already cast.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.spectator | print: `Not allowed to vote as spectator.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.cast | print: `Vote cast.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.vote.passed | print to all: `Vote passed.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.vote.failed | print to all: `Vote failed.` | by the count or the time-out | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.vote.shown | the vote's text shown to all | the command as typed; a game type vote shows the type's name (`g_gametype Team Deathmatch`) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.running | print: `A team vote is already in progress.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.max | print: `You have called the maximum number of team votes.` | never shown, as `msg.vote.max` | not-taken | our design: `rule.vote.max` |
| msg.teamvote.not-on-team | print: `<name> is not a valid player on your team.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.commands | print: `Team vote commands are: leader <player>.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.called | print to the team: `<name> called a team vote.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.none | print: `No team vote in progress.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.already | print: `Team vote already cast.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.cast | print: `Team vote cast.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.teamvote.passed | print to all: `Team vote passed.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.teamvote.failed | print to all: `Team vote failed.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.leader.new | print to the team: `<name> is the new team leader` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.leader.gone | print to the team: `<name> is not connected` | the named leader has left | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.leader.other-team | print to the team: `<name> is not on the team anymore` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.time | print to all: `Timelimit hit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.frag.red | print to all: `Red hit the fraglimit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.frag.blue | print to all: `Blue hit the fraglimit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.frag.player | print to all: `<name>^7 hit the fraglimit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.capture.red | print to all: `Red hit the capturelimit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.limit.capture.blue | print to all: `Blue hit the capturelimit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.setting.changed | print to all: `Server: <setting> changed to <value>` | a watched setting changed | done | games/shooters_edge/games/q3/server/q3_frame.cpp (`tell_changes`) |
| msg.server.say | print to all: `server: <text>` | a dedicated server's console talking | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ctf.got | print to all: `<name>^7 got the RED flag!` / `... the BLUE flag!` | a flag taken | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.captured | print to all: `<name>^7 captured the RED flag!` / `... the BLUE flag!` | as quoted | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.returned-by | print to all: `<name>^7 returned the RED flag!` / `... the BLUE flag!` | a player returned his side's flag | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.returned | print to all: `The RED flag has returned!` / `The BLUE flag has returned!` | a flag went home by itself | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.returned.neutral | print to all: `The flag has returned!` | a one-flag game's flag | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.fragged-carrier | print to all: `<name>^7 fragged RED's flag carrier!` / `... BLUE's flag carrier!` | as quoted | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.ctf.unknown-team | print: `Don't know what team the flag is on.` | a flag item of no side touched | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| msg.target-print | centre: the map's own text | a `target_print` used | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |
| msg.order | chat (as a tell): one of `hold your position`, `hold this position`, `come here`, `cover me`, `guard location`, `search and destroy`, `report` | a team order by number (`gc`) | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.bad | console: `Bad filter address: <text>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.full | console: `IP filter list is full` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.overflow | console: `g_banIPs overflowed at MAX_CVAR_VALUE_STRING` | the list too long for the setting | done | in our words ("The ban list is full: the filters after ..."): games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.usage.add | console: `Usage:  addip <ip-mask>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.usage.remove | console: `Usage:  sv removeip <ip-mask>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.removed | console: `Removed.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.ip.not-found | console: `Didn't find <mask>.` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.console.bad-slot | console: `Bad client slot: <n>` | `forceteam` with a number out of range | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.console.not-connected | console: `Client <n> is not connected` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.console.not-here | console: `User <name> is not on the server` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.console.teams | console: `<n> teams with <m> entities` | at a map's start | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.console.items | console: `<n> items registered` | at a map's start | done | printed as the registered items are saved: games/shooters_edge/games/q3/server/q3_pickups.cpp |
| msg.console.init | console: `------- Game Initialization -------`, `gamename: baseq3`, `gamedate: <date>`, a closing rule | at a map's start | done | printed first at a map's start: games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.console.shutdown | console: `==== ShutdownGame ====` | at a map's end | done | printed by `q3_game_end`: games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.console.no-log | console: `Not logging to disk.` / `WARNING: Couldn't open logfile: <file>` | as quoted | done | `Not logging to disk.` when the host keeps no file (the window's own server, an empty `g_log`, single player): q3_frame.cpp, `Q3Settings::keeps_log`; the dedicated server says when the file cannot be opened (games/q3/net/q3_dedicated.cpp `keep_log`) |
| msg.console.session | console: `Gametype changed, clearing session data.` | as quoted | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.console.gametype | console: `g_gametype <n> is out of range, defaulting to 0` | as quoted | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.console.memory | console: `Game memory status: <n> out of <m> bytes allocated` | as quoted | not-taken | our design: `svcmd.game_memory` |
| msg.console.damage | console: `<time>: client:<n> health:<h> damage:<d> armor:<a>` | under `g_debugDamage` | done | `cvar.g_debugDamage` |
| msg.map.no-class | console: `G_CallSpawn: NULL classname` | an entity with no class | done | "A map entity names no class.": games/shooters_edge/games/q3/server/q3_spawn.cpp |
| msg.map.no-spawn | console: `<class> doesn't have a spawn function` | as quoted | done | "No rule makes anything of a map entity of class <class>.": games/shooters_edge/games/q3/server/q3_spawn.cpp |
| msg.map.item-solid | console: `FinishSpawningItem: <class> startsolid at <place>` | as quoted | done | "The map's <class> starts inside a wall.": games/shooters_edge/games/q3/server/q3_pickups.cpp |
| msg.map.no-flag | console: `WARNING: No team_CTF_redflag in map` / `... team_CTF_blueflag ...` | as quoted | done | "The map has no <flag>: nobody can capture it.": games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.map.train | console: `func_train at <place> with an unfound target`, `Train corner at <place> without a target`, `... without a target path_corner`, `func_train without a target at <place>`, `path_corner with no targetname at <place>` | a train's faults | done | in our words: games/shooters_edge/games/q3/server/q3_movers.cpp |
| msg.map.wait | console: `trigger_multiple has random >= wait`, `func_timer at <place> has random >= wait` | as quoted | done | "A <class> varies its wait by the whole wait or more.": games/shooters_edge/games/q3/server/q3_triggers.cpp |
| msg.map.teleporter | console: `Couldn't find teleporter destination`, `untargeted <class> at <place>` | as quoted | done | "A teleporter leads nowhere.", "Nothing in the map can use one of its teleporters.": games/shooters_edge/games/q3/server/q3_triggers.cpp |
| msg.map.laser | console: `<class> at <place>: <target> is a bad target` | as quoted | done | "A laser points at <target>, which nothing is named.": games/shooters_edge/games/q3/server/q3_triggers.cpp |
| msg.map.portal | console: `Couldn't find target for misc_partal_surface` | as quoted | done | "A portal's camera is missing.": games/shooters_edge/games/q3/server/q3_triggers.cpp |
| msg.map.target | console: `G_PickTarget called with NULL targetname`, `G_PickTarget: target <name> not found`, `WARNING: Entity used itself.` | as quoted | done | in our words: games/shooters_edge/games/q3/server/q3_pool.cpp |
| msg.map.removed | console: `entity was removed while using targets` | an entity freed by its own targets | done | in our words, when a use frees the user: games/shooters_edge/games/q3/server/q3_pool.cpp (`q3_use_targets`) |
| msg.map.errors | fatal: the entity text's faults, no spawn point, no free entities, a speaker without a noise, a bad item team, a broken mover | the match stops with a reason | done | each a fault in our words (what, where, what to do): games/shooters_edge/games/q3/server/q3_spawn.cpp, games/shooters_edge/games/q3/server/q3_players.cpp, games/shooters_edge/games/q3/server/q3_pool.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp, games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/server/q3_movers.cpp |
| msg.log.rule | log: a line of 60 dashes | round a match's start and end | done | games/shooters_edge/games/q3/server/q3_frame.cpp (kept in memory: `cvar.g_log`) |
| msg.log.init | log: `InitGame: <server info>` | as quoted | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.log.shutdown | log: `ShutdownGame:` | as quoted | done | games/shooters_edge/games/q3/server/q3_frame.cpp |
| msg.log.warmup | log: `Warmup:` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| msg.log.connect | log: `ClientConnect: <n>` | as quoted | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.log.info | log: `ClientUserinfoChanged: <n> <info>` | as quoted | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.log.begin | log: `ClientBegin: <n>` | as quoted | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.log.disconnect | log: `ClientDisconnect: <n>` | as quoted | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| msg.log.kill | log: `Kill: <killer> <victim> <cause number>: <killer name> killed <name> by <cause name>` (`<world>` for no killer) | as quoted | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| msg.log.item | log: `Item: <n> <item class>` | as quoted | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| msg.log.say | log: `say: <name>: <text>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.log.sayteam | log: `sayteam: <name>: <text>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.log.tell | log: `tell: <name> to <name>: <text>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.log.vtell | log: `vtell: <name> to <name>: <id>` | as quoted | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| msg.log.exit | log: `Exit: Timelimit hit.` / `Exit: Fraglimit hit.` / `Exit: Capturelimit hit.` | as quoted | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.log.teams | log: `red:<n>  blue:<n>` | a team game's result | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| msg.log.score | log: `score: <n>  ping: <n>  client: <n> <name>` | each player's result (ping at most 999) | done | games/shooters_edge/games/q3/server/q3_match.cpp |

## Config strings the rules set (`cs.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| cs.music | 2: music | the map's music | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.message | 3: message | the map's name shown while loading | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.motd | 4: message of the day | `g_motd` | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.warmup | 5: warm-up | empty: none; -1: waiting for players; else the time the match starts | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.scores1 | 6: first score | the leader's score, or red's; -9999 when nobody is there | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| cs.scores2 | 7: second score | the runner-up's, or blue's | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| cs.vote_time | 8: vote time | when the vote was called; empty when none | done | games/shooters_edge/games/q3/server/q3_commands.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cs.vote_string | 9: vote text | what is voted on, as shown | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.vote_yes | 10: yes count | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.vote_no | 11: no count | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.teamvote_time | 12, 13: team vote time (red, blue) | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp, games/shooters_edge/games/q3/server/q3_match.cpp |
| cs.teamvote_string | 14, 15: team vote text | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.teamvote_yes | 16, 17: team yes count | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.teamvote_no | 18, 19: team no count | as named | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| cs.game_version | 20: `baseq3-1` | the rules' version a client checks | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.level_start_time | 21: level start | so a client's clock shows this match's time | done | games/shooters_edge/games/q3/server/q3_spawn.cpp |
| cs.intermission | 22: `1` | a limit was hit: clients start no more voices | done | games/shooters_edge/games/q3/server/q3_match.cpp |
| cs.flagstatus | 23: flags | two digits for red's and blue's flag (0 at base, 1 taken, 2 dropped) | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| cs.shaderstate | 24: shader state | the materials swapped by map entities, with the time | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| cs.botinfo | 25: bot info | set by the bots' side | done | games/shooters_edge/games/q3/server/q3_brain_report.cpp: with bot_report on, each bot writes l\<leader>\c\<carried>\a\<task> into its string; only slots 0-1 (the strings after are the item list and the models, which the original's line overwrites) |
| cs.items | 27: items | 0s and 1s: which items the map uses | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| cs.models | 32..: models | each model the rules name, by number | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| cs.sounds | sounds | each sound the rules name | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| cs.players | players | each player's info (`n\<name>\t\<team>\model\..\hmodel\..\c1\..\c2\..\hc\<handicap>\w\<wins>\l\<losses>\tt\<task>\tl\<leader>`, a bot's with `skill`) | done | games/shooters_edge/games/q3/server/q3_players.cpp |
| cs.locations | locations | each named place, with its colour | done | games/shooters_edge/games/q3/server/q3_triggers.cpp |

## Commands the rules send to clients (`sc.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| sc.print | `print "<text>"` | a console and notify line | done | games/shooters_edge/games/q3/server/q3_pool.cpp, carried by games/shooters_edge/games/q3/server/q3_server.cpp |
| sc.cp | `cp "<text>"` | a centre print | done | games/shooters_edge/games/q3/server/q3_pool.cpp |
| sc.chat | `chat "<text>"` | a chat line | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.tchat | `tchat "<text>"` | a team chat line | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.scores | `scores <count> <red> <blue>` then for each player: client, score, ping, minutes, flags, powers, accuracy, impressive, excellent, gauntlet, defend, assist, perfect, captures | the scoreboard; sent on `score`, at a death, at intermission and to those watching it | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.scores.perfect | the scoreboard's perfect flag | 1 for the leader with no deaths | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.tinfo | `tinfo <count>` then for each teammate: client, place, health, armour, weapon, powers | the team overlay | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| sc.vchat | `vchat <voice only> <client> <colour> <id>` | a voice chat | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.vtchat | `vtchat ...` | a team voice chat | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.vtell | `vtell ...` | a voice tell | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.clientLevelShot | `clientLevelShot` | asks the client to take the level's picture | done | games/shooters_edge/games/q3/server/q3_commands.cpp |
| sc.loaddefered | `loaddefered` | after a bot is added mid-game: load the models held back | done | games/shooters_edge/games/q3/server/q3_server.cpp q3_seat_bot: a newly seated bot more than a second into the level, not on a dedicated server, sends loaddefered to every player |
| sc.console.map_restart | asked of the server: `map_restart 0` | after a warm-up and a tournament's end | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/net/q3_serve.cpp |
| sc.console.nextmap | asked of the server: `vstr nextmap` | at a match's end | done | games/shooters_edge/games/q3/server/q3_match.cpp, games/shooters_edge/games/q3/net/q3_dedicated.cpp |
| sc.console.vote | asked of the server: the passed vote's command | as named | done | games/shooters_edge/games/q3/server/q3_match.cpp; `kick <name>` is not run (`cmd.callvote.kick`) |
| sc.console.postgame | asked of the server: `postgame <players> <client> <accuracy> <impressive> <excellent> <gauntlet> <score> <perfect> ...` | single player's results for the menu | done | asked as a single-player match reaches its intermission (games/shooters_edge/games/q3/server/q3_podium.cpp) |
| sc.console.centerview | asked of the server: `centerview` | a local player's view levelled at a single-player intermission | not-taken | asked only by Team Arena's rules (its single-player flag); Quake III Arena's own never asks it |

## Events the rules and the move raise (`ev.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| ev.footstep | `EV_FOOTSTEP`, `EV_FOOTSTEP_METAL`, `EV_FOOTSPLASH`, `EV_SWIM` | a step on ground, on metal, in shallow water, a swim stroke | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.step | `EV_STEP_4`, `EV_STEP_8`, `EV_STEP_12`, `EV_STEP_16` | a stair climbed, by its height, for the view to smooth | done | games/shooters_edge/games/q3/defs/q3_move_carry.cpp |
| ev.fall | `EV_FALL_SHORT`, `EV_FALL_MEDIUM`, `EV_FALL_FAR` | a landing by how hard | done | games/shooters_edge/games/q3/defs/q3_move.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| ev.jump-pad | `EV_JUMP_PAD` | a jump pad's throw | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.jump | `EV_JUMP` | a jump | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.water | `EV_WATER_TOUCH`, `EV_WATER_LEAVE`, `EV_WATER_UNDER`, `EV_WATER_CLEAR` | feet in, feet out, head under, head out | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.item-pickup | `EV_ITEM_PICKUP` | an item picked up (predictable) | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ev.global-item-pickup | `EV_GLOBAL_ITEM_PICKUP` | a power-up or flag picked up, heard by all | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ev.noammo | `EV_NOAMMO` | the weapon is dry | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.change-weapon | `EV_CHANGE_WEAPON` | as named | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.fire-weapon | `EV_FIRE_WEAPON` | a shot (also a map's shooter) | done | games/shooters_edge/games/q3/defs/q3_move.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ev.use-item | `EV_USE_ITEM0`..`EV_USE_ITEM15` | the carried item used (1 the teleporter, 2 the medkit) | done | games/shooters_edge/games/q3/defs/q3_move.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| ev.item-respawn | `EV_ITEM_RESPAWN` | an item back | done | games/shooters_edge/games/q3/server/q3_pickups.cpp |
| ev.item-pop | `EV_ITEM_POP` | an item crushed by a mover | done | games/shooters_edge/games/q3/server/q3_movers.cpp |
| ev.teleport | `EV_PLAYER_TELEPORT_IN`, `EV_PLAYER_TELEPORT_OUT` | a player appearing and vanishing | done | games/shooters_edge/games/q3/server/q3_players.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ev.grenade-bounce | `EV_GRENADE_BOUNCE` | as named | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ev.sound | `EV_GENERAL_SOUND`, `EV_GLOBAL_SOUND` | a sound at a place, a sound everywhere | done | games/shooters_edge/games/q3/server/q3_pool.cpp, games/shooters_edge/games/q3/server/q3_triggers.cpp |
| ev.team-sound | `EV_GLOBAL_TEAM_SOUND` with red capture, blue capture, red return, blue return, red taken, blue taken, red scored, blue scored, red took the lead, blue took the lead, teams are tied | the team game's announcements | done | games/shooters_edge/games/q3/server/q3_team.cpp |
| ev.bullet | `EV_BULLET_HIT_FLESH`, `EV_BULLET_HIT_WALL` | where a bullet ended | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ev.missile | `EV_MISSILE_HIT`, `EV_MISSILE_MISS`, `EV_MISSILE_MISS_METAL` | a missile's end on a body, a wall, metal | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ev.railtrail | `EV_RAILTRAIL` | a rail's line, heard by all | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ev.shotgun | `EV_SHOTGUN` | the shot's aim and seed, for the client to draw the same pellets | done | games/shooters_edge/games/q3/server/q3_weapons.cpp |
| ev.pain | `EV_PAIN` | with the health left | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| ev.death | `EV_DEATH1`, `EV_DEATH2`, `EV_DEATH3` | the death cry | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| ev.obituary | `EV_OBITUARY` | who died, by whom and how, to everyone (the client writes the line) | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| ev.powerup | `EV_POWERUP_QUAD`, `EV_POWERUP_BATTLESUIT`, `EV_POWERUP_REGEN` | the powers' sounds | done | games/shooters_edge/games/q3/server/q3_weapons.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp, games/shooters_edge/games/q3/server/q3_turn.cpp |
| ev.gib | `EV_GIB_PLAYER` | a body gibbed | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| ev.scoreplum | `EV_SCOREPLUM` | the points floating up at a kill, seen by the scorer | done | games/shooters_edge/games/q3/server/q3_combat.cpp |
| ev.taunt | `EV_TAUNT` | the gesture | done | games/shooters_edge/games/q3/defs/q3_move.cpp |
| ev.player-events | reward bits in a player's state: denied, gauntlet, the near-capture exclamation | flipped for the announcer | done | games/shooters_edge/games/q3/server/q3_pickups.cpp, games/shooters_edge/games/q3/server/q3_combat.cpp |
| ev.external | events on other players | a player's own events are passed on to the others once, 300 ms valid | done | games/shooters_edge/games/q3/server/q3_turn.cpp, games/shooters_edge/games/q3/defs/q3_player_entity.hpp |

## Flag bits (`flag.*`)

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| flag.dmflags.8 | `dmflags 8` | no falling damage | done | games/shooters_edge/games/q3/server/q3_turn.cpp |
| flag.dmflags.16 | `dmflags 16` | everyone's field of view held at 90 | done | told in the server info (games/shooters_edge/games/q3/net/q3_serve.cpp); the hold is the client's |
| flag.dmflags.32 | `dmflags 32` | no footsteps | done | games/shooters_edge/games/q3/server/q3_turn.cpp |

## Left out whole

| id | thing | what it is / does | status | ours / note |
|---|---|---|---|---|
| bots.all | the bots (their decisions, their library's interface, their chat, their commands, the arena and bot description files, `bot_minplayers` filling the server) | out of this ledger's scope: read in its own ledger | done | row by row in `porting/shooters-edge/q3-ledger-bots.md`; whole matches against the original in the lab `se-q3-match` |
| ta.all | Team Arena (everything compiled only for it: one-flag capture, overload, harvester, the obelisks, the kamikaze, portal and invulnerability holdables, the nailgun, prox launcher and chaingun and their ammo, scout, guard, doubler, ammo regen, the team names, dust and breath) | not read | not-taken | no doc of ours takes it: `porting/shooters-edge/quake3.md` ("Not done here: the mission pack's row") |
| rank.all | the global ranking service's reports | not compiled into the game | not-taken | our design: the service no longer exists; stats are `docs/accounts.md` |
