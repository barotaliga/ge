# THE ARCHIVES' CODECS (engine/vfs, the `vfs` skill): zstd (BSD-3-Clause, the licence we take of
# its BSD-or-GPLv2 pair) to pack recordings and read `.zst` files, and the LZMA SDK (public domain)
# to read `.xz` files and `.7z` archives, and bzip2 (its own BSD-style licence) to read `.bz2` files
# and zip entries of method 12, which downloaded recordings of the classic games often are, and
# libarchive's RAR readers (BSD-2-Clause) to read `.rar` archives. Each is downloaded as its
# release archive pinned by version and SHA-256 into GE_DEPS_DIR (default .cache/deps/,
# gitignored, cached by CI), unpacked once, and its C sources compiled into an object library
# (ge_vfs_codecs, ge_vfs_rar) whose objects ge_vfs carries. So no public header of the engine
# names any of them, a consumer of the package needs none, and the tree's warnings and
# sanitizers (ge_flags) never meet their code.
#
# Only engine/vfs/zstd.cpp includes zstd, only engine/vfs/lzma.cpp the LZMA SDK, only
# engine/vfs/bzip2.cpp bzip2 and only engine/vfs/rar.cpp libarchive.
#
# What is compiled, and why not more:
# - zstd: lib/common, lib/compress and lib/decompress, single-threaded, without the x86 assembly
#   of the Huffman decoder (ZSTD_DISABLE_ASM: one portable C path on every compiler; the lab
#   `se-demo-pack` measures the decode speed it leaves), without the legacy formats (before 0.8)
#   and without the dictionary builder (recordings are megabytes, where a dictionary gains
#   nothing: docs/goals/M23j.md has the measurement).
# - the LZMA SDK: the decoders a 7z archive or an xz stream may name (LZMA, LZMA2, PPMd, the
#   branch filters, BCJ2, delta), the 7z archive reader and the xz unpacker, and the LZMA and xz
#   encoders, all single-threaded (Z7_ST). The encoders write the tests' and the labs' `.7z` and
#   `.xz` files and are the lab's LZMA rows against zstd; a game that never calls
#   engine/vfs/lzma.hpp's writers links none of them (the linker takes only objects it needs).
# - bzip2: the library's seven files without its command-line programs, built with
#   BZ_NO_STDIO (no file calls, errors come back as codes); the compressor writes the tests' files.
#
# Moving a pin: change the version and the hash together, then rerun tests/vfs_unpack_test.cpp,
# tests/vfs_zstd_test.cpp, tests/vfs_rar_test.cpp and the `se-demo-pack` lab.
#
# Defines: the object libraries ge_vfs_codecs and ge_vfs_rar, and GE_ZSTD_INCLUDE, GE_LZMA_INCLUDE,
# GE_BZIP2_INCLUDE, GE_LIBARCHIVE_INCLUDE.
include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/FetchFile.cmake)
enable_language(C)

set(GE_ZSTD_VERSION "1.5.7")
set(GE_ZSTD_SHA256 "eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3")
set(GE_LZMA_VERSION "2501")
set(GE_LZMA_TAG "25.01")
set(GE_LZMA_SHA256 "cbc3babd589d971e45971d787ff100be8aaa5eab15b2694497ec3e447009e1f2")
set(GE_BZIP2_VERSION "1.0.8")
set(GE_BZIP2_SHA256 "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269")

# ge_archive_unpack(<archive> <dir>): the archive's contents in <dir>, unpacked once (a stamp
# holds the archive's hash, so a moved pin unpacks again).
function(ge_archive_unpack archive dir sha)
  set(stamp "${dir}/.ge-unpacked")
  if(EXISTS "${stamp}")
    file(READ "${stamp}" have)
    if(have STREQUAL sha)
      return()
    endif()
  endif()
  file(REMOVE_RECURSE "${dir}")
  file(MAKE_DIRECTORY "${dir}")
  file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dir}")
  file(WRITE "${stamp}" "${sha}")
endfunction()

set(_ge_zstd_archive "${GE_DEPS_DIR}/zstd-${GE_ZSTD_VERSION}.tar.gz")
ge_fetch_file("zstd ${GE_ZSTD_VERSION}"
  "https://github.com/facebook/zstd/releases/download/v${GE_ZSTD_VERSION}/zstd-${GE_ZSTD_VERSION}.tar.gz"
  ${GE_ZSTD_SHA256} "${_ge_zstd_archive}")
ge_archive_unpack("${_ge_zstd_archive}" "${GE_DEPS_DIR}/zstd-${GE_ZSTD_VERSION}" ${GE_ZSTD_SHA256})
set(_ge_zstd_lib "${GE_DEPS_DIR}/zstd-${GE_ZSTD_VERSION}/zstd-${GE_ZSTD_VERSION}/lib")
set(GE_ZSTD_INCLUDE "${_ge_zstd_lib}")

# The SDK from 7-Zip's own GitHub release (the same file as on its website, the same SHA-256):
# GitHub's hosts are the ones every runner already reaches, so one site down stops no build.
set(_ge_lzma_archive "${GE_DEPS_DIR}/lzma${GE_LZMA_VERSION}.7z")
ge_fetch_file("the LZMA SDK ${GE_LZMA_VERSION}"
  "https://github.com/ip7z/7zip/releases/download/${GE_LZMA_TAG}/lzma${GE_LZMA_VERSION}.7z"
  ${GE_LZMA_SHA256} "${_ge_lzma_archive}")
ge_archive_unpack("${_ge_lzma_archive}" "${GE_DEPS_DIR}/lzma${GE_LZMA_VERSION}" ${GE_LZMA_SHA256})
set(_ge_lzma_c "${GE_DEPS_DIR}/lzma${GE_LZMA_VERSION}/C")
set(GE_LZMA_INCLUDE "${_ge_lzma_c}")

set(_ge_bzip2_archive "${GE_DEPS_DIR}/bzip2-${GE_BZIP2_VERSION}.tar.gz")
ge_fetch_file("bzip2 ${GE_BZIP2_VERSION}"
  "https://sourceware.org/pub/bzip2/bzip2-${GE_BZIP2_VERSION}.tar.gz"
  ${GE_BZIP2_SHA256} "${_ge_bzip2_archive}")
ge_archive_unpack("${_ge_bzip2_archive}" "${GE_DEPS_DIR}/bzip2-${GE_BZIP2_VERSION}"
  ${GE_BZIP2_SHA256})
set(_ge_bzip2_dir "${GE_DEPS_DIR}/bzip2-${GE_BZIP2_VERSION}/bzip2-${GE_BZIP2_VERSION}")
set(GE_BZIP2_INCLUDE "${_ge_bzip2_dir}")
set(_ge_bzip2_sources)
foreach(f blocksort huffman crctable randtable compress decompress bzlib)
  list(APPEND _ge_bzip2_sources "${_ge_bzip2_dir}/${f}.c")
endforeach()

file(GLOB _ge_zstd_sources "${_ge_zstd_lib}/common/*.c" "${_ge_zstd_lib}/compress/*.c"
  "${_ge_zstd_lib}/decompress/*.c")
set(_ge_lzma_sources)
foreach(f 7zArcIn 7zBuf 7zCrc 7zCrcOpt 7zDec 7zStream Bcj2 Bra Bra86 BraIA64 CpuArch Delta
    Lzma2Dec LzmaDec Ppmd7 Ppmd7Dec Sha256 Sha256Opt Xz XzCrc64 XzCrc64Opt XzDec
    Alloc LzFind LzFindOpt LzmaEnc Lzma2Enc XzEnc)
  list(APPEND _ge_lzma_sources "${_ge_lzma_c}/${f}.c")
endforeach()

add_library(ge_vfs_codecs OBJECT ${_ge_zstd_sources} ${_ge_lzma_sources} ${_ge_bzip2_sources})
set_target_properties(ge_vfs_codecs PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 99)
target_include_directories(ge_vfs_codecs PRIVATE "${_ge_zstd_lib}" "${_ge_zstd_lib}/common"
  "${_ge_lzma_c}" "${_ge_bzip2_dir}")
target_compile_definitions(ge_vfs_codecs PRIVATE ZSTD_DISABLE_ASM=1 ZSTD_LEGACY_SUPPORT=0
  ZSTD_MULTITHREAD_SUPPORT_DEFAULT=0 Z7_ST Z7_PPMD_SUPPORT BZ_NO_STDIO)
if(MSVC)
  target_compile_options(ge_vfs_codecs PRIVATE /w)
else()
  target_compile_options(ge_vfs_codecs PRIVATE -w)
endif()

# libarchive's two RAR readers (BSD-2-Clause; the PPMd model it carries is public domain and its
# BLAKE2 code CC0), for `.rar` archives of both generations. Only engine/vfs/rar.cpp includes it.
# What is compiled: the read core (the archive object, reading from memory, entries, strings,
# times), the RAR 4 and RAR 5 format readers and what they call (PPMd var. H, BLAKE2sp); no other
# format, no filter but "none", no writer, no disk access, no zlib (its own CRC-32). Its
# configuration header is written here per platform, as its own build would probe it.
set(GE_LIBARCHIVE_VERSION "3.8.1")
set(GE_LIBARCHIVE_SHA256 "19f917d42d530f98815ac824d90c7eaf648e9d9a50e4f309c812457ffa5496b5")

set(_ge_la "${GE_DEPS_DIR}/libarchive-${GE_LIBARCHIVE_VERSION}")
set(_ge_la_archive "${_ge_la}.tar.xz")
ge_fetch_file("libarchive ${GE_LIBARCHIVE_VERSION}"
  "https://github.com/libarchive/libarchive/releases/download/v${GE_LIBARCHIVE_VERSION}/libarchive-${GE_LIBARCHIVE_VERSION}.tar.xz"
  ${GE_LIBARCHIVE_SHA256} "${_ge_la_archive}")
set(_ge_la_stamp "${_ge_la}/.unpacked-${GE_LIBARCHIVE_SHA256}")
if(NOT EXISTS "${_ge_la_stamp}")
  file(ARCHIVE_EXTRACT INPUT "${_ge_la_archive}" DESTINATION "${GE_DEPS_DIR}")
  file(TOUCH "${_ge_la_stamp}")
endif()
set(GE_LIBARCHIVE_INCLUDE "${_ge_la}/libarchive")

set(_ge_la_cfg [=[
#pragma once
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_ERRNO_H 1
#define HAVE_LIMITS_H 1
#define HAVE_WCHAR_H 1
#define HAVE_FCNTL_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_TIME_H 1
#define HAVE_LOCALE_H 1
#define HAVE_STDARG_H 1
#define HAVE_DECL_SIZE_MAX 1
#define HAVE_DECL_INT32_MAX 1
#define HAVE_DECL_INT32_MIN 1
#define HAVE_DECL_UINT32_MAX 1
#define HAVE_DECL_INT64_MAX 1
#define HAVE_DECL_INT64_MIN 1
#define HAVE_DECL_UINT64_MAX 1
#define HAVE_DECL_UINTMAX_MAX 1
#define HAVE_DECL_INTMAX_MAX 1
#define HAVE_DECL_INTMAX_MIN 1
#define HAVE_WCSCPY 1
#define HAVE_WCSLEN 1
#define HAVE_WMEMCMP 1
#define HAVE_WMEMCPY 1
#define HAVE_WMEMMOVE 1
#define HAVE_MBRTOWC 1
#define HAVE_WCRTOMB 1
#define HAVE_INTMAX_T 1
#define HAVE_UINTMAX_T 1
#define HAVE_UNSIGNED_LONG_LONG 1
#define HAVE_LONG_LONG_INT 1
]=])
if(WIN32)
  string(APPEND _ge_la_cfg [=[
#define HAVE_IO_H 1
#define HAVE_DIRECT_H 1
#define HAVE_PROCESS_H 1
#define HAVE_WINDOWS_H 1
#define HAVE_BCRYPT_H 1
#define HAVE__CTIME64_S 1
#define HAVE__FSEEKI64 1
#define HAVE__GET_TIMEZONE 1
#define HAVE__MKGMTIME 1
#define HAVE__MKGMTIME64 1
#define HAVE__LOCALTIME64_S 1
#define HAVE__GMTIME64_S 1
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define gid_t short
#define uid_t short
#define id_t short
#ifdef _MSC_VER
#define mode_t unsigned short
#define pid_t int
#define ssize_t __int64
#endif
]=])
else()
  string(APPEND _ge_la_cfg [=[
#define HAVE_UNISTD_H 1
#define HAVE_WCTYPE_H 1
#define HAVE_TIMEGM 1
#define HAVE_GMTIME_R 1
#define HAVE_LOCALTIME_R 1
]=])
endif()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/ge_libarchive/config.h" CONTENT "${_ge_la_cfg}")

set(_ge_la_sources)
foreach(f read read_open_memory read_set_options read_support_format_rar read_support_format_rar5
    read_support_filter_none entry entry_sparse entry_xattr acl string string_sprintf util
    check_magic virtual options time ppmd7 blake2s_ref blake2sp_ref)
  list(APPEND _ge_la_sources "${_ge_la}/libarchive/archive_${f}.c")
endforeach()
if(WIN32)
  list(APPEND _ge_la_sources "${_ge_la}/libarchive/archive_windows.c")
endif()
add_library(ge_vfs_rar OBJECT ${_ge_la_sources})
set_target_properties(ge_vfs_rar PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 99)
target_include_directories(ge_vfs_rar PRIVATE "${CMAKE_BINARY_DIR}/ge_libarchive"
  "${GE_LIBARCHIVE_INCLUDE}")
target_compile_definitions(ge_vfs_rar PRIVATE HAVE_CONFIG_H=1 LIBARCHIVE_STATIC=1)
if(MSVC)
  target_compile_options(ge_vfs_rar PRIVATE /w)
  target_compile_definitions(ge_vfs_rar PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(ge_vfs_rar PRIVATE -w)
endif()
