---
type: Fixed
title: r_quality 0 looks and moves as the classic games did
---

At `r_quality 0` the classic games no longer pick up later engines' touches: no fog in the air (the map's `fog` key and the `fog` command wait for `r_fog`), no coloured light from `.lit` files (`r_loadlit` is off at level 0 and on from 1), the held weapon follows the look at once with only the walk's bob on top and slides back as the view looks down (no sway, lag, breath or kick), notices print on the console's own notify lines in its letters without fading, and Quake's and Quake II's particles are as small as the original renderers drew them (software squares by depth, the 3D card's dot).
