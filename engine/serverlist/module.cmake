# The server browser page (`ge::serverlist`, docs/networking.md § The server browser page): JOIN A
# GAME over the engine's server list, the rendezvous's list, web lists and the forwarders' routes,
# drawn in the modern menu look.
file(GLOB GE_SERVERLIST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/serverlist/*.cpp)
add_library(ge_serverlist STATIC ${GE_SERVERLIST_SOURCES})
target_link_libraries(ge_serverlist PUBLIC ge_ui ge_forward ge_net ge_console ge_save ge_core)
ge_module(ge_serverlist EXPORT serverlist)
