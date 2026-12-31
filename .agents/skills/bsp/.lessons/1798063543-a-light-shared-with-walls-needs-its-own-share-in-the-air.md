---
title: A mechanism judged in the engine's lab is lit too brightly in the games: tune its share per family on real maps, against the walls beside it
date: 2026-12-23
scope: games/shooters_edge/client/world/world_living.cpp, games/shooters_edge/client/world/world_draw_fog.cpp
concepts: [living-fog, fog-tint, living-look, living-bright, own-sky, sky-behind, draft-light, rough-light]
---

- The games show the living light 2 to 3 times as bright as a lab does (`LivingLook::bright`), so
  whatever gives that light back (fog, smoke) needs a share of its own a map family, judged with the
  fog on and the same view without it: a lit hall's fog stays under its walls, a dark one's stays dark.
- Check every sky a map can have with the fog on: its own, the pack's cube, and the engine's
  (`r_skies`). Anything laid behind a sky for the fog must not be laid over the engine's.
- A map's living light can be handed over twice (a rough one, then the whole one). What is worked
  out from it keeps what it has until the next is ready, or it blinks on a map's first visit.
- No map of the games' own names a fog: stage one with `--loaded="fog 0.03 0.4 0.4 0.45"`
  (`se-client`, `se-q3-world`), and wait for its air (`AirFog::wait`) in a lab.
