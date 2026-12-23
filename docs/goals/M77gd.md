Status: done
Milestone: **The shared way search gets through what a real level asks of it**: fourteen faults seen by the first bot that lives by it, mended in the kit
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
| 5. The leap has a speed of its own (a sprint worth it only for a leap); 0 is the run's | mended |
| 6. Before a leap that asks for a run-up he came to the edge at full run and went over | mended |
| 7. A fall with one turn in the air, round a wall's end | not cheap: row M77ge |
| 8. A hop over a gap 16 wide onto a ledge 48 higher was refused: he lands short of the edge | mended |
| 9. A ladder whose face stands before the edge over it: stepping off 26 on was still on the edge | mended |
| 10. Wide, deep water with a goal out of reach took over a minute to feel out | mended |
| 11. A hiding place left no room past his shoulders | mended: 20 to spare to each side |
| 12. On rough ground he flew past a place and turned to and fro without losing patience | mended |
| 13. A ladder whose face leans back, 80 degrees steep, was refused: he was felt up straight from its foot | mended |
| 14. A notch in a wall whose floor is a strip 6 wide between steep sides was not gone through | mended |
| 15. With a longest way given (`most_s`) every place within that time was looked at, in all directions | mended |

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
- 5: `WayWalker::leap` is the speed he leaves the ground at, `WayKeys::sprint` asks for it, only on the
  run-up and in the air.
- 6: he slows for the last floor before a leap he must first back up for, as he did before a turn.
- 8: a leap that meets a ledge's face while he still rises goes up along the face and over it, as his
  body does (`WayLook::fly`).
- 9: at the ladder's top he tries 8 and 16 further on too.
- 10: far from every wall (`WayLook::open_water`) only the top and the bottom of the water are felt
  out, every second column, with one straight leg down between them. A pool of 5120 by 5120 by 1024
  with the goal shut off: 41.0 s and 2,867,168 places before, 2.9 s and 309,139 after, optimised.
- 11: `WayGoal::spare`, 20 unless the game says otherwise.
- 12: a place he walks to counts as reached up to 40 over it, and in the air once he is level with it;
  4 seconds on one step on foot and the way is lost, so a new one is asked for.
- 13: up and down, the search follows the face from where he last touched its rungs
  (`WayLook::climb`, `WayLook::descend`), and a steep side with rungs is no slope he slides down.
  Played at 87, 80 and 70 degrees, 142 and 400 high, into a duct he stoops in and down again.
- 14: where the next column's middle lies up on a steep side he also tries straight on, and where that
  is no better, stands before the strip at the side's foot (`WayLook::strip`). Played with the strip
  2, 4 and 6 to either side of a column's edge.
- 15: a place is left out when the way to it and the least that is left from there are together too
  long, with room for a goal touched on the way past it. A goal shut in on an open floor, 3 s given:
  9951 places looked at before, 1863 after.
- Seen on the way: in the air his keys now push only against the difference from the speed he should
  have. Quake's air gives next to nothing along a flight that is fast already, so he had drifted on
  long falls. What a body can still gain in the air is `WayWalker::air_gain`; a leap faster than
  that gets a run-up even when it is short.

**On real maps (`se-way --trips=30`, optimised, the twelve maps of M77df, 354 trips).** Every way found
is walked to its end by the game's own move, before and after.

| | Before | Faults 1 to 4 | All |
| --- | --- | --- | --- |
| With a way | 164 | 167 (demo1: 26, now 29) | 168 (e1m8: 4, now 5) |
| Shut off by a named door, walked with it open | 135 | 143 (e1m3: 15, now 23) | 145 (e1m8: 13, now 15) |
| No way and no door named | 55 | 44 | 41 |
| Places felt out | 186,443 | 190,483 | 176,007 |

With faults 13 to 15 mended as well the twelve maps give the same trips, for 274 places more.

On Return to Castle Wolfenstein's church, beside the built bot map (`se-q3-botmap --ways=30`): 21 of 27
trips have a way, 14 before, and the four that map had a route for and the search missed (M77dl) are
found. On escape1 nothing moved: 12 of 30, and the rest are shut off by doors.
