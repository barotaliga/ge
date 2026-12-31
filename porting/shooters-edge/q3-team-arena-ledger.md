# Quake III Team Arena ledger: what the mission pack adds over the base game

Reference: repository niclaslindstedt/quake3 (the game's source, built with the mission pack's
switch on, and the menu code under `code/ui/`), and the pack's own files (Team Arena 1.27g plus
the 1.32 point release: `missionpack/pak0`-`pak3.pk3`), read 2026-12-10. Our tree: origin/main at
c18677023 (PR 2311). Row M96 (`docs/goals/M96.md`).

Only what the pack adds is listed; the base game's ledgers (`q3-ledger-*.md`) hold the rest. A row
is graded for a player who has the pack installed:

- `done`: ours does the same. With the pack, its own compiled modules run (M96b menus and HUD,
  M96c rules), so a row done through them says `hosted`; the note names where our C++ stands.
- `missing`: ours lacks it or differs where a player would notice; the note starts with its rank
  (1 noticed at once, 2 sometimes, 3 rare or cosmetic) and the row that owns it.
- `not-taken`: no meaning in our program, or a doc of ours decides it.

## Totals

`make ledger` counts the rows (`porting/ledger-count.mjs`); no total is kept here by hand.

Starting missing count, 2026-12-10, against main c18677023: 9 (1 at rank 1, 5 at rank 2, 3 at
rank 3).

## Taking it in

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| take.folder | `missionpack` | the pack is a mod folder over the base game, its first pack known by size and digest | done | M96a: `kQ3Packs` in games/shooters_edge/classic/content/profile.hpp; import.cpp takes it in beside the base game |
| take.menu-row | TEAM ARENA on the main menu | a main-menu row shown only when the folder is installed; picking it runs the game with the pack | done | M96a: games/q3/menu/q3_pages.cpp `pack_missionpack`, menu/game_menu.cpp `start_pack` |
| take.rules | which rules play the pack | our C++ rules of its game by default (maintainer's choice, 2026-12-10); a server setting hosts the pack's own compiled rules instead | done | `sv_packrules` (window: client/listen/lobby_console.cpp, GameContent `pack_module`; dedicated: games/q3/net/q3_dedicated.cpp `kRules`); `q3_team_arena_folder` turns `Q3Settings::team_arena` on (games/q3/server/q3_module.cpp); test `team_arenas_folder_plays_its_game_on_our_rules_unless_its_own_module_is_handed_over` |
| take.point-release | `pak1`-`pak3.pk3` | the point releases' packs layered over the first, the last one's modules winning | done | the content layer's load order of a mod folder |

## Game types

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| gt.oneflag | `g_gametype 5` One Flag | one neutral flag in the middle, carried to the other team's base to score | done | hosted: `se-q3-mod-bots --set="g_gametype 5"` scores on mpteam1. Our C++ rules: games/shooters_edge/games/q3/server/q3_team.cpp (`Q3Settings::team_arena`, test `the_one_flag_is_taken_dropped_taken_again_and_scored_at_the_other_base`) |
| gt.overload | `g_gametype 6` Overload | each base has an obelisk with health; destroying the other team's scores, then it comes back | done | hosted: scores on mpteam1 (360 s, 1-0). Our C++ rules (M96d): games/q3/server/q3_obelisks.cpp, Team Arena's points table (`q3_team_points`) |
| gt.harvester | `g_gametype 7` Harvester | a killed player leaves a skull at the middle generator; skulls of the other team taken to its obelisk score | done | hosted: scores on mpteam1 (120 s, 1-2). Our C++ rules (M96d): games/q3/server/q3_obelisks.cpp (cubes from the middle, gathered, brought in; skull carrier bonus) |
| gt.ctf-pack | CTF on the pack's maps | the base game's capture the flag played on its new maps and its remakes (`mpq3ctf1`-`4`) | done | hosted |
| gt.browser | the game types in the browser and the server's info | the server says which of the new types it plays; the browser names them | done | the server's info carries `g_gametype` 5-7; the browser's game column names them (games/q3/menu/q3_look.cpp `q3_server_game`), the server list's mode reads `oneflag`, `overload`, `harvester` (games/q3/net/q3_list.cpp), the dedicated server's status says the same (q3_dedicated.cpp), the loading screen names them; tests shooters_edge_q3_browse_test, shooters_edge_q3_loading_test |

## Weapons

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| wp.nailgun | `weapon_nailgun` | a spread of nails that pass through, slow-ish | done | hosted; our C++ rules too (`q3_fire_nails`: 15 nails round the aim, each its own speed). Remix role: M96d |
| wp.prox | `weapon_prox_launcher` | mines that stick to walls and players and burst when someone comes near | done | hosted; our C++ rules too (`q3_team_arena_arms.cpp`: stick, arm, watch, burst, on a player, owner's side spared). Carried by movers: a mine stuck on a door, lift or train rides with it (its watched room too; the original leaves the room behind) and goes off where it has no room, any other goes off when a mover crushes it (`q3_mine_meets_mover`, test `a_mine_stuck_on_a_door_rides_with_it`) |
| wp.chaingun | `weapon_chaingun` | a bullet hose that spins up as it is held | done | hosted; our C++ rules too (a bullet every 30 ms, spread 600; the spin is the client's look, M96e) |
| wp.prox-timeout | `g_proxMineTimeout 20000` | how long a mine waits before it bursts on its own | done | hosted; our rules bind it (`g_proxminetimeout`) |
| wp.look | the new weapons' models, flashes, trails and marks | the figures and effects drawn for them | done | hosted cgame. Our C++ look: the client reads Team Arena's item rows (`q3_items(true)`), so the new weapons, items and cubes lie on the map, the weapons are held and their flash lights, nails and mines fly (`q3_things.cpp`; a blue mine its own model, one at rest by its own turn); nails trail their own puffs and the mine the grenade's smoke (`q3_effect_meshes.cpp`), a nail marks a hole and a mine bursts as a grenade on walls and bodies (`q3_effects.cpp`); every shot, end, mine stick and wake heard, the chaingun hums while it spins and winds down when let go (`q3_event_sounds.cpp`, `q3_demo_play.cpp`) |

## Items, holdables and powerups

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| it.kamikaze | `holdable_kamikaze` | a held charge: used (or on death) it blows up everything around | done | hosted. Our C++: M96d (`q3_team_arena_holdables.cpp`: the blast's two rings, the earthquake, the dead holder's timer carried by his body) |
| it.invuln | `holdable_invulnerability` | a held sphere that stops all harm for a while; shots bounce off | done | hosted. Our C++: M96d (`q3_team_arena_holdables.cpp`: held still, unharmed, the ripple, widened where it traps nobody, a mine on its holder juiced in 2 s); shots and missiles glance off it (`q3_team_arena_sphere.cpp`: bullets, pellets, the lightning and the rail go on from where they met it, missiles but mines bounce off whole and pass its holder from then on) |
| it.portal | `holdable_portal` | a held pair of gates (dropped first, then used to go back) | done | hosted (deathmatch maps place none). Our C++: M96d (`q3_team_arena_holdables.cpp`: way out, way in a second later, the carried flag dropped, death once the way out is broken) |
| it.scout | `item_scout` | a powerup kept until death: faster, fires faster, no armour | done | hosted; our C++ rules too (`q3_team_arena_powers.cpp`: speed and refire ×1.5, armour taken and refused). The persistent stat sits in a slot of its own (7); Team Arena's own client reads it at 2, so a served view moves it there (games/q3/net/q3_serve.cpp `q3_serve_view`, test `team_arenas_clients_read_the_persistent_power_third_and_the_rest_one_slot_on`) |
| it.guard | `item_guard` | kept until death: health regenerates up to 200, more health | done | hosted; our C++ rules too (most health and armour doubled by the handicap, regrowth toward the handicap, dealt damage at the handicap) |
| it.doubler | `item_doubler` | kept until death: double damage | done | hosted; our C++ rules too (every shot's damage ×2, on top of the quad) |
| it.ammoregen | `item_ammoregen` | kept until death: ammunition comes back, fires faster | done | hosted; our C++ rules too (each weapon's rounds grown back on its own clock, refire as haste) |
| it.ammo | `ammo_nails`, `ammo_mines`, `ammo_belt` | the new weapons' ammunition | done | hosted |
| it.neutralflag | `team_CTF_neutralflag` | One Flag's flag | done | hosted; our C++: Team Arena's rows of games/shooters_edge/games/q3/defs/q3_items.cpp (`q3_items(true)`) |
| it.cubes | `item_redcube`, `item_bluecube` | Harvester's skulls | done | hosted; ours: `q3_toss_cubes`, `q3_drop_cubes`, `q3_team_pickup` |
| it.obelisks | `team_redobelisk`, `team_blueobelisk`, `team_neutralobelisk` | Overload's targets, Harvester's skull generator and goals | done | hosted; ours: `q3_sp_obelisk` |
| it.roles | the new items as roles for remix | each new weapon and item given a role so remix can swap it | done | games/q3/defs/q3_item_roles.hpp: the nailgun a scatter, the chaingun the heavy rapid weapon, the proximity launcher a lobber, their ammunition, invulnerability the invulnerable role; the kamikaze, the persistent powerups and the cubes have no other game's place and stay or drop as haste does; test classic_q3_item_roles_test |

## Rules' settings

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| cvar.g_obeliskhealth | `g_obeliskHealth 2500` | an obelisk's health | done | hosted; ours: games/q3/server/q3_team_arena_settings.cpp |
| cvar.g_obeliskregenperiod | `g_obeliskRegenPeriod 1` | seconds between an obelisk's heals | done | hosted; ours: games/q3/server/q3_team_arena_settings.cpp |
| cvar.g_obeliskregenamount | `g_obeliskRegenAmount 15` | health healed each time | done | hosted; ours: games/q3/server/q3_team_arena_settings.cpp |
| cvar.g_obeliskrespawndelay | `g_obeliskRespawnDelay 10` | seconds before a destroyed obelisk comes back | done | hosted; ours: games/q3/server/q3_team_arena_settings.cpp |
| cvar.g_cubetimeout | `g_cubeTimeout 30` | seconds a skull lies before it goes | done | hosted; ours: games/q3/server/q3_team_arena_settings.cpp |
| cvar.g_redteam | `g_redteam Stroggs`, `g_blueteam Pagans` | the teams' names, and their skins and colours | done | hosted (rules and HUD). Our rules state both in the server info (q3_team_arena_settings.cpp) and our client dresses the figures by them (look.figures). The world's team materials swap with them: see look.remap |
| cvar.g_enabledust | `g_enableDust 0`, `g_enableBreath 0` | dust kicked up and breath in the cold on the terrain maps | done | hosted |

## Bots

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| bots.files | `botfiles/` of the pack | its bots' characters, items, weapons and team chat for the new game types | done | hosted: read through the bots' library (kits/gen3/mod_bots.cpp) |
| bots.addbot | `addbot` and `bot_minplayers` with the pack's rules | its rules seat its bots | done | lab: `se-q3-mod-bots`; the dedicated server puts the rules' `addbot` back to their console (games/q3/net/q3_dedicated.cpp `drain`, M96c) |
| bots.team-types | bots playing One Flag, Overload and Harvester | goals for the flag, the obelisks and the skulls | done | hosted: all three score on mpteam1 |
| bots.ours | the pack's game types with our C++ bots on our C++ rules | | done | games/shooters_edge/games/q3/server/q3_brain_arena.cpp (goals, held items), q3_brain_plans.cpp (the leader's orders); lab `se-q3-brain --folder=missionpack`, test `team_arenas_leader_splits_its_team_by_the_one_flag_and_the_obelisks` |
| bots.mines | bots walk round an enemy's prox mines and shoot clear those in the way; a body still wearing the Kamikaze shot to pieces | | done | games/shooters_edge/games/q3/server/q3_brain_mines.cpp; the nailgun, chaingun and prox launcher are brain rows (chat names, button order). Improvement: in a free-for-all every mine is walked round (they go off on anyone, the owner too) |
| bots.dedicated | our bots on the pack's game types on the dedicated server | | done | lab `se-q3-serve-bots --root=<install> --mod=missionpack --map=mpteam1 --set="g_gametype 5"` (a network client beside them, team points reported) |

## Menus

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| menu.scripts | `ui/*.menu` read through the preprocessor | every page a script: items, rectangles, actions, colours | done | M96b: games/q3/server/q3_module_core `load_source`, `read_source_token` |
| menu.fonts | `fonts/fontImage_<size>.dat` | the pack's three letter sets | done | M96b: kits/gen3/screen_module `register_font` |
| menu.pointer | the pages driven by the pointer | an item answers a key only under the pointer, so the mouse drives them | done | the window passes the mouse (games/q3/client/q3_hosted_menus.cpp); lab `se-q3-ui --keys=at:x:y,MOUSE1` |
| menu.films | the menu's films (`cinematic` items, the intro) | short RoQ films played in the pages | done | hosted: the film calls of both modules answered (kits/gen3/films.cpp: 30 pictures a second by the wall clock, looping, one decoder a film), drawn untinted over their square (q3_cgame_draw.cpp); lab `se-q3-ui` over the pack: the main menu's intro in its window, Start Server's map film |
| menu.stages | menu pictures of several stages | the main menu's back layers: a scan-line detail scaling what is below by twice its colour, a filter darkening, a second added stage pulsing | done | kits/gen3/stages.cpp: a picture of several (or moving, or pulsing) stages is drawn stage by stage, each its own box on the 2D layer's blend modes (multiply, twice-colour, add, over), its waves, slides, scales and turns by the clock, clipped to its square; tests gen3_stages_test and shooters_edge_q3_hud_draw_test; lab `se-q3-ui` over the pack: the main menu beside the original's |
| menu.start | the Start Server page's match | the page sets the game type, the teams and the limits, runs `map` and then an `addbot` for each bot slot | done | M96c: the match is played on the game's server program (games/q3/client/q3_menu_match.cpp: the page's rules on the map's line, its `addbot` lines on the server's console; client/listen/host_dedicated.cpp passes the pack's folder as `--mod`); played from the window: One Flag, Overload, Harvester, Capture the Flag on mpteam1 |
| menu.cdkey | the CD key page | | not-taken | our design: no CD keys (the base game's ledger) |
| menu.servers | the pack's browser pages | LAN, internet and favourite servers | not-taken | our design: hosted menus leave the server lists to ours (q3-hosted-mod-modules) |

## HUD

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| hud.scripts | `cg_hudFiles ui/hud.txt` | the HUD as menu scripts | done | M96b: hosted cgame draws `ui/hud.menu` |
| hud.numbers | health, ammunition and armour numbers | drawn under a screen overlay that adds its light | done | M96b: a HUD picture whose script's first stage adds (`dst` one) is drawn with `ui::Blend::add` (games/q3/client/q3_hud_draw `adds_onto`, q3_cgame_draw) |
| hud.orders | team orders and taunts (`nextOrder`, `confirmOrder`, `taskOffense` ... `tauntPraise`) | commands to tell bots and team mates what to do | done | hosted cgame commands |
| hud.selected | `cg_currentSelectedPlayer` | the team mate the HUD shows and orders go to | done | hosted |
| hud.loadhud | `loadhud` | read the HUD scripts again | done | hosted |

## Look

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| look.remap | `remapShader` and the shader-state config string | the rules swap one map material for another (mpteam1's `targetShaderName`, the teams' colours) | done | games/shooters_edge/classic/app/q3_map_places.cpp (q3_swap_targets, q3_swap_sources, q3_read_swaps, q3_swap_rows), kits/bsp/app/material_draw.cpp (MaterialView::swaps). The modern look keeps a swappable texture's runs in the stages it plays over its frame (none of their own drawn) and draws what a swap puts there (client/world/world_materials.cpp): mpteam1's base lights turn on and off in every look. Our rules repaint the team textures with each side's team picture as a level starts (q3_swap_team_textures, q3_pool.cpp), so the banners wear the dim team emblem the original shows (`se-q3-world --game=missionpack --map=mpteam1 --rules=1 --orig=...` 99.99% within 4 levels with a banner in view; before, the default fist showed) |
| look.terrain | the terrain maps' blended surfaces (`mpterra1`-`3`) | ground painted by several pictures blended by height | done | M96e: the classic look's materials draw them; `se-q3-world --game=missionpack --map=mpterra1` against the original's frame from the same eye |
| look.obelisk | obelisks, skull generator, skulls | the game types' models and their effects | done | hosted cgame; our C++ look: games/q3/client/q3_team_bases.cpp (flag stands, Overload's obelisk by health and state, Harvester's generators); the cubes as items |
| look.powers | the powers and holdables on players, and what their events leave | persistent powers worn over the torso, the kamikaze's circling skulls, the invulnerability sphere, a used medkit's cross; the kamikaze's blast, a sphere's hit and juiced holder, a destroyed obelisk's blast, with their sounds | done | M96e: games/q3/client/q3_team_arena_looks.cpp (worn pieces, skulls, the sphere growing and shrinking, the blast's waves and ball, the hit, the juiced swelling), games/q3/client/q3_effects.cpp (q3_kamikaze_look, q3_juiced_look, the events' lives; a juiced holder bursts into pieces), games/q3/client/q3_event_sounds.cpp and games/q3/defs/q3_voice.cpp (struck obelisk and sphere, the blast near and far, the fall back in, a base under attack). `se-q3-world --game=missionpack --figure=sarge --act="give Guard; give Kamikaze \| wait"` 93.9% within 4 levels of the original's frame, `--act="give Invulnerability \| +button2"` 93.1% (the figure's outline apart); `--arena=blast:1200,hit:300,juiced:4000,obelisk:200` stages the blasts. A medkit used shows its cross rising through its user |
| look.films | `videoMap` | the arenas' screens play looping RoQ films (mpteam1's, mpteam3's, mpteam6's) | done | M96e: kits/bsp/app/material_scene.cpp gives each film a picture row from its first frame, games/shooters_edge/client/world/world_films.cpp steps it by the clock and writes each frame over it (`show_video_frame`); `se-q3-world --game=missionpack --map=mpteam1 --orig=<the original's frame>` 99.3% within 4 levels with the screen in view (it was drawn white) |
| look.figures | the pack's figures and team skins | new characters, team-coloured skins by `g_redteam`/`g_blueteam` | done | hosted cgame. Our C++ look (M96e): a player's whole figure (body, `hmodel` head, side, the team named by the server's `g_redteam`/`g_blueteam`) is read as one line (`q3_figure_key`); skins are looked for in the team's folder first (`james/Stroggs/`), a team lacking one is dressed as the side's default team (Stroggs, Pagans), and a team game's missing figure is james with the `*james` head (sarge without the pack's files). `se-q3-world --game=missionpack --figure="james/default\|*james/default\|red\|Stroggs"` matches the original's red Stroggs and blue Intruders/Pagans figures |

## Maps

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| map.team | `mpteam1`-`8` | the team maps every game type plays | done | read and played (mpteam1 checked in every type) |
| map.terra | `mpterra1`-`3` | the outdoor maps | done | read, drawn and played by two bots each (`se-q3-brain --folder=missionpack --map=mpterra1`) |
| map.remakes | `mpq3ctf1`-`4`, `mpq3tourney6`, `mptourney1`-`4` | remakes and duel maps | done | each played by two bots (`se-q3-brain --folder=missionpack --map=<name>`): every one scores |
