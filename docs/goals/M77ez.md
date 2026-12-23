Status: open
Milestone: **Quake's sky in the 3D-card look bends as the original's does**
Exit: e1m2-4, e1m5-6 and e1m7-5 hold over 99% within 16 levels (`original_tour.sh --game=q1`)
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. The clouds are the right ones at the right moment and lie a little
aside of the original's, more at some places of a sky face than at others (97.3% at worst). The likely
cause, to be checked first: the original works out the clouds' place at the corners of pieces of the
sky's faces and slides between them, where ours works it out at each pixel (`classic_sky` in
`kits/brush/app/bsp.wgsl`). The software look's sky has a trace of the same (99.5%).
