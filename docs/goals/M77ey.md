Status: open
Milestone: **Quake II's walls behind a sky face are seen in front of the sky**, as in the original
Exit: demo3-8 holds over 99.5% within 16 levels with `vid_ref gl`; no other view of the tour falls
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. In demo3-8 (`setpos 1728 184 -263 15 180`) a building's top corner
stands in the original where ours shows sky: the wall is behind a face of the sky's brush. Both of
the original's renderers draw the wall. Ours lets the sky's face hide what lies behind it. Settle
which of the shared maps' games do this before changing the draw: Quake's own pictures show no such
wall in 72 views.
