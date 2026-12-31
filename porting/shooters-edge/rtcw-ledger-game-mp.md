# Return to Castle Wolfenstein ledger: the multiplayer rules (qagame MP and botai)

Reference: niclaslindstedt/rtcw, commit e75dabe3d20bc8e9f4fb0093dda381aefa3087a6 (RTCW-MP/ = id-Software/RTCW-MP 937b209, the MP 1.41b game code).
Half read: RTCW-MP/src/game/ (the MP server game module, with bg_* shared with cgame) and RTCW-MP/src/botai/, judged against barotaliga/ge origin/main 6800740.
Nothing of Return to Castle Wolfenstein's own is in our tree (no games/shooters_edge/games/rtcw/), so every `game` row is `missing`. Rows marked MP: exist only in the multiplayer game; rows marked SP/MP compare with RTCW-SP.
Rank in `missing` notes: 1 noticed at once, 2 sometimes, 3 rare or cosmetic.


## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-19, against main `6800740`: 595 (292 at rank 1, 119 at rank 2, 184 at rank 3). Read with the five-way split of this game's ledger (client, client game and menus, single player rules, multiplayer rules, server); a `game` row is the module's (`games/shooters_edge/games/rtcw/`), an `engine` row the generation kit's (`kits/gen3/`).

## Game types (g_gametype)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| gt.0 | 0 Free For All | Q3 leftover; MP refuses it at map start: any g_gametype below 5 or above 8 prints "g_gametype %i is out of range, defaulting to GT_WOLF(5)" and is set to 5 | game | done | `games/rtcw/server/rtcw_match_settings.hpp` |
| gt.1 | 1 Tournament | Q3 leftover duel logic (losses counted on team/follow, kicks loser, warmup on two players); unreachable in MP because of the clamp | game | missing | rank 3: dead in MP; listed for completeness |
| gt.2 | 2 Single Player | the SP game type; in MP it is clamped away; much MP code branches "not single player" (AI casts, ai_marker, props_sparks freed) | game | missing | rank 3: dead in MP |
| gt.3 | 3 Team Deathmatch | Q3 leftover; clamped away; first team type (team-only rules apply to >= 3) | game | missing | rank 3: dead in MP |
| gt.4 | 4 Capture the Flag | Q3 leftover; clamped away; capturelimit check only here | game | missing | rank 3: dead in MP |
| gt.5 | 5 Wolf Multiplayer (objective) | the default: Axis vs Allies, map script decides the winner, timelimit ends the round with the defender winning by script; vote name "Wolf Multiplayer" | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| gt.6 | 6 Wolf Stopwatch | two rounds on one map with sides swapped; round 1's completion time becomes round 2's timelimit (g_nextTimeLimit); g_currentRound flips at each exit; vote name "Wolf Stopwatch" | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| gt.7 | 7 Wolf Checkpoint | checkpoint flags (team_WOLF_checkpoint) decide the round; a map with NO_GT_WOLF falls back to 7; vote name "Wolf Checkpoint" | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| gt.8 | 8 Capture & Hold (CPH) | checkpoint flags held over time: every second each held flag adds to its team's capture time; at timelimit the team with more capture time is set winner; not in the vote name list (index out of the gameNames list) | game | done | `games/rtcw/server/rtcw_match_round.hpp` |

## Map support flags for game types (worldspawn spawnflags)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| world.no_gt_wolf | worldspawn flag 1 NO_GT_WOLF | the map does not support game type 5; once playing, the server prints "Invalid gametype was specified, Restarting" and runs g_gametype 7 then map_restart 10 0 after a 2-frame wait | game | done | games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp (type_for): the kind is settled before the map starts, so nothing restarts; our own words on the console |
| world.no_stopwatch | worldspawn flag 2 NO_STOPWATCH | map refuses stopwatch; same restart to type 5 | game | done | games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp (type_for): the kind is settled before the map starts, so nothing restarts; our own words on the console |
| world.no_checkpoint | worldspawn flag 4 NO_CHECKPOINT | map refuses types 7 and 8; same restart to type 5 | game | done | games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp (type_for): the kind is settled before the map starts, so nothing restarts; our own words on the console |
| world.mp_ammo | MP adjustments at worldspawn | outside SP: venom overheat limit cut to a quarter, dynamite "uses" 0 (it recharges instead), Thompson/Sten/MP40 items each get their own ammo pool apart from the pistols, venom-full next shot 500 ms, panzerfaust fire delay 750 ms, panzerfaust world model multi_pf.md3 | game | done | `games/rtcw/defs/rtcw_mp_weapons.hpp` |

## Match states (the gamestate cvar) and match flow


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| gs.initialize | gamestate -1 initialize | set by map/devmap; at game start becomes waiting-for-players when g_noTeamSwitching is on, else warmup | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.playing | gamestate 0 playing | the round runs; kills score, exits are allowed (LogExit refuses outside playing), kill command allowed only here | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.warmup_countdown | gamestate 1 warmup countdown | the warmup clock (CS_WARMUP) runs; when it passes the server does map_restart 0 into playing (g_restarted 1); changing g_warmup during it restarts the countdown | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.warmup | gamestate 2 warmup | entered after a restart; immediately sets the countdown to g_warmup+1 s (g_warmup under 6 is forced to 5 and the delay to 7 s) and goes to countdown | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.intermission | gamestate 3 intermission | set while the intermission shows; MP intermission is a flat 10 s then "vstr nextmap" | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.waiting | gamestate 4 waiting for players | with g_noTeamSwitching: held until g_minGameClients players are in (then map_restart 0 2); falls back here when 1 or fewer players remain | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| gs.reset | gamestate 5 reset | transient restart target; the engine turns it into waiting or warmup | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| flow.no_score_warmup | no scoring during warmup | AddScore does nothing while a warmup time is set; deaths in warmup don't count | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| flow.timelimit | timelimit end | after timelimit minutes: if the map winner is unset (-1) the round does not end (sudden death); in Wolf types the game_manager script gets trigger "timelimit_hit"; then "Timelimit hit." printed and logged | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| flow.elimination | elimination end with max lives | with any max-lives cvar set: when every Axis player is out of lives the Allies win ("Axis team eliminated.") and the reverse ("Allied team eliminated.") | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| flow.intermission_point | intermission camera choice | before the end a spectator uses the info_player_intermission with no flags; at the end the one flagged for the winner (1 Axis, 2 Allied) is used; facing its target | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| flow.exit_log | end-of-round log | LogExit writes "Exit: ...", red/blue scores, a line per player "score: N  ping: N  client: N name", sends gameCompleteStatus to the masters, and sets CS_INTERMISSION 1 | game | missing | rank 3: log format |

## Stopwatch rules (g_gametype 6)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| sw.round1_time | round 1 sets the clock | at round 1's exit: if the defender (CS_MULTI_INFO "defender") won, g_nextTimeLimit = timelimit; otherwise the time the attackers took | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| sw.round2_reset | round 2 clears the clock | at round 2's exit g_nextTimeLimit is set to 0; g_currentRound flips 0/1 at each exit | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| sw.swap | sides swap between rounds | when the restarted map starts its warmup in round 1 (or always with g_altStopwatchMode 1) every Axis player becomes Allied and the reverse | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| sw.round_timelimit | script sets the round clock | the setroundtimelimit script action uses g_nextTimeLimit in stopwatch when set, else g_userTimeLimit when set, else the script's value | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| sw.reset_match | reset_match in stopwatch | puts g_currentRound and g_nextTimeLimit back to 0 | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| sw.swap_teams | swap_teams in stopwatch | also resets round and clock; sets g_swapteams 1 and restarts in warmup | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |

## Teams and the four classes


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| team.axis | Axis (red team) | team 1; model multi_axis, skins "red<class><n>"; grenade is the Stielhandgranate (potato masher, weapon slot "grenade launcher"); pistol Luger | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| team.allies | Allies (blue team) | team 2; model multi, skins "blue<class><n>"; grenade is the pineapple; pistol Colt | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| team.spectator | Spectator | team 3; free fly, follow, scoreboard view; may not vote, call votes, or chat to players | game | done | `games/rtcw/server/rtcw_match.hpp` |
| team.pick | auto team pick | joining with no team letter puts you on the smaller team, or on ties the team with the lower score (Allied on full tie) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| team.balance | g_teamForceBalance | refuses a join that makes your team bigger: "The Axis has too many players." / "The Allies have too many players." | game | done | `games/rtcw/server/rtcw_match.hpp` |
| team.switch_wait | 30 s team switch wait | after the first spawn, connected over 10 s, changing team within 30 s of entering prints "You must wait %i seconds before joining a new team." | game | done | `games/rtcw/server/rtcw_match.hpp` |
| team.join_limbo | late joiner starts in limbo | a player who joins a team more than 60 s after connecting starts dead in limbo and waits for the next wave | game | done | `games/rtcw/server/rtcw_match.hpp` |
| class.soldier | class 0 Soldier | knife, pistol (8+24), 4 grenades, the chosen heavy or SMG weapon with 2 extra mags; only class allowed Mauser/sniper rifle, Panzerfaust, Venom, flamethrower; picks up any weapon | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| class.medic | class 1 Medic | knife, pistol, team SMG with 1 mag, syringe (10), medkit (health packs), 1 grenade; regenerates health; each medic on a team raises that team's max health by 10 (cap 125) | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| class.engineer | class 2 Engineer | knife, pistol, team SMG with 2 mags, 8 grenades, dynamite, pliers (arm/disarm dynamite, repair MG42) | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| class.lieutenant | class 3 Lieutenant | knife, pistol, SMG (MP40, Thompson or Sten; 1 extra mag), binoculars, ammo packs, artillery (binocular-called), smoke grenade (airstrike marker), 1 grenade | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| class.weapon_choice | spawn weapon numbers | team command's weapon index: 3 MP40, 4 Thompson, 5 Sten, 6 Mauser+sniper rifle, 8 Panzerfaust, 9 Venom (500 rounds), 10 flamethrower (200 fuel); LT above 5 gets the team SMG; invalid gives MP40 (Axis) or Thompson | game | done | `games/rtcw/defs/rtcw_mp_classes.hpp` |
| class.pickup_rules | weapon pickup by class | medics and engineers may only pick up weapons they already carry; lieutenants only MP40, Thompson, Sten; others only when that weapon bank is empty; ammo packs taken by anyone | game | done | `games/rtcw/defs/rtcw_mp_pickup.hpp` |
| class.drop | drop secondary weapon | the drop button (soldier and LT) throws the carried two-handed weapon so another can be picked up | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| class.knifeonly | g_knifeonly 1 | everyone spawns with only the knife (engineers keep dynamite and pliers, medics get 20 syringes and medkit); MG42s don't spawn | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| class.latch | class change takes effect at spawn | a new class, weapon and skin chosen in limbo is latched and applied at the next (non-revive) spawn | game | done | `games/rtcw/server/rtcw_match.hpp` |

## Class tools (charge bar, packs, revive, dynamite, support fire)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| tool.charge | class charge bar | one recharge timer per player; each class's full charge time is its g_*ChargeTime; spawning resets it to full | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| tool.medkit | medic health pack | throwing costs a quarter of g_medicChargeTime; drops a "Med Health" item that sinks away after about 31 s; teammates (not medics) picking it up give the medic 1 point every 4th pickup | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| tool.medic_regen | medic regeneration | medics carry a regen powerup: +3 health/s up to max, then +2/s up to 112% of max; others above max lose 1/s | game | done | `games/rtcw/server/rtcw_match.hpp` |
| tool.syringe | syringe revive | stabbing a dead teammate within 48 units respawns them where they lie at half their max health, keeping their weapons and ammo; 2 points; "You have been revived by %s!"; revive sound; 2.1 s locked getting up (fast with g_fastres) | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| tool.revive_invuln | spawn and revive protection | 3 s invulnerability on every MP spawn; revives get g_fastResMsec instead when g_fastres is 1 | game | done | `rtcw_match_ways_test` |
| tool.revive_push | revived player unstuck | a revived body overlapping others is pushed apart from them | game | done | `games/rtcw/server/rtcw_game_bodies.hpp` |
| tool.ammopack | lieutenant ammo pack | throwing costs a quarter of g_LTChargeTime; "Ammo Pack" item refills two-handed weapons and adds a grenade up to the class limit (LT/medic 1, soldier 4, engineer 8); 1 point every 3rd pickup by a teammate | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| tool.pliers_repair | engineer repairs MG42 | pliers on a destroyed misc_mg42 add 3 per hit up to 255 then restore it to 350 health; "You have repaired the MG42!"; 2 points | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| tool.dynamite_plant | dynamite planting | thrown dynamite lies unarmed; pliers arm it (+7 per hit to 255): "Arming dynamite...", then "Dynamite is now armed with a 30 second timer!"; 30 s fuse; armed in an objective field: "Dynamite planted near %s!" (or "objective #%d") and team voice sound; 5 points to the planter when it destroys the objective | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| tool.dynamite_defuse | dynamite defusing | an enemy engineer's pliers on armed dynamite (+3 per hit to 248): "Defusing dynamite..."; then "Axis engineer disarmed the Dynamite!" / "Allied engineer disarmed the Dynamite!", 5 points when it was at an objective | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| tool.dynamite_damage | dynamite power | 600 damage; only dynamite hurts func_explosive with the DYNOMITE flag; dynamite's "uses" are replaced by the engineer charge (g_engineerChargeTime) | game | done | 600 in the weapon table, and walls take all of it; `rtcw_game_breaks_test`, `rtcw_match_tools_test` |
| tool.artillery | lieutenant artillery with binoculars | with full charge, aiming at open sky-visible ground through binoculars calls fire: a spotter shell then 4 shells (400 splash, 400 radius) over about 9-15 s; team voice "firing"; aborts with voice "art_abort" when the spot is under a roof | game | done | `games/rtcw/server/rtcw_match_strikes.hpp` |
| tool.airstrike | smoke grenade airstrike | the LT smoke grenade marks a spot; after the flyby 10 bombs of 400 damage / 400 radius fall around it; voice "affirmative_omw" or "aborting" if the sky isn't open; spectator-thrown smoke does no damage when friendly fire is off | game | done | `games/rtcw/server/rtcw_match_strikes.hpp` |
| tool.smoke_kill | smoke canister damage | a smoke grenade does 140 damage to someone standing on it | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| tool.find_medic | dead view locks on nearest medic | while dead, the view turns toward the nearest visible teammate medic within 1024 units | game | done | the view of the dead; `rtcw_match_ways_test` |
| tool.mg42 | mounted MG42 | misc_mg42 in MP has 350 health (smoking when destroyed, repairable), 20 damage a bullet, 100 spread; activate to mount | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |

## Death, limbo and respawn waves


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| limbo.wounded | wounded (revivable) state | at 0 health a player lies dead but revivable; pressing jump sends them to limbo; a medic can revive until then | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |
| limbo.gib | gibbed goes to limbo | below -175 health (gibbed) the player goes to limbo at once; below -150 (but above gib) damage also forces limbo with a corpse | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |
| limbo.enter | entering limbo | leaves a corpse (body queue) and drops the carried items/weapon unless in a no-drop area, saves score data, follows a living teammate (or stays put), joins the team's deploy queue | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| limbo.follow | limbo spectating | a limbo player cycles only through living teammates; anyone following a player who enters limbo is moved on | game | done | `games/rtcw/server/rtcw_match.hpp` |
| limbo.wave | reinforcement waves | everyone in limbo on a team respawns together each time game time wraps a multiple of g_redlimbotime (Axis) or g_bluelimbotime (Allies), default every 30 s | game | done | `games/rtcw/server/rtcw_match.hpp` |
| limbo.forcerespawn | g_forcerespawn | in MP sends a dead player to limbo after that many seconds (0 off) | game | done | `games/rtcw/server/rtcw_match_harm.cpp` |
| limbo.maxlives | max lives | g_maxlives (or per-team g_axismaxlives/g_alliedmaxlives) gives each player that many lives; the count drops on each respawn; at 0 the player stays in limbo | game | done | `games/rtcw/server/rtcw_match.hpp`; a side's own count drops with each life as the common one does (the original only counts down with `g_maxlives` set) |
| limbo.maxlives_switch | no team switch to regain lives | out of lives: "You can't switch teams because you are out of lives." | game | done | `games/rtcw/server/rtcw_match.hpp` |
| limbo.enforce | g_enforcemaxlives | with max lives on, a player's GUID is remembered; reconnecting with no lives left is refused "Max Lives Enforcement Temp Ban"; list cleared each map; listmaxlivesip shows it | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| limbo.spawnpoint | spawn point choice | spawns at an active team_CTF_redspawn/bluespawn (first spawn uses ones flagged startactive/initial), nearest to the objective chosen in limbo (setspawnpt) | game | done | `games/rtcw/server/rtcw_match_spots.hpp` |
| limbo.kill | kill command in MP | only while playing, not in limbo or as spectator; suicide (MOD_SUICIDE), also frees a mounted MG42 | game | done | `games/rtcw/server/rtcw_match.hpp` |

## Scoring


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| score.frag | enemy kill | +1 | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |
| score.teamkill | teammate kill | -3 | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |
| score.suicide | suicide or world death | -1 | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |
| score.capture | objective captured | +15 to the carrier who delivers it (and team script trigger) | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.steal | objective stolen | +10 for taking the enemy objective | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.secure | objective secured | +10 for returning your team's dropped objective | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.carrier_frag | carrier killed | +10 for killing the enemy objective carrier | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.flag_defense | objective defense | +5 for a kill near your objective | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.cp_capture | checkpoint taken | +3 taking a free checkpoint, +5 taking an enemy-held one | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| score.sp_capture | spawn checkpoint taken | +1 free, +2 enemy-held | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| score.cp_protect | protecting a checkpoint | +3 (checkpoint) or +1 (spawn checkpoint) for a kill within 600 units | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| score.revive | medic revive | +2 | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| score.repair | engineer repairs MG42 | +2 | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| score.dynamite_plant | dynamite destroys objective | +5 to the planter | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| score.dynamite_defuse | dynamite defused at objective | +5 | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| score.objective_field | trigger_objective_info score | blowing up an objective inside the field adds its "score" (mp_sub's "the Axis Submarine" is forced to 15) | game | done | `games/rtcw/server/rtcw_match_grounds.hpp` |
| score.flagonly | trigger_flagonly score | delivering the objective into the field adds its "score" (default 20) | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| score.health_ammo | packs picked up by teammates | +1 per 4th health-pack pickup (medic) or per 3rd ammo-pack pickup (LT) | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| score.target_score | target_score | adds its count to the activator | game | done | `rtcw_match_ways_test` |
| score.headshot_ratio | g_showHeadshotRatio | prints the server's headshot ratio for debugging | game | missing | rank 3:  |

## Game cvars (MP qagame and botai)

Flags in the "thing" column: SI serverinfo, L latch, A archive, R read-only, C cheat, SY systeminfo, U userinfo, WI wolfinfo, T temp, NR norestart, I init. "announce" = a change is broadcast as "Server: <name> changed to <value>". Bot library and botai settings that Quake III Arena's module also has are layer `engine`.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| cvar.sv_cheats | sv_cheats "" (game reads) | the game reads the engine's cheat state to allow give, god, noclip and the rest | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cvar.gamename | gamename (SI R) | the game version string ("RTCW-MP" family) in serverinfo | game | done | games/rtcw/net/rtcw_serve |
| cvar.gamedate | gamedate (R) | build date of the game module | game | missing | rank 3:  |
| cvar.g_restarted | g_restarted "0" (R) | set while a warmup-ending map_restart runs so the warmup is not entered again | game | done | the match's stage outlives the restart instead of a setting (`RtcwRounds`); `rtcw_match_stage_test` |
| cvar.sv_mapname | sv_mapname "" (SI R) | current map name in serverinfo | game | done | `mapname` in the server's info carries it; `rtcw_match_dedicated_test` |
| cvar.g_gametype | g_gametype "5" (SI L) | game type 5-8, see Game types; out-of-range values reset to 5 | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_gameskill | g_gameskill "3" (SI L) | skill 1-4 shared with SP code; out of range resets to 3 with "g_gameskill %i is out of range, default to medium" | game | done | rank 3: unused by MP rules; `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.sv_screenshake | sv_screenshake "5" (A) | strength of the screen shake from big explosions | game | missing | rank 3:  |
| cvar.g_redlimbotime | g_redlimbotime "30000" (SI L) | Axis reinforcement wave period in ms | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_bluelimbotime | g_bluelimbotime "30000" (SI L) | Allied reinforcement wave period in ms | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_medicChargeTime | g_medicChargeTime "45000" (SI L) | medic charge bar full time in ms (a health pack costs a quarter) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_engineerChargeTime | g_engineerChargeTime "30000" (SI L) | engineer charge full time (dynamite needs a full bar) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_LTChargeTime | g_LTChargeTime "40000" (SI L) | lieutenant charge full time (ammo pack a quarter, artillery and smoke strike need a full bar) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_soldierChargeTime | g_soldierChargeTime "20000" (SI L) | soldier charge (gates the Panzerfaust refire) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.sv_maxclients | sv_maxclients "20" (SI L A) | player slots; the game's default is 20 (Q3 used 8) | game | done | the server core's own setting; its default is 8, not 20 |
| cvar.g_maxGameClients | g_maxGameClients "0" (SI L A) | cap on non-spectator players; extra joiners become spectators | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cvar.g_minGameClients | g_minGameClients "8" (SI) | players needed to leave waiting-for-players (with g_noTeamSwitching) | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.dmflags | dmflags "0" (A announce) | 8 no falling damage, 16 fixed fov, 32 no footsteps, 64 no weapon reload (no clips) | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.fraglimit | fraglimit "0" (A NR announce) | Q3 frag limit; ignored in Wolf types | game | missing | rank 3:  |
| cvar.timelimit | timelimit "0" (SI A NR announce) | round time in minutes; maps' scripts set it per round | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.capturelimit | capturelimit "8" (A NR announce) | CTF only; dead in MP | game | missing | rank 3:  |
| cvar.g_synchronousClients | g_synchronousClients "0" (SY) | clients' commands run in the server frame (debug/recording) | game | missing | rank 3:  |
| cvar.g_friendlyFire | g_friendlyFire "1" (SI A announce) | teammates can hurt each other (default on in MP) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_teamForceBalance | g_teamForceBalance "0" (A) | refuses joins that unbalance the teams | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_warmup | g_warmup "20" (A announce) | warmup countdown seconds (minimum 5) | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_doWarmup | g_doWarmup "0" (announce) | Q3 warmup switch, unused by the Wolf state machine | game | missing | rank 3:  |
| cvar.g_warmupLatch | g_warmupLatch "1" | registered, unused | game | missing | rank 3:  |
| cvar.g_nextTimeLimit | g_nextTimeLimit "0" (WI) | stopwatch: round 2's time limit | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| cvar.g_currentRound | g_currentRound "0" (WI) | stopwatch round 0 or 1 | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| cvar.g_altStopwatchMode | g_altStopwatchMode "0" (A announce) | swap sides at every restart instead of only in round 2 | game | done | `rtcw_match_ways_test` |
| cvar.gamestate | gamestate "-1" (WI R) | the match state, see Match states | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| cvar.g_noTeamSwitching | g_noTeamSwitching "0" (A announce) | tournament mode: no team changes while playing ("You cannot switch during a match, please wait until the round ends."), waiting-for-players and start_match | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_showHeadshotRatio | g_showHeadshotRatio "0" | prints "Headshot Ratio = ..." every frame when on | game | missing | rank 3:  |
| cvar.g_userTimeLimit | g_userTimeLimit "0" | admin override of the script's round time (minutes) | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_userAlliedRespawnTime | g_userAlliedRespawnTime "0" | admin override (seconds) of the script's Allied wave time | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_userAxisRespawnTime | g_userAxisRespawnTime "0" | admin override (seconds) of the script's Axis wave time | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_swapteams | g_swapteams "0" (R) | set by swap_teams; makes the next restart swap every player | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| cvar.g_log | g_log "" (A) | log file name; empty prints "Not logging to disk." | game | done | `games/rtcw/net/rtcw_match_dedicated.cpp` (g_log, g_logSync); `rtcw_match_dedicated_test` |
| cvar.g_logSync | g_logSync "0" (A) | flush the log on every write | game | missing | rank 3:  |
| cvar.g_password | g_password "" (U) | join password; also sets g_needpass; wrong one refused "Invalid password" ("none" counts as empty) | game | done | `games/rtcw/server/rtcw_match_gate.hpp`; the server's own password setting sets it |
| cvar.g_needpass | g_needpass (set by game) | 1 when a password is set, for browsers | game | done | games/rtcw/net/rtcw_serve |
| cvar.g_banIPs | g_banIPs "" (A) | space-separated banned address masks kept by addip/removeip | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| cvar.g_filterBan | g_filterBan "1" (A) | 1 the ban list bans; 0 it is an allow list; refusal "You are banned from this server." | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| cvar.dedicated | dedicated "0" (game reads) | on a dedicated server chat and voice are echoed and console text is broadcast as "server:" | game | done | `keeps_talk` and the console's `say`; `rtcw_match_dedicated_test`, `rtcw_match_talk_test` |
| cvar.g_speed | g_speed "320" (announce) | player run speed | game | done | `rtcw_match_ways_test` |
| cvar.g_gravity | g_gravity "800" (announce) | gravity; worldspawn "gravity" key sets it | game | done | `rtcw_match_ways_test` |
| cvar.g_knockback | g_knockback "1000" (announce) | knockback scale | game | done | `rtcw_match_ways_test` |
| cvar.g_quadfactor | g_quadfactor "3" (announce) | quad damage multiplier, Q3 leftover | game | missing | rank 3:  |
| cvar.g_weaponrespawn | g_weaponrespawn "5" (announce) | seconds for a placed weapon to come back | game | missing | rank 3:  |
| cvar.g_weaponTeamRespawn | g_weaponTeamRespawn "30" (announce) | weapon respawn in team games | game | missing | rank 3:  |
| cvar.g_forcerespawn | g_forcerespawn "0" (announce) | seconds before a dead player is forced into limbo | game | done | `games/rtcw/server/rtcw_match_settings.cpp` |
| cvar.g_inactivity | g_inactivity "0" (announce) | seconds of no input before an idle kick | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| cvar.g_debugMove | g_debugMove "0" | movement debug level | game | missing | rank 3:  |
| cvar.g_debugDamage | g_debugDamage "0" (C) | prints damage dealt | game | missing | rank 3:  |
| cvar.g_debugAlloc | g_debugAlloc "0" | prints game memory allocations | game | missing | rank 3:  |
| cvar.g_debugBullets | g_debugBullets "0" (C) | draws bullet traces | game | missing | rank 3:  |
| cvar.g_motd | g_motd "" (A) | message of the day sent in CS_MOTD | game | done | `games/rtcw/server/rtcw_match_stage.cpp` |
| cvar.g_podiumDist | g_podiumDist "80" | Q3 podium leftover | game | missing | rank 3:  |
| cvar.g_podiumDrop | g_podiumDrop "70" | Q3 podium leftover | game | missing | rank 3:  |
| cvar.g_voteFlags | g_voteFlags "255" (A SI) | which votes are allowed: 1 map_restart, 2 reset_match, 4 start_match, 8 nextmap, 16 swap_teams, 32 g_gametype, 64 kick/clientkick, 128 map; 0 disables voting | game | done | rank 1: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_listEntity | g_listEntity "0" | set to 1 to print every entity slot's classname once | game | missing | rank 3:  |
| cvar.g_complaintlimit | g_complaintlimit "3" (A announce) | team-kill complaints before the killer is kicked ("kicked after too many complaints.") | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_maxlives | g_maxlives "0" (A L SI announce) | lives per player per round (0 unlimited) | game | done | rank 2: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_voiceChatsAllowed | g_voiceChatsAllowed "4" (A) | voice chats per ~30 s before "Spam Protection: VoiceChat ignored"; 0 forbids voice chats | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cvar.g_alliedmaxlives | g_alliedmaxlives "0" (L SI announce) | Allied lives per player | game | done | `games/rtcw/server/rtcw_match_settings.cpp` |
| cvar.g_axismaxlives | g_axismaxlives "0" (L SI announce) | Axis lives per player | game | done | `games/rtcw/server/rtcw_match_settings.cpp` |
| cvar.g_fastres | g_fastres "0" (A announce) | fast revive: no get-up lock, shorter protection | game | done | `rtcw_match_ways_test` |
| cvar.g_fastResMsec | g_fastResMsec "1000" (A announce) | protection after a fast revive, ms | game | done | `rtcw_match_ways_test` |
| cvar.g_knifeonly | g_knifeonly "0" (announce) | knife-only spawn loadouts, no MG42s | game | done | rank 3: `games/rtcw/server/rtcw_match_settings.hpp` |
| cvar.g_enforcemaxlives | g_enforcemaxlives "1" (A announce) | temp-ban reconnects that would regain lives | game | done | `games/rtcw/server/rtcw_match_settings.cpp` |
| cvar.g_enableBreath | g_enableBreath "1" (SI announce) | cold-breath puffs on players (cgame reads it) | game | done | games/rtcw/server/rtcw_match_settings; the client reads it |
| cvar.g_testPain | g_testPain "0" (C) | AI pain debug (SP code) | game | missing | rank 3:  |
| cvar.g_missionStats | g_missionStats "0" (R) | SP mission end stats; unused in MP | game | missing | rank 3:  |
| cvar.developer | developer "0" (T) | developer prints | game | missing | rank 3:  |
| cvar.g_rankings | g_rankings "0" | Q3 rankings leftover, unused | game | missing | rank 3:  |
| cvar.g_userAim | g_userAim "1" (C) | SP aim spread table switch; MP ignores it | game | missing | rank 3:  |
| cvar.g_smoothClients | g_smoothClients "1" | extrapolate other players for smoother movement | game | done | others sent with their speed and glided by the client; `rtcw_match_log_test` |
| cvar.pmove_fixed | pmove_fixed "0" (SY) | fixed-step player movement | game | done | `rtcw_match_ways_test` |
| cvar.pmove_msec | pmove_msec "8" (SY) | the fixed step in ms | game | done | `rtcw_match_ways_test` |
| cvar.g_mg42arc | g_mg42arc "0" (T) | MG42 arc debug | game | missing | rank 3:  |
| cvar.g_footstepAudibleRange | g_footstepAudibleRange "256" (C) | how far AI hear footsteps (SP code) | game | missing | rank 3:  |
| cvar.g_scriptName | g_scriptName "" (R) | overrides which .script file loads (default maps/<mapname>.script) | game | missing | rank 3:  |
| cvar.ai_scriptName | ai_scriptName "" (R) | AI script override (SP code) | game | missing | rank 3:  |
| cvar.mod_url | mod_url "" (SI R) | URL of the mod's site | game | missing | rank 3:  |
| cvar.URL | URL "" (SI A) | the server's web page | game | done | `games/rtcw/server/rtcw_match_settings.cpp`; tests/rtcw_match_settings_test.cpp |
| cvar.g_antilag | g_antilag "0" (SI A) | lag compensation: hits are traced against players moved back to where the shooter saw them | game | done | `games/rtcw/server/rtcw_match_past`: what the match hands `genres/shooter/antilag.hpp`; `sv_antilag` is another name for it; `rtcw_match_ways_test` |
| cvar.g_dbgRevive | g_dbgRevive "0" | revive unstick debug prints | game | missing | rank 3:  |
| cvar.g_scriptDebug | g_scriptDebug "0" | prints each entity script action as it runs | game | done | each step as it runs, on the server console; `rtcw_match_log_test` |
| cvar.g_arenasFile | g_arenasFile "" (I R) | arena list override for bots | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_bot_fill.cpp) |
| cvar.g_botsFile | g_botsFile "" (I R) | bot list override | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_server_settings.cpp) |
| cvar.bot_enable | bot_enable (game reads) | when 1 the game sets up the bot AI and botlib at map start | engine | done | `kits/gen3/bot_server.hpp`: no bot is let in from the next map on; tests/rtcw_match_dedicated_test.cpp |
| cvar.bot_minplayers | bot_minplayers "0" (SI) | fill teams with bots up to this many players | engine | done | games/rtcw/net/rtcw_match_dedicated, games/rtcw/net/rtcw_match_roster |
| cvar.g_spSkill | g_spSkill (game reads) | default bot skill for addbot | engine | done | games/rtcw/net/rtcw_match_dedicated, games/rtcw/net/rtcw_match_roster |
| cvar.bot_thinktime | bot_thinktime "100" | ms between bot AI thinks | engine | done | `kits/gen3/bot_server.hpp`, 50 by default; `rtcw_match_bots.cpp`; tests/rtcw_match_dedicated_test.cpp |
| cvar.memorydump | memorydump "0" | set to dump botlib memory use | engine | missing | rank 3:  |
| cvar.bot_rocketjump | bot_rocketjump "1" | bots may rocket jump | engine | not-taken | our design: Wolfenstein's bots are ours, and do not blast jump |
| cvar.bot_grapple | bot_grapple "0" | bots may use the grapple | engine | not-taken | our design: Wolfenstein's bots are ours, and throw no hook |
| cvar.bot_fastchat | bot_fastchat "0" | bots chat without the reply delay | engine | not-taken | our design: Wolfenstein's bots are ours, and never chat |
| cvar.bot_nochat | bot_nochat "0" | bots never chat | engine | not-taken | our design: Wolfenstein's bots are ours, and never chat |
| cvar.bot_testrchat | bot_testrchat "0" | test all reply chats | engine | not-taken | our design, as on the server's side of this ledger: a developer-only switch for the original's internals |
| cvar.bot_testichat | bot_testichat (read) | test the bot's initial chat | engine | not-taken | our design, as on the server's side of this ledger: a developer-only switch for the original's internals |
| cvar.bot_developer | bot_developer (read) | botlib developer prints, passed to the library | engine | not-taken | our design, as on the server's side of this ledger: a developer-only switch for the original's internals |
| cvar.bot_reloadcharacters | bot_reloadcharacters (read) | reload bot character files each time | engine | not-taken | our design: Wolfenstein's bots are ours, and read no character files |
| cvar.max_aaslinks | max_aaslinks (read) | botlib area link budget | engine | missing | rank 3:  |
| cvar.max_levelitems | max_levelitems (read) | botlib level item budget | engine | missing | rank 3: kits/gen3/mod_bots_world.cpp has the name |
| cvar.autolaunchbspc | autolaunchbspc (read) | botlib launches the area compiler when a map lacks its .aas | engine | missing | rank 3:  |
| cvar.forceclustering | forceclustering (read) | botlib rebuilds area clusters | engine | missing | rank 3:  |
| cvar.forcereachability | forcereachability (read) | botlib rebuilds reachabilities | engine | missing | rank 3:  |
| cvar.forcewrite | forcewrite (read) | botlib writes the .aas after rebuilding | engine | missing | rank 3:  |
| cvar.nooptimize | nooptimize (read) | botlib skips area optimisation | engine | missing | rank 3:  |
| cvar.framereachability | framereachability (read) | botlib reachabilities computed per frame | engine | missing | rank 3:  |
| cvar.aicast_debug | aicast_debug "0" | AI cast debug (SP code; casts never spawn in MP) | game | missing | rank 3:  |
| cvar.aicast_debugname | aicast_debugname "" | AI cast debug by name (SP code) | game | missing | rank 3:  |
| cvar.aicast_scripts | aicast_scripts "1" | AI scripts on (SP code) | game | missing | rank 3:  |
| cvar.aicast_thinktime | aicast_thinktime "50" | AI think ms (SP code) | game | missing | rank 3:  |
| cvar.aicast_maxthink | aicast_maxthink "12" | AI thinks per frame (SP code) | game | missing | rank 3:  |
| cvar.aicast_disable | aicast_disable "0" (C) | stop AI (SP code) | game | missing | rank 3:  |

## Client commands (typed by a player; the server game answers)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| cmd.say | say <text> | chat to all (green); logged "say:"; spectators reach only spectators in Wolf types | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.say_team | say_team <text> | team chat (cyan) with the sender's location "(name) (location): "; logged "sayteam:" | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.say_limbo | MP: say_limbo <text> | chat from the limbo panel, sent as "lchat"; logged "say_limbo:" | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.vsay | MP: vsay <id> | voice chat to all: plays the named voice line with text; throttled by g_voiceChatsAllowed | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.vsay_team | MP: vsay_team <id> | voice chat to the team | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.tell | tell <clientnum> <text> | private message (magenta) "[name]: " (with location to a teammate), echoed to the sender; logged "tell:" | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.score | score | asks for the scoreboard | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| cmd.team | team <r or b or s or red or blue or spectator or follow1 or follow2 or scoreboard> [class weapon pistol grenade skin] | join a team and latch class (0-3), weapon, grenade and skin numbers; no argument prints "Red team"/"Blue team"/"Free team"/"Spectator team"; allowed during intermission | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.give | give <all or health or weapons or holdable or ammo or allammo N or armor or keys or item name> [N] | cheat: weapons gives every MP weapon, ammo 9999 each (or N to the current), armor does nothing in MP | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.god | god | cheat toggle; prints "godmode ON"/"godmode OFF" | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.nofatigue | nofatigue | cheat toggle: stamina never drains; "nofatigue ON"/"nofatigue OFF" | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.notarget | notarget | cheat toggle; "notarget ON"/"notarget OFF" | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.noclip | noclip | cheat toggle; "noclip ON"/"noclip OFF" | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.kill | kill | suicide (only while playing, not in limbo) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.levelshot | levelshot | cheat; needs g_gametype 0 ("Must be in g_gametype 0 for levelshot"), so unusable in MP | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.follow | follow <name or num> | spectate a player (not a spectator or a limbo player); no argument stops following | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.follownext | follownext | follow the next player (limbo players only cycle living teammates) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.followprev | followprev | follow the previous player | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.where | where | prints your origin | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.callvote | callvote <what> [arg] | starts a vote, see Votes | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| cmd.vote | vote <yes or no> | casts a vote; while a complaint is pending it answers the complaint instead | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| cmd.gc | gc <clientnum> <order> | sends a canned order as a tell: 0 "hold your position", 1 "hold this position", 2 "come here", 3 "cover me", 4 "guard location", 5 "search and destroy", 6 "report" | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| cmd.setviewpos | setviewpos x y z yaw | cheat teleport; "usage: setviewpos x y z yaw" | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.entitycount | entitycount | cheat; prints entity count and AI kill counts | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| cmd.setspawnpt | MP: setspawnpt <n> | chooses which objective's spawn area to use (limbo map choice) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| cmd.unknown | unknown command reply | anything else prints "unknown cmd %s"; all but say/team/tell/score/team are ignored during intermission | game | done | `games/rtcw/server/rtcw_game_rules.hpp` |

## Server console commands (game module)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| svcmd.entitylist | entitylist | prints every entity with its type and classname | game | done | `games/rtcw/server/rtcw_match_gate.hpp`; kinds by number |
| svcmd.forceteam | forceteam <player> <team> | moves a player to a team | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| svcmd.game_memory | game_memory | prints game memory use | game | not-taken | there is no such pool of memory to tell of |
| svcmd.addbot | addbot <name> [skill 1-4] [team] [msec delay] | adds a bot ("Usage: Addbot <botname> [skill 1-4] [team] [msec delay]"; "Error: Bot '%s' not defined"; "Unable to add bot.  All player slots are in use.") | engine | done | games/rtcw/net/rtcw_match_roster: by name, skill, side and class |
| svcmd.addip | addip <mask> | adds an address mask to g_banIPs ("Usage:  addip <ip-mask>") | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| svcmd.removeip | removeip <mask> | removes a mask ("Removed." / "Didn't find %s.") | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| svcmd.listip | listip | prints g_banIPs | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| svcmd.listmaxlivesip | MP: listmaxlivesip | prints the max-lives GUID list | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| svcmd.start_match | MP: start_match | with g_noTeamSwitching and 2+ players, leaves waiting-for-players into warmup; "g_noTeamSwitching not activated.", "Not enough playing clients to start match.", "Match is already in progress." | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| svcmd.reset_match | MP: reset_match | restarts into warmup (or waiting with g_noTeamSwitching and too few players); stopwatch back to round 1 | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| svcmd.swap_teams | MP: swap_teams | restarts in warmup with every player swapped; refused "Match must be in progress to swap teams." | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| svcmd.say | say <text> (dedicated) | broadcasts "server: <text>" | game | done | `games/rtcw/net/rtcw_match_dedicated.cpp`: as a chat line |
| svcmd.fallthrough | other text (dedicated) | any unknown console line on a dedicated server is broadcast as "server: <line>" | game | not-taken | a mistyped line is answered at the console, not told to the players |

## Votes and complaints


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| vote.map_restart | callvote map_restart [arg] | restart the map (flag 1) | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.reset_match | callvote reset_match | flag 2 | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.start_match | callvote start_match | flag 4 | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.nextmap | callvote nextmap | runs "vstr nextmap" (flag 8); refused "nextmap not set." | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.swap_teams | callvote swap_teams | flag 16 | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.g_gametype | callvote g_gametype <5-8> | flag 32; shown with the game type's name; others "Invalid gametype." | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.kick | callvote kick <name> | flag 64; name matched with colours removed, becomes clientkick; else "Client not on server." | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.clientkick | callvote clientkick <num> | flag 64 | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.map | callvote map <name> | flag 128; keeps the nextmap rotation | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.refusals | vote refusals | "Voting not enabled on this server.", "A vote is already in progress.", "You have called the maximum number of votes." (3 per player), "Not allowed to call a vote as spectator.", "Invalid vote string." (also for ';'), "Voting for %s disabled on this server" | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.help | vote list text | invalid vote prints "Vote commands are: map_restart, nextmap, start_match, swap_teams, reset_match, map <mapname>, g_gametype <n>, kick <player>, clientkick <clientnum>" | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.called | vote start | "%s called a vote."; the caller votes yes; CS_VOTE_TIME/STRING/YES/NO config strings | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.cast | vote cast | "Vote cast.", "No vote in progress.", "Vote already cast.", "Not allowed to vote as spectator." | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.result | vote result | passes with more than half the voting clients ("Vote passed.", runs 3 s later); fails at half no or after 30 s ("Vote failed.") | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| vote.testids | hidden vote words | three scrambled hidden vote words broadcast test events (EV_TESTID1/2, EV_ENDTEST) when passed | game | missing | rank 3: easter egg |
| complaint.offer | team-kill complaint | a player team-killed is offered a complaint (vote yes/no); answers "complaint -1/-2/-3" go back to the client | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| complaint.file | complaint filed | the killer is told "Warning: Complaint filed against you. (%d until kicked)" | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| complaint.kick | complaint kick | at g_complaintlimit complaints the killer is dropped "kicked after too many complaints." (not the local host) | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |

## MP item list (bg_itemlist as MP builds it)

Every map entity whose classname is an item spawns that item; IT_TEAM items spawn only in CTF and Wolf types. Items marked MP: are not in SP's list. SP-only items not in the MP list: holdable_15, item_armor_body_hang, item_health_breadandmeat, item_health_wall_box, key_key7, weapon_akimbo, weapon_bar, weapon_bar2, weapon_cross, weapon_fg42, weapon_fg42scope, weapon_gauntlet, weapon_monster_attack1-3, weapon_proxlauncher, weapon_rocketlauncher, weapon_silencer, weapon_snooperrifle, weapon_speargun, weapon_speargun_co2, weapon_tesla, weapon_venom_shotgun (a map placing them gets "doesn't have a spawn function").


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| item.item_clipboard | item_clipboard | SP clipboard; no MP use | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_treasure | item_treasure "Treasure Item" | SP treasure; no MP use | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_health_small | item_health_small "Small Health" | health 5; heals 5 at skill 3; may go to twice max health | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_health | item_health "Med Health" | health 25; the medic's thrown pack ("Med Health"); heals 20 at the MP default skill 3; sinks after about 31 s when thrown | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_health_large | item_health_large "Large Health" | health 50; heals 50 at skill 3 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_health_turkey | item_health_turkey "Hot Meal" | health 15; heals 50 at skill 3; multi-stage plate | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_health_wall | item_health_wall "Health" | health 25; heals 25 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_stamina_stein | item_stamina_stein "Stamina" | powerup 25; stamina powerup (no fatigue for a while) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_stamina_brandy | item_stamina_brandy "Stamina" | powerup 25; stamina powerup | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_armor_body | item_armor_body "Flak Jacket" | armor 75; armor; MP gives no armor by command but the item still adds armor if a map places it | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.item_armor_head | item_armor_head "Armored Helmet" | armor 25; armor helmet | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_knife | weapon_knife "Knife" | weapon knife; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_knife2 | weapon_knife2 "Other Knife" | weapon knife2; not an MP weapon (give weapons skips it); second knife slot, unused by classes | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_luger | weapon_luger "Luger" | weapon luger; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_mauserRifle | weapon_mauserRifle "Mauser Rifle" | weapon mauser; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_thompson | weapon_thompson "Thompson" | weapon thompson; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_sten | weapon_sten "Sten" | weapon sten; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_colt | weapon_colt "Colt" | weapon colt; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_mp40 | weapon_mp40 "MP40" | weapon mp40; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_panzerfaust | weapon_panzerfaust "Panzerfaust" | weapon panzerfaust; carried by a class in MP; soldier only; MP world model multi_pf.md3 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_grenadelauncher | weapon_grenadelauncher "Grenade" | weapon grenade_launcher; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_grenadepineapple | weapon_grenadepineapple "Pineapple" | weapon grenade_pineapple; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_grenadesmoke | weapon_grenadesmoke "smokeGrenade" | weapon smoke_grenade; carried by a class in MP; the lieutenant's smoke canister that marks an airstrike | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_smoketrail | MP: weapon_smoketrail "smokeTrail" | weapon smoketrail; carried by a class in MP; internal smoke-trail weapon for the airstrike plane effect | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_medic_heal | weapon_medic_heal "medicheal" | weapon medkit; carried by a class in MP; the medic's health-pack tool (medkit slot) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_dynamite | weapon_dynamite "Dynamite Weapon" | weapon dynamite; carried by a class in MP; the engineer's dynamite | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_dynamite2 | weapon_dynamite2 "Dynamite Weapon" | weapon dynamite2; not an MP weapon (give weapons skips it); second dynamite slot, unused by classes | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_venom | weapon_venom "Venom" | weapon venom; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_flamethrower | weapon_flamethrower "Flamethrower" | weapon flamethrower; carried by a class in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_sniperScope | weapon_sniperScope "Sniper Scope" | weapon sniperrifle; carried by a class in MP; scoped Mauser (soldier with weapon 6 gets Mauser plus scope) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_mortar | weapon_mortar "nopickup(WP_MORTAR)" | weapon mortar; not an MP weapon (give weapons skips it); no pickup; mortar unused in MP | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_class_special | weapon_class_special "Special" | weapon pliers; carried by a class in MP; the engineer's pliers (arm/defuse/repair) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_arty | MP: weapon_arty "Artillery" | weapon arty; carried by a class in MP; the lieutenant's artillery call (binocular target) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_medic_syringe | MP: weapon_medic_syringe "Syringe" | weapon medic_syringe; carried by a class in MP; the medic's revive syringe (10 per life) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_magicammo | MP: weapon_magicammo "Ammo Pack" | weapon ammo; carried by a class in MP; the lieutenant's thrown ammo pack; tops up two-handed weapons and grenades by class | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.weapon_binoculars | MP: weapon_binoculars "Binoculars" | weapon binoculars; not an MP weapon (give weapons skips it); binoculars weapon slot (lieutenants also get the binocular key item) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_9mm_small | ammo_9mm_small "9mm Rounds" | ammo for luger, 30 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_9mm | ammo_9mm "9mm" | ammo for luger, 60 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_9mm_large | ammo_9mm_large "9mm Box" | ammo for luger, 100 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_45cal_small | ammo_45cal_small ".45cal Rounds" | ammo for colt, 20 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_45cal | ammo_45cal ".45cal" | ammo for colt, 60 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_45cal_large | ammo_45cal_large ".45cal Box" | ammo for colt, 100 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_792mm_small | ammo_792mm_small "7.92mm Rounds" | ammo for mauser, 50 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_792mm | ammo_792mm "7.92mm" | ammo for mauser, 10 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_792mm_large | ammo_792mm_large "7.92mm Box" | ammo for mauser, 50 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_30cal_small | ammo_30cal_small ".30cal Rounds" | ammo for garand, 50 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_30cal | ammo_30cal ".30cal" | ammo for garand, 50 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_30cal_large | ammo_30cal_large ".30cal Box" | ammo for garand, 50 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_127mm | ammo_127mm "12.7mm" | ammo for venom, 100 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_grenades | ammo_grenades "Grenades" | ammo for grenade_launcher, 5 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_grenades_american | ammo_grenades_american "Pineapples" | ammo for grenade_pineapple, 5 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_dynamite | ammo_dynamite "Dynamite" | ammo for dynamite, 1 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_cell | ammo_cell "Cell" | ammo for tesla, 500 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_fuel | ammo_fuel "Fuel" | ammo for flamethrower, 100 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_speargun | ammo_speargun "Speargun Bolts" | ammo for speargun, 10 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_speargun_co2 | ammo_speargun_co2 "C02 Speargun Bolts" | ammo for speargun_co2, 10 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_panzerfaust | ammo_panzerfaust "Panzerfaust Rockets" | ammo for panzerfaust, 5 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_rockets | ammo_rockets "Rockets" | ammo for rocket_launcher, 5 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_charges | ammo_charges "Charges" | ammo for cross, 2 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.ammo_monster_attack1 | ammo_monster_attack1 "MonsterAttack1" | ammo for monster_attack1, 60 rounds | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_medkit | holdable_medkit "Medkit" | holdable medkit (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_wine | holdable_wine "1921 Chateau Lafite" | holdable wine (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_skull | holdable_skull "Skull of Invulnerability" | holdable skull (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_p_water | holdable_p_water "Breather" | holdable water (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_p_elec | holdable_p_elec "Electric Protection" | holdable electric (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_p_fire | holdable_p_fire "Fire Protection" | holdable fire (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_stamina | holdable_stamina "Added Stamina" | holdable stamina (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_book1 | holdable_book1 "Venom Tech Manual" | holdable book1 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_book2 | holdable_book2 "Project Book" | holdable book2 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_book3 | holdable_book3 "Dr. Zemph's Journal" | holdable book3 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_11 | holdable_11 "11" | holdable 11 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_12 | holdable_12 "12" | holdable 12 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_13 | holdable_13 "13" | holdable 13 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.holdable_14 | holdable_14 "14" | holdable 14 (SP inventory item; no MP use) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.team_CTF_redflag | team_CTF_redflag "Objective" | team 0; the stealable "Objective" (documents, gold) carried as the red-flag powerup; dropped on death; return/steal/capture script triggers | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.team_CTF_blueflag | team_CTF_blueflag "Blue Flag" | team 0; Allied objective item carried as the blue-flag powerup | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_skull1 | key_skull1 "Crystal Skull" | key slot 1 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_chalice2 | key_chalice2 "Chalice" | key slot 2 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_eye3 | key_eye3 "Eye of Isis" | key slot 3 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_radio4 | key_radio4 "Field Radio" | key slot 4 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_satchelcharge5 | key_satchelcharge5 "Satchel Charge" | key slot 5 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_binocs | key_binocs "Binoculars" | binocular inventory key; binoculars as an inventory key; lieutenants spawn with it | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_goldbar | MP: key_goldbar "Gold Bars" | key slot 7; gold bars key (MP) | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key8 | key_key8 "Key 8" | key slot 8 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key9 | key_key9 "Key 9" | key slot 9 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key10 | key_key10 "Key 10" | key slot 10 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key11 | key_key11 "Key 11" | key slot 11 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key12 | key_key12 "Key 12" | key slot 12 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key13 | key_key13 "Key 13" | key slot 13 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key14 | key_key14 "Key 14" | key slot 14 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key15 | key_key15 "Key 15" | key slot 15 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |
| item.key_key16 | key_key16 "Key 16" | key slot 16 | game | done | `games/rtcw/defs/rtcw_mp_items.hpp` |

## Weapons as multiplayer plays them

Damage is per bullet or per blast (MP table; SP values in brackets). Spread is MP's aim cone (bigger is wider). Clip/reserve are the ammo table; who may carry is from the spawn loadout and pickup rules.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| wp.knife | Knife | all classes; 10 damage plus up to 4 random [SP 5]; 48-unit reach; from behind (facing the same way) 100 damage, the stealth kill | game | done | `games/rtcw/server/rtcw_match_arms.hpp` |
| wp.luger | Luger | Axis pistol, all classes; 18 damage [6]; 8 round clip, reserve up to 300 (spawn 24); reload 1.5 s; spread 600 | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.colt | Colt .45 | Allied pistol, all classes; 18 damage [8]; 8 round clip (spawn 24 reserve); spread 800 | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.mp40 | MP40 | Axis SMG (any Axis class; Allied soldier/LT may pick it): 14 damage [6]; 32 clip; reload 2.6 s; 100 ms between shots; spread 400; own ammo pool in MP | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.thompson | Thompson | Allied SMG: 18 damage [8]; 30 clip; reload 2.4 s; 120 ms; spread 600; own ammo pool in MP | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.sten | Sten | silenced SMG for soldier/LT (either team): 14 damage [10]; 32 clip; reload 3.1 s; 110 ms; overheats (heat 700, cool 300); spread 200; own ammo pool | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.mauser | Mauser rifle | soldier (weapon choice 6): 80 damage [20]; 10 clip, 10 reserve at spawn (max 50); 1.2 s between shots; spread 2000 unscoped | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.sniperrifle | Sniper scope (scoped Mauser) | soldier with the Mauser: 80 damage [55]; 1.7 s between shots; spread 700; view sways while zoomed; muzzle kick after the shot | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.panzerfaust | Panzerfaust | soldier: rocket 400 damage and 400 blast radius [100/120]; 4 rockets at spawn; 750 ms fire delay, 2 s between; soldier charge bar gates it; shakes the ground | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| wp.venom | Venom | soldier: rotary gun 20 damage [12]; 500 round belt; spins up 750 ms; 45 ms between shots; overheats (MP limit a quarter of SP's) | game | done | `games/rtcw/defs/rtcw_mp_shots.hpp` |
| wp.flamethrower | Flamethrower | soldier: 200 fuel; flame chunks collide on the server; range 2500 in MP (850 SP); does not work underwater; sets players burning | game | done | games/rtcw/server/rtcw_match_flames.cpp: the puffs, whom each finds and the burning; drawn in games/rtcw/client/rtcw_flames.cpp |
| wp.grenade_axis | Stielhandgranate (Axis grenade) | 250 damage, blast radius 250 [100/150]; cookable fuse, thrown or dropped on death if held; soldiers 4, engineers 8, medics/LT 1 | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| wp.grenade_allied | Pineapple grenade (Allied) | same numbers as the Axis grenade [80] | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| wp.dynamite | Dynamite | engineer: thrown "Dynamite is set, but NOT armed!"; unarmed sinks away after 15 s; armed fuse 30 s; 600 damage, radius 600; cannot be shot in MP | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| wp.pliers | Pliers | engineer: arm/disarm dynamite, repair MG42 (see Class tools) | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| wp.syringe | Syringe | medic: revive (10 per life, refunded on a miss) | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| wp.medkit | Medkit (health packs) | medic: throws "Med Health" packs on charge | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| wp.ammo | Ammo packs | lieutenant: throws "Ammo Pack" on charge | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| wp.binoculars | Binoculars | lieutenant: zoom view; artillery call target | game | done | `games/rtcw/server/rtcw_match_strikes.hpp` |
| wp.arty | Artillery call | lieutenant: binocular-aimed artillery (see Class tools) | game | done | `games/rtcw/server/rtcw_match_strikes.hpp` |
| wp.smoke | Smoke grenade (airstrike marker) | lieutenant: marks the airstrike spot; 140 damage if it lands on someone | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| wp.headshot | headshots | pistols, SMGs, Mauser and sniper hit the head for double damage, at least 50; first headshot knocks the helmet off; any hit over 190 gibs at once in MP | game | done | `games/rtcw/server/rtcw_match_harm.hpp` |

## Player movement: multiplayer differences (bg_pmove as MP runs it)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| move.speeds | run, sprint and crouch speed | g_speed 320 times the run scale 0.8; sprint 1.1; crouch 0.25 (set at every spawn) | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.sprint | stamina and sprint | sprint while moving and not crouched drains the stamina bar (max 20000) at 5000 per second in MP; it refills at 500 per second, 1000 per second above 5000 | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.sprint_powerup | stamina powerup | the no-fatigue powerup is spent first while sprinting and doubles recharge | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.jump_cost | jump costs stamina in MP | each jump takes 2500 stamina; a new jump is refused within 850 ms of the last | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.heavy_slow | heavy weapons slow you | holding the Venom or Panzerfaust halves speed; the flamethrower cuts it to 70% (only while held) | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.lean | leaning | lean left/right up to 28 units over 200 ms (back in 300 ms), stopped by walls; no strafing while leaned; not while firing or throwing dynamite; grenades can't be thrown leaning | game | done | `games/rtcw/defs/rtcw_move.hpp` |
| move.lock | locked while getting up | a revived player is frozen (2.1 s get-up) and limbo players can't move | game | done | `games/rtcw/server/rtcw_match.hpp` |
| move.limbo | limbo movement | a limbo player has no body; their view follows a teammate | game | done | `games/rtcw/server/rtcw_match.hpp` |
| move.pistol_semi | semi-automatic pistols | in MP the Luger and Colt refire as fast as the trigger is released and pressed (within 150 ms of the cycle) | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.panzer_charge | Panzerfaust needs a full bar | it won't fire until the soldier (or LT) charge time has passed since the last class use; after firing, Panzerfaust, smoke and dynamite switch away (no ammo event) | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.panzer_spinup | Panzerfaust spin-up | MP adds a spin-up sound and a 750 ms fire delay | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.zoom_fire | LT fires while zoomed | zoomed binoculars in MP make the fire button call artillery (500 ms delay) instead of being ignored | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.sniper_kick | rifle spread after a shot | the scoped rifle's aim spread jumps to full after each MP shot and centre-view is blocked for 1 s | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.dynamite_timer | dynamite in hand | the dynamite timer starts at 5 s minimum in MP (SP counts up from 0) | game | done | `games/rtcw/defs/rtcw_hands.hpp` |
| move.flame_range | flamethrower range | 2500 in MP, 850 in SP | game | done | games/rtcw/server/rtcw_match_flames.cpp |

## Spawn table: multiplayer-only and multiplayer-different entities

Only classnames that exist only in the MP game, or that the MP game spawns or runs differently from single player, are listed; every other classname of the MP spawn table (172 entries) behaves as in single player and belongs to the SP ledger.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| ent.team_CTF_redspawn | team_CTF_redspawn | Axis respawn point used after the first spawn; spawnflags INVULNERABLE and STARTACTIVE; faces its target; using it toggles it on and off (scripts move spawns forward) | game | done | `games/rtcw/server/rtcw_match_spots.hpp` |
| ent.team_CTF_bluespawn | team_CTF_bluespawn | Allied respawn point, as the Axis one | game | done | `games/rtcw/server/rtcw_match_spots.hpp` |
| ent.team_CTF_redplayer | team_CTF_redplayer | Axis initial spawn point for the round's first spawn; STARTDISABLED flag; toggled by use | game | done | `games/rtcw/server/rtcw_game_bodies.hpp` |
| ent.team_CTF_blueplayer | team_CTF_blueplayer | Allied initial spawn point, as the Axis one | game | done | `games/rtcw/server/rtcw_game_bodies.hpp` |
| ent.team_WOLF_objective | team_WOLF_objective | a spawn area a player can pick in the limbo menu; key "description" (default "WARNING: No objective description set"); its place and team go into the spawn-target config strings, at most 16 | game | done | `games/rtcw/server/rtcw_match_spots.hpp` |
| ent.team_WOLF_checkpoint | team_WOLF_checkpoint | a capturable flag on a pole; spawnflags SPAWNPOINT, CP_HOLD, AXIS_ONLY, ALLIED_ONLY; needs a scriptname (error otherwise); touching it swings it to your team with a sound ("noise", default door6_open); fires axis_capture/allied_capture; the spawnpoint kind toggles the spawns it targets | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| ent.info_player_checkpoint | info_player_checkpoint | MP-only spawn point owned by a checkpoint flag: active for whichever team holds it | game | not-taken | the reference only renames it: nothing reads it and no map has one |
| ent.trigger_objective_info | trigger_objective_info | a brush round an objective: spawnflags AXIS_OBJECTIVE, ALLIED_OBJECTIVE; key "track" (mandatory, error otherwise) is the name the HUD shows when you stand in it ("You are near ..."); key "score"; at most 16; puts an explosive indicator on the map when it guards a dynamite target | game | done | `games/rtcw/server/rtcw_match_grounds.hpp` |
| ent.trigger_flagonly | trigger_flagonly | a brush that fires only for a carrier of the enemy's objective; spawnflags RED_FLAG, BLUE_FLAG; key "score" (default 20) to the carrier; uses its targets and fires the script "death" | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| ent.trigger_concussive_dust | trigger_concussive_dust | MP-only brush that throws a concussion dust effect on clients when triggered | game | not-taken | it does nothing in the game |
| ent.script_multiplayer | script_multiplayer | the map's game-manager entity; must carry scriptname "game_manager" (error otherwise; only one); runs the map's MP script (spawn, timelimit_hit, objective events) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| ent.misc_mounted_gunner | misc_mounted_gunner | MP-only mounted gun with a gunner; fires gunner_start_attack, gunner_end_attack and gunner_death script events | game | missing | rank 3:  |
| ent.misc_mg42 | misc_mg42 | the mounted MG42: in MP health 350 by default (SP 100), damage 20 a bullet; when destroyed it smokes and can be repaired by an engineer instead of being gone | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| ent.func_explosive | func_explosive | in MP its spawnflags EXPLO and DYNOMITE make it breakable only by explosives or only by dynamite, and its death fires the objective's script and score | game | done | `games/rtcw/server/rtcw_game_breaks`; `rtcw_game_breaks_test` |
| ent.target_script_trigger | target_script_trigger | in the Wolf game types it also fires the named brush entity's script trigger | game | done | `rtcw_match_ways_test` |
| ent.info_player_intermission | info_player_intermission | MP adds spawnflags AXIS and ALLIED: the camera at the end of a round shows the winners' intermission spot | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| ent.info_player_deathmatch | info_player_deathmatch | MP spawnflags: initial, nobots, nohumans; used only for gametypes below the Wolf types | game | missing | rank 3:  |
| ent.ai_casts | ai_soldier, ai_american, ai_zombie, ai_warzombie, ai_femzombie, ai_undead, ai_venom, ai_loper, ai_sealoper, ai_boss_helga, ai_boss_heinrich, ai_eliteguard, ai_stimsoldier_dual, ai_stimsoldier_rocket, ai_stimsoldier_tesla, ai_supersoldier, ai_protosoldier, ai_rejectxcreature, ai_frogman, ai_blackguard, ai_partisan, ai_civilian, ai_chimp | in the spawn table but never create anything in MP (the cast creation refuses outside single player) | game | missing | rank 3: map compatibility only: an MP map that holds one spawns nothing |
| ent.ai_helpers | ai_marker, ai_effect, ai_trigger | freed at once in MP | game | missing | rank 3:  |
| ent.props_sparks | props_sparks | freed at once in MP (comment: too much network traffic) | game | done | left out of a match as it spawns (`games/rtcw/server/rtcw_spawn.cpp`) |
| ent.target_autosave | target_autosave | does nothing in MP (no saves) | game | missing | rank 3:  |
| ent.team_items | items with the team type (objective documents, red and blue flags) | spawned only in CTF and the Wolf game types | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| ent.item_respawn | item respawn times | MP items come back: keys 4 s, armor 25, team weapons 30, health 35, ammo 40, holdables 60, megahealth and powerups 120; SP items never respawn | game | done | `games/rtcw/server/rtcw_game_items.cpp` `back_after`; a weapon takes 5 s (30 s only in the unreachable team deathmatch) |
| ent.key.notteam | entity key "notteam" | 1 removes the entity in team games | game | done | `games/rtcw/server/rtcw_spawn.cpp`; `rtcw_spawn_test` |
| ent.key.notfree | entity key "notfree" | 1 removes the entity in free-for-all games | game | missing | rank 3:  |
| ent.key.notsingle | entity key "notsingle" | 1 removes the entity in single player (MP keeps it) | game | missing | rank 3:  |
| ent.unknown | unknown classname | prints "%s doesn't have a spawn function" and frees it | game | missing | rank 3:  |
| ent.SP-only | SP: info_notnull_big, misc_tagemitter | in the SP spawn table only; an MP map holding them gets the unknown-classname print | game | missing | rank 3:  |

## Entity script system as multiplayer uses it (map .script files)

The MP game reads the same per-entity script blocks as SP; listed are the words the MP game has, with MP-specific meaning, and the SP words it lacks. Every wm_ action that takes an objective number refuses numbers outside 1-6 and a missing argument with a fatal error naming the action.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| script.event.spawn | event spawn | runs when the entity (or the game manager) is spawned; on map_restart too | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.event.trigger | event trigger <name> | runs when something fires this entity's trigger by that name | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.event.pain | event pain <low> <high> | runs when the entity's health falls into the range | game | done | one number, passed on the way down; `rtcw_match_script_test` |
| script.event.death | event death | runs when the entity dies; in MP also when a func_explosive breaks and when a flag carrier touches a trigger_flagonly or an objective trigger fires | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.event.activate | event activate <name> | runs when a player uses the entity | game | done | the use key on a script_mover; `rtcw_match_script_test` |
| script.event.stopcam | event stopcam | runs when a camera started for a player ends | game | missing | rank 3:  |
| script.trig.timelimit_hit | trigger timelimit_hit (game_manager) | fired on the game manager when the round's time runs out, so the map decides the winner (usually the defenders) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.trig.axis_object_stolen | trigger axis_object_stolen | fired on the game manager when an Allied player picks up the Axis objective | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.trig.allied_object_stolen | trigger allied_object_stolen | fired when an Axis player picks up the Allied objective | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.trig.axis_object_returned | trigger axis_object_returned | fired when the Axis objective goes back (touched by an Axis player or timed out) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.trig.allied_object_returned | trigger allied_object_returned | fired when the Allied objective goes back | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.trig.axis_capture | trigger axis_capture (checkpoint) | fired on a checkpoint flag when the Axis take it | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| script.trig.allied_capture | trigger allied_capture (checkpoint) | fired on a checkpoint flag when the Allies take it | game | done | `games/rtcw/server/rtcw_match_flags.hpp` |
| script.trig.gunner | trigger gunner_start_attack, gunner_end_attack, gunner_death | the mounted gunner's documented triggers for its script | game | missing | rank 3:  |
| script.act.gotomarker | gotomarker | moves a script mover to a path marker (with speed, accel/deccel, wait, turntotarget) | game | done | `rtcw_match_script_test` |
| script.act.playsound | playsound | plays a sound on the entity (looping, volume) | game | done | `rtcw_match_script_test` |
| script.act.playanim | playanim | plays frames of a script model | game | missing | rank 3:  |
| script.act.wait | wait | holds the block for milliseconds (or "forever") | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.trigger | trigger <entity> <name> | fires a named trigger on another scripted entity ("global" for all) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.alertentity | alertentity | uses a targetnamed entity as if triggered | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.accum | accum | per-entity counters: set, inc, abort_if_less_than, abort_if_greater_than, abort_if_not_equal, abort_if_equal, bitset, bitreset, abort_if_bitset, abort_if_not_bitset, random | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.missionfailed | missionfailed | in MP kills the player named "player" if any and prints "Mission Failed..."; an SP leftover | game | missing | rank 3:  |
| script.act.missionsuccess | missionsuccess <level> | in MP prints "Mission Success!!!!"; an SP leftover | game | missing | rank 3:  |
| script.act.print | print <text> | prints a line to the server console (debug) | game | missing | rank 3:  |
| script.act.faceangles | faceangles | turns a script mover to angles over a time | game | done | `rtcw_match_script_test` |
| script.act.resetscript | resetscript | restarts the entity's current event block | game | done | `rtcw_campaign_scene_test` |
| script.act.attachtotag | attachtotag | attaches the entity to another entity's model tag | game | done | `rtcw_game_devices_test` |
| script.act.halt | halt | stops a script mover where it is | game | done | `rtcw_match_script_test` |
| script.act.stopsound | stopsound | stops the entity's looping sound | game | done | `rtcw_match_script_test` |
| script.act.entityscriptname | entityscriptname | switches to another entity's script name | game | missing | rank 3:  |
| script.act.aiscriptname | aiscriptname | names an AI cast script (inert in MP) | game | missing | rank 3:  |
| script.act.remove | MP: remove | frees the entity on the next frame | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_mapdescription | wm_mapdescription "<text>" | sets the long map description shown in the limbo menu | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_respawntime | wm_axis_respawntime / wm_allied_respawntime <seconds> | sets the Axis or Allied reinforcement wave (g_redlimbotime / g_bluelimbotime), unless the server forces g_userAxisRespawnTime / g_userAlliedRespawnTime | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_number_of_objectives | wm_number_of_objectives <n> | how many objectives the menu and scoreboard list (1-6) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_objective_desc | wm_objective_axis_desc / wm_objective_allied_desc <n> "<text>" | each side's long description of objective n | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_objective_short_desc | MP: wm_objective_short_axis_desc / wm_objective_short_allied_desc <n> "<text>" | each side's one-line text of objective n on the scoreboard | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_objective_image | MP: wm_objective_image <n> <shader> | the picture of objective n in the menu; MP: wm_overview_image <shader> sets the map overview picture | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_setwinner | wm_setwinner <team> | -1 none, 0 Axis, 1 Allies: who wins if the round ends now (ignored during intermission) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_set_objective_status | wm_set_objective_status <n> <status> | -1 neutral, 0 held by Axis, 1 held by Allies; shown on the scoreboard | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_set_defending_team | MP: wm_set_defending_team <team> | 0 Axis, 1 Allies: the defenders, for stopwatch and the time-out winner | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_announce | wm_announce "<text>" | centre-prints the text to every player (ignored during intermission) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_endround | wm_endround | ends the round now (log "Wolf EndRound.") with the winner set | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.act.wm_set_round_timelimit | wm_set_round_timelimit <minutes> | the round's timelimit; in stopwatch's second round the first round's time (g_nextTimeLimit) wins, and g_userTimeLimit overrides it | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| script.sp_only | SP: startcam, backupscript, restorescript, sethealth, mu_start, mu_play, mu_stop, mu_fade, mu_queue | SP actions the MP game does not know (startcam is commented out); an MP script using them stops with an unknown-action error | game | missing | rank 3: belongs to the SP ledger |

## Messages: prints, centre prints and log lines (MP game)

Text in square brackets [lof] and [lon] inside the original strings are translation markers (the client's translation table skips the part between them, such as a player's name); they are left out below. "cp" is a centre print, "print" a console/notify line.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| msg.join.axis | cp "%s joined the Axis team." | to everyone when a player joins the Axis | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.join.allies | cp "%s joined the Allied team." | to everyone when a player joins the Allies | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.join.spec | cp "%s joined the spectators." | to everyone when a player goes to spectate | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.join.battle | cp "%s joined the battle." | to everyone when a player joins a free team | game | missing | rank 3:  |
| msg.connected | print "%s connected" | to everyone on a new connection | game | not-taken | nobody sees it: the condition it is printed under cannot hold in this game |
| msg.entered | print "%s entered the game" | to everyone when a player is in | game | not-taken | nobody sees it: the condition it is printed under cannot hold in this game |
| msg.renamed | print "%s renamed to %s" | to everyone on a name change | game | done | `games/rtcw/server/rtcw_game_rules.hpp` |
| msg.banned | "You are banned from this server." | connection refused by the IP filter | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| msg.maxlives_ban | "Max Lives Enforcement Temp Ban" | connection refused to a player who left after using up their lives (g_enforcemaxlives) | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| msg.password | "Invalid password" | connection refused for g_password | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| msg.cheats | print "Cheats are not enabled on this server." | a cheat command without sv_cheats | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| msg.alive | print "You must be alive to use this command." | a command that needs a living player | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| msg.setviewpos | print "usage: setviewpos x y z yaw" | wrong arguments | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| msg.inactive | cp "Ten seconds until inactivity drop!" | g_inactivity warning | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| msg.cvar_change | print "Server: %s changed to %s" | to everyone when an announced server cvar changes | game | done | `games/rtcw/server/rtcw_match_settings.hpp` |
| msg.timelimit | print "Timelimit hit." | the round ends on time | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| msg.fraglimit | print "Red hit the fraglimit." / "Blue hit the fraglimit." / "%s hit the fraglimit." | Q3 leftovers for the non-Wolf types | game | missing | rank 3:  |
| msg.capturelimit | print "Red hit the capturelimit." / "Blue hit the capturelimit." | Q3 leftovers | game | missing | rank 3:  |
| msg.bad_gametype | print "Invalid gametype was specified, Restarting" | on a g_gametype outside the playable range: the map restarts as Wolf | game | done | games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp (type_for): the kind is settled before the map starts, so nothing restarts; our own words on the console |
| msg.gametype_range | "g_gametype %i is out of range, defaulting to GT_WOLF(5)" | server console at init | game | done | said on the console in our words; `rtcw_match_dedicated_test` |
| msg.flag.stolen | cp "Axis have stolen %s!" / "Allies have stolen %s!" | to everyone when an objective is picked up (named by the item's name) | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| msg.flag.returned_named | cp "Axis have returned %s!" / "Allies have returned %s!" | to everyone when a dropped objective is touched back | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| msg.flag.returned | cp "Axis have returned the objective!" / "Allies have returned the objective!" | to everyone when a dropped objective times out home | game | done | `games/rtcw/server/rtcw_match_items.hpp` |
| msg.flag.held | cp "Flag will be held in %i seconds!" | to the capturer of a checkpoint with a hold time | game | done | `rtcw_flag_used`; `rtcw_match_flags_test`; no shipped map uses it |
| msg.ctf | "%s got the %s flag!", "%s captured the %s flag!", "%s returned the %s flag!", "The %s flag has returned!", "%s fragged %s's flag carrier!", "%s defends ...", "%s gets an assist for fragging the %s flag carrier!", "Don't know what team the flag is on." | Q3 CTF prints kept in the MP code for g_gametype 4 | game | missing | rank 3: our q3 module has the Q3 ones |
| msg.revived | cp "You have been revived by %s!" | to a revived player | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| msg.mg42 | cp "You have repaired the MG42!" | to the engineer who repairs a gun | game | done | `games/rtcw/server/rtcw_match_mounted.hpp` |
| msg.dyn.arming | cp "Arming dynamite..." | to the engineer while arming | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| msg.dyn.armed | cp "Dynamite is now armed with a 30 second timer!" | to the engineer when armed | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| msg.dyn.defusing | cp "Defusing dynamite..." | to the engineer while defusing | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| msg.dyn.disarmed | cp "Axis engineer disarmed the Dynamite!" / "Allied engineer disarmed the Dynamite!" | to everyone when dynamite is defused | game | done | `games/rtcw/server/rtcw_match_tools.hpp` |
| msg.team.locked | cp "You cannot switch during a match, please wait until the round ends." | g_noTeamSwitching refuses a switch | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.team.full | cp "The Axis has too many players." / "The Allies have too many players." | team balance refuses a join (g_teamForceBalance) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.team.lives | cp "You can't switch teams because you are out of lives." | max lives | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.team.wait | cp "You must wait %i seconds before joining a new team." | team switch too soon (yellow) | game | done | `games/rtcw/server/rtcw_match.hpp` |
| msg.start_match | print "g_noTeamSwitching not activated." / "Not enough playing clients to start match." / "Match is already in progress." | answers to the start_match command | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| msg.swap | print "Match must be in progress to swap teams." | swap_teams refused | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| msg.team_print | print "Blue team" / "Red team" / "Free team" / "Spectator team" | answer to team with no argument | game | done | `games/rtcw/server/rtcw_match.cpp` |
| msg.vote.* | print "Voting not enabled on this server.", "A vote is already in progress.", "You have called the maximum number of votes.", "Not allowed to call a vote as spectator.", "Invalid vote string.", "Vote commands are: map_restart, nextmap, start_match, swap_teams, reset_match, map <mapname>, g_gametype <n>, kick <player>, clientkick <clientnum>", "Voting for %s disabled on this server", "Invalid gametype.", "nextmap not set.", "Client not on server.", "%s called a vote.", "No vote in progress.", "Vote already cast.", "Not allowed to vote as spectator.", "Vote cast.", "Vote passed.", "Vote failed." | the vote prints (see Votes) | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| msg.complaint | print "Warning: Complaint filed against you. (%d until kicked)" | to a team killer after a complaint | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| msg.voicespam | print "Spam Protection: VoiceChat ignored" | voice chat flood | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| msg.unknown_cmd | print "unknown cmd %s" | a client command the game does not know | game | done | `games/rtcw/server/rtcw_game_rules.hpp` |
| msg.levelshot | print "Must be in g_gametype 0 for levelshot" | levelshot refused | game | done | `games/rtcw/server/rtcw_game_cheats.hpp` |
| msg.svcmd | "Bad client slot: %i", "Client %i is not active", "User %s is not on the server", "Client %i is not connected", "Usage:  addip <ip-mask>", "Usage:  removeip <ip-mask>", "Removed.", "Didn't find %s.", "Bad filter address: %s", "IP filter list is full", "MaxLives GUID filter list is full" | server console command answers | game | done | `games/rtcw/server/rtcw_match_gate.hpp` |
| msg.server_say | print "server: %s" | the console's say | game | done | `games/rtcw/net/rtcw_match_dedicated.cpp`: as a chat line |
| msg.init | "------- Game Initialization -------", "gamename: %s", "gamedate: %s", "Not logging to disk.", "WARNING: Couldn't open logfile: %s", "%i items registered", "Gametype changed, clearing session data.", "==== ShutdownGame ====", "EnforceMaxLives-Cleared GUID List" | server console at start and end of a map | game | missing | rank 3:  |
| msg.headshots | "Headshot Ratio = %2.2f percent, made = %i, missed = %i" | server console at shutdown | game | missing | rank 3:  |
| msg.log | log lines InitGame:, ShutdownGame:, Warmup:, ClientConnect:, ClientBegin:, ClientDisconnect:, ClientUserinfoChanged:, Kill: (killer, victim, means), Item:, say:, sayteam:, say_limbo:, tell:, vtell:, Exit:, ExitLevel: executed, red:%i blue:%i, score: ... ping: ... client: ..., EnforceMaxLives-GUID: | the g_log file's lines | game | done | `games/rtcw/server/rtcw_match_log`: ways to die carry their right names (the reference's list slips past the 43rd); Warmup: belongs to the unreachable duel, vtell: to a word no command reaches; `rtcw_match_log_test` |
| msg.announce | cp from wm_announce, target_print | map-driven centre prints | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| msg.mapwarn | "%s doesn't have a spawn function", "func_train without a target at %s", "Train corner at %s without a target", "path_corner with no targetname at %s", "sniper_brush at %s without a target", "misc_spawner at loc %s has no spawnitem!", "trigger_multiple has random >= wait" and similar | map-error prints, shared with SP | game | missing | rank 3:  |

## Obituaries (the game sends the death and its cause; the client words it)

Lines read "<victim> <message> <killer><message2>" in the notify area; the wording below is MP's. In team games a kill of a teammate replaces the wording.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| obit.suicide | "committed suicide" | the kill command or a script suicide | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.falling | "fell to his death" | falling damage | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.crush | "was crushed" | a mover | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.water | "drowned" | drowning | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.slime | "died by toxic materials" | slime | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.trigger_hurt | "was killed" | a hurt brush | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.dynamite | "dynamited himself to pieces" | own dynamite | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.grenade | "dove on his own grenade" | own grenade | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.rocket | "vaporized himself" | own Panzerfaust | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.airstrike | "obliterated himself" | own airstrike or artillery | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.explosion | "died in his own explosion" | other own blasts | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.self.other | "killed himself" | any other self kill | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.knife | "was stabbed by" ... "'s knife" | knife | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.luger | "was killed by" ... "'s Luger 9mm" | Luger | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.colt | "was killed by" ... " 's .45ACP 1911" | Colt (note the space before the apostrophe, as shipped) | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp`; without the stray space |
| obit.mp40 | "was killed by" ... "'s MP40" | MP40 | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.thompson | "was killed by" ... "'s Thompson" | Thompson | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.sten | "was killed by" ... "'s Sten" | Sten | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.mauser | "was killed by" ... "'s Mauser" | Mauser | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.sniper | "was killed by" ... "'s sniper rifle" | scoped Mauser | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.dynamite | "was blasted by" ... "'s dynamite" | dynamite | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.panzer | "was blasted by" ... "'s Panzerfaust" | Panzerfaust | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.grenade | "was exploded by" ... "'s grenade" | either grenade | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.venom | "was ventilated by" ... "'s Venom" | Venom | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.flamer | "was cooked by" ... "'s flamethrower" | flamethrower | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.mg42 | "was perforated by" ... "'s crew-served MG42" | mounted MG42 | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.support | "was blasted by" ... "'s support fire" | airstrike or artillery | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.default | "was killed by" | any other weapon | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.teamkill | "WAS KILLED BY TEAMMATE" (red) | team games: a teammate's kill, whatever the weapon | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.mg_unknown | "%s was riddled by machinegun fire" | a machinegun kill with no known attacker | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.unknown | "%s died." | anything else with no attacker | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.cp.you_killed | cp "You killed %s" / "You killed TEAMMATE %s" (red) | centre print to the killer in team games | game | done | `games/rtcw/hud/rtcw_match_deaths.hpp` |
| obit.cp.place | cp "You killed %s" plus "%s place with %i" | centre print to the killer in non-team games (Q3 leftover) | game | missing | rank 3:  |

## Server commands the MP game sends to clients


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| svc.cp | cp "<text>" [seconds] | centre print (wm_announce passes 2) | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| svc.print | print "<text>" | console and notify line | game | done | `games/rtcw/server/rtcw_game_rules.hpp` |
| svc.chat | chat "<name: text>" <localize> | public chat; the trailing number says whether the client translates it | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| svc.tchat | tchat "<name: text>" <localize> | team chat | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| svc.lchat | MP: lchat "<name: text>" | limbo chat, shown in the limbo menu (say_limbo) | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| svc.vchat | MP: vchat / vtchat / vtell <id> | voice chats to all, the team, or one player: the client plays the line and shows its text | game | done | `games/rtcw/server/rtcw_match_talk.hpp` |
| svc.scores | scores <n> <red> <blue> then per player | the scoreboard (MP adds each player's class, lives and respawn) | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| svc.tinfo | tinfo | team overlay: each teammate's place, health, weapon | game | done | `games/rtcw/server/rtcw_match_where.hpp` |
| svc.complaint | MP: complaint <client> / -1 / -2 / -3 / -4 | asks a team-killed player whether to file a complaint (client number), or tells the outcome: filed, not filed, kicked, no complaint allowed | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| svc.clientLevelShot | clientLevelShot | levelshot command support | game | missing | rank 3:  |
| svc.startCam | startCam <camera> | starts a spline camera on a client | game | missing | rank 3:  |
| svc.mvspd | mvspd | music/voice speed hint from scripts | game | missing | rank 3:  |
| svc.shake | MP: shake | screen shake from an explosion near the player | game | done | `games/rtcw/server/rtcw_match_missiles.hpp` |
| svc.loaddeferred | loaddeferred | load deferred player models after a bot joins | game | missing | rank 3:  |
| svc.cs | config strings (see the next table) | the MP game's shared state to clients | game | done | `rtcw_set_text` and the rows below; the strings still open have their own rows |
| svc.translate | [lof]/[lon] markers in sent text | the client translates the text between markers and leaves the rest | game | done | `rtcw_match_talk_test` |

## Multiplayer config strings


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cs.warmup | warmup (5) | server time the match starts when warmup ends | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| cs.vote | vote time, string, yes, no (8-11) | the running vote for the HUD | game | done | `games/rtcw/server/rtcw_match_votes.hpp` |
| cs.levelstart | level start time (13) | the round clock | game | done | `kRtcwTextLevelStart`; `rtcw_match_stage_test` |
| cs.intermission | intermission (14) | set when the round's end screen is about to show | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| cs.multi_info | MP: multi info (15) | keys numspawntargets, defender, numobjectives, overviewimage | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| cs.mapwinner | MP: map winner (16) | key winner: -1, 0 Axis, 1 Allies | game | done | `games/rtcw/server/rtcw_match_round.hpp` |
| cs.mapdesc | MP: map description (17) | the long text from wm_mapdescription | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| cs.objective | MP: objectives 1-6 (18-23) | keys axis_desc, allied_desc, short_axis_desc, short_allied_desc, image | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| cs.obj_status | MP: objective status 1-6 (24-29) | key status: -1 neutral, 0 Axis, 1 Allies | game | done | `games/rtcw/server/rtcw_match_script.hpp` |
| cs.shaderstate | shader state (30) | remapped shaders | game | done | `games/rtcw/server/rtcw_game_swaps`; no map of the game's own has one |
| cs.items | items (31) | a string of 0 and 1 for the items present (MP marks only weapons MP has) | game | done | `games/rtcw/server/rtcw_game_items.hpp` |
| cs.screenfade | screen fade (32) | fade to black or back | game | missing | rank 3:  |
| cs.fog | fog vars (33) | fog state | game | done | told by a fog changer as it is used (`games/rtcw/server/rtcw_game_switches.cpp`) |
| cs.skybox | skybox origin (34) | where the sky portal views from | game | done | `games/rtcw/server/rtcw_game_lights.cpp`; `rtcw_game_lights_test` |
| cs.targeteffect | target effect (35) | effect state | game | missing | rank 3:  |
| cs.wolfinfo | MP: wolf info (36) | the cvars flagged for it: g_nextTimeLimit, g_currentRound, gamestate | game | done | `games/rtcw/server/rtcw_match_stage.hpp` |
| cs.spawntargets | MP: spawn targets (16 slots after the particles block) | each team_WOLF_objective's description, place and team for the limbo menu's spawn picker (key spawn_targ) | game | done | `games/rtcw/server/rtcw_match_spots.hpp` |
| cs.oid_triggers | MP: objective triggers (16 slots) | each trigger_objective_info's track name, for the HUD's "near objective" text | game | done | `games/rtcw/server/rtcw_match_grounds.hpp` |

## MP bots (botai): what a player sees

The MP game links the Q3-era bot code (ai_main, ai_dmq3, ai_dmnet, ai_team, ai_cmd, ai_chat); id never finished it for Wolf (no Wolf class or objective logic). Its cvars and the addbot command are in the cvar and server command tables above.


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| bot.orders | team chat orders a bot understands | help, accompany, defend a key area, rush base, get flag, start or stop team leadership, who is leader, wait, what are you doing, join or leave a subteam, formations, dismiss, camp, checkpoint, patrol, lead the way, get item, kill, where are you, return flag, what is my command, which team; matched against the botfiles' templates | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_brain_team.cpp) |
| bot.chat.events | bot chat by event | initial-chat groups: game enter/exit, level start/end/victory/lose, kills and deaths by cause (praise, insult, teammate, telefrag, suicide, drown, slime, lava, cratered), hit and miss lines, random insults and misc | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_brain_chat.cpp) |
| bot.chat.replies | bot team replies | accompany/camp/patrol/defend/kill/get item start, stop and arrive lines, "where is", "who is", location reports, "joined team"/"left team", dismissed, checkpoint confirm or invalid | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_brain_team.cpp) |
| bot.say.teamleader | team says "I'm the team leader" and leadership lines | spoken by a bot that takes the lead | engine | missing | rank 3: in q3 module: lift to kit (games/shooters_edge/games/q3/server/q3_brain_team.cpp) |
| bot.say.debug | "what do you say?", "I need more key points to patrol", "the part of my brain to create formations has been damaged" | bot answers to unsupported orders | engine | missing | rank 3:  |
| bot.prints | "Usage: Addbot <botname> [skill 1-4] [team] [msec delay]", "%i arenas parsed", "%i bots parsed", "Unable to delay spawn", "Error: bot has no aifile specified", "Invalid bot number: %i", file not found and too large prints | the game's bot loader prints | engine | done | games/rtcw/net/rtcw_match_roster: what a refused addbot says, in our words |
| bot.memorydump | memorydump "0" | set to 1 to have botlib print its memory use once | engine | missing | rank 3:  |
| bot.wolf | no Wolf behaviour | MP bots know neither classes, limbo nor objectives: they play as Q3 bots on Wolf maps | game | missing | rank 3: note only |
