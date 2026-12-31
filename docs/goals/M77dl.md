Status: done
Milestone: **A way through any level felt out with the game's own body, no bot map needed**: a shared pathfinder for the third generation's kit and the classic games
Exit: `kits/shooterbots` finds the cheapest way from a body to a box or a trigger's own shape by sweeping the player's body over the level as it stands, with a gait for each leg (walk, crouch, jump, climb up, climb down, slide, fall, swim) and a cost for each; it remembers what it felt and feels again near what moved; it says what shuts a way off; a map with no bot map gets bots that can walk it (Return to Castle Wolfenstein's own finder goes in M77fj)
Labs: `se-q3-botmap --ways=30` (the same trips by a bot map and felt out without one, and the time each takes), `se-way`

What stands in `games/shooters_edge/games/rtcw/server/rtcw_tester_way.*` is under version 3 of the
licence: a clean session builds this one through the clean room. What was learnt there: places are
kept on a grid of 12 units and a step's height; what may move (a door, a lift, a body) makes a place
doubtful, and those are felt again every few seconds; doors that open and boards that break are left
out of the sweeps; a fall that hurts is taken by the weak only when nothing else leads there.
From the deep and high places of missions 4 and 5: a leap off an edge onto a floor far below is a leg
of its own; under water places are felt out in height too, and one who dives knows the way up to air;
the same search answers "the nearest place nobody sees" and "the nearest place that sees this"; a
switch is come to on the side it can be seen from; a grating stood on is broken before the ladder
under it.

**Built (2026-12-23) with M77df, one search for both rows.** It lives in `kits/shooterbots`, not in
`kits/gen3`: it asks for nothing but a sweep and lists, so the older games use it as it is. A map of
the third generation with no bot map has two ways to bots that walk it: the kit builds a bot map
from the map file when the match starts (M83c, M77ch), and this search needs none, for a body or a
goal the bot map does not serve and for doors and lifts as they stand now.

**With and without a bot map (`se-q3-botmap --ways=30`, optimised, 2026-12-23).** The same trips
asked of the bot map built from the map file and of the search with nothing built, on Return to
Castle Wolfenstein's maps (none holds a bot map under the name the lab looks for). The bot map
takes every door and wall that opens for open; the search treats them as the game does and names
what stands shut (`way_barred`), so the like-for-like count is the last column:

| Map | Bot map: trips, built in, a trip | No bot map: trips, first look, a trip | With what stands shut let through |
| --- | --- | --- | --- |
| escape1 | 17 of 30, 9.0 s, 0.1 ms | 12 of 30, 4.0 s, 11 ms | 22 of 30 |
| village1 | 8 of 30, 8.7 s, 1.2 ms | 7 of 30, 0.2 s, 160 ms | 12 of 30 |
| church | 17 of 27, 3.8 s, 0.4 ms | 14 of 27, 1.0 s, 4 ms | 14 of 27 |
| mp_beach | 30 of 30, 14.2 s, 10 ms | 25 of 30, 18.7 s, 27 ms | 30 of 30 |

Three maps ran side by side, so times are on the slow side. village1's first look is short because
its first start lies in a small part of the map; the trips after it paid for the rest. On mp_beach
the first look costs more than building the bot map.

**What it still misses:** four of church's trips, all from one item up to one ledge, with nothing
named. The bot map gets there by two hops up steps 32 high near 348 483 1112; why the search does
not is not settled. Climbing ledges narrower than a column, added on the way there, did not cure
it. These ways were found, not played: that generation's move has no `WayStep` yet. Jump pads are
left out of a map read by `way_map`.

On Quake's and Quake II's maps, with every way played by the game's own move: M77df.

**Off in every game.** No game's bots use the search yet: only the labs and the tests call it, and it
adds no setting. A game that takes it up does so behind a setting of its own, off until that game
chooses otherwise; the kit and the classic layer never turn it on.
