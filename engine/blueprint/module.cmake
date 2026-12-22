# The blueprint texture grower (engine/blueprint, docs/blueprint.md): a small painted texture
# taken apart into shapes, painted light and materials, and drawn again larger with its maps.
# Deterministic, no platform, no other module but core. Published as ge::blueprint.
file(GLOB GE_BLUEPRINT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/blueprint/*.cpp)
add_library(ge_blueprint STATIC ${GE_BLUEPRINT_SOURCES})
target_link_libraries(ge_blueprint PUBLIC ge_core)

ge_module(ge_blueprint EXPORT blueprint SIMULATION)
