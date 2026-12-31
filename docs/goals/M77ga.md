Status: done
Milestone: **A frame that shows a map without its laid-on light**: any classic game can draw a frame with the map's lightmaps white, no moving light on it and no fog volume over it, for a night scope and what is like it
Exit: with `FrameThings::unlit` a frame of a map of shader-scripted surfaces reads the white picture for every stage's lightmap, lays no moving light and no fog volume, in the classic picture, in the materials drawn over the modern frame and on the modern look's own faces; with it off every game's pictures are what they were
Labs: none

**Built (2026-12-23).** `FrameThings::unlit` (`client/module/client_module.hpp`) is what a game sets for the
frame; it goes through `FxFrame` to `MaterialView::unlit` (`kits/bsp/app/material_draw.hpp`) in both
pictures, and to `Options::unlit` (`bsp_draw.hpp`) for the faces the modern look lights itself.

**What stays.** Distance fog, vertex colours, a surface with no lightmap, and a model's own light: a
game that wants its figures brighter in the scope says so in their light.

**What it means in the modern look.** A solid face is shown at the light a white lightmap page gives
it in its game's classic picture (twice its painted colour where the display brightens the frame, once
where it does not), with no lamp, sun, sky, moving light or air fog volume over it. A face lit by its
vertices alone is white there too, where the classic picture keeps its vertex colours. Only a map whose
surfaces are scripted has this; the older families' maps are drawn as ever.

**Held by** `tests/bsp_material_unlit_test.cpp`: a floor of two stages under a dark lightmap, a moving
light and a fog volume, shown unlit, is byte for byte the same floor made with a white lightmap, no light
and no fog; shown again without, it is the lit one byte for byte.
