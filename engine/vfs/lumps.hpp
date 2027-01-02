// LUMP ARCHIVES: the `IWAD` and `PWAD` files a game of flat-plan levels and picture figures keeps
// all its content in. (The `WAD2` archive is another format with the same family name:
// vfs/wad.hpp.)
//
// THE FILE is a 12-byte header (the magic, the number of lumps, the directory's offset, both
// little-endian 32-bit), the lumps' bytes, and a directory of 16-byte entries: a lump's offset,
// its size, and a name of up to 8 bytes, zero padded. An `IWAD` is a whole game (`base`), a `PWAD`
// a patch over one. `read_lumps` checks the whole directory of one in memory, `read_lumps_in` of
// one read by place (vfs/bytes_at.hpp: the header and the directory are all it reads, so telling
// what a file on disk is costs no more). Every lump must lie inside the file, or the archive is
// refused by the lump, its place and the next action; an empty lump's offset means nothing and is
// not checked (writers leave anything there). Two lumps may share bytes.
//
// MOUNTED on a search path (`add_archive_file` and its kin, vfs/search.hpp) it is a source like a
// pack or a zip, its lumps files of their plain names. But lump names are NOT unique: what a lump
// is depends on its name AND its place. Three ways to ask, one for each kind of content:
//
//   find           BY NAME (search.hpp), the last one wins: a patch replaces a lump by holding one
//                  of the same name. Palettes, sounds, songs, menu pictures, tables.
//   lumps_between  BY PLACE, between marker lumps: pictures whose kind is told only by the markers
//                  round them. Every archive's own run counts, so a patch adds to the range or
//                  replaces single names in it. Each name comes once, at the place it was first
//                  met and as the last archive has it, so a sequence told by its first and last
//                  name keeps its order when a patch redraws one picture of it.
//   lump_group     A LEVEL: the named lumps that follow a marker (the level's name) directly, all
//                  from the one archive whose marker wins. Every level's lumps share their names,
//                  so `find` would mix two levels.
//
// All three answer a `FileRef`, whose bytes `view` and `read` hand out. A marker is a lump like any
// other, mostly of no bytes. The names of markers, levels and lumps are the game's: nothing here
// knows one. Names are matched without regard to case.
//
// ge:summary Reads IWAD and PWAD lump archives; a search path's lumps by markers or as a group
// ge:keywords vfs lumps lump-archive iwad pwad wad doom archive directory marker marker-range
// ge:keywords read_lumps read_lumps_in lumps_between lump_group lump_archive_kind last-wins
// ge:keywords patch-archive sprites flats level-lumps write_lumps fixture refuse list-by-seek
// ge:skill vfs
// ge:test tests/vfs_lumps_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vfs/bytes_at.hpp"

namespace ge::vfs {

struct FileRef;
struct SearchPath;

enum class LumpArchiveKind : uint8_t { none, base, patch };  // neither, `IWAD`, `PWAD`

// What the first bytes say the file is.
LumpArchiveKind lump_archive_kind(std::span<const uint8_t> bytes);

struct Lump {
  std::string name;  // as stored, 0 to 8 bytes
  uint32_t offset = 0, size = 0;
};

struct LumpDirectory {
  LumpArchiveKind kind = LumpArchiveKind::none;
  std::vector<Lump> lumps;  // in the directory's order
};

// The directory of the archive in `bytes`; false with the reason in `*error` (the caller names the
// file).
bool read_lumps(std::span<const uint8_t> bytes, LumpDirectory* out, std::string* error);
// The same for an archive of `size` bytes read by place.
bool read_lumps_in(const BytesAt& from, uint64_t size, LumpDirectory* out, std::string* error);
// A lump's bytes as a view into the archive `bytes` the directory was read from.
std::span<const uint8_t> lump_bytes(std::span<const uint8_t> bytes, const Lump& lump);

// A run of lumps between two markers. A game gives each marker every spelling it may have (a patch
// often doubles the first letter, and may open with one spelling and close with the other).
struct MarkerRange {
  std::vector<std::string> starts, ends;
};
// The lumps in `range` over every lump archive of the search path, each name once (above). Empty
// lumps in it are left out: they are markers of inner runs. False with the reason when an archive
// opens the range and never closes it; `*out` then still holds everything found, that archive's
// read to its end.
bool lumps_between(const SearchPath& sp, const MarkerRange& range, std::vector<FileRef>* out,
                   std::string* error);

// The lumps that follow `marker` directly and are named in `members`, from the last mounted
// archive that holds the marker: one answer for each member in the order given, nothing where the
// archive has none. The group ends at the first lump that is no member or is a member met already.
// Empty when there is no such marker.
std::vector<std::optional<FileRef>> lump_group(const SearchPath& sp, std::string_view marker,
                                               std::span<const std::string_view> members);

// An archive of `lumps` in the given order, for fixtures; false when a name is over 8 bytes.
struct LumpSource {
  std::string name;
  std::vector<uint8_t> bytes;
};
bool write_lumps(LumpArchiveKind kind, const std::vector<LumpSource>& lumps,
                 std::vector<uint8_t>* out, std::string* error);

}  // namespace ge::vfs
