Status: in progress
Milestone: **Distance fog in the 46 family's classic picture**: the fog of a map's whole air, handed in each frame, mixed into every pass of the world, its models and what moves by how far each point lies, linear or exponential
Exit: `brush/app/distance_fog.hpp` (`DistanceFog`, `FrameFog`, `distance_fog`, `fog_share`, `stage_takes_fog`, `sky_reach`); `MaterialView::distance`; `FrameThings::distance_fog` and `FxFrame::distance_fog` from a game's module to the window's classic picture; a material's `no_fog` and a stage's `fog_on` obeyed; Quake III Arena's pictures unchanged
Labs: `q3-look` (`--fog`, `--sky-fog`, `--fog-ahead`)

**Built (2026-12-21).** The kit draws a fog, the game says which: the map's own words, the water's,
the server's and their fades are the game's. The share is worked out a pixel from the distance
measured at the corners, from the eye or straight ahead (`FogMeasure`), and turns a pass's own
colour toward the fog's before it is blended, whatever the blend, its alpha kept. A linear fog hides
the sky, starts the frame as its colour and ends the view at its far distance; under an exponential
one the clouds take the sky's own fog on a near cube, or the air's on a cube as far as the leaves in
sight reach. A fog volume's cover takes it as its material's last stage did, a moving light's pass
never. Test: `tests/brush_distance_fog_test.cpp`.

Next: Return to Castle Wolfenstein's module hands its fog in (the port's side). The modern look keeps
the engine's own flat fog (`FrameView::flat_fog`), which a game's distance fog does not reach yet.
