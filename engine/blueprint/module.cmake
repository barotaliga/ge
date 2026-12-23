# The blueprint texture grower (engine/blueprint, docs/blueprint.md): a small painted texture read
# by a small network for what was painted there, and drawn again larger with its maps.
# Deterministic, no platform, no other module but core. Published as ge::blueprint.
include(cmake/EmbedBinary.cmake)
file(GLOB GE_BLUEPRINT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/blueprint/*.cpp)
add_library(ge_blueprint STATIC ${GE_BLUEPRINT_SOURCES})
target_link_libraries(ge_blueprint PUBLIC ge_core)
ge_embed_binary(ge_blueprint kReaderWeights engine/blueprint/reader.weights)
# Growing is all long rows of arithmetic: optimised in the debug build too.
if(NOT MSVC)
  set_source_files_properties(${GE_BLUEPRINT_SOURCES} PROPERTIES COMPILE_OPTIONS "-O3")
endif()
ge_module(ge_blueprint EXPORT blueprint SIMULATION)

# The painter (engine/blueprint/painter): the invented textures the network learns from. Only the
# offline trainer (engine/blueprint/train) and the painter's test use it; no game links it.
file(GLOB GE_BLUEPRINT_PAINTER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/blueprint/painter/*.cpp)
add_library(ge_blueprint_painter STATIC EXCLUDE_FROM_ALL ${GE_BLUEPRINT_PAINTER_SOURCES})
target_link_libraries(ge_blueprint_painter PUBLIC ge_blueprint)
