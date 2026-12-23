Status: done
Milestone: **Quake II's lit screens and red panes as the original shows them** (demo3's command centre)
Exit: demo3-1 holds over 99.5% within 16 levels with `vid_ref gl`
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23, demo3-1 (`setpos -424 -504 -223 0 135`), 97.9% within 16 levels. Two
things, neither explained yet. The panes in the ceiling (see-through, `comp5_2`) show a bright red
shape behind them in ours and stay dark in the original. The screens that change picture (`+0comp10_1`
and `+0comp11_1` and on) show another of their pictures. It is the first view of its map, so take it
again later in the level before believing the screens. The original's software renderer crashes at
this spot, so there is no second picture to ask.

Done 2026-12-23. Neither thing was about time. The map reader kept how see-through a TEXTURE is, by
its name, and this map uses the screens' texture see-through in one place and solid in another: the
solid screens were drawn see-through, with what stands behind them in them. It is now a face's own
(`Surface::alpha`, `kits/brush/map.hpp`). The panes are see-through and stay on their first picture with
`vid_ref gl`, while the software look turns them, each as its original does. demo3-1 is 99.56% within 16
levels; what is left is on the moving screens.
