Status: done
Milestone: **The rest of a 46 map in the modern look as its game shows it**: its doors, fences and signs, its webs and glass, a sky only its material names, the game's distance fog, its sky in the water
Exit: `place_brushes` with the models at rest; `MapPicture::pane`; `ReadOptions::sky_of`; `flat_distance_fog` read by `world_fog`; `Options::sky_played`
Labs: none new (`se-rtcw-world`'s modern shots against the game's own frames)

**Built (2026-12-22).**
- A brush model no entity of a frame names was hidden: before a game's first frame every door,
  fence and sign was missing. They rest where the map built them, as in the classic picture.
- A window was one opacity all over and unlit, so a web in a dark corner was a bright rectangle.
  On the still world its material's own stages are played over the frame instead: each texel's
  alpha, the surface's own light. One a door wears too stays a window (the played stages are the
  still world's alone).
- A sky whose map file does not mark it as one (its script came later) was drawn as a wall of white;
  the material says so now.
- The fog that grows with distance was the classic picture's alone. The modern look takes the
  nearest flat fog of the renderer: a linear one's half and nine tenths, an exponential one's half,
  lie as far off.
- The sea mirrored the engine's own sky, a pink twilight on a map whose own sky is a dark night.
  Where a map plays its own sky, the water's mirror and the room probe show that sky's mean colour
  (`Options::sky_played`, bsp.wgsl's `flat_sky`).

Next: the ports' own asks.
