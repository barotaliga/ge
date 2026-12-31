// A Return to Castle Wolfenstein match on a floor of our own, served by the server core for the
// tests that record and watch one (rtcw_tv_test.cpp, rtcw_tv_node_test.cpp).
//
// ge:summary Test helper: a served Return to Castle Wolfenstein match on two maps of one floor
// ge:keywords test helper rtcw served match floor maps bots watched
// ge:skill testing net
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "temp_dir.hpp"

namespace rtcw_watched {

namespace br = ge::bsp;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace gs = ge::server;

// Two maps of one floor, a side's spot at each end.
inline fs::path floor_maps(std::string_view name) {
  const fs::path root = fs::temp_directory_path() / name;
  ge::test::clear_dir(root);
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  const auto put = [&world](const char* what, const char* where) {
    world.entities.push_back({{{"classname", what}, {"origin", where}}});
  };
  put("team_CTF_redplayer", "-200 0 24");
  put("team_CTF_redspawn", "-200 0 24");
  put("team_CTF_blueplayer", "200 0 24");
  put("team_CTF_bluespawn", "200 0 24");
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  const fs::path maps = root / "main" / "maps";
  fs::create_directories(maps);
  for (const char* file : {"mp_near.bsp", "mp_far.bsp"})
    std::ofstream(maps / file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return root;
}

struct Watched {
  fs::path root;
  gs::Server server;
  bool open = false;

  explicit Watched(std::string_view folder) : root(floor_maps(folder)) {
    gs::ServerConfig c;
    c.root = root.string();
    c.map = "mp_near";
    c.maxclients = 8;
    c.offline = true;
    c.tv_delay_s = 0.5;
    c.rules["g_warmup"] = "0";
    std::string error;
    open = gs::server_open(server, cn::rtcw_server_game(), c, nullptr, nullptr, error);
    CHECK_MSG(open, error);
  }
  Watched(const Watched&) = delete;
  Watched& operator=(const Watched&) = delete;
  ~Watched() {
    if (open) gs::server_close(server);
    ge::test::clear_dir(root);
  }
  bool type(const std::string& line) { return server.game->console(server.state, line); }
  std::vector<std::vector<uint8_t>> views(int players) {
    std::vector<std::vector<uint8_t>> out(static_cast<size_t>(players));
    for (int p = 0; p < players; ++p)
      server.game->player_view(server.state, p, out[static_cast<size_t>(p)]);
    return out;
  }
};

}  // namespace rtcw_watched
