Status: in progress
Milestone: **The campaign's missions 4 and 5 played through by a bot**: Return to Castle Wolfenstein's levels sfm, factory, trainyard, swf, norway, xlabs and boss2 are played from their start to their exit by commands alone, under the game's own rules
Exit: `rtcw-play` takes each of the seven levels from its start to the level it leads to with every objective met, no cheats, and holds the way he went; what in the game's rules stopped or falsified a level is fixed
Labs: `rtcw-play` (`tests/rtcw_tester_test.cpp`)

Under M77h (the campaign's rules and their tester); each level's steps are in
`rtcw/server/rtcw_tester_plans_4_5.cpp`.

- **In**: the tester fights as a person does (`rtcw/server/rtcw_tester_fight.hpp`): heads when they
  show, a scope or the truest gun far off, bursts his aim settles between, out of sight to reload,
  aside from rockets; one far off he shoots in passing. His ways slide down what is too steep to
  stand on, take falls that cost a little health, and find a place out of sight. He squares up to a
  ladder and shoots open what covers it. escape1 on skill 1 ends with 80 health (34 before).
- **Rule faults that stopped a level, mended**: a script's lift left its rider behind, as the script
  heard it had arrived before the rider was moved (sfm); a door the level itself uses now opens
  whatever locks it, waits anew when open and turns back while it moves (swf); the markers scripts
  send characters to stand on the floor (trainyard).
- **Next**: factory (10 of its 16 steps on every skill), trainyard (its first objective), then swf,
  sfm and mission 5.
