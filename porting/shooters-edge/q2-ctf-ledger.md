# Quake II ledger: capture the flag (the `ctf` folder's game, as a player sees it)

Row M147. Reference read: the capture the flag game of Quake II's 3.21 source release
(GPL-2.0-or-later, read directly for our GPL-2.0-or-later Quake II module), 2026-12-25. No code.
Only what the folder adds to or changes in the base game is listed: everything else is
`q2-ledger-game.md`. Ours: `games/shooters_edge/games/q2/server/q2_ctf*.cpp` (`ctf`, `flags`, `screens`
below name the files), `genres/shooter/flag_rules.hpp`, the test `tests/shooters_edge_q2_ctf_test.cpp`.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank.

## Sides

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| side.two | the two sides | red and blue; a player is on one or watching | done | ctf |
| side.newcomer | a newcomer | watches and is shown the join menu | done | ctf, screens |
| side.auto | dmflags 131072 | a newcomer is put on the smaller side at once, a coin's toss when level | done | ctf `smaller_side`; bots always |
| side.team-word | `team`, `team red`, `team blue` | says the side, or changes it with a respawn and a line to all | done | ctf `ctf_command` |
| side.observer | `observer` | leaves the side and watches | done | ctf |
| side.skins | the sides' skins | `ctf_r` or `ctf_b` on the male or female model whatever was chosen | done | ctf `ctf_dress` |
| side.start | the first start | at the own base's spots, any but the two most crowded; later lives at the deathmatch spots | done | ctf `ctf_start_spot` |
| side.start-telefrag | killed at the start by a mate arriving | starts at the base again | done | flags `ctf_killed` |
| side.harm | a mate's hit | pushes and wears the armour but costs no health; with dmflags 262144 no armour either | done | q2_fight_damage.cpp |
| side.mate-kill | a mate killed (arriving where he stands) | costs a point | done | q2_fight_team.cpp |
| side.bfg | the BFG's lasers | pass a mate by | missing | rank 3: q2_fight's BFG rays |
| side.forcejoin | the server's word for the side everyone joins | everyone is put on the named side | not-taken | a tournament tool; our lobby's teams, invites and picks do it |
| side.keep | across maps | the side is kept, the captures are not | done | ctf `ctf_begin` |

## Flags

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| flag.take | the other side's flag touched | carried; a line and a sound to all | done | flags |
| flag.capture | the own flag at home touched while carrying | a capture: 15 to him, 10 to each mate, 1 to his side; the flag home | done | flags `capture` |
| flag.return | the own flag lying touched | home at once, 1 point | done | flags |
| flag.lies | a fallen flag | goes home by itself after 30 s with a line to all; not taken again by who dropped it for 2 s | done | flags |
| flag.let-go | a carrier who dies, leaves, watches or changes side | the flag falls where he was, a line to all | done | flags `ctf_let_go` |
| flag.no-drop | `drop` of a flag | refused | done | q2_commands.cpp |
| flag.waves | the flags | wave in 16 frames at the base and fallen | done | flags `ctf_rows` |
| flag.borne | the carrier | the flag on his back, its colour's light and trail | done | flags; drawn by client/world/world_models_place.cpp |
| flag.power-colour | quad and invulnerability | glow in the owner's side's colour | done | flags `ctf_rows` |
| flag.fragile | hurt while carrying | nothing special in the original | not-taken | nothing to build |
| flag.lost | a flag that falls out of the world | goes home | done | flags `ctf_frame`: nobody carries it, nothing lies |

## Points

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| pts.carrier | the enemy's carrier killed | 2 more, told to the killer | done | flags; genres/shooter/flag_rules.hpp |
| pts.avenge | one who struck the own carrier within 8 s killed | 2 more, told to all | done | flags |
| pts.base | killed near or in sight of the own flag's stand (400 units) | 1 more, told to all | done | flags |
| pts.guard | killed near or in sight of the own carrier | 1 more, told to all | done | flags |
| pts.assist-return | a return within 10 s of a capture | 1 more, told to all | done | flags `capture` |
| pts.assist-kill | a carrier killed within 10 s of a capture | 2 more, told to all | done | flags `capture` |
| pts.capturelimit | `capturelimit` | the captures that end the level | done | flags `ctf_limit`, q2_fight.cpp; held through a warmup |

## Screens

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| scr.flags | both flags on the bar | home, lying or taken, one picture each; the scorers' blinks 5 s | done | screens `ctf_stats` |
| scr.captures | the captures beside them | two digits each | done | screens |
| scr.joined | the own side | a frame round its flag | done | screens |
| scr.carried | the flag carried | its picture blinks under the points | done | screens |
| scr.id | who is looked at | his name and side's small flag; `id` turns it off | done | screens `seen_by` |
| scr.uneven | uneven sides | a warning when one has two more | done | screens `crowded` |
| scr.board | the scoreboard | two columns, points and players a side, who carries, the watchers under them | done | screens `ctf_scoreboard` |
| scr.board-end | between levels | the winning side's header blinks | done | screens |
| scr.menu | the join menu | red, blue, chase camera, how many are on each | done | screens `ctf_menu_*` |
| scr.menu-credits | the menu's credits page | the authors' names | not-taken | the names are in the game's own files, which the player has |
| scr.watching | a watcher's bar | says so, and whom he follows | done | screens, q2_spectate.cpp |
| scr.tech | the tech held | its icon on the bar | done | `ctf_stats` |

## Techs

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| tech.shield | Disruptor Shield | halves the harm taken | done | `q2_techs` |
| tech.power | Power Amplifier | doubles the harm done | done | `q2_techs` |
| tech.haste | Time Accel | weapons fire twice as fast | done | `q2_techs`: the hand steps twice while it fires |
| tech.regen | AutoDoc | health and armour grow back to 150 | done | `q2_techs` |
| tech.place | where they are | one of each at a random spot, moved every minute left alone | done | `q2_techs` |
| tech.one | one each | a second is refused with a line | done | `q2_techs` |
| tech.drop | `drop tech`, death | thrown down for others | done | `q2_techs` |
| tech.off | dmflags 524288 | no techs on the map | done | `q2_techs` |

## Grapple

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| grap.weapon | the Grapple | every player's second weapon from the start, no ammunition | done | `q2_grapple`; it is his with `ctf 0` too, as in the original |
| grap.hook | the hook | flies, holds a wall or a player, and hurts the one it holds | done | `grapple_missile`: a man takes 10 and is not held |
| grap.pull | the pull | draws the player to the hook and lets him hang there; let go with the trigger | done | `grapple_pull` |
| grap.cable | the cable | drawn from hand to hook | done | `te_grapple_cable`, drawn by our client |
| grap.sounds | its sounds | fire, pull, hang, hit, let go | done | `grapple_sounds` |
| grap.fall | no falling harm on the hook | nor for two frames after | done | `grapple_breaks_fall` |
| grap.offhand | with another weapon in hand | the hook stays | done | `grapple_hand` |

## World and items

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| wld.banners | `misc_ctf_banner`, `misc_ctf_small_banner` | cloth in the wind in a side's colours | done | flags `ctf_banner_spawn` |
| wld.teleport | `trigger_teleport`, `info_teleport_destination` | a teleporter by touch | missing | rank 3: none of q2ctf1 to q2ctf8 has one; custom maps may |
| wld.health-cap | health past 250 | kept at 250 with the megas | missing | rank 3 |
| wld.instant | the instant weapon switch setting | weapons change at once | not-taken | ours: `g_fast_weap_switch` |
| wld.maplist | the server's list of maps to go through | the next map in turn | not-taken | `sv_maplist` does it (q2-ledger-server.md) |
| wld.ctf-off | `ctf 0` | the maps as plain deathmatch, no flags | done | ctf |

## Words

| id | thing | what it is / does (one line, our words) | status | ours / note |
| --- | --- | --- | --- | --- |
| cmd.say-team | `say_team`, `steam` | to the own side alone | done | q2_commands.cpp (`say_team`) |
| cmd.say-expand | `%l %h %a %w %t %n` in a team line | where he is, health, armour, weapon, tech, whom he sees | missing | rank 2: our client's `cl_` tokens cover our own players |
| cmd.steam | `steam` | the same as `say_team` | missing | rank 2: with the tokens |
| cmd.vote | votes and an elected admin | map, match mode | not-taken | our votes and referee (engine/server) |
| cmd.match | the match mode: ready, countdown, ghosts | a tournament's match | not-taken | our lobby: ready, countdown, reconnect by token |
| cmd.warp | the server's list of maps a player may go to | a vote for a map | not-taken | our map vote |
