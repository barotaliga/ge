Status: open
Milestone: **Return to Castle Wolfenstein's campaign bot runs on the shared solo player**: `rtcw_tester*` keeps only its own answers and tables
Exit: `rtcw_tester*` hands `kits/shooterbots/solo_*` a view of its level (triggers, switches, scenes, saves, exits, who is an enemy) and its levels' steps, and its own player and runner are deleted; all 22 levels still end at the four skills, with no more deaths than before; what the shared part lacks for it goes in there first, asked for as behaviour only
Labs: `rtcw-play`, before and after

The shared part is M77dg and M77dm. It was built through the clean room, so a session on this row works on
the version 3 side and may read both. Likely lacks: scenes that hold the player, enemies only a certain
weapon hurts, and leaning round a corner.
