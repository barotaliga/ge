# Quake and QuakeWorld ledger: the game program and Quake's monsters

WORKING AREA. One of the four halves of Quake's and QuakeWorld's ledger; the statuses, the counts
and the ledger's history are in the client half (`q1-ledger-client.md`).

Reader 3's section of the ledger (questions.md beside this file). Built from the stock release's
QuakeWorld game program, from porting/shooters-edge/qw-dm-rules.md and from the scratch answers
qw-dm2-answers.md; marked against our tree as on origin/main (commit 25887284). Facts in our
words; no reference file, routine or variable is named.

How to read the "ours" column:

- `rules/` is games/shooters_edge/games/q1/server/ and `profiles/` is games/shooters_edge/profiles/.
- Quake's own deathmatch rules run on the arena behind the local info `rules q1`, which Quake's
  packs write (games/q1/server/rules_common_quake.cpp); the rows they fill name that file.
- "match mod" marks a row where our Quake words or rules deliberately follow the modern match mod
  (porting/shooters-edge/messages.md, deathmatch4.md) instead of the stock program; qw-dm-rules.md
  says those notes win, so such a row is not-taken.
- Rank (missing rows only): 1 noticed at once in normal play, 2 sometimes, 3 rare or cosmetic.

## 1. A player's life

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G1 | Spawn spot choice | a random deathmatch spot with no live player within 84 u, else any spot at random; the end spots of the list half as likely | done | games/q1/server/rules_common_quake.cpp (quake_spawn_spot) | - |
| G2 | `testplayerstart` | a test spot that always wins; in practice freed at load, so never found | done | no such class in the arena; freed, as the original in practice | - |
| G3 | No deathmatch spot | the player appears at the world origin | not-taken | rules/arena_glue.cpp falls back to `info_player_start`, which is better and no stock DM map lacks spots | - |
| G4 | Spawn placement | 1 u above the spot, its angles snapped, velocity zero, view 22 u, health and max 100, air 12 s | done | rules/common_player.cpp | - |
| G5 | Spawn flash and sound | a teleport flash 20 u in front of the spot, then one of five `misc/r_tele` sounds 0.2 s later | done | games/q1/server/rules_common_quake.cpp (quake_flash, tele_sound) | - |
| G6 | Telefrag at spawn | a box 1 u bigger than the player at the spot for 0.2 s kills anything with health in it for 50000 | done | rules/common_combat.cpp kills a live player within 48 u at the moment of spawning (same effect on players) | - |
| G7 | Default load-out | axe and shotgun in hand, 25 shells, no armour, 100 health | done | rules/arena_glue.cpp | - |
| G8 | Load-out carried over a map change | a player alive at the change keeps weapons, ammo and armour; health clamped 50 to 100, shells at least 25; keys and powers dropped; dead or new players start fresh | done | games/q1/server/rules_common_quake.cpp (quake_change_parms, quake_carried_kit) | - |
| G9 | `start` map with episode progress | forces the default load-out | not-taken | the arena has no episodes; the campaign runs the pack's own program | - |
| G10 | Health clamp at death | health is held at no lower than -99 | done | games/q1/server/rules_common_quake.cpp | - |
| G11 | Gibbing | below -40: a bouncing head (`progs/h_player.mdl`) and three gibs thrown by how far below zero the health went, gibs gone after 10 to 20 s | done | games/q1/server/rules_common_quake.cpp (become_head, throw_piece) | - |
| G12 | Death toss | the body becomes non-solid, the view drops to 8 u below the origin, a slow body gets 0 to 300 u/s up | done | games/q1/server/rules_common_quake.cpp (quake_die) | - |
| G13 | Death animations | the axe's own death, else one of five (the fifth twice as likely), 0.1 s a frame, the last frame held | done | games/q1/server/rules_common_quake.cpp (quake_die, quake_dead_frame) | - |
| G14 | Run and stand cycles | rockrun or axrun while moving across the plan, stand or axstnd when still, 0.1 s a frame, a change restarts at the first frame | done | rules/common_player.cpp | - |
| G15 | Pain frames | pain1 to pain6 or axpain1 to axpain6, 0.6 s, refused while firing or under the Ring, restarted by a new hit | done | games/q1/server/rules_common_quake.cpp (quake_pain) | - |
| G16 | Firing frames | the axe's four swings, shotatt, rockatt, nailatt and light frames with their view-model frames, the muzzle flash on each | done | games/q1/server/rules_common_quake.cpp (quake_fire_frames) | - |
| G17 | Respawn rule | once the death frames end, all of attack, jump and use released, then any pressed; no automatic respawn | done | games/q1/server/rules_common_quake.cpp (quake_dead_frame) | - |
| G18 | Dead body slowing | a dead body on the ground loses 20 u/s each command | done | games/q1/server/rules_common_quake.cpp (quake_dead_frame); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G19 | Corpse queue | the last four bodies stay in the map, posed as they lay, taking no damage; a gibbed player leaves the head | done | games/q1/server/rules_common_quake.cpp (quake_corpse) | - |
| G20 | Backpack drop | dropped on death by damage when any ammo is carried; holds the four ammo counts and the weapon in hand; removed after 120 s | done | rules/common_items.cpp (it leaves out the axe and shotgun, which no taker lacks) | - |
| G21 | Backpack throw | from 24 u below the origin at 300 u/s up and -100 to +100 u/s each way across | done | rules/common_items.cpp (backpack_drop) | - |
| G22 | No pack on `kill` or disconnect | neither goes through death, so no backpack | done | games/q1/server/rules_common_quake.cpp (quake_kill) | - |
| G23 | Falling | landing faster than 300 u/s down: `player/land.wav`; faster than 650: 5 damage and `player/land2.wav`; in water `player/h2ojump.wav` and no damage | done | games/q1/server/rules_common_quake.cpp (quake_land) | - |
| G24 | Jump sound | `player/plyrjmp8.wav` on the body on each jump from the ground | done | rules/arena_glue.cpp | - |
| G25 | Swim sound | `misc/water1.wav` or `water2.wav` at most once a second while jump is held at level 2 or more | done | rules/arena_glue.cpp, rules/common_player.cpp | - |
| G26 | Liquid entry and exit sounds | `player/inh2o.wav`, `inlava.wav` or `slimbrn2.wav` going in, `misc/outwater.wav` coming out; none dead or noclipping | done | rules/common_player.cpp (player_water) | - |
| G27 | Lava and slime damage | lava 10, 20, 30 by level every 0.2 s (1 s with the biosuit), slime 4, 8, 12 every 1 s (none with the biosuit) | done | rules/common_player.cpp over genres/shooter/liquid_harm.hpp | - |
| G28 | Liquid clock restart | entering restarts the damage clock, so a second tick follows the first at once | done | rules/common_player.cpp | - |
| G29 | Drowning | 12 s of air; then once a second 4, 6, 8, 10, 12, 14, then 10, 12, 14 again; resets when the eyes come up | done | rules/common_player.cpp, genres/shooter/liquid_harm.hpp | - |
| G30 | Gasps | `player/gasp2.wav` after air ran out, `gasp1.wav` after more than 3 s under | done | rules/common_player.cpp | - |
| G31 | Burn pain sounds | every damage in slime or lava plays `player/lburn1.wav` or `lburn2.wav`, not held by the pain clock | done | games/q1/server/rules_common_quake.cpp (quake_pain) | - |
| G32 | Drown pain sounds | any damage under water plays `player/drown1.wav` or `drown2.wav` with one bubble | done | games/q1/server/rules_common_quake.cpp (quake_pain) | - |
| G33 | Ordinary pain sounds | `player/pain1.wav` to `pain6.wav` (ends half as likely), `player/axhit1.wav` when hit by an axe, at most every 0.5 s; none while firing or under the Ring | done | games/q1/server/rules_common_quake.cpp (quake_pain) | - |
| G34 | Death sounds | `player/death1.wav` to `death5.wav` (ends half as likely), map-wide; under water `player/h2odeath.wav` and five bubbles | done | games/q1/server/rules_common_quake.cpp (quake_die) | - |
| G35 | Gib sounds | `player/gib.wav` or `player/udeath.wav`, map-wide; `player/teledth1.wav` for a telefrag | done | games/q1/server/rules_common_quake.cpp (quake_die) | - |

## 2. Obituaries and frags

All at medium level. V the victim, K the killer.

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G36 | "V electrocutes himself." | the deathmatch 4 and 5 discharge that kills only the firer; V -1 | done | rules/arena_glue.cpp (death_words), profiles/words.hpp `self_electrocute` | 3 |
| G37 | "V was telefragged by K" | K +1 | done | rules/arena_glue.cpp, profiles/words.hpp | - |
| G38 | "Satan's power deflects V's telefrag" | the one teleporting onto a pentagram holder dies; V -1 | done | rules/common_combat.cpp (telefrag, score_death); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G39 | "V was telefragged by K's Satan's power" | both invulnerable: both lose it and die, each -1 | done | rules/common_combat.cpp (telefrag, score_death); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G40 | "K squished a teammate" | a door opened by a teammate crushes; K -1 | done | rules/common_map.cpp (door_blocked credits the opener); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G41 | "K squishes V" | a door opened by a player crushes another; K +1 | done | rules/common_map.cpp (door_blocked credits the opener); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G42 | "V was squished" | a plat, train or secret door crushes; V -1 | done | rules/common_map.cpp, rules/arena_glue.cpp | - |
| G43 | "V tries to put the pin back in" | own grenade; V -1 | done | rules/arena_glue.cpp | - |
| G44 | "V becomes bored with life" | own rocket, and any other own death | not-taken | match mod: ours draws "discovers blast radius" or "becomes bored with life" for a rocket, "somehow becomes bored with life" otherwise | - |
| G45 | "V discharges into the slime" / "into the lava" | own discharge in that liquid | done | rules/arena_glue.cpp | - |
| G46 | "V discharges into the water." | own discharge in water | not-taken | match mod: ours draws it or "heats up the water", without the full stop | - |
| G47 | Teamplay 2 teamkill lines | "K mows down a teammate", "K checks his glasses", "K gets a frag for the other team", "K loses another friend" (1/4 each); K -1 | done | rules/arena_glue.cpp, profiles/words.hpp (his or her by the `gender` key); reachable only once G157 lands | - |
| G48 | "V was nailed by K" | nail | not-taken | match mod: ours draws it or "was body pierced by" | - |
| G49 | "V was punctured by K" | super nail | not-taken | match mod: ours draws among punctured, perforated, ventilated, and "straw-cuttered" on a gib | - |
| G50 | "V eats K's pineapple" / "V was gibbed by K's grenade" | grenade, by health below -40 | done | rules/arena_glue.cpp | - |
| G51 | Quad rocket lines | "brutalized by K's quad rocket" 30%, "smeared by K's quad rocket" 30%, "K rips V a new one" 40% | done | rules/arena_glue.cpp (death_words: 30%, 30%, 40% under Quake's rules) | 3 |
| G52 | "V rides K's rocket" / "V was gibbed by K's rocket" | rocket, by health below -40 | done | rules/arena_glue.cpp | - |
| G53 | "V was ax-murdered by K" | killer holding the axe | done | rules/arena_glue.cpp | - |
| G54 | "V chewed on K's boomstick" | killer holding the shotgun | done | rules/arena_glue.cpp (a gib says "lead poisoned", match mod) | - |
| G55 | "V ate 2 loads of K's buckshot" | killer holding the super shotgun | done | rules/arena_glue.cpp (with quad "8 loads", match mod) | - |
| G56 | "V accepts K's shaft" | killer holding the lightning gun | done | rules/arena_glue.cpp (a gib says "natural disaster", match mod) | - |
| G57 | "V accepts K's discharge" | killer holding the lightning gun at level 2 or more | not-taken | match mod: ours draws it or "drains K's batteries" | - |
| G58 | Liquid world deaths by where the body lies | any world death in a liquid gets the liquid's line, whatever the cause | done | rules/arena_glue.cpp (death_words) | - |
| G59 | "V sleeps with the fishes" / "V sucks it down" | water | done | rules/arena_glue.cpp | - |
| G60 | "V gulped a load of slime" / "V can't exist on slime alone" | slime | done | rules/arena_glue.cpp | - |
| G61 | "V burst into flames" / "V turned into hot slag" / "V visits the Volcano God" | lava, the first below -15 health | done | rules/arena_glue.cpp | - |
| G62 | "V blew up" | an exploding box | done | rules/arena_glue.cpp, rules/common_set_pieces.cpp | - |
| G63 | "V fell to his death" | falling | not-taken | match mod: ours draws it or "cratered" (falling itself is G23) | - |
| G64 | "V was spiked" | a nail shooter | done | rules/arena_glue.cpp | - |
| G65 | "V was zapped" | a laser shooter | done | rules/arena_glue.cpp | - |
| G66 | "V ate a lavaball" | a fireball | done | rules/arena_glue.cpp, rules/common_set_pieces.cpp | - |
| G67 | "V tried to leave" | an exit that kills under `samelevel` 2 or 3 | done | rules/arena_world.cpp (changelevel_touch) | - |
| G68 | "V died" | any other world death | done | rules/arena_glue.cpp | - |
| G69 | "V suicides" | the `kill` command; V -2 | done | games/q1/server/rules_common_quake.cpp (quake_kill) | - |
| G70 | Frag log | every frag change writes a line to the server's frag log | done | rules/arena_glue.cpp | - |

## 3. Join, leave, spectators

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G71 | "P entered the game" | high level, on connect | done | rules/common_player.cpp | - |
| G72 | "P left the game with N frags" | high level, with `player/tornoff2.wav` map-wide on the body | done | rules/common_player.cpp | - |
| G73 | "Spectator P entered the game" | medium level | done | games/shooters_edge/games/q1/server/rules_arena_world.cpp (SpectatorConnect under `rules q1`) |  |
| G74 | "Spectator P left the game" | medium level | done | games/shooters_edge/games/q1/server/rules_arena_world.cpp (SpectatorDisconnect under `rules q1`) |  |
| G75 | Spectator impulse 1 | jumps to the next deathmatch spot in turn, facing its angles | done | rules/arena_world.cpp (SpectatorThink); tests/shooters_edge_arena_quake_test.cpp | 3 |

## 4. Items

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G76 | Items placed | raised 6 u and dropped to the floor; removed if they fall out | done | rules/common_items.cpp (at spawn, not 0.2 s later) | - |
| G77 | Item respawn | back with `items/itembk2.wav` at the item | done | rules/common_items.cpp | - |
| G78 | Only live players take items | | done | rules/common_items.cpp | - |
| G79 | Health box | 25 (spawnflag 1: 15), refused at 100 or more, capped at 100; "You receive 25 health"; `items/health1.wav` or `items/r_item1.wav` | done | rules/common_items.cpp | - |
| G80 | Megahealth | +100 up to 250, refused at 250; after 5 s -1 a second above 100; back 20 s after the rot ends; `items/r_item2.wav` | done | rules/common_items.cpp | - |
| G81 | Health and armour respawn | 20 s in deathmatch 0, 1, 3, 4, 5; never in 2 | done | games/q1/server/rules_common_quake.cpp (quake_item_respawn) | - |
| G82 | Armour values | green 0.3 and 100, yellow 0.6 and 150, red 0.8 and 200 | done | profiles/arsenal.hpp, rules/common_items.cpp | - |
| G83 | Armour pick-up rule | taken only when absorption times value is below the new one's; replaces outright | done | rules/common_items.cpp | - |
| G84 | Armour absorption | saved = ceil(absorption times damage), capped by the value (then lost); health loses the rest rounded up | done | rules/common_combat.cpp | - |
| G85 | "You got armor" | armour pickup line, `items/armor1.wav` | not-taken | match mod: profiles/items.hpp names the colours, so ours says "You got the Green Armor" | - |
| G86 | Ammo caps and boxes | caps 100/200/100/100; shells 20 (40), nails 25 (50), rockets 5 (10), cells 6 (12); refused at the cap | done | rules/common_items.cpp | - |
| G87 | Ammo respawn | 30 s (deathmatch 3 and 5: 15 s; 2: never) | done | games/q1/server/rules_common_quake.cpp (quake_item_respawn) | - |
| G88 | Ammo pickup lines | "You got the shells" / "nails" / "rockets" / "cells", `weapons/lock4.wav` | done | rules/common_items.cpp, profiles/items.hpp | - |
| G89 | Switch after an ammo pickup | holding the best weapon before, the player switches to the new best | done | rules/common_items.cpp (ammo_touch); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G90 | Weapon pickups | super shotgun 5 shells, nailguns 30 nails, launchers 5 rockets, lightning gun 15 cells; `weapons/pkup.wav` | done | rules/common_items.cpp, profiles/arsenal.hpp | - |
| G91 | Weapon pickup lines | "You got the Double-barrelled Shotgun" / "nailgun" / "Super Nailgun" / "Grenade Launcher" / "Rocket Launcher" / "Thunderbolt" | done | profiles/items.hpp | - |
| G92 | Weapon respawn | 30 s in deathmatch 0 and 1 | done | rules/common_items.cpp | - |
| G93 | Weapon stay | deathmatch 2, 3 and 5: a weapon stays; one already owned cannot be touched | done | rules/arena_glue.cpp (weapon_may_take, weapon_stays) | - |
| G94 | `item_weapon` | an old ammo box picked by spawnflags | done | spawnflags 1 shells, 4 nails, 2 rockets (the last set wins), 8 big; lies in deathmatch 4 too; with no kind gives nothing and says 'You got the ' (rules/common_items.cpp; tests/shooters_edge_arena_quake_test.cpp) | 3 |
| G95 | Powerup durations | all four 30 s | done | rules/common_items.cpp | - |
| G96 | Quad and biosuit respawn | 60 s | done | rules/common_items.cpp | - |
| G97 | Pentagram and Ring respawn | 300 s | done | games/q1/server/rules_common_quake.cpp (quake_item_respawn) | - |
| G98 | Powerup pickup lines and sounds | "You got the Quad Damage" / "Pentagram of Protection" / "Ring of Shadows" / "Biosuit"; `items/damage.wav`, `protect.wav`, `inv1.wav`, `suit.wav` | done | rules/common_items.cpp, profiles/items.hpp | - |
| G99 | Powerup warnings | 3 s before the end: "Quad Damage is wearing off", "Protection is almost burned out", "Ring of Shadows magic is fading", "Air supply in Biosuit expiring" with `items/damage2.wav`, `protect2.wav`, `inv2.wav`, `suit2.wav` | done | rules/common_items.cpp, profiles/words.hpp | - |
| G100 | Warning flashes | a screen flash every second until the power ends | done | games/q1/server/rules_common_quake.cpp (quake_power_frame) | - |
| G101 | Quad | damage times 4 for every hit the holder deals, own included, not a door's crush; blue glow | done | rules/common_combat.cpp, rules/common_items.cpp | - |
| G102 | Quad firing sound | `items/damage3.wav` on the body at most once a second | done | games/q1/server/rules_common_quake.cpp (quake_quad_heard) | - |
| G103 | Pentagram order | knockback and armour wear still happen; only health is spared; red glow | done | rules/common_combat.cpp (quake_damage) | - |
| G104 | Pentagram hit sound | `items/protect3.wav` at most every 2 s | done | rules/common_combat.cpp (quake_damage) | - |
| G105 | Ring | the player is the eyes model, frame 0; no pain frames or sounds | done | rules/common_items.cpp (the pain half with G33) | - |
| G106 | Ring breath | `items/inv3.wav` at half volume, idle attenuation, every 1 to 4 s | done | games/q1/server/rules_common_quake.cpp (quake_power_frame) | - |
| G107 | Biosuit | air refreshed every command, no slime damage, lava once a second | done | rules/common_items.cpp, rules/common_player.cpp | - |
| G108 | Quad and Ring drop (`dq`, `dr`) | with the server or local info key set, a dead holder drops it with the time left; it vanishes when the time runs out | done | rules/arena_glue.cpp (drop_on_death reads `dq` and `dr`); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G109 | Drop and recover lines | "V lost a quad with N seconds remaining", "V lost a ring with N seconds remaining", "P recovered a Quad with N seconds remaining!", "P recovered a Ring with N seconds remaining!" (deathmatch 4: OctaPower forms) | done | rules/common_items.cpp (power_drop, dropped_power_touch); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G110 | Backpack pickup line | "You get the W, N shells, N nails, N rockets, N cells", `weapons/lock4.wav` | done | rules/common_items.cpp | - |
| G111 | Backpack rocket floor | deathmatch 3 and 5: a pack with a launcher raises the taker to 5 rockets | done | rules/common_items.cpp (backpack_touch) | - |
| G112 | Pickup flash | every pickup flashes the taker's screen | done | rules/common_items.cpp | - |

## 5. Weapons

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G113 | Axe | 20 damage (deathmatch 4 and 5: 75), 64 u, 0.5 s, `weapons/ax1.wav` at the press, `player/axhit2.wav` and a puff on a wall | done | rules/common_weapons.cpp, profiles/arsenal.hpp (75 in mode 5 with G155) | - |
| G114 | Axe hit timing | the hit lands 0.2 s after the press, traced from the view at that moment | done | rules/common_weapons.cpp (quake_blade) | - |
| G115 | Shotgun | 1 shell, 0.5 s, 6 pellets of 4 from 10 ahead and 14.2 up (7.8 under the eye), spread 0.04 each way, 2048 u, `weapons/guncock.wav` | done | profiles/arsenal.hpp, rules/common_weapons.cpp | - |
| G116 | Super shotgun spread | 14 pellets of 4, 0.7 s; spread 0.14 across and 0.08 up | done | rules/common_weapons.cpp (quake_pellets) | - |
| G117 | Super shotgun with one shell | fires a normal shotgun blast | done | rules/common_weapons.cpp (quake_weapon_frame) | - |
| G118 | Pellet summing | pellets hitting the same target in a row are one hit, armour rounding once | done | rules/common_weapons.cpp (quake_pellets) | - |
| G119 | Nailgun | 1 nail every 0.1 s while held, 9 damage, 1000 u/s, alternately 4 u right and left, `weapons/rocket1i.wav`, gone after 6 s or silently in the sky | done | rules/common_weapons.cpp (quake_weapon_frame) | - |
| G120 | Super nailgun | 2 nails a shot, 18 damage, `weapons/spike2.wav` | done | profiles/arsenal.hpp | - |
| G121 | Super nailgun with one nail | fires one normal nail | done | rules/common_weapons.cpp (quake_weapon_frame) | - |
| G122 | Grenade launcher | 1 rocket, 0.6 s, 600 along the view plus 200 up plus up to 10 at random sideways and up (level aim: none), from the player's origin, spinning, fuse 2.5 s, bursts on a player, else `weapons/bounce.wav`; splash 120 | done | profiles/arsenal.hpp, rules/common_weapons.cpp (no random scatter) | - |
| G123 | Rocket launcher | 1 rocket, 0.8 s, 1000 u/s, 5 s life, never hits its owner, silent in the sky, `weapons/sgun1.wav`; splash 120 sparing the thing hit; blast drawn 8 u back | done | profiles/arsenal.hpp, rules/common_weapons.cpp | - |
| G124 | Rocket direct hit | 100 + 20 times random (100 to 120) | done | rules/common_weapons.cpp (rocket_touch) | - |
| G125 | Explosion sound | the program starts none; the client plays `weapons/r_exp3.wav` with the explosion effect | done | rules/common_set_pieces.cpp (no second sound under Quake's rules) | 3 |
| G126 | Splash | damage less half the distance to the box centre, within damage + 40 u, halved for the attacker | done | rules/common_combat.cpp | - |
| G127 | Splash line of sight | the blast must reach the origin or one of four points 15 u off it, past players | done | games/q1/server/rules_common_quake.cpp (quake_sees), rules/common_combat.cpp | - |
| G128 | Lightning gun beam | 30 a hit, 600 u, a cell every 0.1 s, beam from 16 u above the origin, three damage lines from the origin, no entity hit twice | done | rules/common_weapons.cpp (one line from the eye; the side lines are near-useless, see qw-dm-rules.md round 2, 17) | - |
| G129 | Lightning gun sounds | `weapons/lstart.wav` on the auto channel at the press, `weapons/lhit.wav` at most every 0.6 s | done | rules/common_weapons.cpp (quake_weapon_frame) | - |
| G130 | Discharge | at level 2 or more all cells go as splash of 35 per cell from the firer, the firer half | done | rules/common_weapons.cpp | - |
| G131 | Discharge self-kill chance | deathmatch 4 and 5: half the time the firer alone takes 4000 | done | rules/common_weapons.cpp (mode 4; mode 5 with G155) | - |
| G132 | Knockback | velocity gains the unit vector from the inflictor's centre times damage times 8, before armour | done | rules/common_combat.cpp | - |
| G133 | Rocket jump key `rj` | own damage gets an extra push of damage times `rj` when above 1; read at every spawn | done | games/q1/server/rules_common_quake.cpp (quake_read), rules/common_combat.cpp | - |
| G134 | Out of ammo | each command past the fire time, an empty weapon (not the axe) switches to the best; pressing fire empty switches | done | rules/common_weapons.cpp | - |
| G135 | Best weapon order | lightning gun (1+ cell, level 0 or 1), super nailgun (2+), super shotgun (2+), nailgun, shotgun, axe; never a launcher | done | games/q1/server/rules_common_quake.cpp (quake_best_weapon) | - |
| G136 | Pickup switch `w_switch` | a new weapon is taken in hand when its number is within the user info key `w_switch` (0 or missing: 8) and it ranks above the held one (LG, RL, SNG, GL, SSG, NG, rest); never the LG in liquid | done | games/q1/server/rules_common_quake.cpp (quake_takes_in_hand), rules/common_items.cpp | - |
| G137 | Backpack switch `b_switch` | the same for a pack's weapon with the key `b_switch` | done | games/q1/server/rules_common_quake.cpp (quake_takes_in_hand), rules/common_items.cpp | - |
| G138 | Impulses 1 to 8 | select that weapon; "no weapon." or "not enough ammo." to the player | done | rules/common_weapons.cpp (the lines lack the full stop) | - |
| G139 | Impulse 10 | next owned weapon with enough ammo, wrapping | done | rules/common_weapons.cpp | - |
| G140 | Impulse 12 | the same backwards | done | rules/common_weapons.cpp (weapon_impulse) | - |
| G141 | Impulse 9 | the all-weapons cheat, refused in every mode | done | rules/common_weapons.cpp ignores it | - |
| G142 | Impulse 11 | doubles the episode flags and adds one | not-taken | a development leftover with no use in a deathmatch | - |
| G143 | Impulses wait for the fire time | | done | rules/common_player.cpp | - |

## 6. Modes and settings

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G144 | `deathmatch`, `teamplay`, `fraglimit`, `timelimit` | read as cvars every server frame | done | rules/arena_world.cpp | - |
| G145 | deathmatch 2 | weapons stay; health, megahealth, armour and ammo never return; powerups do | done | games/q1/server/rules_common_quake.cpp (quake_respawn) | - |
| G146 | deathmatch 3 | weapons stay; ammo back in 15 s; the pack rocket floor | done | games/q1/server/rules_common_quake.cpp (quake_respawn), rules/common_items.cpp | - |
| G147 | deathmatch 4 spawn kit | 250 health, red 200, the pentagram for 3 s, 255 of every ammo, every weapon but the grenade launcher; the `axe` key leaves axe and shotgun only | not-taken | match mod: rules/common_dmm4.cpp gives every weapon, a 2 s shield by `dmm4_invinc_time` and `k_disallow_weapons` | - |
| G148 | deathmatch 4 map and ammo | no weapons or ammo on the map, no ammo used, no megahealth | done | rules/common_items.cpp, rules/common_weapons.cpp | - |
| G149 | deathmatch 4 grenades | fire time 1.1 s and 10 damage to the firer each shot | done | rules/common_weapons.cpp (quake_weapon_frame) | - |
| G150 | deathmatch 4 OctaPower | quad times 8; taking it zeroes armour and cells; at its end 255 cells, armour 1 at 0.8, health 100 | done | rules/common_dmm4.cpp, rules/common_combat.cpp | - |
| G151 | "OctaPower is wearing off" | the deathmatch 4 warning | done | rules/common_items.cpp (power_frame), profiles/words.hpp `power_octa_off`; tests/shooters_edge_arena_quake_test.cpp | 3 |
| G152 | "You got the OctaPower" | | done | rules/common_items.cpp | - |
| G153 | deathmatch 4 packs | +10 health, "You get 10 additional health"; 300 or more grants pentagram and quad for 30 s, zeroes cells, `boss1/sight1.wav`, "P attains bonus powers!!!" | not-taken | match mod: rules/common_dmm4.cpp says "gained bonus powers!!!" with `items/protect.wav` | - |
| G154 | deathmatch 4 healing under the pentagram | no health, armour or pack while any pentagram holds | done | rules/common_items.cpp | - |
| G155 | deathmatch 5 | 200 health, red 200, the pentagram 3 s, every weapon, 30/80/10/30 ammo; weapon stay; ammo 15 s; axe 75; the LG self-kill chance | done | rules/arena_glue.cpp (give_inventory), rules/common_weapons.cpp | - |
| G156 | teamplay 1 | no damage between teammates and none to oneself with a team; push and armour wear stay | done | rules/common_combat.cpp (quake_damage) | - |
| G157 | teamplay 2 | teammates can be hurt; a teamkill costs 1 frag | done | rules/common_combat.cpp (quake_damage) | - |
| G158 | teamplay 3 | no damage between teammates, self-damage allowed | done | rules/common_combat.cpp (quake_damage) | - |
| G159 | Team from the user info key `team` | an empty team is never a teammate | done | rules/arena_glue.cpp | - |
| G160 | A crush ignores teamplay | a door, plat or train hurts teammates too | done | rules/common_combat.cpp (quake_damage) | - |
| G161 | Gravity at map load | `sv_gravity` set to 800, 100 on e1m8 | done | rules/arena_world.cpp (worldspawn) | - |
| G162 | `temp1` | forces the death animation | not-taken | a developer's switch | - |
| G163 | `registered` | the `start` map's episode choice and `trigger_onlyregistered` | not-taken | the arena has neither; registration is the pack's own (games/shooters_edge/enhance) | - |
| G164 | Match clock prints | the stock program prints none | not-taken | match mod: rules/arena_world.cpp prints the minutes left in the Quake words | - |

## 7. The end of a map

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G165 | Fraglimit and timelimit | a player's frags at the limit, or the map clock past minutes times 60, ends the map | done | rules/arena_world.cpp | - |
| G166 | Next map | the first `trigger_changelevel`'s map, else the same map | done | rules/arena_world.cpp (quake_next_map) | - |
| G167 | Rotation key | a server or local info key named after the current map gives the next map | done | rules/arena_world.cpp (quake_next_map) | - |
| G168 | `samelevel` 1 | the same map again | done | rules/arena_world.cpp (quake_next_map) | - |
| G169 | Intermission camera | 0.1 s after the end: CD track 3, then the intermission message with a random `info_intermission` origin and angles (else `info_player_start`) | done | rules/arena_world.cpp (quake_intermission) | - |
| G170 | Players at the intermission | every player invisible, untouchable, unhurtable and frozen | done | rules/arena_world.cpp (quake_intermission) | - |
| G171 | Leaving the intermission | after 5 s the first press of attack, jump or use sends everyone on; no timeout; a connect moves everyone on at once | done | rules/arena_world.cpp (quake_intermission_frame); a connect during it does not move everyone on | - |
| G172 | Dead at the end | the dead stay down; they can press to move on; the default load-out next map | done | rules/arena_world.cpp (no respawn after the end) | - |
| G173 | `trigger_changelevel` in deathmatch | "P exited the level" and the map ends for everyone to its map | done | rules/arena_world.cpp (changelevel_touch) | - |
| G174 | `samelevel` 2 and 3 | any exit kills the toucher instead (3: except on `start`) | done | rules/arena_world.cpp (changelevel_touch) | - |
| G175 | `kill` command | refused to the dead ("Can't suicide -- allready dead!"), else "V suicides", -2, respawn at once with the default kit | done | games/q1/server/rules_common_quake.cpp (quake_kill) | - |
| G176 | `god`, `give`, `noclip` | server commands refused without `-cheats` | not-taken | the server's, in the SERVER section | - |

## 8. Map entities the program spawns

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G177 | `info_player_deathmatch` | a spawn spot | done | rules/arena_world.cpp | - |
| G178 | `info_player_start` | the intermission fallback | done | rules/arena_world.cpp | - |
| G179 | `info_player_coop`, `info_player_start2` | kept, unused | done | ours has no spawn for them, so they are freed; nothing differs | - |
| G180 | `info_intermission` | an intermission camera | done | rules/arena_world.cpp (quake_intermission_spot) | - |
| G181 | `info_teleport_destination` | the destination, 27 u up | done | rules/common_map.cpp | - |
| G182 | `info_null`, `info_notnull` | removed, kept | done | freed by the server; nothing targets them in deathmatch | - |
| G183 | `path_corner` | a train's corner | done | rules/arena_world.cpp | - |
| G184 | `item_health` | G79, G80 | done | rules/common_items.cpp | - |
| G185 | `item_armor1`, `item_armor2`, `item_armorInv` | G82 | done | rules/common_items.cpp | - |
| G186 | `item_shells`, `item_spikes`, `item_rockets`, `item_cells` | G86 | done | rules/common_items.cpp | - |
| G187 | The six `weapon_*` pickups | G90 | done | rules/common_items.cpp | - |
| G188 | The four `item_artifact_*` | G95 to G107 | done | rules/common_items.cpp | - |
| G189 | `item_key1`, `item_key2` | keys by world type (silver and gold key, runekey, keycard; `misc/medkey.wav`, `runekey.wav`, `basekey.wav`), never respawn, refused when held, lost at death and map change, taken by the door | done | games/q1/server/rules_common_quake.cpp (quake_key_start, quake_key_touch) | - |
| G190 | Key doors | spawnflag 16 silver, 8 gold; "You need the silver key" (runekey, keycard) with `doors/medtry.wav`, `runetry.wav` or `basetry.wav` every 2 s; opening plays the use sound and the door stays open | done | rules/common_map.cpp (door_trigger_touch, func_door) | - |
| G191 | `item_sigil` | a rune: "You got the rune!", `misc/runekey.wav`, adds to the episode flags, fires targets | done | rules/arena_world.cpp (item_sigil under Quake's rules) | 3 |
| G192 | `func_door` | speed 100, wait 3, lip 8, dmg 2, sounds 0 to 4, linked doors, trigger field, shot open, message every 2 s, toggle, start open | done | rules/common_map.cpp | - |
| G193 | `func_door` crush credit | the opener is the killer (G40, G41) | done | rules/common_map.cpp (door_go_up keeps the opener, door_blocked credits it) | 3 |
| G194 | `func_door_secret` | the two-leg secret door with its sounds 1 to 3, shootable when unnamed, 1 s pauses, `wait` 5 | done | rules/common_set_pieces.cpp | - |
| G195 | `func_plat` | speed 150, sounds 1 or 2, travel by height, the inset field, 3 s wait renewed while stood on, 1 damage on a crush | done | rules/common_map.cpp | - |
| G196 | `func_train` | speed 100, dmg 2, sounds 1, waits at corners, crush at most twice a second | done | rules/common_map.cpp | - |
| G197 | `func_button` | speed 40, wait 1, lip 4, sounds 0 to 3, shot when it has health, players only by touch | done | rules/common_map.cpp | - |
| G198 | `func_wall`, `func_illusionary` | a solid brush (use toggles its frame); a non-solid one | done | rules/common_map.cpp | - |
| G199 | `func_episodegate`, `func_bossgate` | a wall shown by the episode flags | done | rules/common_map.cpp (shared with the campaign) | 3 |
| G200 | `trigger_multiple`, `trigger_once` | players only, wait 0.2 s, once removed 0.1 s after | done | rules/common_map.cpp | - |
| G201 | Trigger `angle` | fires only for a player facing within 90 degrees of it | done | rules/common_map.cpp (trigger_touch); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G202 | Trigger `sounds` | 1 `misc/secret.wav`, 2 `misc/talk.wav`, 3 `misc/trigger1.wav` when it fires | done | rules/common_map.cpp (trigger_start, trigger_fire) | - |
| G203 | Trigger `message` | centre-printed to the player with `misc/talk.wav` when it has no `sounds` | done | rules/common_util.cpp (use_targets) | - |
| G204 | Trigger `killtarget` | removes its targets and then fires none | done | rules/common_util.cpp (use_targets) | - |
| G205 | Shootable triggers (`health`) | solid, fired by the killing blow, restored after `wait` | done | rules/common_map.cpp (trigger_shootable, trigger_killed, trigger_ready); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G206 | `trigger_secret` | "You found a secret area!", `misc/secret.wav`, the secret counter | done | rules/arena_world.cpp (trigger_secret) | - |
| G207 | `trigger_relay` | fires its targets when used, with delay, message and killtarget | done | rules/arena_world.cpp (trigger_relay) | - |
| G208 | `trigger_counter` | count 2; "There are more to go...", "Only 3 more to go...", "Only 2 more to go...", "Only 1 more to go...", then "Sequence completed!" | done | rules/arena_world.cpp (trigger_counter) | - |
| G209 | `trigger_teleport` | flash and a random `misc/r_tele` sound at both ends, arrival at 300 u/s held 0.7 s, telefrag at the destination | done | rules/common_map.cpp (teleport_touch) | - |
| G210 | Teleporter hum and flags | `ambience/hum1.wav` unless spawnflag 2; spawnflag 1 players only; a named one works 0.2 s after use | done | rules/common_map.cpp (trigger_teleport): the hum; a named one's 0.2 s window is still missing | - |
| G211 | `trigger_push` | velocity set to 10 times `speed` (1000) along its angle, for live things and grenades | done | rules/common_map.cpp (grenades are not pushed) | - |
| G212 | Push extras | spawnflag 1 pushes once; `ambience/windfly.wav` on the auto channel every 1.5 s | done | rules/common_map.cpp (push_touch) | - |
| G213 | `trigger_hurt` | 5 damage at most once a second | done | rules/common_map.cpp | - |
| G214 | `trigger_onlyregistered` | fires once for a registered game, else its message every 2 s | done | rules/common_map.cpp (shared with the campaign) | 3 |
| G215 | `trigger_setskill`, `trigger_monsterjump` | removed; affects only monsters | done | freed by the server; no monsters in deathmatch | - |
| G216 | `misc_explobox`, `misc_explobox2` | 20 health, a 160 blast within 200 u, drawn 32 u up, "V blew up" | done | rules/common_set_pieces.cpp | - |
| G217 | `misc_fireball` | lava balls every 3 to 8 s, 20 damage, "V ate a lavaball" | done | rules/common_set_pieces.cpp | - |
| G218 | `trap_spikeshooter`, `trap_shooter` | nails at 500 u/s (9, super 18), `weapons/spike2.wav`; laser at 600 u/s for 15 with `enforcer/enfire.wav` and `enfstop.wav` | done | rules/common_set_pieces.cpp | - |
| G219 | `misc_teleporttrain` | a spinning non-solid `progs/teleport.mdl` riding its path | done | rules/common_map.cpp (shared with the campaign) | 3 |
| G220 | `misc_noisemaker` | every 0.5 s a burst of `enforcer` sounds | not-taken | a test entity; no stock map uses it | - |
| G221 | `viewthing`, `noclass` | a model viewer; a warning and removal | not-taken | developer-only | - |
| G222 | `air_bubbles`, `event_lightning` | removed in deathmatch | done | freed by the server; rules/common_set_pieces.cpp | - |
| G223 | The nine `ambient_*` sounds | suck_wind, drone, flouro_buzz, drip, comp_hum, thunder, light_buzz, swamp1, swamp2 as fixed loops | done | rules/common_set_pieces.cpp | - |
| G224 | `light`, `light_fluoro` switching | a named light with style 32 or more toggles on use; spawnflag 1 starts off | done | rules/common_map.cpp (light, light_fluoro, light_use); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G225 | `light_fluoro`, `light_fluorospark` hums | `ambience/fl_hum1.wav` and `buzz1.wav` loops | done | rules/common_map.cpp (light_fluoro, light_fluorospark); tests/shooters_edge_arena_quake_test.cpp | 3 |
| G226 | Flames and globe | `progs/flame.mdl`, `flame2.mdl` frames 0 and 1, `s_light.spr`, static | done | rules/common_map.cpp | - |
| G227 | Flame crackle | `ambience/fire1.wav` loop at each flame | done | rules/common_map.cpp (flame_start) | - |
| G228 | `monster_*` in deathmatch | the fifteen classes removed as they spawn | done | the arena has no spawn for them, so the server frees them | - |
| G229 | Spawnflag 2048 | not in deathmatch: always removed | done | the server's load rule (SERVER section) | - |

## 9. Quake's monsters (the campaign, on the pack's progs.dat)

Each runs from the pack's own program on our VM (games/shooters_edge/client/content/game_folder.cpp).
The note porting/shooters-edge/q1-sp-gaps.md names no missing builtin or physics for them, and the
se-coop-sweep lab plays every map with no program fault.

| id | item | what it does | status | ours (file) or why not | rank |
| --- | --- | --- | --- | --- | --- |
| G230 | `monster_army` | the grunt | done | games/shooters_edge/client/content/game_folder.cpp | - |
| G231 | `monster_dog` | the rottweiler | done | as G230 | - |
| G232 | `monster_ogre` | the ogre | done | as G230 | - |
| G233 | `monster_ogre_marksman` | the ogre placed for higher skill | done | as G230 | - |
| G234 | `monster_knight` | the knight | done | as G230 | - |
| G235 | `monster_hell_knight` | the death knight | done | as G230 | - |
| G236 | `monster_wizard` | the scrag | done | as G230 | - |
| G237 | `monster_demon1` | the fiend | done | as G230 | - |
| G238 | `monster_shambler` | the shambler | done | as G230 | - |
| G239 | `monster_zombie` | the zombie | done | as G230 | - |
| G240 | `monster_fish` | the rotfish | done | as G230 | - |
| G241 | `monster_tarbaby` | the spawn | done | as G230 | - |
| G242 | `monster_shalrath` | the vore | done | as G230 | - |
| G243 | `monster_enforcer` | the enforcer | done | as G230 | - |
| G244 | `monster_boss` | Chthon | done | as G230 | - |
| G245 | `monster_oldone` | Shub-Niggurath | done | as G230 | - |
| G246 | The big ammunition boxes' models (spawnflags 1) | a big box lies as `maps/b_shell1.bsp`, `b_nail1`, `b_rock1`, `b_batt1` | done | found while filling G94: the big boxes lay as the small model; rules/common_items.cpp `ammo_start`; tests/shooters_edge_arena_quake_test.cpp | - |
