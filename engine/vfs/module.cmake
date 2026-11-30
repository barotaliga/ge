# Content files (engine/vfs): the search path over game directories, packs, zips (stored,
# deflated through core's inflater, LZMA and zstd) and loose files; the wad and its pictures; the
# palette and the colour map; the one file inside packed or archived bytes (gzip, zstd, xz, bzip2,
# tar, zip, 7z, LHA, RAR) and the zstd stream a recording is packed with. The codecs (zstd, the LZMA
# SDK, bzip2, libarchive's RAR readers) are cmake/Archives.cmake's object libraries, carried inside
# ge_vfs so the package exports nothing more.
include(cmake/Archives.cmake)
file(GLOB GE_VFS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/vfs/*.cpp)
add_library(ge_vfs STATIC ${GE_VFS_SOURCES} $<TARGET_OBJECTS:ge_vfs_codecs>
  $<TARGET_OBJECTS:ge_vfs_rar>)
target_link_libraries(ge_vfs PUBLIC ge_core ge_console)
target_include_directories(ge_vfs SYSTEM PRIVATE ${GE_ZSTD_INCLUDE} ${GE_LZMA_INCLUDE}
  ${GE_BZIP2_INCLUDE})

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/engine/vfs/rar.cpp PROPERTIES
  INCLUDE_DIRECTORIES "${GE_LIBARCHIVE_INCLUDE}" COMPILE_DEFINITIONS "LIBARCHIVE_STATIC=1")
if(WIN32)
  target_link_libraries(ge_vfs PRIVATE bcrypt)  # libarchive's temporary names (never made here)
endif()

ge_module(ge_vfs EXPORT vfs)
