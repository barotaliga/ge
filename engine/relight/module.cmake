# The living lightmap (engine/relight, docs/rendering.md § Living light): a still world's surfaces cut
# into small tiles that remember which lamps each spot can see, how light bounces between them and
# how bright the map means to be, worked out on the CPU at a map's load. Deterministic for any number
# of workers, no platform. Simulation code: its fields feed lab digests and tests.
file(GLOB GE_RELIGHT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/relight/*.cpp)
add_library(ge_relight STATIC ${GE_RELIGHT_SOURCES})
target_link_libraries(ge_relight PUBLIC ge_bake ge_core PRIVATE ge_save)

ge_module(ge_relight EXPORT relight SIMULATION)
