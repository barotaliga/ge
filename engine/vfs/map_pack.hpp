// A MAP PACK: one archive beside a map that holds everything the map needs, so a map is one file
// to hand on. `maps/2forts5.pak` (or `.pk3`, `.pkz`: any archive the search path mounts) stands
// beside where `maps/2forts5.bsp` would be, and its entries are pathed from the game folder, not
// from the pack: `maps/2forts5.bsp`, `sound/ambience/wind.wav`, `progs/flag.mdl`. A pack that does
// not hold its own map's file is not a map pack and is left alone.
//
// THE KINDS, told by the pack's first bytes, never its name: a pack archive or a zip (whatever it
// is called: `.pk3`, `.pkz`, `.zip`) is mounted as it is; a 7z, RAR or LHA archive and a tar are
// unpacked whole into memory; a gzip, zstd, xz or bzip2 layer is peeled first (`.tar.gz`), and
// when what is under it is no archive it is the map's file alone (`maps/2forts5.gz`). Every
// archive and packing the engine reads anywhere (engine/vfs/unpack.hpp) is read here.
//
// A map pack is OPENED WHEN ITS MAP IS (`open_map_pack`), never with the game folder: a folder
// of a thousand maps mounts none of them until one is played. What it holds ranks BELOW everything
// the game mounted, so it fills in what the game lacks and replaces nothing a player already has.
// Two maps that share a sound each carry their own copy: a pack is whole on its own.
//
// WRITING ONE (`build_map_pack`, `write_map_pack`): the map's file first, the rest by name; a pack
// archive when every path fits a pack's 55 bytes, else a zip of stored entries (`.pk3`). Written
// to a temporary file and renamed in, so a map pack on disk is never half written. The same files
// give the same bytes on every platform.
//
// ge:summary A map's own archive beside it (maps/<name>.pak): found, opened with the map, written
// ge:keywords map-pack map-pak map_pack level-pack maps-folder self-contained open_map_pack
// ge:keywords build_map_pack write_map_pack map_pack_name map_pack_stem pak pk3 pkz distribute
// ge:keywords zip 7z gz tar-gz tgz rar lha lzh zst xz bz2
// ge:keywords appended-zip map-with-zip open_appended_map_pack
// ge:skill vfs
// ge:test tests/vfs_map_pack_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "vfs/search.hpp"

namespace ge::vfs {

// The endings a map pack may have, the one looked for first first.
inline constexpr std::array<std::string_view, 18> kMapPackEndings = {
    ".pak", ".pk3",     ".pkz",    ".zip",     ".7z",  ".rar", ".lzh", ".lha", ".tar.gz",
    ".tgz", ".tar.zst", ".tar.xz", ".tar.bz2", ".tar", ".gz",  ".zst", ".xz",  ".bz2"};

// The pack's name for a map's file and an ending: ("maps/2forts5.bsp", ".pak") gives
// "maps/2forts5.pak"; "" when the map's file has no ending to replace.
std::string map_pack_name(std::string_view map_file, std::string_view ending);
// A file's name without its map pack ending ("maps/2forts5.pak" gives "maps/2forts5"), any letter
// case; empty when it has none of the endings.
std::string_view map_pack_stem(std::string_view file);

// Mounts the archive `bytes` (read from `name`) as the map pack of `map_file` into `*out`, which
// is emptied first. False with the reason when the archive does not read, or holds no `map_file`
// (then it is some other archive: `*error` says so).
bool open_map_pack(const std::string& name, std::vector<uint8_t> bytes, std::string_view map_file,
                   SearchPath* out, std::string* error);

// A MAP WITH ITS FILES APPENDED: the map's own file with a zip of what it needs on its end (each
// entry pathed from the game folder), which some servers hand out in place of a pack. Mounts that
// zip into `*out` (emptied first); false when `bytes` carry none.
bool open_appended_map_pack(const std::string& name, std::span<const uint8_t> bytes,
                            SearchPath* out);

using NamedFiles = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

// The archive of `files` (path from the game folder, bytes) as the map pack of `map_file`: that
// file first, the others by folded name; `*zip` says which kind was written. A name stored twice
// (in any letter case) keeps its first. False when `files` holds no `map_file` or the archive
// cannot be written.
bool build_map_pack(const NamedFiles& files, std::string_view map_file, std::vector<uint8_t>* out,
                    bool* zip, std::string* error);

struct MapPackWritten {
  std::string on_disk;  // `<dir>/maps/<name>.pak` or `.pk3`
  bool zip = false;
  uint32_t files = 0;
  uint64_t bytes = 0;
};
// Builds the map pack and writes it into the game folder `dir` on disk beside where the map's
// file belongs, replacing one of the same name; a pack of the other kind this writes (`.pak`
// against `.pk3`) is removed, so a map has one. False with the reason and the next step.
bool write_map_pack(const std::string& dir, const NamedFiles& files, std::string_view map_file,
                    MapPackWritten* out, std::string* error);

}  // namespace ge::vfs
