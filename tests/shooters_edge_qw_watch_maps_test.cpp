// Tests: the maps a watcher answers a server's map check with
// (games/shooters_edge/games/q1/net/qw_watch_maps.hpp). A map is found loose, in its own pack and
// in any pack of a folder, the server's game folder before the base game's; a version the server
// refused is passed over for the next one; a copy that was taken is kept; a path the server made up
// that is no map's, or climbs, finds nothing.
//
// ge:summary Tests: a watched server's map found in folders and packs, a wrong version passed over
// ge:keywords test watch-maps map-check checksum refused folders packs setv watcher
// ge:skill net vfs testing
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#include "shooters_edge/games/q1/net/qw_watch_maps.hpp"
#include "vfs/pak.hpp"

namespace cn = shooters_edge::net;
namespace fs = std::filesystem;

namespace {

const std::string kPath = "maps/yard.bsp";

// A version of the map, told from the others by its light.
std::vector<uint8_t> version(int n) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  f.ambient += n;  // its own light, so its own checksum
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(f, ge::bsp::Family::v29, &bsp, &error), error);
  return bsp;
}

uint32_t sum_of(const std::vector<uint8_t>& bsp) {
  return cn::sent_checksum(kPath, cn::map_checksums(bsp));
}

void put(const fs::path& at, const std::vector<uint8_t>& bytes) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
}

void put_pack(const fs::path& at, const std::vector<uint8_t>& map) {
  std::vector<uint8_t> pack;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{kPath, map}}, &pack, &error), error);
  put(at, pack);
}

}  // namespace

TEST(a_refused_version_gives_way_to_the_next_folders) {
  const fs::path root = fs::temp_directory_path() / "ge_watch_maps_test";
  std::error_code ec;
  fs::remove_all(root, ec);
  const std::vector<uint8_t> loose = version(1), pack = version(2), base = version(3),
                             game = version(4);
  put(root / "fetched" / kPath, loose);
  put_pack(root / "fetched" / "maps" / "yard.pak", pack);
  put_pack(root / "install" / "id1" / "PAK1.PAK", base);
  put_pack(root / "install" / "arena" / "pak0.pak", game);
  cn::WatchMaps m;
  m.folders = {(root / "nowhere").string(), (root / "fetched").string(),
               (root / "install").string()};
  for (const auto& want : {loose, pack, game, base}) {
    const std::vector<uint8_t> got = cn::watch_map_file(m, "arena", kPath);
    CHECK(got == want);
    m.refused.push_back(sum_of(got));
  }
  CHECK(cn::watch_map_file(m, "arena", kPath).empty());
  // A copy fetched meanwhile that the server took.
  const std::vector<uint8_t> fetched = version(5);
  cn::watch_map_keep(m, kPath, fetched);
  CHECK(cn::watch_map_file(m, "arena", kPath) == fetched);
  fs::remove_all(root, ec);
}

TEST(only_a_maps_own_path_is_looked_for) {
  const fs::path root = fs::temp_directory_path() / "ge_watch_maps_path_test";
  std::error_code ec;
  fs::remove_all(root, ec);
  put(root / "secret.bsp", version(1));
  put(root / "id1" / "maps" / "yard.bsp", version(1));
  cn::WatchMaps m;
  m.folders = {(root / "id1").string()};
  CHECK(!cn::watch_map_file(m, "", kPath).empty());
  CHECK(cn::watch_map_file(m, "", "maps/../../secret.bsp").empty());
  CHECK(cn::watch_map_file(m, "", "progs/player.mdl").empty());
  CHECK(cn::watch_map_file(m, "../id1", "maps/none.bsp").empty());
  fs::remove_all(root, ec);
}
