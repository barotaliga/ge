Status: done
Milestone: **A classic picture's materials brightened as they are read**: a game whose brightness setting works on its pictures, not on the display, gives the setting to the material look and every picture is made through it, apart from the display's own gamma
Exit: `MaterialLook::picture_gamma` (1: every byte as before) applied by `prepare_picture`; `Q3FxSwitches::picture_gamma` handed to it for the classic look; Quake III Arena's picture unchanged
Labs: none new (`se-rtcw-world` against the original's frames is the port's measure once its settings fill the value)

**Built (2026-12-21).** `kits/brush/app/material_scene_stages.cpp` puts a picture's colours through a
table of 256 entries, 255 (c / 255)^(1 / gamma) rounded to nearest, gamma held to 0.5 to 3: after
the picture is brought to its kept size and before its smaller levels are averaged, alpha
untouched. A picture made without smaller levels is left unless it was shrunk to its kept size. The
lightmaps, the vertices' colours, the fog, plain white and a video's frame are never brightened.
The modern look holds it at 1. A change is read with the next map. Tests:
`tests/brush_material_scene_test.cpp`, `tests/shooters_edge_world_materials_test.cpp`.

Next: Return to Castle Wolfenstein's brightness setting fills `picture_gamma` (the port's side).
