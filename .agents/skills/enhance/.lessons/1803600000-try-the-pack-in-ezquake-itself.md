---
title: Try a shared pack in ezQuake itself, headless
date: 2026-12-31
scope: games/shooters_edge/enhance/share.cpp
concepts: [ezquake, share, upscaled, xvfb, pak]
---

- It builds here: SDL3 from source (`cmake -DSDL_SHARED=ON`, 2 minutes), then ezQuake with
  `PKG_CONFIG_PATH` on it (the apt `-dev` packages its CMake names one by one).
- Run it under `xvfb-run` with `-basedir <trial> -nohome -condebug`, a cfg that binds F5 to
  `screenshot` and starts a map, and `xdotool key F5` after 12 s. `wait` in a startup cfg does not
  hold: the shot comes before the map. `qw/qconsole.log` says which pictures it did not find.
- The menu covers the first picture: `xdotool key Escape` first.
