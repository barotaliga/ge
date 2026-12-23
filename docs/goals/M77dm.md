Status: open
Milestone: **Any game's single-player levels played from start to exit by a bot**: the level plan and its lab for every classic game with a campaign
Exit: a shared tester (`kits/shooterbots`, the lab half in `engine/play` or `genres/shooter`) plays a level by a list of steps (reach a trigger or a place, use, ride, break, kill, lie in wait) through the player's own commands, saves in quiet moments and goes on from an earlier save when it dies, and holds each run to a golden trail; it lists what can be got to from the start and what shuts the rest off; Quake, Quake II and Return to Castle Wolfenstein each hand in a game's part (its triggers, switches, saves and exits), and Quake's and Quake II's first episodes are played to their ends
Labs: `level-play`, one for every game

What stands in `games/shooters_edge/rtcw/server/rtcw_tester.*` and `rtcw/labs/rtcw_play_lab.cpp` is
under version 3 of the licence: a clean session builds this one through the clean room. It has found
rule faults no unit test had: doors that a level's script could not open, scripts that stood still
for a second, dead bodies that held doors open.
