// A QUAKE II SERVER WITH A MAP REPOSITORY (sv_map_repo), the repository a file server on loopback:
// a change to a map the server lacks (a vote takes one) waits on the fetch, the map kept in the
// game folder and the players told; our client, told the repositories in the stuffed `maprepo`
// line, fetches the map from there itself and keeps it as one file; a map no repository holds
// leaves the server where it is. A machine with no loopback socket (a sandbox) skips.
//
// ge:summary Test: a Quake II server and client fetch a map they lack from a map repository
// ge:keywords test sv_map_repo cl_map_repo map-repository maprepo q2-server changelevel loopback
// ge:skill net shooter testing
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
#include "server/server.hpp"
#include "shooter/brush_contents.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace cn = shooters_edge::net;

// A walled hall with two spawn spots, as Quake II's map bytes.
std::vector<uint8_t> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi, ge::shooter::kSqSolid, "world/wall");
  };
  w.models[0] = {box(-1024, -1024, -16, 1024, 1024, 0), box(-1040, -1024, -16, -1024, 1024, 256),
                 box(1024, -1024, -16, 1040, 1024, 256), box(-1040, 1024, -16, 1040, 1040, 256),
                 box(-1040, -1040, -16, 1040, -1024, 256)};
  for (const char* at : {"-400 -400 24", "400 400 24"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    w.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

bool printed(const cn::Q2ClientEnd& c, const std::string& part) {
  for (const auto& p : c.prints)
    if (p.find(part) != std::string::npos) return true;
  return false;
}

// The web server and the fetch are real sockets while the game's clock is simulated: a millisecond
// of real time a step keeps a fetch's silence limit (30 simulated seconds) from passing before a
// busy machine has moved its bytes.
void let_the_sockets_work() { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }

}  // namespace

TEST(a_q2_server_and_its_client_fetch_a_map_they_lack_from_the_repository) {
  const std::vector<uint8_t> map = hall();
  std::map<std::string, std::vector<uint8_t>> served;
  served["repo/baseq2/maps/far.bsp"] = map;
  const std::string index = "far  The Far Hall\n# a note\nHALL\nbad/name\n";
  served["repo/baseq2/maps/index.txt"] = {index.begin(), index.end()};
  std::string error;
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

  // The server: the hall on disk, no `far`, a cap that leaves room for one map only.
  const fs::path root = fs::temp_directory_path() / "ge_se_q2_map_repo";
  ge::test::clear_dir(root);
  fs::create_directories(root / "baseq2" / "maps");
  std::ofstream(root / "baseq2" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size()));
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.seed = 3;
  c.rules["sv_map_repo"] = repo;
  c.rules["sv_map_repo_keep"] = "1";  // a megabyte
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port, near;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  gn::open_sim_transport(near, net, gn::sim_address(1, 27901));
  gs::Server s;
  const gs::ServerGame& g = cn::q2_game();
  CHECK_MSG(gs::server_open(s, g, c, &port, nullptr, error), error);
  if (s.state == nullptr) return;

  // Our client: no map but the hall.
  cn::Q2ClientConfig cc;
  cc.name = "visitor";
  cc.fetch = true;
  cc.ask_map_pack = true;
  cc.fetch_map_repo = true;
  cc.read_file = [&map](const std::string& path) {
    return path == "maps/hall.bsp" ? map : std::vector<uint8_t>();
  };
  std::vector<std::string> kept;
  cc.keep_file = [&kept](const std::string& path, const std::vector<uint8_t>&,
                         const ge::vfs::ArchiveOrigin*) { kept.push_back(path); };
  cn::Q2ClientEnd client;
  cn::q2_client_start(client, near, gn::sim_address(0, cn::kPortQ2), cc,
                      static_cast<double>(s.now_us) / 1e6);
  const auto frames = [&](int most, const auto& until) {
    for (int f = 0; f < most && !until(); f++) {
      gn::sim_advance(net, s.now_us);
      gn::file_server_step(web, static_cast<double>(s.now_us) / 1e6);
      let_the_sockets_work();
      cn::q2_client_tick(client, s.now_us);
      gs::server_frame(s);
    }
    return until();
  };
  CHECK_MSG(frames(300, [&] { return client.stage == cn::ClientStage::active; }), client.refused);

  // The map list: the server's own maps and those the repository's index offers, each once.
  std::vector<std::string> listed;
  CHECK(frames(20000, [&] {
    g.maps(s.state, listed);
    return listed.size() == 2;
  }));
  CHECK(listed == (std::vector<std::string>{"far", "hall"}));

  // A map nobody holds: no repository gives it, the server stays.
  CHECK(g.console(s.state, "map nowhere"));
  CHECK(frames(20000, [&] { return printed(client, "The map stays"); }));
  CHECK(printed(client, "The server lacks nowhere: fetching it from a map repository."));
  CHECK_MSG(gs::server_map(s) == "hall", gs::server_map(s));

  // The map the repository holds, voted for: taken though the server lacks it, fetched by the
  // server, then by the client itself.
  cn::q2_client_command(client, "vote map far");
  CHECK(frames(40000, [&] {
    return gs::server_map(s) == "far" && client.stage == cn::ClientStage::active &&
           client.downloaded.count("maps/far.bsp") == 1;
  }));
  CHECK(printed(client, "far is here. Get it yourself at " + repo + "/"));
  CHECK(fs::exists(root / "baseq2" / "maps" / "far.bsp"));
  CHECK(kept == std::vector<std::string>{"maps/far.bsp"});
  bool told = false;
  for (const std::string& line : client.http.said)
    told = told || line == "[REPO] maps/far.bsp came from " + repo + "/";
  CHECK(told);
  // Served three times: the index, then the map to the server and to the client.
  CHECK_MSG(web.stats.served == 3, "served " + std::to_string(web.stats.served) + " times");
  // The book of kept maps lists it.
  std::ifstream book(root / "baseq2" / "maps" / "map-repo-kept.txt");
  std::string line;
  CHECK(std::getline(book, line) && line.ends_with(" maps/far.bsp"));
  gs::server_close(s);
  ge::test::clear_dir(root);
}
