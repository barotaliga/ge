// A MAP'S PACK, FOUND AND HELD OPEN, for every shooter game alike. A map pack
// (engine/vfs/map_pack.hpp) is one archive named for a map and holding the map with what it needs,
// each file pathed from the game folder. A game asks for a map's file; when nothing it mounted
// holds the file, the map's pack is looked for, in this order:
// 1. among the mounted files beside where the map's file would be (`maps/2forts5.pak`, any of the
//    pack endings): a loose file listed at the mount, or an entry of a mounted archive, so one
//    archive may carry many maps' packs (`maps.pak` holding `maps/2forts5.pak`);
// 2. in the top folder of a mounted archive (`maps.pak` holding `2forts5.pak`): never a loose
//    file, since a game folder's own top folder is where its archives are mounted from;
// 3. in the game folder on disk beside the map's file, listed now: a pack written since the mount
//    (a download kept, a pack just built).
// A candidate that does not read as an archive holding the map is passed over for the next.
//
// A MAP WITH ITS FILES APPENDED (a zip on the end of the map's own file) is its own pack: reading
// such a map from the mounted files opens the appended files in the slot (`note_map_read`).
//
// THE SLOT holds the one pack open now. Opening a map's pack replaces it; while it is open, a name
// nothing mounted holds is read from it, so the map's own sounds, models and pictures are found
// by the calls that already look for them. A `peek` reads a map out of its pack and leaves the
// slot as it is (a list of maps' titles must not swap the pack a running map reads from). Bytes
// are always copied out: the slot may be swapped under a reader. The slot guards itself with its
// own lock, so a search path's copies share one.
//
// ge:summary A map's pack found (beside the map, inside mounted archives, on disk) and held open
// ge:keywords map-pack map-pak slot open-pack maps-folder pak-in-pak nested-archive archive-root
// ge:keywords appended-zip note_map_read
// ge:keywords read_through_map_pack find_map_pack refresh peek one-open-at-a-time every-game
// ge:skill shooter
// ge:test tests/shooter_map_pack_slot_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"

namespace ge::shooter {

// The one map pack open now.
struct MapPackSlot {
  std::mutex lock;
  std::string map;          // the map's file it is the pack of, lower case; "" none open
  std::string name;         // the pack's own path in the game ("maps/2forts5.pak")
  std::string from;         // the mounted file it was read from when that is not `name`; else ""
  ge::vfs::SearchPath vfs;  // the pack alone
};

// Where a game's map packs are looked for.
struct MapPackPlaces {
  const ge::vfs::SearchPath* mounted = nullptr;  // everything the game mounted
  std::string folder;                            // the game folder on disk; "" none
  std::string_view map_ending = ".bsp";          // what a map's file ends in, lower case
};

// A map's pack as a place gave it.
struct FoundMapPack {
  std::string name;         // its path in the game, beside the map ("maps/2forts5.pak")
  std::string from;         // the mounted file it is when found in an archive's top folder
  ge::vfs::SearchPath vfs;  // the pack mounted alone
};
// The pack of the map's file `map` (lower case, '/' separated) into `*out`; false when no place
// holds one that reads and holds the map.
bool find_map_pack(const MapPackPlaces& places, const std::string& map, FoundMapPack* out);

// A name nothing mounted holds, read through the slot into `store`: a map's file opens its pack
// in the slot (with `peek`, reads it and leaves the slot alone), any other name is read from the
// pack open now; the open pack's own name answers with the pack's file wherever it was found, so
// a server hands the pack on under one name. Empty when there is no such file.
std::span<const uint8_t> read_through_map_pack(MapPackSlot& slot, const MapPackPlaces& places,
                                               std::string_view name, std::vector<uint8_t>& store,
                                               bool peek);

// A map's file was just read from the mounted files (`bytes`): when its own files are appended to
// it as a zip (engine/vfs/map_pack.hpp), they become the pack open now, named as the map's file
// itself. Any other read leaves the slot alone.
void note_map_read(MapPackSlot& slot, const MapPackPlaces& places, std::string_view name,
                   std::span<const uint8_t> bytes);

// The pack open now: its map's file, its own path in the game and how many files it holds; all
// empty when none is.
struct MapPackOpen {
  std::string map, name;
  size_t files = 0;
};
MapPackOpen open_map_pack(MapPackSlot& slot);

// Opens the pack of `map_file` afresh in place of the one open (a pack just written or added to);
// false, with none open, when no place holds a pack of that map.
bool refresh_map_pack(MapPackSlot& slot, const MapPackPlaces& places, std::string_view map_file);

// Every file of the pack open now (path, bytes), in name order; empty when none is.
ge::vfs::NamedFiles map_pack_files(MapPackSlot& slot);

}  // namespace ge::shooter
