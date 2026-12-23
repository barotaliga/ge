Status: done
Milestone: **RtCW's maps in the modern look, checked map by map against the classic picture**: painted metal, dark rooms, lamps, a fogged sky, the far land behind the sky, and classic enhance over both programs' packs
Exit: `brush/app/sky_behind.hpp`; `MaterialFace::reflection_share`; `TextureSource::picture_gamma`; `brush/lamp_flares.hpp`; `GameProfile::map_flares`, `water_lit`; `Source::second_files`; `brush/app/bsp_views.hpp` (`share_of_view`); `is_mist`, `is_haze`, `clouds_over_sky`; `classic::program_dir`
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

**Built (2026-12-23).** The three that were left.
- The strip of mist along mp_beach's horizon was too bright: a bank of mist is one unlit picture
  blended by its alpha, and blended in light a pale mist over a night sky comes out far brighter
  than the display's own blend. Over the modern frame it comes to what the classic picture shows
  (`MaterialLook::mist_as_shown`, `is_mist`), in a game whose profile asks for it: RtCW alone.
  mp_beach's strip is within 1 level of 255 of the classic picture (15 over it before); boss1's
  torches, trainyard's fences and mp_castle's own such pictures moved closer to it too.
- The scene's view drew the whole map. It draws the surfaces its still eye may see
  (`share_of_view`: the map's visibility once, the frame's planes each frame): on mp_village
  60 of the map's 212,229 indices, 10 surfaces of 17,634. Its picture is
  the same byte for byte.
- A picture or sound both programs hold and differ in is enhanced for each: the second program's own
  lies in the cache's `second/` folder, read there first (`docs/classic-enhance.md`).

**Built (2026-12-23).** The night skies of dam, village2, chateau, baseout, castle, end and boss1.
- Thin clouds over a sky of stars were blended in light and stood out grey and too bright. The two
  are one draw now, mixed as the display mixes them (`clouds_over_sky`, `OverColour::two_layers`).
- A haze of added light deep in the far land's fog lost the fog's colour; it adds it as the classic
  picture does (`is_haze`, `OverColour::haze`). The far land's sky took the fog of its air; it
  takes the sky's own. dam's clouds are within 3 levels of 255 of the classic picture (9 off
  before). All three only where a profile asks (`GameProfile::sky_as_shown`): RtCW alone.
- boss1's sky was hidden in fog though its material takes none (`nofog`). It stands clear now, in
  every game that sets an air of its own.
- Fast clouds (boss1, castle, end) still sit apart from the classic picture's at one moment: the
  modern look plays every sky at a fifth of its pace, by choice (`modern_pace`).

**Left.** Nothing.
