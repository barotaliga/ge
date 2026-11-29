---
title: A co-op key stays in the world; take it when touched where it lies now, and the view gives an item no bounds
date: 2026-11-29
scope: plugins/shooterbots/way_through.cpp, plugins/shooterbots/party.cpp
concepts: [co-op, key, way-through, key-step, lift, plat, party, lift-turns, base3, item-bounds]
---

- Quake II's co-op leaves a key where it lies for the next player, so a key step done only once
  its entity is freed is never done in a party: base3's leader circled the key room for the rest
  of the map. Count it done once the bot touches it.
- Touch it where it lies NOW: base3's blue key rides a lift up out of the floor once a button is
  pressed, 48 units above the box the step was given at spawn. And the bot's view of an item has
  `absmin`/`absmax` at zero (only brush entities carry them): build the item's box from its
  `origin` (±16).
- A party jostling round a lift: one member at a time (`party_lift_turns`) helped Quake II's
  base3 (god party 17 -> 32 kills) but cost Quake time (e1m2 beside 333 -> 445 s, e1m4 lost its
  finish): Quake's plats carry everyone at once. Measure a party rule per game before turning it
  on for both.
