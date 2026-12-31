# Every tests/<topic>_test.cpp is its own CTest case, run from its module's executable
# (tests_<group>, ge_test_group below). New test file = new topic; nothing to register by hand.
file(GLOB GE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp)
ge_without_off_modules(GE_TEST_SOURCES)  # a module left out takes its tests with it
# A test links the libraries its includes reach (cmake/TestLinks.cmake) among the engine's exported
# modules (cmake/Modules.cmake), the plugins and the games' libraries, so a test needs no wiring,
# a test of one game never waits for another game's library, and a change to one library relinks
# only the tests that use it. A library a test uses through none of its headers is named in the
# test: `// test-links: <target>`.
get_property(GE_PLUGIN_TARGETS GLOBAL PROPERTY GE_PLUGIN_TARGETS)
get_property(GE_GAME_TARGETS GLOBAL PROPERTY GE_GAME_TARGETS)
# tests/cli_*_test.cpp need GE_CLI and link ge_cli (the ge command line).
# tests/gpu_*_test.cpp need GE_GPU and link ge_gpu (tests/render_*_test.cpp link ge_render);
# tests/platform_*_test.cpp need GE_PLATFORM and GE_GPU (a window is only worth opening to present to). Either kind exits 77 (CTest's
# SKIP) when the machine cannot run it (no adapter, no display), except where the environment
# sets GE_GPU_REQUIRE=1 (CI's Linux x64 rows, with lavapipe and a virtual display): there a
# skip is a failure.
# A test that includes a plugin's presentation half ("<plugin>/app/...") is built only when that
# half is (cmake/Genres.cmake: mountain's needs the GPU); one that includes a game's
# ("<game>/app/...") links the game's `<game>_app` and is built only when that is.
# The runner every test executable shares, compiled once (and linted once) rather than per test.
add_library(ge_test_main OBJECT main.cpp)
target_link_libraries(ge_test_main PRIVATE ge_core)
target_compile_definitions(ge_test_main PRIVATE GE_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
  GE_TEST_CACHE_DIR="${PROJECT_BINARY_DIR}/test-cache")
# The mods the tests load (cmake/Mods.cmake, docs/mods.md): the game's sample mod (its CMake) and
# a fixture built against a mod ABI this engine does not speak, which the loader must refuse with
# a message naming the version. A test named *mod_* or *rules_package* depends on them (and on the
# game's rules packages) and finds their packages under GE_MOD_DIR.
include(${PROJECT_SOURCE_DIR}/cmake/Mods.cmake)
include(${PROJECT_SOURCE_DIR}/cmake/TestLinks.cmake)
# What each test was given, one line a test: build/<preset>/test-links.txt; the executable that
# holds it: build/<preset>/test-groups.txt ("<topic>_test tests_<group>").
file(WRITE ${PROJECT_BINARY_DIR}/test-links.txt "")
file(WRITE ${PROJECT_BINARY_DIR}/test-groups.txt "")
set(GE_TEST_GROUPS)
set(GE_TEST_GROUP_MODS)
set(GE_TEST_GROUP_NATIVE)
# The executable a test file joins: its module, the name's first word (core_math_test: core), with
# Shooter's Edge's and Fall Line's tests by their part (shooters_edge_q3_*: shooters_edge_q3; the
# rest shooters_edge; fall_line). The test that links a mod in ahead of time has its own.
function(ge_test_group out name)
  if(name STREQUAL "mod_linked_test")
    set(${out} mod_linked PARENT_SCOPE)
  elseif(name MATCHES "^shooters_edge_(q1|q2|q3|qw)_")
    set(${out} shooters_edge_${CMAKE_MATCH_1} PARENT_SCOPE)
  elseif(name MATCHES "^shooters_edge_")
    set(${out} shooters_edge PARENT_SCOPE)
  elseif(name MATCHES "^fall_line_")
    set(${out} fall_line PARENT_SCOPE)
  else()
    string(REGEX REPLACE "_.*" "" first "${name}")
    set(${out} ${first} PARENT_SCOPE)
  endif()
endfunction()
ge_add_mod(ge_test_mod_abi_two NAME abi-two VERSION 1.0.0 GAME shooters_edge GAME_API 1
  SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mod_abi_two_fixture.cpp
  INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/games)
get_property(GE_MOD_TARGETS GLOBAL PROPERTY GE_MOD_TARGETS)
# A game library of Quake II's interface, our own (shooters_edge_q2_native_fixture_game.cpp), built where
# a mod's would be (<root>/<mod>/game.<suffix>) for the native host's test.
add_library(ge_test_q2_native_game MODULE shooters_edge_q2_native_fixture_game.cpp)
target_include_directories(ge_test_q2_native_game PRIVATE ${PROJECT_SOURCE_DIR}/games)
if(APPLE)
  set(ge_native_suffix .dylib)
elseif(WIN32)
  set(ge_native_suffix .dll)
else()
  set(ge_native_suffix .so)
endif()
set_target_properties(ge_test_q2_native_game PROPERTIES PREFIX "" OUTPUT_NAME game
  SUFFIX ${ge_native_suffix} LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixturemod
  RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixturemod
  ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixturemod)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER ${config} upper)
  set_target_properties(ge_test_q2_native_game PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixturemod
    RUNTIME_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixturemod
    ARCHIVE_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixturemod)
endforeach()
# The same game on the newer interface (version 3302), in its own mod folder. Both are named
# `game`, so each keeps its import library (MSVC's game.lib and game.exp) in its own folder too:
# side by side in one, the two links wrote over each other's.
add_library(ge_test_q2_native_game_new MODULE shooters_edge_q2_native_fixture_game.cpp)
target_include_directories(ge_test_q2_native_game_new PRIVATE ${PROJECT_SOURCE_DIR}/games)
target_compile_definitions(ge_test_q2_native_game_new PRIVATE FIXTURE_NEW_INTERFACE=1)
set_target_properties(ge_test_q2_native_game_new PROPERTIES PREFIX "" OUTPUT_NAME game
  SUFFIX ${ge_native_suffix} LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixture3302
  RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixture3302
  ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/q2_native/fixture3302)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER ${config} upper)
  set_target_properties(ge_test_q2_native_game_new PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixture3302
    RUNTIME_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixture3302
    ARCHIVE_OUTPUT_DIRECTORY_${upper} ${PROJECT_BINARY_DIR}/q2_native/fixture3302)
endforeach()
foreach(src ${GE_TEST_SOURCES})
  get_filename_component(name ${src} NAME_WE)
  set(extra)
  set(cli)
  if(name MATCHES "^gpu_")
    if(NOT GE_GPU)
      continue()
    endif()
    set(extra ge_gpu)
  elseif(name MATCHES "^render_")
    if(NOT GE_GPU)
      continue()
    endif()
    set(extra ge_render)
  elseif(name MATCHES "^cli_")
    if(NOT GE_CLI)
      continue()
    endif()
    set(cli ge_cli)
  elseif(name MATCHES "^platform_")
    if(NOT GE_PLATFORM OR NOT GE_GPU)
      continue()
    endif()
    set(extra ge_platform ge_gpu)
  endif()
  file(STRINGS ${src} app_includes REGEX "^#include \"[a-z0-9]+/app/")
  set(missing_app FALSE)
  foreach(line IN LISTS app_includes)
    string(REGEX REPLACE "^#include \"([a-z0-9]+)/app/.*" "\\1" plugin "${line}")
    if(NOT TARGET ge_${plugin}_app)
      set(missing_app TRUE)
    endif()
  endforeach()
  if(missing_app)
    continue()
  endif()
  # A presentation half deeper in a game ("<game>/<part>/app/...") draws too: built with the GPU.
  file(STRINGS ${src} deep_app_includes REGEX "^#include \"[a-z0-9_]+/[a-z0-9_/]+/app/")
  if(deep_app_includes AND NOT GE_GPU)
    continue()
  endif()
  # A test that includes a game's presentation half ("<game>/app/...") links it, and is built
  # only when it is (with the GPU).
  file(STRINGS ${src} game_app_includes REGEX "^#include \"[a-z0-9_]+/app/")
  foreach(line IN LISTS game_app_includes)
    string(REGEX REPLACE "^#include \"([a-z0-9_]+)/app/.*" "\\1" game "${line}")
    if(TARGET ${game}_app)
      list(APPEND extra ${game}_app)
    elseif(NOT TARGET ge_${game}_app)
      set(missing_app TRUE)
    endif()
  endforeach()
  if(missing_app)
    continue()
  endif()
  # A test that includes a game's live map ("<game>/livemap/...") links it, built with the GPU.
  file(STRINGS ${src} game_livemap_includes REGEX "^#include \"[a-z0-9_]+/livemap/")
  foreach(line IN LISTS game_livemap_includes)
    string(REGEX REPLACE "^#include \"([a-z0-9_]+)/livemap/.*" "\\1" game "${line}")
    if(TARGET ${game}_livemap)
      list(APPEND extra ${game}_livemap)
    else()
      set(missing_app TRUE)
    endif()
  endforeach()
  if(missing_app)
    continue()
  endif()
  # A test that includes a header of a game's GPU client library (its files are the game's
  # GE_CLIENT_GPU_SOURCES, listed with or without the GPU: the world's effects, materials and
  # models, the limp bodies, the death camera, ...) links that library, and is built only when it
  # is: without the GPU such a header reaches Dawn's, which the build does not have.
  get_property(client_gpu_sources GLOBAL PROPERTY GE_CLIENT_GPU_SOURCES)
  file(STRINGS ${src} game_includes REGEX "^#include \"[a-z0-9_]+/[a-z0-9_/]+\\.hpp\"")
  foreach(line IN LISTS game_includes)
    string(REGEX REPLACE "^#include \"(([a-z0-9_]+)/[a-z0-9_/]+)\\.hpp\".*" "\\2" game "${line}")
    string(REGEX REPLACE "^#include \"([a-z0-9_/]+)\\.hpp\".*" "\\1" stem "${line}")
    if(NOT "${PROJECT_SOURCE_DIR}/games/${stem}.cpp" IN_LIST client_gpu_sources)
      continue()
    endif()
    if(TARGET ${game}_client_gpu)
      list(APPEND extra ${game}_client_gpu)
    else()
      set(missing_app TRUE)
    endif()
  endforeach()
  if(missing_app)
    continue()
  endif()
  # ONE EXECUTABLE A MODULE: a test file joins its module's executable, tests_<group>
  # (ge_test_group), and is its own CTest case, `tests_<group> --file=<topic>_test`, so CTest's
  # names, -R and the properties below stay one a file while some fifty executables are linked
  # instead of one a file (linking every file's ASan executable was most of a debug build's
  # time and disk). What each test was given: test-links.txt; which executable holds it:
  # test-groups.txt. A file that registers into a program-wide registry (a game, a renderer,
  # a lab, asset data, replay logs: one of each name a program) keeps an executable of its own,
  # tests_<topic>_test, since two files' toys of one name would meet in one program.
  file(READ ${src} test_text)
  if(test_text MATCHES "\nGE_(GAME|RENDERER|LAB|ASSET_DATA|REPLAY_LOGS)\\(")
    set(group ${name})
  else()
    ge_test_group(group ${name})
  endif()
  ge_test_links(links ${src} ${GE_MODULE_TARGETS} ${GE_PLUGIN_TARGETS} ${GE_GAME_TARGETS})
  if(NOT group IN_LIST GE_TEST_GROUPS)
    list(APPEND GE_TEST_GROUPS ${group})
  endif()
  list(APPEND GE_TEST_GROUP_SOURCES_${group} ${src})
  list(APPEND GE_TEST_GROUP_LINKS_${group} ${links} ${extra} ${cli})
  string(REPLACE ";" " " links_text "${links}")
  file(APPEND ${PROJECT_BINARY_DIR}/test-links.txt "${name} ${links_text}\n")
  file(APPEND ${PROJECT_BINARY_DIR}/test-groups.txt "${name} tests_${group}\n")
  add_test(NAME ${name} COMMAND tests_${group} --file=${name})
  # `ge shader check` runs the build's Tint: the test of it is given the path where there is one.
  if(name STREQUAL "cli_shader_test" AND GE_TINT)
    set_property(SOURCE ${src} APPEND PROPERTY COMPILE_DEFINITIONS GE_TINT_PATH="${GE_TINT}")
  endif()
  if(name MATCHES "mod_|rules_package")
    list(APPEND GE_TEST_GROUP_MODS ${group})
    set_property(SOURCE ${src} APPEND PROPERTY COMPILE_DEFINITIONS
      GE_MOD_DIR="${PROJECT_BINARY_DIR}/mods")
  endif()
  if(name STREQUAL "shooters_edge_q2_native_test" OR name STREQUAL "shooters_edge_listen_test")
    list(APPEND GE_TEST_GROUP_NATIVE ${group})
    set_property(SOURCE ${src} APPEND PROPERTY COMPILE_DEFINITIONS
      GE_NATIVE_ROOT="${PROJECT_BINARY_DIR}/q2_native")
  endif()
  if(name MATCHES "^mountain_")
    # The generator's tests build whole maps and are the slowest cases: start them early.
    set_tests_properties(${name} PROPERTIES COST 50)
  endif()
  if(cli)
    # A machine that cannot make symlinks (Windows without Developer Mode) cannot hold a game
    # repo's guidance; the scaffold's tests skip there.
    set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
  endif()
  if(name MATCHES "^platform_")
    # The window tests share one display (a virtual X server on CI). A window opened by a test
    # running beside them can take the focus and the pointer, and the virtual mouse's motion
    # meant for this test's window then never arrives (platform_devices_test). Run them alone.
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
  endif()
  if(extra OR app_includes OR name MATCHES "_gpu_")
    # A plugin's app half draws with the GPU, so its tests skip without an adapter too, and so
    # does a test named for the GPU (`<module>_gpu_test`, a module's compute shaders). The
    # software driver's worker threads keep allocations past exit, which the leak check
    # would report as ours; every other test keeps it.
    set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77
      ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
  endif()
endforeach()
foreach(group IN LISTS GE_TEST_GROUPS)
  add_executable(tests_${group} ${GE_TEST_GROUP_SOURCES_${group}} $<TARGET_OBJECTS:ge_test_main>)
  set(links ${GE_TEST_GROUP_LINKS_${group}})
  list(REMOVE_DUPLICATES links)
  target_link_libraries(tests_${group} PRIVATE ge_core ${links})
  target_compile_definitions(tests_${group} PRIVATE GE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  if(group IN_LIST GE_TEST_GROUP_MODS)
    add_dependencies(tests_${group} ${GE_MOD_TARGETS})
  endif()
  if(group IN_LIST GE_TEST_GROUP_NATIVE)
    add_dependencies(tests_${group} ge_test_q2_native_game ge_test_q2_native_game_new)
  endif()
endforeach()
# The vendors' upscalers (DLSS), when the builder fetched them (cmake/VendorUpscalers.cmake): the
# gpu tests' program is MPL, so it takes them, and the side device's test sees them registered.
if(TARGET tests_gpu)
  ge_link_vendor_upscalers(tests_gpu)
endif()
# The sample mod linked into its test ahead of time, as a store build links the mods it ships
# (cmake/Mods.cmake's ge_link_mods, engine/mod/linked.hpp): that test has an executable of its
# own (ge_test_group), so no other test runs with the mod linked in.
if(TARGET tests_mod_linked AND TARGET shooters_edge_mod_rocket_bounce)
  ge_link_mods(tests_mod_linked shooters_edge_mod_rocket_bounce)
endif()

# Every committed model against its stamp and its size budget, and loaded (engine/assets/
# manifest.hpp): a model older than its sources or over its budget fails here.
add_test(NAME assets_check COMMAND assets check --root=${PROJECT_SOURCE_DIR})

# Every lab at its smoke flags, twice in one process (a digest that moves between the two runs
# is a determinism break; a picture lab once, --repeat-picture=1: its second run costs as much as
# the first and finds what the sims' second runs find), and each digest against the committed baseline, which the same code
# must reproduce on every compiler row (docs/labs.md § Digests; `make labs-digests` rewrites it).
# The labs are cut into GE_LABS_SHARDS slices (labs_smoke_1 ... labs_smoke_N, every Nth lab
# each), so a parallel ctest runs them side by side; together they run every lab once.
set(GE_LABS_SHARDS 12 CACHE STRING "How many CTest cases the labs' smoke pass is split into")
# Each slice writes its labs' wall times to lab-times/<slice>.tsv (CI keeps the folder as an
# artifact): which labs the smoke pass spends its minutes on.
file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/lab-times)
foreach(i RANGE 1 ${GE_LABS_SHARDS})
  set(name labs_smoke_${i})
  add_test(NAME ${name} COMMAND labs --all --smoke --repeat=2 --repeat-picture=1 --quiet --shard=${i}/${GE_LABS_SHARDS}
    --out=${PROJECT_BINARY_DIR}/previews --timing=${PROJECT_BINARY_DIR}/lab-times/${name}.tsv
    --check-digests=${PROJECT_SOURCE_DIR}/tests/digests)
  # From the repository's root, where a lab finds its golden images (gpu-capture). With the GPU
  # in, the software driver's worker threads keep allocations past exit (as in the gpu_ tests).
  # COST: start the slices first, so a parallel ctest is not left waiting on one at the end.
  # PROCESSORS 2: a slice peaks at 2.5-3.8 GB resident (release; more under ASan), so four at
  # once on a 4-core, 16 GB CI runner come near its memory (the hosted runner was shut down
  # mid-slice there); two slices at a time keep the peak near half that.
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${PROJECT_SOURCE_DIR} COST 100
    PROCESSORS 2)
  # A slice is one process for some fifty labs, and glibc's allocator kept what each lab freed:
  # a slice measured past 5.9 GB resident, and two of them ran a 16 GB CI runner out of memory
  # (the runner is shut down mid-slice, leaving no log). Two arenas, big blocks mapped on their
  # own and the heap's top trimmed give the memory back between labs: the same slice peaks at
  # 2.5 GB. Twelve slices rather than eight keep each one's growth smaller still. The variables
  # mean nothing to another C library.
  set(smoke_env "MALLOC_ARENA_MAX=2" "MALLOC_MMAP_THRESHOLD_=1048576"
      "MALLOC_TRIM_THRESHOLD_=67108864")
  if(GE_GPU)
    list(APPEND smoke_env "ASAN_OPTIONS=detect_leaks=0")
  endif()
  set_tests_properties(${name} PROPERTIES ENVIRONMENT "${smoke_env}")
endforeach()
# Shaders of the tests' own (tests/render_relight_test.cpp, tests/render_relight_still_test.cpp).
if(GE_GPU AND TARGET tests_render)
  ge_embed_wgsl(tests_render render_relight_figure.wgsl)
  ge_embed_wgsl(tests_render render_relight_wall.wgsl)
endif()
