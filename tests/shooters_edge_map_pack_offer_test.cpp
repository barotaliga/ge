// A MAP PACK OVER THE NETWORK (engine/vfs/map_pack.hpp): a server playing a map out of its pack
// names the pack to our own clients alone (QuakeWorld's `*mappack` server info key, Quake II's
// stuffed `mappack` line for a client that agreed the bit), and they fetch that one file; a
// client that never asks gets the map and each file one by one, as from any server. And the
// client's own choice (`cl_map_pack`): a map fetched file by file kept as its pack.
//
// ge:summary Test: a map pack named to our clients only and fetched whole; loose fetches packed
// ge:keywords test map-pack map-pak mappack download qw q2 stock-client keep_in_map_pack
// ge:keywords cl_map_pack map-pack-keeper
// ge:skill net classic testing
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge_q2_rig.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace cc = ge::classic::content;
namespace fs = std::filesystem;

// The pack of `map_file`: the map, a sound and a model of its own.
std::vector<uint8_t> pack_of(const std::string& map_file, const std::vector<uint8_t>& map) {
  std::vector<uint8_t> out;
  std::string error;
  bool zip = false;
  CHECK_MSG(ge::vfs::build_map_pack({{map_file, map},
                                     {"sound/ambience/hum.wav", std::vector<uint8_t>(700, 3)},
                                     {"progs/flag.mdl", std::vector<uint8_t>(900, 4)}},
                                    map_file, &out, &zip, &error),
            error);
  CHECK(!zip);
  return out;
}

// The server's files: the pack as a file, and the map inside it as a server reads it out.
template <typename Config>
void serve_pack(Config& cfg, const std::string& name, const std::string& map_file,
                const std::vector<uint8_t>& pack, const std::vector<uint8_t>& map,
                std::vector<std::string>& asked) {
  cfg.read_file = [=, &asked](const std::string& path, std::vector<uint8_t>* out) {
    asked.push_back(path);
    if (path == name) *out = pack;
    if (path == map_file) *out = map;
    return path == name || path == map_file;
  };
}

}  // namespace

TEST(a_qw_server_names_its_map_pack_and_only_our_client_fetches_it) {
  const std::vector<uint8_t> map(30000, 0x5a);
  const std::vector<uint8_t> pack = pack_of("maps/arena.bsp", map);
  std::vector<std::string> asked;
  cn::ServerConfig cfg;
  serve_pack(cfg, "maps/arena.pak", "maps/arena.bsp", pack, map, asked);
  cfg.map_pack = [](const std::string& map_file) {
    return map_file == "maps/arena.bsp" ? std::string("maps/arena.pak") : std::string();
  };
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(sv::build_test_mod(progs, error), error);
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  const std::unique_ptr<sv::QcServer> qc = sv::make_qc_server(progs, so, error);
  CHECK_MSG(qc != nullptr, error);
  sv::MapSpec spec;
  spec.name = "arena";
  spec.models = sv::arena_models();
  spec.entities = sv::kArenaEntities;
  CHECK_MSG(sv::load_map(*qc, spec, error), error);
  gn::LinkConditions lan;
  gn::conditions_preset("lan", lan);
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport st, ct[2];
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
  const sv::RulesRunner rules = sv::qc_runner_over(*qc);
  auto server = std::make_unique<cn::QwServer>();
  CHECK_MSG(cn::qw_start(*server, rules, st, cfg, error), error);
  CHECK(cn::info_get(server->serverinfo, "*mappack") == "maps/arena.pak");

  std::vector<std::string> kept[2];
  auto ends = std::make_unique<cn::QwClientEnd[]>(2);
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ct[i], net, gn::sim_address(uint32_t(i + 1), cn::kPortClient));
    cn::ClientConfig c;
    c.name = i == 0 ? "ours" : "stock";
    c.qport = static_cast<uint16_t>(300 + i);
    c.fetch_content = true;
    c.fetch_map_pack = i == 0;  // a stock client knows nothing of the key
    c.read_file = [](const std::string&, const std::string& path) {
      return path.starts_with("maps/") ? std::vector<uint8_t>() : std::vector<uint8_t>(10, 1);
    };
    c.keep_file = [&kept, i](const std::string&, const std::string& path,
                             const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin*) {
      kept[i].push_back(path + ":" + std::to_string(bytes.size()));
    };
    cn::client_start(ends[i], ct[i], gn::sim_address(0, cn::kPortServer), c, 0);
  }
  int64_t now = 0;
  for (int f = 0; f < 3000; f++) {
    if (ends[0].stage == cn::ClientStage::active && ends[1].stage == cn::ClientStage::active) break;
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(*server, now);
    for (int i = 0; i < 2; i++) cn::client_tick(ends[i], now);
  }
  CHECK_MSG(ends[0].stage == cn::ClientStage::active, ends[0].refused);
  CHECK_MSG(ends[1].stage == cn::ClientStage::active, ends[1].refused);
  // Ours: the pack alone, its files held as fetched. The other: the map out of the pack.
  CHECK_MSG(kept[0].size() == 1 && kept[0][0] == "maps/arena.pak:" + std::to_string(pack.size()),
            kept[0].empty() ? "nothing kept" : kept[0][0]);
  CHECK(ends[0].downloaded.count("maps/arena.bsp") == 1 &&
        ends[0].downloaded["maps/arena.bsp"] == map);
  CHECK(ends[0].downloaded.count("sound/ambience/hum.wav") == 1);
  CHECK_MSG(kept[1].size() == 1 && kept[1][0] == "maps/arena.bsp:30000",
            kept[1].empty() ? "nothing kept" : kept[1][0]);
  CHECK(ends[1].downloaded.count("maps/arena.pak") == 0);
  CHECK_MSG(ends[0].map_sum == ends[1].map_sum,
            std::to_string(ends[0].map_sum) + " and " + std::to_string(ends[1].map_sum));
}

TEST(a_q2_server_names_its_map_pack_to_a_client_that_agreed_it) {
  const std::vector<uint8_t> map(5000, 1);
  const std::vector<uint8_t> pack = pack_of("maps/hall.bsp", map);
  std::vector<std::string> asked;
  cn::Q2NetConfig cfg;
  serve_pack(cfg, "maps/hall.pak", "maps/hall.bsp", pack, map, asked);
  cfg.map_pack = [] { return std::string("maps/hall.pak"); };
  auto r = q2_rig::rig(cfg);
  std::vector<std::string> kept[2];
  cn::Q2ClientConfig ours;
  ours.name = "ours";
  ours.fetch = true;
  ours.ask_map_pack = true;
  ours.keep_file = [&kept](const std::string& path, const std::vector<uint8_t>& bytes,
                           const ge::vfs::ArchiveOrigin*) {
    kept[0].push_back(path + ":" + std::to_string(bytes.size()));
  };
  cn::Q2ClientConfig stock = ours;
  stock.name = "stock";
  stock.ask_map_pack = false;
  stock.keep_file = [&kept](const std::string& path, const std::vector<uint8_t>& bytes,
                            const ge::vfs::ArchiveOrigin*) {
    kept[1].push_back(path + ":" + std::to_string(bytes.size()));
  };
  cn::Q2ClientEnd& a = q2_rig::join(*r, ours);
  cn::Q2ClientEnd& b = q2_rig::join(*r, stock);
  q2_rig::run(*r, 300);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  CHECK_MSG(kept[0].size() == 1 && kept[0][0] == "maps/hall.pak:" + std::to_string(pack.size()),
            kept[0].empty() ? "nothing kept" : kept[0][0]);
  CHECK(a.downloaded.count("maps/hall.bsp") == 1 && a.downloaded["maps/hall.bsp"] == map);
  CHECK(a.downloaded.count("progs/flag.mdl") == 1 && a.downloads_refused == 0);
  CHECK_MSG(kept[1].size() == 1 && kept[1][0] == "maps/hall.bsp:5000",
            kept[1].empty() ? "nothing kept" : kept[1][0]);
  CHECK(b.downloaded.count("maps/hall.pak") == 0);
  for (const std::string& line : b.to_run) CHECK(line.find("mappack") == std::string::npos);
}

TEST(a_map_fetched_file_by_file_is_kept_as_its_pack) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = fs::temp_directory_path() / "ge_se_map_pack_keeper";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q1.base_dir);
  fs::create_directories(base);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"maps/start.bsp", {1, 2, 3}}}, &pak, &error), error);
  std::ofstream(base / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  cc::SearchPath files;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q1.base_dir), files, error), error);
  cc::MapPackKeeper keeper;
  cc::KeptDownload kept;
  const std::vector<uint8_t> map = {'M', 'A', 'P'}, hum = {'h', 'u', 'm'}, skin = {'s'};
  // No map joined, or its own file not fetched yet: not the pack's to hold.
  CHECK(!cc::keep_in_map_pack(files, keeper, "sound/hum.wav", hum, &kept, error) && error.empty());
  cc::map_pack_begins(keeper, "maps/Tower.bsp");
  CHECK(!cc::keep_in_map_pack(files, keeper, "sound/hum.wav", hum, &kept, error) && error.empty());
  // The map starts its pack; what follows joins it and is read at once; looks stay out.
  CHECK_MSG(cc::keep_in_map_pack(files, keeper, "maps/tower.bsp", map, &kept, error), error);
  CHECK(kept.in_archive && kept.count == 1 && fs::exists(base / "maps" / "tower.pak"));
  CHECK(!fs::exists(base / "maps" / "tower.bsp"));
  CHECK_MSG(cc::keep_in_map_pack(files, keeper, "sound/hum.wav", hum, &kept, error), error);
  CHECK(kept.count == 2 && kept.mounted);
  CHECK(!cc::keep_in_map_pack(files, keeper, "skins/red.pcx", skin, &kept, error) && error.empty());
  std::vector<uint8_t> store;
  const auto got_map = cc::find_file(files, "maps/tower.bsp", store);
  CHECK(std::vector<uint8_t>(got_map.begin(), got_map.end()) == map);
  const auto got_hum = cc::find_file(files, "sound/hum.wav", store);
  CHECK(std::vector<uint8_t>(got_hum.begin(), got_hum.end()) == hum);
  // The next map joined is one the game has: nothing more goes into the first map's pack.
  cc::map_pack_begins(keeper, "maps/start.bsp");
  CHECK(!cc::keep_in_map_pack(files, keeper, "sound/other.wav", hum, &kept, error));
  CHECK(cc::open_map_pack_of(files).files == 2);
  ge::test::clear_dir(root);
}
