---
type: Changed
title: A map's load compiles only the look in force
---

Loading a map in Shooter's Edge now builds the world's pipelines for the look it will be drawn in (modern, OpenGL or software) and not for all three, and each look's shader module holds that look's code alone. Changing `r_quality` across 0 or `vid_ref` inside a map adds the other look's pipelines once, before its first frame. `create_bsp` takes the sets to make (`looks_for`), and the brush shader carries a `#budget` line for each of its entry points.
