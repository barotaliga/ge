Status: open
Milestone: **Quake's textures whose sides are no power of two, stretched as the original's 3D-card look stretches them**
Exit: e1m5-3, e1m7-7 and e1m8-5's left wall match within 4 levels but for the lava ball (`original_tour.sh --game=q1`)
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. Three surfaces differ all over while the walls round them match:
the glass of e1m5 (`window02_1`, 64 by 192), and the walls of e1m7 (`lgmetal3`) and e1m8 (`lgmetal`),
both 320 by 192. They are the maps' textures whose sides are not powers of two. The original's are
the sharper: what a card of its day could not hold was resized before its smaller copies were made.
Do the same where the classic look with `vid_ref gl` reads a texture, and nowhere else.
