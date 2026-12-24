# Glass (engine/glass, docs/rendering.md § Glass): a level's window faces planned as panes (how thick,
# which rims are broken and which stand in a frame, where the pane keeps its two rooms), and a
# window's painted picture read into what a real pane has: tint, coats of paint, etching, leads.
# Deterministic, no platform, no GPU; the GPU half is engine/render/glass.hpp.
file(GLOB GE_GLASS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/glass/*.cpp)
add_library(ge_glass STATIC ${GE_GLASS_SOURCES})
target_link_libraries(ge_glass PUBLIC ge_core PRIVATE ge_detail)

ge_module(ge_glass EXPORT glass SIMULATION)
