---
title: A way cut out of the graph comes back by a later bridge
date: 2026-12-26
scope: bot/brain/map_nav.cpp, bot/brain/map_lifts.cpp, kits/shooterbots/nav_core.cpp
concepts: [quake2, campaign, nav, cut, bridge, pocket, lift, mine3, identical, measure]
---

Cutting the links into a wall leaves its nodes a pocket nothing reaches, and `nav_bridge_pockets`
then joins it on again from outside, in a world that does not hold the wall: three of four runs got
worse. Hand the nodes in the wall to the bridge's `avoid` as well as cutting the links.
And when a new build plays exactly as the old one, the change never ran: print its counts first. A
Quake II bot's view answers no `clip_to_entity` for its movers; trace `model_solid` instead.
