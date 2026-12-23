---
title: A rewind is proven on a player who moves, over a real round trip, by the share of shots that hit
date: 2026-12-23
scope: genres/shooter/antilag.hpp, genres/shooter/labs/lag_report.hpp, games/shooters_edge/q2/net
concepts: [antilag, lag-compensation, frame-number, ping, lab-design]
---

Quake II's rewind passed its tests and was a tenth of a second late: the server kept a frame's time
under its own number, the wire numbers frames one higher, and the test's target stood still. The
pings read 100 ms low for the same reason. The lab (aim at what the client holds, count the hits)
showed 14% where 100% was due.

- Keep what a client acknowledges under the number the client read, not the loop's own.
- On such a course a hit's push carries the target off: hold him at his distance, and turn his
  strafe by where he is, not by a clock.
- Two players put on the spawn spots kill each other as the second one spawns: bring each in,
  move him off, then place both.
- Quake II refuses `use <weapon>` while its ammunition is 0: give the ammunition first.
