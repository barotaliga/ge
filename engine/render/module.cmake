# The frame core (engine/render, M7; built on ge_gpu, so only with GE_GPU): the pass table's
# mechanisms, the sky, the terrain and its horizon map, the Hi-Z pyramid, TAA-U, post, the
# instance families and their meshes, the sun's shadows. Not published yet.
ge_module(ge_render)
if(GE_GPU)
  file(GLOB GE_RENDER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/render/*.cpp)
  # The moon's face (render/moon_data.cpp) and its fetch: a native build compiles the table in; a
  # web build leaves it out and writes it beside the viewer instead (cmake/Web.cmake), fetched
  # when a night sky first shows the moon (render/moon.hpp § A web build).
  set(GE_MOON_DATA ${CMAKE_CURRENT_SOURCE_DIR}/engine/render/moon_data.cpp)
  if(GE_WEB)
    list(REMOVE_ITEM GE_RENDER_SOURCES ${GE_MOON_DATA})
  else()
    list(REMOVE_ITEM GE_RENDER_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/engine/render/moon_fetch_web.cpp)
  endif()
  add_library(ge_render STATIC ${GE_RENDER_SOURCES})
  if(GE_WEB)
    file(STRINGS ${GE_MOON_DATA} GE_MOON_SCALE_LINE REGEX "kMoonTableScale = ")
    string(REGEX REPLACE ".*kMoonTableScale = ([0-9.eE+-]+).*" "\\1" GE_MOON_SCALE "${GE_MOON_SCALE_LINE}")
    target_compile_definitions(ge_render PRIVATE GE_MOON_FACE=0 GE_MOON_TABLE_SCALE=${GE_MOON_SCALE})
    target_link_libraries(ge_render PUBLIC ge_web)
  else()
    target_compile_definitions(ge_render PRIVATE GE_MOON_FACE=1)
  endif()
  target_link_libraries(ge_render PUBLIC ge_gpu ge_assets ge_ui ge_water ge_grass ge_snow ge_viewmodel
                                          ge_console ge_detail ge_particles ge_bake ge_relight ge_glass ge_prof)
  # Other worlds' moons' faces (render/moon_maps.hpp), compiled in: the sky reads no file. A web
  # build (a viewer in a hub's page) leaves them out: 2.8 MB a visitor need not download for a sky
  # its matches do not show; each kind is drawn in its tint.
  if(GE_WEB)
    target_compile_definitions(ge_render PRIVATE GE_MOON_MAPS=0)
  else()
    target_compile_definitions(ge_render PRIVATE GE_MOON_MAPS=1)
    foreach(moon phobos deimos io europa ganymede callisto titan enceladus miranda triton)
      ge_embed_binary(ge_render ge_moon_map_${moon} engine/render/moon_maps/${moon}.png)
    endforeach()
    ge_embed_binary(ge_render ge_milky_way engine/render/milky_way.png)
    foreach(moon io ganymede triton)
      ge_embed_binary(ge_render ge_moon_colour_${moon} engine/render/moon_maps/${moon}_colour.png)
    endforeach()
  endif()
  ge_embed_wgsl(ge_render engine/render/sky_tables.wgsl engine/render/sky_shafts.wgsl engine/render/sky.wgsl
    engine/render/sky_paint.wgsl
    engine/render/stars.wgsl engine/render/aircraft.wgsl
    engine/render/terrain.wgsl engine/render/terrain_cull.wgsl engine/render/terrain_normals.wgsl
    engine/render/horizon.wgsl engine/render/hiz.wgsl engine/render/taa.wgsl engine/render/post.wgsl
    engine/render/instances.wgsl engine/render/instances_cull.wgsl engine/render/bloom.wgsl
    engine/render/skinning.wgsl engine/render/particles.wgsl engine/render/particles_sim.wgsl engine/render/precip.wgsl engine/render/precip_sim.wgsl
    engine/render/strikes.wgsl engine/render/strikes_flying.wgsl engine/render/strands.wgsl engine/render/orbs.wgsl
    engine/render/casings.wgsl engine/render/gas_globe.wgsl
    engine/render/globs.wgsl engine/render/splats.wgsl engine/render/swipes.wgsl
    engine/render/gathers.wgsl engine/render/tethers.wgsl
    engine/render/clouds.wgsl engine/render/cloud_dome.wgsl engine/render/cloud_map.wgsl
    engine/render/cloud_shapes.wgsl engine/render/water.wgsl engine/render/water_below.wgsl
    engine/render/water_underside.wgsl engine/render/glass.wgsl engine/render/glass_shape.wgsl
    engine/render/portal_water.wgsl engine/render/portal_copy.wgsl
    engine/render/water_shore.wgsl
    engine/render/scene_copy.wgsl engine/render/metalfx_pack.wgsl
    engine/render/water_sheet.wgsl engine/render/water_sheet_out.wgsl
    engine/render/water_sheet_mip.wgsl engine/render/water_net.wgsl engine/render/water_plan.wgsl
    engine/render/water_dapple.wgsl
    engine/render/vendor_upscale_pack.wgsl engine/render/frame_gen_show.wgsl
    engine/render/frame_interp.wgsl
    engine/render/water_stream.wgsl
    engine/render/underwater.wgsl engine/render/liquid.wgsl
    engine/render/lava.wgsl engine/render/lava_field.wgsl engine/render/lava_skin.wgsl
    engine/render/lava_air.wgsl engine/render/lava_air_map.wgsl engine/render/lava_air_up.wgsl
    engine/render/slime_field.wgsl engine/render/slime.wgsl engine/render/slime_air.wgsl
    engine/render/slime_under.wgsl
    engine/render/grass.wgsl
    engine/render/grass_scatter.wgsl
    engine/render/ui_pass.wgsl engine/render/eye.wgsl engine/render/eye_adapt.wgsl engine/render/explosions.wgsl
    engine/render/explosions_up.wgsl
    engine/render/bolts.wgsl engine/render/xray.wgsl
    engine/render/morph.wgsl engine/render/sprites.wgsl engine/render/sprites_numbers.wgsl
    engine/render/palette_frame.wgsl engine/render/palette_show.wgsl
    engine/render/low_stage.wgsl
    engine/render/wet_lens.wgsl engine/render/snow_probe.wgsl
    engine/render/lens.wgsl
    engine/render/fog.wgsl engine/render/fog_integrate.wgsl
    engine/render/living_fog.wgsl engine/render/living_fog_gather.wgsl engine/render/living_fog_guests.wgsl
    engine/render/beams.wgsl engine/render/haze.wgsl engine/render/haze_copy.wgsl
    engine/render/motion_blur.wgsl engine/render/ao.wgsl engine/render/ao_trace.wgsl engine/render/trace_probe.wgsl
    engine/render/ao_blur.wgsl engine/render/ao_apply.wgsl engine/render/ao_depth.wgsl
    engine/render/dof.wgsl
    engine/render/snow_marks.wgsl engine/render/flame.wgsl engine/render/viewmodel.wgsl
    engine/render/lamp_shadows.wgsl engine/render/mirror_keep.wgsl engine/render/far_land.wgsl
    engine/render/room_probe_keep.wgsl
    engine/render/room_probe_soften.wgsl engine/render/virtual_texture.wgsl
    engine/render/relight_guests.wgsl engine/render/relight_bounce.wgsl)
  # The precip flight also runs on the native side device's async compute queue (render/precip_side.hpp).
  ge_wgsl_spirv(ge_render engine/render/precip_sim.wgsl sim)
endif()
