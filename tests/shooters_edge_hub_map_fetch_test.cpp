// THE HUB'S MAPS FROM THE WEB: a flat mirror on loopback standing in for a game's web map source;
// a map comes into the game's fetched folder, a file that is not a map is refused, a missing one
// fails and is not asked again at once, and a game with no source answers none. A machine with no
// loopback socket (a sandbox) skips the served case.
//
// ge:summary Tests the hub's map fetch from a game's web map sources into its fetched folder
// ge:keywords hub map-backends map-fetch flat-mirror fetched bsp-header
// ge:skill net
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/hub/map_fetch.hpp"
#include "shooters_edge/q1/net/qw_mapsum.hpp"
#include "temp_dir.hpp"

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace seh = shooters_edge::hub;
using ge::hub::MapWant;

struct Served {
  gn::FileServer server;
  std::map<std::string, std::vector<uint8_t>> files;
};

bool open(Served& s) {
  std::string err;
  const bool ok = gn::file_server_open(
      s.server, gn::loopback_v4(0), {},
      [&s](const std::string& path, std::vector<uint8_t>& out) {
        const auto f = s.files.find(path);
        if (f == s.files.end()) return false;
        out = f->second;
        return true;
      },
      err);
  if (!ok) ge::test::skip("no loopback TCP socket here: " + err);
  return ok;
}

// Steps the server and the fetcher until `map` is no longer on its way; `total`: the largest
// size told meanwhile.
MapWant settle(Served& s, seh::MapFetcher& f, const std::string& map, int64_t& now,
               int64_t* total = nullptr) {
  for (int i = 0; i < 400000; ++i) {
    now += 1000;
    gn::file_server_step(s.server, static_cast<double>(now) / 1e6);
    seh::map_fetch_step(f, now);
    const ge::hub::MapWanted w = seh::map_fetch_want(f, "q1", map, now);
    if (total != nullptr && w.total > *total) *total = w.total;
    if (w.state != MapWant::fetching) return w.state;
  }
  return MapWant::fetching;
}

}  // namespace

TEST(only_a_map_header_reads_as_a_map) {
  const std::vector<uint8_t> v29 = {29, 0, 0, 0, 1, 2, 3, 4};
  const std::vector<uint8_t> ibsp = {'I', 'B', 'S', 'P', 46, 0, 0, 0};
  const std::vector<uint8_t> page = {'<', 'h', 't', 'm', 'l', '>', ' ', ' '};
  CHECK(seh::looks_like_bsp(v29) && seh::looks_like_bsp(ibsp));
  CHECK(!seh::looks_like_bsp(page) && !seh::looks_like_bsp(std::vector<uint8_t>{29, 0, 0, 0}));
}

TEST(a_game_with_no_source_answers_none) {
  seh::MapFetcher f;
  std::string error;
  CHECK(!seh::map_fetch_add(f, "q1", "nonsense words", "/nowhere", error) && !error.empty());
  CHECK(seh::map_fetch_want(f, "q1", "aerowalk", 0).state == MapWant::none);
}

TEST(a_map_comes_from_a_flat_mirror_into_the_fetched_folder) {
  Served s;
  if (!open(s)) return;
  std::vector<uint8_t> map = {29, 0, 0, 0};
  map.resize(2 << 20, 7);  // several steps' worth, so its size is told while it comes
  s.files["all/aerowalk.bsp"] = map;
  s.files["all/fake.bsp"] = std::vector<uint8_t>(512, '<');
  const fs::path dir = fs::temp_directory_path() / "ge_hub_map_fetch_test";
  ge::test::clear_dir(dir);
  const std::string fetched = (dir / "fetched-q1").string();
  seh::MapFetcher f;
  std::string error;
  const std::string at =
      "http://127.0.0.1:" + std::to_string(s.server.listener.local.port) + "/all/";
  CHECK(seh::map_fetch_add(f, "q1", at, fetched, error));
  int64_t now = 1'000'000;
  seh::map_fetch_step(f, now);

  const ge::hub::MapWanted first = seh::map_fetch_want(f, "q1", "aerowalk", now);
  CHECK(first.state == MapWant::fetching &&
        first.source == "127.0.0.1:" + std::to_string(s.server.listener.local.port));
  CHECK(first.total == 0);  // no answer yet
  int64_t total = 0;
  CHECK(settle(s, f, "aerowalk", now, &total) == MapWant::ready);
  CHECK(total == static_cast<int64_t>(map.size()));
  CHECK(fs::file_size(fs::path(fetched) / "maps" / "aerowalk.bsp") == map.size());

  CHECK(settle(s, f, "fake", now) == MapWant::failed);
  CHECK(seh::map_fetch_want(f, "q1", "fake", now).reason.find("not a map") != std::string::npos);
  CHECK(!fs::exists(fs::path(fetched) / "maps" / "fake.bsp"));

  CHECK(settle(s, f, "nomap", now) == MapWant::failed);
  // Asked again at once it stays failed; after the wait it is asked again.
  CHECK(seh::map_fetch_want(f, "q1", "nomap", now + 1'000'000).state == MapWant::failed);
  CHECK(seh::map_fetch_want(f, "q1", "nomap", now + f.retry_s * 1'000'000).state ==
        MapWant::fetching);
  ge::test::clear_dir(dir);
}

TEST(a_version_of_a_map_is_told_by_its_name) {
  namespace cc = ge::classic::content;
  CHECK(cc::map_version_name("dm4", 0x9c6fe4bfu) == "dm4-v9c6fe4bf");
  const auto v = cc::read_map_version_name("dm4-v9c6fe4bf");
  CHECK(v.has_value() && v->map == "dm4" && v->sum == 0x9c6fe4bfu);
  CHECK(cc::read_map_version_name("dm4-v0000000a")->sum == 10);
  for (const char* plain : {"dm4", "aerowalk-v2", "-v9c6fe4bf", "dm4-v9C6FE4BF", "dm4-v9c6fe4b"})
    CHECK_MSG(!cc::read_map_version_name(plain), std::string(plain) + " read as a version");
}

TEST(a_page_gets_the_version_a_server_plays_and_no_other) {
  Served s;
  if (!open(s)) return;
  // Two versions of one map: a header with one lump of its own bytes.
  const auto version = [](uint8_t with) {
    std::vector<uint8_t> b(4 + 15 * 8 + 64, with);
    std::fill(b.begin(), b.begin() + 4 + 15 * 8, uint8_t{0});
    b[0] = 29;
    b[4 + 8] = 4 + 15 * 8;  // the planes' lump
    b[4 + 8 + 4] = 64;
    return b;
  };
  s.files["old/arena.bsp"] = version(1);
  s.files["new/arena.bsp"] = version(2);
  const fs::path dir = fs::temp_directory_path() / "ge_hub_map_version_test";
  ge::test::clear_dir(dir);
  const std::string host = "http://127.0.0.1:" + std::to_string(s.server.listener.local.port) + "/";
  seh::MapFetcher f;
  std::string error;
  CHECK(seh::map_fetch_add(f, "q1", host + "old/ " + host + "new/", dir.string(), error));
  int64_t now = 1'000'000;
  const uint32_t sum = shooters_edge::net::map_checksums(version(2)).played;
  const std::string name = ge::classic::content::map_version_name("arena", sum);
  CHECK(settle(s, f, name, now) == MapWant::ready);
  CHECK(fs::exists(dir / "maps" / (name + ".bsp")) && !fs::exists(dir / "maps" / "arena.bsp"));
  CHECK(settle(s, f, ge::classic::content::map_version_name("arena", sum + 1), now) ==
        MapWant::failed);
  ge::test::clear_dir(dir);
}
