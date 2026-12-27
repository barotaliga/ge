# VA-API's HEADERS (libva, MIT): the types and structures of the Linux interface to a graphics
# card's video encoder (engine/capture/vaapi.cpp, docs/replays.md § The platform's encoders). Only the
# headers are used, off the release archive pinned by version and SHA-256 in GE_DEPS_DIR: nothing
# of libva is built or linked, since the program opens the player's own library when it runs
# (engine/capture/va_api.hpp). So the build needs no package installed, the program starts on a
# machine without the library, and the published package (GE_ENCODERS off) has none of it.
#
# Moving the pin: change the version and the hash together, then rerun
# tests/capture_vaapi_test.cpp. A newer header speaks to an older library: the interface only grows.
#
# Defines: GE_VAAPI_INCLUDE.
include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/FetchFile.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Archives.cmake)  # ge_archive_unpack

set(GE_LIBVA_VERSION "2.22.0")
set(GE_LIBVA_SHA256 "e3da2250654c8d52b3f59f8cb3f3d8e7fb1a2ee64378dbc400fbc5663de7edb8")

set(_ge_libva_archive "${GE_DEPS_DIR}/libva-${GE_LIBVA_VERSION}.tar.bz2")
ge_fetch_file("libva ${GE_LIBVA_VERSION} (its headers)"
  "https://github.com/intel/libva/releases/download/${GE_LIBVA_VERSION}/libva-${GE_LIBVA_VERSION}.tar.bz2"
  ${GE_LIBVA_SHA256} "${_ge_libva_archive}")
ge_archive_unpack("${_ge_libva_archive}" "${GE_DEPS_DIR}/libva-${GE_LIBVA_VERSION}-src"
  ${GE_LIBVA_SHA256})
set(GE_VAAPI_INCLUDE "${GE_DEPS_DIR}/libva-${GE_LIBVA_VERSION}-src/libva-${GE_LIBVA_VERSION}")
