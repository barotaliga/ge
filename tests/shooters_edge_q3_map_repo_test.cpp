// A QUAKE III ARENA SERVER WITH A MAP REPOSITORY (sv_map_repo), the repository a file server on
// loopback: the map list holds the repository's index, a change to a map the server lacks waits on
// the fetch (the match going on) and is served once the map is kept in the game folder, the
// players told meanwhile and the clients told the repositories in the system info (`sv_mapRepo`);
// a map no repository holds leaves the server where it is. Our window, joining a level whose map
// it lacks, fetches the map from the repository itself and keeps it. A machine with no loopback
// socket (a sandbox) skips.
//
// ge:summary Test: a Quake III Arena server and our window fetch a map they lack from a map
// ge:summary repository
// ge:keywords test sv_map_repo sv_maprepo cl_map_repo map-repository q3-server map-change loopback
// ge:skill net shooter testing
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;

// A repository on loopback serving `files` by path; false (and the test skipped) where no
// loopback socket opens.
bool open_repo(gn::FileServer& web, const std::map<std::string, std::vector<uint8_t>>& files,
               std::string& url) {
  std::string error;
  const bool up = gn::file_server_open(
      web, gn::loopback_v4(0), {},
      [&files](const std::string& path, std::vector<uint8_t>& out) {
        const auto f = files.find(path);
        if (f == files.end()) return false;
        out = f->second;
        return true;
      },
      error);
  if (!up) ge::test::skip("no loopback TCP socket here: " + error);
  url = "http://127.0.0.1:" + std::to_string(web.listener.local.port) + "/repo";
  return up;
}

void write_file(const fs::path& path, const std::vector<uint8_t>& bytes) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

// A map of the game's family with two spawn spots.
std::vector<uint8_t> hall() {
  namespace br = ge::bsp;
  br::Fixture halls = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    halls.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &bytes, &error), error);
  return bytes;
}

// The web server and the fetch are real sockets while the game's clock is simulated: a millisecond
// of real time a step keeps a fetch's silence limit (30 simulated seconds) from passing before a
// busy machine has moved its bytes.
void let_the_sockets_work() { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }

}  // namespace

TEST(a_q3_server_fetches_a_map_it_lacks_from_its_map_repository) {
  const std::vector<uint8_t> map = hall();
  std::map<std::string, std::vector<uint8_t>> served;
  served["repo/baseq3/maps/far.bsp"] = map;
  const std::string index = "far The Far Hall\n";
  served["repo/baseq3/maps/index.txt"] = {index.begin(), index.end()};
  gn::FileServer web;
  std::string repo, error;
  if (!open_repo(web, served, repo)) return;

  const fs::path root = fs::temp_directory_path() / "ge_q3_map_repo";
  ge::test::clear_dir(root);
  write_file(root / "baseq3" / "maps" / "hall.bsp", map);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  c.rules["sv_map_repo"] = repo;

  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
  gs::Server s;
  const gs::ServerGame& game = q3_dedicated_game();
  CHECK_MSG(gs::server_open(s, game, c, &port, nullptr, error), error);
  if (s.state == nullptr) return;

  auto join = std::make_unique<Q3Join>();
  Q3ClientConfig cc;
  cc.info = "\\name\\Walker\\rate\\25000\\snaps\\20";
  cc.packs = q3_dedicated_serve(s.state).host.end.packs;
  q3_join_start(*join, mine, cc, gn::sim_address(0, kPortQ3), false, 7, s.now_us);
  std::string printed, commands;
  int32_t next_move = 0, snapshot_ms = 0;
  const auto frames = [&](int most, const auto& until) {
    for (int f = 0; f < most && !until(); f++) {
      const int32_t now = int32_t(s.now_us / 1000);
      gn::sim_advance(net, s.now_us);
      gn::file_server_step(web, double(s.now_us) / 1e6);
      let_the_sockets_work();
      q3_join_frame(*join, s.now_us);
      for (const Q3ClientEvent& e : join->end.events)
        if (e.kind == Q3ClientEvent::Kind::snapshot)
          snapshot_ms = now;
        else if (e.kind == Q3ClientEvent::Kind::command || e.kind == Q3ClientEvent::Kind::printed)
          commands += e.text + "\n";
      join->end.events.clear();
      if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
        next_move = now + 10;
        q3_client_move(join->end, q3_scripted_move(join->end, 0, now, snapshot_ms, true), now);
      }
      q3_join_flush(*join, s.now_us);
      gs::server_frame(s);
      std::vector<std::string> lines;
      game.console_lines(s.state, lines);
      for (const std::string& l : lines) printed += l + "\n";
    }
    return until();
  };
  const auto strings = [&] { return join->end.stream.game.strings; };
  const auto map_told = [&] {
    return ge::gen3::packet_info_value(strings()[kQ3CsServerInfo], "mapname");
  };
  CHECK(frames(2000, [&] { return join->end.stage == Q3ClientStage::active; }));
  // The clients are told the folder and the repository.
  CHECK_MSG(
      ge::gen3::packet_info_value(strings()[kQ3CsSystemInfo], "sv_mapRepo") == "baseq3 " + repo,
      strings()[kQ3CsSystemInfo]);

  // The map list: the server's own map and the one the repository's index offers.
  std::vector<std::string> listed;
  CHECK(frames(20000, [&] {
    game.maps(s.state, listed);
    return listed.size() == 2;
  }));
  CHECK(listed == (std::vector<std::string>{"far", "hall"}));

  // A map nobody holds: no repository gives it, the server stays on its map.
  CHECK(game.console(s.state, "map nowhere"));
  CHECK(frames(20000, [&] { return printed.find("The map stays") != std::string::npos; }));
  frames(200, [] { return false; });  // the lines on their way to him
  CHECK_MSG(commands.find("The server lacks nowhere: fetching it from a map repository.") !=
                std::string::npos,
            commands);
  CHECK(map_told() == "hall" && gs::server_map(s) == "hall");

  // The map the repository holds: fetched, kept, then served; he plays on in the new level.
  const uint64_t states = join->end.game_states;
  CHECK(game.console(s.state, "map far"));
  CHECK(frames(40000,
               [&] { return map_told() == "far" && join->end.stage == Q3ClientStage::active; }));
  CHECK(join->end.game_states == states + 1);
  CHECK_MSG(printed.find("far is here. Get it yourself at " + repo + "/") != std::string::npos,
            printed);
  CHECK(fs::exists(root / "baseq3" / "maps" / "far.bsp"));
  std::ifstream book(root / "baseq3" / "maps" / "map-repo-kept.txt");
  std::string line;
  CHECK(std::getline(book, line) && line.ends_with(" maps/far.bsp"));
  gs::server_close(s);
  ge::test::clear_dir(root);
}

TEST(our_window_fetches_the_levels_map_from_the_servers_repository_itself) {
  const std::vector<uint8_t> map = hall();
  std::map<std::string, std::vector<uint8_t>> served;
  served["repo/baseq3/maps/far.bsp"] = map;
  gn::FileServer web;
  std::string repo, error;
  if (!open_repo(web, served, repo)) return;

  // The server plays `far`; the window's own install lacks it.
  const fs::path root = fs::temp_directory_path() / "ge_q3_map_repo_window";
  ge::test::clear_dir(root);
  write_file(root / "server" / "baseq3" / "maps" / "far.bsp", map);
  write_file(root / "window" / "baseq3" / "maps" / "hall.bsp", map);
  gs::ServerConfig c;
  c.root = (root / "server").string();
  c.map = "far";
  c.rules["sv_map_repo"] = repo;
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
  gs::Server s;
  CHECK_MSG(gs::server_open(s, q3_dedicated_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;

  namespace gc = ge::classic;
  gc::content::SearchPath files;
  CHECK_MSG(gc::content::open_game_dir((root / "window").string(), "", files, error,
                                       *gc::content::find_profile("q3")),
            error);
  Remote remote;
  remote.game = [] { return net_module("q3"); };
  remote.packs_from = &files.vfs;
  std::vector<std::string> kept;
  remote.keep_file = [&](const std::string&, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin*) {
    write_file(root / "window" / "baseq3" / path, bytes);
    kept.push_back(path);
  };
  remote.keep_pack = [](const std::string&, std::span<const uint8_t>, std::string&) {
    return false;
  };
  JoinConfig cfg;
  cfg.name = "Windower";
  remote_start(remote, mine, gn::sim_address(0, kPortQ3), cfg);
  std::vector<std::string> said;
  const auto playing = [&said] {
    return std::any_of(said.begin(), said.end(),
                       [](const std::string& l) { return l.starts_with("playing on "); });
  };
  // The repository answers nothing for the first steps: however long the map takes, the player is
  // not in the level before it.
  constexpr int kSilent = 100;
  for (int f = 0; f < 40000 && !playing(); f++) {
    const int64_t before = s.now_us;
    gn::sim_advance(net, s.now_us);
    if (f >= kSilent) {
      gn::file_server_step(web, double(s.now_us) / 1e6);
      let_the_sockets_work();
    }
    gs::server_frame(s);
    if (!remote.active) break;
    remote_step(remote, double(s.now_us - before) * 1e-6, said);
  }
  const auto heard = [&said](const std::string& line) {
    return std::find(said.begin(), said.end(), line) != said.end();
  };
  // In the level once the map is in: the fetch came first.
  CHECK(playing());
  CHECK(heard("Fetching far from the server's map repository"));
  CHECK(heard("far came from " + repo + "/"));
  CHECK(kept == std::vector<std::string>{"maps/far.bsp"});
  CHECK(fs::exists(root / "window" / "baseq3" / "maps" / "far.bsp"));
  remote_disconnect(remote);
  gs::server_close(s);
  ge::test::clear_dir(root);
}
