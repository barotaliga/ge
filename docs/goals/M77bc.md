Status: in progress
Milestone: **Flames that lick upward**: a material's wave that says so moves a mesh's flames the way its fire rises, not out along its normals
Exit: under the second generation's rules a wave deform of negative frequency runs at the positive one and moves a vertex along the entity's rise (straight up for a map), as far as its normal faces that way and never back against it, less the flatter the way lies; under the first generation's rules the wave runs backward as before; fog and moving lights laid on such a mesh move with it
Labs: none (`tests/brush_material_rtcw_test.cpp`, `tests/brush_material_scene_test.cpp`)

**Built (2026-12-22).** `Deform::along_rise` (`kits/brush/material.hpp`) is read from the sign, from
-999 down a drip that moves the same vertices the other way; the vertex shader's fifth deform (`material.wgsl`) turns the
record's `rise` into the model's own axes and moves along it. Seen on three upright, running and lying
bodies wearing the campaign's own burning material: the flames keep to the body and rise from its top,
where they stood off it all round like a balloon.

Next: the burning guard seen with it beside the original's.
