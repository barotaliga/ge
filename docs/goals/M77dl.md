Status: open
Milestone: **A way through any level felt out with the game's own body, no bot map needed**: a shared pathfinder for the third generation's kit and the classic games
Exit: `kits/gen3` (or `genres/shooter`, where the traces allow it) finds the cheapest way from a body to a box or a trigger's own shape by sweeping the player's body over the level as it stands, with a gait for each leg (walk, crouch, jump, climb up, climb down, slide, fall, swim) and a cost for each; it remembers what it felt and feels again near what moved; it says what shuts a way off; a map with no bot map gets bots that can walk it; Return to Castle Wolfenstein's own finder is gone
Labs: a row in the kit's bot map lab: ways found on real maps with and without a bot map, and the time each takes

What stands in `games/shooters_edge/rtcw/server/rtcw_tester_way.*` is under version 3 of the
licence: a clean session builds this one through the clean room. What was learnt there: places are
kept on a grid of 12 units and a step's height; what may move (a door, a lift, a body) makes a place
doubtful, and those are felt again every few seconds; doors that open and boards that break are left
out of the sweeps; a fall that hurts is taken by the weak only when nothing else leads there.
From the deep and high places of missions 4 and 5: a leap off an edge onto a floor far below is a leg
of its own; under water places are felt out in height too, and one who dives knows the way up to air;
the same search answers "the nearest place nobody sees" and "the nearest place that sees this"; a
switch is come to on the side it can be seen from; a grating stood on is broken before the ladder
under it.
