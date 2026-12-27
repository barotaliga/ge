# The play contract (engine/play: a game's spec and Run, the session and its line protocol, the
# input log, replay and diverge, the bench, the stills, the `play` executable's main), published
# as ge::play so a game's `play` target is driven by `ge play`, `ge sim`, `ge replay`, `ge state`,
# `ge diverge`, `ge shot`, `ge bench`, `ge profile` and `ge mem`. The capture (engine/capture:
# the engine's Matroska muxer, I420, a run exported with its sound) is built into it, since a
# recording (`ge record --format=mkv`) is its user.
file(GLOB GE_CAPTURE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/capture/*.cpp)
add_library(ge_play STATIC engine/play/inputs.cpp
  engine/play/session.cpp engine/play/bench.cpp engine/play/record.cpp engine/play/why.cpp
  engine/play/human.cpp engine/play/devices.cpp engine/play/console_cmds.cpp engine/play/main.cpp engine/play/load.cpp
  engine/play/saves.cpp engine/play/save_cmd.cpp engine/play/window_output.cpp engine/play/session_flags.cpp
  engine/play/level_saves.cpp engine/play/level_run.cpp engine/play/level_reach.cpp
  engine/play/level_report.cpp engine/play/sample_level.cpp
  ${GE_CAPTURE_SOURCES})
target_link_libraries(ge_play PUBLIC ge_core ge_ai ge_console ge_input ge_lab ge_prof ge_prof_alloc ge_save ge_ui)

# The export's encoders (cmake/Codecs.cmake, GE_ENCODERS) are linked into it privately and only
# in this tree's own build, so the published package and a consumer need neither.
include(cmake/Codecs.cmake)
if(GE_ENCODERS)
  target_link_libraries(ge_play PRIVATE $<BUILD_INTERFACE:ge::aom> $<BUILD_INTERFACE:ge::opus>)
  target_compile_definitions(ge_play PRIVATE GE_ENCODERS=1)
  # The platform's own encoder: on macOS and iOS (engine/capture/videotoolbox.cpp) the system's
  # frameworks; on Windows (media_foundation.cpp) the system's libraries, opened when it runs; on
  # Linux (vaapi.cpp) the player's VA-API, opened the same way, its headers alone downloaded.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(cmake/Vaapi.cmake)
    target_include_directories(ge_play SYSTEM PRIVATE $<BUILD_INTERFACE:${GE_VAAPI_INCLUDE}>)
    target_compile_definitions(ge_play PRIVATE GE_VAAPI=1)
    target_link_libraries(ge_play PRIVATE $<BUILD_INTERFACE:${CMAKE_DL_LIBS}>)
  endif()
  if(APPLE)
    foreach(fw VideoToolbox AudioToolbox CoreMedia CoreVideo CoreFoundation)
      find_library(GE_FW_${fw} ${fw} REQUIRED)
      target_link_libraries(ge_play PRIVATE $<BUILD_INTERFACE:${GE_FW_${fw}}>)
    endforeach()
  endif()
endif()

ge_module(ge_play EXPORT play DIRS play capture)
