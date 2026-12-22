Status: open
Milestone: **Clouds hung as far off as the view reaches**, in `kits/brush`: the kit works out a view's reach and hangs a sky's clouds there, so the air's fog lies over them and what ripples by place ripples right, for every game on the shader-scripted maps
Exit: `rtcw_sky_haze` is gone from the game's client, `FrameFog` asks for the air's fog over a sky without its own, and escape1's clouds match the original's (view escape1-3 over 99% within 4 levels)
Labs: `se-rtcw-world`, `bsp`

A lift for a clean session, from behaviour. The reach is the farthest corner of the box round every
leaf the view sees (its visibility, the open areas and the four sides of the view), over 1.75: the
half side of the cube round the eye that the clouds hang on. A sky with a fog of its own keeps its
small cube. Two things read it: exponential air over a sky that names no fog (not in a scene behind
the map that has none itself), and a cloud layer's turbulence, whose phase goes by the place of the
cube's points in the map, the eye's own place with it.
