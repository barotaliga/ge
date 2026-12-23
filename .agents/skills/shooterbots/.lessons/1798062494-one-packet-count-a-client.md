---
title: Several bots in one lab share nothing a real client owns: a packet count each, and the server's gravity
date: 2026-12-23
scope: bot/q2/runs/q2_unit.cpp, bot/q1/runs, bot/brain/map_nav.cpp
concepts: [party, packet-count, gravity, speed, q2-unit, se-q2-unit]
---

- The unit run numbered every bot's packets off one counter, so the server took the numbers skipped for
  lost packets and played each command again: a party of three ran at three times the speed. Every Quake II
  party result until then was void. Check a new lab's speed first (the frames file's velocity against
  `maxspeed`) before believing any of its numbers.
- At the true speed the same routes fail differently: fast bots flew over narrow climbs they now walk off.
- The nav, the pilot and the jump proofs read gravity off the server, never the 800 a spec starts with
  (Ziggurat Vertigo is 100, some Quake II maps set their own): a jump proven at the wrong pull is missed for
  the whole map.
- Two entities a plan leans on that open and shut with where the bot stands make him change his goal
  every second. Print the numbers of the barred doors at each plan and compare neighbours.
