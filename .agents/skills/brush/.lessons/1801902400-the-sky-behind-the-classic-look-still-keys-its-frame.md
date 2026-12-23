---
title: The classic look draws the pack's sky, yet the engine's sky behind it still moves its pixels by one
date: 2026-12-23
scope: kits/brush/app/bsp_sky.cpp, games/shooters_edge/client/world_draw.cpp
concepts: [quality-0, pixel-match, sky-pick, exposure, rounding, sky-moods, within-4-levels]
---

Giving the maps new skies for the modern look changed 1,229 pixels of e1m2 at `r_quality 0`, each by
one level: the classic picture divides the frame's exposure out again, and the exposure comes from the
sky the frame is dressed in. "Within 4 levels" would never have shown it. The classic look now keeps a
pick of its own (`WorldDraw::classic`), whatever the modern look's sky is.

**The rule:** prove a change that should not touch quality 0 by the exact difference of two builds'
pictures (main's `labs` binary copied aside, both run on one view), not by the match's score.

**A look is tuned in the game, not only in a lab's room:** `gpu-bsp --skies=all` compares every sky in
one run, but the game's frame is paler; settle a colour with `se-client` (`r_skies_pick`), or
`se-q3-world --eyes=` for a map of Quake III Arena.
