# A face that can move (engine/face, docs/movies.md § Faces): a painted face on a model of few
# triangles cut fine and bent by an expression, on any frame of the model. Deterministic, no GPU
# and no platform. Simulation code: its faces feed lab digests. Published as ge::face.
file(GLOB GE_FACE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/face/*.cpp)
add_library(ge_face STATIC ${GE_FACE_SOURCES})
target_link_libraries(ge_face PUBLIC ge_core)

ge_module(ge_face EXPORT face SIMULATION)
