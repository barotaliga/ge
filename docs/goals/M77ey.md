Status: done
Milestone: **Quake II's walls behind a sky face are seen in front of the sky**, as in the original
Exit: demo3-8 holds over 99.5% within 16 levels with `vid_ref gl`; no other view of the tour falls
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. In demo3-8 (`setpos 1728 184 -263 15 180`) a building's top corner
stands in the original where ours shows sky: the wall is behind a face of the sky's brush. Both of
the original's renderers draw the wall. Ours lets the sky's face hide what lies behind it. Settle
which of the shared maps' games do this before changing the draw: Quake's own pictures show no such
wall in 72 views.

Done 2026-12-23. Quake II draws its sky last, behind everything, so a sky face hides nothing; Quake's
own sky faces do hide what is behind them, in both its looks. So the draw is told per map family
(`Options::sky_behind`), and the shader sets such a sky's depth past every wall (`sky_set_back`,
`kits/bsp/app/bsp.wgsl`), in all looks. At `r_quality` 7 the eight worst views of demo2 and demo3 are
the same picture as before but for demo3-8's wall. demo3-8 is 99.95% within 16 levels with `vid_ref gl`;
no view of the tour fell, and the 24 mean 99.87%. The engine's clouds are
no longer drawn over a pack's own sky (`client/world/world_draw.cpp`): a low one hung in front of it.
