---
title: A weapon whose knockback is not its damage carries the number on the blow
date: 2026-12-04
scope: games/shooters_edge/q3/server, games/shooters_edge/q3/defs, genres/shooter
concepts: [remix, sv-wear, worn-arms, knockback, hit-set, blow-push, missile]
---

A hit set says how fast a point of a blow pushes (`push_a_point`), but not how many points a
blow counts: Quake and Quake III Arena count the damage, Quake II counts a knockback each weapon
names apart from its damage (a rail's 200 on 100 points, a rocket's own hit none). So the points
ride the blow, not the set: `Q3Strike::knock` (below 0: the damage) down to `Q3Blow::knock`, and
on the entity for a missile (`Q3Ent::knock`), since its hit comes long after the shot. A blast
still counts its points, which is every game's rule.

A weapon in a slot that throws nothing (the gauntlet's) needs a look for its missile: launch it
as another weapon's (the plasma ball) and keep the slot's own means of death.
