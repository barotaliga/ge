---
title: The living light needs each family's lamps in its own compile's units, face by face, hue decoded
date: 2026-12-22
scope: kits/brush/living_lamps.cpp, kits/brush/map_scene.cpp
concepts: [living-light, lamps, surface-light, sky, colour, quake2, quake3]
---

A map drawn too dark or too grey under `r_living` is nearly always its lamps, not the solver:

- 38: a face's light is its texinfo's VALUE times 0.4 times its area, in its picture's mean colour
  scaled by two (or to white), and the bounce uses the same scaled mean. The value is the face's
  (`Surface::lamp`), not the texture's: a map has lit and unlit faces of one sky.
- 38 and 46: a colour in the map (`_color`, a sun, a picture's mean) was multiplied as it is SHOWN.
  Decode its hue before it is linear light (`linear_hue`), or every coloured lamp looks pale.
- A sky's faces are not in the atlas, so `texture_means` answers grey for them: read the picture
  (`living_skies`). A sky whose light picture never shipped takes its sun's colour.

Check with one indoor and one outdoor view of a real map, the old light beside the new
(`se-client --before="r_living 0" --cvars="r_living 1"`, `se-q3-world` for 46).
