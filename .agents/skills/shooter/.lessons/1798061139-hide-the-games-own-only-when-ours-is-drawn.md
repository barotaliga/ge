---
title: What the game sent is hidden only once ours stands in its place
date: 2026-12-23
scope: games/shooters_edge/client/world_fx_corpses.cpp
concepts: [gibs, r_gore, claim, fallback, ragdoll]
---

`claim_server_gibs` hid the game's gibs before the drawer had made the torn body, and the drawer may
refuse (all `kRagdollBodies` of that model taken): the monster vanished. Code that replaces something
the game sent asks afterwards whether the replacement exists (`give_back_gibs`), and gives the game's
own back when it does not. A shot's pellets are one more trap: each is a blow of its own in Quake II
and Quake III Arena, so the body the first ones kill must stay in the way of the rest.
