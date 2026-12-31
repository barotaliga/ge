# Return to Castle Wolfenstein ledger: the single player rules (qagame)

Reference: niclaslindstedt/rtcw at commit e75dabe3d20bc8e9f4fb0093dda381aefa3087a6.
Half read: `RTCW-SP/src/game/` (the single player qagame: spawn table, items, weapons, player move, game cvars and
commands, entity scripts, AI casts and their scripts, save games, prints, level end) and `RTCW-SP/src/botai/` as far as
single player uses it. The SDL port's additions (src/sdl/, `SDL port` and `GE timing addition` lines, agent code) were
ignored. Ours judged against barotaliga/ge origin/main: there is no Return to Castle Wolfenstein module
(`games/shooters_edge/games/rtcw/` does not exist), so every `game` row is `missing`.

Rank in `missing` notes: 1 noticed at once, 2 sometimes, 3 rare or cosmetic.


## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-19, against main `6800740`: 715 (291 at rank 1, 205 at rank 2, 219 at rank 3). Read with the five-way split of this game's ledger (client, client game and menus, single player rules, multiplayer rules, server); a `game` row is the module's (`games/shooters_edge/games/rtcw/`), an `engine` row the generation kit's (`kits/gen3/`).

## Spawn table


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| ent.spawnvars | entity text to key/value pairs | the map's entity lump read as key/value blocks, each block one entity, worldspawn first and required | engine | done | kits/bsp/map.hpp (entities) |
| ent.keys | spawn keys | the keys a mapper may set on any entity: classname origin model model2 spawnflags speed closespeed target targetname targetdeath message popup book team wait random count health dmg angles angle duration rotate degrees time aiattributes ainame aiteam skin head _color color stylestring shader key stand harc varc delay radius missionlevel start_size end_size shard spawnitem track scriptName | game | done | games/rtcw/server/rtcw_spawn.cpp (the field table; missionlevel is not read) |
| ent.filter | notsingle / notteam / notfree | an entity with notsingle is dropped in the single player game type, notteam in team types, notfree in free-for-all types | game | done | games/rtcw/server/rtcw_spawn.cpp (rtcw_sp_spawn_left_out) |
| ent.items | item classnames | any classname matching the item list spawns that item (see Items) | game | done | games/rtcw/server/rtcw_spawn.cpp (items matched before classes) |
| ent.worldspawn | worldspawn | the world; keys music (config string), message (connect text), gravity (default 800, sets g_gravity), ambient, _color, sun; flag sun_cameraflare | game | done | games/rtcw/server/rtcw_spawn.cpp: music, message, gravity; ambient, _color and sun are the map compiler's words, which the game never reads |
| ent.info_player_start | info_player_start | the player's spawn point, same as info_player_deathmatch | game | done | games/rtcw/server/rtcw_game_rules.cpp |
| ent.info_player_deathmatch | info_player_deathmatch | a spawn point; flag initial marks first-entry spots; fires its targets when someone spawns on it | game | not-taken | no campaign map has one |
| ent.info_player_intermission | info_player_intermission | the intermission camera; targets an info_notnull for direction | game | not-taken | no campaign map has one |
| ent.info_null | info_null | positional target for map tools, removed in game | game | done | games/rtcw/server/rtcw_spawn.cpp (frees itself at spawn) |
| ent.info_notnull | info_notnull | positional target kept in game (aim points, jump apexes) | game | done | games/rtcw/server/rtcw_spawn.cpp keeps it as a place others name |
| ent.info_notnull_big | info_notnull_big | an info_notnull with a larger box for editing | game | done | games/rtcw/server/rtcw_spawn.cpp keeps it as a place others name |
| ent.info_camp | info_camp | positional target for tools, removed in game | game | not-taken | no campaign map has one |
| ent.func_plat | func_plat | a lift that rises when stood on; lip 8, height from model, speed 200, dmg 2 | game | not-taken | no campaign map has one |
| ent.func_button | func_button | moves along its angle when touched or shot, fires targets, returns after wait 1; speed 40, lip 4; flags TOUCH STAYOPEN | game | done | games/rtcw/server/rtcw_game_doors.cpp; shot, rtcw_game_targets.cpp |
| ent.func_explosive | func_explosive | a breakable brush that bursts into debris of a type (glass wood metal gibs brick rock fabric), with optional radius damage, an item, a sound, leaks; health 100, mass 75; flags START_INVIS TOUCHABLE USESHADER LOWGRAV NOBLOCKAAS EXPLO (only explosives hurt it) DYNOMITE (only dynamite) | game | done | spawn, health, what hurts it, touch, breaking, its blast, sound and debris (`games/rtcw/server/rtcw_game_breaks.cpp`, `games/rtcw/client/rtcw_debris`), its leaks (`games/rtcw/client/rtcw_blown`), the bot path it bars until it goes (`games/rtcw/server/rtcw_campaign_barred.cpp`) |
| ent.func_door | func_door | sliding door; key (-1 locked, n needs key n), speed 100, closespeed, wait 3, lip 8, dmg 2, health (shoot open), team sync, noisescale for AI hearing, type 0-7 picks the sound set; flags START_OPEN TOGGLE CRUSHER TOUCH SHOOT-THRU (with shoot_thru_scale) | game | done | games/rtcw/server/rtcw_game_doors.cpp, sounds rtcw_game_movers.cpp, harm rtcw_game_perils.cpp |
| ent.func_door_rotating | func_door_rotating | hinged door turning degrees (90) in time ms or at speed; kickable by the player; key, type sound sets, team; flags TOGGLE X_AXIS Y_AXIS REVERSE FORCE (opens though blocked) STAYOPEN | game | done | games/rtcw/server/rtcw_game_doors.cpp, sounds rtcw_game_movers.cpp, harm rtcw_game_perils.cpp |
| ent.func_secret | func_secret | a secret door that slides back then aside; wait 2; flags REVERSE CRUSHER TOUCH | game | not-taken | no campaign map has one |
| ent.func_static | func_static | a brush model that sits there; toggles existence when used; flags start_invis pain (fires target on pain after delay) painEFX (spawns shards of a kind) | game | done | games/rtcw/server/rtcw_game_switches.cpp shows and hides it, rtcw_game_targets.cpp when shot; the two pain flags are not taken: no map sets them |
| ent.func_leaky | func_leaky | a brush that leaks particles (oil water steam wine smoke electrical) where shot; leakpressure, leaktime, leakcount | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.func_rotating | func_rotating | spins about its origin brush at speed 100; flags START_ON STARTINVIS X_AXIS Y_AXIS | game | done | games/rtcw/server/rtcw_game_devices.cpp |
| ent.func_bobbing | func_bobbing | bobs up and down, height 32 over speed 4 s, phase; flags X_AXIS Y_AXIS | game | not-taken | no campaign map has one |
| ent.func_pendulum | func_pendulum | swings speed degrees (30) at a rate set by its length and gravity | game | not-taken | no campaign map has one |
| ent.func_train | func_train | moves between path_corners at speed 100, loop sound noise; flags START_ON TOGGLE BLOCK_STOPS | game | not-taken | no campaign map has one |
| ent.func_train_rotating | func_train_rotating | a train that also rotates per corner (rotate, duration); flags START_ON TOGGLE BLOCK_STOPS | game | not-taken | no campaign map has one |
| ent.func_train_particles | func_train_particles | a train that carries a swarm of bat particles (health = count 16); flags START_ON TOGGLE | game | not-taken | no campaign map has one |
| ent.func_bats | func_bats | a swarm of bats (count 10) flying waypoints in a radius at speed 300; end map spirits mode with wait, target, delay; flags START_ON TOGGLE END_OUTER | game | done | games/rtcw/server/rtcw_game_bats.cpp |
| ent.func_timer | func_timer | fires its targets every wait seconds plus random; used to toggle; flag START_ON | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.func_tramcar | func_tramcar | a chained train car group with a leader, damageable unless health 999; flags START_ON TOGGLE LEADER | game | not-taken | no campaign map has one |
| ent.func_invisible_user | func_invisible_user | an unseen brush the player activates (use key) to fire its target; delay, offnoise, cursorhint override; flags STARTOFF HAS_USER NO_OFF_NOISE NOT_KICKABLE | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.func_group | func_group | editor grouping; becomes world brushes, nothing spawns | game | done | games/rtcw/server/rtcw_spawn.cpp (frees itself at spawn) |
| ent.trigger_always | trigger_always | fires its targets once at level start | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_multiple | trigger_multiple | a repeatable touch volume firing targets, wait 0.5 (-1 once), random; flag AI_Touch lets AI fire it | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_once | trigger_once | a touch volume that fires once then goes; flag AI_Touch | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_push | trigger_push | throws the toucher to a target_position apex, predicted; flags TOGGLE REMOVEAFTERTOUCH PUSHPLAYERONLY | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_teleport | trigger_teleport | teleports the toucher to its target, predicted | game | not-taken | no campaign map has one |
| ent.trigger_hurt | trigger_hurt | hurts whoever touches by dmg each server frame; used to toggle; flags START_OFF PLAYER_ONLY SILENT NO_PROTECTION SLOW ONCE | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_deathCheck | trigger_deathCheck | fires its target when the named AI dies in it via its alertentity; flag GIBFLAG (never if gibbed) | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.trigger_aidoor | trigger_aidoor | placed on each side of a door so AI can open it and not get stuck | game | done | games/rtcw/server/rtcw_game_switches.cpp, rtcw_campaign_doorway.cpp |
| ent.trigger_flagonly | trigger_flagonly | fires only for a player carrying the right flag, calls the object's death script; flags RED_FLAG BLUE_FLAG | game | not-taken | no campaign map has one |
| ent.trigger_objective_info | trigger_objective_info | players inside see a near-objective message for objective count; flags AXIS_OBJECTIVE ALLIED_OBJECTIVE | game | not-taken | no campaign map has one |
| ent.target_give | target_give | gives the activator every item it targets | game | not-taken | no campaign map has one |
| ent.target_remove_powerups | target_remove_powerups | strips the activator's powerups | game | not-taken | no campaign map has one |
| ent.target_delay | target_delay | fires targets after wait seconds plus or minus random | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_speaker | target_speaker | plays noise once per use, or a toggled loop; wait/random auto-retrigger; flags LOOPED_ON LOOPED_OFF GLOBAL ACTIVATOR VIS_MULTIPLE NO_PVS | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_print | target_print | prints its message centred to all, a team, or only the activator; flags redteam blueteam private | game | not-taken | no campaign map has one |
| ent.target_laser | target_laser | a damaging laser at a target or direction while on; flag START_ON | game | not-taken | no campaign map has one |
| ent.target_score | target_score | adds count points (1) to the activator's score | game | not-taken | no campaign map has one |
| ent.target_teleporter | target_teleporter | teleports the activator to its target | game | not-taken | no campaign map has one |
| ent.target_relay | target_relay | fires its targets; can need or take a key (1-16), pick one at random, play lockednoise; flags RED_ONLY BLUE_ONLY RANDOM NOKEY_ONLY TAKE_KEY NO_LOCKED_NOISE | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_kill | target_kill | kills the activator, or its targets; flag kill_user_too | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_position | target_position | a positional target, same as info_notnull | game | not-taken | no campaign map has one |
| ent.target_location | target_location | names a place (message) with a colour count 0-7 for location readouts | game | not-taken | no campaign map has one |
| ent.target_push | target_push | pushes the activator along angle or to an apex at speed 1000; flag bouncepad | game | not-taken | no campaign map has one |
| ent.target_script_trigger | target_script_trigger | when used, runs the trigger event named by target in the script of the entity named by aiName | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_alarm | target_alarm | acts as a relay (alarm not done) | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_counter | target_counter | adds to the counter it points at (count) | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_lock | target_lock | sets the targeted door to need key n (key) | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_effect | target_effect | an effect burst when used: debris of mass, radius dmg, rubble type, shader; flags TNT explode smoke rubble gore lowgrav debris player_damage | game | done | told with its mass, kind and blast in `games/rtcw/server/rtcw_game_breaks.cpp`, drawn by `games/rtcw/client/rtcw_debris`; a material of its own is not taken: no map names one |
| ent.target_fog | target_fog | changes the fog colour and distance (or density) when used; 0 gives control back to the sky shader | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_autosave | target_autosave | saves the game to the autosave slot when triggered, then removes itself | game | not-taken | no campaign map has one |
| ent.target_smoke | target_smoke | emits smoke puffs with delay, size, duration; flags Black White SmokeON Gravity STEAM | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.target_rumble | target_rumble | shakes the view for wait 2 s, pitch and yaw 1-10 (5); flag STARTOFF | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.light | light | a map compiler light; removed in game | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.lightJunior | lightJunior | a compiler light that lights only models; removed in game | game | done | games/rtcw/server/rtcw_spawn.cpp (the map compiler's; nothing stands for it in the game) |
| ent.path_corner | path_corner | a waypoint for trains and plane tracks; speed, wait, count2 for truck gears; flags STOP END REVERSE | game | done | games/rtcw/server/rtcw_script_mover.cpp and rtcw_game_bats.cpp |
| ent.misc_teleporter_dest | misc_teleporter_dest | a teleport destination (an info_notnull) | game | not-taken | no campaign map has one |
| ent.misc_model | misc_model | a compile-time model; removed in game | game | done | games/rtcw/server/rtcw_spawn.cpp (the map compiler's; nothing stands for it in the game) |
| ent.misc_gamemodel | misc_gamemodel | a model placed at run time with modelscale(_vec), a solid trunk (trunk, trunkheight); flag ORIENT_LOD | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.misc_portal_surface | misc_portal_surface | the nearest portal surface shows the targeted portal camera, or a mirror | game | not-taken | no campaign map has one |
| ent.misc_portal_camera | misc_portal_camera | the view a portal surface shows; roll; flags slowrotate fastrotate | game | not-taken | no campaign map has one |
| ent.misc_vis_dummy | misc_vis_dummy | when it is in the player's view set, its target is kept active | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.misc_vis_dummy_multiple | misc_vis_dummy_multiple | the same, for many speakers targeting it | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.misc_light_surface | misc_light_surface | limits a targeting light to the nearest surface | game | not-taken | no campaign map has one |
| ent.misc_grabber_trap | misc_grabber_trap | a ceiling grabber that wakes within adist 64 and swipes within bdist 32 for dmg 10; health 100, range 64 | game | not-taken | no campaign map has one |
| ent.misc_spotlight | misc_spotlight | a spotlight following a camera spline; flags START_ON BACK_AND_FORTH | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.misc_mg42 | misc_mg42 | a mounted machine gun the player or AI can man; harc 115, varc 45, grabarc, health 50, damage for AI users, accuracy; flags HIGH NOTRIPOD | game | done | games/rtcw/server/rtcw_game_mounted.hpp |
| ent.misc_flak | misc_flak | a mounted flak gun | game | not-taken | no campaign map has one |
| ent.misc_firetrails | misc_firetrails | a fire stream attached to its target plane, toggled by use, killed by alertentity | game | done | games/rtcw/server/rtcw_game_devices.cpp |
| ent.misc_tagemitter | misc_tagemitter | an emitter attached to a script mover's tag, toggled by use | game | done | games/rtcw/server/rtcw_game_devices.cpp |
| ent.misc_spawner | misc_spawner | spawns the item named by spawnitem (pickup name) each time used | game | not-taken | no campaign map has one |
| ent.misc_snow | misc_snow256 / 128 / 64 / 32 | a box of falling snow particles of that size, density health 32; flag TURBULENT | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.misc_bubbles | misc_bubbles8 / 16 / 32 / 64 | a box of rising bubbles, density health 32; flag TURBULENT | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.shooter_rocket | shooter_rocket | fires a rocket at its target or along its angle when used, random degrees spread | game | done | games/rtcw/server/rtcw_game_devices.cpp |
| ent.shooter_grenade | shooter_grenade | fires a grenade the same way | game | not-taken | no campaign map has one |
| ent.shooter_zombiespit | shooter_zombiespit | fires zombie spit the same way | game | not-taken | no campaign map has one |
| ent.shooter_mortar | shooter_mortar | lobs a mortar shell through its target; flags SMOKE_FX FLASH_FX | game | not-taken | no campaign map has one |
| ent.shooter_tesla | shooter_tesla | lightning bolts to its target; sticktime 0.5, width 20, count 2, dlightsize 500; flags START_ON DLIGHT | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.shooter_sniper | shooter_sniper | an unseen sniper firing at the player in its sniper_brush; damage 10, radius 256, delay 1 s | game | not-taken | no campaign map has one |
| ent.sniper_brush | sniper_brush | the volume where a shooter_sniper fires at the player | game | not-taken | no campaign map has one |
| ent.alarm_box | alarm_box | a breakable alarm box that sounds the alarm when used, fires targets; health 10; flag START_ON | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.team_CTF_redplayer | team_CTF_redplayer | red team start spot (team games only) | game | not-taken | no campaign map has one |
| ent.team_CTF_blueplayer | team_CTF_blueplayer | blue team start spot | game | not-taken | no campaign map has one |
| ent.team_CTF_redspawn | team_CTF_redspawn | axis respawn spot; flags invulnerable startactive | game | not-taken | no campaign map has one |
| ent.team_CTF_bluespawn | team_CTF_bluespawn | allied respawn spot; flags invulnerable startactive | game | not-taken | no campaign map has one |
| ent.team_WOLF_objective | team_WOLF_objective | objective marker for team spawn choice | game | not-taken | no campaign map has one |
| ent.team_WOLF_checkpoint | team_WOLF_checkpoint | capture-and-hold flagpole calling map script functions; flag spawnpoint | game | not-taken | no campaign map has one |
| ent.ai_soldier | ai_soldier | spawns an AI soldier cast (see AI characters); skin, head, ainame; flags TriggerSpawn NoRevive | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_american | ai_american | spawns an American cast | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_zombie | ai_zombie | spawns a zombie; flags TriggerSpawn NoRevive PortalZombie | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_warzombie | ai_warzombie | spawns a warrior zombie; flags TriggerSpawn NoRevive PortalZombie | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_venom | ai_venom | spawns a venom gunner | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_loper | ai_loper | spawns a loper (box 32 wide, 48 tall) | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_boss_helga | ai_boss_helga | spawns the Helga boss | game | done | games/rtcw/server/rtcw_cast.cpp sets it up, rtcw_cast_join.cpp has it join |
| ent.ai_boss_heinrich | ai_boss_heinrich | spawns the Heinrich boss (box 64 wide, 180 tall) | game | done | games/rtcw/server/rtcw_cast.cpp sets it up, rtcw_cast_join.cpp has it join |
| ent.ai_eliteguard | ai_eliteguard | spawns an elite guard | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_stimsoldier_dual | ai_stimsoldier_dual | spawns a stim soldier with dual guns | game | not-taken | no campaign map has one |
| ent.ai_stimsoldier_rocket | ai_stimsoldier_rocket | spawns a stim soldier with a rocket launcher | game | not-taken | no campaign map has one |
| ent.ai_stimsoldier_tesla | ai_stimsoldier_tesla | spawns a stim soldier with a tesla gun | game | not-taken | no campaign map has one |
| ent.ai_supersoldier | ai_supersoldier | spawns a super soldier | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_protosoldier | ai_protosoldier | spawns a proto soldier | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_frogman | ai_frogman | spawns a frogman | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_blackguard | ai_blackguard | spawns a black guard | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_partisan | ai_partisan | spawns a partisan (friendly) | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_civilian | ai_civilian | spawns a civilian | game | done | games/rtcw/server/rtcw_cast.cpp, seated by rtcw_cast_join.cpp |
| ent.ai_marker | ai_marker | a named spot AI scripts send casts to; flag NODROP (not dropped to floor) | game | done | games/rtcw/server/rtcw_campaign_doorway.cpp and the markers scripts name |
| ent.ai_effect | ai_effect | an effect spot used by the named AI (e.g. Heinrich's or the zombie's effects) | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.ai_trigger | ai_trigger | a volume only the player fires, running a trigger event in the named AI's script; wait -1 once; flag Startoff | game | done | games/rtcw/server/rtcw_game_switches.cpp |
| ent.props_box | props_box_32 / 48 / 64 | pushable boxes of that size | game | not-taken | no campaign map has one |
| ent.props_smokedust | props_smokedust | a puff of smoke and dust, health pieces 16 | game | not-taken | no campaign map has one |
| ent.props_dust | props_dust | a dust stream along a target or its angles; flag WHITE | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.props_sparks | props_sparks | a repeating spark shower, delay between; flag ELECTRIC | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.props_gunsparks | props_gunsparks | gun-hit sparks shown when used | game | not-taken | no campaign map has one |
| ent.plane_waypoint | plane_waypoint | a track point for scripted aircraft; count, track branches up to 8; flags SCRIPTS DIE EXPLODE LAPS ATTACK | game | not-taken | no campaign map has one |
| ent.props_me109 | props_me109 | a scripted fighter plane on plane_waypoint tracks, health 1000; flags START_ON TOGGLE SPINNINGPROP FIXED_DIE | game | not-taken | no campaign map has one |
| ent.props_bench | props_bench | a breakable bench (health 10) | game | not-taken | no campaign map has one |
| ent.props_radio | props_radio | a breakable radio (health 100) | game | not-taken | no campaign map has one |
| ent.props_radioSEVEN | props_radioSEVEN | a second breakable radio (health 100) | game | not-taken | no campaign map has one |
| ent.props_locker_tall | props_locker_tall | a breakable tall locker | game | not-taken | no campaign map has one |
| ent.props_chair | props_chair (and _hiback, _side, _chat, _chatarm) | chairs the player can pick up, throw and break into wait shards (5); health 10 | game | done | games/rtcw/server/rtcw_game_furniture.cpp |
| ent.props_damageinflictor | props_damageinflictor | when used, does 9999 damage to everything it targets, then goes | game | not-taken | no campaign map has one |
| ent.props_desklamp | props_desklamp | a breakable, throwable lamp (health 10) | game | not-taken | no campaign map has one |
| ent.props_flamebarrel | props_flamebarrel | a barrel that bursts into flame, lid flying along angle; flags SMOKING NOLID OIL | game | done | games/rtcw/server/rtcw_game_barrels.cpp |
| ent.props_crate_64 | props_crate_64 | breakable pushable crate (health 20) | game | not-taken | no campaign map has one |
| ent.props_crate_32 | props_crate_32 | breakable pushable crate (health 20) | game | not-taken | no campaign map has one |
| ent.props_crate_32x64 | props_crate_32x64 | breakable crate, not pushable | game | not-taken | no campaign map has one |
| ent.props_flippy_table | props_flippy_table | a table the player flips over for cover, linked pieces with a leader; flags X_AXIS Y_AXIS LEADER | game | not-taken | no campaign map has one |
| ent.props_58x112tablew | props_58x112tablew | a breakable wooden table | game | not-taken | no campaign map has one |
| ent.props_castlebed | props_castlebed | a breakable castle bed | game | not-taken | no campaign map has one |
| ent.props_snowGenerator | props_snowGenerator | a brush emitting snow toward its target; flags TOGGLE_ON ALWAYS_ON | game | not-taken | no campaign map has one |
| ent.props_FireColumn | props_FireColumn | a column of fire toward its target; flags CORKSCREW SMOKE GRAVITY HALFGRAVITY | game | done | games/rtcw/server/rtcw_game_barrels.cpp |
| ent.props_decoration | props_decoration | a decorative model, breakable or animated, looping noise; flags STARTINVIS DEBRIS ANIMATE KEEPBLOCK TOUCHACTIVATE LOOPING STARTON | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.props_decorBRUSH | props_decorBRUSH | the brush version of props_decoration | game | not-taken | no campaign map has one |
| ent.props_decoration_scale | props_decoration_scale | props_decoration with modelscale(_vec) | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.props_statue | props_statue | a statue model that can topple and hurt; flags HURT DEBRIS ANIMATE KEEPBLOCK | game | done | games/rtcw/server/rtcw_game_dressing.cpp |
| ent.props_statueBRUSH | props_statueBRUSH | the brush version of props_statue | game | not-taken | no campaign map has one |
| ent.props_skyportal | props_skyportal | the camera of a sky portal; fov 90, fogcolor/fognear/fogfar | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.props_footlocker | props_footlocker | a breakable footlocker that spills items; noise; flag NO_JUNK | game | not-taken | no campaign map has one |
| ent.props_flamethrower | props_flamethrower | a flame jet toward its target for duration when used; flags TRACKING NOSOUND | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.truck_cam | truck_cam | a drivable truck camera train; flags START_ON TOGGLE | game | not-taken | no campaign map has one |
| ent.camera_cam | camera_cam | a camera moving along a path; track gives the start direction; flags ON TRACKING MOVING | game | not-taken | no campaign map has one |
| ent.screen_fade | screen_fade | fades the screen out over wait and back in over delay when used | game | not-taken | no campaign map has one |
| ent.camera_reset_player | camera_reset_player | records the player's spot when touched and puts them back when used | game | not-taken | no campaign map has one |
| ent.dlight | dlight | a dynamic light with style 1-19 or a stylestring at 10 per second, offset, atten, shader, sound; flags FORCEACTIVE STARTOFF ONETIME | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.corona | corona | a light corona of color and scale; flag START_OFF | game | done | games/rtcw/server/rtcw_game_lights.cpp |
| ent.test_gas | test_gas | a test gas cloud | game | not-taken | no campaign map has one |
| ent.script_model_med | script_model_med | a scripted model for animating and moving; flags TriggerSpawn Solid | game | not-taken | no campaign map has one |
| ent.script_mover | script_mover | a scripted brush moved by its script; modelscale; flags TRIGGERSPAWN SOLID EXPLOSIVEDAMAGEONLY | game | done | games/rtcw/server/rtcw_game_rules.cpp stands it as the map says, solid or not, waiting or not; what the script does with it is rtcw_script_mover.hpp; breaking it is rtcw_game_targets.cpp; its scale and light are rtcw_game_movers.cpp |
| ent.script_multiplayer | script_multiplayer | holds a multiplayer map's script; not drawn | game | not-taken | no campaign map has one |
| ent.script_camera | script_camera (not spawnable) | a camera for script cinematics; defined but absent from the spawn table, so a map's copy is dropped | game | not-taken | no campaign map has one |
| ent.props_ExploPart | props_ExploPart (not spawnable) | a model part thrown by an explosion; defined but absent from the spawn table | game | not-taken | no campaign map has one |
| ent.props_shard_generator | props_shard_generator (not spawnable) | shard spawner; defined but absent from the spawn table | game | not-taken | no campaign map has one |

## Items


Amounts in brackets are per game skill (g_gameskill 0 to 3).

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| item.pickup_rule | picking up | items are taken by the activate key; with the client's cg_autoactivate on they are taken on touch; activate on an item forces the next touch to take it; dead players take nothing | game | done | games/rtcw/server/rtcw_game_items.hpp |
| item.no_respawn | no respawn in single player | single player items never come back unless spawnflag 8 (RESPAWN); otherwise key 4 s, armor 25, health 35, ammo 40, holdable 60, powerup 120 | game | done | games/rtcw/server/rtcw_game_items.hpp |
| item.flags | item spawnflags | SUSPENDED (no drop to floor), SPIN, PERSISTANT (clipboards stay in the world), RESPAWN; a targeted item stays hidden until used | game | done | games/rtcw/server/rtcw_game_items.hpp |
| item.stand | stand key | picks the item's model frame for placement | game | not-taken | no campaign map has one |
| item.multistage | multi-stage items | health, ammo and powerups with several models are used up in stages, the last leaving a spent model (the meal's plate) | game | done | games/rtcw/defs/rtcw_sp_pickup.hpp, games/rtcw/server/rtcw_game_items.hpp |
| item.drop | dropped items | items thrown by the dead or the player stay 30 s | game | done | games/rtcw/server/rtcw_game_items.hpp (they stay for good in single player) |
| item.skill_amounts | amounts by skill | health and ammo amounts come from the per-skill column; a count key overrides | game | done | games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_clipboard | item_clipboard | a note that, when activated, pauses and opens a popup menu named by message (clip_interrogation, clip_codeddispatch, clip_alertstatus); key gives a notebook page; flag PERSISTANT keeps it | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_treasure | item_treasure ("Treasure Item") | a treasure; counts toward the level's treasure tally and sends mission stats; any model | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_small | item_health_small ("Small Health") | heals [10 10 5 5], may go over max health up to double | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health | item_health ("Med Health") | heals [25 25 15 15] up to max | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_large | item_health_large ("Large Health") | heals [50 50 30 20] up to max | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_turkey | item_health_turkey ("Hot Meal") | a two-stage meal: [45 35 25 15] then 15, leaving the plate | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_breadandmeat | item_health_breadandmeat ("Cold Meal") | a two-stage meal: [30 30 20 15] then 10, leaving the plate | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_wall_box | item_health_wall_box ("Health") | a wall health box, 25 on every skill, not spinning | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_health_wall | item_health_wall ("Health") | a wall health cabinet, [25 25 15 15], staged | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_stamina_stein | item_stamina_stein ("Stamina") | no-fatigue powerup, 25 s added, capped at 60 s | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_stamina_brandy | item_stamina_brandy ("Stamina") | no-fatigue 25 s (cap 60) and 10 health | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_armor_body | item_armor_body ("Flak Jacket") | 75 armor, armor capped at 100 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_armor_body_hang | item_armor_body_hang ("Flak Jacket") | the hanging flak jacket, 75 armor, no spin | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.item_armor_head | item_armor_head ("Armored Helmet") | 25 armor | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_pickup | weapon pickup rule | a weapon gives itself and 4 to its full clip of ammo at random (count overrides, negative gives none); the first copy fills the clip; a second Colt becomes Dual Colts; Snooper gives the .30 rifle with it, FG42 its scope, Sniper Scope the Mauser | game | done | games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_knife | weapon_knife ("Knife") | the knife | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_luger | weapon_luger ("Luger") | Luger pistol, 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_mauserRifle | weapon_mauserRifle ("Mauser Rifle") | bolt rifle, 7.92mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_thompson | weapon_thompson ("Thompson") | Thompson, .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_sten | weapon_sten ("Sten") | silenced Sten, 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_akimbo | weapon_akimbo ("Dual Colts") | two Colts, .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_colt | weapon_colt ("Colt") | Colt pistol, .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_mp40 | weapon_mp40 ("MP40") | MP40, 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_fg42 | weapon_fg42 ("FG42 Paratroop Rifle") | FG42, 7.92mm, with its scope mode | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_silencer | weapon_silencer ("sp5 pistol") | the silenced Luger mode, 9mm in the Luger's clip | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_panzerfaust | weapon_panzerfaust ("Panzerfaust") | rocket launcher | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_grenadelauncher | weapon_grenadelauncher ("Grenade") | German stick grenades | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_grenadepineapple | weapon_grenadepineapple ("Pineapple") | American pineapple grenades | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_dynamite | weapon_dynamite ("Dynamite Weapon") | dynamite | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_venom | weapon_venom ("Venom") | Venom gun, 12.7mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_flamethrower | weapon_flamethrower ("Flamethrower") | flamethrower, fuel | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_tesla | weapon_tesla ("Tesla Gun") | Tesla gun, cells | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_sniperScope | weapon_sniperScope ("Sniper Scope") | the scoped Mauser, 7.92mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_snooperrifle | weapon_snooperrifle ("Snooper Rifle") | the night-sight .30 rifle, .30cal | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_fg42scope | weapon_fg42scope ("FG42 Scope") | the FG42's scoped mode | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.weapon_gauntlet | weapon_gauntlet ("Gauntlet") | a leftover entry kept in the list | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp; no map places it and nobody picks it up |
| item.NOT_weapon_garandRifle | NOT_weapon_garandRifle | the .30 rifle's unscoped mode, not placeable by that name | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp; no map places it and nobody picks it up |
| item.weapon_monster_attack | weapon_monster_attack1 / 2 / 3 ("MonsterAttack1..3") | the monsters' own attacks as weapons, no pickup | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp; no map places it and nobody picks it up |
| item.weapon_mortar | weapon_mortar ("nopickup(WP_MORTAR)") | the mortar, no pickup | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp; no map places it and nobody picks it up |
| item.ammo_9mm_small | ammo_9mm_small ("9mm Rounds") | [32 24 16 16] 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_9mm | ammo_9mm ("9mm") | [64 48 32 32] 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_9mm_large | ammo_9mm_large ("9mm Box") | [96 64 48 48] 9mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_45cal_small | ammo_45cal_small (".45cal Rounds") | [30 20 15 15] .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_45cal | ammo_45cal (".45cal") | [60 45 30 30] .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_45cal_large | ammo_45cal_large (".45cal Box") | [90 60 45 45] .45 | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_792mm_small | ammo_792mm_small ("7.92mm Rounds") | [16 12 8 8] 7.92mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_792mm | ammo_792mm ("7.92mm") | [32 24 16 16] 7.92mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_792mm_large | ammo_792mm_large ("7.92mm Box") | [48 32 24 24] 7.92mm | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_30cal_small | ammo_30cal_small (".30cal Rounds") | [5 2 2 2] .30cal | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_30cal | ammo_30cal (".30cal") | [5 5 5 5] .30cal | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_30cal_large | ammo_30cal_large (".30cal Box") | [10 10 10 5] .30cal | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_127mm | ammo_127mm ("12.7mm") | [100 75 50 50] Venom rounds | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_grenades | ammo_grenades ("Grenades") | [5 4 3 3] stick grenades | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_grenades_american | ammo_grenades_american ("Pineapples") | [5 4 3 3] pineapples | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_dynamite | ammo_dynamite ("Dynamite") | 1 dynamite | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_cell | ammo_cell ("Cell") | [100 75 50 50] Tesla cells | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_fuel | ammo_fuel ("Fuel") | [100 75 50 50] flamethrower fuel | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_panzerfaust | ammo_panzerfaust ("Panzerfaust Rockets") | [4 3 2 2] rockets | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.ammo_monster_attack1 | ammo_monster_attack1 ("MonsterAttack1") | ammo for the monster attack, no pickup | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp; no map places it and nobody picks it up |
| item.holdable_wine | holdable_wine ("1921 Chateau Lafite") | 3 bottles at once; used from the inventory, heals 25 up to max | game | done | games/rtcw/server/rtcw_game_items.cpp (rtcw_held_used); the book's page is the client's |
| item.holdable_stamina | holdable_stamina ("Added Stamina") | used, gives 60 s of no fatigue | game | done | games/rtcw/server/rtcw_game_items.cpp (rtcw_held_used); the book's page is the client's |
| item.holdable_book1 | holdable_book1 ("Venom Tech Manual") | used, opens book popup 1 | game | done | games/rtcw/server/rtcw_game_items.cpp (rtcw_held_used); the book's page is the client's |
| item.holdable_book2 | holdable_book2 ("Project Book") | used, opens book popup 2 | game | done | games/rtcw/server/rtcw_game_items.cpp (rtcw_held_used); the book's page is the client's |
| item.holdable_book3 | holdable_book3 ("Dr. Zemph's Journal") | used, opens book popup 3 | game | done | games/rtcw/server/rtcw_game_items.cpp (rtcw_held_used); the book's page is the client's |
| item.team_CTF_redflag | team_CTF_redflag ("Red Flag") | team flag (multiplayer leftover) | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.team_CTF_blueflag | team_CTF_blueflag ("Blue Flag") | team flag (multiplayer leftover) | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.key_binocs | key_binocs ("Binoculars") | binoculars, an inventory item the player zooms with | game | done | its row in games/rtcw/defs/rtcw_sp_items.hpp, given by games/rtcw/defs/rtcw_sp_pickup.hpp |
| item.keys | keys by number | a key item sets a bit in the player's keys, which doors, target_lock and target_relay test; the numbered keys were cut, binoculars is the only key item left, so map keys are scripted (key -1 locks) | game | not-taken | no level has one: docs/goals/M77h.md § What the campaign leaves out |

## Weapons


Numbers are single player. Times in ms. Spread is the bullet cone with `g_userAim 1` (the default); with it off the narrower old values apply. Clip / reserve max / reload / time between shots.

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| wpn.knife | Knife | melee reach 48, damage 5 plus 0-4; a stab from behind on an unaware human (the knife cursor hint) does 100 (stealth kill); no effect on proto soldier, super soldier, Heinrich; 200 between swings | game | done | games/rtcw/server/rtcw_game_arms.cpp, a man's back found in games/rtcw/server/rtcw_game_hints.cpp; its look and sound are the client's rows |
| wpn.luger | Luger | 9mm pistol: damage 6, spread 600 (old 25), clip 8, 9mm reserve 300, reload 1500, 400 between shots, aim kick 35 | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.silencer | Luger silenced (alt of Luger) | silencer screwed on by the alt key: damage 6, spread 900 (old 150), quiet, shares the Luger's clip; 400 between shots | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.colt | Colt | .45 pistol: damage 8, spread 700 (old 30), clip 8, .45 reserve 300, reload 1500, 400 between shots, aim kick 20 | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.akimbo | Dual Colts (alt of Colt) | two Colts firing in turn: damage 8 each, spread 700, clip 8 per gun, reload 2700, 200 between shots (doubled when one gun is empty) | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.mp40 | MP40 | 9mm automatic: damage 6, spread 1000 (old 200), clip 32, reload 2600, 100 between shots, aim kick 15-24 | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.thompson | Thompson | .45 automatic: damage 8, spread 1200 (old 250), clip 30, reload 2400, 120 between shots | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.sten | Sten | silenced 9mm automatic: damage 10, spread 1200 (old 300), clip 32, reload 3100, 110 between shots; overheats after 700 of firing, cools 300 per s, a 2 s lockout when hot | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.mauser | Mauser Rifle | 7.92mm bolt rifle: damage 20, spread 400 (old 15), clip 10, 7.92 reserve 200, reload 2500, 1200 between shots, aim kick 50 | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.sniperrifle | Sniper Scope (alt of Mauser) | scoped Mauser: damage 55, spread 300 (old 10), range doubled to 16384, clip 10, reload 3000, 1700 between shots; the view flips up 0.8 per shot; scope sway follows movement | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck); the sway and the view kicked up per shot in games/rtcw/server/rtcw_game_arms.cpp, the picture in games/rtcw/client/rtcw_zoom.cpp |
| wpn.garand | .30 rifle (unscoped Snooper) | .30 rifle: damage 25, spread 500, clip 5, .30 reserve 10, reload 2500, 1200 between shots | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.snooperscope | Snooper Rifle (alt of .30 rifle) | night-scope .30 rifle: damage 25, spread 300, range doubled, clip 5, reload 3000, 1200 between shots, view flip 0.9 | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck); the sway and the view kicked up per shot in games/rtcw/server/rtcw_game_arms.cpp, the picture in games/rtcw/client/rtcw_zoom.cpp |
| wpn.fg42 | FG42 Paratroop Rifle | 7.92mm automatic: damage 15, spread 800 (old 150), clip 20, reload 2000, 200 between shots | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck) |
| wpn.fg42scope | FG42 Scope (alt of FG42) | scoped FG42: damage 15, spread 300 (old 10), range doubled, small view flip, shares the FG42 clip | game | done | the gun step in games/rtcw/defs/rtcw_hands_sp.cpp, its rounds, damage and spread in games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_arms.cpp, in the hand in games/rtcw/client/rtcw_held.cpp, heard in rtcw_event_sounds.cpp; held beside the original by the `rtcw-weapons` lab (M77ck); the sway and the view kicked up per shot in games/rtcw/server/rtcw_game_arms.cpp, the picture in games/rtcw/client/rtcw_zoom.cpp |
| wpn.panzerfaust | Panzerfaust | rocket: single load, reserve 5, reload 1000, 2000 between shots; player rocket flies 1300, damage and splash 200 over radius 200 (AI rockets 1000 speed, 100 hit, 120 splash over 120); aim kick 30 | game | done | the launch, flight and blast in games/rtcw/defs/rtcw_charges.cpp and games/rtcw/server/rtcw_game_missiles.cpp; its trail and blast in games/rtcw/client/rtcw_trails.cpp and rtcw_hits.cpp, in the hand in rtcw_held.cpp, heard in rtcw_event_sounds.cpp |
| wpn.grenade | Grenade (stick) | thrown on release; the fuse starts at 4 s when attack is pressed and runs while held (cooking); holding to 0 kills the thrower; damage 100 (doubled for the player) splash radius 150, bounces; throw speed from pitch; reserve 15 | game | done | the throw, fuse, bounce and blast in games/rtcw/defs/rtcw_charges.cpp and games/rtcw/server/rtcw_game_missiles.cpp; its trail and blast in games/rtcw/client/rtcw_trails.cpp and rtcw_hits.cpp, in the hand in rtcw_held.cpp, heard in rtcw_event_sounds.cpp; kicked back by those trained to in games/rtcw/server/rtcw_campaign_grenade.hpp; the venom soldiers' gas is left (M77ck § Left) |
| wpn.pineapple | Pineapple | American grenade: same fuse and throw, damage 80 (doubled for the player), radius 300 | game | done | the throw, fuse, bounce and blast in games/rtcw/defs/rtcw_charges.cpp and games/rtcw/server/rtcw_game_missiles.cpp; its trail and blast in games/rtcw/client/rtcw_trails.cpp and rtcw_hits.cpp, in the hand in rtcw_held.cpp, heard in rtcw_event_sounds.cpp |
| wpn.dynamite | Dynamite | held to set the fuse in 5 s clicks (auto-thrown past 8 s), a planted stick counts down and tells the player "dp" seconds; damage 400 (doubled for the player) over radius 400; walk-through; reserve 10; only dynamite breaks DYNOMITE explosives | game | done | the fuse, the count told, set off by shots and blasts in games/rtcw/defs/rtcw_charges.cpp and games/rtcw/server/rtcw_game_missiles.cpp; its trail and blast in games/rtcw/client/rtcw_trails.cpp and rtcw_hits.cpp, in the hand in rtcw_held.cpp, heard in rtcw_event_sounds.cpp; what only it breaks in games/rtcw/server/rtcw_game_breaks.cpp |
| wpn.venom | Venom | rotary gun: spins up 750 before firing, then one bullet of 12 damage (6 from a character) in a spread of 1000 every 45, clip 500, reserve 1000, reload 3000, overheats after 5000 of firing, cools 200 per s; the full mode's ten pellets are given to nobody | game | done | spin, clip and heat in games/rtcw/defs/rtcw_hands_sp.cpp, its bullet in games/rtcw/server/rtcw_game_arms.cpp, the turning barrels in games/rtcw/client/rtcw_held.cpp, the winding up and down in rtcw_gun_voices.cpp; measured by the `rtcw-weapons` lab (M77ck) |
| wpn.flamethrower | Flamethrower | flame stream drawn and hit-tested by the client, which reports hits; 5 per hit, sets targets alight (a burning player takes 1 now and then, a burning AI 2 per frame, AI catch fire past 50 flame damage); fuel 150, 50 between puffs; AI flee from it | game | done | the stream in games/rtcw/defs/rtcw_fire.cpp, whom it heats in games/rtcw/server/rtcw_game_fires.cpp (asked of the server, not told by a client), the burning in rtcw_game_perils.cpp; drawn in games/rtcw/client/rtcw_flames.cpp, heard in rtcw_gun_voices.cpp |
| wpn.tesla | Tesla Gun | lightning to targets in range 800 (super soldier 2000), reported by the client: 8 per hit from the player, 4 from AI; no effect on proto/super soldiers, lopers, stim soldiers; pushes the firer back 100 (32 in the air); cells 300 | game | done | the foes struck in games/rtcw/server/rtcw_game_fires.cpp (asked of the server, not told by a client), the harm in rtcw_game_perils.cpp, the firer driven back in rtcw_game_arms.cpp; its bolts in games/rtcw/client/rtcw_bolts.cpp, heard in rtcw_gun_voices.cpp |
| wpn.mg42 | mounted MG42 | the misc_mg42 gun: player bullets 18 damage spread 200, AI users 9 or the gun's damage key, spread divided by accuracy; turns 300 degrees per s; manned within 46 units; overheats | game | done | games/rtcw/server/rtcw_game_mounted.hpp (fired; in single player it does not overheat) |
| wpn.monster_attacks | monster attacks 1-3 | zombie spit (1 s apart), the loper's leap and electric attack (1 s apart), warzombie and others' melee (250 apart) as weapons | game | done | games/rtcw/server/rtcw_campaign_blows.cpp (the swings), rtcw_campaign_powers.cpp (the loper, flame, spirits), rtcw_campaign_heinrich.cpp; the stim soldier, on no campaign map, is the not-taken rows ent.ai_stimsoldier_* |
| wpn.mortar | mortar | the shooter_mortar's shell, damage 100 | game | not-taken | no campaign map has one |
| wpn.alt_modes | alt key (weapon alternate) | swaps to the weapon's other mode with its own animation: Luger and silencer, Colt and Dual Colts, Mauser and Sniper Scope, .30 rifle and Snooper, FG42 and scope | game | done | the pairs in games/rtcw/defs/rtcw_sp_weapons.hpp, the switch in games/rtcw/defs/rtcw_hands_sp.cpp |
| wpn.reload | reloading | manual reload or automatic on an empty clip moves ammo from the reserve to the clip over the reload time; switching away cancels | game | done | games/rtcw/defs/rtcw_hands.cpp, held to the recorded steps |
| wpn.switch_empty | switch when empty | with no ammo left the next weapon is chosen | game | done | told by its event from games/rtcw/defs/rtcw_hands_sp.cpp; the next weapon picked in games/rtcw/client/rtcw_select.cpp (rtcw_select_empty) |
| wpn.fire_delay | fire delay | a raise delay before the first shot: 100 for guns, 50 shoulder, 250 throw; 150 to restart automatic fire | game | done | games/rtcw/defs/rtcw_hands_sp.cpp, held to the recorded steps |
| wpn.underwater | no fire underwater | guns click and fail underwater (500 lockout) | game | done | games/rtcw/defs/rtcw_hands_sp.cpp, held to the recorded steps |
| wpn.aimspread | aim spread | each shot and fast view turning or moving widen the spread (0-255) which recovers over time; the player's best accuracy floor is 0.4 for pistols, 0.3 Panzerfaust, 0.15 others; AI spread comes from their accuracy | game | done | games/rtcw/defs/rtcw_hands.cpp, rtcw_shots.cpp |
| wpn.binoculars | binoculars | with the binoculars item, the zoom key looks through them unless a scope or an MG42 is in use | game | done | games/rtcw/defs/rtcw_move.cpp |
| wpn.bullet_range | bullet range | hitscan to 8192 (scoped 16384) | game | done | games/rtcw/defs/rtcw_shots.cpp |
| wpn.passthrough | shot through bodies | a bullet that kills a person goes on at half damage; through a broken func_explosive at full; up to 12 hops; a pass-through hit is never a headshot kill | game | done | games/rtcw/server/rtcw_game_arms.cpp; its head never counted twice in games/rtcw/defs/rtcw_shots.cpp |
| wpn.deflect | bullets deflected | a target in a guard defence (the protosoldier's shield, crouch defence 2 in 3) sends bullets back inaccurately with a ricochet | game | done | games/rtcw/server/rtcw_game_arms.cpp |
| wpn.headshot | headshots | within g_headshotMaxDist (1024) bullet weapons hit the head box for double damage times the target's head scale; the player's headshot kills soldiers, Americans, elite guards, partisans, civilians outright (black guard only after his helmet is off); first headshot knocks off the hat; zombies, Helga, lopers, venoms take none; AI only headshot with rifles unless on the hardest skill | game | done | games/rtcw/defs/rtcw_shots.cpp and games/rtcw/server/rtcw_game_harm.cpp (the doubling, the kill outright, the helmets, the head box on the head joint), games/rtcw/server/rtcw_body_joints.cpp (where the head is), games/rtcw/client/rtcw_hits.cpp (the hat knocked off) |
| wpn.armor | armor | absorbs 66% of damage until it runs out | game | done | games/rtcw/server/rtcw_game_harm.cpp |
| wpn.ai_vs_ai | AI hurting AI | casts on the same side do not hurt each other; AI on AI damage is halved | game | done | games/rtcw/server/rtcw_game_harm.cpp and rtcw_campaign_harm.cpp (rtcw_campaign_may_harm) |
| wpn.skill_explosive | explosive damage by skill | grenades and rockets hurt the player x0.25 (skill 0), x0.75 (1), x0.9 (2 and 3) | game | done | games/rtcw/defs/rtcw_charges.cpp |
| wpn.knockback | knockback | damage pushes by g_knockback (1000) over mass, capped at 60 so dynamite jumps stay small | game | done | games/rtcw/server/rtcw_game_harm.cpp |
| wpn.mover_damage | shooting movers | shooting an untargetable mover uses it (buttons); a named mover takes only grenade and rocket damage; EXPLO/DYNOMITE explosives take only explosives / dynamite | game | done | games/rtcw/server/rtcw_game_targets.cpp (used, or worn down by blasts alone), rtcw_game_breaks.cpp (explosives-only and dynamite-only) |
| wpn.ammo_kinds | ammo kinds | 9mm (Luger, silencer, MP40, Sten), .45 (Colt, Dual Colts, Thompson), 7.92mm (Mauser, sniper, FG42), .30 (rifle, Snooper), 12.7mm (Venom), cells, fuel, rockets, stick grenades, pineapples, dynamite | game | done | games/rtcw/defs/rtcw_sp_items.hpp and rtcw_sp_weapons.hpp; carried by games/rtcw/server/rtcw_game_items.cpp |
| wpn.holdables_use | using a holdable | the use-item key uses the selected holdable (wine, stamina, books); "using nothing" when empty | game | done | the key in games/rtcw/defs/rtcw_hands_sp.cpp, what it does in games/rtcw/server/rtcw_game_items.cpp |

## Player move features


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| move.box | player box and eyes | box 36 x 36, from 24 below to 48 above the origin; eye 40 standing, 16 crouched, -16 dead | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.speeds | walk, run and sprint | g_speed is the base; running moves at 0.8 of it, sprinting at 1.1, crouching at 0.25, walk key slower and silent | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.stamina | stamina (sprint bar) | 20 s of sprint; sprinting while moving faster than 128 drains it, resting refills it (faster above a quarter and when standing still); no sprint when crouched or in water | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.nofatigue | no-fatigue powerup | stamina items give no-fatigue time that is spent instead of the bar and doubles the refill | game | done | games/rtcw/defs/rtcw_move.cpp |
| move.jump | jump | jump speed 270; at most one jump every 500 ms; the jump key must be released between jumps; forward and backward jump animations | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.crouch | crouch | crouching lowers the box top by 24 and the eye to 16; standing needs room | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.prone | no prone | single player has no prone | game | not-taken | nothing to build: single player has no prone |
| move.lean | lean | lean left or right up to 28 units over 280 ms, back in 350 ms; only while not moving forward or jumping; not while firing, holding a chair or on an MG42; stops at walls | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.kick | kick | the kick key boots ahead once a second for 15 damage; kicks rotating doors open, uses buttons and invisible users (unless NOT_KICKABLE), flips tables; kicking a locked door makes AI hear it; no kick while leaning | game | done | games/rtcw/server/rtcw_game_rules.cpp |
| move.activate | activate | the activate key uses what is ahead: doors (quietly with the walk key), buttons, invisible users, footlockers, script movers, items, mounts an MG42 or flak gun, picks up a chair | game | done | games/rtcw/server/rtcw_game_rules.cpp |
| move.chairs | carrying and throwing chairs | a picked-up chair is carried as a melee weapon and thrown with attack, breaking on impact | game | done | games/rtcw/server/rtcw_game_furniture.cpp |
| move.mg42 | manning a mounted gun | the player locks onto an MG42 or flak gun, aims it within its arcs and leaves with activate | game | done | games/rtcw/server/rtcw_game_mounted.hpp (taken, held within its arcs, left) |
| move.ladders | ladders | climbing ladder surfaces, up and down by look and move, ladder friction 14 | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.water | swimming | swim at 0.5 speed (0.7 sprinting), wade at 0.7; water friction 1, acceleration 4; water jump out at edges | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.slag | slag | a thicker liquid: swim 0.3, wade 0.7, acceleration 2 | game | done | games/rtcw/defs/rtcw_move_ways.cpp |
| move.friction | ground friction and acceleration | stop speed 100, friction 6, acceleration 10, air acceleration 1, fly 8 | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.steps | steps and slopes | step up 18; steeper than 0.7 is not walkable | game | done | games/rtcw/defs/rtcw_move.cpp, held to the recorded moves |
| move.falling | fall damage | landing by impact speed: short thud, 10, 15, 25, 50 damage or death on the hardest fall; standing water quarters or halves it, deep water none | game | done | games/rtcw/server/rtcw_game_perils.cpp after the move's fall events |
| move.footsteps | footsteps | footstep sounds by surface; the walk key and slow moves are silent; AI hear footsteps | game | done | games/rtcw/defs/rtcw_move_ground.cpp, heard by characters through rtcw_game_rules.cpp (hear_move) |
| move.noclip | noclip | cheats' noclip flies at 3x speed through walls | game | done | games/rtcw/defs/rtcw_move_ways.cpp |
| move.zoom | zoom | binoculars zoom with the zoom key (see Weapons) | game | done | games/rtcw/defs/rtcw_move.cpp |
| move.dead | dead | a dead player falls and the view drops to the dead eye height; corpses pass through bodies | game | done | games/rtcw/defs/rtcw_move.cpp |
| move.ai_steptest | AI step test | AI do not walk off ledges higher than a fall they can take | game | done | games/rtcw/defs/rtcw_move_ground.cpp |
| move.anims | animation scripts | player and AI legs and torso animations chosen by the animation script by movement, weapon and state | game | done | games/rtcw/defs/rtcw_move.cpp asks for each way of moving, games/rtcw/server/rtcw_body_anims.cpp plays it |
| move.talk | talk balloon | holding the talk button marks the player as talking | game | done | games/rtcw/defs/rtcw_move.cpp |

## Game cvars


Flags: S serverinfo, Y systeminfo, L latched, A archived, R read-only, C cheat, U userinfo, T temp, N no restart. All from the qagame's own registrations.

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| cvar.sv_cheats | sv_cheats | read only, the engine's cheat state | game | done | games/rtcw/net/rtcw_serve.cpp |
| cvar.gamename | gamename (S R) | the game's name and version string | game | done | games/rtcw/net/rtcw_serve.cpp |
| cvar.gamedate | gamedate (R) | build date of the game module | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_restarted | g_restarted "0" (R) | set during a map restart | game | done | games/rtcw/server/rtcw_opening.cpp counts the attempts at a level |
| cvar.sv_mapname | sv_mapname "" (S R) | the current map's name | game | done | the level's name in RtcwRulesSettings and a save's head |
| cvar.g_gametype | g_gametype "0" (S L) | game type: 0 free for all, 2 single player (spmap sets it), the Wolf multiplayer types; out of range falls back to 0 with a print | game | done | games/rtcw/net/rtcw_serve.cpp |
| cvar.g_gameskill | g_gameskill "2" (S L) | difficulty 0 easy, 1 medium, 2 hard, 3 max (out of range falls back to 1 with a print): AI skill scaling, item amounts, explosive damage, AI headshots on 3 | game | done | games/rtcw/net/rtcw_serve.cpp |
| cvar.g_reloading | g_reloading "0" (R) | the reload state: restart after death, next map waiting, end game, failed mission | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwLeaving) |
| cvar.g_redlimbotime | g_redlimbotime "30000" (S L) | axis respawn wave ms (multiplayer leftover, settable by script) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_bluelimbotime | g_bluelimbotime "30000" (S L) | allied respawn wave ms (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_medicChargeTime | g_medicChargeTime "45000" (S L) | medic charge (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_engineerChargeTime | g_engineerChargeTime "30000" (S L) | engineer charge (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_LTChargeTime | g_LTChargeTime "20000" (S L) | lieutenant charge (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_soldierChargeTime | g_soldierChargeTime "20000" (S L) | soldier charge (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_playerStart | g_playerStart "0" (R) | set by the briefing's start button; runs the script's playerstart and lets the level begin | game | done | games/rtcw/server/rtcw_opening.cpp: the level begins once everyone is there; the briefing's button is the menus' |
| cvar.sv_maxclients | sv_maxclients "8" (S L A) | client slots; AI casts take slots | game | done | games/rtcw/net/rtcw_serve.cpp |
| cvar.g_maxGameClients | g_maxGameClients "0" (S L A) | playing slots limit (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.dmflags | dmflags "0" (S A) | deathmatch flags (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.fraglimit | fraglimit "20" (S A N) | frag limit (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.timelimit | timelimit "0" (S A N) | time limit (leftover, settable by script) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.capturelimit | capturelimit "8" (S A N) | capture limit (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_syncronousClients | g_syncronousClients "0" (Y) | synchronous client moves for recording | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_friendlyFire | g_friendlyFire "1" (A) | team damage (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_warmup | g_warmup "20" (A) | warmup seconds (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_doWarmup | g_doWarmup "0" | warmup on (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_log | g_log "games.log" (A) | game log file | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_logSync | g_logSync "0" (A) | flush the log each write | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_password | g_password "" (U) | join password | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_banIPs | g_banIPs "" (A) | banned address list kept by addip/removeip | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.dedicated | dedicated "0" | read for dedicated server behaviour | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_speed | g_speed "320" | base player speed | game | done | 320, a fixed number in games/rtcw/defs/rtcw_move.hpp (not a setting) |
| cvar.g_gravity | g_gravity "800" | gravity; worldspawn gravity sets it | game | done | games/rtcw/server/rtcw_spawn.cpp and rtcw_game_rules.cpp |
| cvar.g_knockback | g_knockback "1000" | knockback strength | game | done | its 1000 is a fixed number in games/rtcw/server/rtcw_game_harm.cpp (not a setting) |
| cvar.g_quadfactor | g_quadfactor "3" | quad damage factor (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_weaponrespawn | g_weaponrespawn "5" | weapon respawn s outside single player | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_weaponTeamRespawn | g_weaponTeamRespawn "30" | team weapon respawn s | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_forcerespawn | g_forcerespawn "20" | forced respawn s (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_inactivity | g_inactivity "0" | kick idle players after s | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_debugMove | g_debugMove "0" | movement debug | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_debugDamage | g_debugDamage "0" | prints damage dealt | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_debugAlloc | g_debugAlloc "0" | prints game memory allocations | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_debugBullets | g_debugBullets "0" (C) | draws bullet traces and hit boxes | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_debugAudibleEvents | g_debugAudibleEvents "0" (C) | shows sounds the AI can hear | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_headshotMaxDist | g_headshotMaxDist "1024" (C) | farthest headshot | game | done | games/rtcw/server/rtcw_game_harm.cpp (a fixed distance, not a setting) |
| cvar.g_motd | g_motd "" | message of the day config string | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.com_blood | com_blood "1" | blood and gibs on | game | done | a setting of the client: `games/rtcw/client/rtcw_cvars_play` |
| cvar.g_podiumDist | g_podiumDist "80" | podium placement (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_podiumDrop | g_podiumDrop "70" | podium placement (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_allowVote | g_allowVote "1" | voting allowed (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_listEntity | g_listEntity "0" | set to 1 to print every entity once | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_enableBreath | g_enableBreath "1" (S) | breath puffs in the cold | game | done | games/rtcw/server/rtcw_game_rules.hpp (`breath`), a setting of the campaign's and the match's server, told to every client (games/rtcw/net/rtcw_serve.cpp) |
| cvar.g_testPain | g_testPain "0" (C) | test pain animations | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_missionStats | g_missionStats "0" (R) | the mission stats string shown at level end | game | done | games/rtcw/server/rtcw_opening.cpp holds the player; the figures are the numbered text of end.stats |
| cvar.developer | developer "0" (T) | developer prints | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_rankings | g_rankings "0" | rankings (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cvar.g_userAim | g_userAim "1" (C) | the aim spread model; 0 uses the old narrow spreads | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.cg_forceModel | cg_forceModel "0" (A) | force one player model | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_smoothClients | g_smoothClients "1" | smooth other clients | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.pmove_fixed | pmove_fixed "0" (Y) | fixed movement step | game | not-taken | our design: the kit's step |
| cvar.pmove_msec | pmove_msec "8" (Y) | the fixed step's ms (8 to 33) | game | not-taken | our design: the kit's step |
| cvar.g_scriptDebug | g_scriptDebug "0" | prints entity script actions | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_scriptName | g_scriptName "" (R) | replaces the map's entity script file; changescript sets it | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.ai_scriptName | ai_scriptName "" (R) | replaces the map's AI script file | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.aicast_debug | aicast_debug "0" | AI debug prints | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.aicast_debugname | aicast_debugname "" | limit AI debug to one name | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.aicast_scripts | aicast_scripts "1" | run AI scripts | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.aicast_thinktime | aicast_thinktime "50" | ms between AI thinks | game | done | 50 ms, a fixed number of the campaign frame (not a setting) |
| cvar.aicast_maxthink | aicast_maxthink "4" | AI thinking per frame | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.aicast_disable | aicast_disable "0" (C) | stops all AI | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cvar.g_objectiveN | g_objective1.. (R) | each objective's state, set by objectivemet | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwMission::met) |
| cvar.g_episode | g_episode "0" (R) | current mission number, kept in saves | game | done | kept with the scene's settings and in a save's head, games/rtcw/server/rtcw_save.cpp |
| cvar.g_totalPlayTime | g_totalPlayTime (R) | play time this level, for the stats | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwMission::play_ms) |
| cvar.g_attempts | g_attempts (R) | tries at this level, for the stats | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwMission::attempts) |
| cvar.cg_youGotMail | cg_youGotMail | flag to draw the new-objective icon (2) | game | done | games/rtcw/server/rtcw_campaign_host.hpp notes it, games/rtcw/net/rtcw_serve.cpp tells the objective met, the client flashes the notebook (games/rtcw/client/rtcw_demo_play_state.cpp, games/rtcw/hud/rtcw_hud_items.cpp) |
| cvar.cg_loadWeaponSelect | cg_loadWeaponSelect (R) | weapon to select after a load | game | not-taken | the original never sets it |
| cvar.savegame_loading | savegame_loading | set while a save loads (2 for a restart); AI waits | game | done | games/rtcw/server/rtcw_save.hpp (RtcwGameRules::held) |
| cvar.svg_strings | svg_timestring / svg_healthstring | the save's time and health description lines | game | done | in a save's head, games/rtcw/server/rtcw_save.hpp |
| cvar.r_savegameFogColor | r_savegameFogColor | fog restored by a load | game | done | the fog is one of the numbered texts a save holds, games/rtcw/server/rtcw_save_rules.hpp |
| cvar.s_currentMusic | s_currentMusic (R) | the music playing, kept in saves | game | done | the campaign's track, in games/rtcw/server/rtcw_game_movers.cpp and the save |
| cvar.cg_norender | cg_norender | blank rendering while a level loads or restarts | game | not-taken | our window draws its loading screen until the level is ready |
| cvar.g_needpass | g_needpass | 1 when a password is set | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cvar.cg_autoactivate | cg_autoactivate (U) | read from userinfo: pick items up on touch | game | done | games/rtcw/server/rtcw_game_items.cpp |
| cvar.bot_cvars | bot_enable, bot_thinktime "100", bot_minplayers "0" (S), bot_rocketjump "1", bot_grapple "0", bot_fastchat "0", bot_nochat "0", bot_testrchat "0", memorydump "0", g_arenasFile, g_botsFile, g_spSkill | the deathmatch bot code's settings; bot_enable must be on for AI casts to set up | game | not-taken | never used in single player |

## Game commands


Client commands (sent by a client, run by the game) and server console commands the game answers.

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| cmd.give | give <item, all, health, weapons, holdable, ammo, allammo, armor or keys> [n] | cheat: gives health, every weapon, holdables, ammo, armor or all keys (an amount where it applies), or an item by pickup name placed on the player | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.god | god | cheat: toggles god mode, prints "godmode ON/OFF" | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.nofatigue | nofatigue | cheat: toggles endless stamina, prints "nofatigue ON/OFF" | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.notarget | notarget | cheat: AI ignore the player, prints "notarget ON/OFF" | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.noclip | noclip | cheat: fly through walls, prints "noclip ON/OFF" | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.kill | kill | suicide (not while a reload is pending) | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.levelshot | levelshot | cheat: moves to the intermission spot for a map screenshot | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.setviewpos | setviewpos x y z yaw | cheat: teleports the player | game | done | games/rtcw/server/rtcw_game_cheats.cpp, without the flash at both places |
| cmd.where | where | prints the player's origin | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.entitycount | entitycount | prints the entity count and kills of enemies, Nazis and monsters as done/total | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| cmd.score | score | sends the score table (multiplayer leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cmd.say | say / say_team / say_limbo / tell | chat to all, team, limbo or one client | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cmd.gc | gc <client> <order> | sends a canned order: "hold your position", "hold this position", "come here", "cover me", "guard location", "search and destroy", "report" | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cmd.follow | follow / follownext / followprev | spectator follow (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cmd.team | team | join a team (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cmd.fogswitch | fogswitch <args> | changes the world fog to the given values | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.aicast | aicast <dbg_routetable, spawn, getname or followme> | AI debug: route table, spawn a cast, name of the cast looked at, make a cast follow | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.cld | cld <ent> <enemy> <id> | the client reports damage it worked out: debris, zombie spirit, boss lightning, tesla, flamethrower hits | game | done | games/rtcw/server/rtcw_game_perils.cpp |
| cmd.startCamera | startCamera | starts viewing the script's spline camera | game | done | games/rtcw/server/rtcw_game_camera.cpp |
| cmd.stopCamera | stopCamera | ends the camera view and sends the camera's stopcam script event | game | done | games/rtcw/server/rtcw_game_camera.cpp; the camera entity has no script: no map names it |
| cmd.setCameraOrigin | setCameraOrigin x y z | the client tells where the camera is, for visibility | game | done | games/rtcw/server/rtcw_game_camera.cpp |
| cmd.cameraInterrupt | cameraInterrupt | the player skipped a cutscene; runs the player's trigger cameraInterrupt script event | game | done | games/rtcw/server/rtcw_game_camera.cpp; only while a scene is watched |
| cmd.setspawnpt | setspawnpt <n> | reads a spawn point index and does nothing | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.unknown | unknown command | answers "unknown cmd <name>" | game | done | games/rtcw/server/rtcw_game_rules.cpp (rtcw_rules_typed) |
| cmd.intermission_say | commands at intermission | at intermission any other command is ignored (treated as chat) | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cmd.savegame | savegame <name> | server: saves the game (not while a reload or another save is pending); name "current" is refused; centre prints gamesaved | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| cmd.entitylist | entitylist | server: lists every entity | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.forceteam | forceteam <client> <team> | server: puts a client on a team (leftover) | game | not-taken | a multiplayer leftover: no effect in single player |
| cmd.game_memory | game_memory | server: prints game memory use | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| cmd.addbot | addbot | server: adds a deathmatch bot (dormant) | game | not-taken | never used in single player |
| cmd.addip | addip / removeip / listip | server: manage the address ban list in g_banIPs | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cmd.server_say | say (dedicated) | server console text goes out as "server: ..." | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| cmd.activate | +activate (button) | the activate button (see Player move features) | game | done | games/rtcw/server/rtcw_game_rules.cpp |
| cmd.kick_button | +kick (button) | the kick button (see Player move features) | game | done | games/rtcw/server/rtcw_game_rules.cpp |

## Entity script events


The entity script is `maps/<map>.script` (or the file g_scriptName names): one block per entity named by its scriptName (or the AI cast's name), each block a list of events, each event a list of actions run in order, an action that is not finished (wait, gotomarker) holding the list.

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| escript.tokens | script text | the script is read as whitespace tokens with comments, braces and line numbers for errors | engine | done | games/rtcw/server/rtcw_script.cpp over the kit's word reader (`gen3/words.hpp`) |
| escript.file | script file and blocks | the map's script file, entity blocks by scriptName, events in braces, a parse error names the line | game | done | games/rtcw/server/rtcw_script.hpp (RtcwScriptFile): every campaign script reads clean (`se-rtcw-campaign`) |
| escript.spawn | spawn | runs when the entity spawns | game | done | games/rtcw/server/rtcw_campaign_frame.cpp sends it as the level starts |
| escript.trigger | trigger <name> | runs when something triggers this entity with that name (trigger action, target_script_trigger, ai_trigger) | game | done | games/rtcw/server/rtcw_script_run.hpp; sent by scripts and games/rtcw/server/rtcw_game_switches.cpp |
| escript.pain | pain <low> <high> | runs when a hit takes the entity's health from above the event's number to at or below it | game | done | games/rtcw/server/rtcw_script_run.hpp; sent through RtcwCampaign::things |
| escript.death | death | runs when the entity dies | game | done | games/rtcw/server/rtcw_script_run.hpp; sent through RtcwCampaign::things |
| escript.activate | activate <name> | runs when the entity is used or activated, the name telling by whom | game | done | games/rtcw/server/rtcw_script_run.hpp; sent through RtcwCampaign::things |
| escript.stopcam | stopcam | runs on the camera entity when its camera view ends | game | done | games/rtcw/server/rtcw_script_run.hpp answers it; no map scripts its camera, so nothing sends it |
| escript.debug | g_scriptDebug | prints each action as it runs with the entity and time | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |

## Entity script actions


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| eact.gotomarker | gotomarker <target> <speed> [accel/deccel] [turntotarget] [wait] | moves the entity to a marker at speed (rounded to whole 50 ms), easing in or out, turning to face it, optionally holding until there | game | done | games/rtcw/server/rtcw_script_mover.cpp, carried out by rtcw_game_movers.cpp |
| eact.playsound | playsound <sound or name> [looping] | plays a sound on the entity, or loops it | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.playanim | playanim <start> <end> [looping <forever or ms>] [rate <fps>] | plays model frames on a script model | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.wait | wait <ms> | holds the event for a time | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.trigger | trigger <ainame or scriptname> <name> | fires a trigger event in an AI cast's or an entity's script | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.alertentity | alertentity <targetname> | uses (alerts) the first entity with that targetname, or a cast's alert | game | done | games/rtcw/server/rtcw_campaign_host.hpp and rtcw_game_switches.cpp |
| eact.accum | accum <n> <inc, set, random, bitset, bitreset, abort_if_less_than, abort_if_greater_than, abort_if_not_equal, abort_if_equal, abort_if_bitset, abort_if_not_bitset> <m> | per-entity counters 0-7 with tests that stop the event | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.missionfailed | missionfailed [seconds] [reason] | plays the fail music, fades sound, centre prints the failure reason (missionfail<n>), fades the screen and reloads the last save after the delay (6 s) | game | done | games/rtcw/server/rtcw_passage.cpp |
| eact.missionsuccess | missionsuccess <objective> [nodisplay] | marks an objective done (g_objective<n>), shows the new-objective icon unless nodisplay; holds while the player is dead | game | done | games/rtcw/server/rtcw_campaign.cpp (rtcw_mission_objective); the notebook icon is the screen's |
| eact.print | print <text> | prints text (debugging) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.faceangles | faceangles <pitch> <yaw> <roll> <ms or gototime> [accel/deccel] | turns the entity to angles over a time | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.resetscript | resetscript | jumps back to the start of the current event | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.attachtotag | attachtotag <target> <tag> | attaches the entity to a tag on another model | game | done | games/rtcw/server/rtcw_game_devices.cpp (rtcw_hang carries it with its parent; the client is told the tag to draw it on) |
| eact.halt | halt | stops all movement | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.stopsound | stopsound | stops the entity's looping sound | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.startcam | startcam <camera file> | starts a spline camera view on the player | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.entityscriptname | entityscriptname <file> | changes the entity script file for the next level | game | not-taken | no campaign level uses it |
| eact.aiscriptname | aiscriptname <file> | changes the AI script file for the next level | game | not-taken | no campaign level uses it |
| eact.wm_mapdescription | wm_mapdescription "<text>" | multiplayer map description config string | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_axis_respawntime | wm_axis_respawntime <s> | sets g_redlimbotime | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_allied_respawntime | wm_allied_respawntime <s> | sets g_bluelimbotime | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_number_of_objectives | wm_number_of_objectives <n> | objective count | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_objective_axis_desc | wm_objective_axis_desc <n> "<text>" | an objective's axis text | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_objective_allied_desc | wm_objective_allied_desc <n> "<text>" | an objective's allied text | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_setwinner | wm_setwinner <team> | sets the winning team | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_set_objective_status | wm_set_objective_status <n> <status> | sets an objective's status | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_announce | wm_announce "<text>" | centre prints to everyone | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_endround | wm_endround | ends the round | game | not-taken | multiplayer: that half's ledger has it |
| eact.wm_set_round_timelimit | wm_set_round_timelimit <n> | sets timelimit | game | not-taken | multiplayer: that half's ledger has it |
| eact.backupscript | backupscript | saves the script position (stopping any move) to resume later | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.restorescript | restorescript | resumes from the saved position | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| eact.sethealth | sethealth <n> | sets the entity's health | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| eact.mu_start | mu_start <file> <fade ms> | starts music fading up | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.mu_play | mu_play <file> [fade ms] | plays music at once | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.mu_stop | mu_stop <fade ms> | fades the music out | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.mu_fade | mu_fade <volume> <ms> | fades music to a volume | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| eact.mu_queue | mu_queue <file> | music to start when the current fades out | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |

## AI characters


From the characters table. Columns in each row: run/walk/crouch speed, field of view, turn speed, aim skill/accuracy, attack skill, reaction time, aggression, tactics, health, pain threshold scale, side, default skin, weapons, special attacks, flags. Every character also has alertness 16000, hearing 1.0 (0.9 outside view), relaxed detection radius 512, a sound script set (sight, attack, orders, death, silent death, flame death, pain, stay, follow, deny).

| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| ai.attributes | aiattributes key | a cast's attributes overridden per entity by name: RUNNING_SPEED WALKING_SPEED CROUCHING_SPEED FOV YAW_SPEED LEADER AIM_SKILL AIM_ACCURACY ATTACK_SKILL REACTION_TIME ATTACK_CROUCH IDLE_CROUCH AGGRESSION TACTICAL CAMPER ALERTNESS STARTING_HEALTH HEARING_SCALE HEARING_SCALE_NOT_PVS INNER_DETECTION_RADIUS PAIN_THRESHOLD_SCALE | game | done | games/rtcw/server/rtcw_cast.cpp (rtcw_cast_apply_attributes: the key, then the cast block) |
| ai.skill_scale | skill scaling | AI aim and reactions scale with g_gameskill (skill over max) | game | done | games/rtcw/server/rtcw_campaign_fight.cpp and rtcw_campaign_anims.cpp (pain, bursts); games/rtcw/defs/rtcw_sp_weapons.cpp eases the player's harm |
| ai.soldier | Soldier (ai_soldier) | 220/90/80, fov 90, turn 200, aim 0.5/0.5, attack 0.75, reaction 0.5, crouch-fire 0.4, aggression 0.5, tactics 0.8, health 100; Nazi; infantryss/default; MP40 and stick grenades; catches and throws back grenades; starts relaxed | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.american | American (ai_american) | as the soldier with aim 0.7/0.7, crouch-fire 0.3; allied; american/default; Thompson and pineapples | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.zombie | Zombie (ai_zombie) | 200/60/80, turn 350, reaction 0.1, aggression 1, health 180; monster; zombie/default; flame breath (4 s), spirit skull attack (6 s build-up, a skull a second), melee; no reload; starts alert; PortalZombie flag makes it climb out of a portal | game | done | games/rtcw/defs/rtcw_cast_table.cpp, games/rtcw/server/rtcw_campaign_blows.cpp, rtcw_campaign_powers.cpp; the spirits are drawn by the client (its ledger) |
| ai.warzombie | Warrior Zombie (ai_warzombie) | 250 run, turn 350, health 180; monster; warrior/crypt2; melee, sight roar, a guarding defence stance that deflects bullets; crouch height 10 | game | done | games/rtcw/defs/rtcw_cast_table.cpp, games/rtcw/server/rtcw_campaign_blows.cpp, rtcw_campaign_guard.cpp; on the last level its body sinks away (rtcw_campaign_harm.cpp) |
| ai.venom | Venom (ai_venom) | 110/100/80, aim 0.7/0.7, aggression 0.9, tactics 0.2, health 240; Nazi; venom/default; flamethrower; immune to flames; walks forward only | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.loper | Loper (ai_loper) | 220/70/220, reaction 0.8, aggression 1, health 500; monster; loper/default; large box 32 tall; leap (range 200, 10 damage, launch 750-1050 speed), melee 20 within 48, ground electric blast 20; humming electric loop sound | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.eliteguard | Elite Guard (ai_eliteguard) | 230/90/100, aim 0.5/1.0, attack 0.9, reaction 0.3, tactics 1, health 120; Nazi; eliteguard/default; silenced Luger; catches grenades | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.stim_dual | Stim Soldier, dual guns (ai_stimsoldier_dual) | 170/100/90, turn 150, aim 0.7/1.0, attack 0.9, reaction 0.6, aggression 0.9, health 300; Nazi; stim/default; large box 64 tall; monster attack 2 = a jet-pack fly jump and hover; no reload | game | not-taken | no campaign map has one |
| ai.stim_rocket | Stim Soldier, rocket (ai_stimsoldier_rocket) | as above; MP40 and a hand rocket (monster attack 1) | game | not-taken | no campaign map has one |
| ai.stim_tesla | Stim Soldier, tesla (ai_stimsoldier_tesla) | as above; MP40 and a tesla gun | game | not-taken | no campaign map has one |
| ai.supersoldier | Super Soldier (ai_supersoldier) | 170/100/90, aim 0.7/1.0, aggression 1, health 300, pain threshold 2; Nazi; supersoldier/default; Venom gun; immune to flame and tesla; knives do nothing | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.blackguard | Black Guard (ai_blackguard) | 220/90/100, turn 300, aim 0.5/0.8, attack 0.9, reaction 0.3, tactics 1, health 120; Nazi; blackguard/default; FG42 and scope, stick grenades, a kick (25 within melee range); flips and rolls; helmet stops the first headshot kill | game | done | games/rtcw/defs/rtcw_cast_table.cpp, games/rtcw/server/rtcw_campaign_blows.cpp, rtcw_campaign_roll.cpp |
| ai.protosoldier | Protosoldier (ai_protosoldier) | 170/100/90, turn 230, reaction 0.2, health 300, pain threshold 2; Nazi; protosoldier/default; Venom gun; immune to flame and tesla; walks forward only | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.frogman | Frogman (ai_frogman) | 170/100/90, health 200; Nazi; frogman/default; no weapons by default | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.helga | Helga, the beast (ai_boss_helga) | 140/90/80, aggression 1, health 100 (map sets more), pain threshold 3; monster; beast/default; box 90 tall; melee and a spirit attack (8 s build-up, a spirit a second); walks forward only | game | done | games/rtcw/defs/rtcw_cast_table.cpp, games/rtcw/server/rtcw_campaign_blows.cpp, rtcw_campaign_powers.cpp; the spirits are drawn by the client (its ledger) |
| ai.heinrich | Heinrich (ai_boss_heinrich) | 170/100/90, turn 130, health 2000, pain threshold 5; Nazi; heinrich/default; box 72; sword lunge (170 range, 50-69), knockback swing (150, 60-79), side slash, stomp; raises the dead and spawns spirits; immune to flame | game | done | games/rtcw/defs/rtcw_cast_table.cpp and games/rtcw/server/rtcw_campaign_heinrich.cpp |
| ai.partisan | Partisan (ai_partisan) | 220/90/80, turn 300, aim 0.7/0.7, health 100; allied; partisan/default; Thompson | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.civilian | Civilian (ai_civilian) | as the partisan; neutral; civilian/default; unarmed | game | done | games/rtcw/defs/rtcw_cast_table.cpp; fought and led by games/rtcw/server/rtcw_campaign_*.cpp |
| ai.flags | character flags | catch grenade, no flame damage, no tesla damage, no reload, flip / roll / dive animations, stand idle 2, walk forward only, no pain, no avoid, no headlook, explicit routing to markers, corpse sighting (sharing what a dead friend saw) | game | done | games/rtcw/defs/rtcw_cast_table.hpp, games/rtcw/server/rtcw_campaign_*.cpp; the roll, the dive into cover and the tumble in rtcw_campaign_roll.cpp; the tesla mark is read by nothing in the original either |
| ai.spawnflags | TriggerSpawn / NoRevive | TriggerSpawn waits for a use before appearing (and waits for room); NoRevive keeps zombies down | game | done | games/rtcw/server/rtcw_cast.cpp reads both; rtcw_campaign_host.hpp wakes, rtcw_campaign_harm keeps down |
| ai.skin_head | skin and head keys | a cast's body and head skins chosen per entity, falling back to the default | game | done | games/rtcw/server/rtcw_cast.cpp (skin and head with their fallbacks) |
| ai.headshot_scale | head damage scale | a character's head can be armoured (helmets) by a head damage scale | game | done | games/rtcw/defs/rtcw_shots.cpp (rtcw_sp_head_take) |

## AI behaviours


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| aib.casts_as_clients | casts are clients | every AI cast takes a client slot and moves with the player's own move code; thinks every aicast_thinktime ms | game | done | games/rtcw/server/rtcw_cast_join.cpp seats them, rtcw_game_rules.cpp runs their moves |
| aib.aas_routes | routes over the bot map | casts route over the map's .aas areas and route cache through the bot library, without jump pads, rocket jumps, strafe jumps or lava | engine | done | games/rtcw/server/rtcw_cast_move.cpp over kits/gen3 |
| aib.bot_move | moving along a route | the bot library's move to a goal (walk, ladders, doors, elevators) drives the cast | engine | done | games/rtcw/server/rtcw_cast_move.cpp over kits/gen3 |
| aib.states | alert states | relaxed, query (heard or glimpsed something), alert, combat; each with its own idle and walk animations | game | done | games/rtcw/server/rtcw_cast_mood.cpp |
| aib.sight | sight | field of view per character, line of sight, long-range alertness, an inner radius (512) that starts combat at once, reaction time before acting | game | done | games/rtcw/server/rtcw_cast_sight.cpp, rtcw_cast_watch.cpp, rtcw_cast_seen.cpp |
| aib.hearing | hearing | casts hear gunfire by weapon (knife, Sten, silencer 64; .30 rifles 128; pistols 700; MP40, Thompson, Venom, Panzerfaust, flamethrower, tesla, monsters 1000; FG42 and grenades 1500; Mauser and sniper 2000; dynamite 3000), doors (open 256, kicked open 768, locked 128, kicked locked 512), footsteps, scaled by hearing and outside-view scale | game | done | games/rtcw/server/rtcw_cast_hear.cpp |
| aib.bullet_awareness | bullets heard passing | a cast notices bullets passing near it or hitting near it and inspects the impact | game | done | games/rtcw/server/rtcw_cast_hear.cpp, games/rtcw/server/rtcw_campaign_think.cpp |
| aib.idle | idle | stand, crouch-idle by chance, look about | game | done | games/rtcw/server/rtcw_cast_idle.cpp |
| aib.inspect_friendly | inspect a friend | goes to see a friend who is in combat or calling | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aib.inspect_sound | inspect a sound | goes to where a sound was heard | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aib.inspect_body | inspect a body | goes to a friend's corpse; corpse sighting shares what the dead friend saw | game | done | games/rtcw/server/rtcw_campaign_think.cpp (a friend's body; an enemy's is never gone over in play, as its death ends the fight first) |
| aib.chase_goal | follow a leader | follows a leader (an ally following the player, a marker) at a distance, idling when near | game | done | games/rtcw/server/rtcw_campaign_company.cpp, games/rtcw/server/rtcw_campaign_think.cpp |
| aib.orders | player orders allies | activating a friendly cast makes it follow or stay (with its follow, stay or deny line) | game | done | games/rtcw/server/rtcw_campaign_company.cpp |
| aib.door_marker | use doors | uses trigger_aidoor markers to open and pass doors | game | done | games/rtcw/server/rtcw_campaign_doorway.cpp |
| aib.battle | battle | faces and fires at the enemy by aim skill and accuracy, moves while firing where the weapon allows, strafes and crouches by attack crouch | game | done | games/rtcw/server/rtcw_campaign_fight.cpp |
| aib.chase | chase | chases an enemy that moved out of sight, by aggression | game | done | games/rtcw/server/rtcw_campaign_fight.cpp |
| aib.hunt | hunt | searches for an enemy that was lost, creeping by tactics | game | done | games/rtcw/server/rtcw_campaign_cover.cpp |
| aib.ambush | ambush | waits in hiding for an enemy to come into view | game | done | games/rtcw/server/rtcw_campaign_cover.cpp |
| aib.take_cover | take cover | finds cover from the enemy to reload or when hurt, then returns to battle | game | done | games/rtcw/server/rtcw_campaign_cover.cpp |
| aib.retreat | retreat | low aggression casts pull back when outmatched | game | done | games/rtcw/server/rtcw_campaign_cover.cpp |
| aib.avoid_danger | avoid danger | moves away from grenades, rockets, the player's aim and flames | game | done | games/rtcw/server/rtcw_campaign_danger.cpp |
| aib.grenade_flush | grenade flush | throws a grenade to drive a hidden enemy out | game | done | games/rtcw/server/rtcw_campaign_grenade.cpp |
| aib.grenade_kick | grenade return | casts with catch-grenade pick up or kick back grenades landing near them | game | done | games/rtcw/server/rtcw_campaign_grenade.cpp |
| aib.roll_dive_flip | roll, dive and flip | characters with those animations roll or dive to cover and flip out of the way | game | done | games/rtcw/server/rtcw_campaign_roll.cpp: the roll out of the enemy's aim; the dives to cover and the flips ask for more ground than a character covers in the look ahead, so they never happen in play |
| aib.mg42 | manning MG42s | casts mount a nearby MG42 and fire at the enemy within its arcs | game | done | games/rtcw/server/rtcw_campaign_mount.hpp |
| aib.weapon_choice | weapon choice | picks the best weapon for range and ammo; reloads unless no-reload | game | done | games/rtcw/server/rtcw_cast_arms.cpp |
| aib.pain | pain | flinches by a pain threshold scaled per character; pain script event | game | done | games/rtcw/server/rtcw_cast_pain.cpp, rtcw_campaign_anims.cpp, rtcw_campaign_voice.cpp |
| aib.death | death | death animations and sounds (silent death for knife and sniper kills, flame death); gibbing with com_blood | game | done | games/rtcw/server/rtcw_game_harm.cpp, rtcw_campaign_harm.cpp, rtcw_campaign_anims.cpp, rtcw_campaign_voice.cpp |
| aib.zombie_rise | zombies rise again | a zombie killed without being gibbed gets up after 5-7 s with less health, once (NoRevive stops it) | game | done | games/rtcw/server/rtcw_campaign_harm.cpp |
| aib.flame_burn | burning | flame damage sets casts burning and running; some characters are immune | game | done | games/rtcw/server/rtcw_game_perils.cpp; running from it is rtcw_campaign_danger.cpp's |
| aib.no_ai_damage | friends do not hurt friends | casts on one side never hurt each other; scripts can also stop AI damage | game | done | games/rtcw/server/rtcw_campaign_harm.cpp (rtcw_campaign_may_harm) |
| aib.avoid | moving out of the way | casts step aside when a friend or the player wants to pass, unless no-avoid | game | done | games/rtcw/server/rtcw_cast_block.cpp |
| aib.headlook | head look | casts turn their head toward what they look at | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aib.camper | camper | camper casts stay where they spawned | game | done | games/rtcw/server/rtcw_cast.cpp reads the attribute; nothing in the game acts on it, so neither does ours |
| aib.spawn_wait | triggered spawn | TriggerSpawn casts appear when used, waiting until the spot is clear | game | done | games/rtcw/server/rtcw_campaign_host.hpp (wake) |
| aib.special_attacks | special attacks | the characters' own attack routines (zombie flame and spirit, loper leap and ground blast, stim fly jump, black guard kick, warrior zombie defence, Helga's spirits, Heinrich's sword moves, stomp, raising the dead, spirit spawners) | game | done | games/rtcw/server/rtcw_campaign_blows.cpp (swings, kick), rtcw_campaign_guard.cpp (the shield), rtcw_campaign_powers.cpp (the loper, flame, spirits), rtcw_campaign_heinrich.cpp (his), rtcw_game_bats.cpp (the spirit spawners); the stim soldier's are not taken (on no campaign map) |
| aib.sounds | voice lines | sight, attack, orders, pain, death lines from the character's sound scripts | game | done | games/rtcw/server/rtcw_campaign_voice.cpp, told by rtcw_game_movers.cpp |
| aib.looping_sound | looping sound | a character's constant sound (the loper's hum) | game | done | games/rtcw/server/rtcw_campaign_frame.cpp starts it as the character joins, rtcw_game_harm.cpp ends it with its life |
| aib.debug | AI debug | aicast_debug prints, the aicast client command, route table display | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| aib.botai_dm | deathmatch bots | the Quake III-style bot code (chat, team orders, goals) is built in but used only when bots are added outside single player | game | not-taken | never runs in single player |

## AI script events


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| aiev.file | maps/<map>.ai | the AI script file read at level start, one block per ainame; the ai_scriptName cvar (read-only, cleared after use) names another file instead | game | done | games/rtcw/server/rtcw_script.hpp; the setting that names another file is cvar.ai_scriptName |
| aiev.blocks | per-character blocks | an ainame block holds event lines, each with an optional parameter and a braced list of actions; the parser reports missing braces and unknown words as errors | game | done | games/rtcw/server/rtcw_script.hpp (RtcwScriptFile): blocks, events, actions, attributes, faults by line |
| aiev.spawn | spawn | run as each character is spawned | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.playerstart | playerstart | run when the player presses the start arrow on the briefing | game | done | games/rtcw/server/rtcw_opening.cpp; the level begins once everyone is in, as the briefing page comes with the menus |
| aiev.enemysight | enemysight [name] | an enemy seen for the first time (once only), filtered by its name | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.sight | sight [name] | a non-enemy seen for the first time (once only) | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.enemydead | enemydead [name] | the character's enemy has died | game | not-taken | the game never sends it and no campaign level waits for it |
| aiev.trigger | trigger <name> | another script triggered this character by an identifier | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.pain | pain [health] | the character was hurt; a number answers when the hit took the health from above it to at or below it | game | done | games/rtcw/server/rtcw_campaign_harm.cpp |
| aiev.death | death [name] | the character died, filtered by the killer's name | game | done | games/rtcw/server/rtcw_campaign_harm.cpp |
| aiev.activate | activate [name] | someone used the character (the player pressing use on an ally) | game | done | games/rtcw/server/rtcw_campaign_company.cpp |
| aiev.enemysightcorpse | enemysightcorpse [name] | an enemy's corpse seen for the first time | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.friendlysightcorpse | friendlysightcorpse | a friend's corpse seen for the first time | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.avoiddanger | avoiddanger [what] | the character is moving away from danger (a grenade, flames) | game | done | games/rtcw/server/rtcw_campaign_danger.cpp |
| aiev.blocked | blocked [name] | the character's path is blocked by someone | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aiev.statechange | statechange [old new] | the character's alert state changed (relaxed, query, alert, combat) | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.bulletimpact | bulletimpact | a bullet hit near the character | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiev.inspectbody | inspectbodystart / inspectbodyend [name] | the character set off to inspect a body / reached it | game | done | games/rtcw/server/rtcw_cast_mood.cpp, rtcw_campaign_think.cpp |
| aiev.inspectsound | inspectsoundstart / inspectsoundend [name] | the character set off toward a heard sound / reached it | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aiev.attacksound | attacksound [name] | lets a script play its own attack sound or deny the default one | game | done | games/rtcw/server/rtcw_campaign_blows.cpp (rtcw_campaign_cries) |
| aiev.fakedeath | fakedeath | the character (a zombie) has feigned death | game | done | games/rtcw/server/rtcw_campaign_harm.cpp |
| aiev.bulletimpactsound | bulletimpactsound | a bullet impact was heard | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aiev.inspectfriendlycombatstart | inspectfriendlycombatstart | the character goes to help a friend in a fight | game | done | games/rtcw/server/rtcw_campaign_think.cpp |
| aiev.painenemy | painenemy [name] | the character hurt its enemy | game | done | games/rtcw/server/rtcw_campaign_harm.cpp |
| aiev.forced_mg42_unmount | forced_mg42_unmount | the character was pushed off a mounted gun | game | done | games/rtcw/server/rtcw_campaign_mount.hpp (heard as all enemies leave the arc) |
| aiev.player_block | the player's block | the player has an ainame "player" block in the same file; its events run on the player | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |

## AI script actions


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| aiac.gotomarker | gotomarker / runtomarker <targetname> [firetarget [noattack]] [nostop] | run to a marker, optionally firing at a target on the way; waits until arrived unless nostop | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.walktomarker | walktomarker <targetname> [firetarget [noattack]] [nostop] | the same at walking pace | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.crouchtomarker | crouchtomarker <targetname> [firetarget [noattack]] [nostop] | the same crouched | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.gotocast | gotocast / runtocast <ainame> [firetarget [noattack]] | run to another character | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.walktocast | walktocast <ainame> [firetarget [noattack]] | walk to another character | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.crouchtocast | crouchtocast <ainame> [firetarget [noattack]] | crouch-walk to another character | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.followcast | followcast <ainame> | follow another character (an ally following the player) | game | done | games/rtcw/server/rtcw_campaign_frame.cpp (cast_goto, follow_cast) |
| aiac.playsound | playsound <soundname or scriptname> | play a sound or sound-script entry from the character | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.playanim | playanim <animation> [legs/torso/both] [HOLDFRAME] [numLoops/FOREVER] [target] | play an animation from the character's animation script, optionally facing a target | game | done | games/rtcw/server/rtcw_campaign_anims.cpp |
| aiac.clearanim | clearanim | stop a scripted animation | game | done | games/rtcw/server/rtcw_campaign_anims.cpp |
| aiac.wait | wait <duration/FOREVER> [moverange] [facetarget] | wait in place (ms), allowed to drift within a range, facing a target | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.abort_if_loadgame | abort_if_loadgame | stop the block when the level was entered from a saved game | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.trigger | trigger <ainame> <trigger> | fire another character's trigger event (also "player" and "all") | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiac.setammo | setammo <pickupname> <count> | set ammo for a weapon | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.setclip | setclip <weapon name> <count> | set the loaded clip of a weapon | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.selectweapon | selectweapon <pickupname> | switch to a weapon | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.noattack | noattack <duration> | hold fire for a time | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.suggestweapon | suggestweapon <pickupname> | tell the player's client to switch to a weapon (when given one) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp answers it; the original's client passes the word over too |
| aiac.attack | attack [ainame] | attack a given character, or resume attacking | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.givearmor | givearmor <pickupname> or givearmor <type> <amount> | give armor | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.setarmor | setarmor <amount> | set armor | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.giveinventory | giveinventory <pickupname> | give an inventory item or key | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.giveweapon | giveweapon <pickupname> | give a weapon (the player's block gives the player weapons between levels) | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.takeweapon | takeweapon <pickupname or all> | take a weapon away | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.movetype | movetype <walk/run/crouch/default> | set the character's default pace | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.alertentity | alertentity <targetname> | fire an entity's alert (its entity script's alert event) | game | done | games/rtcw/server/rtcw_campaign_host.hpp and rtcw_game_switches.cpp |
| aiac.savegame | savegame [name] | save the game to current or a named slot (the player's block only; an error on a character) | game | not-taken | no campaign level uses it |
| aiac.fireattarget | fireattarget <targetname> [duration] | shoot at an entity for a time | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.godmode | godmode <on/off> | make the character invulnerable | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.accum | accum <buffer_index> <command> <parameter> | eight per-character counters: inc, set, random, bitset, bitreset, abort_if_less_than, abort_if_greater_than, abort_if_not_equal, abort_if_equal, abort_if_bitset, abort_if_not_bitset | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| aiac.spawncast | spawncast <classname> <targetname> <ainame> | spawn a character at a marker | game | not-taken | no campaign level uses it |
| aiac.missionfailed | missionfailed <time> | the mission fails: the failed screen after a delay | game | done | games/rtcw/server/rtcw_campaign.hpp (rtcw_mission_failed), games/rtcw/server/rtcw_passage.cpp |
| aiac.objectivemet | objectivemet / missionsuccess <num_objective> | mark an objective done; when all needed are met the level is won | game | done | games/rtcw/server/rtcw_campaign.cpp (rtcw_mission_objective) |
| aiac.objectivesneeded | objectivesneeded <num_objectives> | how many objectives the level needs | game | done | games/rtcw/server/rtcw_campaign.hpp |
| aiac.noaidamage | noaidamage <on/off> | the character takes no damage from other AI | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiac.print | print <text> | print text to the console (developer aid) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.facetargetangles | facetargetangles <targetname> | turn to a marker's angles | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.resetscript | resetscript | stop the running block and return to idle | game | done | games/rtcw/server/rtcw_campaign_anims.cpp |
| aiac.mount | mount <targetname> | get on a mounted gun | game | done | games/rtcw/server/rtcw_campaign_mount.hpp |
| aiac.unmount | unmount | get off a mounted gun | game | done | games/rtcw/server/rtcw_campaign_mount.hpp |
| aiac.savepersistant | savepersistant <next_mapname> | save the player's state to carry into the next map | game | not-taken | no campaign level uses it: the change of level saves it |
| aiac.changelevel | changelevel <mapname> [exitTime] <persistent> <silent> | end the level and load the next, keeping the player's state if persistent, with or without the stats screen | game | done | games/rtcw/server/rtcw_campaign.hpp, games/rtcw/server/rtcw_passage.cpp, games/rtcw/net/rtcw_serve.hpp rtcw_serve_passage |
| aiac.endgame | endgame | end the campaign (the last level): the engine's end-game command shows the credits | game | not-taken | no campaign level uses it |
| aiac.teleport | teleport <targetname> | move the character (or the player) to a marker | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.foundsecret | foundsecret | count a secret found (the player's block) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.nosight | nosight <duration> | blind the character for a time | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.sight | sight | restore sight | game | done | games/rtcw/server/rtcw_campaign_orders.cpp |
| aiac.noavoid | noavoid | stop avoiding danger | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiac.avoid | avoid | resume avoiding danger | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiac.attrib | attrib <attribute> <value> | set one of the character's attributes (running_speed, aggression, aim_accuracy, ...) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.deny | deny / denyactivate | in an event that may be denied (activate, attacksound, ...) refuse the default response | game | done | games/rtcw/server/rtcw_campaign_frame.cpp, rtcw_campaign_company.cpp |
| aiac.lightningdamage | lightningdamage <on/off> | whether the character takes Tesla damage | game | not-taken | no campaign level uses it |
| aiac.headlook | headlook <ON/OFF> | let the character turn its head toward things | game | done | games/rtcw/server/rtcw_campaign_frame.cpp |
| aiac.backupscript | backupscript | remember the current script position | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| aiac.restorescript | restorescript | return to the remembered position | game | done | games/rtcw/server/rtcw_script_run.hpp, games/rtcw/server/rtcw_campaign_host.hpp |
| aiac.statetype | statetype <alert/relaxed> | force the alert state to alert or relaxed | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.knockback | knockback <ON/OFF> | whether hits push the character | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.zoom | zoom <ON/OFF> | the character's sniper zoom (sight range) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.parachute | parachute <ON/OFF> | the parachute descent animation state | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.cigarette | cigarette <ON/OFF> | show or hide the character's cigarette | game | done | `games/rtcw/server/rtcw_campaign_scene.cpp`; its smoke `games/rtcw/client/rtcw_wisps` |
| aiac.startcam | startcam <camera filename> / startcamblack | play a scripted camera (cutscene), optionally from black | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.stopcam | stopcam | end the scripted camera | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.entityscriptname | entityscriptname <file> | load a different entity script for the next level | game | not-taken | no campaign level uses it |
| aiac.aiscriptname | aiscriptname <file> | load a different AI script for the next level | game | not-taken | no campaign level uses it |
| aiac.sethealth | sethealth <amount> | set the character's health | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.notarget | notarget ON/OFF | other characters ignore this one | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.cvar | cvar <cvarName> <cvarValue> | set a cvar (used for menu and level flags) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by games/rtcw/net/rtcw_serve.cpp; the scripts set g_episode alone |
| aiac.mu_start | mu_start <musicfile> <fadeuptime> | start music with a fade in | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.mu_play | mu_play <musicfile> [fadeup time] | play music now | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.mu_stop | mu_stop <fadetime> | stop the music with a fade | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.mu_fade | mu_fade <targetvol> <fadetime> | fade the music to a volume | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.mu_queue | mu_queue <musicfile> | music to start when the current one ends | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| aiac.explicit_routing | explicit_routing <on/off> | route only along markers given by the script | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.lockplayer | lockplayer <ON/OFF> | freeze the player's controls (during a scripted scene) | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.anim_condition | anim_condition <condition> <string> | set an animation-script condition on the character | game | done | games/rtcw/server/rtcw_campaign_anims.cpp |
| aiac.pushaway | pushaway <ainame> | shove another character out of the way | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| aiac.catchfire | catchfire | set the character alight | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |

## Save game


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| save.cmd | savegame <name> | the server command saves to save/<name>.svg (extension stripped); "current" is refused as reserved; refused while a level change or a load is pending | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| save.load | loading a save | the engine's loadgame copies the chosen file to save/current.svg and restarts the map; the game then reads current.svg over the freshly spawned level | game | done | games/rtcw/server/rtcw_save.cpp and games/rtcw/net/rtcw_serve.hpp (rtcw_serve_saved); its page is the menus' row |
| save.names | slot names | letters and digits only; any other character is refused with a console line | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| save.version | save version 18 | the file starts with its version; 13, 14, 15 and 17 still load (17 with a warning), anything else is refused | game | done | games/rtcw/server/rtcw_save.hpp (our own versions; the original's files are not read) |
| save.header | header | the map name, the level time, the episode number, a description string (map in capitals, the svg_timestring and svg_healthstring labels with the play time and health), the real date and time | game | done | games/rtcw/server/rtcw_save.hpp (map, clock, skill, title, play time, date, health, episode) |
| save.music | music | the current music track is saved and restarted on load | game | done | games/rtcw/server/rtcw_game_movers.cpp keeps the track, rtcw_opening.cpp starts it again |
| save.fog | fog | the level's current fog settings are saved and reapplied on load (through r_savegameFogColor) | game | done | games/rtcw/server/rtcw_save.hpp (the numbered texts) |
| save.skill | skill | the game skill is saved and restored on load | game | done | games/rtcw/server/rtcw_save.hpp |
| save.entities | every entity | every in-use entity is written whole, pointers turned into entity numbers, client numbers, strings and function names; refused if a function has no name | game | done | games/rtcw/server/rtcw_save_rules.hpp |
| save.clients | the player and AI clients | every connected client's state is written with its pending events cleared; on load the player's weapon is reselected and the client restarted | game | done | games/rtcw/server/rtcw_save_rules.hpp |
| save.caststates | AI states | every character's AI state (its script position, attributes, memory) is written | game | done | games/rtcw/server/rtcw_save_campaign.hpp |
| save.encoding | zero-run packing | each entity and client block is packed by runs of zero and non-zero bytes | game | not-taken | our design: the engine's save file |
| save.checks | write checks | written to a temporary file, the byte count checked, then renamed; a short write stops the game with the disk-space message | game | done | engine/save (checksums, a slot replaced only by a whole file) |
| save.loadfix | state rebuilt on load | area portals reopened for open doors, AAS blocking reapplied, tag connections redone, the camera and the met objectives (g_objectiveN) restored, g_episode set | game | done | games/rtcw/server/rtcw_save.hpp (portals; the cameras and the episode come with the level's end) |
| save.playtime | play time and attempts | the total play time is saved; each load counts one more attempt (g_attempts) | game | done | games/rtcw/server/rtcw_save.hpp |
| save.current | save/current.svg | the start-of-level save written after the briefing (unless a cutscene is playing) and the one a death reloads | game | done | games/rtcw/server/rtcw_opening.cpp |
| save.autosave_map | save/autosave/<map>.svg | written at level start after the playerstart event runs, before any camera plays | game | done | games/rtcw/server/rtcw_opening.cpp |
| save.target_autosave | target_autosave | a map entity that writes autosave.svg when used | game | not-taken | no campaign map has one |
| save.script | script savegame | the player's AI script can save to current or a named slot | game | not-taken | no campaign level asks for one |
| save.dead | no save when dead | saving while the player is dead does nothing; multiplayer never saves | game | done | games/rtcw/server/rtcw_save.hpp |
| save.death_reload | death reloads | when the player dies the screen fades, the sound fades over 6 s, then the map restarts and current.svg is loaded | game | done | games/rtcw/server/rtcw_opening.cpp, games/rtcw/net/rtcw_serve.hpp rtcw_serve_passage |
| save.persistent | carried between levels | save/current.psw holds the next map's name, a random id (the persid cvar) and the player's health, weapon, ammo, clips, stats, persistent values, weapons owned, powerups, inventory and holding; read when that map starts, then the start save is written | game | done | games/rtcw/server/rtcw_passage.cpp (handed over in memory; holding is not in our player state) |
| save.reload_states | load states | g_reloading (read-only) and savegame_loading tell the game and client a load is under way; the world and the player hold still meanwhile | game | done | games/rtcw/server/rtcw_save.hpp (RtcwGameRules::held) |

## Prints and messages


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| msg.gamesaved | cp gamesaved | after a successful save; the client shows the localised "game saved" text | game | done | games/rtcw/server/rtcw_opening.cpp; the client's words are its own rows |
| msg.reserved | "sorry, '%s' is a reserved savegame name.  please use another name." | savegame current refused | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| msg.savesyntax | "syntax: savegame <name>" | savegame with no name | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| msg.unabletosave | "Unable to save game." | the save failed | game | done | games/rtcw/server/rtcw_opening.cpp: a level that cannot be saved is said on the console; the file is the host's to write |
| msg.diskspace | "Unable to save game.\n\nPlease check that you have at least 5mb free of disk space in your home directory." | a short write stops the game (another wording on Windows: "Insufficient free disk space...") | game | done | games/rtcw/server/rtcw_opening.cpp: a level that cannot be saved is said on the console; the file is the host's to write |
| msg.badname | "G_SaveGame: '%s'.  Invalid character (%c) in filename. Must use alphanumeric characters only." | an illegal slot name | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_save_ordered), the reason in our words on the console |
| msg.loaderrors | load errors | "savegame '%s' not found", "savegame '%s' is wrong version (%i, should be %i)", "WARNING: backward compatibility, loading a version 17 saved game." | game | done | games/rtcw/server/rtcw_save.cpp, in our words |
| msg.missionfail | cp missionfail<n> | the mission-failed centre text by reason number, with the l_failed_1 music and a fade | game | done | games/rtcw/server/rtcw_passage.cpp |
| msg.objectivesnotcomplete | cp objectivesnotcomplete | trying to leave with objectives left | game | done | games/rtcw/server/rtcw_passage.cpp |
| msg.secretarea | cp secretarea | a secret found | game | done | games/rtcw/server/rtcw_campaign_scene.cpp |
| msg.youGotMail | objective notice | an objective met sets cg_youGotMail 2: the notebook icon flashes (not with nodisplay) | game | done | see cvar.cg_youGotMail |
| msg.dynamite_timer | dp <seconds> | the dynamite's seconds left, sent to the one who armed it | game | done | games/rtcw/server/rtcw_game_missiles.cpp |
| msg.cheats | "Cheats are not enabled on this server." | a cheat command without cheats | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.alive | "You must be alive to use this command." | a cheat command while dead | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.toggles | godmode / nofatigue / notarget / noclip ON, OFF | the cheat toggles' replies | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.unknowncmd | "unknown cmd %s" | an unknown client command | game | done | games/rtcw/server/rtcw_game_rules.cpp (rtcw_rules_typed) |
| msg.setviewpos | "usage: setviewpos x y z yaw" | setviewpos misused | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.where | where | the player's origin printed | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.connected | "%s connected" / "%s entered the game" / "%s renamed to %s" | the player's join lines (not for AI characters) | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.server_cvar | "Server: %s changed to %s" | a server-info cvar marked to announce changed | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.say | "server: %s" | the server console's say | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.target_print | target_print | centre text from a map entity, to the activator or everyone | game | not-taken | no campaign map has one |
| msg.announce | entity script wm_announce | centre text from an entity script | game | not-taken | never used in single player |
| msg.aiprint | AI script print | console text from an AI script | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| msg.music | music commands | mu_start, mu_play, mu_stop, mu_fade, mu_queue and snd_fade sent to the client by scripts, loads and level ends | game | done | games/rtcw/server/rtcw_campaign_scene.cpp, told by rtcw_game_movers.cpp |
| msg.cameras | startCam / startCamblack / stopCam / stopCamblack | the scripted-camera commands sent to the client | game | done | games/rtcw/server/rtcw_game_camera.cpp and games/rtcw/defs/rtcw_scene_watch.cpp |
| msg.rockandroll | rockandroll | sent when the level has loaded: the briefing shows its continue arrow | game | done | games/rtcw/server/rtcw_opening.cpp, as the level begins |
| msg.mvspd | mvspd <model> | the player model's movement speeds sent to the client | game | not-taken | the server reads the characters' animations itself, their speeds with them |
| msg.addToBuild | addToBuild <file> | a script's sound or model names to precache, sent to the client while scripts are parsed | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| msg.clientLevelShot | clientLevelShot | the levelshot command's reply | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| msg.obituary | obituary event | each death sends an obituary event with killer, victim and means; the log line "Kill: ..."; the client prints it (single player shows none for AI) | game | done | games/rtcw/server/rtcw_game_harm.cpp |
| msg.mod_names | means of death | the death means list: unknown, knife, stealth knife, luger, colt, MP40, Thompson, Sten, Mauser, sniper rifle, Garand, snooper, silencer, akimbo, BAR, FG42 and its scope, Panzerfaust, Venom, flamethrower, Tesla, grenades, mortar, kicked, crush, falling, water, lava, telefrag, trigger hurt, zombie attacks, loper attacks, bat, rocket and many more | game | done | games/rtcw/defs/rtcw_sp_weapons.hpp (the causes by number) |
| msg.script_errors | "AI Scripting: ..." / "G_Scripting: ..." | script parse and syntax errors stop the game with the action's syntax line; some print a warning instead | game | done | games/rtcw/server/rtcw_game_rules.cpp says each on the host's console; the level goes on |
| msg.inactivity | "Ten seconds until inactivity drop!" / "Dropped due to inactivity" | g_inactivity's warning and drop | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.vote | vote lines | "Voting not allowed here.", "A vote is already in progress.", "You have called the maximum number of votes.", "Invalid vote string.", "%s called a vote.", "No vote in progress.", "Vote already cast.", "Vote cast.", "Vote passed.", "Vote failed." | game | not-taken | never shown in single player |
| msg.limits | limit lines | "Timelimit hit.", "%s hit the fraglimit.", "Red/Blue hit the fraglimit.", "Red/Blue hit the capturelimit." | game | not-taken | never shown in single player |
| msg.teams | team lines | "joined the red team." and the like, "Blue team" ... from the team command | game | not-taken | never shown in single player |
| msg.ipfilter | IP filter lines | "Bad filter address: %s", "IP filter list is full", "Usage:  addip <ip-mask>", "Usage:  sv removeip <ip-mask>", "Removed.", "Didn't find %s." | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.clients | client lookup lines | "Bad client slot: %i", "Client %i is not active", "User %s is not on the server", "Client %i is not connected" | game | not-taken | alone: docs/goals/M77h.md § What the campaign leaves out |
| msg.entitylist | entitylist | the server command prints every entity's number, type and classname | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| msg.kills | kill count | a developer command prints "kills %i/%i nazis %i/%i monsters %i/%i" | game | done | games/rtcw/server/rtcw_game_cheats.cpp |
| msg.items_registered | "%i items registered" | printed at level start | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |
| msg.startsolid | "FinishSpawningItem: %s startsolid at %s" | an item placed inside a wall | game | not-taken | a maker's tool: docs/goals/M77h.md § What the campaign leaves out |

## Level end


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
| --- | --- | --- | --- | --- | --- |
| end.objectives_needed | objectives needed | a script sets how many objectives the level has (up to 8) | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwMission::needed) |
| end.objective_met | objective met | sets the objective's bit on the player and g_objectiveN to 1 (read-only cvar the notebook reads); held while the player is dead | game | done | games/rtcw/server/rtcw_campaign.cpp |
| end.exit_trigger | exit brush | an ai_trigger with ainame player and target endmap: looking at it shows the exit hint when every objective is met, the no-exit hint otherwise | game | done | games/rtcw/server/rtcw_game_hints.cpp, the figures sent as it is looked at |
| end.changelevel | changelevel | refused with objectivesnotcomplete if objectives are left; else optionally saves the persistent state, plays the l_complete_1 music unless silent, fades screen and sound over the exit time (8 s by default), freezes the player, then starts the next map with spmap (spdevmap with cheats) | game | done | games/rtcw/server/rtcw_campaign.hpp, games/rtcw/server/rtcw_passage.cpp |
| end.gamefinished | changelevel gamefinished | the keyword that ends the campaign: no objective check, no music, then the engine's end-game (credits) | game | done | games/rtcw/server/rtcw_campaign.hpp (credits: no objective check, no music) |
| end.endgame | endgame | the same end of the campaign straight away | game | not-taken | no campaign level uses it |
| end.missionfailed | mission failed | fail music, fade over the given seconds, the failure text, then the map restarts and the last save loads; the player may still look and move | game | done | games/rtcw/server/rtcw_campaign.hpp, games/rtcw/server/rtcw_passage.cpp, games/rtcw/net/rtcw_serve.hpp rtcw_serve_passage |
| end.stats | mission stats | a config string the client's stats screen reads: hours, minutes and seconds played, objectives met of needed, secrets found of total, treasure found of total, attempts | game | done | games/rtcw/server/rtcw_campaign.hpp (rtcw_mission_stats: the line and whether the level can be left) |
| end.stats_freeze | stats screen freeze | while g_missionStats holds a value the player's movement and buttons are ignored | game | done | games/rtcw/server/rtcw_opening.cpp (rtcw_held_command) |
| end.secrets | secrets | each foundsecret in the AI scripts adds one to the level's total when parsed; running it counts one found | game | done | games/rtcw/server/rtcw_campaign.cpp and rtcw_campaign_scene.cpp |
| end.treasure | treasure | each treasure item placed adds one to the total; picking one up counts one found | game | done | games/rtcw/server/rtcw_campaign.hpp counts the treasure placed, games/rtcw/server/rtcw_game_items.hpp the found |
| end.playtime | play time | the player's time on the level, aged each save and stats update, kept across loads (g_totalPlayTime) and reset on a new level | game | done | games/rtcw/server/rtcw_save.hpp |
| end.attempts | attempts | starts at 1 on a new level, one more for each load | game | done | games/rtcw/server/rtcw_save.hpp |
| end.reload_states | reload states | g_reloading's states: next map waiting, next map, failed, end game; checked each frame after the delay | game | done | games/rtcw/server/rtcw_campaign.hpp (RtcwLeaving and rtcw_mission_tick, the mark cleared 1100 ms after a load) |
| end.episode | episode | g_episode follows the player's mission level for the notebook's debriefing tabs | game | done | kept with the scene's settings and in a save's head (games/rtcw/server/rtcw_save.cpp), told by games/rtcw/net/rtcw_serve.cpp |
| end.intermission | multiplayer intermission | the Quake III-style intermission, scoreboard and limits are built in but never run in single player | game | not-taken | never runs in single player |
