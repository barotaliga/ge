Status: done
Milestone: **The campaign's missions 1 to 3 played through by a bot**: every level from its start to its exit under the game's own rules, by a player's commands alone, and what stops or falsifies a level mended
Exit: `rtcw-play` ends each level of missions 1 to 3 on every skill with its exit reached, a golden trail for each; the levels' steps are data of their own
Labs: `rtcw-play`

**The plans apart (2026-12-22).** Each group of missions keeps its levels' steps in a file of its
own (`games/rtcw/server/rtcw_tester_plans_1_3.cpp`, `_4_5.cpp`, `_6_7.cpp`), found by
`rtcw_tester_plan` through `rtcw_tester_plans.hpp`, so the levels are written side by side.

**A player who looks after himself (2026-12-22).** The bot heals when it is badly hurt, from as far
off as it takes, and reloads when it is quiet. Shut off from a step he tries the switches he can get
to, then hunts whoever of the enemy is left, as many levels open their next part by the fallen. He
waits out of a door's swing, keeps clear of brinks and of the slick tops of banisters (the maps put
them there so that nobody stands on them), and knows a wall only a charge brings down from boards a
gun breaks. Like a person he saves in quiet moments and goes on from a save when he dies: one he
died from four times is behind him and he goes further back (`--loads=0` plays without). A fight's
end turns on the smallest change, so this is what makes a level's end hold.

**What the levels asked of him (2026-12-22).** He finds his way by trying the player's own move, so
each of these is one more thing the move can do: a ladder up and down again, a gap leapt at a run, a
grate stooped under, a low hop with his head down, a stride over a crack that only a run carries him
over, and a drop down a shaft where the plan says so (`Goal::kDrop`: the village's way out hangs in
one). He keeps off the plates that set a trap going and off what they have hurt him with, waits by a
blade till it is still, and runs through one that never stops. A switch may be off or resting: he
waits by it, and one he has pressed he does not press again. An objective that asks for so many dead
is a step of its own (`Goal::kHunt`). Through a scope he stands still, takes the sway off his aim
and fires once the shot can only stray about as wide as the enemy; on his way he takes a gun for
near by. One who gets within arm's length he backs away from, where the floor goes on behind him.

| level | skill 0 | 1 | 2 | 3 | steps of the plan |
| --- | --- | --- | --- | --- | --- |
| escape1 | out | out | out | out | 16 |
| escape2 | out | out | out | out | 18 |
| tram | out | out | out | out | 20 |
| village1 | out | out | out | out | 10 |
| crypt1 | out | out | out | out | 21 |
| crypt2 | out | out | out | out | 14 |
| church | out | out | out | out | 11 |
| boss1 | out | out | out | out | 6 |

He never saves with less than 30 health, goes back by two saves (by more only once a fight has
stayed lost for long), and keeps the first of
all to the end, so a run never finds itself with nothing to go on from.

The big gun takes most of a second to turn up to speed, which a giant with one of its own does not
leave him. So he takes it out when a giant near by is after him, sets it turning before he comes up a
ladder to it and keeps it turning while his aim swings round. He spends no more rockets on one they
do nothing to, picks up what heals him and rockets that lie behind something, and takes on again
whoever hurts him.

**What missions 6 and 7 asked on top (2026-12-23).** A step may say how long he keeps to a place
(the way out of the ruined laboratory opens only to one who waits on a strip clear of the falling
roof), or that he goes on whoever shoots at him (`Goal::kInHaste`: the last level shuts the way
behind its boss). A button that somebody stands in the way of comes out again and has set nothing
off, so he presses it once more. Off a ladder to a floor beside it he climbs above it first.

**Rules mended on the way.** A dead body lying in a doorway kept a swinging door from ever opening:
the door turned back from it each time. The campaign's dead hold up no door and no lift now. A
level's scripts stood still in its first second and while it is left, so what a level sets up at
once, or two things told one script in that second, was lost; they run on now. A rider on a floor
that tilts (a cable car) was taken for stuck in it and left behind: a body's foot is round, so the
floor carries him. A player held still, as while a scene plays, is a point to what he stands in: a
trigger he only just reached, as a level's exit, does not start its scene over and over. A block that
a script moves left behind whoever stood on it, as the script put it in its place before its riders
were pushed along; the push comes first now (with M77cb), so the second crypt's rising block lifts
him.

**To write a level's plan**: `rtcw-play --map=<map> --ways=1` says which triggers, doors and
switches can be got to from the start and what shuts off the rest; `--trace=1` says each second
where he is and what he is about, and `--trace=2` each command.
