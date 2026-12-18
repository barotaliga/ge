---
title: A trigger the mode never spawned is no step, and lava holds a god for good
date: 2026-11-29
scope: kits/shooterbots/way_through.cpp, games/shooters_edge/q1/bots/q1_coop_episode.cpp
concepts: [deathmatch-only, spawnflags, trigger, live, lava, god-mode, burn-rule, campaign-lab]
---

- A brush entity with the skill flags 256, 512 and 1024 all set (1792) exists only in deathmatch.
  The way planner took exits of that kind out already, but not triggers: r1m5's deathmatch
  trigger by the silver key door had no node inside it, so it was given the nearest node, on the
  near side of the door, and the bot "arrived" there and waited for good. Every trigger step now
  needs a live edict with its box (`way_edict_by_box`), the same test exits used. Over both packs
  kills rose 956 to 984 (hip1m4 12 to 29, r2m4 19 to 26, r1m5 29 to 34).
- In god mode, lava never kills, so a bot that falls into a pit with no way out stays there for
  the rest of the map (r1m4's lift shaft, hip1m3's sunk bridge). The lab puts him back after 6 s
  in lava, like the crush rule (`burned N` on the done line). Keep only places where he stood on
  the ground (`kFlagOnGround`), not `groundentity >= 0`: the world is entity 0, so a falling
  player's `groundentity` is 0 too, and the first try put him back in mid-air over the same
  shaft, where he fell in again 36 times.
