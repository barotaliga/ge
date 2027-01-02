# Doom ledger: lines, rooms, levels, saves and cheats

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is the same program, so its items are here too.

This half: what the map does: every kind of line and room, the machine behind them, how levels start and end, saves and cheats.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `module` for `games/shooters_edge/games/doom/`); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 216 (192 at rank 1, 21 at rank 2, 3 at rank 3).

## Shared pieces built first

Other games use them too, so they are not in `kits/gen1` (the owner, 2027-01-02).

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| room.form | one neutral form of rooms and walls | rooms with a floor and a ceiling height, walls with one or two sides, pictures with their places, light by room; checked, with what is wrong told; no game's words or numbers in it | sectors | M61al | done | rank 1; `sectors/form.hpp`, `sectors/check.hpp`; `kits/gen1` fills it in |
| room.form.later | room left in the form | sloped floors and ceilings, rooms joined over and under each other, and tile maps turned into rooms | sectors | M61al | done | rank 1; the shape (`Surface::slope`, `Room::below` and `above`), refused through `is_plain`; tiles become rooms through the same lines |
| room.form.change | what moves while it is played | a height, a picture or a light changed in the form, and told to whoever draws, collides or listens | sectors | M61al | done | rank 1; `sectors/change.hpp` |

## The sector machine (`sector.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| sector.machine | one machine moves floors and ceilings | each tic a plane goes toward its goal at its speed, and answers whether it went, arrived or met a body; both movements stand on what it says | sectors | M61k | done | rank 1; on the neutral form (M61al); `sectors/movers.hpp` |
| sector.movers | the same moves as solids in the 3D map | the converter's moving solids are placed by the machine, on the shared mover rows, so Quake's movement rides, opens and is blocked alike | sectors | M61k | missing | rank 1; on the neutral form (M61al) |
| sector.fit | things moved with their room | each thing in the room is raised or lowered with the floor, or told it no longer fits | sectors | M61k | done | rank 1; on the neutral form (M61al); `gen1/play.cpp`; asked through `MoverHooks::fits` |
| sector.crush | crushing | 10 points every fourth tic with blood, corpses turned to a pool, dropped items removed; a door that is blocked goes back up | sectors | M61k | missing | rank 1; on the neutral form (M61al) |
| sector.neighbours | heights asked of the rooms beside | lowest, highest, next above, lowest ceiling, over every two-sided line; the next floor asks at most 20 rooms in the original | sectors | M61k | done | rank 1; on the neutral form (M61al); `sectors/neighbours.hpp`; `next_floor` counts the lines to a higher floor |
| sector.tags | lines and rooms joined by a tag | a line moves every room with its tag; a room already moving is left alone | gen1 | M61k | done | rank 1; `gen1/orders.hpp` (`start_tagged`) |
| sector.door | doors | 2 units a tic, 8 for the fast ones, open to 4 under the lowest ceiling beside, wait 150 tics | module | M61k | missing | rank 1; the kit holds the machine, the module the numbers and sounds |
| sector.lift | lifts and platforms | 4 units a tic for a lift, 8 for the fast one, wait 105 tics, half and quarter speeds for the ones that change a picture | module | M61k | missing | rank 1 |
| sector.floor | floors | 1 unit a tic, 4 for the fast ones | module | M61k | missing | rank 1 |
| sector.ceiling | ceilings and crushers | 1 unit a tic, 2 for the fast crusher; a slow crusher slows to an eighth when it meets a body | module | M61k | missing | rank 1 |
| sector.stairs | stairs | each step a floor higher, found by following lines into rooms with the same floor picture; a quarter unit a tic, or 4 | gen1 | M61k | done | rank 1; `gen1/orders.hpp` (`start_stairs`) |
| sector.donut | the ring and the middle | found by the first two-sided lines; half a unit a tic | gen1 | M61k | done | rank 1; `gen1/orders.hpp` (`start_ring`) |
| sector.lights | lights that change | flicker, two blinks, blinks in step, glow, fire: each with its own times | sectors | M61k | done | rank 1; on the neutral form (M61al); `sectors/lights.hpp` |
| sector.switch | switches | the picture flips and back after 35 tics; a switch used once stays; a closing sound, another for the level's end | gen1 | M61k | done | rank 1; `gen1/lines.hpp` (`press_switch`, `return_switches`) |
| sector.switch.pictures | 40 pairs of switch pictures | 19 in every game, 10 more in the full one, 11 more in Doom II; the four-episode edition uses only the first 19 in the original | module | M61k | missing | rank 1 |
| sector.use | use | a line 64 units ahead; the nearest line with a kind answers; a wall with none grunts | gen1 | M61k | done | rank 1; `gen1/lines.hpp` (`use_ahead`) |
| sector.use.side | only from the front | but for one kind that may be used from behind and then does nothing | gen1 | M61k | missing | rank 1 |
| sector.walk | walked over | a line answers when a body's middle passes it; missiles of six kinds never set one off; up to 8 lines a step in the original | gen1 | M61k | missing | rank 1 |
| sector.shot | shot lines | a bullet or a fist that meets the line | gen1 | M61k | missing | rank 1 |
| sector.monsters | what monsters may use | doors by hand without a key, the two door and lift lines, teleporters; never a secret line | module | M61k | missing | rank 1 |
| sector.stop | a lift or crusher stopped and started again | the same tag wakes what was stopped | sectors | M61k | done | rank 1; on the neutral form (M61al); `sectors/movers.hpp` (`stop_movers`, `wake_movers`) |
| sector.limits | 30 lifts, 30 crushers, 16 switches at once | past them the original stops with a line | none | none | not-taken | our design: no limit |
| sector.texture48 | a wall that slides left | line kind 48, a pixel a tic | module | M61k | missing | rank 1 |
| teleport.spot | the goal | the teleport mark in the room with the tag; only from the line's front | gen1 | M61k | done | rank 1; `gen1/teleport.hpp` |
| teleport.effect | what it does | green fog at both ends with its sound, the body turned to the mark, its speed gone, a player held for 18 tics | module | M61k | missing | rank 1 |
| teleport.telefrag | a body at the goal | dies, if a player comes; a monster is refused, but on Doom II's last map | module | M61k | missing | rank 1 |
| spawn.mark | marks that only say a place | player starts 1 to 4, deathmatch starts, the teleport mark, the monster cube's goals | module | M61o | missing | rank 1 |

## Lines walked over, once (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.2 | kind 2 | door opens and stays | module | M61k | missing | rank 1 |
| line.3 | kind 3 | door closes | module | M61k | missing | rank 1 |
| line.4 | kind 4 | door opens, waits, closes; monsters too | module | M61k | missing | rank 1 |
| line.5 | kind 5 | floor rises to the lowest ceiling beside it | module | M61k | missing | rank 1 |
| line.6 | kind 6 | fast crusher starts | module | M61k | missing | rank 1 |
| line.8 | kind 8 | stairs of 8 build slowly | module | M61k | missing | rank 1 |
| line.10 | kind 10 | lift goes down, waits 3 seconds, comes back; monsters too | module | M61k | missing | rank 1 |
| line.12 | kind 12 | light to the brightest beside it | module | M61k | missing | rank 1 |
| line.13 | kind 13 | light to 255 | module | M61k | missing | rank 1 |
| line.16 | kind 16 | door closes and opens again after 30 seconds | module | M61k | missing | rank 1 |
| line.17 | kind 17 | light starts to blink each second | module | M61k | missing | rank 1 |
| line.19 | kind 19 | floor sinks to the highest floor beside it | module | M61k | missing | rank 1 |
| line.22 | kind 22 | platform rises to the next floor and takes the picture in front | module | M61k | missing | rank 1 |
| line.25 | kind 25 | slow crusher starts | module | M61k | missing | rank 1 |
| line.30 | kind 30 | floor rises by its shortest lower wall picture | module | M61k | missing | rank 1 |
| line.35 | kind 35 | light to 35 | module | M61k | missing | rank 1 |
| line.36 | kind 36 | floor sinks fast to 8 above the highest floor beside it | module | M61k | missing | rank 1 |
| line.37 | kind 37 | floor sinks to the lowest and takes that floor's picture and kind | module | M61k | missing | rank 1 |
| line.38 | kind 38 | floor sinks to the lowest floor beside it | module | M61k | missing | rank 1 |
| line.39 | kind 39 | teleport; monsters too | module | M61k | missing | rank 1 |
| line.40 | kind 40 | ceiling rises to the highest beside it, and a floor order with it that does nothing seen | module | M61k | missing | rank 1 |
| line.44 | kind 44 | ceiling comes down to 8 above the floor | module | M61k | missing | rank 1 |
| line.52 | kind 52 | the level ends | module | M61o | missing | rank 1 |
| line.53 | kind 53 | lift goes up and down for ever | module | M61k | missing | rank 1 |
| line.54 | kind 54 | that lift stops | module | M61k | missing | rank 1 |
| line.56 | kind 56 | floor rises to 8 under the ceiling and crushes | module | M61k | missing | rank 1 |
| line.57 | kind 57 | crusher stops | module | M61k | missing | rank 1 |
| line.58 | kind 58 | floor rises 24 | module | M61k | missing | rank 1 |
| line.59 | kind 59 | floor rises 24 and takes picture and kind in front | module | M61k | missing | rank 1 |
| line.100 | kind 100 | stairs of 16 build fast and crush | module | M61k | missing | rank 1 |
| line.104 | kind 104 | light to the darkest beside it | module | M61k | missing | rank 1 |
| line.108 | kind 108 | fast door opens, waits, closes | module | M61k | missing | rank 1 |
| line.109 | kind 109 | fast door opens and stays | module | M61k | missing | rank 1 |
| line.110 | kind 110 | fast door closes | module | M61k | missing | rank 1 |
| line.119 | kind 119 | floor rises to the next floor | module | M61k | missing | rank 1 |
| line.121 | kind 121 | fast lift | module | M61k | missing | rank 1 |
| line.124 | kind 124 | the level ends, to the secret one | module | M61o | missing | rank 1 |
| line.125 | kind 125 | teleport for monsters alone | module | M61k | missing | rank 1 |
| line.130 | kind 130 | floor rises fast to the next floor | module | M61k | missing | rank 1 |
| line.141 | kind 141 | crusher with no grinding sound | module | M61k | missing | rank 1 |

## Lines walked over, every time (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.72 | kind 72 | ceiling comes down to 8 above the floor | module | M61k | missing | rank 1 |
| line.73 | kind 73 | slow crusher starts | module | M61k | missing | rank 1 |
| line.74 | kind 74 | crusher stops | module | M61k | missing | rank 1 |
| line.75 | kind 75 | door closes | module | M61k | missing | rank 1 |
| line.76 | kind 76 | door closes and opens again after 30 seconds | module | M61k | missing | rank 1 |
| line.77 | kind 77 | fast crusher starts | module | M61k | missing | rank 1 |
| line.79 | kind 79 | light to 35 | module | M61k | missing | rank 1 |
| line.80 | kind 80 | light to the brightest beside it | module | M61k | missing | rank 1 |
| line.81 | kind 81 | light to 255 | module | M61k | missing | rank 1 |
| line.82 | kind 82 | floor sinks to the lowest floor beside it | module | M61k | missing | rank 1 |
| line.83 | kind 83 | floor sinks to the highest floor beside it | module | M61k | missing | rank 1 |
| line.84 | kind 84 | floor sinks to the lowest and takes that floor's picture and kind | module | M61k | missing | rank 1 |
| line.86 | kind 86 | door opens and stays | module | M61k | missing | rank 1 |
| line.87 | kind 87 | lift goes up and down for ever | module | M61k | missing | rank 1 |
| line.88 | kind 88 | lift goes down, waits, comes back; monsters too | module | M61k | missing | rank 1 |
| line.89 | kind 89 | that lift stops | module | M61k | missing | rank 1 |
| line.90 | kind 90 | door opens, waits, closes | module | M61k | missing | rank 1 |
| line.91 | kind 91 | floor rises to the lowest ceiling beside it | module | M61k | missing | rank 1 |
| line.92 | kind 92 | floor rises 24 | module | M61k | missing | rank 1 |
| line.93 | kind 93 | floor rises 24 and takes picture and kind in front | module | M61k | missing | rank 1 |
| line.94 | kind 94 | floor rises to 8 under the ceiling and crushes | module | M61k | missing | rank 1 |
| line.95 | kind 95 | platform rises to the next floor and takes the picture in front | module | M61k | missing | rank 1 |
| line.96 | kind 96 | floor rises by its shortest lower wall picture | module | M61k | missing | rank 1 |
| line.97 | kind 97 | teleport; monsters too | module | M61k | missing | rank 1 |
| line.98 | kind 98 | floor sinks fast to 8 above the highest floor beside it | module | M61k | missing | rank 1 |
| line.105 | kind 105 | fast door opens, waits, closes | module | M61k | missing | rank 1 |
| line.106 | kind 106 | fast door opens and stays | module | M61k | missing | rank 1 |
| line.107 | kind 107 | fast door closes | module | M61k | missing | rank 1 |
| line.120 | kind 120 | fast lift | module | M61k | missing | rank 1 |
| line.126 | kind 126 | teleport for monsters alone | module | M61k | missing | rank 1 |
| line.128 | kind 128 | floor rises to the next floor | module | M61k | missing | rank 1 |
| line.129 | kind 129 | floor rises fast to the next floor | module | M61k | missing | rank 1 |

## Lines switch, once (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.7 | kind 7 | stairs of 8 build slowly | module | M61k | missing | rank 1 |
| line.9 | kind 9 | the middle sinks as the ring round it rises, and the ring takes the outer floor's picture | module | M61k | missing | rank 1 |
| line.11 | kind 11 | the level ends | module | M61o | missing | rank 1 |
| line.14 | kind 14 | platform rises 32 and takes the picture in front | module | M61k | missing | rank 1 |
| line.15 | kind 15 | platform rises 24 and takes the picture in front | module | M61k | missing | rank 1 |
| line.18 | kind 18 | floor rises to the next floor | module | M61k | missing | rank 1 |
| line.20 | kind 20 | platform rises to the next floor and takes the picture in front | module | M61k | missing | rank 1 |
| line.21 | kind 21 | lift goes down, waits, comes back | module | M61k | missing | rank 1 |
| line.23 | kind 23 | floor sinks to the lowest floor beside it | module | M61k | missing | rank 1 |
| line.29 | kind 29 | door opens, waits, closes | module | M61k | missing | rank 1 |
| line.41 | kind 41 | ceiling comes down to the floor | module | M61k | missing | rank 1 |
| line.49 | kind 49 | slow crusher starts | module | M61k | missing | rank 1 |
| line.50 | kind 50 | door closes | module | M61k | missing | rank 1 |
| line.51 | kind 51 | the level ends, to the secret one | module | M61o | missing | rank 1 |
| line.55 | kind 55 | floor rises to 8 under the ceiling and crushes | module | M61k | missing | rank 1 |
| line.71 | kind 71 | floor sinks fast to 8 above the highest floor beside it | module | M61k | missing | rank 1 |
| line.101 | kind 101 | floor rises to the lowest ceiling beside it | module | M61k | missing | rank 1 |
| line.102 | kind 102 | floor sinks to the highest floor beside it | module | M61k | missing | rank 1 |
| line.103 | kind 103 | door opens and stays | module | M61k | missing | rank 1 |
| line.111 | kind 111 | fast door opens, waits, closes | module | M61k | missing | rank 1 |
| line.112 | kind 112 | fast door opens and stays | module | M61k | missing | rank 1 |
| line.113 | kind 113 | fast door closes | module | M61k | missing | rank 1 |
| line.122 | kind 122 | fast lift | module | M61k | missing | rank 1 |
| line.127 | kind 127 | stairs of 16 build fast and crush | module | M61k | missing | rank 1 |
| line.131 | kind 131 | floor rises fast to the next floor | module | M61k | missing | rank 1 |
| line.133 | kind 133 | fast door opens with the blue key | module | M61k | missing | rank 1 |
| line.135 | kind 135 | fast door opens with the red key | module | M61k | missing | rank 1 |
| line.137 | kind 137 | fast door opens with the yellow key | module | M61k | missing | rank 1 |
| line.140 | kind 140 | floor rises 512 | module | M61k | missing | rank 1 |

## Lines switch, every time (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.42 | kind 42 | door closes | module | M61k | missing | rank 1 |
| line.43 | kind 43 | ceiling comes down to the floor | module | M61k | missing | rank 1 |
| line.45 | kind 45 | floor sinks to the highest floor beside it | module | M61k | missing | rank 1 |
| line.60 | kind 60 | floor sinks to the lowest floor beside it | module | M61k | missing | rank 1 |
| line.61 | kind 61 | door opens and stays | module | M61k | missing | rank 1 |
| line.62 | kind 62 | lift goes down, waits, comes back | module | M61k | missing | rank 1 |
| line.63 | kind 63 | door opens, waits, closes | module | M61k | missing | rank 1 |
| line.64 | kind 64 | floor rises to the lowest ceiling beside it | module | M61k | missing | rank 1 |
| line.65 | kind 65 | floor rises to 8 under the ceiling and crushes | module | M61k | missing | rank 1 |
| line.66 | kind 66 | platform rises 24 and takes the picture in front | module | M61k | missing | rank 1 |
| line.67 | kind 67 | platform rises 32 and takes the picture in front | module | M61k | missing | rank 1 |
| line.68 | kind 68 | platform rises to the next floor and takes the picture in front | module | M61k | missing | rank 1 |
| line.69 | kind 69 | floor rises to the next floor | module | M61k | missing | rank 1 |
| line.70 | kind 70 | floor sinks fast to 8 above the highest floor beside it | module | M61k | missing | rank 1 |
| line.99 | kind 99 | fast door opens with the blue key | module | M61k | missing | rank 1 |
| line.114 | kind 114 | fast door opens, waits, closes | module | M61k | missing | rank 1 |
| line.115 | kind 115 | fast door opens and stays | module | M61k | missing | rank 1 |
| line.116 | kind 116 | fast door closes | module | M61k | missing | rank 1 |
| line.123 | kind 123 | fast lift | module | M61k | missing | rank 1 |
| line.132 | kind 132 | floor rises fast to the next floor | module | M61k | missing | rank 1 |
| line.134 | kind 134 | fast door opens with the red key | module | M61k | missing | rank 1 |
| line.136 | kind 136 | fast door opens with the yellow key | module | M61k | missing | rank 1 |
| line.138 | kind 138 | light to 255 | module | M61k | missing | rank 1 |
| line.139 | kind 139 | light to 35 | module | M61k | missing | rank 1 |

## Lines pushed by hand (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.1 | kind 1 | door opens, waits, closes; pushed again it turns; monsters too | module | M61k | missing | rank 1 |
| line.26 | kind 26 | blue door opens, waits, closes | module | M61k | missing | rank 1 |
| line.27 | kind 27 | yellow door opens, waits, closes | module | M61k | missing | rank 1 |
| line.28 | kind 28 | red door opens, waits, closes | module | M61k | missing | rank 1 |
| line.31 | kind 31 | door opens and stays, once | module | M61k | missing | rank 1 |
| line.32 | kind 32 | blue door opens and stays, once | module | M61k | missing | rank 1 |
| line.33 | kind 33 | red door opens and stays, once | module | M61k | missing | rank 1 |
| line.34 | kind 34 | yellow door opens and stays, once | module | M61k | missing | rank 1 |
| line.117 | kind 117 | fast door opens, waits, closes | module | M61k | missing | rank 1 |
| line.118 | kind 118 | fast door opens and stays, once | module | M61k | missing | rank 1 |

## Lines shot, once (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.24 | kind 24 | floor rises to the lowest ceiling beside it | module | M61k | missing | rank 1 |
| line.47 | kind 47 | platform rises to the next floor and takes the picture in front | module | M61k | missing | rank 1 |

## Lines shot, every time (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.46 | kind 46 | door opens and stays; a monster's shot too | module | M61k | missing | rank 1 |

## Line kinds left over (`line.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| line.48 | kind 48 | the wall picture slides left for ever | module | M61k | missing | rank 1 |
| line.78 | kinds 78 and 85 | no meaning in the original | none | none | not-taken | does nothing in the original either |
| line.later | kinds from Boom and later | lines other programs added for free levels | none | none | not-taken | not in the original; `doom-ledger-levels.md` lists them |

## Room kinds (`room.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| room.1 | kind 1 | light flickers at random | module | M61k | missing | rank 1 |
| room.2 | kind 2 | light blinks twice a second | module | M61k | missing | rank 1 |
| room.3 | kind 3 | light blinks once a second | module | M61k | missing | rank 1 |
| room.4 | kind 4 | blinks fast and hurts 20 | module | M61k | missing | rank 1 |
| room.5 | kind 5 | hurts 10 every 32 tics | module | M61k | missing | rank 1 |
| room.7 | kind 7 | hurts 5 | module | M61k | missing | rank 1 |
| room.8 | kind 8 | light glows up and down | module | M61k | missing | rank 1 |
| room.9 | kind 9 | a secret: counted once when a player stands in it | module | M61k | missing | rank 1 |
| room.10 | kind 10 | its door closes after 30 seconds | module | M61k | missing | rank 1 |
| room.11 | kind 11 | hurts 20, takes god mode away, and ends the level at 10 health or less | module | M61k | missing | rank 1 |
| room.12 | kind 12 | blinks slowly in step with the others | module | M61k | missing | rank 1 |
| room.13 | kind 13 | blinks fast in step | module | M61k | missing | rank 1 |
| room.14 | kind 14 | its door opens after 5 minutes | module | M61k | missing | rank 1 |
| room.16 | kind 16 | hurts 20 | module | M61k | missing | rank 1 |
| room.17 | kind 17 | light flickers as fire | module | M61k | missing | rank 1 |
| room.suit | the radiation suit | keeps hurting floors off; the two worst let one through now and then | module | M61m | missing | rank 1 |
| room.floor | only on the floor | a body in the air is not hurt | module | M61k | missing | rank 1 |

## The level and its flow (`level.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| level.start | a level starts | things laid out by skill and by game, the totals of kills, items and secrets, the song, the switches and moving pictures | module | M61o | missing | rank 1 |
| level.start.player | a player's start | 100 health, fist and pistol, 50 bullets | module | M61m | missing | rank 1 |
| level.skills | five skills | the lowest halves damage and, like the highest, doubles ammunition; the highest has fast monsters that come back | module | M61o | missing | rank 1 |
| level.exit | the way out | a switch or a line; the next level by number, the secret one from its own exit | module | M61o | missing | rank 1 |
| level.keep | what a player keeps | health, armour, weapons and ammunition; not keys and powers | module | M61o | missing | rank 1 |
| level.secretmaps | secret levels | map 9 of each episode and back to where it belongs; 31 and 32 in Doom II | module | M61o | missing | rank 1 |
| level.death | death alone | use starts the level anew, with the start's weapons | module | M61o | missing | rank 1 |
| level.sky | the sky's picture | by episode, or by map number | module | M61i | missing | rank 1 |
| level.skill.things | things by skill and mode | flags; the original never lays a player's start twice except as a voodoo doll: kept | module | M61o | missing | rank 1 |
| level.boss.e1m8 | both barons dead | the floor with tag 666 sinks | module | M61q | missing | rank 2 |
| level.boss.e2m8 | the cyberdemon dead | the level ends | module | M61q | missing | rank 2 |
| level.boss.e3m8 | the spider mastermind dead | the level ends | module | M61q | missing | rank 2 |
| level.boss.e4m6 | the cyberdemon dead | the fast door with tag 666 opens | module | M61q | missing | rank 2 |
| level.boss.e4m8 | the spider mastermind dead | the floor with tag 666 sinks | module | M61q | missing | rank 2 |
| level.boss.map07 | all mancubi, then all arachnotrons dead | the floor with tag 666 sinks, then the one with 667 rises | module | M61z | missing | rank 3 |
| level.boss.map32 | the hanging figures dead | the door with tag 666 opens | module | M61z | missing | rank 3 |
| level.boss.map30 | the brain shot | rockets burst along it, then the game ends | module | M61z | missing | rank 3 |
| level.body.queue | 32 dead players kept | the oldest is taken away | classic | M61u | missing | rank 2; Quake III Arena keeps such a queue in its module: one shared piece, the count handed in |
| level.console | maps as the other games have them | `map`, `restart`, `changelevel`, the map list and its completion | classic | M61o | missing | rank 1 |
| save.slots | six places | `doomsav0.dsg` to `doomsav5.dsg` with a name of 24 letters | classic | M61s | missing | rank 2; in our own save form, with the series' list |
| save.what | what is kept | players, things, rooms, lines and all that moves | module | M61s | missing | rank 2 |
| save.forgotten | what the original forgets | fire light and switches about to turn back; who a monster was chasing | module | M61s | missing | rank 2; ours keeps them |
| save.old | the original's save files read | raw memory of one old program | none | none | not-taken | tied to the DOS build's memory; recordings carry a game over |
| save.size | the original's size limit | `Savegame buffer overrun` | none | none | not-taken | our design: no limit |

## Cheats (`cheat.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| cheat.iddqd | `iddqd` | god mode and 100 health | module | M61r | missing | rank 2 |
| cheat.idkfa | `idkfa` | every weapon, ammunition, key and 200 armour | module | M61r | missing | rank 2 |
| cheat.idfa | `idfa` | the same without keys | module | M61r | missing | rank 2 |
| cheat.clip | `idspispopd`, `idclip` in Doom II | through walls | module | M61r | missing | rank 2 |
| cheat.behold | `idbehold` and v, s, i, r, a or l | one of the six powers on or off | module | M61r | missing | rank 2 |
| cheat.choppers | `idchoppers` | the chainsaw, and a blink of invulnerability | module | M61r | missing | rank 2 |
| cheat.mypos | `idmypos` | the angle and place in numbers | module | M61r | missing | rank 2 |
| cheat.clev | `idclev` and two digits | to that level | module | M61r | missing | rank 2 |
| cheat.mus | `idmus` and two digits | that level's song | module | M61r | missing | rank 2 |
| cheat.dt | `iddt` on the map | all lines, all things, and back | module | M61r | missing | rank 2 |
| cheat.alone | only when alone | none work in a net game, and the map's one not in a deathmatch | module | M61r | missing | rank 2 |
| cheat.console | the series' cheats | `god`, `noclip`, `give`, `notarget` do the same | classic | M61r | missing | rank 2 |
