// A QUAKEWORLD SERVER WITH A MAP REPOSITORY (sv_map_repo), the repository a file server on
// loopback: a vote for a map the server lacks is taken, the map fetched before the change and kept
// in the game folder while the match goes on, the players told where it came from; our client,
// told the repository in the server info, fetches the map from there itself and keeps it as one
// file; a map no repository holds leaves the server where it is. A machine with no loopback socket
// (a sandbox) skips.
//
// ge:summary Test: a QuakeWorld server and client fetch a map they lack from a map repository
// ge:keywords test sv_map_repo cl_map_repo map-repository maprepo vote-map loopback qw-server
// ge:skill net shooter testing
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "net/sim_network.hpp"
#include "server/config.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace se = shooters_edge::net;

void put(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

bool printed(const se::QwClientEnd& c, const std::string& part) {
  for (const std::string& p : c.prints)
    if (p.find(part) != std::string::npos) return true;
  return false;
}

// The web server and the fetch are real sockets while the game's clock is simulated: a millisecond
// of real time a step keeps a fetch's silence limit (30 simulated seconds) from passing before a
// busy machine has moved its bytes.
void let_the_sockets_work() { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }

}  // namespace

TEST(a_server_and_its_client_fetch_a_map_they_lack_from_the_repository) {
  // The repository: one map as its pack, the map and a sound inside.
  std::string error;
  std::vector<uint8_t> bsp, pack, own;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak(
                {{"maps/halls.bsp", bsp}, {"sound/halls/hum.wav", std::vector<uint8_t>(900, 7)}},
                &pack, &error),
            error);
  std::map<std::string, std::vector<uint8_t>> served;
  served["repo/quake/arena/maps/halls.pak"] = pack;
  gn::FileServer web;
  const bool up = gn::file_server_open(
      web, gn::loopback_v4(0), {},
      [&](const std::string& path, std::vector<uint8_t>& out) {
        const auto f = served.find(path);
        if (f == served.end()) return false;
        out = f->second;
        return true;
      },
      error);
  if (!up) {
    ge::test::skip("no loopback TCP socket here: " + error);
    return;
  }
  const std::string repo = "http://127.0.0.1:" + std::to_string(web.listener.local.port) + "/repo";

  // The server: a game folder with no such map.
  const fs::path root = fs::temp_directory_path() / "ge_se_qw_map_repo";
  ge::test::clear_dir(root);
  CHECK_MSG(ge::vfs::write_pak({{"readme.txt", std::vector<uint8_t>(4, 'x')}}, &own, &error),
            error);
  put(root / se::kGameFolder / "pak0.pak", own);
  gs::ServerConfig c;
  c.hostname = "Repo Night";
  c.map = "arena";
  c.maxclients = 8;
  c.root = root.string();
  c.rules["sv_map_repo"] = repo;
  c.rules["sv_map_repo_folder"] = "quake/arena";  // not the game folder's own name
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport sp, cp;
  gn::open_sim_transport(sp, net, gn::sim_address(0, 27500));
  gn::open_sim_transport(cp, net, gn::sim_address(1, 27001));
  gs::Server s;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &sp, nullptr, error), error);

  // Our client: the game's own files, no map but the arena's.
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.fetch_content = true;
  cc.read_file = [](const std::string&, const std::string& path) {
    const bool lacked = path.starts_with("maps/") || path.starts_with("sound/halls/");
    return lacked ? std::vector<uint8_t>() : std::vector<uint8_t>(10, 1);
  };
  std::vector<std::string> kept;
  cc.keep_file = [&kept](const std::string&, const std::string& path, const std::vector<uint8_t>&,
                         const ge::vfs::ArchiveOrigin*) { kept.push_back(path); };
  se::QwClientEnd client;
  se::client_start(client, cp, gn::sim_address(0, 27500), cc, 0);
  const auto frames = [&](int most, const auto& until) {
    for (int f = 0; f < most && !until(); f++) {
      const int64_t now = s.now_us;
      gn::sim_advance(net, now);
      gn::file_server_step(web, static_cast<double>(now) / 1e6);
      let_the_sockets_work();
      se::client_tick(client, now);
      gs::server_frame(s);
    }
    return until();
  };
  CHECK(frames(600, [&] { return client.stage == se::ClientStage::active; }));
  CHECK(ge::classic::protocol::info_get(client.serverinfo, "*maprepo") == "quake/arena " + repo);

  // A map nobody holds: the vote is taken, no repository gives it, the server stays.
  se::client_command(client, "vote map nowhere");
  CHECK(frames(20000, [&] { return printed(client, "The map stays"); }));
  CHECK(printed(client, "The server lacks nowhere: fetching it from a map repository."));
  // The server's own console hears it too (the dedicated server prints these lines).
  std::vector<std::string> console;
  se::qw_game().console_lines(s.state, console);
  CHECK(std::find(console.begin(), console.end(),
                  "The server lacks nowhere: fetching it from a map repository.") != console.end());
  CHECK(gs::server_status(s).find("map=arena") != std::string::npos);
  CHECK(client.spawncount == 1);

  // The map the repository holds: fetched by the server, then by the client itself.
  se::client_command(client, "vote map halls");
  CHECK(frames(40000,
               [&] { return client.spawncount == 2 && client.stage == se::ClientStage::active; }));
  CHECK_MSG(gs::server_status(s).find("map=halls") != std::string::npos, gs::server_status(s));
  CHECK(printed(client, "halls is here. Get it yourself at " + repo + "/"));
  CHECK(fs::exists(root / se::kGameFolder / "maps" / "halls.pak"));
  CHECK(kept == std::vector<std::string>{"maps/halls.pak"});
  CHECK(client.downloaded.count("maps/halls.bsp") == 1);
  CHECK(client.downloaded.count("sound/halls/hum.wav") == 1);
  CHECK(!client.repo_said.empty() &&
        client.repo_said.back() == "maps/halls.bsp came from " + repo + "/");
  // Served twice: once to the server, once to the client (nothing else asked was there).
  CHECK_MSG(web.stats.served == 2, "served " + std::to_string(web.stats.served) + " times");
  gs::server_close(s);
  ge::test::clear_dir(root);
}
