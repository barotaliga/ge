Status: done
Milestone: **Any game's single-player levels played from start to exit by a bot**: the level plan and its lab for every classic game with a campaign
Exit: a shared tester (`kits/shooterbots`) plays a level by a list of steps (reach a trigger or a place, use, ride, break, kill, lie in wait) through the player's own commands, saves in quiet moments and goes on from an earlier save when it dies, and holds each run to a golden trail; it lists what can be got to from the start and what shuts the rest off; Quake and Quake II each hand in a game's part (its triggers, switches, saves and exits), and Quake's first episode and Quake II's demo are played to their ends (Return to Castle Wolfenstein's part: M77gk)
Labs: `campaign-play`, the one lab of M77dg and this row

What stands in `games/shooters_edge/games/rtcw/server/rtcw_tester.*` and `games/rtcw/labs/rtcw_play_lab.cpp` is
under version 3 of the licence: a clean session builds this one through the clean room. It has found
rule faults no unit test had: doors that a level's script could not open, scripts that stood still
for a second, dead bodies that held doors open.

Built with M77dg, whose file holds the results. The runner is `kits/shooterbots/solo_game` on the
engine's level run (M77dh): it plays a level by its steps, saves when it is quiet, loads an older save
when he dies or is stuck, and hashes the trail; `solo_reach` lists what can be got to and what shuts off the rest (the lab's
`--reach`). The lab draws each trail over the level's own floors from above.
