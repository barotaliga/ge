# Classic enhance, a Shooter's Edge module (SE_MODULES): the classic packs the player already has
# (the shareware release zip as published, or the packs in an installed game folder, the full
# game's included) enhanced into a local cache on the player's own machine: sharper textures with
# generated normal, height, roughness and glow maps, the lightmap stage rebaked light plugs into,
# and the pack's held weapons as view models, lit by the map under the player. Nothing it makes is
# committed or shipped (skill: enhance).
#   shooters_edge_enhance      the enhancing (everything but the halves below)
#   shooters_edge_enhance_app  the settings over the classic look (app/look_cvars.hpp)
#   shooters_edge_enhance_cli  its group of commands in `secli` (cli/)
#   enhance                    the host tool (tool/), run by `ge tool enhance`
# Its labs (labs/) are built into the one `labs` executable with every other.
file(GLOB_RECURSE ce_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
list(FILTER ce_sources EXCLUDE REGEX "/enhance/(labs|tool|cli|app)/")
file(GLOB ce_tool_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tool/*.cpp)
file(GLOB ce_cli_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cli/*.cpp)
file(GLOB ce_app_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)

add_library(shooters_edge_enhance STATIC ${ce_sources})
target_include_directories(shooters_edge_enhance PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_enhance PUBLIC ge_core ge_assets ge_audio ge_blueprint ge_camera
  ge_console ge_detail ge_lab ge_play ge_ui ge_vfs ge_viewmodel ge_wind ge_bsp ge_classic ge_morph)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_enhance)

if(TARGET ge_gpu AND TARGET ge_render)
  add_library(shooters_edge_enhance_app STATIC ${ce_app_sources})
  target_link_libraries(shooters_edge_enhance_app PUBLIC shooters_edge_enhance
    ge_gpu ge_render ge_classic_app)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_enhance_app)
endif()

if(TARGET ge_gamecli)
  add_library(shooters_edge_enhance_cli STATIC ${ce_cli_sources})
  target_link_libraries(shooters_edge_enhance_cli PUBLIC shooters_edge_enhance
    ge_gamecli)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_enhance_cli)
endif()

# The tool is a host tool (not built for a mobile target), beside the labs in the build's root.
if(NOT DEFINED GE_HOST_TOOLS OR GE_HOST_TOOLS)
  add_executable(enhance ${ce_tool_sources})
  target_link_libraries(enhance PRIVATE shooters_edge_enhance)
  set_target_properties(enhance PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
endif()
