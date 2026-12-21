---
type: Fixed
title: Team chat and place name settings are kept between runs
---

cl_floodprot, cl_parseSay, loc_dist, loc_draw, loc_trace and tp_loadlocs went back to their defaults every time the game started, in every game: they were registered after the player's config was read, so their saved lines were left out as settings the game no longer has. They are now registered before the config runs.
