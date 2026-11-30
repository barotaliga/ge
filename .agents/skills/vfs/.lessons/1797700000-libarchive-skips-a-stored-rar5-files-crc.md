---
title: libarchive holds a compressed RAR 5 file to its CRC-32 but not a stored one; rar.cpp checks every file itself
date: 2026-11-30
scope: engine/vfs/rar.cpp, cmake/Archives.cmake
concepts: [rar, rar5, libarchive, crc, stored, rar5-writer, directory]
---

libarchive's RAR 5 reader runs its checksum check only when its unpacker has written the whole
file, which a stored (method 0) file never does, so a damaged stored file read back whole and
`tests/vfs_rar_test.cpp`'s flipped byte went unnoticed. `rar.cpp` walks the RAR 5 headers
(`rar5_crcs`) and holds every file to the CRC-32 its header records after the read. The reader
also refuses a RAR 5 file or directory header with no data-area flag ("no data found in
file/service block"), so `write_rar` writes a directory with an empty data area. Moving the
libarchive pin: rerun both RAR tests, since either behaviour may change.
