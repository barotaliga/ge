# Doom ledger: matches, remix and the modern look

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is a game of its own on the same kit; the original's source is one program for both, so its items are here too.

This half: what the original did over a network, what our server does instead, its things in the other games, and the look above quality 0.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `doom` for `games/shooters_edge/games/doom/`, `doom2` for `games/shooters_edge/games/doom2/`, `module` for a row each of the two games' modules fills in for itself); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 36 (2 at rank 1, 17 at rank 2, 17 at rank 3).

## The original's net game (`net.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| net.lockstep | every machine runs the whole game and shares moves | up to four players, each tic waits for everybody's move, 12 tics kept | none | none | not-taken | our design: our own server and the series' protocol |
| net.setup | how machines find each other | a packet with skill, rules and map from the first one; the version must be the same | none | none | not-taken | our design: the series' join, lists and hub |
| net.check | a check that all games agree | the original stops with a line when two differ | none | none | not-taken | our design: the server holds the one game |
| net.drivers | the DOS drivers for network cards and cables | programs beside the game | none | none | not-taken | nothing to run them on |

## A match on our server (`serve.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| serve.rules | Doom's rules on the server | the 35 tics a second run on the server; a client hears snapshots | gen1 | M61u | missing | rank 2 |
| serve.rate | 35 steps beside the server's own rate | the game's clock steps whole tics whatever the server's frame is | classic | M61l | missing | rank 1 |
| serve.protocol | the series' protocol | joining, moves, snapshots, events and settings through the shared wire | classic | M61u | missing | rank 2 |
| serve.predict | the player's own move ahead of the server | the same step run by the client, with the rooms that move | classic | M61u | missing | rank 2 |
| serve.coop | co-op | up to the map's four starts and more by turns; keys stay, weapons stay; dead players come back | gen1 | M61u | missing | rank 2 |
| serve.deathmatch | deathmatch | weapons stay, items do not come back | gen1 | M61u | missing | rank 2 |
| serve.altdeath | the second deathmatch | items come back after 30 seconds, weapons too | gen1 | M61u | missing | rank 2 |
| serve.spawn | deathmatch starts | 20 tries at a free one; needs four; never in another body, unless none is free | gen1 | M61u | missing | rank 2 |
| serve.frags | frags | a kill counts one, one's own death takes one | classic | M61u | missing | rank 2; the series' match rules (`serve.fraglimit`), its numbers handed in |
| serve.timer | a time limit | the level ends after so many minutes | classic | M61u | missing | rank 2; the series' match rules (`serve.fraglimit`), its numbers handed in |
| serve.fraglimit | the series' match rules | frag and time limits, warm-up, teams, overtime, votes, referees | classic | M61u | missing | rank 2 |
| serve.more | more than four players | the original has four; the server takes as many as the series does, with colours from the shared list | classic | M61u | missing | rank 2 |
| serve.view | seeing through another's eyes | F12 in co-op; in a deathmatch not | gen1 | M61u | missing | rank 2 |
| serve.skill | skill and monsters on a server | asked by the server's settings, `nomonsters`, `respawn` and `fast` too | gen1 | M61u | missing | rank 2 |
| serve.maps | map lists | the archive's maps offered by mode | classic | M61u | missing | rank 2 |
| serve.cheats | cheats only where allowed | as the other games | classic | M61u | missing | rank 2 |
| serve.files | a level pack a server plays | its name and sum told to the client, which looks for it at home; the game's own archive is never sent | classic | M61u | missing | rank 2 |

## Its weapons, monsters and items in the other games (`remix.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| remix.in.weapons | its weapons in the other games | the flat picture in the hand, its shots, its sounds and its ammunition | classic | M61a | missing | rank 3 |
| remix.in.items | its items in the other games | by role, as flat pictures that face the eye | classic | M61a | missing | rank 3 |
| remix.in.monsters | its monsters in the other games | by part: thinking, shots, pain and death at home's numbers, drawn from eight sides | classic | M61b | missing | rank 3 |
| remix.in.sounds | its sounds in the other games | by the shared names for sounds | classic | M61a | missing | rank 3 |
| remix.in.bar | its bar in the other games | the face and numbers over the shared readings | classic | M61a | missing | rank 3 |
| remix.in.light | a flat picture's shadow and light | its outline cast by lamps, its shape lit above quality 0 | engine | M61c | missing | rank 3 |
| remix.in.own | our own weapons and items in Doom | the series' own, as Doom's kind of picture when that stage comes | none | none | not-taken | a later stage, as the owner set on 2026-12-30: 3D models are then always turned into sprites |
| remix.out | the other games' things in Doom | models turned into sprites | none | none | not-taken | a later stage, as the owner set on 2026-12-30 |
| remix.move | Quake's move on Doom's maps | walking, jumping and looking up, doors and lifts ridden, every map reachable from start to exit | classic | M61x | missing | rank 2 |
| remix.maps.other | Doom's own move on the other games' maps | the original's move reads rooms and lines, which those maps lack | none | none | not-taken | no rooms and lines to read; its weapons and monsters go there instead |

## The look above quality 0 (`look.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| look.ladder | `r_quality` 1 to 10 | each step of the shared ladder says what Doom's maps and sprites get | gen1 | M61y | missing | rank 3 |
| look.smooth | smooth between steps | eyes, bodies and moving rooms between two tics | classic | M61y | missing | rank 3 |
| look.truecolour | light without bands | by the room's level and distance in full colour | gen1 | M61y | missing | rank 3 |
| look.enhance.textures | sharper walls, floors and sprites | the series' enhancer over the archive's pictures, in the player's cache | classic | M61y | missing | rank 3 |
| look.enhance.sounds | cleaner sounds | the series' sound enhancer | classic | M61y | missing | rank 3 |
| look.enhance.music | music with better instruments | other voices for the same songs | engine | M61y | missing | rank 3; the FM voice is there (M61e), others are not; written by an engine thread |
| look.lamps | lamps where the map has lights | lamps, torches, bright walls and bright floors become light | gen1 | M61y | missing | rank 3 |
| look.liquids | nukage, water, blood and lava that live | the series' liquids on the floors with those pictures | gen1 | M61y | missing | rank 3 |
| look.sky | a better sky | the picture sharpened, or the series' skies | classic | M61y | missing | rank 3 |
| look.sprites | sprites with light and shadow | see `remix.in.light` | engine | M61c | missing | rank 3 |
| look.blood | blood, holes, smoke and cases | the series' marks and effects on Doom's shots | gen1 | M61y | missing | rank 3 |
| look.left.out | a build without the enhancer | looks as quality 0 | classic | M61y | missing | rank 3 |
