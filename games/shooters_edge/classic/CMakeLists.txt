# The classic layer of Shooter's Edge (skill: classic): what every classic game the shell loads
# shares, below the game modules (games/q1, games/q2, ...), so no module needs another's files. Its content/
# is a classic game's files: the search path over an install and each game's load order (save: the
# save file; progs: the release's words by key; the content row each game's, profile.hpp) and the
# open calls (maps through brush, models by kind through morph and assets, sounds through audio).
# Its protocol/ is the classic protocol family every classic game's own protocol shares: the net
# channel, the info strings, the wire's fields, quantization and CRC-16 (net). Its app/ half is the
# picture every game on classic maps shares (app/look.hpp: vid_classic, the r_ cvars and the
# classic-enhance switches (enhance_switches.hpp) with a game's defaults, the world's and the
# post's options), drawn through the bsp module's renderer (ge_bsp_app, linked below). Classic
# enhance (games/shooters_edge/enhance) sits over this layer, never under it.
#
# EACH GAME'S defs/ IS BUILT HERE (games/shooters_edge/games/<id>/defs/): a game's numbers and pure
# functions (its move, weapons, bodies, items, monsters' tables), which the shared code and another
# game's rules read for remix, and the headless network clients. Each is built only with its game
# (SE_GAMES_STRICT, below; M93g); the rest of a game's folder is its module, built or left out by
# SE_GAMES.
#
# The layer and the defs include only the engine, the genre modules linked below, themselves and
# each other: never the game's code above them (tools/check-plugins.mjs holds it).
# Headers are spelled "shooters_edge/classic/<file>.hpp" and "shooters_edge/games/<id>/defs/<file>.hpp".
# The targets keep the names ge_classic and ge_classic_app.
file(GLOB_RECURSE se_classic_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
set(se_classic_app_sources ${se_classic_sources})
list(FILTER se_classic_app_sources INCLUDE REGEX "/classic/app/")
list(FILTER se_classic_sources EXCLUDE REGEX "/classic/app/")
# SE_GAMES_STRICT (M93g, on by default): a game left out of SE_GAMES takes its defs/ with it, and so
# its labs and tests, and a defs header read in such a build stops the compile
# (<id>/defs/<id>_built.hpp). Off, every game's defs/ and Quake's rules are built whatever SE_GAMES
# says (a build that hosts another game's remix without its module).
option(SE_GAMES_STRICT "Leave an unbuilt game's defs/ out of the build (M93g)" ON)
set(se_defs_ids q1 q2 q3 rtcw)
if(SE_GAMES_STRICT)
  set(se_defs_ids ${se_module_ids})
endif()
set(se_defs_sources)
foreach(id IN LISTS se_defs_ids)
  file(GLOB se_id_defs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../games/${id}/defs/*.cpp)
  list(APPEND se_defs_sources ${se_id_defs})
endforeach()
add_library(ge_classic STATIC ${se_classic_sources} ${se_defs_sources})
target_include_directories(ge_classic PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(ge_classic PUBLIC ge_core ge_assets ge_audio ge_console ge_detail ge_lab ge_net
                      ge_overview ge_save ge_server ge_ui ge_vfs ge_viewmodel
                      ge_shooter ge_shooterbots ge_bsp ge_morph ge_quakec ge_gen3)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS ge_classic)
# Our own player figures where the tree is, for a game run from somewhere else (own_figure.cpp).
set_source_files_properties(own_figure.cpp PROPERTIES COMPILE_DEFINITIONS
                            "SE_PLAYERS_DIR=\"${PROJECT_SOURCE_DIR}/games/shooters_edge/content/players\"")
# Our own weapons, ammunition boxes, armour and health items, the same way.
set_source_files_properties(own_weapons.cpp own_items.cpp PROPERTIES COMPILE_DEFINITIONS
                            "SE_MODELS_DIR=\"${PROJECT_SOURCE_DIR}/games/shooters_edge/content/models\"")
# SE_BUILT_<ID> for every game with a defs/: 1 when its defs are in this build, 0 when not, so a
# defs header read in a build without its game stops the compile (<id>/defs/<id>_built.hpp) and a
# remix row of that game sits under `#if SE_BUILT_<ID>` (profiles/built_games.hpp). Every game's
# is 1 while SE_GAMES_STRICT is off.
file(GLOB se_all_children LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/../games/*)
foreach(child IN LISTS se_all_children)
  if(IS_DIRECTORY ${child}/defs)
    get_filename_component(id ${child} NAME)
    string(TOUPPER ${id} up)
    if(NOT SE_GAMES_STRICT OR id IN_LIST se_module_ids)
      target_compile_definitions(ge_classic PUBLIC SE_BUILT_${up}=1)
    else()
      target_compile_definitions(ge_classic PUBLIC SE_BUILT_${up}=0)
    endif()
  endif()
endforeach()

# The presentation half, with the GPU: built when the bsp module's renderer is.
if(TARGET ge_bsp_app AND TARGET ge_render AND TARGET ge_gpu AND TARGET ge_water AND TARGET ge_wind)
  add_library(ge_classic_app STATIC ${se_classic_app_sources})
  target_link_libraries(ge_classic_app PUBLIC ge_classic ge_gpu ge_render ge_water ge_wind ge_console
                                              ge_bsp_app)
  # With the game's targets, so the tests that read the look link it as the labs do.
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS ge_classic_app)
endif()

# The soundtrack store's Ogg Vorbis reader (content/music_ogg.cpp, the only file that includes it):
# stb_vorbis (public domain or MIT, one file) at the commit cmake/Ui.cmake pins stb by, checked by
# its SHA-256. Moving the pin: change both, then rerun tests/classic_content_import_test.cpp.
include(${PROJECT_SOURCE_DIR}/cmake/Ui.cmake)
set(GE_STB_VORBIS_SHA256 "4c7cb2ff1f7011e9d67950446b7eb9ca044f2e464d76bfbb0b84dd2e23e65636")
ge_fetch_file("stb_vorbis.c"
  "https://raw.githubusercontent.com/nothings/stb/${GE_STB_COMMIT}/stb_vorbis.c"
  ${GE_STB_VORBIS_SHA256} "${GE_STB_INCLUDE}/stb_vorbis.c")
# Built as C on its own, with its warnings off, and carried inside ge_classic.
enable_language(C)
add_library(ge_stb_vorbis OBJECT "${GE_STB_INCLUDE}/stb_vorbis.c")
target_compile_definitions(ge_stb_vorbis PRIVATE STB_VORBIS_NO_STDIO STB_VORBIS_NO_PUSHDATA_API)
target_compile_options(ge_stb_vorbis PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)
set_target_properties(ge_stb_vorbis PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_sources(ge_classic PRIVATE $<TARGET_OBJECTS:ge_stb_vorbis>)
