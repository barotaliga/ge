# The web (engine/web, docs/hub.md § Watching in a browser): what a game's viewer in the browser
# shares. The viewer's arguments (the hub page's `Module.arguments`), read on every platform and
# tested natively; in an Emscripten build (GE_WEB) the browser's side too: files fetched from the
# hub, the frame the page paints, the canvas's size and the page's status line. A game's
# `<id>_viewer` is made by `ge_add_web_viewer` (cmake/Web.cmake).
set(GE_WEB_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/viewer_args.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/file_list.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/file_pak.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/finer.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/follow.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/lock.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/match_log.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/own_files.cpp)
if(GE_WEB)
  list(APPEND GE_WEB_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/browser.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/fetch_files.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/finer_page.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/inline_threads.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/own_page.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/unlock.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/engine/web/page_audio.cpp)
endif()
add_library(ge_web STATIC ${GE_WEB_SOURCES})
target_link_libraries(ge_web PUBLIC ge_core ge_input ge_net ge_vfs ge_mod)  # files by hash, packed
if(GE_WEB)
  # The page's sound: the synth heard (page_audio); the play bar the page's controls lie in.
  target_link_libraries(ge_web PUBLIC ge_audio ge_ui)
endif()

ge_module(ge_web EXPORT web)
include(cmake/Web.cmake)
