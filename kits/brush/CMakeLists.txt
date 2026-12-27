# The brush world: maps in the classic BSP families (version 29 and BSP2, version 38, version 46)
# read lump by lump into one view, and the fixture writers that make test maps of each. Generic to
# any game on these map formats (skill: brush).
# Its app/ half (ge_brush_app, with the GPU) is the map as drawn: the BSP renderer, classic or v2
# (our sky, our water, lava and slime, real-time lights); its lab draws maps with the labs' model view.
ge_add_genre(brush ENGINE core glass vfs bake relight save toolkit assets APP render gpu shader water wind assets lab console prof overview)
if(TARGET ge_brush_app)
  ge_embed_wgsl(ge_brush_app app/bsp.wgsl app/bsp_fix.wgsl app/bsp_shadow.wgsl app/bsp_cull.wgsl
    app/bsp_runs.wgsl
    app/material.wgsl app/material_white.wgsl app/material_show.wgsl app/material_under.wgsl
    app/material_lines.wgsl app/cast_shadows.wgsl app/living_shades.wgsl app/ground_shades.wgsl app/material_sheet.wgsl
    app/sky_behind.wgsl app/water_figures.wgsl)
endif()
