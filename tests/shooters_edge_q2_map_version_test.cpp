// A QUAKE II SERVER THAT PLAYS ANOTHER VERSION OF A MAP than the player's: the player joins with
// the server's, from the server itself or from his map sites (`cl_map_sources`, a file server on
// loopback here), kept beside his own and used again the next time; a site's other version is
// passed over; and when nobody has it he is told what he can do. A machine with no loopback socket
// (a sandbox) skips.
//
// ge:summary Test: a Quake II player joins with the server's version of a map, or is told why not
// ge:keywords test q2 map-version map-checksum cl_map_sources map-sites keep_version use_map
// ge:skill net shooter testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <utility>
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
using Bytes = std::vector<uint8_t>;

// A walled hall, its walls `height` high: another height is another version.
Bytes hall(float height) {
  br::BrushWorld w;
  w.models.resize(1);
  const auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi, ge::shooter::kSqSolid, "world/wall");
  };
  w.models[0] = {box(-1024, -1024, -16, 1024, 1024, 0), box(-1040, -1024, -16, -1024, 1024, height),
                 box(1024, -1024, -16, 1040, 1024, height),
                 box(-1040, 1024, -16, 1040, 1040, height),
                 box(-1040, -1040, -16, 1040, -1024, height)};
  br::Entity e;
  e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "-400 -400 24"}};
  w.entities.push_back(e);
  Bytes bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

// The player's side of a join of a server on `maps/hall.bsp`, and what it did with his files.
struct Join {
  std::map<std::string, Bytes> site;                    // what his map site holds, by path
  Bytes own;                                            // his own copy (empty: none)
  std::vector<std::pair<std::string, Bytes>> versions;  // kept from before
  bool server_sends = false;

  std::vector<std::string> kept, kept_versions, used;
  std::string refused;
  bool playing = false;
  Bytes read;  // the map he plays on
  cn::Q2ClientEnd client;

  bool said(const std::string& part) const {
    for (const std::string& line : client.http.said)
      if (line.find(part) != std::string::npos) return true;
    return false;
  }

  // False where no loopback socket opens (the test skipped).
  bool run(const Bytes& servers) {
    std::string error;
    gn::FileServer web;
    if (!gn::file_server_open(
            web, gn::loopback_v4(0), {},
            [this](const std::string& path, Bytes& out) {
              const auto f = site.find(path);
              if (f != site.end()) out = f->second;
              return f != site.end();
            },
            error)) {
      ge::test::skip("no loopback TCP socket here: " + error);
      return false;
    }
    const fs::path root = fs::temp_directory_path() / "ge_se_q2_map_version";
    ge::test::clear_dir(root);
    fs::create_directories(root / "baseq2" / "maps");
    std::ofstream(root / "baseq2" / "maps" / "hall.bsp", std::ios::binary)
        .write(reinterpret_cast<const char*>(servers.data()), std::streamsize(servers.size()));
    gs::ServerConfig c;
    c.root = root.string();
    c.map = "hall";
    c.rules["sv_download"] = server_sends ? "1" : "0";
    gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
    gn::Transport port, near;
    gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
    gn::open_sim_transport(near, net, gn::sim_address(1, 27901));
    gs::Server s;
    CHECK_MSG(gs::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
    if (s.state == nullptr) return false;

    cn::Q2ClientConfig cc;
    cc.name = "visitor";
    cc.fetch = true;
    cc.map_sources = "http://127.0.0.1:" + std::to_string(web.listener.local.port) + "/maps";
    cc.read_file = [this](const std::string& path) {
      return path == "maps/hall.bsp" ? own : Bytes();
    };
    cc.keep_file = [this](const std::string& path, const Bytes&, const ge::vfs::ArchiveOrigin*) {
      kept.push_back(path);
    };
    cc.map_versions = [this](const std::string&) { return versions; };
    cc.keep_version = [this](const std::string& path, uint32_t, const Bytes&) {
      kept_versions.push_back(path);
      return std::string("maps/versions/hall.1.bsp");
    };
    cc.use_map = [this](const std::string&, const std::string& version) {
      used.push_back(version);
    };
    cn::q2_client_start(client, near, gn::sim_address(0, cn::kPortQ2), cc, 0);
    for (int f = 0; f < 8000 && !playing && client.stage != cn::ClientStage::dropped; f++) {
      gn::sim_advance(net, s.now_us);
      gn::file_server_step(web, double(s.now_us) / 1e6);
      // Real sockets under a simulated clock: a moment of real time a step.
      if (client.repo.state == ge::shooter::MapRepoState::running)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      cn::q2_client_tick(client, s.now_us);
      gs::server_frame(s);
      playing = client.stage == cn::ClientStage::active;
    }
    refused = client.refused;
    const auto got = client.downloaded.find("maps/hall.bsp");
    read = got != client.downloaded.end() ? got->second : own;
    cn::q2_client_stop(client);
    gs::server_close(s);
    ge::test::clear_dir(root);
    return true;
  }
};

const std::vector<std::string> kHall = {"maps/hall.bsp"};

}  // namespace

TEST(a_q2_player_joins_with_the_servers_version_from_his_map_sites) {
  const Bytes mine = hall(256), theirs = hall(320);
  Join j;
  j.own = mine;
  j.site["maps/hall.bsp"] = theirs;
  if (!j.run(theirs)) return;
  CHECK_MSG(j.playing, j.refused);
  CHECK(j.read == theirs);
  CHECK(j.kept_versions == kHall && j.kept.empty());  // beside his own, never over it
  // His own read until the version is in, and again once he has left.
  CHECK(j.used == (std::vector<std::string>{"", "maps/versions/hall.1.bsp", ""}));
  CHECK(j.said("Got the server's version of hall from http://127.0.0.1:"));

  // The next time the version kept is played at once: his sites are not asked.
  Join again;
  again.own = mine;
  again.versions = {{"maps/versions/hall.0.bsp", hall(300)}, {"maps/versions/hall.1.bsp", theirs}};
  if (!again.run(theirs)) return;
  CHECK_MSG(again.playing && again.read == theirs, again.refused);
  CHECK(!again.client.sites_asked && again.kept_versions.empty());
  CHECK(again.used == (std::vector<std::string>{"", "maps/versions/hall.1.bsp", ""}));
}

TEST(a_q2_server_that_hands_its_version_out_is_asked_before_the_sites) {
  const Bytes theirs = hall(320);
  Join j;
  j.own = hall(256);
  j.server_sends = true;
  if (!j.run(theirs)) return;
  CHECK_MSG(j.playing && j.read == theirs, j.refused);
  CHECK(j.kept_versions == kHall && j.kept.empty() && !j.client.sites_asked);
}

TEST(a_q2_player_with_no_copy_gets_the_map_from_his_sites) {
  const Bytes theirs = hall(320);
  Join j;
  j.site["maps/hall.bsp"] = theirs;
  if (!j.run(theirs)) return;
  CHECK_MSG(j.playing && j.read == theirs, j.refused);
  CHECK(j.kept == kHall && j.kept_versions.empty());  // his own copy from now on
}

TEST(a_q2_player_is_told_what_to_do_when_nobody_has_the_servers_version) {
  const Bytes mine = hall(256);
  Join j;
  j.own = mine;
  j.site["maps/hall.bsp"] = hall(300);  // a third version: passed over
  if (!j.run(hall(320))) return;
  CHECK(!j.playing && j.kept.empty() && j.kept_versions.empty());
  CHECK_MSG(j.refused.find("the server plays another version of hall than yours") == 0, j.refused);
  CHECK_MSG(j.refused.find("none of your map sites (cl_map_sources) has it") != std::string::npos &&
                j.refused.find("ask the people who run the server") != std::string::npos,
            j.refused);

  // The same version on both sides: nobody is asked for anything.
  Join same;
  same.own = mine;
  if (!same.run(mine)) return;
  CHECK_MSG(same.playing, same.refused);
  CHECK(!same.client.sites_asked && same.kept_versions.empty());
}
