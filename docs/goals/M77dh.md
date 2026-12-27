Status: done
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

**Quake's and Quake II's half is in** (`kits/shooterbots/solo_game.hpp`: the shared solo player as
one `LevelGame` over either game's host; `campaign-play`). The lab holds a kept row a level, skill and seed
(`solo_plans.hpp`) and fails when a level that ended no longer does. Nine seeds of Quake's first episode and
Quake II's demo at skills 0 and 1, before and after; every run ends:

| Levels | Runs | End, before and after | Returns before | Returns after | Level time before, s | after | Played before, s | after |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| E1M1 | 9 | 9, 9 | 4 | 4 | 816 | 865 | 2467 | 2628 |
| E1M2 | 9 | 9, 9 | 4 | 8 | 2828 | 3304 | 2985 | 3601 |
| E1M3 | 9 | 9, 9 | 56 | 48 | 1764 | 2064 | 2580 | 2651 |
| E1M4 | 9 | 9, 9 | 15 | 14 | 1616 | 1488 | 1816 | 1693 |
| E1M5 | 9 | 9, 9 | 21 | 157 | 4638 | 4738 | 4920 | 10261 |
| E1M6 | 9 | 9, 9 | 10 | 13 | 1636 | 1765 | 3773 | 6666 |
| E1M7 | 9 | 9, 9 | 0 | 0 | 516 | 528 | 516 | 528 |
| E1M8 | 9 | 9, 9 | 5 | 6 | 2664 | 2692 | 2754 | 2754 |
| Quake II demo, skill 0 | 4 | 4, 4 | 12 | 8 | 690 | 787 | 1608 | 1377 |
| Quake II demo, skill 1 | 4 | 4, 4 | 5 | 5 | 630 | 676 | 785 | 768 |
| **all** | **80** | **80, 80** | **132** | **263** | **17798** | **18907** | **24204** | **32927** |

- With the engine's saves alone Quake II's `demo3` at skill 1 no longer ended: he saved in a pit that floods
  and drowned after every return. What the level does, it does again. So the game now refuses to go back to
  a save after which the level itself killed him twice, or after which he was stuck before, and the run
  takes the one before it.
- **Longer in vain, and why**: the patience at a goal runs on the level's own clock, which goes back with
  each return, so dying over and over at one goal is never too long at it. The old loop counted the time
  played and went further back after 400 s. E1M5 is where it shows (one seed: 93 returns in 278 s of level).

**One runner, and the old loop is gone.** `kits/shooterbots/solo_run` is one call over the engine's run, and
the level game moved from the labs into the kit (`solo_game`), so any shooter's campaign lab links it. The
level game takes a command's length (14 ms; Wolfenstein's frame is 50), begins at any step or place
(`start_at`; the lab's `--step` and `--from`), and keeps a won fight: when whoever a `slay` step was about is
dead, that moment is kept beside the last save though others are still at him, and gone back to twice. It
uses the engine's limit on the time PLAYED at a goal (`goal_played_s`, 400 s). The same 80 runs, before this
change and after it:

| Levels | Runs | End, before and after | Returns before | Returns after | Level time before, s | after | Played before, s | after |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| E1M1 | 9 | 9, 9 | 4 | 4 | 865 | 865 | 2628 | 2628 |
| E1M2 | 9 | 9, 9 | 8 | 8 | 3304 | 3304 | 3601 | 3601 |
| E1M3 | 9 | 9, 9 | 48 | 48 | 2064 | 2064 | 2651 | 2651 |
| E1M4 | 9 | 9, 9 | 14 | 14 | 1488 | 1488 | 1693 | 1693 |
| E1M5 | 9 | 9, 9 | 157 | 116 | 4738 | 4815 | 10261 | 8224 |
| E1M6 | 9 | 9, 9 | 13 | 14 | 1765 | 1767 | 6666 | 6267 |
| E1M7 | 9 | 9, 9 | 0 | 0 | 528 | 534 | 528 | 534 |
| E1M8 | 9 | 9, 9 | 6 | 6 | 2692 | 2692 | 2754 | 2754 |
| Quake II demo, skill 0 | 4 | 4, 4 | 8 | 7 | 787 | 726 | 1377 | 1189 |
| Quake II demo, skill 1 | 4 | 4, 4 | 5 | 5 | 676 | 676 | 768 | 768 |
| **all** | **80** | **80, 80** | **263** | **222** | **18907** | **18931** | **32927** | **30309** |

**Return to Castle Wolfenstein's kept runs are written anew.** Its lab plays through `solo_run`, so every
run moved. All 26 levels end at all four skills, 104 runs of 104, and each trail is in `kGoldens`:

| Skill | Runs | End | Returns | Level time, s | Played, s |
| --- | --- | --- | --- | --- | --- |
| 0 | 26 | 26 | 520 | 8177 | 27172 |
| 1 | 26 | 26 | 296 | 8094 | 14711 |
| 2 | 26 | 26 | 478 | 8108 | 19152 |
| 3 | 26 | 26 | 612 | 8725 | 24281 |

One level can weigh as much as the rest: `xlabs` at skill 0 took 338 of its 520 returns, `assault` at skill 3
217 of 612. The longest run, `baseout` at skill 3, takes 27 minutes on a container's core; all 104 take
about an hour and a half, three at a time.
