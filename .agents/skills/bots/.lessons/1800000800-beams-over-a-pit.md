---
title: A narrow walk over a deep pit is a beam, walked at half pace with the look held at its corners
date: 2026-11-30
scope: plugins/shooterbots/nav_harm.cpp
concepts: [beam, narrow-walkway, nav-mark-beams, lipwalk, brinkline, sidebrink, e1m6, zombie, e1m3]
---

- e1m6's spike pit is crossed on a zigzag beam 16 wide. The nav marks lips only at a walk's ends
  and its side harm, so the pilot ran the beam at full speed and cut its second corner.
  `nav_mark_beams` measures room to each side of a level walk every 16 units: a drop of more than
  64 within reach on both sides, the sides 64 or less apart, is a beam point. Measure across the
  walk AND along both axes: nodes sit off the beam's centre line, so a walk across a corner
  runs diagonally and the across measure alone misses it.
- Marking the lips did nothing at first: brinkline and sidebrink are judging features, off in
  `features_all()`, and `fighter_pilot` reads features at `fighter_init`. Set them on the
  fighter before init (coop_episode does, for the campaign bots).
- A half-pace walk on a lip (`lipwalk` 0.5) and the 10 s cost on a walk hanging off a beam's edge
  together got e1m6 across. Any change in timing reorders a campaign run: e1m3 lost 18 kills to
  a zombie pit under a lift (552 -752 -328) it loops on for 250 s, the same loop main hits later
  for 125 s. A loss like that is a loop to fix, not a cost of the change; check the plan's long
  segments (`seg.awk` over the plan) before blaming the change.
