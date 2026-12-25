---
title: A level its bot cannot end may be one nobody can end
date: 2026-12-25
scope: games/shooters_edge/rtcw/server, kits/shooterbots
concepts: [bots, doors, playthrough, script]
---

**What went wrong.** The tester stood before the last doors of a level with every step of his plan
done. It read as a gap in his way search. A line a frame with the doors' states showed that they
opened and turned back in the same instant: two sliding doors of a team shared one name, and a
script called the name once for each. No player could have finished the level.

**Do this.** When a bot stands still at a door, print the door's state before touching the plan. A
name shared by the parts of a team belongs to the one that leads it (`rtcw_doors_finish`).
