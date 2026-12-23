Status: done
Milestone: **Quake's textures whose sides are no power of two, stretched as the original's 3D-card look stretches them**
Exit: e1m5-3, e1m7-7 and e1m8-5's left wall match within 4 levels but for the lava ball (`original_tour.sh --game=q1`)
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. The glass of e1m5 (`window02_1`, 64 by 192) and the walls of e1m7
(`lgmetal3`) and e1m8 (`lgmetal`), both 320 by 192, are the maps' textures whose sides are not powers
of two. The copy of the textures the 3D-card look reads now holds each stretched to the next power of
two up before its smaller copies are made (`TextureSource::box_stretch`, Quake's row alone: another
game's renderer rounded another way and asks for its own).

Two more differences on the same views went with it, both in that look alone: a luxel's light is
clipped before it is blended with its neighbours (a floor's dark edge beside a bright middle was too
bright), and a texture has six sizes in place of four (a long wall's far end).

`vid_ref gl`, now: e1m5-3 and e1m7-7 99.98% and 99.99% within 4 levels; e1m8-5 98.6%, what is left
the lava ball's glow and a few pixels at the wall's far end. All 72 views: 99.57% within 4 levels
(97.7% before), 99.73% within 16; without e1m6-5, whose trap shot lights the wall, 99.9% and 99.98%.
