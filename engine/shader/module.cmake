# Shader text (engine/shader): a shader's features as blocks of its text, the sets it ships, and
# what an entry point reaches. Text only, no GPU and no Dawn, so the `ge` command line and the
# tests link it in every build; engine/gpu makes the modules from what it cuts. Published as
# ge::shader, so a game repo's tests can walk its own shaders.
file(GLOB GE_SHADER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/shader/*.cpp)
add_library(ge_shader STATIC ${GE_SHADER_SOURCES})
target_link_libraries(ge_shader PUBLIC ge_core)

ge_module(ge_shader EXPORT shader)
