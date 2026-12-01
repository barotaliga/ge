---
title: The software look is scored per map, and Quake II's worst maps are staging, not the look
date: 2026-11-30
scope: plugins/brush/app/
concepts: [r-software, colormap, se-original, within4, quake2, staging, pixel-match]
---

With `vid_ref soft`, Quake's maps land at 90 to 97% within 4 levels and Quake II's city1 and jail1
near 90%, while base2 and mine1 stay low: the original's spawn there has a door or see-through water
right before the eye, which ours stages differently. Look at the diff picture before chasing a low
map's number in the renderer; `exact` stays low on Quake (dark colours one level off through the
sRGB targets), which does not matter for `within4`.
