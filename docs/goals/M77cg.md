Status: done
Milestone: **RtCW's maps in the modern look, checked map by map against the classic picture**: painted metal, dark rooms, lamps, a fogged sky, the far land behind the sky, and classic enhance over both programs' packs
Exit: `brush/app/sky_behind.hpp`; `MaterialFace::reflection_share`; `TextureSource::picture_gamma`; `brush/lamp_flares.hpp`; `GameProfile::map_flares`, `water_lit`; `Source::second_files`
Labs: `se-rtcw-world` (29 maps, modern beside classic), `q3-look`

**Built (2026-12-22).** Found by drawing 29 maps both ways and reading the pairs side by side.
- A wall of painted metal was a flat grey glare: its reflection is blended by the alpha its picture
  leaves in the frame, and the modern look laid it whole. Each texel takes its part now.
- Rooms were darker than the classic picture's: a game whose brightness works on its material
  pictures (`picture_gamma`) had it at quality 0 alone.
- A lamp the map gives several flares glared as their sum. One glow a lamp now, at the side the eye
  is on; a lone flare is drawn as before. A game says how large and bright its flares are.
- Under a fog that hides the sky, a sky made of added light gave way to the fog and left black.
  The sky's pixels start as the fog's colour.
- The far land behind the sky (`SkyScene`) was the classic picture's alone. The modern look draws
  the map from the scene's own eye, in its own fog, its materials' stages and its sky played over
  it, and shows it where the frame has no surface.
- A peak that rises through the sky's own faces was cut off at them. In the frame's own view, which
  draws what the tree lets it see, a sky played over the frame hides nothing behind it; a second
  view, drawn without the tree, keeps its sky as a wall.
- The night sea at mp_beach was paler than its shore: the water took the light of its bed whole. A
  game says what share its water takes (`LiquidRows::water_lit`).
- A snow map lost its fog at quality 1 and 2, where `r_fog` is off, and stood under a dark sky with
  its unfinished far end in sight. The fog a game itself sets stands at every quality, as at 0.
- Classic enhance read only the single player packs: no multiplayer map, texture or sound was made.
  It reads what each program mounts; where both hold a name, the first's is made.

**Left.**
- dam's clouds stand a little less in the haze than in the classic picture (within 10 levels of 255).
- The mist along mp_beach's horizon is a little brighter than the classic picture's.
- A picture both programs hold and differ in (25 of them) is enhanced from single player's.
- The scene's view draws the whole map, with no cull of its own: it costs a second pass over the
  surfaces on the few maps that have one.
