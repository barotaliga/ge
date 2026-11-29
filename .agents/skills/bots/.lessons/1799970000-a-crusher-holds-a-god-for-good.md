---
title: A crusher never kills a god and never lets him go, and one that rests for good is a floor
date: 2026-11-28
scope: games/shooters_edge/bots/coop_episode.cpp, plugins/shooterbots/nav_trap_floor.cpp, plugins/shooterbots/way_parts.cpp
concepts: [crusher, god-mode, trap-floor, boulder, end-stop, elevator-trap, campaign-lab]
---

- A pusher blocked by a player keeps pushing. In god mode the player never dies, so a crusher
  that pins him against a wall holds him for the rest of the map: r2m2's rolling boulder at its
  west stop, r1m7's bars, hip3m4's closing walls. The log shows it as `blocked: frac 0.00 ent N`
  on every give-up, the same entity each time. The lab's crush rule (`crush_rule`) puts him back
  where he last stood free after 4 s pinned by a pusher with a `dmg`, and counts it (`crushed N`
  on the lab's done line): what a person crushed there would get from a death.
- A crushing train with a wait -1 corner is a moving platform to the nav, and its last stop's
  top is a ride the pilot walks onto before the train has come: r2m2's boulder stop over its pit,
  so the bot fell into the pit. Make it a floor where it rests for good, shut till it is all the
  way there (`nav_trap_floors`, `way_trap_floor`).
- Not taking the trap's trigger as a step did not keep him out of it (r2m2: 58 kills over three
  seeds fell to 34): a trigger on the way is walked through anyway. Fix what the trap does to him.
- An elevator left upstairs strands a bot below: the boarding links at the floors the car can
  reach only by being ridden open on the way back alone (`way_car_back`).
