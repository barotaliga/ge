# The toolkit (engine/cli/toolkit, docs/gamecli.md § The toolkit): the bodies of the commands a modder
# and a player share, written once and run by both front doors: `ge` (engine/cli/ge) and every
# game's player CLI (engine/cli/game, `<game>_cli`). Each command group is rows of data and a run
# function over a call (cli/toolkit/call.hpp) that answers an outcome (cli/toolkit/outcome.hpp). No
# platform: archives, files, the engine's readers and the mod loader; the one program it starts is
# GitHub's `gh` (github.cpp, through ge_server's process.hpp). Published as ge::toolkit, so a
# game repo's CLI links the same groups.
file(GLOB GE_TOOLKIT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/cli/toolkit/*.cpp)
add_library(ge_toolkit STATIC ${GE_TOOLKIT_SOURCES})
target_link_libraries(ge_toolkit PUBLIC ge_core ge_vfs ge_assets ge_mod ge_net ge_replay ge_movie ge_input
  ge_console ge_server)
# The release a bug report names.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/VERSION GE_TOOLKIT_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/VERSION)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/engine/cli/toolkit/bug.cpp PROPERTIES
  COMPILE_DEFINITIONS "GE_TOOLKIT_VERSION=\"${GE_TOOLKIT_VERSION}\"")

ge_module(ge_toolkit EXPORT toolkit)
