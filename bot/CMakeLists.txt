# THE STANDALONE BOTS (docs/sebot.md, docs/goals/M100.md): `sebot`, a program that joins a server
# as a client, and the libraries its game modules are built as. Nothing under games/ is meant to
# link them: the window's bot client (`se --bots`) is the one user left until the games start
# `sebot` instead (M100g).
#
# `bot_squad`: the team of bots any game's module plays (squad/team.hpp) over the seam a game fills
# (squad/squad_client.hpp): its map file (squad/squad_map.hpp), its nav (squad/team_nav.hpp), the
# picture of what it believes (squad/team_view.hpp), its areas and the match feed. It links the
# classic content layer and the bots' tables (`shooters_edge_bot_tables`: arsenals, team words, the
# map book), never a game's network client, client or server.
# `bot_brain`: the bots' brain, which no game links (brain/): the pilot, the fighter and its mind,
# its senses at work, aim and dodge, team play, parties through a campaign map, the way through,
# the map's nav and plan, the trained nets it plays with (brain/nets.hpp) and the squad's voice
# (brain/voice.hpp). What the games read of the bots too (hot spots, item tables, the nav proven by
# the move, the trained nets' rows, the team's words, skills and traits) stays in kits/shooterbots.
file(GLOB bot_brain_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/brain/*.cpp)
add_library(bot_brain STATIC ${bot_brain_sources})
target_link_libraries(bot_brain PUBLIC ge_shooter ge_shooterbots ge_brush ge_ai PRIVATE ge_flags)
# Its headers are spelled "bot/<dir>/<file>.hpp" from the tree's root. The root holds VERSION, which
# a case-insensitive disk (macOS, Windows) would hand to `#include <version>`, so GCC and Clang get
# it as a quoted-only path (-iquote: never searched for <...>); MSVC, which has no such path, gets it
# plainly (its library never includes <version> itself, and nothing here does).
target_compile_options(bot_brain PUBLIC "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:SHELL:-iquote ${PROJECT_SOURCE_DIR}>")
target_include_directories(bot_brain PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:${PROJECT_SOURCE_DIR}>")
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_brain)
# The campaign charts (brain/way_chart.hpp), each <game>/ways/<map>.way compiled into the brain, and
# the table of them (`built_in_ways()`, brain/way_book.hpp).
file(GLOB ways CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/*/ways/*.way)
set(way_externs "")
set(way_rows "")
foreach(way IN LISTS ways)
  get_filename_component(map ${way} NAME_WE)
  string(REGEX REPLACE "/.*" "" id ${way})
  set(symbol bot_way_${id}_${map})
  ge_embed_binary(bot_brain ${symbol} ${CMAKE_CURRENT_SOURCE_DIR}/${way})
  string(APPEND way_externs "extern const unsigned char ${symbol}[];\nextern const std::size_t ${symbol}_size;\n")
  string(APPEND way_rows "    {\"${id}\", \"${map}\", ${symbol}, &${symbol}_size},\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/way_book.cpp CONTENT
"// Written by bot/CMakeLists.txt from bot/*/ways/*.way: the campaign charts compiled in.\n\
#include \"bot/brain/way_book.hpp\"\n\
${way_externs}\n\
namespace ge::shooterbots {\n\
std::span<const BuiltInWay> built_in_ways() {\n\
  static const BuiltInWay kWays[] = {\n\
${way_rows}    {nullptr, nullptr, nullptr, nullptr}};\n\
  return {kWays, sizeof kWays / sizeof kWays[0] - 1};\n\
}\n\
}  // namespace ge::shooterbots\n" @ONLY)
target_sources(bot_brain PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/way_book.cpp)

add_library(bot_squad STATIC squad/beside.cpp squad/feed.cpp squad/last_steps.cpp squad/mount.cpp
                             squad/nav_job.cpp squad/squad_map.cpp squad/team.cpp
                             squad/team_areas.cpp squad/team_nav.cpp squad/team_view.cpp
                             squad/team_words.cpp)
target_link_libraries(bot_squad PUBLIC bot_brain shooters_edge_netbase ge_classic shooters_edge_bot_tables
                                       ge_shooterbots ge_brush ge_lab ge_play)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_squad)

# A game's bot module, `bot_<id>`, built where its game module is (SE_GAMES): its row of the squad's
# seam, on that game's network client. `sebot` links each one built and plays the game it is asked
# (`--game`).
set(SEBOT_GAMES "")
# `bot_q1`: QuakeWorld's (q1/squad_q1.hpp): the QuakeWorld network client and its mirror
# (q1/mirror.hpp).
if(TARGET shooters_edge_q1_netclient)
  add_library(bot_q1 STATIC q1/ctf_q1.cpp q1/mirror.cpp q1/squad_q1.cpp)
  target_link_libraries(bot_q1 PUBLIC bot_squad shooters_edge_q1_netclient)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q1)
  list(APPEND SEBOT_GAMES q1)
endif()

# `bot_q2`: Quake II's (q2/squad_q2.hpp): the Quake II network client and its mirror
# (q2/mirror.hpp), its nav walked by the shooter kit's Quake II move.
if(TARGET shooters_edge_q2_netclient)
  add_library(bot_q2 STATIC q2/arena_q2.cpp q2/ctf_q2.cpp q2/mirror.cpp q2/squad_q2.cpp)
  target_link_libraries(bot_q2 PUBLIC bot_squad shooters_edge_q2_netclient)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q2)
  list(APPEND SEBOT_GAMES q2)
endif()

# `bot_q3`: Quake III Arena's (q3/squad_q3.hpp): the Quake III Arena network client and its mirror
# (q3/mirror.hpp), its nav walked by the game's own ground and air. The game's own bots stay in the
# game: this is the shared bots joining its servers.
if(TARGET shooters_edge_q3_netclient)
  add_library(bot_q3 STATIC q3/arena_q3.cpp q3/ctf_q3.cpp q3/mirror.cpp q3/squad_q3.cpp)
  target_link_libraries(bot_q3 PUBLIC bot_squad shooters_edge_q3_netclient)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q3)
  list(APPEND SEBOT_GAMES q3)
endif()

# `bot_rtcw`: Return to Castle Wolfenstein's multiplayer (rtcw/squad_rtcw.hpp): its network client,
# its mirror (rtcw/mirror.hpp) and what a bot does for its side's objectives (rtcw/work_rtcw.hpp).
if(TARGET shooters_edge_rtcw_netclient)
  add_library(bot_rtcw STATIC rtcw/arsenal_rtcw.cpp rtcw/mirror.cpp rtcw/squad_rtcw.cpp rtcw/work_rtcw.cpp)
  target_link_libraries(bot_rtcw PUBLIC bot_squad shooters_edge_rtcw_netclient)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_rtcw)
  list(APPEND SEBOT_GAMES rtcw)
endif()

# `bot_q1_match`: the recorded team game over our own server that the labs and tests play
# (q1/match.hpp): a server and the game's client beside the squad, so never part of `sebot`.
if(TARGET bot_q1)
  add_library(bot_q1_match STATIC q1/halls.cpp q1/listen_beside.cpp q1/match.cpp q1/server_beside.cpp)
  target_link_libraries(bot_q1_match PUBLIC bot_q1 bot_runs shooters_edge_classic)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_q1_match)
endif()

# `bot_runs`: the bots run in process on our own servers' rules, for the labs and tests (runs/: a
# pilot's route and a duel, sight and aim judged; q1/runs: Quake's fights, packs' deathmatches and
# co-op parties on its program server; q2/runs: Quake II's companions on its rules). They hold the
# server, so never part of `sebot`, and no game links them.
add_library(bot_runs STATIC runs/pilot_run.cpp runs/duel_run.cpp)
if(TARGET shooters_edge_rules)
  target_sources(bot_runs PRIVATE q1/runs/q1_coop_episode.cpp q1/runs/q1_coop_run.cpp q1/runs/q1_fight_run.cpp
                                  q1/runs/q1_pack_fight.cpp)
endif()
if(TARGET shooters_edge_q2_netclient)
  target_sources(bot_runs PRIVATE q2/runs/q2_unit.cpp)
endif()
target_link_libraries(bot_runs PUBLIC bot_brain shooters_edge_bots ge_shooterbots PRIVATE ge_flags)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_runs)

# The games `sebot` holds, in SEBOT_GAMES's order: a table written at configure time
# (`squad_games()`, squad/squad_games.hpp), each row its module's `squad_<id>()`.
set(rows "")
set(includes "")
foreach(id IN LISTS SEBOT_GAMES)
  string(APPEND includes "#include \"bot/${id}/squad_${id}.hpp\"\n")
  string(APPEND rows "    &shooters_edge::net::squad_${id}(),\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/squad_games.cpp CONTENT
"// Written by bot/CMakeLists.txt from SEBOT_GAMES: the games this sebot holds.\n\
#include \"bot/squad/squad_games.hpp\"\n\
${includes}\n\
namespace shooters_edge::net {\n\
std::span<const SquadGame* const> squad_games() {\n\
  static const SquadGame* const kGames[] = {\n\
${rows}    nullptr};\n\
  return {kGames, sizeof kGames / sizeof kGames[0] - 1};\n\
}\n\
}  // namespace shooters_edge::net\n" @ONLY)

# `bot_games`: that table and every game module it names, the one library a program playing any
# built game links (`sebot`; a test: `// test-links: bot_games`).
add_library(bot_games STATIC ${CMAKE_CURRENT_BINARY_DIR}/squad_games.cpp)
foreach(id IN LISTS SEBOT_GAMES)
  target_link_libraries(bot_games PUBLIC bot_${id})
endforeach()
target_link_libraries(bot_games PUBLIC bot_squad)

# `bot_company`: sebot companions in the window's own single-player game, for the tests and labs
# (squad/company.hpp): the window's listen server beside them, so never part of `sebot`.
add_library(bot_company STATIC squad/company.cpp)
target_link_libraries(bot_company PUBLIC bot_games shooters_edge_client)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_company)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_games)

# `bot_page`: bots inside the match a browser's page hosts (squad/page_bots.hpp), linked by the
# web player: a page cannot start `sebot` beside itself.
add_library(bot_page STATIC squad/page_bots.cpp)
target_link_libraries(bot_page PUBLIC bot_squad shooters_edge_client)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS bot_page)

# `sebot` on disk at the build's root (build/<preset>/sebot), beside `se` and `sesv`: `sebot
# connect <host:port> --count N` (cli/main.cpp); `sebot --help` lists its flags. `make sebot`
# builds it alone.
add_executable(sebot cli/main.cpp)
target_link_libraries(sebot PRIVATE bot_games ge_flags)
set_target_properties(sebot PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(GE_WEB)  # a web build makes the viewers alone: no host tool is part of `all`
  set_target_properties(sebot PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# THE PROBES, checked once every target exists: a link that brings in what a program must never
# carry fails the configure, naming the path to it. `sebot` reaches the engine, the kits, the
# network clients and the bots' tables, never a game's server, rules, simulation, client or window;
# the games (`se`, `sesv`, `secli`, `sehub`) never reach the bots' brain or any library of bot/.
function(bot_link_probe root why)
  set(never ${ARGN})
  set(seen)
  set(queue "${root}")
  set(via_${root} "${root}")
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
        message(FATAL_ERROR "${root} links ${d} (${via_${d}}): ${why} Next: link the piece it needs "
                            "from a library without it (bot/CMakeLists.txt, docs/sebot.md).")
      endif()
      list(APPEND queue ${d})
    endforeach()
  endwhile()
endfunction()
function(bot_link_probes)
  bot_link_probe(sebot "the bots join as clients and carry no game's server, client or simulation."
                 shooters_edge_server shooters_edge_rules shooters_edge_sim shooters_edge_client
                 shooters_edge_classic shooters_edge_bots shooters_edge_hud)
  get_property(bot_libraries GLOBAL PROPERTY GE_GAME_TARGETS)
  list(FILTER bot_libraries INCLUDE REGEX "^bot_")
  foreach(game shooters_edge shooters_edge_dedicated shooters_edge_cli shooters_edge_hub_bin)
    bot_link_probe(${game} "the bots are their own program, sebot; no game carries their brain."
                   ${bot_libraries} bot_games)
  endforeach()
endfunction()
cmake_language(DEFER DIRECTORY ${PROJECT_SOURCE_DIR} CALL bot_link_probes)
