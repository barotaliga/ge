---
title: A killing field a relay removes is a gate, Quake II's bot view hides triggers, and a plate rule from one map caught another
date: 2026-11-29
scope: plugins/shooterbots/map_nav.cpp, plugins/shooterbots/way_through.cpp, plugins/shooterbots/way_parts.cpp, games/shooters_edge/q2/server/q2_server.cpp
concepts: [hurt-gate, trigger-hurt, killtarget, way-gates, hopeful, quake2-mirror, blade-plate, boss1]
---

- boss1's second wall button sits in a killing `trigger_hurt` that a relay (fired by a floor plate)
  removes. As nav harm it shut the button off for good, so the plate that removes it was never a
  step. A named killing field that some block's `killtarget` names is now a way gate
  (`hurt_gate`), and the nav leaves it out of its harm.
- Quake II's bots read the server's entities through rows built for drawing, and a trigger is
  never drawn: its row is free, so a gate found by its model (`edict_of`) is never found. A live
  `trigger_hurt` now stands in the bots' view as its box, with no model, and `way_edict_by_box`
  finds it. Check `s.sv.edicts` for the entity before you trust a gate the plan makes from it.
- When the plan runs out of steps, every gate is "hoped open" for a while (`hopeful_until`). For a
  killing field that hope is a walk into it, which is how he died at the button. A field is never
  hoped open.
- A node that is harm with no links at all, near a button whose step is never taken: print its
  harm by source (lava, crusher, hurt boxes) in map_nav's harm block. Here boss2's rule "a floor
  plate that starts a blade is harm" also caught boss1's plates, whose fans turn 360 units
  overhead. The rule now needs the blade within `kBladeNear` of the plate.
- Many Quake II maps don't finish (bunk1, jail1, mine1, mine4, ware1, waste3, space, jail4,
  boss1), and switching a change off with a temporary environment switch is the cheapest way to
  tell a regression from what was already there.
- A rule bent for one map's wall can break another map's door. #1655 left a link's ends out of
  every shut door's box so boss1's node at a wall's rim could get out, and Dissolution's r2m5 lost
  the way to its first key (the bot stood at a shot door's rim instead of shooting it from afar).
  The rim's start is now left out only for walls that go (`gate_of`'s, `rim_free`). Run the other
  game's campaign (`se-q1-campaign --mod=rogue`) on any change to the way's shared door rules.
