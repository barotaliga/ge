---
title: Boxed in by the graph, longer ways out are proven against the live world; progress clocks were a wash
date: 2026-11-30
scope: plugins/shooterbots/nav_breakout.cpp, plugins/shooterbots/way_parts.cpp, plugins/shooterbots/way_through.cpp
concepts: [boxed-in, break-out, nav-append-links, give-up-clock, campaign-finishes, chaotic-runs]
---

- With nothing to reach for 15 s, `way_break_out` proves drops and run jumps from reached floor
  to the nearest unreached floor (640 across, 40 up, 900 down) and logs "boxed in at ...":
  how many floor nodes are reached, how near the nearest one not reached is, and how many ways
  out held. Add links with `nav_append_links`, never `nav_add_links`, mid-run. The second packs
  every run and renumbers every link. The plan's crossings, its car and hatch lists and the
  pilot's route all hold link indices.
- The proofs leave the movers out, so the first version flew through a shut door between two
  floors 64 apart and cost hipend its finish. Each stretch of a proof's path is now traced in
  the live server (`trace_move` with the doors where they stand), and traps (`MapNav::trap`) are
  never landed in. After that, nothing on the 22-map set held. The log line is the gain: it says
  why he stops.
- Progress-based give-up clocks (a base plus twice the way there, pushed back only while the way
  shortens) were tried with bases of 5/10 s, 25 s for monsters, and 15 s. Each one moved finishes
  both ways, and 15 s ended 11 finished against 13. r2m5 finished for the first time, but hipend,
  e1m5 and biggun lost their finish. The patch is kept in the shared patches folder
  (way-progress-clocks-and-breakout-wip.patch).
- Single-seed campaign runs are chaotic. A change in when something is left reroutes the whole
  map, so judge a timing change on the whole 22-map set, by finishes first. Never judge it on the
  maps it was tuned on.
