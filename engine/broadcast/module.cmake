# Streaming to a video service (engine/broadcast, docs/replays.md § Broadcasting to a video service):
# the stream key and where it is kept, RTMP and FLV, the stream with its bitrate and reconnects,
# the sink a live capture hands its packets to, and the lab's own ingest. Published as
# ge::broadcast. The key stores are the system's: its frameworks on Apple, Credential Manager on
# Windows, libsecret opened at run time on Linux.
file(GLOB GE_BROADCAST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/broadcast/*.cpp)
add_library(ge_broadcast STATIC ${GE_BROADCAST_SOURCES})
target_link_libraries(ge_broadcast PUBLIC ge_core ge_console ge_net ge_play)
if(APPLE)
  target_link_libraries(ge_broadcast PUBLIC "-framework Security" "-framework CoreFoundation")
elseif(WIN32)
  target_link_libraries(ge_broadcast PUBLIC advapi32)
elseif(CMAKE_DL_LIBS)
  target_link_libraries(ge_broadcast PUBLIC ${CMAKE_DL_LIBS})
endif()

ge_module(ge_broadcast EXPORT broadcast)
