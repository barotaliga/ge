Status: in progress
Milestone: **The campaign's missions 1 to 3 played through by a bot**: every level from its start to its exit under the game's own rules, by a player's commands alone, and what stops or falsifies a level mended
Exit: `rtcw-play` ends each level of missions 1 to 3 on every skill with its exit reached, a golden trail for each; the levels' steps are data of their own
Labs: `rtcw-play`

**The plans apart (2026-12-22).** Each group of missions keeps its levels' steps in a file of its
own (`rtcw/server/rtcw_tester_plans_1_3.cpp`, `_4_5.cpp`, `_6_7.cpp`), found by
`rtcw_tester_plan` through `rtcw_tester_plans.hpp`, so the levels are written side by side.

**A player who looks after himself (2026-12-22).** The bot heals when it is badly hurt, from as far
off as it takes, and reloads when it is quiet. Shut off from a step he tries the switches he can get
to, then hunts whoever of the enemy is left, as many levels open their next part by the fallen. He
waits out of a door's swing, keeps clear of brinks and of the slick tops of banisters (the maps put
them there so that nobody stands on them), and knows a wall only a charge brings down from boards a
gun breaks. Like a person he saves in quiet moments and goes on from a save when he dies: one he
died from four times is behind him and he goes further back (`--loads=0` plays without). A fight's
end turns on the smallest change, so this is what makes a level's end hold.

| level | skill 0 | 1 | 2 | 3 | steps of the plan |
| --- | --- | --- | --- | --- | --- |
| escape1 | out | out | out | out | 17 |
| escape2 | out | out | out | out | 20 |
| tram, village1, crypt1, crypt2, church, boss1 | | | | | none yet |

**Rules mended on the way.** A dead body lying in a doorway kept a swinging door from ever opening:
the door turned back from it each time. The campaign's dead hold up no door and no lift now. A
level's scripts stood still in its first second and while it is left, so what a level sets up at
once, or two things told one script in that second, was lost; they run on now. A rider on a floor
that tilts (a cable car) was taken for stuck in it and left behind: a body's foot is round, so the
floor carries him. A player held still, as while a scene plays, is a point to what he stands in: a
trigger he only just reached, as a level's exit, does not start its scene over and over.

**To write a level's plan**: `rtcw-play --map=<map> --ways=1` says which triggers, doors and
switches can be got to from the start and what shuts off the rest; `--trace=1` says each second
where he is and what he is about, and `--trace=2` each command.
