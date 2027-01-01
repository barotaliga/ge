// A level set up empty for a film, by the game's own server (record_set.hpp).
//
// ge:summary The game's server run on a map with nobody in it, and what stands there recorded
// ge:keywords record_set empty-level film-set hosted-run movie-set set_file
// ge:skill movie shooter
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/record_set.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "server/hosted.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::client {
namespace {

constexpr int kSetPort = 27990;  // the first tried, away from the games' own

}  // namespace

bool record_set(const std::string& game, const std::string& basedir, const std::string& folder,
                const std::string& map, const std::string& file, std::string& error) {
  const net::NetModule* module = net::net_module(game);
  if (module == nullptr) module = net::home_net_module();
  if (module == nullptr || module->server_game == nullptr) {
    error = "this game has no server of its own to set a level up with";
    return false;
  }
  char seconds[16];
  std::snprintf(seconds, sizeof seconds, "%.2f", kSetS);
  // A socket no one is told of, on this computer alone: a match with none has no recording.
  const std::string here = "127.0.0.1";
  const int port = free_port(kSetPort, here);
  if (port == 0) {
    error = "no port is free on this computer to set the level up on";
    return false;
  }
  std::vector<std::string> args = {"--root=" + basedir, "--port=" + std::to_string(port),
                                   "--map=" + map,      "--for=" + std::string(seconds),
                                   "--record=" + file,  "--status=0"};
  for (const auto& [name, value] : {std::pair<std::string, std::string>{"fs_basegame", game},
                                    {"net_ip", here},
                                    {"sv_master", ""},
                                    {"sv_visibility", "lan"}})
    args.insert(args.end(), {"+set", name, value});
  if (const std::string keep = ge::classic::content::kept_root(basedir); !keep.empty())
    args.push_back("--keep=" + keep);
  if (!folder.empty()) args.insert(args.begin() + 1, "--mod=" + folder);
  std::string said;
  ge::server::HostedRun run;
  const auto lines = [&](std::string_view line, bool bad) {
    if (bad && said.empty()) said = line;
  };
  if (!run.open(args, module->server_game(), lines, error)) return false;
  // Its clock is run ahead of the wall's: the level is ready in a moment.
  auto now = std::chrono::steady_clock::now();
  for (int i = 0; i < 4000 && run.step(now); i++) now += std::chrono::milliseconds(10);
  const int code = run.close();
  std::error_code ec;
  if (code != 0 || std::filesystem::file_size(file, ec) == 0 || ec) {
    error = said.empty() ? "the level " + map + " could not be set up" : said;
    return false;
  }
  return true;
}

}  // namespace shooters_edge::client
