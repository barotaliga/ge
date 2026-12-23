Status: open
Milestone: **A bot that plays any campaign's level to its exit**: the steps of a level as data, and a player who heals, reloads, fights, tries switches and hunts whoever holds the next door shut
Exit: `kits/shooterbots` holds the player over a game's own answers (who is an enemy, what heals, what a hand or a shot opens, whether a scene holds him); a level's steps are a table of triggers, switches and places; Quake's first episode and Quake II's first unit are played to their exits by it, and Return to Castle Wolfenstein's `rtcw_tester*` keeps only its own answers and tables
Labs: a `campaign-play` lab for each game that has a campaign

Found in Return to Castle Wolfenstein's campaign (M77ca). What stands there is under version 3 of the
licence: a clean session builds this one through the clean room. It walks by M77df's search and is
run by M77dh's runner. What it knows that any game's levels ask of it:

- shut off from a step, he tries every switch he can get to, then hunts the enemies left, since many
  levels open the next part by the fallen;
- a switch may be off or resting: he waits by it; one he used counts only by his own press;
- a bar, a grate or a locked door's beam in his way is shot, crouched too;
- an enemy his fire does nothing to is let be for a while, or his ammunition is gone;
- a scene nothing can cut short is waited out.
