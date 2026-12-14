# THE VENDORS' UPSCALERS (M105k; docs/rendering.md § Anti-aliasing and resolution): NVIDIA's DLSS
# and Intel's XeSS. Their SDKs are closed object code under the vendors' own licences: they are
# never committed, fetched here at configure time only when the builder asks (`-DGE_DLSS=ON`,
# `-DGE_XESS=ON`, which accepts the vendor's licence), and they reach only programs under the
# MPL-2.0 tier: `ge_link_vendor_upscalers(<target>)` refuses a target whose directory is GPL (a
# GPL program may not carry closed object code), so Shooter's Edge and the classic games never
# get them.
#
# What a program gets: the library `ge_vendor_upscale` (engine/gpu/vendor/), which registers each
# upscaler built with the Vulkan side device (gpu/native/vendor_upscaler.hpp) from a static
# initializer, and the vendor's run-time library copied beside the program.
#
# The SDK is fetched as a sparse git checkout of the vendor's public repository at a pinned
# commit (only the headers, this platform's libraries and the licence) into GE_DEPS_DIR
# (default .cache/deps/, gitignored).
include_guard(GLOBAL)

option(GE_DLSS "Fetch NVIDIA's DLSS SDK at configure time (accepting its licence) for MPL programs" OFF)
option(GE_XESS "Fetch Intel's XeSS SDK at configure time (accepting its licence) for MPL programs; Windows" OFF)

# THE PINS. Moving one: the tag and the commit together, then run tests/gpu_dlss_test.cpp on a
# machine with the vendor's GPU.
set(GE_DLSS_REPO "https://github.com/NVIDIA/DLSS.git")
set(GE_DLSS_TAG "v310.9.16")
set(GE_DLSS_COMMIT "9981c6350dc58c0ce21f024fd65e31e851c31689")
set(GE_DLSS_VERSION "310.9.16")

set(GE_DEPS_DIR "${PROJECT_SOURCE_DIR}/.cache/deps" CACHE PATH
  "Where prebuilt dependencies are downloaded and unpacked")

# A sparse, shallow checkout of `repo` at `commit` into `dir`, holding `paths` alone. Fails the
# configure with what to do when git or the network refuses.
function(ge_vendor_checkout name repo tag commit dir)
  list(JOIN ARGN " " paths)
  if(EXISTS "${dir}/.git")
    execute_process(COMMAND git -C "${dir}" rev-parse HEAD OUTPUT_VARIABLE have
      OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE rc ERROR_QUIET)
    if(rc EQUAL 0 AND have STREQUAL commit)
      return()
    endif()
    file(REMOVE_RECURSE "${dir}")
  endif()
  find_package(Git QUIET)
  if(NOT GIT_FOUND)
    message(FATAL_ERROR "ge: ${name} is fetched with git, which is not installed: install git, "
      "or configure without it (-D${name}=OFF); skill: gpu.")
  endif()
  message(STATUS "ge: fetching ${name}'s SDK ${tag} into ${dir} (its licence accepted by -D${name}=ON)")
  file(MAKE_DIRECTORY "${dir}")
  set(steps
    "init -q"
    "remote add origin ${repo}"
    "sparse-checkout set --no-cone ${paths}"
    "fetch -q --depth 1 --filter=blob:none origin ${tag}"
    "checkout -q FETCH_HEAD")
  foreach(step IN LISTS steps)
    separate_arguments(args UNIX_COMMAND "${step}")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" ${args} RESULT_VARIABLE rc
      ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
      file(REMOVE_RECURSE "${dir}")
      message(FATAL_ERROR "ge: could not fetch ${name}'s SDK (git ${step}: ${err}). Check the "
        "network, or configure without it (-D${name}=OFF); skill: gpu.")
    endif()
  endforeach()
  execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" rev-parse HEAD OUTPUT_VARIABLE have
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT have STREQUAL commit)
    file(REMOVE_RECURSE "${dir}")
    message(FATAL_ERROR "ge: ${name}'s ${tag} is commit ${have}, not the pinned ${commit}: the "
      "tag moved. Pin the new commit in cmake/VendorUpscalers.cmake after checking it; skill: gpu.")
  endif()
endfunction()

set(GE_VENDOR_UPSCALERS "")
set(GE_VENDOR_RUNTIME "")  # the run-time libraries copied beside a program

if(GE_DLSS)
  if(NOT GE_GPU OR NOT GE_VULKAN_INCLUDE OR APPLE OR EMSCRIPTEN)
    message(FATAL_ERROR "ge: GE_DLSS needs the native Vulkan side path (the Vulkan headers were "
      "not found): install them, or configure with -DGE_DLSS=OFF; skill: gpu.")
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    set(_ge_dlss_plat "Linux_x86_64")
    set(_ge_dlss_static "libnvsdk_ngx.a")
    set(_ge_dlss_runtime "rel/libnvidia-ngx-dlss.so.${GE_DLSS_VERSION}")
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_ge_dlss_plat "Linux_aarch64")
    set(_ge_dlss_static "libnvsdk_ngx.a")
    set(_ge_dlss_runtime "rel/libnvidia-ngx-dlss.so.${GE_DLSS_VERSION}")
  else()
    # Windows's side path is Direct3D 12 (d3d12_side.hpp): DLSS there comes with its D3D12 half.
    message(FATAL_ERROR "ge: DLSS runs on Linux's Vulkan side path today (Windows's Direct3D 12 "
      "half is still to come, M105k). next: configure with -DGE_DLSS=OFF here; see docs/goals/M105.md")
  endif()
  set(_ge_dlss_dir "${GE_DEPS_DIR}/dlss-${GE_DLSS_TAG}")
  ge_vendor_checkout(GE_DLSS "${GE_DLSS_REPO}" "${GE_DLSS_TAG}" "${GE_DLSS_COMMIT}" "${_ge_dlss_dir}"
    /include/ /LICENSE.txt "/lib/${_ge_dlss_plat}/${_ge_dlss_static}"
    "/lib/${_ge_dlss_plat}/${_ge_dlss_runtime}")
  add_library(ge_dlss_sdk STATIC IMPORTED GLOBAL)
  set_target_properties(ge_dlss_sdk PROPERTIES
    IMPORTED_LOCATION "${_ge_dlss_dir}/lib/${_ge_dlss_plat}/${_ge_dlss_static}"
    INTERFACE_INCLUDE_DIRECTORIES "${_ge_dlss_dir}/include")
  if(NOT WIN32)
    set_property(TARGET ge_dlss_sdk APPEND PROPERTY INTERFACE_LINK_LIBRARIES ${CMAKE_DL_LIBS} stdc++)
  endif()
  list(APPEND GE_VENDOR_UPSCALERS dlss)
  list(APPEND GE_VENDOR_RUNTIME "${_ge_dlss_dir}/lib/${_ge_dlss_plat}/${_ge_dlss_runtime}")
  message(STATUS "ge: DLSS ${GE_DLSS_VERSION} on: MPL programs that call ge_link_vendor_upscalers get it")
endif()

if(GE_XESS)
  message(FATAL_ERROR "ge: XeSS is not wired yet (M105k). next: configure with -DGE_XESS=OFF; see docs/goals/M105.md")
endif()

if(GE_VENDOR_UPSCALERS)
  add_library(ge_vendor_upscale STATIC)
  foreach(kind IN LISTS GE_VENDOR_UPSCALERS)
    target_sources(ge_vendor_upscale PRIVATE "${PROJECT_SOURCE_DIR}/engine/gpu/vendor/${kind}.cpp")
  endforeach()
  target_include_directories(ge_vendor_upscale PRIVATE "${GE_VULKAN_INCLUDE}")
  target_link_libraries(ge_vendor_upscale PUBLIC ge_gpu PRIVATE ge_flags)
  if(GE_DLSS)
    target_link_libraries(ge_vendor_upscale PRIVATE ge_dlss_sdk)
  endif()
endif()

# `target` gets the vendors' upscalers built here, when its directory is under the MPL-2.0 tier;
# a GPL program is refused (it may not carry closed object code). Nothing when none is built.
function(ge_link_vendor_upscalers target)
  if(NOT GE_VENDOR_UPSCALERS)
    return()
  endif()
  include("${PROJECT_SOURCE_DIR}/cmake/Licence.cmake")
  get_target_property(dir ${target} SOURCE_DIR)
  ge_dir_licence("${dir}" tier)
  if(NOT tier STREQUAL "MPL-2.0")
    message(FATAL_ERROR "ge: ${target} is ${tier}: the vendors' upscalers (${GE_VENDOR_UPSCALERS}) "
      "are closed object code and reach MPL-2.0 programs only. next: remove "
      "ge_link_vendor_upscalers(${target}) from its CMake file; see docs/rendering.md")
  endif()
  # The static initializers that register each upscaler live in objects nothing else names.
  target_link_libraries(${target} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,ge_vendor_upscale>")
  foreach(lib IN LISTS GE_VENDOR_RUNTIME)
    get_filename_component(name "${lib}" NAME)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${lib}" "$<TARGET_FILE_DIR:${target}>/${name}")
  endforeach()
endfunction()
