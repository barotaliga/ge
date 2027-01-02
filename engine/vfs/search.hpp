// THE SEARCH PATH: every file a game can open, from the directories and archives it mounted, each
// name answered by the one source that wins it. A game mounts its BASE game directory, then a
// game directory per mod over it; a file in a later source hides the same name in every earlier
// one, so a mod replaces a file by shipping one of the same name.
//
// A GAME DIRECTORY (`add_game`: `<root>/<game>`) mounts, lowest first:
// 1. its packs `pak<n>.pak` in number order (pak0, pak1, ... pak10);
// 2. its other packs `*.pak` (a mod's `misc.pak`), its zips `*.pk3` and unpacked zips `*.pk3dir` (a
//    directory standing in for one while a mod is worked on, its files named from inside it),
//    together in name order;
// 3. its loose files, every file under the directory but those archives and what is inside a
//    `.pk3dir`, which win over all of them.
// An archive (or `.pk3dir`) whose name starts with `_` is turned off: never mounted, so a player
// sets one aside by renaming it. That is the default `GameLayout`. A game whose own client ranks
// its files another way says so in its layout: the archives over the loose files (each
// directory's packs win over its loose files), other zip endings (`.pkz`), and every archive
// whose name is `pak` and a digit numbered by the digits (`pak1.pkz`, `pak2-maps.pak`; equal
// numbers by name), every other name after them by name; and archives named by a prefix left out
// (`off_prefixes`) or put over all the directory's others (`top_prefixes`).
//
// ARCHIVES INSIDE ARCHIVES. An archive mounts the archives in its own top folder (`*.pak`, `*.pk3`,
// `*.pkz`) the way a game directory mounts its own: over itself, numbered packs by number and the
// others by name, each one's own inner archives followed in turn, four deep at most. So a whole
// game, or a set of them, ships as one file, and every file of every inner archive is found by its
// plain name. An inner archive whose name starts with `_` is off; one that does not read as an
// archive stays the plain file it is; one named for a map it carries (`2forts5.pak` holding
// `maps/2forts5.<ending>`) is that map's pack (map_pack.hpp) and is left as a file for the map's
// lookup. A source's `path` says where it was found: `<the outer archive>/<its entry>`.
//
// LUMP ARCHIVES (`IWAD`, `PWAD`: lumps.hpp) mount as packs and zips do, each lump a file of its
// plain name, the last of a name winning inside one archive too. Lump names are not unique, so
// pictures told by their place and levels are asked for with lumps.hpp's `lumps_between` and
// `lump_group`. A game whose directory holds them names their ending in `zip_endings`: every
// archive is told by its first bytes.
//
// Names (directory entries, archive entries, the files' own) are compared as the archives' systems
// did: ASCII case folded and '\\' read as '/' (`same_name`). A directory is listed when it is
// mounted and read from disk when a file of it is read; an archive's directory is checked at mount
// (pak.hpp, zip.hpp), so a damaged one is refused there, naming it. An archive on disk is held once
// however many search paths mount it, and is mapped where the system allows it, so only what is
// read of it comes off the disk (core/shared_file.hpp).
//
// THE LOOKUP (`find`) is a hash table of every folded name built at mount: a name is hashed and
// compared as it is folded, so a lookup never allocates. `read` hands a file's bytes (a pack's
// and a stored zip entry's by copy, a deflated one unpacked and checked, a loose file from disk);
// `view` hands a pack's, a lump's or a stored zip entry's bytes without a copy, and nothing for the
// others. `list` is every name and its winner, in name order (what `ge pak ls` prints).
//
// Mounting is deterministic: the same files give the same table on every platform.
//
// ge:summary The search path: game directories, packs, pk3s and pk3dirs, the winning file, lookup
// ge:keywords vfs search-path gamedir game-directory mount pak pk3 pk3dir zip loose-files override
// ge:keywords find lookup hash no-allocation read view list priority add_game game-layout
// ge:keywords archives-over-loose pkz game_archives read_from_pack one-file load-order
// ge:keywords pack-priority top-prefixes off-prefixes prefix-order
// ge:keywords add_archive_file shared-archive mapped-archive one-copy
// ge:keywords shut_sources shut-archive hide-source
// ge:keywords add_archive_from read-by-place remote-archive
// ge:keywords nested-archive pak-in-pak archive-inside-archive inner-archive
// ge:keywords iwad pwad lump-archive
// ge:skill vfs
// ge:test tests/vfs_search_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/shared_file.hpp"
#include "vfs/bytes_at.hpp"
#include "vfs/lumps.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace ge::vfs {

enum class SourceKind : uint8_t { directory, pack, zip, lumps };

// One mounted source: a directory (a game's loose files, or a .pk3dir), a pack, a zip or a lump
// archive (`IWAD`, `PWAD`).
struct Source {
  SourceKind kind = SourceKind::directory;
  std::string path;  // on disk (the directory or the archive), or the name it was mounted under
  std::string game;  // the game directory it belongs to
  core::FileBytes bytes;             // an archive's whole file, shared with whoever has it
  Pak pak;                           // a pack's directory
  Zip zip;                           // a zip's directory
  LumpDirectory lumps;               // a lump archive's directory
  std::vector<std::string> files;    // a directory's files, '/' separated, in name order
  std::vector<uint64_t> file_sizes;  // a directory's files' sizes
  BytesAt from;                      // an archive read by place (`add_archive_from`), no `bytes`
  uint64_t from_size = 0;
  bool shut = false;  // mounted, and passed over by every lookup (`shut_sources`)
};

// A file as the search path found it: which source and which of its entries.
struct FileRef {
  uint32_t source = 0;
  uint32_t entry = 0;
  uint64_t size = 0;
};

struct SearchPath {
  std::vector<Source> sources;  // in mount order: the last mounted wins
  // The index: open addressing over a power-of-two table, each slot a folded name in `names`.
  struct Slot {
    uint64_t hash = 0;
    uint32_t name_at = 0, name_len = 0;
    FileRef ref;
    bool used = false;
  };
  std::vector<Slot> slots;
  std::string names;
  size_t files = 0;
};

// How a game directory's files rank against each other (`add_game`, above).
struct GameLayout {
  bool archives_over_loose = false;  // the loose files mounted first, the archives over them
  bool pak_prefix = false;           // every archive named `pak<digit>*` numbered by its digits
  bool underscore_off = true;        // an archive whose name starts with `_` is not mounted
  std::vector<std::string> zip_endings = {".pk3"};  // lower case, the dot included
  bool pk3dir = true;                               // `*.pk3dir` directories mounted as zips
  // Archives whose lower-cased name starts with one of these are not mounted (a game whose two
  // programs share a folder and each leave the other's packs alone).
  std::vector<std::string> off_prefixes = {};
  // Archives whose lower-cased name starts with one of these are mounted over every other archive
  // of the directory, numbered or not, by name among themselves (a program whose own packs win over
  // the ones its folder's programs share). One that is off, by either rule above, stays off.
  std::vector<std::string> top_prefixes = {};
};

// Mounts the game directory `<root>/<game>`; false with the reason (naming the file) in `*error`.
bool add_game(SearchPath* sp, const std::string& root, const std::string& game, std::string* error,
              const GameLayout& layout = {});

// The archives of the game directory `<root>/<game>` as `add_game` would mount them, lowest first,
// each a path on disk (a `.pk3dir` directory included).
std::vector<std::string> game_archives(const std::string& root, const std::string& game,
                                       const GameLayout& layout = {});

// The file `path` read out of the archive on disk at `pack` (a `.pak`, or a zip such as a `.pk3`:
// told apart by its first bytes, never its name), reading its directory and that file only; false
// when it is neither or holds no such file (`*error` says which). With `out` null only the
// directory is read: whether the archive holds the file.
bool read_from_pack(const std::string& pack, std::string_view path, std::vector<uint8_t>* out,
                    std::string* error);
// Whether the archive on disk at `at` (a pack, a zip, or a `.pk3dir` directory) holds `path`, any
// letter case; a pack's directory alone is read.
bool archive_has(const std::string& at, std::string_view path);
// Whether the game directory `<root>/<game>` holds `path` (a loose file or an archive's entry, any
// letter case) without mounting it: packs' directories are read, never their files. A start-up
// question ("is this the full game?") that `add_game` would answer by checking every archive.
bool game_has_file(const std::string& root, const std::string& game, std::string_view path,
                   const GameLayout& layout = {});
// Mounts one archive from memory (a pack, a zip or a lump archive, told by its first bytes) under
// `name`, and the archives in its top folder over it (above).
bool add_archive(SearchPath* sp, const std::string& name, std::vector<uint8_t> bytes,
                 const std::string& game, std::string* error);
// The same from bytes already shared (another search path's source, mounted again): no copy.
bool add_archive(SearchPath* sp, const std::string& name, core::FileBytes bytes,
                 const std::string& game, std::string* error);
// The same for the archive on disk at `at`, named by its path. Prefer it to reading the file and
// handing the bytes over: every search path that mounts the file this way shares one copy.
bool add_archive_file(SearchPath* sp, const std::string& at, const std::string& game,
                      std::string* error);
// The same for an archive of `size` bytes that is not in memory (vfs/bytes_at.hpp): its directory
// is read now and each file when it is `read`; `view` has nothing for them, and archives inside it
// stay plain files.
bool add_archive_from(SearchPath* sp, const std::string& name, BytesAt from, uint64_t size,
                      const std::string& game, std::string* error);
// Mounts the files of a directory on disk (every file under it) as one source.
bool add_directory(SearchPath* sp, const std::string& dir, const std::string& game,
                   std::string* error);

// Mounts one file written to disk after the mount (`<dir>/<name>`, a download kept in a game's
// folder) over everything mounted: its own source, so a listed directory need not be walked
// again. False with the reason when it is not a file there.
bool add_file(SearchPath* sp, const std::string& dir, const std::string& name,
              const std::string& game, std::string* error);

// SHUT SOURCES: mounted, their bytes kept, and passed over by every lookup until opened again (an
// archive a joined server does not play with). `shut` says which, a flag a source in mount order;
// a source past its end is open, so an empty one opens them all. False when nothing changed; else
// the index is built again, so no thread may be looking a name up meanwhile. A source's number
// and the views into its bytes stay good.
bool shut_sources(SearchPath* sp, const std::vector<bool>& shut);

// The file that wins `path`, or nullptr. Never allocates.
const FileRef* find(const SearchPath& sp, std::string_view path);
// The one of `paths` (names for one thing in order of liking, as a sound's with each ending it may
// have) whose copy was mounted last, the earlier name where one source has two: a folder's
// `theme.ogg` wins over the pack's `theme.wav` under it. -1 when none is there; else which, and
// `*out` its file. The names need not be folded.
int find_any(const SearchPath& sp, std::span<const std::string> paths, const FileRef** out);
// The newest copy of `path` among the first `sources` sources (the ones mounted before the rest, a
// game's own under another mounted over it), or nothing: a copy another source hides, found by a
// walk of those sources' entries (not the index), so for the odd lookup only.
std::optional<FileRef> find_below(const SearchPath& sp, std::string_view path, size_t sources);
// The file's bytes; false with the reason.
bool read(const SearchPath& sp, const FileRef& file, std::vector<uint8_t>* out, std::string* error);
// A zip entry's packed bytes as they lie in its archive when they are a raw deflate stream
// (method 8), for a peer that inflates them itself; false for any other file.
bool deflated(const SearchPath& sp, const FileRef& file, std::span<const uint8_t>* out);
// The file's bytes without a copy (a pack's file, a lump, a stored zip entry); empty for the
// others.
std::span<const uint8_t> view(const SearchPath& sp, const FileRef& file);
// The name the file is stored under in its source (its case kept).
std::string_view stored_name(const SearchPath& sp, const FileRef& file);

struct Listed {
  std::string_view name;  // folded
  FileRef ref;
};
// Every file and its winner, in name order.
std::vector<Listed> list(const SearchPath& sp);

}  // namespace ge::vfs
