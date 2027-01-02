---
name: vfs
description: "Use for engine/vfs in gameengine2: content files and archives, the pack archive (pak: its checked directory, a file as a view into the archive, the fixture writer) and zip archives (stored, deflated, bzip2, LZMA, zstd; CRC-checked); the one file inside packed or archived bytes (gzip, zstd, xz, bzip2, tar, zip, 7z, LHA, RAR: unpack_one) and the zstd stream recordings are packed with (M23j); the search path over game directories, packs, pk3s, .pk3dir directories and loose files, and its lookup that never allocates; the wad archive and palette pictures (indices, no colours); IWAD and PWAD lump archives (by name, by marker, a level's group); the palette and the colour map (docs/goals.md M18a). Load it to read a file out of an archive, add an archive kind, or when a pack is refused."
---

# Content files

`engine/vfs/` (`ge_vfs`, namespace `ge::vfs`) finds a game's content files where they are
shipped: a search path of game directories, each mounting its packs, zips, unpacked zips and
loose files, every name answered by the source that wins it. Roadmap row M18a's status file
(`docs/goals/M18a.md`) says what has landed and what is open.

| File | What |
| --- | --- |
| `vfs/pak.hpp/.cpp` | The pack archive: `read_pak` (the directory, every entry checked), `pak_find`, `pak_file` (a view into the archive, never a copy), `write_pak` (fixtures) |
| `vfs/wad.hpp/.cpp` | The wad archive and palette pictures: `read_wad` (every lump checked), `wad_find` (any case), `wad_lump` (a view), `read_picture` (a picture lump or a `.lmp` file: width, height, indices), `read_raw_picture` (the font sheet's headerless lump), `write_wad` and `write_picture` (fixtures). Indices only: the colours are the reader's |
| `vfs/lumps.hpp/.cpp` | `IWAD` and `PWAD` lump archives: `read_lumps` (every entry checked), `read_lumps_in` (by place: the header and directory alone, to tell what a file on disk is), `write_lumps` (fixtures). Mounted on a search path like a pack, each lump a file of its plain name, the last one winning; names are not unique, so pictures told by their place come from `lumps_between` (the markers a game names) and a level from `lump_group` (its lumps, all from one archive) |
| `vfs/zip.hpp/.cpp` | Zip archives: `read_zip` (the end record and central directory, every entry checked against its local header), `zip_find`, `zip_unpack` (stored, deflated through `core::inflate_raw`, bzip2, LZMA or zstd; CRC-32 checked), `list_zip_file` and `read_zip_file` (a zip on disk: its directory, or one file, without reading the rest), `write_stored_zip` (fixtures) |
| `vfs/search.hpp/.cpp` | The search path: `add_game` (a game directory: `pak<n>.pak` in number order, then other `*.pak`, `*.pk3` and `*.pk3dir` in name order, then loose files), `add_archive_file` (one archive on disk: prefer it, every search path over the file shares its bytes), `add_archive` (one from memory) and `add_directory` (one source), `find` (folded name, no allocation), `read`, `view` (a pack's or a stored zip entry's bytes, no copy), `stored_name`, `list` (every name and its winner), `shut_sources` (mounted sources passed over by every lookup until opened again: a joined server's packs alone), `read_from_pack` (one file out of a pack or a zip on disk, nothing mounted). An archive mounts the archives in its own top folder over itself (`.pak`, `.pk3`, `.pkz`; four deep; a map's pack is left for its map): § Archives inside archives |
| `vfs/partial.hpp/.cpp` | Files fetched from a server kept in the archive they came from: `archive_origin` (the archive a search path found a file in: name, game folder, entries, the entry, offsets), `partial_name` (`pak1.partial.pak`), `keep_in_partial` (the partial written atomically as a pack or zip with a `.partial` entry; with the last file the archive put together, a pack byte for byte as the server's, and the partial renamed) |
| `vfs/map_pack.hpp/.cpp` | A map's own archive beside it (`maps/<name>.pak`, entries pathed from the game folder): `kMapPackEndings`, `map_pack_name`, `map_pack_stem`, `open_map_pack` (any archive or packing the engine reads, told by its first bytes, mounted as a search path of its own only when it holds its map), `build_map_pack` and `write_map_pack` (map first, the rest by name; a pack, or a stored zip past a pack's 55-byte paths). A game opens it with the map (the shooter kit's `shooter/map_pack_slot.hpp`, behind the classic search path's `find_file`); `docs/levels.md` § Map packs |
| `vfs/unpack.hpp/.cpp` | The one file inside: `wrapping_of` (the layer the first bytes name), `unpack_one` (gzip, zstd, xz, bzip2, tar, zip, 7z, LHA and RAR peeled, at most four deep; an archive's files filtered by the caller's `pick` to exactly one, or refused naming them; a cut zstd frame kept, `truncated`), `write_gzip` (fixtures) |
| `vfs/zstd.hpp/.cpp` | Zstandard: `ZstdLevel` (the chosen setting: level 19, its own 8 MiB window; the long window measured no gain), `zstd_pack`, `zstd_unpack` (frame after frame, to a limit), the stream (`zstd_begin`, `zstd_write`, `zstd_flush`, `zstd_end`) a recorder packs with, `zstd_pack_memory` |
| `vfs/lzma.hpp`, `lzma.cpp`, `lzma_write.cpp` | xz and 7z: `xz_unpack`, `read_7z`, `seven_unpack`, `zip_lzma_unpack`; the writers `xz_pack` and `write_7z` (tests, labs) in their own file so a reader links no encoder |
| `vfs/tar.hpp/.cpp` | Tar: `is_tar` (the checksum), `read_tar` (regular files; GNU and pax long names), `write_tar` (fixtures) |
| `vfs/bzip2.hpp/.cpp` | bzip2: `is_bzip2`, `bzip2_unpack` (stream after stream, to a limit; a cut or damaged stream refused), `bzip2_pack` (fixtures) over the vendored library |
| `vfs/lha.hpp`, `lha.cpp`, `lha_write.cpp` | LHA (`.lzh`, `.lha`, a self-extractor's archive): `is_lha` (a bare archive), `read_lha` (headers of levels 0 to 2, found behind a program), `lha_unpack` (`-lh0-`, `-lh4-` to `-lh7-`, CRC-16 checked), `write_lha` (fixtures: any level and method, which a stock extractor opens) |
| `vfs/rar.hpp/.cpp` | RAR 4 and 5 (`.rar`, plain or solid) through libarchive's RAR readers (BSD-2-Clause, fetched by `cmake/Archives.cmake` as the object library `ge_vfs_rar`, included by `rar.cpp` alone), read from memory: `read_rar`, `rar_unpack` (CRC held, a RAR 5 stored file's by our own header walk, since the reader checks only compressed ones; limit), encrypted archives and later volumes refused; `write_rar` (stored RAR 5 fixtures); packed fixtures in `tests/vfs_rar_packed_test.cpp` |
| `vfs/browse.hpp/.cpp` | The folder browser's logic: `named_as` (a game's extensions, plain or under the packings `unpack_one` peels; an archive with no game name under it is not shown), `list_folder` (`..`, folders by name, files newest first, hidden left out), `user_places` (home, Downloads, Desktop, Documents, the roots), `FolderBrowser` (the selection and a frame's presses); no pixels: a game draws its own page (Shooter's Edge's DEMOS) |
| `vfs/palette.hpp/.cpp` | The palette (768 bytes) and the colour map (64 levels of 256 indices, an optional trailing byte): `read_palette`, `read_colormap`, their writers; sets of any size: `read_palettes`, `read_light_rows` |

## Rules

- **Check the whole directory before handing anything back.** An archive is untrusted input: the
  magic, the directory inside the file, whole entries, terminated paths, and every file inside the
  archive are checked in `read_pak`, so nothing after it can read out of range. A refusal names
  the entry and the byte offset and says what to do (`docs/architecture.md` § Diagnostics).
- **A file is a view.** `pak_file` and the search path's `view` return a span into the archive's
  bytes; the caller keeps the archive (or the search path) alive. Copy only when the bytes must
  outlive it. A stored zip entry is viewed only when its packed size is its size.
- **Names are folded, once.** ASCII case and `\` against `/` are folded as a name is hashed;
  every source's names go through the same fold, so a lookup in any spelling finds the winner and
  `find` never allocates (`tests/vfs_search_test.cpp` counts the allocations).
- **Order is the contract.** Within a game directory: packs by number (pak10 after pak2), then
  pk3s and pk3dirs together by name, then loose files; a later game directory over an earlier one.
  `tests/golden/vfs_search.txt` pins the winner of every name in the fixture tree. A game whose
  client ranks them otherwise says so in its `GameLayout`: `off_prefixes` leaves archives out by
  the start of their names, `top_prefixes` mounts them over all the directory's others.
- **No content in the tree.** Tests and labs make their own archives with `write_pak`. A lab may
  open an archive the user passes at run time (`labs bsp --pak=<file> --map=maps/<name>.bsp`);
  nothing from such an archive is committed, and no doc or lesson names the game it came from.

- **The codecs stay inside `ge_vfs`.** zstd and the LZMA SDK are pinned release archives
  (`cmake/Archives.cmake`), compiled as the object library `ge_vfs_codecs` without the tree's
  warnings and sanitizers and carried in `ge_vfs`'s own archive; only `zstd.cpp` and the
  `lzma*.cpp` files include them, so no public header names them and the package exports no extra
  target. A new codec goes the same way.
- **Sniff, never trust a name.** `unpack_one` tells layers apart by their magic (and a tar by its
  header's checksum); the shared layer holds no game's extension list. A game passes its own
  `pick` (Shooter's Edge's `client::demo_name`) to choose among an archive's files.

## Tests and labs

`tests/vfs_pak_test.cpp`, `tests/vfs_zip_test.cpp`, `tests/vfs_wad_test.cpp`, `tests/vfs_lumps_test.cpp` and
`tests/vfs_palette_test.cpp` (a round trip, every damage refused); `tests/vfs_search_test.cpp` (the
order, case and slashes, views, no allocation, a damaged archive named, the golden file table);
`tests/vfs_unpack_test.cpp` (every layer and stack, the pick, the refusals, a cut zstd frame) and
`tests/vfs_zstd_test.cpp` (round trips, the stream and its flushes, damage and bombs);
`tests/vfs_map_pack_test.cpp` (the names, every kind opened, the order written);
`tests/vfs_fuzz_test.cpp` (thousands of mutated packs, zips and wads: refused or read in range,
never out of it, under the sanitizers). The `pak` lab (`make lab LAB=pak`) shows a search path's
sources, winners and hidden files and draws the palette, the colour map and the pictures; its
smoke run is a fixture tree, and `--root=<dir> --game=<name>` reads content the user points it at
(never committed). The `se-demo-pack` lab (`make lab LAB=se-demo-pack ARGS="--codecs=all
--file=<demo>"`) packs recordings as they are recorded, plays one out of every wrapper and measures
the codecs (ratio, pack and unpack speed, the packer's memory). The `bsp` lab's `--pak` reads its
maps and the palette out of a pack (`bsp` skill).
