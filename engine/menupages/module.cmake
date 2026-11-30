# Menu pages that read other systems (engine/menupages, the `ui` skill): the keys page over the
# console's binds, the replays page over the replay index, the servers page over the directory and
# the lobby page over a session; pages a game adds to its own menu (engine/ui's model) and drives
# with its presses. No GPU. Published as ge::menupages.
file(GLOB GE_MENUPAGES_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/menupages/*.cpp)
add_library(ge_menupages STATIC ${GE_MENUPAGES_SOURCES})
target_link_libraries(ge_menupages PUBLIC ge_core ge_console ge_ui ge_replay ge_net)

ge_module(ge_menupages EXPORT menupages)
