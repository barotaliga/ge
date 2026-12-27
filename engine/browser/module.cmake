# The server browser page (`ge::browser`, docs/networking.md § The server browser page): JOIN A
# GAME over the engine's server list, the rendezvous's list, web lists and the forwarders' routes,
# drawn in the modern menu look.
file(GLOB GE_BROWSER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/browser/*.cpp)
add_library(ge_browser STATIC ${GE_BROWSER_SOURCES})
target_link_libraries(ge_browser PUBLIC ge_ui ge_forward ge_net ge_console ge_save ge_core)
ge_module(ge_browser EXPORT browser)
