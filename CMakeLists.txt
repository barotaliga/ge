# gameengine2 — the top-level build. Targets:
#   ge_<module>  one per engine/<module>/module.cmake (cmake/Modules.cmake), each file saying what
#                its module is: ge_core (engine/core and engine/loop), ge_audio, ge_assets, ge_net,
#                ge_console, ge_services, ge_snow, ge_input, ge_wind, ge_water, ge_grass, ge_camera, ge_charset, ge_viewmodel, ge_bake,
#                ge_mod, ge_lab, ge_ai, ge_prof and ge_prof_alloc, ge_play (with engine/capture), ge_replay; and, when their layer is built,
#                ge_platform (GE_PLATFORM), ge_gpu and ge_render (GE_GPU)
#   ge_cli, ge   the ge command line (engine/cli/ge, cmake/Cli.cmake)
#   ge_<plugin>  one per genres/<plugin>/ or kits/<plugin>/ (cmake/Genres.cmake): ge_racing, ge_mountain, ...
#   fall_line_sim  Fall Line's simulation (games/fall_line: create_game, step, the bot)
#   labs         the lab executable: every labs/ directory's files (engine, plugins, games)
#   assets       the built assets listed, checked and stamped (engine/assets/tool.hpp)
#   tests_<m>    one executable per module's tests/<m>_*_test.cpp, each file a CTest case
#   ge_fp        the FP flags of the DETERMINISM CONTRACT (AGENTS.md), linked by
#                ge_core and published as ge::fp; a target that drops them can
#                silently change the bits a simulation produces
#   ge_isa       the instruction-set baseline (x86-64: AVX2), linked by ge_core and
#                published as ge::isa
#   ge_flags     warnings, -Werror, sanitizers: this tree only, never published
# Every module registered with an EXPORT name, and every plugin target, is installed and published
# as ge::<name>, with ge::fp and ge::isa, and the ge executable is installed to bin/
# (cmake/Packaging.cmake, docs/publishing.md).
cmake_minimum_required(VERSION 3.25)
project(gameengine2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(GE_WERROR "Treat warnings as errors" ON)
option(GE_SANITIZE "Build with address + undefined sanitizers" OFF)
option(GE_DEBUGGER "A sanitizer build for stepping in a debugger: unoptimized, full debug information" OFF)

# A MOBILE TARGET (iOS, the iOS Simulator, Android: docs/goals.md M11) builds one game's app
# (GE_MOBILE_GAME) and what it links. The HOST TOOLS (the ge command line, the labs, the assets
# tool, the tests, a game's play executable, the plugins' tools) run on the machine that builds,
# so they are built only where they can run there.
if(CMAKE_SYSTEM_NAME MATCHES "^(iOS|Android)$")
  set(GE_MOBILE ON)
else()
  set(GE_MOBILE OFF)
endif()
# THE WEB (Emscripten: docs/hub.md § Watching in a browser) builds one game's web viewer
# (GE_WEB_GAME, `ge_add_web_viewer`) and what it links, drawing through the browser's WebGPU.
if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
  set(GE_WEB ON)
else()
  set(GE_WEB OFF)
endif()
set(GE_WEB_GAME "shooters_edge" CACHE STRING "The game a web build makes the viewer of (games/<name>)")
if(GE_MOBILE OR GE_WEB)
  set(ge_host_tools_default OFF)
else()
  set(ge_host_tools_default ON)
endif()
option(GE_HOST_TOOLS "Build the host tools: ge, labs, assets, the tests, play, plugin tools"
  ${ge_host_tools_default})
set(GE_MOBILE_GAME "fall_line" CACHE STRING "The game a mobile target builds (games/<name>)")
# FALL LINE IS SWITCHED OFF while the work is on the shooters (docs/goals/M99.md): its game
# (games/fall_line) is not added, and no test or lab of it or of the kits only it uses (the ski
# mountain, the skier, the snowmobile, the helicopter, the paramotor) is built or run, here, in CI
# or in precheck. The kits' libraries are still built and published. -DGE_FALL_LINE=ON brings it
# all back; a mobile or web build of Fall Line turns it on by itself.
option(GE_FALL_LINE "Build Fall Line, its tests and its labs, and the tests and labs of the kits only it uses" OFF)
if((GE_MOBILE AND GE_MOBILE_GAME STREQUAL "fall_line") OR (GE_WEB AND GE_WEB_GAME STREQUAL "fall_line"))
  set(GE_FALL_LINE ON)
endif()
# What GE_FALL_LINE leaves out: the directories, and the include prefixes that reach into them.
set(GE_FALL_LINE_TREES games/fall_line)
set(GE_FALL_LINE_INCLUDES fall_line mountain skier snowmobile helicopter paramotor)

# THE ODR CHECK (docs/goals/M97.md § M97j; `make odr-check`, the nightly odr workflow): GCC's link-time
# optimizer sees every type of every object in a program at once, so with -Werror=odr a struct of one
# name defined two ways in two files (which the linker and `nm` cannot see) fails the link that
# brings them together. This tree's own code is compiled to the optimizer's form at -O0 (only the
# types matter: no test runs off this build), and linked with GNU ld, whose plugin reads that form
# (mold and LLD do not read GCC's). The dependencies compile as usual and share the release cache.
option(GE_ODR_CHECK "Compile this tree's code for GCC's link-time ODR check (no program runs)" OFF)
if(GE_ODR_CHECK)
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "GE_ODR_CHECK needs GCC (it is ${CMAKE_CXX_COMPILER_ID}): configure with "
      "`cmake --preset odr` and CXX=g++, or leave GE_ODR_CHECK off")
  endif()
  set(GE_FAST_LINKER OFF CACHE BOOL "" FORCE)
  # Archives keep the optimizer's symbol table: GCC's own ar and ranlib, which load its plugin.
  set(CMAKE_AR "${CMAKE_CXX_COMPILER_AR}" CACHE FILEPATH "" FORCE)
  set(CMAKE_RANLIB "${CMAKE_CXX_COMPILER_RANLIB}" CACHE FILEPATH "" FORCE)
  # Each link runs the optimizer on every core (-flto=auto) and holds every object's types in
  # memory (Shooter's Edge's tests: about 8 GB): one link at a time.
  set_property(GLOBAL APPEND PROPERTY JOB_POOLS ge_odr_link=1)
  set(CMAKE_JOB_POOL_LINK ge_odr_link)
endif()

# Two flag sets. ge_fp and ge_isa (cmake/Fp.cmake) are the floating-point half of the
# DETERMINISM CONTRACT and the instruction-set baseline, and travel with ge_core into an installed
# package, so a game built against a release computes the same bits as the engine's tests.
# ge_flags is this tree's own hygiene (warnings, -Werror, sanitizers) and never leaves it.
include(cmake/Fp.cmake)
# Every compile through ccache when it is installed (cmake/CompilerCache.cmake).
include(cmake/CompilerCache.cmake)
# On Linux, every link with mold or LLD when one is installed (cmake/Linker.cmake).
include(cmake/Linker.cmake)

add_library(ge_flags INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ge_flags INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
  if(GE_WERROR)
    target_compile_options(ge_flags INTERFACE -Werror)
  endif()
  if(GE_SANITIZE)
    target_compile_options(ge_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(ge_flags INTERFACE -fsanitize=address,undefined)
    # The null and the alignment check guard every load, and each carries 32 bytes of its own for
    # its message: 1.7 GB in the labs, enough to grow a program into the sanitizer's shadow memory,
    # where it never starts. As traps they carry none, and objects are a third of the size. The
    # address sanitizer answers a trap ("ILL", with the stack by file and line: SIGILL is its own
    # through cmake/sanitizer_options.cpp).
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag(-fsanitize-trap=null,alignment GE_HAS_SANITIZE_TRAP)
    if(GE_HAS_SANITIZE_TRAP)
      target_compile_options(ge_flags INTERFACE -fsanitize-trap=null,alignment)
      target_sources(ge_flags INTERFACE $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:${CMAKE_CURRENT_SOURCE_DIR}/cmake/sanitizer_options.cpp>)
    endif()
    # A sanitizer build is run far more than it is stepped through, so it is optimized lightly and
    # keeps line tables only (the sanitizers' stacks still name file and line): the labs run in half
    # the time and the objects take half the disk (docs/perf.md). GE_DEBUGGER gives both up.
    if(NOT GE_DEBUGGER)
      target_compile_options(ge_flags INTERFACE -O1 -g1)
      # The checks the sanitizers insert make GCC's flow warnings see paths no input takes. The
      # release build, which has no such checks, holds the tree to both.
      if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(ge_flags INTERFACE -Wno-maybe-uninitialized -Wno-format-truncation)
      endif()
    endif()
    # Each check the sanitizers insert carries pointers to its source line. In a position-independent
    # program every one is a relocation the loader applies at each start (47 million in the labs: a
    # gigabyte on disk, and as much memory a process), so programs are linked at a fixed address.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_options(ge_flags INTERFACE
        $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-no-pie>)
      # The sanitizer keeps its shadow memory from 0x7fff7000: a program that reaches it never
      # starts. So programs begin at the lowest address the kernel maps, 2 MB below the default.
      include(CheckLinkerFlag)
      get_directory_property(ge_linker_options LINK_OPTIONS)  # the linker cmake/Linker.cmake picked
      check_linker_flag(CXX "${ge_linker_options};-no-pie;-Wl,--image-base=0x10000"
        GE_LINKS_AT_LOW_BASE)
      if(GE_LINKS_AT_LOW_BASE)
        target_link_options(ge_flags INTERFACE
          $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-Wl,--image-base=0x10000>)
      endif()
    endif()
  endif()
  if(GE_ODR_CHECK)
    target_compile_options(ge_flags INTERFACE -O0 -flto=auto -fno-fat-lto-objects)
    target_link_options(ge_flags INTERFACE -flto=auto -Werror=odr -Werror=lto-type-mismatch)
  endif()
elseif(MSVC)
  target_compile_options(ge_flags INTERFACE /W4 /permissive-)
  # C4996 calls standard C (fopen, getenv, sprintf) unsafe and, under /WX, fails code that GCC
  # and Clang build as portable. The tree uses the standard calls on every OS.
  target_compile_definitions(ge_flags INTERFACE _CRT_SECURE_NO_WARNINGS)
  if(GE_WERROR)
    target_compile_options(ge_flags INTERFACE /WX)
  endif()
endif()

# The engine's modules: every engine/<module>/module.cmake (and engine/<group>/<module>/module.cmake:
# cli/, the command lines, and hops/, forward and proxy), each defining its target and
# registering it with one ge_module(...) call (cmake/Modules.cmake). A new module is a new
# directory; nothing is listed here, in the package, the tests or the checks.
include(cmake/Modules.cmake)
# What the modules build on: the GPU's and the platform's dependencies, the shader embedder.
include(cmake/Dawn.cmake)
include(cmake/SDL.cmake)
include(cmake/Wgsl.cmake)
include(cmake/App.cmake)
include(cmake/SourceStamp.cmake)
include(cmake/BuildInfo.cmake)
file(GLOB GE_MODULE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/*/module.cmake
  ${CMAKE_CURRENT_SOURCE_DIR}/engine/*/*/module.cmake)
foreach(module_cmake ${GE_MODULE_FILES})
  include(${module_cmake})
endforeach()
ge_linked_modules(GE_MODULE_TARGETS)

# The plugins: every genres/<name>/CMakeLists.txt (the genres) and kits/<name>/CMakeLists.txt
# (the kits), and games/<game>/kits/<name>/CMakeLists.txt (a kit one game owns), each one
# ge_add_genre(...) call. A new plugin is a new directory; nothing is listed here
# (docs/architecture.md § Plugins).
include(cmake/Genres.cmake)
# The vendors' closed upscalers (DLSS), fetched only when asked and only for MPL programs.
include(cmake/VendorUpscalers.cmake)
file(GLOB GE_PLUGIN_DIRS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/genres/*/CMakeLists.txt
  ${CMAKE_CURRENT_SOURCE_DIR}/kits/*/CMakeLists.txt ${CMAKE_CURRENT_SOURCE_DIR}/games/*/kits/*/CMakeLists.txt)
foreach(plugin_cmake ${GE_PLUGIN_DIRS})
  get_filename_component(plugin_dir ${plugin_cmake} DIRECTORY)
  add_subdirectory(${plugin_dir})
endforeach()
# The sources in the variable `var` less those of a game's module left out of the build (each
# `<game>/<module>` or `<game>/games/<id>` in the global GE_MODULES_OFF, which a game's CMakeLists.txt fills: Shooter's
# Edge's SE_MODULES): those under games/<game>/<module>/ and those that include one of its headers
# ("<game>/<module>/...", its defs/ excepted: a game module's numbers are always built) or one of
# its tests' rigs ("<game>_<module>_*.hpp"). Called after the games are added.
function(ge_without_off_modules var)
  get_property(off_modules GLOBAL PROPERTY GE_MODULES_OFF)
  set(kept "")
  foreach(src IN LISTS ${var})
    set(drop FALSE)
    foreach(off IN LISTS off_modules)
      if(src MATCHES "/games/${off}/")
        set(drop TRUE)
      else()
        # its headers, or a test rig of its own (tests/<game>_<module>_*.hpp)
        string(REPLACE "/games/" "/" rig ${off})
        string(REPLACE "/" "_" rig ${rig})
        file(STRINGS ${src} hits REGEX "^#include \"(${off}/|${rig}_)")
        # and its own header beside it (a.cpp's a.hpp), which may be what includes the module
        get_filename_component(dir ${src} DIRECTORY)
        get_filename_component(stem ${src} NAME_WE)
        if(EXISTS ${dir}/${stem}.hpp)
          file(STRINGS ${dir}/${stem}.hpp own REGEX "^#include \"(${off}/|${rig}_)")
          list(APPEND hits ${own})
        endif()
        # and a rig beside it that it includes by bare name (a test's fixture header), which may
        # be what includes the module
        file(STRINGS ${src} rigs REGEX "^#include \"[a-z0-9_]+\\.hpp\"")
        foreach(line IN LISTS rigs)
          string(REGEX REPLACE "^#include \"([a-z0-9_]+\\.hpp)\".*" "\\1" name "${line}")
          if(EXISTS ${dir}/${name})
            file(STRINGS ${dir}/${name} own REGEX "^#include \"(${off}/|${rig}_)")
            list(APPEND hits ${own})
          endif()
        endforeach()
        # or a line that says it needs the module (`// needs-module: <game>/<module>`): a test or
        # lab that stages a game's fixtures through shared headers
        file(STRINGS ${src} needs REGEX "^// needs-module: ${off}$")
        list(APPEND hits ${needs})
        # A game module's defs/ is built whatever is left out, unless the game lists it off too
        # (Shooter's Edge's SE_GAMES_STRICT, games/<game>/classic/CMakeLists.txt).
        list(FILTER hits EXCLUDE REGEX "^#include \"${off}/defs/")
        if(hits)
          set(drop TRUE)
        endif()
      endif()
    endforeach()
    if(NOT drop)
      list(APPEND kept ${src})
    endif()
  endforeach()
  # Fall Line switched off (GE_FALL_LINE): its trees' files, and those that include their headers.
  if(NOT GE_FALL_LINE)
    list(JOIN GE_FALL_LINE_TREES "|" trees)
    list(JOIN GE_FALL_LINE_INCLUDES "|" prefixes)
    set(on "")
    foreach(src IN LISTS kept)
      if(src MATCHES "/(${trees})/")
        continue()
      endif()
      file(STRINGS ${src} hits REGEX "^#include \"(${prefixes})/")
      if(NOT hits)
        list(APPEND on ${src})
      endif()
    endforeach()
    set(kept ${on})
  endif()
  set(${var} ${kept} PARENT_SCOPE)
endfunction()

# The games: games/<game>/CMakeLists.txt, each adding its targets to GE_GAME_TARGETS, which the
# labs and the tests link.
# A game is the demo, not part of the published engine, so only the top-level build makes it.
if(PROJECT_IS_TOP_LEVEL)
  file(GLOB GE_GAME_DIRS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/*/CMakeLists.txt)
  if(GE_MOBILE)
    set(GE_GAME_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/games/${GE_MOBILE_GAME}/CMakeLists.txt)
  endif()
  if(GE_WEB)
    set(GE_GAME_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/games/${GE_WEB_GAME}/CMakeLists.txt)
  endif()
  set(GE_GAME_PATHS "")
  if(NOT GE_FALL_LINE)
    list(FILTER GE_GAME_DIRS EXCLUDE REGEX "/games/fall_line/")
    message(STATUS "Fall Line is off (GE_FALL_LINE): its game, tests and labs are not built")
  endif()
  foreach(game_cmake ${GE_GAME_DIRS})
    get_filename_component(game_dir ${game_cmake} DIRECTORY)
    add_subdirectory(${game_dir})
    list(APPEND GE_GAME_PATHS ${game_dir})
  endforeach()
  # The standalone bots (bot/, docs/sebot.md): built where a game module they play is.
  if(TARGET shooters_edge_q1_netclient OR TARGET shooters_edge_q2_netclient OR
     TARGET shooters_edge_q3_netclient OR TARGET shooters_edge_rtcw_netclient)
    add_subdirectory(bot)
  endif()
  # Each game's licence by the modules it builds, printed and written as BUILD-LICENCE.txt.
  include(cmake/Licence.cmake)
  ge_build_licence(${GE_GAME_PATHS})
endif()

if(PROJECT_IS_TOP_LEVEL AND GE_HOST_TOOLS)

  # The one `labs` executable every lab is linked into (docs/labs.md).
  # A lab registers itself from a static initializer, so labs are compiled into the executable,
  # never into a static library (whose unreferenced objects the linker would drop). Any file in
  # a `labs/` directory under engine/lab, genres/<name>, kits/<name>, games/<name> (its modules' and its own kits' too) or a bot
  # module (bot/<id>) is part of it, and it links every plugin, so a plugin's labs need no wiring.
  # This tree's labs are never published; a game builds its own `labs` executable over ge::lab.
  file(GLOB GE_LAB_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/lab/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/genres/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/kits/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/games/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/kits/*/labs/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/bot/*/labs/*.cpp)
  # GPU and window labs (gpu_*_lab.cpp, platform_*_lab.cpp, in any labs/ directory) build only
  # with the layer they measure; a game's GPU labs link its app library (<game>_app).
  set(GE_LAB_EXTRA "")
  if(GE_GPU)
    list(APPEND GE_LAB_EXTRA ge_gpu ge_render)
    get_property(GE_GAME_APPS GLOBAL PROPERTY GE_GAME_APPS)
    list(APPEND GE_LAB_EXTRA ${GE_GAME_APPS})
  else()
    list(FILTER GE_LAB_SOURCES EXCLUDE REGEX "/labs/gpu_[^/]*$")
  endif()
  if(GE_PLATFORM AND GE_GPU)
    list(APPEND GE_LAB_EXTRA ge_platform)
  else()
    list(FILTER GE_LAB_SOURCES EXCLUDE REGEX "/engine/lab/labs/platform_[^/]*$")
  endif()
  # The ge command line's lab (cli_*_lab.cpp) builds only with the command line.
  if(GE_CLI)
    list(APPEND GE_LAB_EXTRA ge_cli)
  else()
    list(FILTER GE_LAB_SOURCES EXCLUDE REGEX "/labs/cli_[^/]*$")
  endif()
  ge_without_off_modules(GE_LAB_SOURCES)
  get_property(GE_PLUGIN_TARGETS GLOBAL PROPERTY GE_PLUGIN_TARGETS)
  get_property(GE_GAME_TARGETS GLOBAL PROPERTY GE_GAME_TARGETS)
  add_executable(labs engine/lab/main.cpp ${GE_LAB_SOURCES})
  target_link_libraries(labs PRIVATE ${GE_MODULE_TARGETS} ${GE_PLUGIN_TARGETS} ${GE_GAME_TARGETS}
    ${GE_LAB_EXTRA})
  # The C++ mods built in this tree (cmake/Mods.cmake: the sample mod) are packages the `mod` lab
  # loads from GE_MOD_DIR.
  get_property(GE_MOD_TARGETS GLOBAL PROPERTY GE_MOD_TARGETS)
  if(GE_MOD_TARGETS)
    add_dependencies(labs ${GE_MOD_TARGETS})
  endif()
  target_compile_definitions(labs PRIVATE GE_MOD_DIR="${PROJECT_BINARY_DIR}/mods"
    GE_TEST_CACHE_DIR="${PROJECT_BINARY_DIR}/test-cache")
  if(GE_GPU)
    # A GPU lab's own shader (the eye lab's hall, drawn over its frame).
    ge_embed_wgsl(labs engine/lab/labs/gpu_bright_edges.wgsl)
    ge_embed_wgsl(labs engine/lab/labs/gpu_eye_hall.wgsl)
    ge_embed_wgsl(labs engine/lab/labs/gpu_relight_world.wgsl)
    ge_embed_wgsl(labs engine/lab/labs/gpu_glass_world.wgsl)
  endif()

  # The `assets` executable (engine/assets/tool.hpp): the built assets listed, checked and stamped,
  # and the game data their builders are fed. A data set registers itself from a static
  # initializer in an `assets/<name>/data.cpp` beside its builder, so, as with the labs, those
  # files are compiled into the executable, which links every plugin and game.
  file(GLOB_RECURSE GE_ASSET_DATA_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/genres/*/assets/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/kits/*/assets/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/assets/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/games/*/kits/*/assets/*.cpp)
  add_executable(assets engine/assets/main.cpp ${GE_ASSET_DATA_SOURCES})
  target_link_libraries(assets PRIVATE ge_assets ge_core ${GE_PLUGIN_TARGETS} ${GE_GAME_TARGETS})

  enable_testing()
  add_subdirectory(tests)
endif()

# Every embedded shader through Tint: `make shaders-check` (after every ge_embed_wgsl call).
if(GE_GPU AND GE_TINT)
  ge_add_shaders_check()
endif()
# DXC beside every executable on Windows (cmake/Dawn.cmake), after every add_executable.
if(GE_GPU AND WIN32)
  ge_dxc_beside_executables()
endif()

# A web build is one game's viewer, never a package.
if(NOT GE_WEB)
  include(cmake/Packaging.cmake)
endif()
