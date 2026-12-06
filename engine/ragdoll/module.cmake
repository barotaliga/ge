# Limp bodies (engine/ragdoll, docs/ragdoll.md): a creature's body at death as Verlet points,
# rigid bones and joint ranges, fitted to its mesh, falling under the killing blow through the
# game's world, and the mesh carried by it. Deterministic, no platform. Simulation code: its
# bodies feed tests' goldens and labs' digests. Published as ge::ragdoll.
file(GLOB GE_RAGDOLL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/ragdoll/*.cpp)
add_library(ge_ragdoll STATIC ${GE_RAGDOLL_SOURCES})
target_link_libraries(ge_ragdoll PUBLIC ge_core ge_detail)

ge_module(ge_ragdoll EXPORT ragdoll SIMULATION)
