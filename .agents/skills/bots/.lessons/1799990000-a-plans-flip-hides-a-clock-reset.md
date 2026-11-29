---
title: A clock that resets on a plan's flip never fires, a crawl sees only the world solid, and doors on a timer flip every plan
date: 2026-11-29
scope: plugins/shooterbots/way_through.cpp, plugins/shooterbots/map_nav.cpp
concepts: [prey-clock, way-prey-run, crawlway, crawl-trace, add-walls, func-timer, barred, jail1]
---

- Every give-up clock in the way (`prey_spent`, `explore_since`, `step_since`) has to survive a
  plan that picks something else for half a second. On jail1 the infantry behind the bars was
  chosen in every other plan, with an explore in between. The chase clock only added time when
  two plans in a row chased it less than a second apart, so it never filled and he chased it for
  minutes. Now a break under `kWayPreyGap_s` for the same monster keeps the spell running
  (`way_prey_run`). When a log line flips between two objectives every 0.5 s, look first for the
  clock that the flip resets.
- The nav's `out.world` holds the world solid at index 0 and the plain walls (`add_walls`) after
  it. Code that traces through `w.solids[0]` alone walks through those walls. Crawlways did this
  and got a way through the wall that seals a deathmatch route. Trace through every solid in
  `w` (`crawl_trace`).
- The `(N shut)` count in a way log line is `w.barred.size()`. If it flips between two values
  every plan, a locked door is moving on its own. jail1's crushing bars are `func_door`s that a
  `func_timer` (spawnflag 1, started with the map) toggles every 1-2 s. The plan sees them shut
  in half its plans and finds nothing to reach. Skipping such doors in `w.locked` is the obvious
  fix, but in the one run tried jail1 then fell out of the world under the sewer (25 of 36), so
  that change was not landed. The WIP patch is /mnt/project-files/patches/jail1-clocked-doors-wip.patch.
- Q2 unit runs are chaotic: one changed plan early on moves every later event. boss2 exits at
  811 s with one binary and times out with the same kills on main and on another. Judge a
  change on the whole regression set, not on one map's exit time.
- To see a way's steps, locked doors with their gain, and button spots with their doors, add a
  temporary `getenv("GE_DBGWAY")` dump just before `worth` in `way_plan`, and print
  `w.barred` on the log line. Remove it before committing.
