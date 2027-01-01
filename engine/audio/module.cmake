# The synth (M9): plain C++ over the core's libm and stream, so it builds, renders and is
# metered with no platform; engine/platform's audio device plays it. The OGG and MP3 readers'
# libraries (cmake/SoundCodecs.cmake) are compiled into it.
include(cmake/SoundCodecs.cmake)
file(GLOB GE_AUDIO_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/audio/*.cpp)
add_library(ge_audio STATIC ${GE_AUDIO_SOURCES} $<TARGET_OBJECTS:ge_sound_codecs>)
target_link_libraries(ge_audio PUBLIC ge_core ge_console)
target_include_directories(ge_audio SYSTEM PRIVATE ${GE_SOUND_CODEC_INCLUDES})
target_compile_definitions(ge_audio PRIVATE DR_MP3_NO_STDIO DR_MP3_FLOAT_OUTPUT)

ge_module(ge_audio EXPORT audio SIMULATION)
