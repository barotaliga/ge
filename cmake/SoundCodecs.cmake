# THE COMPRESSED SOUND READERS the engine does not write itself (engine/audio/sound_file.hpp), each
# pinned by version and SHA-256 and compiled from its own sources as one object library, ge_sound_codecs,
# which goes into ge_audio's archive: a consumer of the package needs nothing more.
#
#   Ogg Vorbis  libogg and libvorbis, by Xiph (BSD-3-Clause): the format's own decoder. A map or a
#               film from a stranger may carry sounds, so the reader is the one that is kept
#               hardened, not the smallest one.
#   MP3         dr_mp3 (public domain or MIT-0, one header): it takes off the padding an encoder
#               adds, so a loop has no gap. Plain C, no SIMD: the same samples on every processor.
#
# engine/audio/sound_file_ogg.cpp and sound_file_mp3.cpp are the only code that includes them.
# Moving a pin: change the version and the hash together and rerun tests/audio_sound_file_test.cpp.
include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/FetchFile.cmake)
enable_language(C)

set(GE_OGG_VERSION "1.3.6")
set(GE_OGG_SHA256 "83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638")
set(GE_VORBIS_VERSION "1.3.7")
set(GE_VORBIS_SHA256 "0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab")
set(GE_DR_MP3_TAG "mp3-0.7.3")
set(GE_DR_MP3_SHA256 "d80e6800ddde29d50988ce894affe601858802d1bb8f047f98b84b33ae66c11a")

ge_fetch_file("libogg ${GE_OGG_VERSION}"
  "https://github.com/xiph/ogg/releases/download/v${GE_OGG_VERSION}/libogg-${GE_OGG_VERSION}.tar.gz"
  ${GE_OGG_SHA256} "${GE_DEPS_DIR}/libogg-${GE_OGG_VERSION}.tar.gz")
ge_fetch_file("libvorbis ${GE_VORBIS_VERSION}"
  "https://github.com/xiph/vorbis/releases/download/v${GE_VORBIS_VERSION}/libvorbis-${GE_VORBIS_VERSION}.tar.gz"
  ${GE_VORBIS_SHA256} "${GE_DEPS_DIR}/libvorbis-${GE_VORBIS_VERSION}.tar.gz")
set(GE_DR_MP3_INCLUDE "${GE_DEPS_DIR}/dr_libs-${GE_DR_MP3_TAG}")
ge_fetch_file("dr_mp3.h"
  "https://raw.githubusercontent.com/mackron/dr_libs/${GE_DR_MP3_TAG}/dr_mp3.h"
  ${GE_DR_MP3_SHA256} "${GE_DR_MP3_INCLUDE}/dr_mp3.h")

set(_ge_ogg "${GE_DEPS_DIR}/libogg-${GE_OGG_VERSION}")
set(_ge_vorbis "${GE_DEPS_DIR}/libvorbis-${GE_VORBIS_VERSION}")
foreach(_ge_dir IN ITEMS "${_ge_ogg}" "${_ge_vorbis}")
  if(NOT EXISTS "${_ge_dir}/.ge-unpacked")
    file(ARCHIVE_EXTRACT INPUT "${_ge_dir}.tar.gz" DESTINATION "${GE_DEPS_DIR}")
    file(TOUCH "${_ge_dir}/.ge-unpacked")
  endif()
endforeach()

# What libogg's own configure writes: its number types. And dr_mp3's implementation, one C file.
set(_ge_codecs_made "${CMAKE_BINARY_DIR}/sound-codecs")
file(CONFIGURE OUTPUT "${_ge_codecs_made}/ogg/config_types.h" CONTENT
"#pragma once
#include <stdint.h>
typedef int16_t ogg_int16_t;
typedef uint16_t ogg_uint16_t;
typedef int32_t ogg_int32_t;
typedef uint32_t ogg_uint32_t;
typedef int64_t ogg_int64_t;
typedef uint64_t ogg_uint64_t;
")
file(CONFIGURE OUTPUT "${_ge_codecs_made}/dr_mp3.c" CONTENT
"#define DR_MP3_IMPLEMENTATION
#include \"dr_mp3.h\"
")

# libvorbis less its encoder's front (vorbisenc.c) and its tools.
set(_ge_vorbis_sources "")
foreach(f IN ITEMS analysis bitrate block codebook envelope floor0 floor1 info lookup lpc lsp mapping0
                   mdct psy registry res0 sharedbook smallft synthesis vorbisfile window)
  list(APPEND _ge_vorbis_sources "${_ge_vorbis}/lib/${f}.c")
endforeach()
add_library(ge_sound_codecs OBJECT "${_ge_ogg}/src/bitwise.c" "${_ge_ogg}/src/framing.c"
  ${_ge_vorbis_sources} "${_ge_codecs_made}/dr_mp3.c")
set(GE_SOUND_CODEC_INCLUDES "${_ge_codecs_made}" "${_ge_ogg}/include" "${_ge_vorbis}/include"
  "${GE_DR_MP3_INCLUDE}")
target_include_directories(ge_sound_codecs SYSTEM PRIVATE ${GE_SOUND_CODEC_INCLUDES}
  "${_ge_vorbis}/lib")
target_compile_definitions(ge_sound_codecs PRIVATE DR_MP3_NO_STDIO DR_MP3_NO_SIMD
  DR_MP3_FLOAT_OUTPUT $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
target_compile_options(ge_sound_codecs PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)
set_target_properties(ge_sound_codecs PROPERTIES POSITION_INDEPENDENT_CODE ON)
