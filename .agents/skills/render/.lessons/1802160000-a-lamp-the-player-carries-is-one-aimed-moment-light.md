---
title: A lamp the player carries is one aimed moment's light, and every reader of the list must be told it is aimed
date: 2026-12-27
scope: games/shooters_edge/client
concepts: [flashlight, spot, dynamic-light, living-light, guest, held-weapon, darkness]
---

- `DynamicLight::aimed` with `dir` and `cone_cos` is the one way to say a beam. Its strength skips
  the moment lights' boost (`strength`), and its share at a place is `beam_share`. Whoever walks the
  list of moment lights asks both: the painted light, the living guests, figures' lamps, the
  bounce's points, the glow discs (left out), the gas (left out), the gun in the hand.
- A test for darkness must leave the lamp out of its own answer (ask the baked and living light,
  never the drawn list), want a gap between on and off, and wait before it acts, or it blinks.
- "Dark" is what the walls SHOW (light times their colour: `living_seen`), not the light there:
  e1m2's brown walk takes as much light as bright e1m1. Take the middle of several looks, not one.
- To film a walk: `labs se-stage --stand=1 --walk="yaw,pitch,share,seconds;..." --film=x.mp4`.
