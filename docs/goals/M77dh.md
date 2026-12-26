Status: in progress
Milestone: **A lab that plays levels with saves, for every game**: a run that saves in quiet moments, goes on from a save after a death, and is held to a golden trail
Exit: `engine/play` (or the lab beside it) runs any game whose state can be kept and set back: it keeps the last few saves, leaves behind one that was died from too often, starts a run part way into a level, lists what can be reached from a place and what shuts off the rest, and hashes the trail; the campaign labs of Quake, Quake II and Return to Castle Wolfenstein are built on it
Labs: the sample game's, by a level it can die in

Found in Return to Castle Wolfenstein's campaign (M77ca, `rtcw_play_lab.cpp`). What stands there is
under version 3 of the licence and this one is the engine's: a clean session builds it through the
clean room. A fight's end turns on the smallest change, so without saves a level's golden is lost
to every change of the rules; with them a run ends on every skill.

**The engine's half is in** (`engine/play/level_run.hpp`, `level_saves.hpp`, `level_reach.hpp`,
`level_report.hpp`; the sample level and `level-run`; `docs/labs.md` § Level labs). On the sample
level the bot gets through at every skill; with only the save at the start the hardest takes 460
times as long.

**Left**: the campaign labs of Quake and Quake II, then Return to Castle Wolfenstein's, each made a
`LevelGame` with its own loop taken out. Their kept rows are written anew by that change.
