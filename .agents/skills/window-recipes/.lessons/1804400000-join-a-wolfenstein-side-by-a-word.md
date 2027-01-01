---
title: A recipe joins a Wolfenstein match by one word, and a recording shows hits best
date: 2027-01-01
scope: .agents/skills/window-recipes/, games/shooters_edge/games/rtcw/client/
concepts: [recipe, rtcw, join, team, hit-marker, binoculars, recording]
---

- **`cmd team r <class> <weapon> 0 0`** after `connect` and about 35 s joins the Axis and closes the limbo
  page by itself (`b` the Allies; class 0 soldier, 1 medic, 2 engineer, 3 lieutenant; weapon 3 the
  MP40). A `menu_press escape` after it OPENS the game's menu over the picture.
- **Only a lieutenant has the binoculars** in a match, so `+zoom` does nothing for a soldier.
- **A hit is easiest found in a recording**: `secli replay inputs x.ged --out=in.tsv` says when each
  player fired; `demo_seek`, `demo_track <slot>`, `demo_speed 0.2` and a picture a second.
