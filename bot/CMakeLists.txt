# THE STANDALONE BOTS (docs/sebot.md, docs/goals/M100.md): `sebot`, a program that joins a server
# as a client, and the libraries its game modules are built as. Nothing under games/ is meant to
# link them: the window's bot client (`se --bots`) is the one user left until the games start
# `sebot` instead (M100g).
#
# `bot_q1`: the squad on a QuakeWorld server (q1/team.hpp), its map file (q1/squad_map.hpp), its
# world rebuilt from what each client is sent (q1/mirror.hpp), its nav (q1/team_nav.hpp), the
# picture of what it believes (q1/team_view.hpp) and the match feed (q1/feed.hpp). It links the
# QuakeWorld network client and the classic content layer, never the game's client. The shared
# brain it still takes from the game's bots (`shooters_edge_bots`) moves to bot/brain at M100c.
add_library(bot_q1 STATIC q1/feed.cpp q1/mirror.cpp q1/squad_map.cpp q1/team.cpp
                          q1/team_areas.cpp q1/team_nav.cpp q1/team_view.cpp)
target_link_libraries(bot_q1 PUBLIC shooters_edge_q1_netclient ge_classic shooters_edge_bots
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
target_link_libraries(bot_q1_match PUBLIC bot_q1 shooters_edge_classic)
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
