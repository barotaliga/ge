Status: done
Milestone: **Quake II's software look draws the sky in the game's 256 colours**, as the original's software renderer does
Exit: demo2-7, demo2-2, demo3-8 and demo1-6 hold over 99% of their pixels within 16 levels (`original_tour.sh --game=q2 --renderer=soft`)
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. With `vid_ref soft` the walls match the original to the pixel, and
the sky does not: ours is drawn in the sky pictures' full colours, the original's in the game's
palette, so its red clouds are orange and step from one colour to the next. Every Quake II view with
sky in it is held down by this alone (92.9% at worst). The sky box is read in
`games/shooters_edge/client/world/world_draw_read.cpp` (`read_sky_box`, which is handed the palette) and
drawn by `kits/bsp/app/bsp.wgsl` (`map_sky` where the software look has no sky texture). Look first
at whether the packs hold the sky's pictures in the palette beside the full-colour ones.

Done 2026-12-23. The packs hold each side of the sky twice: the full-colour picture and, beside it, one
in the game's 256 colours. The software look reads the second, nearest texel, laid as a second half of
the sky's atlas (`add_flat_sky`, `kits/bsp/app/sky_box.cpp`), and does not turn the sky, as the
original's software renderer does not. Within 16 levels: demo2-7 99.86%, demo2-2 99.19%, demo3-8 99.70%,
demo1-6 99.60%; all 23 views mean 99.87% (98.9% before).
