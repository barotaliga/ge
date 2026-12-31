// A setting typed on a running Quake II server is in force at once
// (games/q2/net/q2_game_settings.cpp): its name, its passwords, its limits and its bans; a value it
// cannot read changes nothing.
//
// ge:summary Test: settings typed on a running Quake II server reach it, a bad one changes nothing
// ge:keywords q2 live-settings sv_password sv_hostname sv_banmode running-server test
// ge:skill net console testing
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = ge::server;
namespace cn = shooters_edge::net;
namespace q2 = shooters_edge::net::detail::q2_game;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A walled hall with four deathmatch spots, written as <root>/baseq2/maps/hall.bsp; the root.
std::string hall_folder() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-512, -512, -16, 512, 512, 0));
  m.push_back(box(-528, -512, -16, -512, 512, 256));
  m.push_back(box(512, -512, -16, 528, 512, 256));
  m.push_back(box(-528, 512, -16, 528, 528, 256));
  m.push_back(box(-528, -528, -16, 528, -512, 256));
  w.entities.push_back(entity({{"classname", "worldspawn"}}));
  for (const char* at : {"-300 -300 24", "300 300 24", "-300 300 24", "300 -300 24"})
    w.entities.push_back(
        entity({{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_q2_live_settings_test";
  std::filesystem::create_directories(root / "baseq2" / "maps");
  std::ofstream(root / "baseq2" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  return root.string();
}

}  // namespace

TEST(a_setting_typed_on_a_running_quake_ii_server_is_in_force) {
  sv::ServerConfig c;
  c.root = hall_folder();
  c.map = "hall";
  c.hostname = "Before";
  c.maxclients = 4;
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  for (int i = 0; i < 20; i++) sv::server_frame(s);
  q2::Game& g = *static_cast<q2::Game*>(s.state);
  CHECK(g.net != nullptr && g.net->cfg.hostname == "Before" && g.net->cfg.password.empty());

  c.hostname = "After";
  c.password = "secret";
  c.rcon_password = "keeper";
  c.rules["sv_maxrate"] = "9000";
  c.rules["sv_banmode"] = "0";
  c.rules["sv_antilag"] = "1";
  CHECK_MSG(q2::configured(s.state, c, error), error);
  for (int i = 0; i < 20; i++) sv::server_frame(s);
  CHECK(g.net->cfg.hostname == "After" && g.net->cfg.password == "secret");
  CHECK(g.net->cfg.rcon_password == "keeper" && g.net->cfg.max_rate == 9000);
  CHECK(g.net->cfg.ban_mode == 0 && g.net->cfg.antilag == 1);

  sv::ServerConfig bad = c;
  bad.hostname = "Never";
  bad.rules["sv_banmode"] = "2";
  CHECK(!q2::configured(s.state, bad, error) && !error.empty());
  CHECK(g.net->cfg.hostname == "After" && g.net->cfg.ban_mode == 0);
  sv::server_close(s);
}

// The console's `sv_cheats` is the match's `cheats`: from the start, and a change on the next map.
TEST(the_console_s_sv_cheats_is_a_quake_ii_server_s_cheats) {
  sv::ServerConfig c;
  c.root = hall_folder();
  c.map = "hall";
  c.maxclients = 4;
  c.cheats = 1;
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  for (int i = 0; i < 20; i++) sv::server_frame(s);
  q2::Game& g = *static_cast<q2::Game*>(s.state);
  CHECK(g.rules->cvars.cheats());
  c.cheats = 0;
  CHECK_MSG(q2::configured(s.state, c, error), error);
  CHECK(g.rules->cvars.cheats());  // this map goes on as it started
  CHECK(cn::q2_game().console(s.state, "map hall"));
  for (int i = 0; i < 40; i++) sv::server_frame(s);
  CHECK(!g.rules->cvars.cheats());
  sv::server_close(s);
}

// The game's own names for the server's settings, as its server.cfg files write them.
TEST(quake_ii_s_own_names_set_the_server_s_settings) {
  const sv::ServerGame game = cn::q2_game();
  for (const auto& [name, setting] :
       {std::pair<std::string, std::string>{"password", "sv_password"},
        {"hostname", "sv_hostname"},
        {"maxclients", "sv_maxclients"},
        {"timeout", "sv_timeout"},
        {"cheats", "sv_cheats"}}) {
    bool found = false;
    for (int i = 0; i < game.name_count; i++)
      found = found || (game.names[i].name == name && game.names[i].setting == setting);
    CHECK_MSG(found, name);
  }
}

// What only a start takes is said on the console of a server that runs.
TEST(a_quake_ii_server_says_what_waits_for_its_next_start) {
  sv::ServerConfig c;
  c.root = hall_folder();
  c.map = "hall";
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  c.rules["sv_protocol"] = "native";
  CHECK_MSG(q2::configured(s.state, c, error), error);
  std::vector<std::string> said;
  cn::q2_game().console_lines(s.state, said);
  bool told = false;
  for (const std::string& line : said)
    told = told || line == "sv_protocol takes effect when the server starts again.";
  CHECK(told);
  sv::server_close(s);
}

// `sv_matchlog`: no file unless a server names one; named while it runs, the match is told in it
// from then on, across a map change, and taking the name away ends it.
TEST(a_quake_ii_match_is_told_in_a_file_only_when_the_server_names_one) {
  namespace fs = std::filesystem;
  sv::ServerConfig c;
  c.root = hall_folder();
  c.map = "hall";
  c.maxclients = 4;
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  q2::Game& g = *static_cast<q2::Game*>(s.state);
  const fs::path file = fs::path(g.files.folder) / "matches.log";
  fs::remove(file);
  const auto map_again = [&] {
    CHECK(cn::q2_game().console(s.state, "map hall"));
    for (int i = 0; i < 40; i++) sv::server_frame(s);
  };
  map_again();
  CHECK(!fs::exists(file) && !g.match_log.file.is_open());

  sv::ServerConfig bad = c;
  bad.rules["sv_matchlog"] = "../matches.log";
  CHECK(!q2::configured(s.state, bad, error) && error.find("plain file name") != std::string::npos);

  c.rules["sv_matchlog"] = "matches.log";
  c.rules["sv_matchlog_sync"] = "1";
  CHECK_MSG(q2::configured(s.state, c, error), error);
  map_again();
  const auto told = [&] {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  const std::string first = told();
  const size_t ends = first.find("ShutdownGame:");
  const size_t begins = first.find("InitGame: \\mapname\\hall");
  CHECK_MSG(ends != std::string::npos && begins != std::string::npos && ends < begins, first);

  c.rules["sv_matchlog"] = "";
  CHECK_MSG(q2::configured(s.state, c, error), error);
  map_again();
  CHECK(told() == first);
  sv::server_close(s);
  fs::remove(file);
}
