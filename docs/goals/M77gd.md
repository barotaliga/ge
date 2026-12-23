Status: in progress
Milestone: **The shared way search gets through what a real level asks of it**: ten faults seen by the first bot that lives by it, mended in the kit
Exit: each fault has a small level of boxes as its test, found and played by a game's own move; the twelve maps of M77df are walked no worse than before
Labs: `se-way`, before and after

Seen when Return to Castle Wolfenstein's bot was moved onto the search (M77fj), and described to this
row as behaviour only. What is built stays off in every game, as in M77df.

| Fault | State |
| --- | --- |
| 1. A gap 4 wider than he is, between two columns, was found only from right before its wall | mended |
| 2. A flooded opening he fits only between two of the search's heights was never entered | mended |
| 3. Up onto a ledge where he can only stoop he never pressed jump | mended |
| 4. At a ladder's top he let himself down without facing the rungs | mended |
| 5. The leap has a speed of its own (a sprint worth it only for a leap); 0 is the run's | open |
| 6. Before a leap that asks for a run-up he comes to the edge at full run and goes over | open |
| 7. A fall with one turn in the air, round a wall's end (church, from 296 489 1176 to 272 528 1136) | open |
| 8. A hop over a gap 16 wide onto a ledge 48 higher is refused: he lands short of the edge | open |
| 9. A ladder whose face stands before the edge over it: stepping off 26 on is still on the edge | open |
| 10. Wide, deep water with a goal out of reach takes over a minute to feel out; under 30 s is wanted | open |

**What was wrong (2026-12-23).**

- 1: the walls beside a gap were felt for at one fixed depth, 8 past his body. They are now felt for
  just past the face that stopped him, wherever that stands, and a spot counts only if he gets on
  from it (`WayLook::gap`).
- 2: `WayLook::opening` measures the opening ahead of a swimmer and gives it a place of its own at the
  height and to the side where he fits, held to exactly (`kWayTight`). Only where the grid's own
  places can not fit: with 32 or more of play in height and 16 to the side one of them does.
- 3: the feet jump standing and stoop once off the floor. A body that can not stoop in the air
  (`WayWalker::low_in_air`) gets no such leg.
- 4: the way itself had lost which way the rungs face, when a ladder's leg took the place of a hurting
  fall to the same foot. It is kept now, and he turns to them on the floor above, goes out over the
  edge backwards and slowly, and stays off the edge until a step no longer takes him back up. A
  game that reads `WayKeys` itself must take `ahead` under 0 and the new `side`.
- On the way: a leap that took the place of another leg had lost its speed the same way, and a bank
  whose slope begins under the floor made for is tried from deeper while the kick does not come.

**On real maps (`se-way --trips=30`, optimised, the twelve maps of M77df, 354 trips).** Every way found
is walked to its end by the game's own move, before and after.

| | Before | After |
| --- | --- | --- |
| With a way | 164 | 167 (demo1: 26, now 29) |
| Shut off by a named door, walked with it open | 135 | 143 (e1m3: 15, now 23) |
| No way and no door named | 55 | 44 |
| Places felt out | 186,443 | 190,483 |
