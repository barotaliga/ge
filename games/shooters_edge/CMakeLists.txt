# Shooter's Edge, the engine's second game (docs/shooters-edge.md). Its simulation (sim/) is one
# static library the labs and the tests link: the native game program, the test arena and the
# scripted match over genres/shooter's classic loop (skill: shooter), and the adapter that lets a
# loaded progs (kits/quakec) drive that loop (skill: quakec), and the host of a C++ mod on the
# same seam (sim/mod_host.hpp, skill: mod). Its content registry
# (content/) is data and builds nothing. Its sound (sound/) is a second library: what the game
# plays on the engine's synth, over the brush world's leaves. Its server (server/) is a library and
# the headless `sesv` executable. Its HUD (hud/) is a library
# of its own, and so are its held weapons (view/). Its bots (bots/) are a library over the server; its app half (app/) is the picture's game side, with the GPU. mods/ holds the sample C++ mod, built as a package (cmake/Mods.cmake) the tests and
# the `mod` lab load.
# SE_MODULES: the Shooter's Edge modules this build has, ';' between (every module when it is not
# set; `-DSE_MODULES=` builds none). One today: enhance (classic enhance, enhance/),
# which the game takes when it is built: every target here links shooters_edge_switches, which says
# which by SE_CLASSIC_ENHANCE, 1 with its settings, QUALITY on VIDEO, `enhance` and its CLI group,
# 0 the game as its packs have it and none of those. A lab or a test of a module left out goes
# with it (ge_without_off_modules in the root CMakeLists.txt).
set(SE_MODULES_ALL enhance)
if(DEFINED SE_MODULES)
  set(se_modules ${SE_MODULES})
else()
  set(se_modules ${SE_MODULES_ALL})
endif()
foreach(m IN LISTS se_modules)
  if(NOT m IN_LIST SE_MODULES_ALL)
    message(FATAL_ERROR "SE_MODULES names '${m}', which is not a Shooter's Edge module; the modules "
      "are: ${SE_MODULES_ALL}; next: name only those in SE_MODULES (games/shooters_edge/CMakeLists.txt).")
  endif()
endforeach()
foreach(m IN LISTS SE_MODULES_ALL)
  if(m IN_LIST se_modules)
    add_subdirectory(${m})
  else()
    message(STATUS "shooters_edge module ${m}: left out (SE_MODULES)")
    set_property(GLOBAL APPEND PROPERTY GE_MODULES_OFF shooters_edge/${m})
  endif()
endforeach()
add_library(shooters_edge_switches INTERFACE)
if(TARGET shooters_edge_enhance)
  target_link_libraries(shooters_edge_switches INTERFACE shooters_edge_enhance)
  target_compile_definitions(shooters_edge_switches INTERFACE SE_CLASSIC_ENHANCE=1)
else()
  target_compile_definitions(shooters_edge_switches INTERFACE SE_CLASSIC_ENHANCE=0)
endif()

# The classic layer (classic/) and every game's defs/ (games/<id>/defs/), below everything else here:
# classic/CMakeLists.txt builds both into ge_classic (and ge_classic_app with the GPU).
# The game modules this build holds: SE_GAMES (every game when it is not set). The classic layer
# builds only their defs/ (a game left out has no assets in this build: M93g).
if(DEFINED SE_GAMES)
  set(se_module_ids ${SE_GAMES})
else()
  set(se_module_ids q1 q2 q3 rtcw doom)
endif()
add_subdirectory(classic)

file(GLOB SHOOTERS_EDGE_SIM_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sim/*.cpp)
add_library(shooters_edge_sim STATIC ${SHOOTERS_EDGE_SIM_SOURCES})
target_include_directories(shooters_edge_sim PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_sim PUBLIC ge_core ge_console ge_mod ge_shooter ge_shooterbots ge_classic
                      ge_quakec shooters_edge_switches)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_sim)

file(GLOB SHOOTERS_EDGE_SOUND_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sound/*.cpp)
add_library(shooters_edge_sound STATIC ${SHOOTERS_EDGE_SOUND_SOURCES})
target_include_directories(shooters_edge_sound PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_sound PUBLIC ge_audio ge_bsp)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_sound)

# A module's folder (`games/<id>/`, the child of games/ that holds a LICENSE.md of its own, as cmake/Licence.cmake reads it) not
# listed is left out of every library below (`se_drop_unbuilt`), so the shared code links without
# it.
file(GLOB se_children LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/games/*)
set(se_module_dirs "")
set(se_unbuilt "")
foreach(child IN LISTS se_children)
  if(IS_DIRECTORY ${child} AND EXISTS ${child}/LICENSE.md)
    get_filename_component(id ${child} NAME)
    if(id IN_LIST se_module_ids)
      list(APPEND se_module_dirs ${id})
    else()
      list(APPEND se_unbuilt ${id})
    endif()
  endif()
endforeach()
# Every built module's sources of one layer (`games/<id>/<layer>/*.cpp`), appended to `var`: a new game
# module's files are built by being in its folder, with no line of this file changed.
macro(se_module_sources var layer)
  foreach(id IN LISTS se_module_dirs)
    file(GLOB se_layer_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/${id}/${layer}/*.cpp)
    list(APPEND ${var} ${se_layer_sources})
  endforeach()
endmacro()
macro(se_drop_unbuilt var)
  foreach(id IN LISTS se_unbuilt)
    list(FILTER ${var} EXCLUDE REGEX "/games/${id}/")
  endforeach()
endmacro()
if(se_unbuilt)
  message(STATUS "Shooter's Edge without the game modules: ${se_unbuilt}")
endif()
# A game module left out takes its labs and tests with it (ge_without_off_modules), and so does its
# bot module (bot/<id>/, docs/sebot.md): a lab that includes "bot/q1/..." goes with Quake.
foreach(id IN LISTS se_unbuilt)
  set_property(GLOBAL APPEND PROPERTY GE_MODULES_OFF shooters_edge/games/${id} bot/${id})
  # Strict (M93g): its defs/ is left out too, so a lab or test that reads them goes with it.
  if(SE_GAMES_STRICT)
    set_property(GLOBAL APPEND PROPERTY GE_MODULES_OFF shooters_edge/games/${id}/defs)
  endif()
endforeach()
# The games built, to every target (profiles/built_games.hpp): one game's build is its own client.
list(JOIN se_module_ids "," se_built_games)
target_compile_definitions(shooters_edge_switches INTERFACE SE_BUILT_GAMES="${se_built_games}")

# EACH GAME'S NETWORK CLIENT ALONE (docs/goals/M100.md, M100b0): the client end of a game's
# protocol (the handshake, the messages both ways, the moves, the downloads) with no window, HUD,
# demo, voice route or server in it, so a program that only joins servers (the standalone bots,
# `sebot`) links these and the engine's libraries. `shooters_edge_netbase` holds what the clients
# and the server share (the map checksum's MD4, the voice frames out, a client's stage named, the
# recordings' voice header). The files are named here,
# taken out of the libraries their folders glob into, and linked back into those
# (`shooters_edge_server`, `shooters_edge_classic`); `se_netclient_probe` (net/netclient_probe.cpp)
# links every built game's client with nothing else, so a client that reaches past its library
# fails the build. Quake II's client reads the server's stream as its recording, so its library
# carries that stream's reader (docs/goals/M100.md says what each library holds).
add_library(shooters_edge_netbase STATIC ${CMAKE_CURRENT_SOURCE_DIR}/net/voice_out.cpp
                                         ${CMAKE_CURRENT_SOURCE_DIR}/net/client_stage.cpp
                                         ${CMAKE_CURRENT_SOURCE_DIR}/client/demos/demo_stream.cpp)
target_link_libraries(shooters_edge_netbase PUBLIC ge_core ge_net ge_classic)
target_include_directories(shooters_edge_netbase PUBLIC ${PROJECT_SOURCE_DIR}/games)
set(se_netclient_q1 games/q1/net/qw_client games/q1/net/qw_client_downloads games/q1/net/qw_client_messages
    games/q1/net/qw_client_maps games/q1/net/qw_client_signon games/q1/net/qw_checksum_table games/q1/net/qw_delta
    games/q1/net/qw_ext games/q1/net/qw_mapsum games/q1/net/qw_native_ents games/q1/net/qw_svc games/q1/net/qw_wire games/q1/net/qw_client_record)
set(se_netclient_q3 games/q3/net/q3_net_client games/q3/net/q3_packs
    games/q3/net/q3_server_message
    games/q3/net/q3_delta games/q3/net/q3_predict games/q3/net/q3_predict_solids games/q3/net/q3_space
    games/q3/net/q3_brush_collide)
set(se_netclient_q2 games/q2/net/q2_client games/q2/net/q2_client_connect games/q2/net/q2_client_maps games/q2/net/q2_browse games/q2/net/q2_checksum_table games/q2/net/q2_net
    games/q2/net/q2_net_ext games/q2/net/q2_proto_in games/q2/net/q2_predict games/q2/net/q2_native_ents games/q2/net/q2_fetch
    games/q2/client/q2_demo_dm2 games/q2/client/q2_demo_dm2_frames games/q2/client/q2_demo_dm2_temp
    games/q2/client/q2_demo_hidden games/q2/client/q2_own_kick
    games/q2/client/q2_flash_fx games/q2/server/q2_wire_ext games/q2/server/q2_wire_limits games/q2/server/q2_wire_codec
    games/q2/server/q2_flash games/q2/server/q2_arms_names games/q2/server/q2_sweep_box games/q2/defs/q2_poses)
set(se_netclient_rtcw games/rtcw/net/rtcw_net_client games/rtcw/net/rtcw_packs games/rtcw/net/rtcw_ahead
    games/rtcw/server/rtcw_server_message games/rtcw/server/rtcw_delta games/rtcw/server/rtcw_space
    games/rtcw/server/rtcw_script_mover games/rtcw/server/rtcw_script_entity)
set(se_netclient_files ${CMAKE_CURRENT_SOURCE_DIR}/net/voice_out.cpp ${CMAKE_CURRENT_SOURCE_DIR}/net/client_stage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/client/demos/demo_stream.cpp)
set(se_netclients)
foreach(id q1 q2 q3 rtcw)
  if(NOT id IN_LIST se_module_ids)
    continue()
  endif()
  set(files)
  foreach(name IN LISTS se_netclient_${id})
    list(APPEND files ${CMAKE_CURRENT_SOURCE_DIR}/${name}.cpp)
  endforeach()
  list(APPEND se_netclient_files ${files})
  add_library(shooters_edge_${id}_netclient STATIC ${files})
  target_link_libraries(shooters_edge_${id}_netclient PUBLIC shooters_edge_netbase ge_classic ge_shooter
                        ge_quakec ge_forward ge_net ge_vfs)
  list(APPEND se_netclients shooters_edge_${id}_netclient)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_${id}_netclient)
endforeach()
add_executable(se_netclient_probe net/netclient_probe.cpp)
target_link_libraries(se_netclient_probe PRIVATE ${se_netclients} ge_flags)
target_compile_definitions(se_netclient_probe PRIVATE
                           $<$<TARGET_EXISTS:shooters_edge_q1_netclient>:SE_PROBE_Q1=1>
                           $<$<TARGET_EXISTS:shooters_edge_q2_netclient>:SE_PROBE_Q2=1>
                           $<$<TARGET_EXISTS:shooters_edge_q3_netclient>:SE_PROBE_Q3=1>)
add_test(NAME se_netclient_probe COMMAND se_netclient_probe)

# Its server (server/): the host that runs the classic loop on the run clock with its slots, the
# bots' seam and the input log, and the mod server over it (the builtins, hooks and extension
# fields a multiplayer mod calls, skill: quakec), as a library the labs and the tests link (skill:
# shooter).
file(GLOB SHOOTERS_EDGE_SERVER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/server/*.cpp)
se_module_sources(SHOOTERS_EDGE_SERVER_SOURCES server)
se_drop_unbuilt(SHOOTERS_EDGE_SERVER_SOURCES)
list(REMOVE_ITEM SHOOTERS_EDGE_SERVER_SOURCES ${se_netclient_files})
# The game module tables' rows (server/game_module.hpp, net/net_module.hpp): one for each game
# SE_GAMES builds (every game when it is not set) that has a row in the layer,
# `games/<id>/<layer>/<id>_module.cpp` defining `<id>_<table>`, written into <table>s.cpp at configure time.
# A table whose rows live in another file of the layer names it as a fifth argument (`world_fx`:
# `games/<id>/<layer>/<id>_world_fx.cpp`), so a game with a module row and no such file has no row there.
function(se_module_table layer table type out)
  set(SE_MODULE_EXTERNS "")
  set(SE_MODULE_ROWS "")
  set(row_file module)
  if(ARGC GREATER 4)
    set(row_file ${ARGV4})
  endif()
  foreach(id IN LISTS se_module_ids)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/games/${id}/${layer}/${id}_${row_file}.cpp)
      string(APPEND SE_MODULE_EXTERNS "extern const ${type} ${id}_${table};\n")
      string(APPEND SE_MODULE_ROWS "&${id}_${table}, ")
    endif()
  endforeach()
  # the layer's own folder, or the client's folder by subject (client/module, client/effects)
  file(GLOB se_table_in ${CMAKE_CURRENT_SOURCE_DIR}/${layer}/${table}s.cpp.in
       ${CMAKE_CURRENT_SOURCE_DIR}/${layer}/*/${table}s.cpp.in)
  configure_file(${se_table_in}
                 ${CMAKE_CURRENT_BINARY_DIR}/${table}s.cpp @ONLY)
  set(${out} ${CMAKE_CURRENT_BINARY_DIR}/${table}s.cpp PARENT_SCOPE)
endfunction()
se_module_table(server game_module GameModule se_game_modules_cpp)
list(APPEND SHOOTERS_EDGE_SERVER_SOURCES ${se_game_modules_cpp})
# Our own rules (games/q1/server/rules_*.cpp below) are Quake's deathmatch and campaign: built only in a
# build with Quake, or while SE_GAMES_STRICT is off (M93g); the server's programs answer "no Quake"
# without. They are their own library (and two packages), never the server's sources.
set(se_q1_rules_files "/q1/server/rules_(arena|campaign|common|package_)[^/]*\\.cpp$")
list(FILTER SHOOTERS_EDGE_SERVER_SOURCES EXCLUDE REGEX "${se_q1_rules_files}")
set(se_rules_built ON)
if(SE_GAMES_STRICT AND NOT q1 IN_LIST se_module_ids)
  set(se_rules_built OFF)
endif()
set(se_rules_lib)
if(se_rules_built)
  set(se_rules_lib shooters_edge_rules)
  # Quake's program server (games/q1/server: the programs made from those rules, the server that runs a
  # progs, its builtins) goes wherever the rules go, so a build that leaves Quake's module out but
  # keeps its rules (SE_GAMES_STRICT off) still has it; only Quake's row stays with the module.
  file(GLOB se_q1_program_server CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/*.cpp)
  list(FILTER se_q1_program_server EXCLUDE REGEX "_module\\.cpp$")
  list(FILTER se_q1_program_server EXCLUDE REGEX "${se_q1_rules_files}")
  list(APPEND SHOOTERS_EDGE_SERVER_SOURCES ${se_q1_program_server})
  list(REMOVE_DUPLICATES SHOOTERS_EDGE_SERVER_SOURCES)
endif()
add_library(shooters_edge_server STATIC ${SHOOTERS_EDGE_SERVER_SOURCES})
target_link_libraries(shooters_edge_server PUBLIC shooters_edge_sim ${se_rules_lib} ge_save ge_server
                      ${se_netclients})
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_server)

# Quake's rules in C++ (games/q1/server/rules_*.cpp, M52h): native programs on the mod server
# (quakec/native.hpp), the arena's deathmatch and the campaign, as a library the server links (skills:
# progs, shooter). The shared rules (rules_common_*.cpp) are compiled twice: once for the arena with
# the rest, and once for the campaign (SE_RULES_CAMPAIGN, rules_variant.hpp), each against its own
# declaration.
file(GLOB SHOOTERS_EDGE_RULES_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_arena*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_campaign*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_common*.cpp)
file(GLOB SHOOTERS_EDGE_RULES_COMMON CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_common_*.cpp)
file(GLOB SHOOTERS_EDGE_RULES_ARENA CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_arena_*.cpp)
file(GLOB SHOOTERS_EDGE_RULES_CAMPAIGN CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_campaign_*.cpp)
# The rules evaluate both sides of `&` and `|` on purpose, as the programs they carry did (a call in
# the right side still runs), so Clang's warning that a `&&` was meant is off for them alone.
set_source_files_properties(${SHOOTERS_EDGE_RULES_SOURCES} PROPERTIES COMPILE_OPTIONS
  "$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-bitwise-instead-of-logical>")
if(se_rules_built)
add_library(shooters_edge_rules_campaign OBJECT ${SHOOTERS_EDGE_RULES_COMMON})
target_compile_definitions(shooters_edge_rules_campaign PRIVATE SE_RULES_CAMPAIGN=1)
target_include_directories(shooters_edge_rules_campaign PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_rules_campaign PUBLIC ge_quakec ge_classic)
add_library(shooters_edge_rules STATIC ${SHOOTERS_EDGE_RULES_SOURCES}
                                       $<TARGET_OBJECTS:shooters_edge_rules_campaign>)
target_include_directories(shooters_edge_rules PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_rules PUBLIC ge_quakec ge_classic)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_rules)
# The rules evaluate both sides of every `and` and `or` (a call on the right runs whatever the
# left gave: "asked either way: no short circuit" where it matters), written as `|` and `&` on
# booleans on purpose; Clang's -Wbitwise-instead-of-logical would make each an error under -Werror.
# Set on the sources, so it follows the tree's -Wall (a target option goes before it and is undone).
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set_source_files_properties(${SHOOTERS_EDGE_RULES_SOURCES} PROPERTIES COMPILE_OPTIONS
                                                                        -Wno-bitwise-instead-of-logical)
endif()
endif()  # se_rules_built

# Its bots (bots/): the pilot (bot/brain/pilot.hpp) played on the game's maps, on the nav
# course through the move and on the arena through the server's bot slots, for the tests and the
# `se-pilot` lab (skills: shooter, bots).
# The bots' TABLES (`shooters_edge_bot_tables`): each arsenal, the team's words, the map book and its
# tricks, routes and item rules. No server: `sebot` (bot/) links them alone, and so do the readers
# of recordings (demo rows, said places).
set(SHOOTERS_EDGE_BOT_TABLES ${CMAKE_CURRENT_SOURCE_DIR}/bots/talk.cpp
                             ${CMAKE_CURRENT_SOURCE_DIR}/bots/bot_table.cpp)
# Quake's arsenals and its maps' book (games/q1/bots/q1_arsenal, q1_maps) go wherever its program server
# goes (se_rules_built above), as the tables its bots read; its row of the tables' table
# (games/q1/bots/q1_tables.cpp) only with its module.
if(se_rules_built)
  foreach(name arsenal gap_tricks item_routes rocket_tricks)
    list(APPEND SHOOTERS_EDGE_BOT_TABLES ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/bots/q1_${name}.cpp)
  endforeach()
endif()
se_module_table(bots bot_table BotTable se_bot_tables_cpp tables)
list(APPEND SHOOTERS_EDGE_BOT_TABLES ${se_bot_tables_cpp})
if(q1 IN_LIST se_module_ids)
  list(APPEND SHOOTERS_EDGE_BOT_TABLES ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/bots/q1_tables.cpp)
endif()
# Quake II's and Quake III Arena's arsenals are tables too: the standalone bots read them on those
# games' servers.
if(q2 IN_LIST se_module_ids)
  list(APPEND SHOOTERS_EDGE_BOT_TABLES ${CMAKE_CURRENT_SOURCE_DIR}/games/q2/bots/q2_arsenal.cpp)
endif()
if(q3 IN_LIST se_module_ids)
  list(APPEND SHOOTERS_EDGE_BOT_TABLES ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/bots/q3_arsenal.cpp)
endif()
add_library(shooters_edge_bot_tables STATIC ${SHOOTERS_EDGE_BOT_TABLES})
target_link_libraries(shooters_edge_bot_tables PUBLIC ge_shooterbots ge_classic)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_bot_tables)
file(GLOB SHOOTERS_EDGE_BOTS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bots/*.cpp)
se_module_sources(SHOOTERS_EDGE_BOTS_SOURCES bots)
list(REMOVE_ITEM SHOOTERS_EDGE_BOTS_SOURCES ${SHOOTERS_EDGE_BOT_TABLES})
se_drop_unbuilt(SHOOTERS_EDGE_BOTS_SOURCES)
# Quake's bots' runs (games/q1/bots: the co-op, the fights, the arrival's gear) go wherever its program
# server goes, as that does; only its rows stay with the module.
if(se_rules_built)
  file(GLOB se_q1_bots CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/bots/*.cpp)
  list(FILTER se_q1_bots EXCLUDE REGEX "_(module|tables)\\.cpp$")
  list(APPEND SHOOTERS_EDGE_BOTS_SOURCES ${se_q1_bots})
  list(REMOVE_ITEM SHOOTERS_EDGE_BOTS_SOURCES ${SHOOTERS_EDGE_BOT_TABLES})
  list(REMOVE_DUPLICATES SHOOTERS_EDGE_BOTS_SOURCES)
endif()
se_module_table(bots bot_module BotModule se_bot_modules_cpp)
list(APPEND SHOOTERS_EDGE_BOTS_SOURCES ${se_bot_modules_cpp})
add_library(shooters_edge_bots STATIC ${SHOOTERS_EDGE_BOTS_SOURCES})
target_link_libraries(shooters_edge_bots PUBLIC shooters_edge_server shooters_edge_bot_tables)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_bots)

# The QuakeWorld protocol (games/q1/net/qw_*, and the single-player netgame's games/q1/net/q1_*): the codec, the net channel, the classic server over the
# QC server on engine/net's sockets, the scripted client and the measured trial (skill: net); and
# Quake II's live protocol beside it (games/q2/net/q2_*: its client and server). Only the classic_ and
# q2_ files, the window console's game words (net/game_commands, net/window_words) and JOIN A
# GAME's protocol by game (net/game_browse): net/host_*
# belong to the host's own library.
# The pieces every game's protocol shares (M60l), by name: a client's stage, a
# server's map repositories, the window's weapon prediction, the settings sheet, the match's
# tally, the voice route, the window's join (remote), its ruleset and its `record`
# (remote_rulesets, match_record).
set(SHOOTERS_EDGE_NET_SHARED)
foreach(name client_stage join_game map_repo_host match_record remote remote_commands remote_rulesets serverstatus
             sheet tally remote_macros remote_predict remote_sheet remote_token remote_words tv_pages voice_route
             gen3_voice)
  list(APPEND SHOOTERS_EDGE_NET_SHARED ${CMAKE_CURRENT_SOURCE_DIR}/net/${name}.cpp)
endforeach()
file(GLOB SHOOTERS_EDGE_CLASSIC_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/net/game_commands.cpp ${CMAKE_CURRENT_SOURCE_DIR}/net/window_words.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/net/download_cvars.cpp ${CMAKE_CURRENT_SOURCE_DIR}/net/rules_settings.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/net/live_settings.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/net/server_asks.cpp ${CMAKE_CURRENT_SOURCE_DIR}/net/shared_masters.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/net/game_browse.cpp ${CMAKE_CURRENT_SOURCE_DIR}/net/net_module.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/net/scale_games.cpp
     ${SHOOTERS_EDGE_NET_SHARED})
se_module_sources(SHOOTERS_EDGE_CLASSIC_SOURCES net)
se_drop_unbuilt(SHOOTERS_EDGE_CLASSIC_SOURCES)
list(REMOVE_ITEM SHOOTERS_EDGE_CLASSIC_SOURCES ${se_netclient_files})
se_module_table(net net_module NetModule se_net_modules_cpp)
list(APPEND SHOOTERS_EDGE_CLASSIC_SOURCES ${se_net_modules_cpp})
add_library(shooters_edge_classic STATIC ${SHOOTERS_EDGE_CLASSIC_SOURCES})
target_link_libraries(shooters_edge_classic PUBLIC shooters_edge_server shooters_edge_client ge_net ge_play
                      ge_forward ge_tv)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_classic)

# The headless dedicated server (server/bin/), named `sesv` on disk, at the build's root
# (build/<preset>/sesv): the engine's dedicated process (engine/server) over the game's playable
# ServerGame (games/q1/net/qw_game.hpp: the mod's deathmatch on the classic protocol), or with
# `+set fs_basegame q2` the same core over Quake II's rules on its own protocol (games/q2/net/q2_game.hpp), so an
# existing client of Quake II joins it. `--help` lists its flags.
ge_add_server(shooters_edge_dedicated OUTPUT_NAME sesv SOURCES server/bin/main.cpp
              LINK shooters_edge_classic ge_gamecli)  # gamecli: the player's own folder (prefs_dir)

# The hub (hub/), named `sehub` on disk at the build's root: the engine's hub
# (engine/hub, docs/hub.md) with the game's modes and words. `--help` lists its flags.
# The classic protocol's library gives it the classic status query (games/q1/net/qw_browse,
# games/shooters_edge/classic/protocol/info) and the match a Play page's map is started on to name its files
# (client/content/play_content.hpp); the client's demo reader names a demo's (client/demos/demo_content.hpp).
# The match cards' game half (hub/cards.cpp, docs/hub.md § Match cards): the game a record's match
# is of, its content under the hub's --content, the board's look (the packs' glyph sheet), the
# still's camera. No GPU; the stills themselves are drawn by `shooters_edge_hub_gpu` (below).
add_library(shooters_edge_hub STATIC hub/cards.cpp hub/enhancer.cpp hub/films.cpp hub/fine.cpp hub/finer.cpp
                                     hub/installs.cpp hub/looks.cpp hub/map_fetch.cpp
                                     hub/plays.cpp hub/relay_names.cpp hub/settings.cpp
                                     hub/watch.cpp)
target_link_libraries(shooters_edge_hub PUBLIC shooters_edge_client ge_hub ge_shooter ge_gamecli
                                               ge_play shooters_edge_switches)
target_include_directories(shooters_edge_hub PUBLIC ${PROJECT_SOURCE_DIR}/games)
# A version of a map is told by QuakeWorld's checksum (hub/map_fetch.cpp).
target_compile_definitions(shooters_edge_hub PRIVATE
                           $<$<TARGET_EXISTS:shooters_edge_q1_netclient>:SE_HUB_Q1=1>)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_hub)
# It links the stills' library when that is built (it carries shooters_edge_hub), else the card
# library alone: one of them, so no static library is named twice on the link line.
ge_add_hub(shooters_edge_hub_bin OUTPUT_NAME sehub SOURCES hub/main.cpp
           LINK shooters_edge_classic
                $<IF:$<TARGET_EXISTS:shooters_edge_hub_gpu>,shooters_edge_hub_gpu,shooters_edge_hub>
                ge_gamecli)
target_include_directories(shooters_edge_hub_bin PRIVATE ${PROJECT_SOURCE_DIR}/games)

if(GE_WEB)  # a web build makes the viewers alone: no host tool is part of `all`
  set_target_properties(shooters_edge_dedicated shooters_edge_hub_bin PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# The hops, headless (net/hops_main.cpp, one source built three times), at the build's root: our
# forward (`sefwd`), proxies (`seproxy`) or TV node (`setv`) as a process of its own, for any
# classic client. `SE_HOP` picks which; `--help` lists each one's flags.
foreach(hop sefwd:1 seproxy:2 setv:3)
  string(REPLACE ":" ";" hop "${hop}")
  list(GET hop 0 hop_name)
  list(GET hop 1 hop_id)
  add_executable(shooters_edge_${hop_name} net/hops_main.cpp)
  target_link_libraries(shooters_edge_${hop_name} PRIVATE shooters_edge_classic ge_proxy ge_webtransport
                        ge_gamecli ge_flags)
  target_compile_definitions(shooters_edge_${hop_name} PRIVATE SE_HOP=${hop_id})
  set_target_properties(shooters_edge_${hop_name} PROPERTIES OUTPUT_NAME ${hop_name}
                        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
  if(GE_WEB)  # a web build makes the viewers alone: no host tool is part of `all`
    set_target_properties(shooters_edge_${hop_name} PROPERTIES EXCLUDE_FROM_ALL TRUE)
  endif()
endforeach()

# Its HUD (hud/): the player's status snapshot, the HUD's pictures (the free set painted in code),
# and the three looks over the engine's HUD layout with their hud_ cvars. No GPU: the CPU raster
# draws it in the `se-hud` lab and the tests (skill: ui). Headers are spelled
# "shooters_edge/hud/<file>.hpp".
file(GLOB SHOOTERS_EDGE_HUD_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/hud/*.cpp)
se_module_sources(SHOOTERS_EDGE_HUD_SOURCES hud)
se_drop_unbuilt(SHOOTERS_EDGE_HUD_SOURCES)
add_library(shooters_edge_hud STATIC ${SHOOTERS_EDGE_HUD_SOURCES})
target_include_directories(shooters_edge_hud PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_hud PUBLIC ge_hud ge_console ge_assets ge_vfs ge_shooter ge_classic)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_hud)

# Its held weapons (view/): the free set's mounts, kicks and flashes, the hand that switches and
# fires them, and the player's view-model cvars, over engine/viewmodel, and the colour laid over the
# whole view (screen_blend.hpp). No GPU: the `se-viewmodel`
# lab draws them on the CPU's stage (skills: render, shooter). Headers are spelled
# "shooters_edge/view/<file>.hpp".
file(GLOB SHOOTERS_EDGE_VIEW_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/view/*.cpp)
add_library(shooters_edge_view STATIC ${SHOOTERS_EDGE_VIEW_SOURCES})
target_include_directories(shooters_edge_view PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_view PUBLIC ge_viewmodel ge_console ge_assets)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_view)

# Its main menu (menu/): the classic pages wired to the console's cvars and commands, the rows the
# game cannot do yet dimmed, drawn in the engine's menu view or in the classic pack's own pictures,
# with classic-enhance's menu under OPTIONS. No GPU: the `se-menu` lab and the tests draw it on the
# CPU (skill: ui). Headers are spelled "shooters_edge/menu/<file>.hpp".
file(GLOB SHOOTERS_EDGE_MENU_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/menu/*.cpp
                                                         ${CMAKE_CURRENT_SOURCE_DIR}/menu/modern/*.cpp)
se_module_sources(SHOOTERS_EDGE_MENU_SOURCES menu)
se_drop_unbuilt(SHOOTERS_EDGE_MENU_SOURCES)
add_library(shooters_edge_menu STATIC ${SHOOTERS_EDGE_MENU_SOURCES})
target_include_directories(shooters_edge_menu PUBLIC ${PROJECT_SOURCE_DIR}/games)
target_link_libraries(shooters_edge_menu PUBLIC ge_ui ge_console ge_vfs ge_net ge_server ge_forward ge_serverlist shooters_edge_switches
                                            ge_classic ge_morph ge_overview
                                            ge_assets ge_play ge_texgen shooters_edge_hud)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_menu)

# Its app half (app/): the picture's game side over the engine's passes and the brush world's
# renderer: the effects (trails, bursts, dynamic lights) and the looks. It
# needs the GPU; the game's GPU labs link it. Headers are spelled "shooters_edge/app/<file>.hpp".
if(TARGET ge_bsp_app)
  file(GLOB SHOOTERS_EDGE_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
  add_library(shooters_edge_app STATIC ${SHOOTERS_EDGE_APP_SOURCES})
  target_include_directories(shooters_edge_app PUBLIC ${PROJECT_SOURCE_DIR}/games)
  target_link_libraries(shooters_edge_app PUBLIC ge_render ge_bsp_app ge_classic_app ge_shooter_app
                                                shooters_edge_view
                                                shooters_edge_switches ge_console ge_morph ge_assets)
  if(TARGET shooters_edge_enhance_app)
    target_link_libraries(shooters_edge_app PUBLIC shooters_edge_enhance_app)
  endif()
  set_property(GLOBAL APPEND PROPERTY GE_GAME_APPS shooters_edge_app)
endif()

include(${PROJECT_SOURCE_DIR}/cmake/Mods.cmake)
# The headers a mod for this game compiles against, installed in the engine's mod SDK
# (cmake/Packaging.cmake, docs/mods.md § The SDK) at their paths under the tree.
set_property(GLOBAL APPEND PROPERTY GE_MOD_SDK_FILES games/shooters_edge/sim/mod_api.hpp
                                                     games/shooters_edge/sim/rules_api.hpp)
ge_add_mod(shooters_edge_mod_rocket_bounce NAME rocket-bounce VERSION 1.0.0 GAME shooters_edge
  GAME_API 1 SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mods/rocket_bounce/rocket_bounce.cpp
  INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/games WASM)
ge_add_mod(shooters_edge_mod_vampire NAME vampire VERSION 1.0.0 GAME shooters_edge
  GAME_API 1 SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mods/vampire/vampire.cpp
  INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/games WASM)
# The game's own rules as rules packages (sim/rules_api.hpp): the same sources as the built-in
# copy above, each package the program its server loads in place of that copy.
if(se_rules_built)
ge_add_mod(shooters_edge_rules_arena NAME arena VERSION 1.0.0 GAME shooters_edge_rules GAME_API 1
  SOURCES ${SHOOTERS_EDGE_RULES_ARENA} ${SHOOTERS_EDGE_RULES_COMMON}
          ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_package_arena.cpp
  INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/games ${PROJECT_SOURCE_DIR}/genres ${PROJECT_SOURCE_DIR}/kits)
ge_add_mod(shooters_edge_rules_campaign_package NAME campaign VERSION 1.0.0
  GAME shooters_edge_rules GAME_API 1
  SOURCES ${SHOOTERS_EDGE_RULES_CAMPAIGN} ${SHOOTERS_EDGE_RULES_COMMON}
          ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/server/rules_package_campaign.cpp
  INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/games ${PROJECT_SOURCE_DIR}/genres ${PROJECT_SOURCE_DIR}/kits)
target_compile_definitions(shooters_edge_rules_campaign_package PRIVATE SE_RULES_CAMPAIGN=1)
# The packages read the built games' defs as the built-in copy does: ge_classic's SE_BUILT_<ID>.
foreach(package shooters_edge_rules_arena shooters_edge_rules_campaign_package)
  target_compile_definitions(${package}
    PRIVATE $<TARGET_PROPERTY:ge_classic,INTERFACE_COMPILE_DEFINITIONS>)
endforeach()
endif()  # se_rules_built

# Its client (client/, a folder a subject): the listen server and its local player (listen.hpp), the search path over
# a game folder's packs (files.hpp), the player's keys and mouse (controls.hpp) and what he sees of
# the server (view.hpp): a library with no GPU, which the tests drive headless.
# Then the `shooters_edge` window (client/window/main.cpp, the world drawn by client/world/world_draw.cpp) when
# the GPU and the platform are built. Headers are spelled "shooters_edge/client/<subject>/<file>.hpp".
file(GLOB SHOOTERS_EDGE_CLIENT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/client/*/*.cpp)
se_module_sources(SHOOTERS_EDGE_CLIENT_SOURCES client)
se_drop_unbuilt(SHOOTERS_EDGE_CLIENT_SOURCES)
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX
     "/client/([a-z]+/)?(main|main_watch|main_frame|main_setup|main_calls|main_controls|world_draw_lens|world_draw_grade|main_movie|movie_reel|movie_footage|movie_page|film_player|movie_hand|main_menu|main_asks|main_own|crash_note|window_cvars|window_frame_gen|install_ask|world_draw|world_held|world_held_classic|world_draw_read|world_debug_views|world_draw_build|world_draw_fog|world_draw_strikes|world_draw_casings|world_draw_shades|world_draw_strands|world_draw_orbs|world_draw_warm|world_draw_creatures|world_draw_light|world_extras|world_extras_acid|world_extras_mirror|world_extras_steps|acid_strikes|world_fx|world_fx_flights|world_fx_effects|world_fx_fire|world_fx_lights|world_fx_module|hook_cable|held_hook|world_fx_book|world_fx_blood|q2_world_fx_hits|q3_things|q3_things_lights|q3_things_lists|q3_things_meshes|q3_worn_things|q3_worn_effects|q3_burning_rocket|speck_size|q3_own_items|q3_worn_figure|q3_team_bases|q3_team_arena_looks|q3_effect_meshes|q3_effect_meshes_kept|q3_fallen|q3_effect_meshes_shapes|q3_marks|q3_model_meshes|world_fx_scene|world_fx_screen|world_fx_shells|world_fx_shot|world_fx_room|world_fx_portals|world_fx_strikes|world_fx_trails|world_fx_orbs|world_fx_creatures|world_fx_corpses|world_fx_wounds|world_lasers|world_materials|world_tele_view|world_films|world_models|world_models_items|world_models_read|world_models_enhanced|world_models_place|fallen[a-z_]*|own_skeleton|own_held|death_view|burning|demo_video|demo_video_main|demo_pictures_main|main_videos|main_discord|main_join|title|map_load|world_living|behind_sky|figures_living|things_living|figure_boxes)\.cpp$")
# Every module's client files that need the GPU, by their names: `games/<id>/client/<id>_world_fx.cpp`
# and `games/<id>/client/gpu_<anything>.cpp` go into shooters_edge_client_gpu (below), never in here.
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/[a-z0-9]+/client/([a-z0-9]+_world_fx|gpu_[^/]*)\\.cpp$")
# The rest of the GPU's own, a line each, so two branches that add a file do not meet on one line.
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?(reload_watch|hung_lamps|own_thing_maps)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?talking_(face|draw)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?(moved_face|q3_moved)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?passing_flames\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?signs_(place|art)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?tv_waiting_screen\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?page_look\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?still_scene\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?map_still_draw\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?world_draw_(glass|powers)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?(window_stream|stream_picture|main_stream|main_data)\\.cpp$")
list(FILTER SHOOTERS_EDGE_CLIENT_SOURCES EXCLUDE REGEX "/client/([a-z]+/)?(lent_hand|world_fx_lent|pickup_watch|q3_lent_scene|q3_lent_things)\\.cpp$")
list(REMOVE_ITEM SHOOTERS_EDGE_CLIENT_SOURCES ${se_netclient_files})
se_module_table(client client_module ClientModule se_client_modules_cpp)
list(APPEND SHOOTERS_EDGE_CLIENT_SOURCES ${se_client_modules_cpp})
add_library(shooters_edge_client STATIC ${SHOOTERS_EDGE_CLIENT_SOURCES})
target_link_libraries(shooters_edge_client PUBLIC shooters_edge_server shooters_edge_bots shooters_edge_hud
                                                  shooters_edge_view shooters_edge_sound ge_vfs
                                                  ge_bsp ge_camera ge_input ge_audio ge_net
                                                  ge_ui ge_replay ge_morph shooters_edge_menu
                                                  shooters_edge_switches ge_tv ge_services)
# The client's game modules point at faces the protocol's library holds (Quake II's replay face,
# kQ2Replay in games/q2/net/q2_tv.cpp), and that library links the client: the two are a cycle, said
# here so CMake repeats them on the link line, as a one-pass linker (GNU ld) needs.
target_link_libraries(shooters_edge_client PUBLIC shooters_edge_classic)
# The client reads recordings and sends voice through the clients' shared base (demo streams,
# the voice sender), which a build with no classic protocol module would otherwise never link.
target_link_libraries(shooters_edge_client PUBLIC shooters_edge_netbase)
set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_client)
# The QuakeWorld bundle's configs, the pack `cfg_nquake` lays under the player's settings
# (games/q1/client/nquake.hpp; games/q1/client/nq/README.md says which files and their licence).
foreach(pair IN ITEMS autoexec:autoexec.cfg default:settings.cfg config:configs/config.cfg
             preset:configs/preset.cfg)
  if(NOT q1 IN_LIST se_module_dirs)
    break()
  endif()
  string(REPLACE ":" ";" pair "${pair}")
  list(GET pair 0 sym)
  list(GET pair 1 file)
  ge_embed_binary(shooters_edge_client se_nq_${sym} ${CMAKE_CURRENT_SOURCE_DIR}/games/q1/client/nq/${file})
endforeach()
# The world's frame (client/world/world_draw.cpp), the modern look's water, liquids and flames
# behind the classic-enhance switches (client/world/world_extras.cpp), the effects fed to it
# (client/effects/world_fx.cpp), the models standing in it (client/world/world_models.cpp, the packs' own) and
# a demo turned into a video (client/demos/demo_video.cpp, through engine/capture), the title's night
# (client/window/title.cpp) and a map loaded behind the window (client/content/map_load.cpp) are a library of their
# own with the GPU, which the window and the game's GPU lab (`se-client`,
# labs/gpu_se_client_lab.cpp) link.
# The live map (livemap/, docs/goals/M62.md): a match watched from above on TV and in recordings,
# drawn on the CPU into the 2D layer (the map's floors, the models as figures); it reads the brush
# world's scene, so it builds with the GPU. Headers are spelled "shooters_edge/livemap/<file>.hpp".
if(TARGET ge_bsp_app)
  file(GLOB SHOOTERS_EDGE_LIVEMAP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/livemap/*.cpp)
  add_library(shooters_edge_livemap STATIC ${SHOOTERS_EDGE_LIVEMAP_SOURCES})
  target_link_libraries(shooters_edge_livemap PUBLIC shooters_edge_client ge_bsp_app ge_morph
                                                    ge_assets ge_ui ge_console)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_APPS shooters_edge_livemap)
endif()
# The GPU client's own files, listed with or without the GPU: a test that includes one of their
# headers links shooters_edge_client_gpu and is built only when it is (tests/CMakeLists.txt reads
# GE_CLIENT_GPU_SOURCES), so a build without the GPU never compiles a header that reaches Dawn.
set(se_client_gpu_files client/world/world_draw.cpp client/world/world_draw_read.cpp
      client/world/world_debug_views.cpp
      client/held/world_held.cpp client/held/world_held_classic.cpp client/held/own_held.cpp
      client/world/world_draw_build.cpp client/world/world_living.cpp
      client/figures/figures_living.cpp
      client/world/world_draw_fog.cpp
      client/world/world_draw_strikes.cpp
      client/world/world_draw_casings.cpp client/world/world_draw_lens.cpp client/world/world_draw_grade.cpp client/world/world_draw_strands.cpp client/world/world_draw_orbs.cpp
      client/world/world_draw_warm.cpp
      client/world/world_draw_creatures.cpp client/world/world_draw_shades.cpp client/figures/things_living.cpp
      client/world/world_draw_light.cpp client/world/behind_sky.cpp
      client/world/world_draw_glass.cpp client/world/world_draw_powers.cpp
      client/world/world_extras.cpp client/world/world_extras_acid.cpp client/world/world_extras_mirror.cpp
      client/world/world_extras_steps.cpp
      client/effects/acid_strikes.cpp
      client/window/window_frame_gen.cpp client/world/reload_watch.cpp
      client/window/window_stream.cpp client/window/stream_picture.cpp
      client/world/hung_lamps.cpp
      client/world/passing_flames.cpp
      client/tv/still_scene.cpp client/tv/tv_waiting_screen.cpp
      client/window/page_look.cpp
      client/effects/world_fx.cpp client/effects/world_fx_flights.cpp client/effects/world_fx_effects.cpp
      client/effects/world_fx_fire.cpp
      client/effects/world_fx_lights.cpp client/effects/world_fx_module.cpp client/effects/world_fx_book.cpp
      client/effects/world_fx_blood.cpp client/effects/hook_cable.cpp client/held/held_hook.cpp
      client/effects/world_fx_lent.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q2/client/q2_world_fx_hits.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_team_bases.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_team_arena_looks.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_things.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_things_lights.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_things_lists.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_lent_scene.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_lent_things.cpp
      client/held/lent_hand.cpp
      client/held/pickup_watch.cpp client/window/freeze_watch.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_things_meshes.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_worn_things.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_worn_effects.cpp
      client/effects/speck_size.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_burning_rocket.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_own_items.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_worn_figure.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_effect_meshes.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_effect_meshes_kept.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_fallen.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_effect_meshes_shapes.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_marks.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_model_meshes.cpp
      client/effects/world_fx_scene.cpp client/effects/world_fx_screen.cpp client/effects/world_fx_shells.cpp
      client/effects/world_fx_corpses.cpp
      client/hud/signs_place.cpp client/hud/signs_art.cpp
      client/effects/world_fx_wounds.cpp
      client/effects/world_fx_shot.cpp client/effects/world_fx_room.cpp
      client/effects/world_fx_portals.cpp
      client/effects/world_fx_strikes.cpp client/effects/world_fx_trails.cpp client/effects/world_fx_orbs.cpp
      client/effects/world_fx_creatures.cpp client/world/world_lasers.cpp client/world/world_materials.cpp
      client/world/world_films.cpp client/world/world_tele_view.cpp
      client/world/world_models.cpp client/world/world_models_items.cpp client/world/world_models_read.cpp
      client/world/world_models_enhanced.cpp client/world/own_maps_job.cpp client/world/own_thing_maps.cpp
      client/world/world_models_place.cpp client/figures/figure_boxes.cpp
      client/figures/fallen.cpp client/figures/fallen_blows.cpp client/figures/fallen_draw.cpp client/figures/fallen_shape.cpp
      client/figures/fallen_meshes.cpp
      client/figures/talking_draw.cpp client/figures/talking_face.cpp
      client/figures/moved_face.cpp ${CMAKE_CURRENT_SOURCE_DIR}/games/q3/client/q3_moved.cpp
      client/figures/fallen_figures.cpp client/figures/fallen_makeup.cpp client/figures/own_skeleton.cpp
      client/effects/burning.cpp
      client/view/death_view.cpp
      client/movie/movie_reel.cpp client/movie/movie_footage.cpp client/movie/movie_hand.cpp
      client/movie/movie_page.cpp client/movie/film_player.cpp
      client/demos/demo_video.cpp client/demos/demo_video_main.cpp client/demos/demo_pictures_main.cpp client/window/title.cpp client/content/map_load.cpp
      client/content/map_still_draw.cpp)
# A module's own, by the naming rule above.
file(GLOB se_module_gpu_files CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/*/client/*_world_fx.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/games/*/client/gpu_*.cpp)
list(APPEND se_client_gpu_files ${se_module_gpu_files})
foreach(file IN LISTS se_client_gpu_files)
  get_filename_component(file ${file} ABSOLUTE)
  set_property(GLOBAL APPEND PROPERTY GE_CLIENT_GPU_SOURCES ${file})
endforeach()
if(GE_GPU AND TARGET ge_bsp_app)
  se_module_table(client fx_module FxModule se_fx_modules_cpp world_fx)
  set(se_client_gpu_sources ${se_fx_modules_cpp} ${se_client_gpu_files})
  se_drop_unbuilt(se_client_gpu_sources)
  add_library(shooters_edge_client_gpu STATIC ${se_client_gpu_sources})
  target_link_libraries(shooters_edge_client_gpu PUBLIC shooters_edge_client shooters_edge_app
                                                        shooters_edge_livemap
                                                        ge_bsp_app shooters_edge_switches ge_render
                                                        ge_ui ge_morph ge_play ge_detail
                                                        ge_ragdoll ge_gen3_app ge_broadcast ge_movie)
  ge_embed_wgsl(shooters_edge_client_gpu client/window/stream_picture.wgsl
                client/movie/movie_page.wgsl)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_APPS shooters_edge_client_gpu)
endif()
# The maps' stills under the hub's match cards (hub/still.cpp): each map drawn from its intermission
# view by the world draw above in the classic look, keyed by the map and by the stamp of the code
# that draws it (cmake/SourceStamp.cmake), so a new renderer draws them again. `sehub` draws them
# when this is built (SE_HUB_STILLS); without the GPU its cards show each map's hue.
if(TARGET shooters_edge_client_gpu)
  add_library(shooters_edge_hub_gpu STATIC hub/setting_pictures.cpp hub/still.cpp)
  target_link_libraries(shooters_edge_hub_gpu PUBLIC shooters_edge_hub shooters_edge_client_gpu)
  ge_source_stamp(shooters_edge_hub_gpu still_code_stamp CONSTANT kStillCodeStamp SHADERS
                  DIRS games/shooters_edge/hub games/shooters_edge/client games/shooters_edge/app
                       kits/bsp games/shooters_edge/classic/app engine/render engine/gpu)
  set_property(GLOBAL APPEND PROPERTY GE_GAME_APPS shooters_edge_hub_gpu)
  target_compile_definitions(shooters_edge_hub_bin PRIVATE SE_HUB_STILLS=1)
endif()
# The web viewer (web/viewer.cpp, docs/hub.md § Watching in a browser): the world drawn on the hub
# page's canvas, a demo played from the hub's archive; `shooters_edge_viewer.js` and `.wasm` in
# the web build's `shooters_edge_viewer/`, the folder a hub's --viewer=<dir> serves. Beside it the
# player (`shooters_edge_play`, docs/hub.md § Playing in a browser): the same viewer that also
# plays a match on the page against bots (web/play.cpp, its server Quake's), kept apart
# so a page that only watches downloads no server. A game whose broadcast needs a reader its
# network row hands over puts the hand-over in its own `<id>/web/*.cpp`, compiled into both.
if(TARGET shooters_edge_client_gpu)
  set(se_web_sources "")
  se_module_sources(se_web_sources web)
  ge_add_web_viewer(shooters_edge SOURCES web/viewer.cpp web/film.cpp web/finer_look.cpp web/page_panel.cpp web/preview.cpp ${se_web_sources}
                    LIBS shooters_edge_client_gpu shooters_edge_classic ge_tv)
  ge_add_web_viewer(shooters_edge NAME shooters_edge_play SOURCES web/viewer.cpp web/film.cpp web/finer_look.cpp web/page_panel.cpp web/preview.cpp web/play.cpp web/own_level.cpp
                            web/join.cpp ${se_web_sources}
                    LIBS shooters_edge_client_gpu shooters_edge_classic ge_tv bot_page bot_games
                    DEFINES SE_WEB_PLAY=1)
endif()
if(GE_PLATFORM AND GE_GPU AND TARGET ge_bsp_app)
  # The window, `se` on disk at the build's root (build/<preset>/se) beside `sesv` and the hops;
  # the target keeps the game's name, so `make run:shooters_edge` builds it.
  add_executable(shooters_edge client/window/main.cpp client/window/main_watch.cpp client/window/main_frame.cpp client/window/main_setup.cpp client/window/main_calls.cpp client/window/main_controls.cpp client/window/main_menu.cpp client/window/main_asks.cpp client/window/main_videos.cpp client/window/main_movie.cpp client/window/main_discord.cpp client/window/main_join.cpp client/window/main_stream.cpp client/window/main_data.cpp client/window/main_own.cpp client/window/crash_note.cpp
                 client/window/window_cvars.cpp
                 client/content/install_ask.cpp)
  set_target_properties(shooters_edge PROPERTIES OUTPUT_NAME se
                        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
  target_link_libraries(shooters_edge PRIVATE shooters_edge_client_gpu shooters_edge_classic
                                              shooters_edge_menu
                                              ge_platform ge_hud ge_console ge_build_info)
  # The held weapons' models and the game's own content (its sounds for the built-in arena)
  # where the tree is, for a game run from somewhere else (-models wins).
  target_compile_definitions(shooters_edge
                             PRIVATE SE_MODELS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/content/models/view"
                                     SE_CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/content")
  # The window starts `sesv` beside itself for a game whose matches are its own server's
  # (Quake III Arena's `map`, `hostdedicated`, single player), so building the window builds the
  # server too: `make quake3` and `make run:shooters_edge` never run a window against an older
  # server than itself (one that answers the window's newer words as unknown commands).
  if(TARGET shooters_edge_dedicated)
    add_dependencies(shooters_edge shooters_edge_dedicated)
  endif()
endif()

# Its player CLI (cli/): the engine's game CLI (engine/cli/game, docs/gamecli.md) over the game's
# Spec, classic enhance's and the brush maps' groups and the game's own rows, as a library the tests link and the
# `secli` executable at the build's root beside the window and the dedicated server
# (skills: agent-interface, shooter).
if(TARGET ge_gamecli)
  # `bots train` reads recordings through Quake's server game: without Quake, no such command.
  if(q1 IN_LIST se_module_dirs)
    set(se_bots_train cli/bots_train.cpp cli/bots_refine.cpp)
  else()
    set(se_bots_train cli/bots_train_none.cpp)
  endif()
  add_library(shooters_edge_gamecli STATIC cli/spec.cpp cli/files.cpp cli/games.cpp cli/scale.cpp
                                           cli/host_templates.cpp
                                           cli/controls_ways.cpp cli/side_settings.cpp
                                           cli/mod_run.cpp cli/map_pack.cpp cli/no_boxes.cpp
                                           cli/demo_formats.cpp cli/hotspots.cpp cli/spec_demos.cpp
                                           ${se_bots_train} cli/bots_keys.cpp
                                           cli/archive_source.cpp cli/demo_finder.cpp
                                           cli/demo_to_video.cpp cli/demo_views.cpp)
  target_link_libraries(shooters_edge_gamecli PUBLIC ge_gamecli ge_bsp_cli ge_quakec_cli shooters_edge_hub
                                                     shooters_edge_classic shooters_edge_sim)
  # The game's own topics of a player's agent skill (docs/gamecli.md § The player's skill): a file
  # each under cli/skills/<topic>/, which nothing lists.
  ge_embed_topics(shooters_edge_gamecli shooters_edge_topics
                  ${CMAKE_CURRENT_SOURCE_DIR}/cli/skills/*/*.md)
  # `host new`'s templates (cli/host_templates.hpp): each game built in keeps its own in
  # games/<id>/templates/, which nothing lists.
  list(TRANSFORM se_module_dirs PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/games/
       OUTPUT_VARIABLE se_template_globs)
  list(TRANSFORM se_template_globs APPEND /templates/*.template)
  ge_embed_topics(shooters_edge_gamecli shooters_edge_templates ${se_template_globs})
  # `hotspots` draws its pictures over the live map's plate where that is built (cli/hotspots.hpp).
  if(TARGET shooters_edge_livemap)
    target_link_libraries(shooters_edge_gamecli PUBLIC shooters_edge_livemap ge_lab)
    target_compile_definitions(shooters_edge_gamecli PRIVATE SE_HOT_MAP=1)
  else()
    target_compile_definitions(shooters_edge_gamecli PRIVATE SE_HOT_MAP=0)
  endif()
  if(TARGET shooters_edge_enhance_cli)
    target_link_libraries(shooters_edge_gamecli PUBLIC shooters_edge_enhance_cli)
  endif()
  set_property(GLOBAL APPEND PROPERTY GE_GAME_TARGETS shooters_edge_gamecli)
  ge_add_game_cli(shooters_edge_cli OUTPUT_NAME secli SOURCES cli/main.cpp
                  LINK shooters_edge_gamecli)
endif()
