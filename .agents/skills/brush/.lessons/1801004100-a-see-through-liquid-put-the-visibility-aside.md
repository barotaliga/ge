---
title: One see-through liquid turned the map's visibility off for every frame
date: 2026-12-22
scope: kits/brush/app/bsp_draw_prepare.cpp
concepts: [pvs, visibility, see-through, wateralpha, teleporter, cull]
---

Old maps' visibility was worked out with water solid, so a see-through liquid makes the set wrong and
every face was drawn, in every frame of a map that has one anywhere. Ask per frame whether such a face
can be on screen (`kinds_may_show`), and only for maps before version 46. To see it, print
`BspCull::in_set` against `chunks`: a set that holds nearly every face is a set that is off.
