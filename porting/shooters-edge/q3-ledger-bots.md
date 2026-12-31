# Quake III Arena ledger: the bots

Reference: niclaslindstedt/quake3 at commit 61abe562db7a27bd87bea0da814bd974eba702d5 (id's 1.32b GPL release plus the SDL port), read-only.

Read: Quake-III-Arena/code/game (ai_main.c, ai_dmq3.c, ai_dmnet.c, ai_team.c, ai_cmd.c, ai_chat.c, ai_vcmd.c, g_bot.c, g_svcmds.c, the headers ai_*.h, chars.h, inv.h, match.h, syn.h), Quake-III-Arena/code/botlib (be_interface.c, l_libvar.c's callers, be_ai_move.c, be_ai_goal.c, be_ai_weap.c, be_ai_char.c, be_ai_weight.c, be_ai_chat.c, be_ea.c, be_aas_*.c for the settings they read) and code/server/sv_bot.c (the bot cvars the engine registers). Code compiled only for Team Arena is one row, `ta.all`. Ours: this repository at origin/main, games/shooters_edge/games/q3 (server/q3_brain*.cpp, q3_bot_*.cpp, q3_botmap*.cpp, q3_mod_bots*.cpp, q3_arenas.cpp, q3_podium.cpp, bots/q3_module.cpp, net/q3_serve_bots.cpp) and docs/goals/M83.md, M83a.md, M83b.md, M83c.md.

Status is judged for the bots a player of our game meets: Quake III Arena's own brain in C++ on our rules (`addbot`, `bot_minplayers`, the arenas). Where a hosted mod's own compiled brain differs, the note says so.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`). No total is kept here by hand.

Starting missing count, 2026-12-12, against main `077f664`: 39 (1 at rank 1, 4 at rank 2, 34 at rank 3).
After the flag goal fix (same day): 39 (0 at rank 1, 5 at rank 2, 34 at rank 3).

Whole matches against the original (`se-q3-match`, the original server's own `games.log` beside ours, same bots and limits): free for all on q3dm17, q3dm6 and q3dm1, a tournament on q3tourney2 and team deathmatch on q3dm7 play within the original's spread (match length, kills a minute, deaths to the map, weapons' shares). Capture the flag on q3ctf1 plays at the original's rate (captures, flag takes, kills and carriers' lives).

## Server settings (bot cvars)

done 7, missing 9, not-taken 21

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `cvar.bot_enable` | `bot_enable 1` | 0 refuses every bot; the game module also skips the bot library at start | done | games/shooters_edge/games/q3/server/q3_server_settings.cpp (latched), games/q3/bots/q3_module.cpp refuses `addbot` |
| `cvar.bot_minplayers` | `bot_minplayers 0` (serverinfo) | Bots join or leave every ten seconds until the game or each team has this many players | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp, games/q3/net/q3_serve_bots.cpp |
| `cvar.bot_nochat` | `bot_nochat 0` | 1: bots never say an event line and never answer chat | done | games/shooters_edge/games/q3/server/q3_server_settings.cpp, read in q3_brain.cpp |
| `cvar.bot_fastchat` | `bot_fastchat 0` | 1: every chat chance passes, whatever the character's odds | done | games/shooters_edge/games/q3/server/q3_server_settings.cpp, read in q3_brain.cpp |
| `cvar.bot_thinktime` | `bot_thinktime 100` (cheat) | Milliseconds between a bot's thoughts, capped at 200 (set back to 200 when higher) | done | registered (cheat, 1..200, default 100) in q3_server_settings.cpp; q3_brain.cpp think_ms reads it |
| `cvar.bot_rocketjump` | `bot_rocketjump 1` | 0 forbids blast jumps as a way and in a fight | done | registered in q3_server_settings.cpp; q3_brain.cpp reads it |
| `cvar.bot_grapple` | `bot_grapple 0` | 1 lets bots route over grappling-hook ways | done | our own brain reads it (`games/shooters_edge/games/q3/server/q3_server_settings.cpp`, default 0): on, the hook's ways join the kinds a bot may travel in each of its moods (`choose_ways` in q3_brain_moods.cpp) |
| `cvar.bot_challenge` | `bot_challenge 0` | 1: smooth view turn instead of over-reaction, and an accurate bot snaps its view onto a long-seen enemy | done | q3_server_settings.cpp registers it; q3_brain.cpp glide_axis (smooth turn, never past the aim) and q3_brain_fight.cpp's snap when accuracy > 0.9 and the enemy in sight over 1 s (tests/shooters_edge_q3_brain_test.cpp; se-q3-brain with bot_challenge 1) |
| `cvar.bot_pause` | `bot_pause 0` (cheat) | Bots stand still: every bot's command is emptied each frame | done | registered (cheat) in q3_server_settings.cpp; q3_brain_think returns an empty command with the last view and no thought |
| `cvar.bot_report` | `bot_report 0` (cheat) | Writes each bot's role, task and carried flag into a config string per bot for team debugging | done | registered (cheat) in games/shooters_edge/games/q3/server/q3_server_settings.cpp; q3_brain_report.cpp writes the line (slots 0-1 only: later strings are the item list and models) |
| `cvar.bot_predictobstacles` | `bot_predictobstacles 1` | 0 stops looking ahead along the route for doors to open first | done | registered (default 1); 0 makes q3_brain_foresee_doors return at once (q3_brain_doors.cpp) |
| `cvar.bot_testichat` | `bot_testichat 0` | Debug: a new bot prints every event line its chat file has | not-taken | porting/shooters-edge/q3-ledger-server.md (`cvar.bot_testichat`; its reason predates M83a) |
| `cvar.bot_testrchat` | `bot_testrchat 0` | Debug: prints every reply that fits a heard line | not-taken | porting/shooters-edge/q3-ledger-server.md (`cvar.bot_testrchat`) |
| `cvar.bot_reloadcharacters` | `bot_reloadcharacters 0` | 1 reads character and chat files again for each bot instead of the cache | done | registered; q3_brain.cpp lend copies it into the library's settings before set-up, so characters, weights and chat are read per bot |
| `cvar.bot_developer` | `bot_developer 0` (cheat) | Debug prints of the bot code | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_debug` | `bot_debug 0` (cheat) | Draws areas and ways in the world | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_maxdebugpolys` | `bot_maxdebugpolys 2` | Debug polygons kept | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_groundonly` | `bot_groundonly 1` | Debug drawing: only ground faces | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_reachability` | `bot_reachability 0` | Debug drawing: an area's ways | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_highlightarea` | `bot_highlightarea 0` | Debug drawing: one area | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_visualizejumppads` | `bot_visualizejumppads 0` (cheat) | Debug drawing: jump pad arcs | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_forceclustering` | `bot_forceclustering 0` | Rebuild the bot map's clusters at load | not-taken | porting/shooters-edge/q3-ledger-server.md; ours builds a missing bot map itself (docs/goals/M83c.md) |
| `cvar.bot_forcereachability` | `bot_forcereachability 0` | Rebuild the bot map's ways at load | not-taken | porting/shooters-edge/q3-ledger-server.md; docs/goals/M83c.md |
| `cvar.bot_forcewrite` | `bot_forcewrite 0` | Write the bot map back after a rebuild | not-taken | porting/shooters-edge/q3-ledger-server.md; the lab's `--write-aas` does it (docs/goals/M83c.md) |
| `cvar.bot_aasoptimize` | `bot_aasoptimize 0` | Optimise a rebuilt bot map | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_saveroutingcache` | `bot_saveroutingcache 0` | Write the routing cache to disk once | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_memorydump` | `bot_memorydump 0` (cheat) | Prints the library's memory use once | not-taken | porting/shooters-edge/q3-ledger-server.md (debug switches) |
| `cvar.bot_testsolid` | `bot_testsolid 0` (cheat) | Debug: prints whether the eye is in a solid area | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_testclusters` | `bot_testclusters 0` (cheat) | Debug: prints the eye's area and cluster | not-taken | porting/shooters-edge/q3-ledger-server.md |
| `cvar.bot_interbreedchar` | `bot_interbreedchar ""` (cheat) | Starts breeding a character's weights over matches | not-taken | docs/goals/M83a.md (breeding characters not taken) |
| `cvar.bot_interbreedbots` | `bot_interbreedbots 10` (cheat) | Breeding: bots used | not-taken | docs/goals/M83a.md |
| `cvar.bot_interbreedcycle` | `bot_interbreedcycle 20` (cheat) | Breeding: matches a cycle | not-taken | docs/goals/M83a.md |
| `cvar.bot_interbreedwrite` | `bot_interbreedwrite ""` (cheat) | Breeding: file the best weights are written to | not-taken | docs/goals/M83a.md (saving weights not taken) |
| `cvar.g_spskill` | `g_spSkill 2` | Skill of fill bots and the ladder's bots; held to 1..5 when the arena's bots are spawned | done | games/shooters_edge/games/q3/server/q3_server_settings.cpp, q3_bot_fill.cpp `q3_ladder_skill` |
| `cvar.g_botsfile` | `g_botsFile ""` (init, read-only) | A bot list read instead of scripts/bots.txt (plus every scripts/*.bot) | done | games/shooters_edge/games/q3/server/q3_bot_roster.cpp, q3_server_settings.cpp |
| `cvar.g_arenasfile` | `g_arenasFile ""` (init, read-only) | An arena list read instead of scripts/arenas.txt (plus every scripts/*.arena) | done | games/shooters_edge/games/q3/server/q3_arenas.cpp |
| `cvar.botsession` | `botsession<N>` (written by the game) | Each bot's last ordered task kept across a map restart in a cvar | done | `games/shooters_edge/games/q3/server/q3_brain.cpp` (`ready`): the minds live through a restart, so the last order is kept in memory, not in a cvar: a restart of the same map starts each bot with no task, check point or mate led but its last order (taken up again where the original takes it up: the flag and Team Arena games); a new map forgets it too (checked in se-q3-brain: patrol order kept through a restart) |

## Bot library settings (libvars)

done 9, missing 0, not-taken 1

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `libvar.phys` | `phys_friction 6`, `phys_stopspeed 100`, `phys_gravity 800`, `phys_waterfriction 1`, `phys_watergravity 400`, `phys_maxvelocity 320`, `phys_maxwalkvelocity 320`, `phys_maxcrouchvelocity 100`, `phys_maxswimvelocity 150`, `phys_walkaccelerate 10`, `phys_airaccelerate 1`, `phys_swimaccelerate 4`, `phys_maxstep 19`, `phys_maxsteepness 0.7`, `phys_maxwaterjump 18`, `phys_maxbarrier 33`, `phys_jumpvel 270`, `phys_falldelta5`, `phys_falldelta10` | The body the bot map foresees moves by | done | kits/gen3/bot_settings.cpp (the shipped values), followed by the worn body's top speeds (q3_brain_worn.cpp) |
| `libvar.rs` | `rs_waterjump 400`, `rs_teleport 50`, `rs_barrierjump 100`, `rs_startcrouch 300`, `rs_startgrapple 500`, `rs_startwalkoffledge 70`, `rs_startjump 300`, `rs_rocketjump 500`, `rs_bfgjump 500`, `rs_jumppad 250`, `rs_aircontrolledjumppad 300`, `rs_funcbob 300`, `rs_startelevator 50`, `rs_maxfallheight 0`, `rs_maxjumpfallheight 450` | Extra routing cost of each way kind when a bot map's ways are computed | done | kits/gen3/botmap_ways.cpp, botmap_movers.cpp (the same costs, used only for bot maps we build; a shipped bot map carries its own) |
| `libvar.server_move` | `sv_step 18`, `sv_maxbarrier 32`, `sv_gravity 800` | The server's move numbers the move code reads | done | kits/gen3/bot_settings.cpp |
| `libvar.weapons` | `weapindex_rocketlauncher 5`, `weapindex_bfg10k 9`, `weapindex_grapple 10`, `entitytypemissile 3`, `offhandgrapple 0`, `cmd_grappleon grappleon`, `cmd_grappleoff grappleoff` | Which weapon blast-jumps and grapples, which entities are missiles | done | kits/gen3/bot_settings.cpp |
| `libvar.files` | `itemconfig items.c`, `weaponconfig weapons.c`, `synfile syn.c`, `rndfile rnd.c`, `matchfile match.c`, `rchatfile rchat.c` | The bot folder's data files | done | kits/gen3/mod_bots_world.cpp, kits/gen3/bot_settings.cpp |
| `libvar.sizes` | `maxclients 128`, `maxentities 1024`, `max_aaslinks 6144`, `max_levelitems 256`, `max_iteminfo 256`, `max_weaponinfo 32`, `max_projectileinfo 32`, `max_messages 1024`, `max_routingcache 4096` | Table sizes | done | kits/gen3/bot_settings.cpp (the routing cache is not bounded the same way; nothing a player sees) |
| `libvar.droppedweight` | `droppedweight 1000` | Extra weight of an item someone dropped | done | kits/gen3/bot_goals.cpp |
| `libvar.nochat` | `nochat 0` | The library skips the reply files | done | kits/gen3/mod_bots_world.cpp |
| `libvar.g_gametype` | `g_gametype 0` | Which level items count (not in free-for-all, team, single) | done | games/shooters_edge/games/q3/server/q3_brain.cpp hands it over |
| `libvar.debug` | `log`, `memorydump`, `showcacheupdates`, `showmemoryusage`, `bot_flood`, `grapplereach`, `forceclustering`, `forcereachability`, `forcewrite`, `aasoptimize`, `saveroutingcache`, `bot_highlightarea`, `bot_visualizejumppads`, `bot_developer` | The library's debug and rebuild switches | not-taken | porting/shooters-edge/q3-ledger-server.md (the matching server cvars) |

## Commands

done 10, missing 1, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `cmd.addbot` | `addbot <botname> [skill 1-5] [team] [msec delay] [altname]` | Seats a bot of the roster by name, with its player info, handicap below skill 4, team and alternative name | done | games/shooters_edge/games/q3/bots/q3_module.cpp, games/q3/server/q3_bot_roster.cpp; dedicated: games/q3/net/q3_serve_bots.cpp |
| `cmd.addbot_skill_default` | `addbot sarge` | No skill given: skill 4 | done | games/shooters_edge/games/q3/bots/q3_module.cpp |
| `cmd.addbot_skill_any` | `addbot sarge 0.5`, `addbot sarge 7` | Any number is taken as the skill (handicap and character blend follow from it) | done | q3_module.cpp any_number: any number is the skill (handicap, aim and the character's blend follow; the character load holds it to 1..5) (tests/shooters_edge_q3_bots_test.cpp) |
| `cmd.addbot_team` | `addbot sarge 3 blue` | A team named; none in a team game: the rules pick the smaller side | done | games/shooters_edge/games/q3/bots/q3_module.cpp, q3_brain.cpp `join_team` |
| `cmd.addbot_delay` | `addbot sarge 3 red 2000` | The bot connects now and enters the game after the delay (queue of 16) | done | games/shooters_edge/games/q3/bots/q3_module.cpp (`BotCall::later`, the rules' queue) |
| `cmd.addbot_altname` | fifth word | Plays under another name | done | games/shooters_edge/games/q3/server/q3_bot_roster.cpp |
| `cmd.botlist` | `botlist` | Prints every roster bot: name, model, character file, fun name | done | games/shooters_edge/games/q3/server/q3_bot_roster.cpp, q3_server.cpp, games/q3/net/q3_serve_bots.cpp |
| `cmd.kick` | `kick <name>`, `kick allbots`, `kick all` | Lets a bot go (the bot says its leaving line first) | done | games/shooters_edge/games/q3/net/q3_serve_bots.cpp; window server per docs/goals/M83a.md |
| `cmd.clientkick` | `clientkick <slot>` | Lets the bot in that slot go | done | games/shooters_edge/games/q3/net/q3_serve_bots.cpp |
| `cmd.status` | `status` | A bot's address reads `bot` | done | games/shooters_edge/games/q3/net/q3_serve_bots.cpp |
| `cmd.abort_podium` | `abort_podium` | Cuts the winner's gesture on the stand short | done | games/shooters_edge/games/q3/server/q3_podium.cpp |

## Seating, filling and single player (g_bot.c)

done 14, missing 3, not-taken 1

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `seat.roster` | scripts/bots.txt and every scripts/*.bot | The roster as info blocks: name, fun name, model, head model, gender, colours, character file | done | games/shooters_edge/games/q3/server/q3_bot_roster.cpp |
| `seat.userinfo` | the bot's player info | Fun name or name, rate 25000, snaps 20, skill, handicap 50/70/90 for skill 1/2/3, model and team model (default visor/default), head model, sex (default male), color1 4, color2 5 | done | games/shooters_edge/games/q3/server/q3_bot_roster.cpp `q3_bot_info` |
| `seat.gender_from_character` | after setup | The character file's gender overwrites the player info's sex and sets the chat's gender | done | q3_brain.cpp thought(): once settled in, q3_set_player_info sets the player info's sex to the character's gender (shipped bots.txt names none, so Sorlag, Slash and the rest joined as male; se-q3-brain shows Sorlag female, Orbb it) |
| `seat.character` | the character file at the skill | Loaded from the roster's character file at the asked skill; failure drops the client | done | our own mind is made from the roster's character file at the asked skill; when it cannot be made (no bot map, an unreadable character, no character named) the bot is turned away with a red Fatal line and never joins (`games/shooters_edge/games/q3/bots/q3_module.cpp`, `bots/bot_seats.cpp`); a set with no bot folder at all keeps the shared bots |
| `seat.no_botmap` | a map without a bot map | The bot cannot be set up and is dropped | not-taken | docs/goals/M83c.md: ours builds the bot map from the map file |
| `seat.queue` | delayed entry | A bot waiting in the spawn queue enters at its time; a bot that leaves first is taken off it | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp (`arena_bots`) |
| `fill.every_ten_seconds` | `bot_minplayers` check | Every ten seconds of level time, never in the intermission | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp |
| `fill.team_games` | team games | Each side filled to the count, capped at half the slots less one | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp |
| `fill.tournament` | tournament | Whole game filled to the count (cap: slots less one); removal takes a spectating bot first | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp |
| `fill.ffa` | free for all | Whole game filled to the count (cap: slots less one); nothing in single player | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp |
| `fill.pick` | which bot joins | A roster bot no bot of that side plays yet, at random, at `g_spSkill`, on that side | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp `q3_bot_unseated` |
| `fill.remove` | which bot leaves | The lowest-numbered bot of the side, by `kick` | done | games/shooters_edge/games/q3/server/q3_bot_fill.cpp |
| `fill.dedicated` | dedicated server | The same on the dedicated server, bots rejoined at every level and restart | done | games/shooters_edge/games/q3/net/q3_serve_bots.cpp |
| `sp.arenas` | scripts/arenas.txt and every scripts/*.arena | The arena list by map | done | games/shooters_edge/games/q3/server/q3_arenas.cpp |
| `sp.limits` | the arena's limits | fraglimit and timelimit from the arena; neither set: 10 frags, no time | done | games/shooters_edge/games/q3/server/q3_arenas.cpp `q3_arena_limits` |
| `sp.bots` | the arena's bots | Join on team free at `g_spSkill` held to 1..5, the first 2 s in, each next 1.5 s later, 10 s more on the training arena; not again on a restart | done | games/shooters_edge/games/q3/server/q3_arenas.cpp, q3_bot_fill.cpp `q3_ladder_start` |
| `sp.intro_sound` | bot enters in single player | The announcer says the bot's name as it enters (its skin's announce sound) | done | q3_server.cpp q3_seat_bot: a bot let in late in single player (Q3Server::announce_due, counted in q3_bot_wish) sends a broadcast global sound sound/player/announce/<skin>.wav (the model for the default skin) (tests/shooters_edge_q3_single_test.cpp) |
| `sp.podium` | the winners' stand | The first three as figures on the stand ahead of the intermission view; the winner gestures and taunts | done | games/shooters_edge/games/q3/server/q3_podium.cpp |

## Console words the bot code prints

done 1, missing 8, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `msg.addbot_usage` | `Usage: Addbot <botname> [skill 1-5] [team] [msec delay] [altname]` | `addbot` with no name | done | games/q3/bots/q3_module.cpp call: 'Usage: Addbot <botname> [skill 1-5] [team] [msec delay] [altname]' (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.bot_not_defined` | `Error: Bot '<name>' not defined` (red) | No roster bot of that name | done | q3_module.cpp: '^1Error: Bot '<name>' not defined' (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.no_aifile` | `Error: bot has no aifile specified` (red) | The roster entry names no character file | done | q3_module.cpp: '^1Error: bot has no aifile specified' (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.slots_full` | `Unable to add bot.  All player slots are in use.` then `Start server with more 'open' slots (or check setting of sv_maxclients cvar).` (red) | No free slot | done | BotModule::full (q3_module.cpp): the two red lines, printed a line each by the dedicated server (bot_seats.cpp falls back to 'The server is full.' for other games) (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.bot_enable_off` | (nothing) | `addbot` with `bot_enable 0` is silently ignored | done | q3_module.cpp: an empty error; the dedicated server's say_lines prints nothing (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.botlist_header` | `name             model            aifile              funname` in red | `botlist`'s header line | done | q3_bot_roster.cpp q3_bot_list: header line starts ^1 (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.parsed` | `<N> bots parsed`, `<N> arenas parsed`, red `file not found: <file>` | Printed when the lists are read at each level | done | q3_arenas.cpp q3_lists_said, called at each level start (q3_server tell_lists, window and borrowed): '^1file not found: <file>' for a missing main list, '<N> bots parsed', '<N> arenas parsed' (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.delay_full` | `Unable to delay spawn` (yellow) | The spawn queue of 16 is full; the bot enters at once | done | q3_module.cpp: sixteen delayed bots wait at most; the next is seated at once and '^3Unable to delay spawn' is printed (tests/shooters_edge_q3_bots_test.cpp) |
| `msg.team_leader` | `I'm the team leader` (team chat) | A bot leader's answer to "who is the leader" | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |

## The brain's states (ai_dmnet.c nodes)

done 13, missing 0, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `node.intermission` | intermission | Stands still; says its end-of-level line on entering, its start-of-level line when play resumes | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `intermission`) |
| `node.observer` | observer | A spectating bot does nothing until it plays again | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `watching`) |
| `node.stand` | stand | Stands to type a line for two seconds, then sends it; an enemy in sight ends it; a hit while typing may add a line | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `standing`) |
| `node.respawn` | respawn | Dead: may type its death line first, then presses fire to come back | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `respawning`) |
| `node.seek_activateentity` | seek activate entity | Walks to a button or trigger, or shoots one, so a door opens; an enemy ends it | done | games/shooters_edge/games/q3/server/q3_brain_doors.cpp, q3_brain_moods.cpp (mood `opening`) |
| `node.seek_nbg` | seek near goal | Takes a nearby item on the way, then back to the long goal | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `seeking_near`) |
| `node.seek_ltg` | seek long goal | Walks to its team task's goal or the item it wants most; random chat now and then; looks for enemies, camping, near items | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `seeking`) |
| `node.battle_fight` | battle fight | Aims, fires, strafes at its fighting range; chats on a kill, an enemy's suicide, being hit | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp, q3_brain_fight.cpp (mood `fighting`) |
| `node.battle_suicidalfight` | suicidal fight | Retreating with no way out: fights to the end, never retreats again | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (`kSuicidal`) |
| `node.battle_chase` | battle chase | Goes to where the enemy was last seen, firing ahead with a lobbed weapon, for up to ten seconds | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `chasing`) |
| `node.battle_retreat` | battle retreat | Runs off to items with the enemy behind, shooting back when skilled enough | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `retreating`) |
| `node.battle_nbg` | battle near goal | Grabs a near item in the middle of a fight, aiming back | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (mood `grabbing`) |
| `node.switch_limit` | node switches | At most 50 state changes a thought (an error printed past it) | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (fifty a thought) |

## Characteristics the brain reads (chars.h)

done 49, missing 0, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `char.name` | `CHARACTERISTIC_NAME` | The character's name | done | kits/gen3/bot_character.cpp |
| `char.gender` | `CHARACTERISTIC_GENDER` | male, female or it: the chat's gender (and the player info's sex) | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp (chat gender; the sex is in `seat.gender_from_character`) |
| `char.attack_skill` | `CHARACTERISTIC_ATTACK_SKILL` | How well it moves in a fight: strafing, range keeping, dodging, retreat aim | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp, q3_brain_moods.cpp |
| `char.weaponweights` | `CHARACTERISTIC_WEAPONWEIGHTS` | Its weapon weight file | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `char.view_factor` | `CHARACTERISTIC_VIEW_FACTOR` | How fast its view closes on where it wants to look | done | games/shooters_edge/games/q3/server/q3_brain.cpp (the hands) |
| `char.view_maxchange` | `CHARACTERISTIC_VIEW_MAXCHANGE` | Its fastest turn, degrees a second (at least 240) | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `char.reactiontime` | `CHARACTERISTIC_REACTIONTIME` | Wait after sighting an enemy before it shoots (bounded to 0..1 s) | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy` | `CHARACTERISTIC_AIM_ACCURACY` | General aim accuracy | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp, q3_brain_place.cpp (the crusher's button) |
| `char.aim_accuracy_machinegun` | `CHARACTERISTIC_AIM_ACCURACY_MACHINEGUN` | Accuracy with the machinegun | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_shotgun` | `CHARACTERISTIC_AIM_ACCURACY_SHOTGUN` | Accuracy with the shotgun | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_rocketlauncher` | `CHARACTERISTIC_AIM_ACCURACY_ROCKETLAUNCHER` | Accuracy with the rocket launcher | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_grenadelauncher` | `CHARACTERISTIC_AIM_ACCURACY_GRENADELAUNCHER` | Accuracy with the grenade launcher | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_lightning` | `CHARACTERISTIC_AIM_ACCURACY_LIGHTNING` | Accuracy with the lightning gun | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_plasmagun` | `CHARACTERISTIC_AIM_ACCURACY_PLASMAGUN` | Accuracy with the plasma gun | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_railgun` | `CHARACTERISTIC_AIM_ACCURACY_RAILGUN` | Accuracy with the railgun | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_accuracy_bfg10k` | `CHARACTERISTIC_AIM_ACCURACY_BFG10K` | Accuracy with the BFG | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_skill` | `CHARACTERISTIC_AIM_SKILL` | General aim skill: leading moving targets, splash at the feet, aiming round corners | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_skill_rocketlauncher` | `CHARACTERISTIC_AIM_SKILL_ROCKETLAUNCHER` | Aim skill with rockets | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_skill_grenadelauncher` | `CHARACTERISTIC_AIM_SKILL_GRENADELAUNCHER` | Aim skill with grenades | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_skill_plasmagun` | `CHARACTERISTIC_AIM_SKILL_PLASMAGUN` | Aim skill with plasma | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.aim_skill_bfg10k` | `CHARACTERISTIC_AIM_SKILL_BFG10K` | Aim skill with the BFG | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.chat_file` | `CHARACTERISTIC_CHAT_FILE` | Its chat file | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_name` | `CHARACTERISTIC_CHAT_NAME` | The chat block's name in that file | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_cpm` | `CHARACTERISTIC_CHAT_CPM` | Typing speed; read, but every line takes two seconds to type | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (two seconds standing) |
| `char.chat_insult` | `CHARACTERISTIC_CHAT_INSULT` | Insult rather than praise on a death or kill | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_misc` | `CHARACTERISTIC_CHAT_MISC` | Chance of a random line being an insult or misc | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_startendlevel` | `CHARACTERISTIC_CHAT_STARTENDLEVEL` | Chance of a map start and end line | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_enterexitgame` | `CHARACTERISTIC_CHAT_ENTEREXITGAME` | Chance of a joining and leaving line | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_kill` | `CHARACTERISTIC_CHAT_KILL` | Chance of a kill line (and of an enemy-suicide line) | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_death` | `CHARACTERISTIC_CHAT_DEATH` | Chance of a death line | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_enemysuicide` | `CHARACTERISTIC_CHAT_ENEMYSUICIDE` | Defined but the code uses the kill chance for it | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_hittalking` | `CHARACTERISTIC_CHAT_HITTALKING` | Chance of a line when hit while typing | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_hitnodeath` | `CHARACTERISTIC_CHAT_HITNODEATH` | Chance of a line when hit and alive | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_hitnokill` | `CHARACTERISTIC_CHAT_HITNOKILL` | Chance of a line when it hit but did not kill | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_random` | `CHARACTERISTIC_CHAT_RANDOM` | Chance of a line about nothing in particular | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.chat_reply` | `CHARACTERISTIC_CHAT_REPLY` | Chance of answering a heard line | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `char.croucher` | `CHARACTERISTIC_CROUCHER` | How often it crouches in a fight, camping and keeping near | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp, q3_brain_tasks.cpp |
| `char.jumper` | `CHARACTERISTIC_JUMPER` | How often it jumps in a fight | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.walker` | `CHARACTERISTIC_WALKER` | How often it walks instead of running | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `char.weaponjumping` | `CHARACTERISTIC_WEAPONJUMPING` | At 0.5 or more it may blast-jump | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_wants_rocket_jump` |
| `char.grapple_user` | `CHARACTERISTIC_GRAPPLE_USER` | Defined; the code never reads it | done | not read by ours either |
| `char.itemweights` | `CHARACTERISTIC_ITEMWEIGHTS` | Its item weight file | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `char.aggression` | `CHARACTERISTIC_AGGRESSION` | Defined; the code never reads it (keenness comes from health, armour and weapons) | done | not read by ours either |
| `char.selfpreservation` | `CHARACTERISTIC_SELFPRESERVATION` | Defined; the code never reads it | done | not read by ours either |
| `char.vengefulness` | `CHARACTERISTIC_VENGEFULNESS` | Defined; the code never reads it | done | not read by ours either |
| `char.camper` | `CHARACTERISTIC_CAMPER` | How often and how long it camps at camp spots | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |
| `char.easy_fragger` | `CHARACTERISTIC_EASY_FRAGGER` | Below 0.5 it leaves typing players alone | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.alertness` | `CHARACTERISTIC_ALERTNESS` | How far it notices enemies (900 + 4000 times it) | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `char.firethrottle` | `CHARACTERISTIC_FIRETHROTTLE` | Bursts and pauses in its firing | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |

## Team tasks (long-term goal kinds)

done 12, missing 2, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `task.teamhelp` | helping | Runs to a team mate until it has been near it ten seconds or a minute passes | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`help`) |
| `task.teamaccompany` | accompanying | Keeps near a team mate, crouching, gesturing, stepping back when walked into; gives up with a word when the mate is out of sight a minute | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`accompany`) |
| `task.defendkeyarea` | defending | Keeps near a place or item, wandering off it a few seconds at a time | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`defend`) |
| `task.getflag` | capturing the flag | Goes for the enemy's flag | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`get_flag`) |
| `task.rushbase` | rushing home | Carries the enemy flag home; walks about when its own flag is not there | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`rush_base`) |
| `task.returnflag` | returning the flag | Goes to the enemy base for its own flag | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`return_flag`) |
| `task.camp` | camping (own choice) | A camper with a rocket launcher, railgun or BFG and ten rounds goes to the nearest camp spot within 1.5 s and waits 2 to 5 minutes (forever above 0.99) | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`camp`) |
| `task.camporder` | camping (ordered) | Waits here, there or at a named place until the time runs out or water covers its eyes | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`camp_order`) |
| `task.patrol` | patrolling | Walks round a list of named check points, back and forth or in a loop | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp` (`q3_brain_patrol_goal`): stop to stop for ten minutes or the ordered time, back and forth; round to the first stop when the order says loop (tests/shooters_edge_q3_brain_test.cpp; checked in se-q3-brain on q3dm17) |
| `task.getitem` | getting an item | Fetches one item; done when picked up or seen gone | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`get_item`) |
| `task.kill` | killing someone | Roams until it has killed the named enemy | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp (`kill`) |
| `task.leadtheway` | leading the way | Leads a team mate: waits for him when he falls behind, says "follow me", stops after a while | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp` (`q3_brain_lead`): ten minutes beside its task; back for the mate unseen a second (till within 100 units or 2 s), waits looking at him past 500 units, followme at start and at most every 20 s, lead_stop at the end (checked in se-q3-brain) |
| `task.last_order` | the last order taken up again | When its own choice ends, the last order it was given (unless older than its time) is taken up again | done | games/shooters_edge/games/q3/server/q3_brain_mind.hpp (`last_order`), q3_brain_tasks.cpp |
| `task.refuse` | refusing an order | Told to do something but its own choice overrides: shakes its head | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |

## Team orders heard (ai_cmd.c, one row per message type)

done 27, missing 7, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `order.help` | help me / help <mate> | Takes the help task for the named mate, or asks where he is / who he is | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.accompany` | follow me / accompany <mate> | Takes the keep-near task, kept as the last order | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.defendkeyarea` | defend <place> | Defends a named place or item | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.camp` | camp here / there / at <place> | Ordered camping | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.patrol` | patrol from <a> to <b> ... | Patrol between named places, reversing or looping | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp` (`hear_patrol`): the stops read through MTCONTEXT_PATROLKEYAREA (items, places or check points); "what do you say?" when unread, "I need more key points to patrol" under two; remembered as the last order |
| `order.getflag` | get the flag | Takes the enemy flag (flag games only) | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.rushbase` | rush to base | Rush home (flag games) | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.returnflag` | return the flag | Fetch its own flag back (flag games) | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.taskpreference` | I like defending / attacking / roaming | The leader remembers each mate's liking for its orders | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (`kMsgLikes`) |
| `order.ctf_news` | I've got the flag / captured / returned | Flag news heard from team mates updates what the bot knows of the flags | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (`kMsgFlag`) |
| `order.getitem` | get <item> | Fetches the named item | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.joinsubteam` | join squad <name> | Joins a named squad; orders to the squad then reach it | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.leavesubteam` | leave squad | Leaves its squad | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.whichteam` | which squad are you in | Answers its squad, or that it is in none | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.checkpoint` | checkpoint <name> is at <x y z> | Remembers a named check point (for patrols); confirms or calls it invalid | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp` (`hear_checkpoint`): every bot of the team that hears it keeps the named spot (a name again moves it); the one addressed confirms or calls it invalid (no area); orders name it like a place (`goal_named`) |
| `order.createnewformation` | create a formation | Says on team chat that the part of its brain to create formations has been damaged | done | `games/shooters_edge/games/q3/server/q3_brain_team.cpp` (`q3_brain_obey`): every bot that hears it says on team chat that the part of its brain to create formations has been damaged (checked in se-q3-brain) |
| `order.formationposition` | your position in the formation | The same damaged-brain line | done | `games/shooters_edge/games/q3/server/q3_brain_team.cpp` (`q3_brain_obey`): the same damaged-brain line |
| `order.formationspace` | keep N meters/feet apart | Sets the distance it keeps when accompanying (48 to 500 units, else 100) | done | `games/shooters_edge/games/q3/server/q3_brain_team.cpp` (`hear_spacing`): N meters x 32 or N feet x 0.3048 x 32 units kept from the accompanied mate, 100 when under 48 or over 500; the next accompany order brings back 112 (checked in se-q3-brain: 5 m -> 160, 40 ft -> 390) |
| `order.doformation` | form a formation | Matched and ignored | done | ours ignores it too |
| `order.dismiss` | dismissed | Drops its task and its last order; says it is dismissed | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.starteamleadership` | I'll be the leader / <name> is the leader | Takes the named player as its leader | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.stopteamleadership` | I won't lead / stop leading | The leader is forgotten; a player who said so is never made leader | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.whoisteamleader` | who is the leader | The bot leader answers "I'm the team leader" | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.whatareyoudoing` | what are you doing | Answers with its task's line (helping, accompanying, defending, getting an item, killing, camping, patrolling, capturing, rushing, returning, else roaming) | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (all but patrolling, which ours never does) |
| `order.whatismycommand` | what should I do | Its leader gives orders again at once | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.whereareyou` | where are you | Answers the nearest visible item as its place, with the team's colour in a flag game ("location", "teamlocation") | done | q3_brain_team.cpp hear_where (MSG_WHEREAREYOU): in a team game the addressed bot tells the asker the nearest item in sight from the list; in a game of bases, teamlocation with red/blue when its routing time to that base is under 0.4 of both (se-q3-brain on q3dm17: Sarge tells Doom 'I'm near the Heavy Armor') |
| `order.leadtheway` | lead the way / lead <mate> | Starts leading the named mate | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp` (`hear_lead`): lead the speaker or a named mate; whois / whereareyou / whereis to the team when it can't |
| `order.kill` | kill <enemy> | Hunts the named enemy | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.entergame` | <name> entered the game | A newcomer may lead again | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.newleader` | <name> is the new leader | Takes the named team mate as leader | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.wait` | wait | Matched and ignored | done | ours ignores it too |
| `order.suicide` | kill yourself | Kills itself and nods | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `order.addressing` | to me / everyone / several names / the squad | Who an order is for; to everyone or nobody by name one bot in so many takes it; times in minutes, seconds, a while, a long time, forever | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (`for_me`, `order_ends`) |
| `order.place_names` | a place named in an order | A place is a level item's name, else a check point the bot was told | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (`goal_named`, items); check points are `order.checkpoint` |

## Team leader and the orders a bot leader gives (ai_team.c)

done 15, missing 0, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `team.human_leader` | a person leads | A person on the team who has not said he will not lead is the leader; a bot led by him defends its base in a flag game until told otherwise | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.ask_leader` | who leads? | With no leader, a bot that joined in the last ten seconds asks after 5 to 15 s | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.take_lead` | I am the leader | Unanswered, 8 to 18 s later it takes the lead and says so; a later joiner takes it after 5 to 15 s | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.orders_team` | team deathmatch orders | Five seconds after the team's size changed, then every two minutes: pairs (a pair and three for five; groups of two up to ten) where one keeps near the other | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp, q3_brain_plans.cpp |
| `team.orders_ctf_home` | both flags at base | Nearest mates defend, the rest take the enemy flag; shares by team size | done | games/shooters_edge/games/q3/server/q3_brain_plans.cpp |
| `team.orders_ctf_own_taken` | own flag taken | Most go to get it back, a carrier is kept company | done | games/shooters_edge/games/q3/server/q3_brain_plans.cpp |
| `team.orders_ctf_enemy_taken` | enemy flag held by the team | Defenders stay, the others keep near the carrier | done | games/shooters_edge/games/q3/server/q3_brain_plans.cpp |
| `team.orders_ctf_both_taken` | both flags away | Keep near the carrier or fetch the flag back | done | games/shooters_edge/games/q3/server/q3_brain_plans.cpp |
| `team.orders_ctf_timing` | when flag orders go out | Three seconds after the team's size or a flag changed, or when someone asks | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.ctf_strategy` | bolder after a dry spell | After four minutes without a capture the leader may (40%) switch between careful and aggressive shares | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.sort_mates` | who gets what | Mates sorted by routing time to their base, then defenders by liking first, attackers last | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.order_lines` | the orders spoken | Each order is a line of the leader's chat file told to the mate by name; to itself it only hears it | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `team.flag_status` | flag news | Captures, returns and takes heard as the game's team sounds update what every bot knows of the flags | done | games/shooters_edge/games/q3/server/q3_brain.cpp `read_events`, q3_brain_tasks.cpp |
| `team.ctf_own_choice` | deciding alone in capture the flag | With no leader of its kind and no order: every few seconds, when keen enough, take the flag, defend the base or roam a minute; a carrier runs home, a carrier in sight is kept near | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |
| `team.task_report` | "I'm on it" lines | A bot that takes a task says so to whoever decided it, a few seconds later | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |

## Chat lines a bot says (by chat-file kind)

done 29, missing 4, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `chat.rules` | when any event line may be said | Chat on, 25 s since its last line, not a tournament, someone else playing, standing on the world's floor out of liquids, no enemy in view, the character's chance (all chances pass with `bot_fastchat`) | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.typing` | typing a line | Stands two seconds with the talk balloon up, then sends it | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp |
| `chat.game_enter` | `game_enter` | On joining (within 8 s), naming itself, a random opponent, the map | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.game_exit` | `game_exit` | On leaving the game | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.level_start` | `level_start` | When play starts after an intermission | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.level_end` | `level_end`, `level_end_victory`, `level_end_lose` | At the intermission: first, last or in between in the rankings | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.death_place` | `death_drown`, `death_slime`, `death_lava`, `death_cratered` | Its death by water, slime, lava or a fall | done | games/shooters_edge/games/q3/server/q3_brain.cpp (the fate rows), q3_brain_chat.cpp |
| `chat.death_suicide` | `death_suicide` | Killed itself | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.death_telefrag` | `death_telefrag` | Telefragged | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `chat.death_teammate` | `death_teammate` | Killed by a team mate (to the team) | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.death_weapon` | `death_gauntlet`, `death_rail`, `death_bfg` | Killed by that weapon, when the file has such lines | done | games/shooters_edge/games/q3/server/q3_brain.cpp (each arm's chat word), q3_brain_chat.cpp |
| `chat.death_insult_praise` | `death_insult`, `death_praise` | Otherwise an insult or praise by the insult chance, naming killer and weapon | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.kill_weapon` | `kill_gauntlet`, `kill_rail` | Killed someone with that weapon | done | games/shooters_edge/games/q3/server/q3_brain.cpp, q3_brain_chat.cpp |
| `chat.kill_telefrag` | `kill_telefrag` | Telefragged someone | done | games/shooters_edge/games/q3/server/q3_brain.cpp |
| `chat.kill_teammate` | `kill_teammate` | Killed a team mate (to the team) | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.kill_insult_praise` | `kill_insult`, `kill_praise` | Otherwise insult or praise the victim | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.enemy_suicide` | `enemy_suicide` | Its enemy killed itself | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.hit_talking` | `hit_talking` | Hit while typing | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.hit_nodeath` | `hit_nodeath` | Hit in a fight and still alive | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.hit_nokill` | `hit_nokill` | Hit its enemy without killing it | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.random` | `random_misc`, `random_insult` | Now and then while roaming, naming an opponent, its last victim, the map, a weapon | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.random_team` | team games | In a team game the random line is a voice taunt instead (silent without voice files) | done | ours says nothing in a team game (q3_brain_chat.cpp); verify: the base game's paks have no voice files |
| `chat.reply` | replies (rchat) | A heard line, no order, may be answered by the reply book by the reply chance | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `chat.task_lines` | `help_start`, `accompany_start`, `accompany_stop`, `accompany_arrive`, `accompany_cannotfind`, `defend_start`, `defend_stop`, `getitem_start`, `getitem_notthere`, `getitem_gotit`, `kill_start`, `kill_done`, `camp_start`, `camp_stop`, `camp_arrive`, `captureflag_start`, `returnflag_start` | Said on taking, reaching or ending a team task | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |
| `chat.doing_lines` | `helping`, `accompanying`, `defending`, `gettingitem`, `killing`, `camping`, `capturingflag`, `rushingbase`, `returningflag`, `roaming` | Answers to "what are you doing" | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `chat.patrol_lines` | `patrol_start`, `patrol_stop`, `patrolling` | Patrol task lines | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp`: patrol_start (the stops joined by " to ") and patrol_stop told to the asker; `patrolling` in the doing and report lines (q3_brain_tasks.cpp, q3_brain_report.cpp) |
| `chat.checkpoint_lines` | `checkpoint_confirm`, `checkpoint_invalid` | Check point answers | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp`: checkpoint_confirm (name, x y z) and checkpoint_invalid told to the speaker |
| `chat.lead_lines` | `followme`, `lead_stop` | Leading a mate | done | `games/shooters_edge/games/q3/server/q3_brain_patrol.cpp`: followme and lead_stop told to the led mate |
| `chat.location_lines` | `location`, `teamlocation` | Answer to "where are you" | done | q3_brain_team.cpp hear_where speaks 'location' and 'teamlocation' through tell (the chat file's own lines; base Quake III ships ctflocation, not teamlocation, so near a base it says nothing, as the original) |
| `chat.team_misc` | `whereareyou`, `whereis`, `whois`, `keepinmind`, `dismissed`, `inteam`, `noteam`, `joinedteam`, `leftteam` | Asking after an unknown or unseen mate, the liking kept, dismissal, squads | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `chat.leader_lines` | `whoisteamleader`, `iamteamleader` | Asking for and taking the lead | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `chat.order_lines` | `cmd_defendbase`, `cmd_getflag`, `cmd_returnflag`, `cmd_accompany`, `cmd_accompanyme` | A leader's orders | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp |
| `chat.never_said` | `cannotfind`, `wantdefence`, `wantoffence` | In the files, but the base game's code never says them | done | ours never says them either |

## Voice commands (ai_vcmd.c)

done 1, missing 0, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `vcmd.base_game` | voice commands outside Team Arena | None: the base game's bots neither hear voice chats (that reading is Team Arena only) nor speak them (the calls are empty); `ai_vcmd.c`'s table matters only under `ta.all` | done | ours neither hears nor speaks them |

## What the brain does (ai_main.c, ai_dmq3.c, ai_dmnet.c)

done 36, missing 3, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `ai.ctf_captures` | flags captured | In a capture the flag match bots take the enemy flag home often enough to end it on the capture limit | done | games/shooters_edge/games/q3/server/q3_brain_team.cpp (`q3_brain_flag_goal`: the flag's place at its base, never a dropped flag's spot); q3ctf1, two bots a side at skill 3, capturelimit 8, timelimit 15, twelve matches each: the original 14.5 min a match, ours 14.0 (was 18.4, 3.2 captures); lab `se-q3-match --gametype=4` |
| `ai.ctf_capture_rate` | how often flags are captured | Captures, flag takes and carriers' lives at the original's rate | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp, q3_brain_plans.cpp; q3ctf1, two bots a side at skill 3, capturelimit 8, timelimit 15, measured 12-13 from both servers' games.log the same way: the original (25 matches) 9.6 captures a match, 2.0 flag takes a minute, 4.5 kills a minute, a carrier lives 32 s, a capture run takes 43 s; ours (12) 9.7, 1.95, 4.5, 34 s, 42 s (the 12-12 gap, 11.7 against 8.6, closed with the bot fixes since); lab se-q3-match --gametype=4 |
| `ai.think_clock` | thinking | Each bot thinks every `bot_thinktime` ms, the bots' thoughts spread over that time; the library runs a frame at the same rate | done | games/shooters_edge/games/q3/server/q3_brain.cpp (the clock) |
| `ai.setup_wait` | settling in | A new bot waits a few thoughts, then sets its team, chat gender and name | done | games/shooters_edge/games/q3/server/q3_brain.cpp (`setup_count`, `join_team`) |
| `ai.view_overreact` | the view turn | Each axis eases toward its ideal by the view factor and overshoots (the bot's over-reaction), capped by its fastest turn | done | games/shooters_edge/games/q3/server/q3_brain.cpp (the hands) |
| `ai.command` | the hands | View, move along the view's axes, walk, crouch, jump, attack, use, gesture, the talk balloon; a respawn press let go every other frame | done | games/shooters_edge/games/q3/server/q3_brain.cpp, kits/gen3/bot_hands.cpp |
| `ai.heard_console` | what it reads | Prints and chat lines heard are queued for the reply book and the order matcher, colour codes stripped | done | games/shooters_edge/games/q3/server/q3_brain_chat.cpp |
| `ai.inventory` | what it holds | Weapons, ammo, armour, health, powerups, holdables, flags, plus the enemy's distance and height for the weights | done | games/shooters_edge/games/q3/server/q3_brain.cpp `read_holdings`, `q3_brain_measure_enemy` |
| `ai.events_obituary` | deaths seen | Its own death (by whom and how, suicide or not), its kills, its enemy's suicide | done | games/shooters_edge/games/q3/server/q3_brain.cpp `read_events` |
| `ai.events_teleport` | teleport arrivals | Someone just out of a teleporter is not taken as an enemy for three seconds within 70 units | done | games/shooters_edge/games/q3/server/q3_brain.cpp, q3_brain_fight.cpp |
| `ai.events_powerup_respawn` | powerup respawn sound | Hearing a powerup respawn, it stops avoiding quad, regeneration, battle suit, haste and invisibility and picks its long goal again | done | q3_brain.cpp q3_brain_hear: a global sound matching Q3BrainArms::comebacks (poweruprespawn: Quad Damage, Regeneration, Battle Suit, Speed, Invisibility no longer avoided, long goal chosen afresh; Team Arena's kamikazerespawn: the Kamikaze) (tests/shooters_edge_q3_brain_test.cpp) |
| `ai.events_falling_teleport` | falling scream | Its own falling sound with a personal teleporter held: it uses the teleporter | done | q3_brain.cpp q3_brain_hear: its own *falling1.wav general sound with holdable_teleporter held uses it (arms.fall_sound/fall_saver) (tests/shooters_edge_q3_brain_test.cpp) |
| `ai.avoid_grenades` | grenades | Ways passing within 160 units of a grenade are avoided | done | games/shooters_edge/games/q3/server/q3_brain.cpp (`dodged` arms) |
| `ai.air` | air | After six seconds without air it goes up to the surface, or to a near item out of the water | done | games/shooters_edge/games/q3/server/q3_brain_place.cpp |
| `ai.lava_slime` | in lava or slime | Already in lava or slime it may route through them; otherwise never | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp (allowed ways) |
| `ai.long_goal` | the item it wants | The best item by weights over travel time, kept until reached or 20 s pass; then avoided for its respawn time | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp, kits/gen3/bot_goals.cpp |
| `ai.near_goal` | items on the way | A near item worth the detour, within a time limit, when the way back is no longer | done | games/shooters_edge/games/q3/server/q3_brain_moods.cpp |
| `ai.roam` | roaming | With no goal, wanders to an open spot a few hundred units off | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_roam` |
| `ai.camp` | camping by trait | See `task.camp`: camper, aggression of 50 or more, a camping weapon with rounds, a camp spot near | done | games/shooters_edge/games/q3/server/q3_brain_tasks.cpp |
| `ai.enemy_find` | spotting an enemy | Within 900 + 4000 times alertness; a cone of 90 to 180 degrees by distance, all round when hurt or the enemy shoots; nearer than the current one unless it carries a flag | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_find_enemy` |
| `ai.enemy_invisible` | invisible players | Not seen unless shooting | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `ai.enemy_typing` | typing players | Left alone unless an easy fragger | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `ai.enemy_let_pass` | an enemy unaware of it | Far, not shooting, not facing the bot, and the bot does not want to fight: let it pass | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `ai.sight` | seeing | Middle, feet, head of the box; blocked by solids; water halves it, fog fades it with distance | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_sees` |
| `ai.keenness` | wanting to fight | Keen with quad, by the best weapon with rounds (BFG 100 ... shotgun 50), never with the enemy 200 up or when hurt | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp (per arm row) |
| `ai.feeling_bad` | badly off | Gauntlet, machinegun or low health | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `ai.retreat` | running off | Carrying a flag, on its way to the enemy flag, or keenness below 50; never from a flag carrier | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_wants_retreat` |
| `ai.chase` | chasing | A flag carrier always, never while carrying; else keenness 50 or more | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_wants_chase` |
| `ai.choose_weapon` | weapon choice | The weapon its weights like best for the fight, switched to | done | games/shooters_edge/games/q3/server/q3_brain.cpp, kits/gen3/bot_weapons.cpp |
| `ai.aim` | aiming | Chest (higher over cover), led by aim skill for slow shots, splash at the feet, jittered by accuracy and the weapon's spread; lobbed weapons aimed round corners | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp |
| `ai.trigger` | firing | Waits its reaction time after sighting or a teleport; bursts and pauses by fire throttle; never with a team mate in the line; not with its own splash too near | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_trigger` |
| `ai.attack_move` | fighting move | Keeps a range per weapon, strafes and switches sides by attack skill, jumps and crouches by trait; runs in with the gauntlet | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_attack_move` |
| `ai.rocket_jump` | blast jumps | Allowed with `bot_rocketjump`, a launcher with 3 rockets, no quad, health 60 (90 without 40 armour), weapon-jumping trait 0.5 | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_wants_rocket_jump` |
| `ai.holdables` | held items in a fight | Teleporter below 40 health unless carrying a flag; medkit below 60 | done | games/shooters_edge/games/q3/server/q3_brain.cpp (held rows), q3_brain_fight.cpp `q3_brain_use_held` |
| `ai.doors` | doors and buttons | A door in the way or foreseen on the route: the button, trigger or shot that opens it found through the map's targets; the door's areas shut meanwhile | done | games/shooters_edge/games/q3/server/q3_brain_doors.cpp |
| `ai.blocked` | blocked | Opens what blocks it, else sidesteps, switching sides; drops the goal after a while; random move when inside a solid area | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp `q3_brain_blocked` |
| `ai.map_q3tourney6` | q3tourney6 | Never rides the bobbing platform; shoots the crusher's button while an enemy and no team mate stands under it | done | games/shooters_edge/games/q3/server/q3_brain_place.cpp (found from the map's entities, not by hard-coded boxes) |
| `ai.map_mpq3tourney6` | mpq3tourney6 | Never rides the bobbing platform | done | games/shooters_edge/games/q3/server/q3_brain_place.cpp |
| `ai.flag_carrier` | flag carriers | An enemy carrier is kept as the enemy and chased; a team carrier in sight is kept near | done | games/shooters_edge/games/q3/server/q3_brain_fight.cpp, q3_brain_tasks.cpp |

## Travel types the move code handles (be_ai_move.c)

done 20, missing 1, not-taken 1

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `travel.walk` | walk | Runs to the way's end, slowing near a gap, crouching into a crouch-only area, jumping a gap ahead | done | kits/gen3/bot_move_ways.cpp |
| `travel.crouch` | crouch | Crouch-walks through | done | kits/gen3/bot_move_ways.cpp |
| `travel.barrierjump` | barrier jump | Jumps onto a ledge, steering on in the air | done | kits/gen3/bot_move_ways.cpp |
| `travel.jump` | jump | Runs up from 80 units back and jumps a gap, steering to the landing | done | kits/gen3/bot_move_ways.cpp |
| `travel.ladder` | ladder | Climbs facing the rungs | done | kits/gen3/bot_move_ways.cpp |
| `travel.walkoffledge` | walk off a ledge | Walks off and steers down to the landing | done | kits/gen3/bot_move_ways.cpp |
| `travel.swim` | swim | Swims in any direction | done | kits/gen3/bot_move_ways.cpp |
| `travel.waterjump` | water jump | Climbs out of water onto a ledge | done | kits/gen3/bot_move_ways.cpp |
| `travel.teleport` | teleport | Walks into the teleporter | done | kits/gen3/bot_move_ways.cpp |
| `travel.elevator` | elevator | Waits for the plat, rides to its middle, steps off at the top | done | kits/gen3/bot_move_ways.cpp, bot_move_world.cpp |
| `travel.funcbob` | bobbing platform | Waits beneath the platform's end, rides it, steps off | done | kits/gen3/bot_move_ways.cpp |
| `travel.rocketjump` | rocket jump | Looks straight down, jumps and fires the launcher | done | kits/gen3/bot_move.cpp, q3_bot_move_internal.hpp |
| `travel.bfgjump` | BFG jump | The same with the BFG | done | kits/gen3/bot_move.cpp |
| `travel.jumppad` | jump pad | Walks onto the pad and steers in the air to the landing | done | kits/gen3/bot_move_ways.cpp |
| `travel.grapplehook` | grappling hook | Aims the hook, holds it until pulled to the point, lets go | done | walked to the way's start looking at its end, the hook taken in hand and thrown once aimed within two degrees and its line is clear; fire held while it flies or pulls (the game's pull flag); let go when pulled close and no nearer, or after 0.4 s with no hook or no progress; leaving the way lets go (`Mover::grapple` in `kits/gen3/bot_move.cpp`) |
| `travel.unimplemented` | double, ramp and strafe jumps; invalid | Listed kinds the original never moves along (it prints that the kind is not implemented) | done | ours does nothing on them either (q3_bot_move_internal.hpp) |
| `travel.avoid_reach` | a way given up | A way failed more than four times in six seconds is left out; the way just come from is never taken back while the goal is the same | done | kits/gen3/bot_move.cpp |
| `travel.avoid_spots` | avoid spots | Ways through a spot to avoid (a grenade, a mine) are left out | done | kits/gen3/bot_move_world.cpp |
| `travel.blocked` | blocked check | An entity three units ahead, or stood on off the routes, is reported as blocking | done | kits/gen3/bot_move_world.cpp |
| `travel.on_mover` | standing on a mover | A plat or bobbing platform underfoot takes its own way | done | kits/gen3/bot_move.cpp |
| `travel.view_target` | look ahead | Where to look along the route a set distance ahead | done | kits/gen3/bot_move.cpp |
| `travel.botmap_built` | a map with no bot map | The original cannot route at all; ours builds a bot map (areas, ways of every kind above but the grapple, clusters) from the map file | not-taken | docs/goals/M83c.md decides it (`q3_botmap*.cpp`) |

## The bot library (botlib: goals, weapons, characters, weights, chat, actions)

done 20, missing 0, not-taken 1

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `lib.aas` | the bot map | The `.aas` file read and checked: areas, faces, ways, clusters, portals; a point's area; areas a line crosses; entities linked into areas; a move foreseen | done | kits/gen3/aas.cpp, kits/gen3/aas_move.cpp, kits/gen3/aas_sample.cpp (docs/goals/M83a.md) |
| `lib.routing` | routes | Travel times by clusters and portals, by the kinds of way allowed | done | kits/gen3/aas_route.cpp |
| `lib.item_kinds` | items.c | Item kinds as data: name, model, inventory slot, respawn time, box | done | kits/gen3/bot_goals.cpp |
| `lib.level_items` | level items | The map's items dropped to the floor (suspended ones reached by their jump pad), kept out by `notfree`, `notteam`, `notsingle`, `notbot`; `item_botroam` roaming goals | done | kits/gen3/bot_goals.cpp |
| `lib.dropped_items` | dropped items | An item lying where no level item is: a dropped one, weighted more, kept 30 s | done | kits/gen3/bot_goals.cpp |
| `lib.items_seen_gone` | items taken | An item whose spot is in sight but not handed over for half a second is taken: avoided | done | kits/gen3/bot_goals.cpp |
| `lib.places` | `target_location`, `info_camp` | Named places for orders and chat; camp spots with range, weight, wait, random | done | kits/gen3/bot_goals.cpp |
| `lib.goal_stack` | the goal stack and avoided goals | Up to 7 goals stacked, up to 256 avoided until a time | done | kits/gen3/bot_goals.cpp |
| `lib.choose_ltg` | long goal | Every open item weighed by the weights for what it holds, over its travel time; avoided ones passed over; the pick avoided for its respawn time | done | kits/gen3/bot_goals.cpp |
| `lib.choose_nbg` | near goal | The same within a time limit, keeping the way to the long goal | done | kits/gen3/bot_goals.cpp |
| `lib.weapons` | weapons.c | Weapon and projectile records as data; the fight weapon by weights | done | kits/gen3/bot_weapons.cpp |
| `lib.characters` | character files | Skill blocks read with fallbacks (the default character), blended between skills, defaults filled | done | kits/gen3/bot_character.cpp |
| `lib.fuzzy_weights` | weight files | Switches on inventory slots, cases, balanced values; weighed decided and undecided | done | kits/gen3/bot_weights.cpp |
| `lib.genetics` | evolving and breeding weights | Mutating, breeding and writing weights across matches | not-taken | docs/goals/M83a.md (breeding characters, saving weights) |
| `lib.chat_files` | syn.c, rnd.c, match.c, rchat.c, the bot's chat file | Synonyms, random lines, match templates, replies and each bot's lines, read as data | done | kits/gen3/bot_chat.cpp |
| `lib.chat_initial` | saying a line | A line of a kind not said in the last 20 s, variables filled, random names drawn, synonyms swapped by weight, tildes left out | done | kits/gen3/bot_chat.cpp |
| `lib.chat_reply` | answering | Replies by keys (`&`, `!`, words, names, gender, templates) and priority | done | kits/gen3/bot_chat.cpp |
| `lib.chat_match` | matching heard lines | Templates by context over a heard line, variables read out | done | kits/gen3/bot_chat.cpp |
| `lib.console` | the bots' console | Heard lines with a handle, time and type, at most 1024 for all bots | done | kits/gen3/bot_chat.cpp |
| `lib.actions` | elementary actions | Say, say team, tell, use, gesture, command, weapon select, attack, talk, respawn, jump (delayed), crouch, walk, affirmative/negative, moves, view | done | kits/gen3/bot_hands.cpp, q3_brain.cpp |
| `lib.hosted_mod` | a mod's own bot brain | A hosted mod's compiled brain calls the library and plays its own bots | done | games/shooters_edge/games/q3/server/q3_mod_bots*.cpp (docs/goals/M83a.md) |

## Team Arena

done 0, missing 1, not-taken 0

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| `ta.all` | everything compiled only for Team Arena | One flag, obelisk and harvester tasks and orders, the kamikaze and invulnerability, prox mines, persistent powerups' wish to attack or defend, alternative routes, and the voice commands heard and spoken | done | games/shooters_edge/games/q3/server/q3_brain_arena.cpp, q3_brain_plans.cpp, q3_brain_mines.cpp (the games' tasks, orders, held items, mines), q3_brain_voice.cpp (voice lines heard and spoken, the wish to attack or defend), q3_brain_detours.cpp + kits/gen3/aas_detours.cpp (detour spots before the enemy's base) |

