---
title: A door a button not yet pressed opens is shut to the plan at first
date: 2026-12-01
scope: plugins/shooterbots/way_through.cpp
concepts: [way-button-opens, hopeful-door, button-door, idle-escape, hip2m1, e1m6, e1m8, jail1, sweep]
---

- The hopeful spell hopes every unkeyed locked door open. A door whose own button is not yet
  pressed was the plan's way to that button on e1m8 (bars t3) and hip2m1, and he stood at it.
  `way_button_opens` keeps such a door shut until the button is pressed: hip2m1 finishes
  (48 to 52 kills).
- Kept shut for good it cost e1m6 (doors whose buttons he cannot reach: nothing to do from
  204 s). The escape: after kWayPressIdle_s (20 s) with nothing to do the door is hoped open like
  the rest. With it e1m6 still loses 5 kills (19 to 14) and keeps its unfinished state.
- Tried and dropped, the jail1 clock: bars that change three times within 10 s waited at, never
  barred (not on a map with a self-destruct button). No change on jail1 or any map in the sweep;
  not worth the state it keeps.
- Check a sweep's baseline against TODAY's main: biggun's finish was lost on main itself (most
  likely #1801's monster start places), not by the change under test.
