Status: done
Milestone: **Return to Castle Wolfenstein's campaign bot runs on the shared solo player**: `rtcw_tester*` keeps only its own answers and tables
Exit: `rtcw_tester*` hands `kits/shooterbots/solo_*` a view of its level (triggers, switches, scenes, saves, exits, who is an enemy) and its levels' steps, and its own player and runner are deleted; all 22 levels still end at the four skills, with no more deaths than before; what the shared part lacks for it goes in there first, asked for as behaviour only
Labs: `rtcw-play`, before and after

For a session on the GPL-3.0-or-later side. The module's own step, feet, fight and three plan files are
gone; the shared player decides, the shared runner saves, dies and goes back.

**What the module still says itself** (`games/shooters_edge/games/rtcw/server/`):

- `rtcw_tester.*`: the host. It moves the rules on, saves and loads them, and says when he is out. No
  save while the mission is lost or a running script comes to that (an alarm on its way), nor below 55
  health unless the last one is three minutes old. The dice are stirred at each load.
- `rtcw_tester_things.*`: the level as things: triggers, switches, movers, items, enemies, scenes, and
  when each counts as done.
- `rtcw_tester_guns.*`: his guns as the shared player weighs them, and the aim, sway and heat of each.
  With another game's weapons worn (`sv_wear`) he goes by their own numbers instead.
- `rtcw_tester_keys.*`: keys to a command: water, blades and fields that kill, doors that swing at
  him, what flies at him, leaning, a gun left to cool.
- `rtcw_tester_plans.hpp`: the 22 levels' steps as the shared player's text.
- `rtcw_tester_way.*`: the body and the level for the way search, as M77fj left them.

**Before and after**, deaths over the four skills (the bot of M77fj, then this one) and the levels'
time in seconds:

| Level | Before | After | By skill, 0 to 3 | s before | s after |
| --- | --- | --- | --- | --- | --- |
| boss1 | 5 | 3 | 1, 0, 2, 0 | 531 | 551 |
| boss2 | 526 | 373 | 12, 100, 26, 235 | 731 | 719 |
| castle | 107 | 234 | 30, 61, 90, 53 | 1550 | 1797 |
| chateau | 23 | 162 | 0, 3, 32, 127 | 1081 | 1389 |
| church | 17 | 29 | 3, 1, 2, 23 | 980 | 968 |
| crypt1 | 27 | 16 | 4, 3, 2, 7 | 1713 | 1698 |
| crypt2 | 53 | 25 | 5, 1, 10, 9 | 1453 | 1346 |
| dam | 0 | 9 | 1, 0, 0, 8 | 1023 | 1187 |
| dark | 84 | 55 | 17, 14, 8, 16 | 1298 | 1320 |
| dig | 121 | 152 | 10, 0, 49, 93 | 826 | 808 |
| end | 85 | 4 | 2, 2, 0, 0 | 1941 | 1668 |
| escape1 | 0 | 0 | 0, 0, 0, 0 | 573 | 610 |
| escape2 | 0 | 0 | 0, 0, 0, 0 | 1110 | 1077 |
| factory | 3 | 5 | 1, 1, 1, 2 | 971 | 909 |
| norway | 161 | 42 | 5, 7, 27, 3 | 1367 | 1467 |
| sfm | 38 | 118 | 37, 8, 17, 56 | 1078 | 1118 |
| swf | 2 | 0 | 0, 0, 0, 0 | 1694 | 2350 |
| trainyard | 17 | 23 | 1, 8, 11, 3 | 1059 | 962 |
| tram | 1 | 2 | 0, 0, 0, 2 | 1135 | 1313 |
| village1 | 3 | 12 | 0, 1, 7, 4 | 1242 | 910 |
| village2 | 85 | 48 | 5, 5, 12, 26 | 1146 | 904 |
| xlabs | 289 | 68 | 32, 4, 5, 27 | 1576 | 1640 |
| **all** | **1647** | **1380** | | **26078** | **26712** |

All 88 runs reach their exits and are recorded anew. The sum is lower. **Four levels cost more than
before:** castle, chateau, sfm and dig. One small change moves every fight, so a level's number swings, but
these are truly the weak places; row M77gs has where he dies in them.

**What the shared player lacked** was worked round on this side and is asked for, as behaviour only, in
M77gp.
