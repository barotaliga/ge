---
title: Film a kill from before the shot, and after others like it, or the lab plays another path than the window
date: 2026-12-23
scope: games/shooters_edge/labs/gpu_se_deaths_lab.cpp
concepts: [se-deaths, v_ragdoll, gibs, before-after, ragdoll]
---

`se-deaths` first drew the frame after the shot, so the drawer never saw the soldier alive and never tore
him: every film showed the game's gibs, on the Mac too, while in the window he vanished. What a frame
draws may depend on the frames before it (`FallenFigures::living`, the bodies' places). A lab for a
bug the player sees draws a few frames before the event, sets every effect switch the window sets
(`cl::fx_switches`), and repeats the event (`--before=3`): limits such as `kFallenPlaces` show only
then. Its `pieces-seen` counts what is drawn, `pieces` only what the server threw.
