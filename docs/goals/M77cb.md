Status: open
Milestone: **The campaign's missions 4 and 5 played through by a bot**: Return to Castle Wolfenstein's levels sfm, factory, trainyard, swf, norway, xlabs and boss2 are played from their start to their exit by commands alone, under the game's own rules
Exit: `rtcw-play` takes each of the seven levels from its start to the level it leads to with every objective met, no cheats, and holds the way he went; what in the game's rules stopped or falsified a level is fixed
Labs: `rtcw-play` (`tests/rtcw_tester_test.cpp`)

Under M77h (the campaign's rules and their tester); each level's steps are in
`rtcw/server/rtcw_tester_plans_4_5.cpp`.
