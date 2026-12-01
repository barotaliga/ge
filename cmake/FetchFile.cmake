# One pinned file downloaded into GE_DEPS_DIR and checked against its SHA-256:
# `ge_fetch_file(<what> <url> <sha256> <dest>)`. A file already there with the right hash is
# kept, so a build downloads each file once (CI caches GE_DEPS_DIR). Used for the single-header
# and single-file dependencies that have no release archive (the UI's font rasterizer, its fonts).
include_guard(GLOBAL)

set(GE_DEPS_DIR "${PROJECT_SOURCE_DIR}/.cache/deps" CACHE PATH
  "Where prebuilt dependencies are downloaded and unpacked")

function(ge_fetch_file what url sha256 dest)
  if(EXISTS "${dest}")
    file(SHA256 "${dest}" have)
    if(have STREQUAL sha256)
      return()
    endif()
  endif()
  # A host's hiccup (an HTTP 5xx, a reset) is retried after 2, 4 and 8 seconds before the build
  # gives up.
  set(wait 2)
  foreach(attempt RANGE 1 4)
    message(STATUS "ge: downloading ${what} into ${dest} (try ${attempt} of 4)")
    # The hash is checked here, not by EXPECTED_HASH, which turns a failed download into an error
    # before its status can be read.
    file(DOWNLOAD "${url}" "${dest}" STATUS status)
    list(GET status 0 code)
    list(GET status 1 why)
    if(code EQUAL 0)
      file(SHA256 "${dest}" have)
      if(have STREQUAL sha256)
        return()
      endif()
      set(why "its SHA-256 was ${have}")
    endif()
    file(REMOVE "${dest}")
    if(attempt LESS 4)
      message(STATUS "ge: ${what} did not download (${why}); trying again in ${wait} s")
      execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep ${wait})
      math(EXPR wait "${wait} * 2")
    endif()
  endforeach()
  message(FATAL_ERROR "ge: could not download ${what} (${why}) from ${url} after 4 tries. Check "
    "the network, or place the file (SHA-256 ${sha256}) at ${dest} by hand; skill: build.")
endfunction()
