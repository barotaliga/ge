// A SERVER'S MAP REPOSITORIES (sv_map_repo, genres/shooter/map_repo.hpp), as every classic game's
// server uses them: the settings read once when the server opens, and each change of map asked
// through `repo_holds`, which fetches a map the server lacks before the change and keeps it in the
// game folder, the players told meanwhile. How a game tells its clients the repositories is its
// own (QuakeWorld's server info key `*maprepo`, Quake II's stuffed `maprepo` line).
//
//   read_map_repo_settings(config, settings, error)  the rules (kMapRepoRules) read
//   open_map_repo(repo, settings, files)      once, when the server opens; "" told: none set
//   repo_holds(repo, files, map, now, say, failed) -> true while the change waits, or failed
//   step_map_repo_index(index, repo, now)     each frame: the repositories' indexes asked once
//   with_repo_maps(local, index)              a map list with the maps the repositories offer
//
// A map the server already holds is not fetched; when its file came from a repository, the book of
// kept maps notes it played (map_repo_played), so `sv_map_repo_keep` removes the least recently
// played first.
//
// ge:summary A classic server's map repositories: the settings read, a change held on the fetch
// ge:keywords sv_map_repo sv_map_repo_folder sv_map_repo_keep repo_holds repo_game open_map_repo
// ge:keywords map-repository server-library step_map_repo_index with_repo_maps map-list
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_map_repo_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include "server/server.hpp"
#include "shooter/map_repo.hpp"
#include "shooter/map_repo_index.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::net {

// The settings as the server was started with them.
struct MapRepoSettings {
  std::string repos;   // sv_map_repo
  std::string folder;  // sv_map_repo_folder ("": the game folder's own name)
  uint64_t keep = 0;   // sv_map_repo_keep, bytes (0: no cap)
};

// The settings, for a game's table of rules: sv_map_repo, sv_map_repo_folder, sv_map_repo_keep.
extern const std::array<ge::server::GameRule, 3> kMapRepoRules;

// The settings read from the server's config; false with the reason and where to look.
bool read_map_repo_settings(const ge::server::ServerConfig& c, MapRepoSettings& out,
                            std::string& error);

// The game folder's own name, which a repository files this game's maps under by default.
std::string repo_game(const ge::classic::content::SearchPath& files);

// `repo` set up from `s`; what the clients are told (the folder, then each repository; "" with
// none), ge::shooter::map_repo_told's text.
std::string open_map_repo(ge::shooter::MapRepoHost& repo, const MapRepoSettings& s,
                          const ge::classic::content::SearchPath& files);

// One step of a change to `name`: a map the server lacks fetched from `repo` and kept in the game
// folder, `say` taking each line for the players. True while the change waits, and when no
// repository gave it (the map stays, `failed` says why); false when the change may go on.
bool repo_holds(ge::shooter::MapRepoHost& repo, const ge::classic::content::SearchPath& files,
                const std::string& name, double now_s,
                const std::function<void(const std::string&)>& say, std::string& failed);

// The repositories' indexes (map_repo_index.hpp) asked once the server runs, a step each frame;
// nothing is asked with no repository set.
void step_map_repo_index(ge::shooter::MapRepoIndex& index, const ge::shooter::MapRepoHost& repo,
                         double now_s);

// `local` (the maps the server holds) with every map the repositories' indexes offer that it
// lacks, sorted ignoring case, each once.
std::vector<std::string> with_repo_maps(std::vector<std::string> local,
                                        const ge::shooter::MapRepoIndex& index);

}  // namespace shooters_edge::net
