# THE NATIVE SIDE PATH's Mac dependency: metal-cpp (Apache-2.0), Apple's header-only C++ interface to
# Metal, Foundation, QuartzCore and MetalFX, downloaded as Apple's release zip and checked against
# its SHA-256 (the gpu skill). Only engine/gpu/native/metal_side.cpp includes it, and it compiles the
# implementation, so no public header of the engine names metal-cpp. Apple builds only.
#
# The zip is unpacked once into GE_DEPS_DIR (default .cache/deps/, gitignored, shared by every preset
# and cached by CI). Its licence is the LICENSE.txt beside the headers.
#
# Defines: GE_METAL_CPP_INCLUDE, the directory that holds Metal/Metal.hpp.
include_guard(GLOBAL)

# THE PIN. Moving it: change the release and the hash together, then rerun
# tests/gpu_metal_side_test.cpp on a Mac.
set(GE_METAL_CPP_RELEASE "macOS15_iOS18")
set(GE_METAL_CPP_SHA256 "0433df1e0ab13c2b0becbd78665071e3fa28381e9714a3fce28a497892b8a184")

set(GE_DEPS_DIR "${PROJECT_SOURCE_DIR}/.cache/deps" CACHE PATH
  "Where prebuilt dependencies are downloaded and unpacked")
set(_ge_mcpp_root "${GE_DEPS_DIR}/metal-cpp-${GE_METAL_CPP_RELEASE}")
set(GE_METAL_CPP_INCLUDE "${_ge_mcpp_root}/metal-cpp")
set(_ge_mcpp_zip "${GE_DEPS_DIR}/metal-cpp_${GE_METAL_CPP_RELEASE}.zip")
if(NOT EXISTS "${GE_METAL_CPP_INCLUDE}/Metal/Metal.hpp")
  if(EXISTS "${_ge_mcpp_zip}")
    file(SHA256 "${_ge_mcpp_zip}" _ge_mcpp_have)
  endif()
  if(NOT EXISTS "${_ge_mcpp_zip}" OR NOT _ge_mcpp_have STREQUAL GE_METAL_CPP_SHA256)
    message(STATUS "ge: downloading metal-cpp ${GE_METAL_CPP_RELEASE} into ${_ge_mcpp_root}")
    file(DOWNLOAD
      "https://developer.apple.com/metal/cpp/files/metal-cpp_${GE_METAL_CPP_RELEASE}.zip"
      "${_ge_mcpp_zip}"
      EXPECTED_HASH SHA256=${GE_METAL_CPP_SHA256}
      STATUS _ge_mcpp_status)
    list(GET _ge_mcpp_status 0 _ge_mcpp_code)
    if(NOT _ge_mcpp_code EQUAL 0)
      list(GET _ge_mcpp_status 1 _ge_mcpp_why)
      file(REMOVE "${_ge_mcpp_zip}")
      message(FATAL_ERROR "ge: could not download metal-cpp ${GE_METAL_CPP_RELEASE} "
        "(${_ge_mcpp_why}). Check the network, or place the zip (SHA-256 ${GE_METAL_CPP_SHA256}) "
        "at ${_ge_mcpp_zip} by hand; skill: gpu.")
    endif()
  endif()
  file(ARCHIVE_EXTRACT INPUT "${_ge_mcpp_zip}" DESTINATION "${_ge_mcpp_root}")
endif()
