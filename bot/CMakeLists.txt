# THE STANDALONE BOTS (docs/sebot.md, docs/goals/M100.md): `sebot`, a program that joins a server
# as a client, and the libraries its game modules are built as. Nothing under games/ is meant to
# link them: the window's bot client (`se --bots`) is the one user left until the games start
# `sebot` instead (M100g).
#
# `bot_q1`: the squad on a QuakeWorld server (q1/team.hpp), its world rebuilt from what each
# client is sent (q1/mirror.hpp), its nav (q1/team_nav.hpp), the picture of what it believes
# (q1/team_view.hpp), the match feed (q1/feed.hpp), and the recorded team game over our own server
# the labs and tests play (q1/match.hpp). For now it still links the game's classic library: the
# nav is built off a copy of the map spawned under our rules, until it is built off the map's
# entities alone (M100b).
add_library(bot_q1 STATIC q1/feed.cpp q1/match.cpp q1/mirror.cpp q1/team.cpp q1/team_areas.cpp
                          q1/team_nav.cpp q1/team_view.cpp)
target_link_libraries(bot_q1 PUBLIC shooters_edge_q1_netclient shooters_edge_classic
                                    shooters_edge_bots ge_shooterbots)
target_include_directories(bot_q1 PUBLIC ${PROJECT_SOURCE_DIR})
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q1)

# `sebot` on disk at the build's root (build/<preset>/sebot), beside `se` and `sesv`: `sebot
# connect <host:port> --count N` (cli/main.cpp); `sebot --help` lists its flags. `make sebot`
# builds it alone.
add_executable(sebot cli/main.cpp)
target_link_libraries(sebot PRIVATE bot_q1 ge_flags)
set_target_properties(sebot PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(GE_WEB)  # a web build makes the viewers alone: no host tool is part of `all`
  set_target_properties(sebot PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
