# THE STANDALONE BOTS (docs/sebot.md, docs/goals/M100.md): `sebot`, a program that joins a server
# as a client, and the libraries its game modules are built as. Nothing under games/ is meant to
# link them: the window's bot client (`se --bots`) is the one user left until the games start
# `sebot` instead (M100g).
#
# `bot_q1`: the squad on a QuakeWorld server (q1/team.hpp), its map file (q1/squad_map.hpp), its
# world rebuilt from what each client is sent (q1/mirror.hpp), its nav (q1/team_nav.hpp), the
# picture of what it believes (q1/team_view.hpp) and the match feed (q1/feed.hpp). It links the
# QuakeWorld network client, the classic content layer and the bots' tables
# (`shooters_edge_bot_tables`: arsenals, team words, the map book), never the game's client or server.
# `bot_brain`: what every game's squad shares and no game's library holds: the squad's voice
# (brain/voice.hpp). The brain proper joins it from kits/shooterbots at M100c's second step.
add_library(bot_brain STATIC brain/voice.cpp)
target_link_libraries(bot_brain PUBLIC ge_shooter PRIVATE ge_flags)
target_compile_options(bot_brain PUBLIC "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:SHELL:-iquote ${PROJECT_SOURCE_DIR}>")
target_include_directories(bot_brain PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:${PROJECT_SOURCE_DIR}>")
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_brain)

add_library(bot_q1 STATIC q1/feed.cpp q1/mirror.cpp q1/squad_map.cpp q1/team.cpp
                          q1/team_areas.cpp q1/team_nav.cpp q1/team_view.cpp)
target_link_libraries(bot_q1 PUBLIC bot_brain shooters_edge_q1_netclient ge_classic shooters_edge_bot_tables
                                    ge_shooterbots ge_brush ge_lab ge_play)
# Its headers are spelled "bot/<dir>/<file>.hpp" from the tree's root. The root holds VERSION, which
# a case-insensitive disk (macOS, Windows) would hand to `#include <version>`, so GCC and Clang get
# it as a quoted-only path (-iquote: never searched for <...>); MSVC, which has no such path, gets it
# plainly (its library never includes <version> itself, and nothing here does).
target_compile_options(bot_q1 PUBLIC "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:SHELL:-iquote ${PROJECT_SOURCE_DIR}>")
target_include_directories(bot_q1 PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:${PROJECT_SOURCE_DIR}>")
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q1)

# `bot_q1_match`: the recorded team game over our own server that the labs and tests play
# (q1/match.hpp): a server and the game's client beside the squad, so never part of `sebot`.
add_library(bot_q1_match STATIC q1/match.cpp)
target_link_libraries(bot_q1_match PUBLIC bot_q1 shooters_edge_bots shooters_edge_classic)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q1_match)

# `sebot` on disk at the build's root (build/<preset>/sebot), beside `se` and `sesv`: `sebot
# connect <host:port> --count N` (cli/main.cpp); `sebot --help` lists its flags. `make sebot`
# builds it alone.
add_executable(sebot cli/main.cpp)
target_link_libraries(sebot PRIVATE bot_q1 ge_flags)
set_target_properties(sebot PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(GE_WEB)  # a web build makes the viewers alone: no host tool is part of `all`
  set_target_properties(sebot PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# THE PROBE: `sebot` reaches the engine, the kits, the network clients and the bots' tables, never a
# game's server, rules, simulation, client or window. Checked once every target exists: a link that
# brings one in fails the configure, naming the path to it.
function(sebot_link_probe)
  set(never shooters_edge_server shooters_edge_rules shooters_edge_sim shooters_edge_client
            shooters_edge_classic shooters_edge_bots shooters_edge_hud)
  set(seen)
  set(queue "sebot")
  set(via_sebot "sebot")
  while(queue)
    list(POP_FRONT queue t)
    if(NOT TARGET ${t} OR t IN_LIST seen)
      continue()
    endif()
    list(APPEND seen ${t})
    get_target_property(type ${t} TYPE)
    set(deps)
    if(NOT type STREQUAL "INTERFACE_LIBRARY")
      get_target_property(direct ${t} LINK_LIBRARIES)
      if(direct)
        list(APPEND deps ${direct})
      endif()
    endif()
    get_target_property(iface ${t} INTERFACE_LINK_LIBRARIES)
    if(iface)
      list(APPEND deps ${iface})
    endif()
    foreach(d IN LISTS deps)
      string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" d "${d}")
      if(NOT TARGET ${d} OR d IN_LIST seen)
        continue()
      endif()
      if(NOT DEFINED via_${d})
        set(via_${d} "${via_${t}} -> ${d}")
      endif()
      if(d IN_LIST never)
        message(FATAL_ERROR "sebot links ${d} (${via_${d}}): the bots join as clients and carry no "
                            "game's server, client or simulation. Next: link the piece it needs "
                            "from a library without it (bot/CMakeLists.txt, docs/sebot.md).")
      endif()
      list(APPEND queue ${d})
    endforeach()
  endwhile()
endfunction()
cmake_language(DEFER DIRECTORY ${PROJECT_SOURCE_DIR} CALL sebot_link_probe)
