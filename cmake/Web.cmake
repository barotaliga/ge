# A GAME'S WEB VIEWER (docs/hub.md § Watching in a browser): the engine compiled to WebAssembly,
# drawing through the browser's WebGPU onto the hub page's canvas. Made only in a web build (the
# `web` preset: Emscripten's toolchain sets GE_WEB); elsewhere the call does nothing.
#
#   ge_add_web_viewer(<game> [NAME <target>] SOURCES <file>... LIBS <target>... [DEFINES <d>...])
#
# makes `<game>_viewer.js` and `<game>_viewer.wasm` (or NAME's) in `<build>/<game>_viewer/`, and both again as
# `<game>_viewer_older` for browsers without JSPI, each with a gzip copy beside it (`.gz`,
# cmake/WebGzip.cmake), and the moon's face the wasm leaves out (`moon.data`,
# cmake/WebMoonFace.cmake), the folder a hub's `--viewer=<dir>` serves. The C++ waits (a fetch, a paint, the GPU's) suspend through JSPI,
# so the viewer is a plain loop in `main`; memory grows as the packs need. A page has one thread:
# one started anywhere runs at once on it (engine/web/inline_threads.cpp, the wait wrapped below).
include_guard(GLOBAL)

function(ge_add_web_viewer game)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "NAME" "SOURCES;LIBS;DEFINES")
  if(NOT GE_WEB)
    return()
  endif()
  set(target ${game}_viewer)
  if(arg_NAME)
    set(target ${arg_NAME})
  endif()
  # The same program twice: `<name>` waits through JSPI, and `<name>_older` has the waits rewritten into
  # its code (Asyncify, a tenth larger), for browsers without JSPI, every iPhone's before iOS 27.
  # Asyncify's own stack holds the frames of a wait. The page picks (engine/hub/watch.cpp) and hands
  # over the wasm it has fetched as `wasmBinary`: a name missing from the list of what the script
  # reads from `Module` is passed over, and the script then fetches the wasm again.
  set(folder ${CMAKE_BINARY_DIR}/${game}_viewer)
  foreach(name IN ITEMS ${target} ${target}_older)
    set(waits -sJSPI)
    if(name MATCHES "_older$")
      set(waits -sASYNCIFY -sASYNCIFY_STACK_SIZE=262144)
    endif()
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE ge_web ${arg_LIBS})
    target_compile_definitions(${name} PRIVATE ${arg_DEFINES})
    target_link_options(${name} PRIVATE ${waits} -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB
      -Wl,--wrap=pthread_cond_wait -sMAXIMUM_MEMORY=2GB -sSTACK_SIZE=1MB -sENVIRONMENT=web -sEXIT_RUNTIME=0
      -sEXPORTED_FUNCTIONS=_main,_malloc,_free
      -sINCOMING_MODULE_JS_API=arguments,canvas,noExitRuntime,onAbort,print,printErr,wasmBinary)
    set_target_properties(${name} PROPERTIES OUTPUT_NAME ${name} SUFFIX ".js"
      RUNTIME_OUTPUT_DIRECTORY ${folder})
    # A gzip copy of the script and the wasm beside them, which a hub sends a browser that takes it.
    add_custom_command(TARGET ${name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -DNAME=${name}.js -P ${PROJECT_SOURCE_DIR}/cmake/WebGzip.cmake
      COMMAND ${CMAKE_COMMAND} -DNAME=${name}.wasm -P ${PROJECT_SOURCE_DIR}/cmake/WebGzip.cmake
      WORKING_DIRECTORY ${folder} VERBATIM)
  endforeach()
  # The moon's face once a folder, by a target of its own: a game's viewers link side by side into
  # one folder, and written after each link, one viewer packed the file while the other rewrote it.
  if(NOT TARGET ${game}_viewer_moon)
    set(table ${PROJECT_SOURCE_DIR}/engine/render/moon_data.cpp)
    set(script ${PROJECT_SOURCE_DIR}/cmake/WebMoonFace.cmake)
    file(MAKE_DIRECTORY ${folder})
    add_custom_command(OUTPUT ${folder}/moon.data ${folder}/moon.data.gz
      COMMAND ${CMAKE_COMMAND} -DSOURCE=${table} -P ${script}
      DEPENDS ${table} ${script}
      WORKING_DIRECTORY ${folder} VERBATIM)
    add_custom_target(${game}_viewer_moon DEPENDS ${folder}/moon.data ${folder}/moon.data.gz)
  endif()
  add_dependencies(${target} ${game}_viewer_moon)
  add_dependencies(${target}_older ${game}_viewer_moon)
endfunction()
