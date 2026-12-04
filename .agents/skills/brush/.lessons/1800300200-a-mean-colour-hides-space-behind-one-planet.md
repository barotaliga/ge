---
title: A sky's mean colour hides space behind one planet; count its black, and say how black
date: 2026-12-04
scope: genres/brush/app/bsp_sky.cpp, genres/brush/app/draw_data.cpp, games/shooters_edge/client/world_draw.cpp
concepts: [sky, pick-sky, sky-box, space, void, no-air, dark-sky, black-share, sky-black, space-sky, pack-sky, classic-night, areas, se-client, settle]
---

Three things from giving a space map its own sky in the modern look:

- **A mean is the wrong measure of a sky that is mostly nothing.** A space box is a field of
  black with a nebula and a planet in it; its mean is a dark red, which the pick read as smoke
  and gave the classic night (a dusk over a desert through a space station's windows). What
  tells space from smoke is the SHARE of the sky that is black (`SkyColours::black`), not how
  dark the whole is.
- **Say how black, and measure it on every game's skies before choosing.** "Under a hundredth of
  white" made 94% of the space box black, and 85% of Quake's dark smoke sky too: its back layer
  is a few thousandths of white all over. One wrong threshold would have taken the night from
  every dark-sky Quake map, and a spot check on one Quake II day map would not have shown it. A
  short script over every sky texture and box in the packs (the share under each of several
  thresholds) found the gap: under a thousandth, space is 69% black, the smoke 5%, the dusk
  boxes 5 to 20%.
- **A spot in another area needs the server's frame before it is drawn.** `se-client --views`
  stands the player at a point; with the default `--settle=4` no server frame runs after the
  move, so a Quake II map's shown areas are still the last spot's and the eye sees the map from
  outside (open space, our sky and its sun where walls should be). `--settle=8` runs the server
  and the areas follow. When a staged view looks wrong, take the original game's picture at the
  same point (`classic-compare`) before reading the renderer.
