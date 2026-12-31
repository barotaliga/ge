---
title: A search begun for want of a way ends the moment there is a way
date: 2026-12-23
scope: games/shooters_edge/games/rtcw/server/rtcw_tester.cpp, games/shooters_edge/games/rtcw/labs/rtcw_play_lab.cpp
concepts: [lost, hunts, lift, timer, switch, way, save, stuck, trail]
---

- A bot rode a lift, had no way for the two seconds it took to come to rest, and so began ten
  seconds of trying switches. The way was there again at once and he was a step from his goal when
  he turned round for a switch far below, from where nothing leads back. A state set because
  something was missing must be cleared by finding it, not only by its clock.
- Dropping more saves does not mend such a fault: begun anew, he does the same thing again.
- To find it: `--trace=1`, the first line of the step he dies in, and what `way` and `tries` say
  there. A `way 0/0` followed by a good way and then `tries` is this fault.
- A change to shared sight or trace code moves the recorded runs too: merge main before recording.
