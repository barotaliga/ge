Status: open
Milestone: **A way found by the player's own move, for every shooter's bots**: a search from where he stands that tries each walk, crouch, jump, fall, ladder and leap with the move itself, with nothing made ready for the level beforehand
Exit: `kits/shooterbots` holds the search over a level the game hands in (a sweep, what is in a point, which doors open to a hand); it climbs ladders up and down, leaps gaps at a run, stoops under grates, keeps off brinks, and says what shuts off a place it cannot get to; a Quake and a Quake II level are searched by it in a test, and Return to Castle Wolfenstein's `rtcw_way*` is gone
Labs: `se-nav` (the found ways beside the made map's)

Found in Return to Castle Wolfenstein's campaign (M77ca), where the characters' bot maps do not cover
the player's way. What stands there is under version 3 of the licence: a clean session builds this
one through the clean room. It is a complement of the made nav (`nav.hpp`), for places a map
maker's nav leaves out and for levels that have none.
