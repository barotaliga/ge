Status: open
Milestone: **A looping sound whose loudness changes while it plays**: a thing's loop follows the volume the game gives it each frame
Exit: the shared player of recordings and live games (`games/shooters_edge/client/demo_sound.cpp`) steers a running loop's volume; Return to Castle Wolfenstein's flamethrower hisses louder while it turns without its seats (`rtcw_gun_voices`)
Labs: a test of the shared player

**Why.** The player reads a loop's loudness only where it starts, so a game must move a loop to
another entity to make it louder. Any game with an engine, a fire or a machine that grows louder gains.
