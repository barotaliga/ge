# Classic enhance, a Shooter's Edge module (SE_MODULES): the classic packs the player already has
# (the shareware release zip as published, or the packs in an installed game folder, the full
# game's included) enhanced into a local cache on the player's own machine: sharper textures with
# generated normal, height, roughness and glow maps, the lightmap stage rebaked light plugs into,
# and the pack's held weapons as view models, lit by the map under the player. Nothing it makes is
# committed or shipped (skill: classicenhance).
#   shooters_edge_classicenhance      the enhancing (everything but the halves below)
#   shooters_edge_classicenhance_app  the GPU half: the trained upscaler through compute shaders,
#                                     and the settings over the classic look (app/look_cvars.hpp)
#   shooters_edge_classicenhance_cli  its group of commands in `secli` (cli/)
#   classicenhance                    the host tool (tool/), run by `ge tool classicenhance`
# Its labs (labs/) are built into the one `labs` executable with every other.
file(GLOB_RECURSE ce_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
list(FILTER ce_sources EXCLUDE REGEX "/classicenhance/(labs|tool|cli|app)/")
file(GLOB ce_tool_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tool/*.cpp)
file(GLOB ce_cli_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cli/*.cpp)
file(GLOB ce_app_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)

add_library(shooters_edge_classicenhance STATIC ${ce_sources})
target_include_directories(shooters_edge_classicenhance PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_classicenhance PUBLIC ge_core ge_assets ge_audio ge_blueprint ge_camera
  ge_console ge_detail ge_lab ge_ui ge_vfs ge_viewmodel ge_wind ge_brush ge_classic ge_morph)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_classicenhance)

if(TARGET ge_gpu AND TARGET ge_render)
  add_library(shooters_edge_classicenhance_app STATIC ${ce_app_sources})
  target_link_libraries(shooters_edge_classicenhance_app PUBLIC shooters_edge_classicenhance
    ge_gpu ge_render ge_classic_app)
  ge_embed_wgsl(shooters_edge_classicenhance_app app/upscaler.wgsl)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_classicenhance_app)
endif()

if(TARGET ge_gamecli)
  add_library(shooters_edge_classicenhance_cli STATIC ${ce_cli_sources})
  target_link_libraries(shooters_edge_classicenhance_cli PUBLIC shooters_edge_classicenhance
    ge_gamecli)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_classicenhance_cli)
endif()

# The tool is a host tool (not built for a mobile target), beside the labs in the build's root.
if(NOT DEFINED GE_HOST_TOOLS OR GE_HOST_TOOLS)
  add_executable(classicenhance ${ce_tool_sources})
  target_link_libraries(classicenhance PRIVATE shooters_edge_classicenhance)
  set_target_properties(classicenhance PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
  if(TARGET shooters_edge_classicenhance_app)
    target_link_libraries(classicenhance PRIVATE shooters_edge_classicenhance_app)
    target_compile_definitions(classicenhance PRIVATE GE_CLASSICENHANCE_GPU=1)
  endif()
endif()
