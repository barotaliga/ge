// MAP PACKS ON A CLASSIC GAME'S SEARCH PATH: a pack beside where a map would be is opened when the
// map is asked for and nothing mounted holds it; while it is open the map's own files are read
// from it, under everything the game mounted; another map's pack takes its place; a peek leaves
// the open pack alone; a pack written after the folder was mounted is found; the map list names a
// pack's map; and Quake II's and a zip's packs work the same way.
//
// ge:summary Test: a map pack opened with its map on the classic search path, ranked under it
// ge:keywords test classic content map-pack map-pak find_file peek_file map_names open_map_pack_of
// ge:skill classic vfs testing
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace fs = std::filesystem;
using Files = ge::vfs::NamedFiles;

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void write_pack(const fs::path& p, const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &b, &error), error);
  write(p, b);
}

std::string text_of(const cc::SearchPath& sp, const std::string& name) {
  std::vector<uint8_t> store;
  const auto b = cc::find_file(sp, name, store);
  return {b.begin(), b.end()};
}

// <root>/<base>: pak0 (maps/start, sound/shared "base"); map packs keep (pak) and tower (pk3),
// each with its map, a sound of its own and its own copy of sound/shared.
fs::path make_tree(const char* name, const cc::Profile& content) {
  const fs::path root = fs::temp_directory_path() / name;
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(content.base_dir);
  write_pack(base / "pak0.pak",
             {{"maps/start.bsp", bytes_of("S")}, {"sound/shared.wav", bytes_of("base")}});
  write_pack(base / "maps" / "keep.pak", {{"maps/keep.bsp", bytes_of("KEEP")},
                                          {"maps/b_box.bsp", bytes_of("a box")},
                                          {"sound/keep/wind.wav", bytes_of("keep wind")},
                                          {"sound/shared.wav", bytes_of("keep's")}});
  write(base / "maps" / "Tower.PK3",
        ge::vfs::write_stored_zip(
            {{"maps/tower.bsp", bytes_of("TOWER")}, {"sound/tower/bell.wav", bytes_of("bell")}}));
  // An archive in the maps folder that is no map's pack.
  write_pack(base / "maps" / "extras.pak", {{"sound/extra.wav", bytes_of("extra")}});
  return root;
}

}  // namespace

TEST(a_map_pack_opens_with_its_map_and_ranks_under_the_game) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = make_tree("ge_se_map_pack_test", q1);
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q1.base_dir), sp, error), error);
  // Nothing of a pack is seen until its map is asked for.
  CHECK(text_of(sp, "sound/keep/wind.wav").empty());
  CHECK(cc::open_map_pack_of(sp).map.empty());
  CHECK(text_of(sp, "maps/keep.bsp") == "KEEP");
  const cc::MapPackOpen open = cc::open_map_pack_of(sp);
  CHECK(open.map == "maps/keep.bsp" && open.name == "maps/keep.pak" && open.files == 4);
  CHECK(text_of(sp, "sound/keep/wind.wav") == "keep wind");
  CHECK(text_of(sp, "SOUND/KEEP/WIND.WAV") == "keep wind");
  // A model that is a map comes out of the open pack and leaves it open.
  CHECK(text_of(sp, "maps/b_box.bsp") == "a box");
  CHECK(cc::open_map_pack_of(sp).map == "maps/keep.bsp");
  // What the game already has wins over the pack's copy.
  CHECK(text_of(sp, "sound/shared.wav") == "base");
  // A copy of the path shares the open pack.
  const cc::SearchPath copy = sp;
  CHECK(text_of(copy, "sound/keep/wind.wav") == "keep wind");
  // Another map's pack (a zip, its name in capitals) takes its place.
  CHECK(text_of(sp, "maps/tower.bsp") == "TOWER");
  CHECK(text_of(sp, "sound/tower/bell.wav") == "bell");
  CHECK(text_of(sp, "sound/keep/wind.wav").empty());
  // A map the game mounted itself leaves the open pack as it is.
  CHECK(text_of(sp, "maps/start.bsp") == "S");
  CHECK(cc::open_map_pack_of(sp).map == "maps/tower.bsp");
  // An archive that does not hold the map asked for is no map pack.
  CHECK(text_of(sp, "maps/extras.bsp").empty());
  CHECK(text_of(sp, "sound/extra.wav").empty());
  ge::test::clear_dir(root);
}

TEST(a_peek_reads_a_map_without_swapping_the_open_pack) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = make_tree("ge_se_map_pack_peek", q1);
  cc::SearchPath sp;
  std::string error;
  CHECK(cc::open_game_dir(root.string(), std::string(q1.base_dir), sp, error));
  CHECK(text_of(sp, "maps/keep.bsp") == "KEEP");
  std::vector<uint8_t> store;
  const auto tower = cc::peek_file(sp, "maps/tower.bsp", store);
  CHECK(std::string(tower.begin(), tower.end()) == "TOWER");
  CHECK(cc::open_map_pack_of(sp).map == "maps/keep.bsp");
  CHECK(text_of(sp, "sound/keep/wind.wav") == "keep wind");
  ge::test::clear_dir(root);
}

TEST(the_map_list_names_a_packs_map_and_a_pack_written_later_is_found) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = make_tree("ge_se_map_pack_list", q1);
  cc::SearchPath sp;
  std::string error;
  CHECK(cc::open_game_dir(root.string(), std::string(q1.base_dir), sp, error));
  const std::vector<std::string> maps = cc::map_names(sp, q1);
  const std::vector<std::string> want = {"start", "extras", "keep", "tower"};
  CHECK(maps == want);
  // A pack fetched after the folder was mounted.
  ge::vfs::MapPackWritten w;
  CHECK_MSG(
      ge::vfs::write_map_pack(
          sp.folder, {{"maps/late.bsp", bytes_of("LATE")}, {"progs/late.mdl", bytes_of("model")}},
          "maps/late.bsp", &w, &error),
      error);
  CHECK(text_of(sp, "maps/late.bsp") == "LATE");
  CHECK(text_of(sp, "progs/late.mdl") == "model");
  ge::test::clear_dir(root);
}

TEST(quake_iis_folder_reads_a_map_pack_the_same_way) {
  const cc::Profile* q2 = cc::find_profile("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  const fs::path root = make_tree("ge_se_map_pack_q2", *q2);
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q2->base_dir), sp, error, *q2), error);
  CHECK(text_of(sp, "maps/keep.bsp") == "KEEP");
  CHECK(text_of(sp, "sound/keep/wind.wav") == "keep wind");
  CHECK(text_of(sp, "sound/shared.wav") == "base");
  ge::test::clear_dir(root);
}

// One archive in the game folder carries maps' packs, in its maps folder and in its top folder,
// beside an ordinary inner archive of game files: each map opens out of its pack, the inner
// archive's files are found by their plain names, and a server names and reads the pack as if it
// lay beside the map.
TEST(map_packs_inside_a_mounted_archive_open_with_their_maps) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = fs::temp_directory_path() / "ge_se_map_pack_nested_test";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q1.base_dir);
  const auto pak = [](const Files& files) {
    std::vector<uint8_t> b;
    std::string error;
    CHECK_MSG(ge::vfs::write_pak(files, &b, &error), error);
    return b;
  };
  const std::vector<uint8_t> forts =
      pak({{"maps/2forts5.bsp", bytes_of("FORTS")}, {"sound/forts/horn.wav", bytes_of("horn")}});
  const std::vector<uint8_t> keep =
      pak({{"maps/keep.bsp", bytes_of("KEEP")}, {"sound/keep/wind.wav", bytes_of("wind")}});
  const std::vector<uint8_t> sounds = pak({{"sound/shared.wav", bytes_of("inner")}});
  write_pack(base / "pak0.pak", {{"maps/start.bsp", bytes_of("S")}});
  write_pack(base / "maps.pak",
             {{"2forts5.pak", forts}, {"maps/keep.pak", keep}, {"sounds.pak", sounds}});
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q1.base_dir), sp, error), error);
  CHECK(text_of(sp, "sound/shared.wav") == "inner");  // an inner archive of game files
  CHECK(text_of(sp, "sound/forts/horn.wav").empty());
  const std::vector<std::string> maps = cc::map_names(sp, q1);
  CHECK(maps == (std::vector<std::string>{"start", "2forts5", "keep"}));

  CHECK(text_of(sp, "maps/2forts5.bsp") == "FORTS");
  CHECK(text_of(sp, "sound/forts/horn.wav") == "horn");
  CHECK(cc::open_map_pack_of(sp).name == "maps/2forts5.pak");
  CHECK(text_of(sp, "maps/2forts5.pak") == std::string(forts.begin(), forts.end()));
  CHECK(text_of(sp, "maps/keep.bsp") == "KEEP");
  CHECK(text_of(sp, "sound/keep/wind.wav") == "wind");
  CHECK(cc::open_map_pack_of(sp).name == "maps/keep.pak");
  ge::test::clear_dir(root);
}
