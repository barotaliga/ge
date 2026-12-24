# Bodies that die (engine/ragdoll, docs/ragdoll.md): the corpse (jointed solids with muscles that let
# go, joints that tear, the mesh on them and what is inside it, marks files) and the older limp body
# (points and distances). Deterministic, no platform. Simulation code: its bodies feed tests'
# goldens and labs' digests. Published as ge::ragdoll.
file(GLOB GE_RAGDOLL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/ragdoll/*.cpp)
add_library(ge_ragdoll STATIC ${GE_RAGDOLL_SOURCES})
target_link_libraries(ge_ragdoll PUBLIC ge_core ge_detail)

ge_module(ge_ragdoll EXPORT ragdoll SIMULATION)
