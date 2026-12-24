---
title: A fallen body is judged on a real map's hull, torn as well as whole; a flat floor hides what steps and ledges do
date: 2026-12-24
scope: games/shooters_edge/client/fallen.cpp, games/shooters_edge/client/ragdoll_sweep.cpp, games/shooters_edge/client/world_models.cpp
concepts: [ragdoll, gibs, sweep, lab-design]
---

Hundreds of drops on a flat box floor came to rest in time; on a map with steps half of the torn
trunks turned on the floor for seconds. The sweep's contacts were the same on both. What differed
was that a torn hand lay a step lower, and a rule about the whole body read its height.

- Drop bodies on a real map's hull too, whole and torn, and count those still turning after 2.5 s.
- A blow that kills and bursts reaches the body twice (the strike, then the burst): the burst gives
  a small share again, or light pieces leave at the speed of the rocket.
- A torn body is lit where its trunk lies. The middle of the box round all its pieces may be inside
  a wall, and every piece goes dark at once.
- A corpse thrown far lies elsewhere than its entity does: look for it by the entity's place too.
