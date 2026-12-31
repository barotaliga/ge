Status: done
Milestone: **The campaign's missions 4 and 5 played through by a bot**: Return to Castle Wolfenstein's levels sfm, factory, trainyard, swf, norway, xlabs and boss2 are played from their start to their exit by commands alone, under the game's own rules
Exit: `rtcw-play` takes each of the seven levels from its start to the level it leads to with every objective met, no cheats, and holds the way he went; what in the game's rules stopped or falsified a level is fixed
Labs: `rtcw-play` (`tests/rtcw_tester_test.cpp`)

Under M77h (the campaign's rules and their tester); each level's steps are in
`games/rtcw/server/rtcw_tester_plans_4_5.cpp`.

- **In**: the tester fights as a person does (`games/rtcw/server/rtcw_tester_fight.hpp`): heads when they
  show, a scope or the truest gun far off, bursts his aim settles between, out of sight to reload,
  aside from rockets; one far off he shoots in passing. His ways slide down what is too steep to
  stand on, take falls that cost a little health, and find a place out of sight. He squares up to a
  ladder and shoots open what covers it. escape1 on skill 1 ends with 80 health (34 before).
- **Rule faults that stopped a level, mended**: a script's lift left its rider behind, as the script
  heard it had arrived before the rider was moved (sfm); a door the level itself uses now opens
  whatever locks it, waits anew when open and turns back while it moves (swf); the markers scripts
  send characters to stand on the floor (trainyard); a breakable or a trigger with an angle was
  linked in a box wide enough for every turn, and the fallen near it never got up (boss1).
- **What the later levels taught him**: swimming and holding his breath, a jump off a deep edge,
  crates climbed one by one, the big gun turning before a tough one arrives, cover from a gun that
  has come up to speed, a switch pressed from the side he sees it on, a grating over a ladder shot,
  two leaves of one doorway told apart from two doors, a charge's place kept once chosen, a jump
  that comes down with his middle over the crate, a new way when he misses a ladder, a gap between
  two rows of cells he slips through sideways, a thing out of reach let be for long, a window's sill
  thinner than he is, walking on from two far off he shoots at in turn and in vain. Stuck for four
  minutes he goes back to a save from before the step, twice at most, and the lab counts it
  (`stuck`).
- **Left for other rows**: fighting by what the enemy holds as a skill of the shooter's bots
  (`M77di`), the finder's water, jumps and sight (`M77dl`).

Out by its exit, and the saves he went on from (goldens in `rtcw-play`, which holds missions 1 to 3 and
6 and 7 to the same bot):

| Level | skill 0 | 1 | 2 | 3 |
| --- | --- | --- | --- | --- |
| sfm | out, 0 | out, 15 | out, 0 | out, 0 |
| factory | out, 2 | out, 3 | out, 2 | out, 0 |
| trainyard | out, 0 | out, 0 | out, 2 | out, 2 |
| swf | out, 3 | out, 0 | out, 7 | out, 2 |
| norway | out, 1 | out, 22 | out, 117 | out, 8 |
| xlabs | out, 22 | out, 13 | out, 353 | out, 213 |
| boss2 | out, 35 | out, 11 | out, 58 | out, 76 |
