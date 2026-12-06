// THE MAP PACK SLOT: a map's pack is found beside the map among the mounted files, as an entry of
// a mounted archive (in its `maps` folder or its top folder), and on disk in the game folder; the
// places are tried in that order and a candidate that is no pack of the map is passed over; the
// slot holds one pack at a time, reads the map's own files from it, hands the pack's file on under
// its one name, leaves itself alone on a peek and opens afresh on a refresh.
//
// ge:summary Test: a map's pack found in each place, inside an archive too, and the open slot
// ge:keywords test shooter map-pack slot pak-in-pak nested-archive find_map_pack peek refresh
// ge:skill shooter vfs testing
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooter/map_pack_slot.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace fs = std::filesystem;
namespace sh = ge::shooter;
namespace vfs = ge::vfs;
using Files = vfs::NamedFiles;

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

std::vector<uint8_t> pak(const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(vfs::write_pak(files, &b, &error), error);
  return b;
}

std::vector<uint8_t> pack_of(const std::string& map, const std::string& tag) {
  return pak({{"maps/" + map + ".bsp", text(tag + " map")}, {"sound/" + map + ".wav", text(tag)}});
}

std::string read(sh::MapPackSlot& slot, const sh::MapPackPlaces& places, const std::string& name,
                 bool peek = false) {
  std::vector<uint8_t> store;
  const auto b = sh::read_through_map_pack(slot, places, name, store, peek);
  return {b.begin(), b.end()};
}

}  // namespace

TEST(a_map_pack_inside_a_mounted_archive_is_found) {
  // One archive carrying four maps' packs: two in its maps folder (a pack and a zip), two in its
  // top folder; and a top-folder archive that only shares a map's name.
  const std::vector<uint8_t> zip = vfs::write_stored_zip(
      {{"maps/tower.bsp", text("tower map")}, {"sound/tower.wav", text("tower")}});
  const std::vector<uint8_t> maps = pak({{"maps/keep.pak", pack_of("keep", "keep")},
                                         {"maps/Tower.PK3", zip},
                                         {"2forts5.pak", pack_of("2forts5", "forts")},
                                         {"well6.pak", pack_of("well6", "well")},
                                         {"readme.txt", text("four maps")}});
  vfs::SearchPath mounted;
  std::string error;
  CHECK_MSG(vfs::add_archive(&mounted, "maps.pak", maps, "base", &error), error);
  CHECK(vfs::find(mounted, "maps/keep.bsp") == nullptr);  // no map's pack is mounted with the rest
  CHECK(vfs::find(mounted, "maps/2forts5.bsp") == nullptr);

  sh::MapPackSlot slot;
  const sh::MapPackPlaces places{&mounted, "", ".bsp"};
  CHECK(read(slot, places, "sound/keep.wav").empty());  // nothing open yet
  CHECK(read(slot, places, "maps/keep.bsp") == "keep map");
  CHECK(sh::open_map_pack(slot).map == "maps/keep.bsp");
  CHECK(sh::open_map_pack(slot).name == "maps/keep.pak");
  CHECK(sh::open_map_pack(slot).files == 2);
  CHECK(read(slot, places, "sound/keep.wav") == "keep");

  CHECK(read(slot, places, "MAPS/Tower.BSP") == "tower map");  // a zip, any letter case
  CHECK(sh::open_map_pack(slot).name == "maps/tower.pk3");
  CHECK(read(slot, places, "sound/keep.wav").empty());  // one pack at a time

  // In the archive's top folder: found, and named as if beside its map.
  CHECK(read(slot, places, "maps/2forts5.bsp") == "forts map");
  CHECK(sh::open_map_pack(slot).name == "maps/2forts5.pak");
  CHECK(read(slot, places, "sound/2forts5.wav") == "forts");
  // The pack's own file is handed on under that one name, wherever it lay.
  const std::vector<uint8_t> forts = pack_of("2forts5", "forts");
  CHECK(read(slot, places, "maps/2forts5.pak") == std::string(forts.begin(), forts.end()));

  // A peek reads another map and leaves the open pack alone.
  CHECK(read(slot, places, "maps/well6.bsp", true) == "well map");
  CHECK(sh::open_map_pack(slot).map == "maps/2forts5.bsp");
  CHECK(read(slot, places, "maps/none.bsp").empty());
  CHECK(sh::open_map_pack(slot).map == "maps/2forts5.bsp");

  sh::FoundMapPack found;
  CHECK(sh::find_map_pack(places, "maps/well6.bsp", &found));
  CHECK(found.name == "maps/well6.pak" && found.from == "well6.pak");
  CHECK(sh::find_map_pack(places, "maps/keep.bsp", &found) && found.from.empty());
  CHECK(!sh::find_map_pack(places, "maps/readme.bsp", &found));
}

TEST(the_places_are_tried_in_order_and_a_wrong_candidate_is_passed_over) {
  const fs::path root = fs::temp_directory_path() / "ge_shooter_map_pack_slot";
  ge::test::clear_dir(root);
  fs::create_directories(root / "Maps");
  const auto put = [&](const fs::path& p, const std::vector<uint8_t>& b) {
    std::ofstream(p, std::ios::binary)
        .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
  };
  put(root / "Maps" / "Keep.PAK", pack_of("keep", "disk"));
  put(root / "Maps" / "yard.pak", pack_of("yard", "disk"));
  put(root / "top.pak", pack_of("top", "loose top"));

  // Mounted: keep's pack in the archive's top folder; a `maps/keep.pak` that holds another map;
  // the game folder's loose files, listed.
  const std::vector<uint8_t> outer = pak(
      {{"maps/keep.pak", pack_of("other", "wrong")}, {"keep.pak", pack_of("keep", "archive top")}});
  vfs::SearchPath mounted;
  std::string error;
  CHECK_MSG(vfs::add_archive(&mounted, "all.pak", outer, "base", &error), error);
  const sh::MapPackPlaces places{&mounted, root.string(), ".bsp"};
  sh::MapPackSlot slot;
  // `maps/keep.pak` holds no keep: passed over for the top folder's, before the disk's.
  CHECK(read(slot, places, "maps/keep.bsp") == "archive top map");
  // Only the disk has yard's (written after the mount, any letter case on the way).
  CHECK(read(slot, places, "maps/yard.bsp") == "disk map");
  CHECK(sh::open_map_pack(slot).name == "maps/yard.pak");
  CHECK(read(slot, places, "maps/yard.pak").empty());  // a loose pack is the caller's to read

  // A refresh opens a map's pack afresh, and leaves none open when there is none.
  put(root / "Maps" / "yard.pak", pack_of("yard", "rewritten"));
  CHECK(sh::refresh_map_pack(slot, places, "maps/Yard.bsp"));
  CHECK(read(slot, places, "sound/yard.wav") == "rewritten");
  CHECK(sh::map_pack_files(slot).size() == 2);
  CHECK(!sh::refresh_map_pack(slot, places, "maps/none.bsp"));
  CHECK(sh::open_map_pack(slot).map.empty());
  CHECK(read(slot, places, "sound/yard.wav").empty());

  // A loose file in a game folder's top folder is never a map's pack: archives there are mounted.
  vfs::SearchPath loose;
  CHECK_MSG(vfs::add_directory(&loose, root.string(), "base", &error), error);
  const sh::MapPackPlaces loose_places{&loose, "", ".bsp"};
  CHECK(read(slot, loose_places, "maps/top.bsp").empty());
  CHECK(read(slot, loose_places, "maps/keep.bsp") == "disk map");  // listed beside the map
  ge::test::clear_dir(root);
}
