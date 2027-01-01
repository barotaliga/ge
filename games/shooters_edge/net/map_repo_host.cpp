// A classic server's map repositories (map_repo_host.hpp).
//
// ge:summary The settings read into a MapRepoHost; a change of map held on its fetch
// ge:keywords repo_holds open_map_repo sv_map_repo_keep map-repository
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_map_repo_test.cpp
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <set>
#include <vector>

namespace shooters_edge::net {

namespace cl = ge::classic::content;
namespace sh = ge::shooter;

const std::array<ge::server::GameRule, 3> kMapRepoRules = {{
    {"sv_map_repo",
     "Map repositories the server fetches a map it lacks from, and names to its players.", nullptr,
     "\"\": none (the default); TEXT: one or more of github:<owner>/<repo>[@<ref>][/<folder>] or "
     "a URL, spaces between, each holding <game>/maps/<map>.bsp or .pak, or "
     "<game>/package/<map>/",
     false, "map sv_map_repo_folder sv_map_repo_keep"},
    {"sv_map_repo_folder", "The folder inside each map repository this server's maps lie under.",
     nullptr,
     "\"\": the game folder's own name, as id1, baseq2 or the mod's (the default); TEXT: that "
     "folder instead, as quake/fortress; .: the repository's top",
     false, "sv_map_repo"},
    {"sv_map_repo_keep",
     "How much room the maps fetched from map repositories may take on the server's disk; past it "
     "the least recently played of them are removed.",
     nullptr, "0: no limit (the default); N: that many megabytes", false, "sv_map_repo"},
}};

bool read_map_repo_settings(const ge::server::ServerConfig& c, MapRepoSettings& out,
                            std::string& error) {
  if (const auto it = c.rules.find("sv_map_repo"); it != c.rules.end()) out.repos = it->second;
  if (const auto it = c.rules.find("sv_map_repo_folder"); it != c.rules.end()) {
    if (!it->second.empty() && !sh::map_repo_folder_ok(it->second)) {
      error = "sv_map_repo_folder \"" + it->second +
              "\" is not a folder in a repository: plain names with / between, or . for its top "
              "(--explain=sv_map_repo_folder shows where it was set)";
      return false;
    }
    out.folder = it->second;
  }
  if (const auto it = c.rules.find("sv_map_repo_keep");
      it != c.rules.end() && !it->second.empty()) {
    char* end = nullptr;
    const long long mb = std::strtoll(it->second.c_str(), &end, 10);
    if (end == nullptr || *end != '\0' || mb < 0 || mb > (1LL << 40)) {
      error = "sv_map_repo_keep \"" + it->second +
              "\" is not a number of megabytes: 0 for no limit, or a whole number "
              "(--explain=sv_map_repo_keep shows where it was set)";
      return false;
    }
    out.keep = static_cast<uint64_t>(mb) << 20;
  }
  return true;
}

std::string repo_game(const cl::SearchPath& files) {
  return std::filesystem::path(files.folder).filename().string();
}

std::string open_map_repo(sh::MapRepoHost& repo, const MapRepoSettings& s,
                          const cl::SearchPath& files) {
  repo.repos = sh::read_map_repos(s.repos);
  repo.folder = s.folder.empty() ? repo_game(files) : s.folder;
  repo.keep_bytes = s.keep;
  return sh::map_repo_told(repo, repo.folder);
}

bool repo_holds(sh::MapRepoHost& repo, const cl::SearchPath& files, const std::string& name,
                double now_s, const std::function<void(const std::string&)>& say,
                std::string& failed) {
  std::vector<uint8_t> store;
  const std::string file = "maps/" + name + ".bsp";
  if (repo.repos.empty() || files.folder.empty() || name == "arena") return false;
  if (repo.map.empty() && !cl::find_file(files, file, store).empty()) {
    sh::map_repo_played(ge::classic::content::kept_path(files.folder), name,
                        static_cast<int64_t>(std::time(nullptr)));
    return false;
  }
  std::string kept;
  const sh::MapRepoHold hold = sh::map_repo_hold(
      repo, repo.folder, name, ge::classic::content::kept_path(files.folder), now_s, say, &kept);
  if (hold == sh::MapRepoHold::failed) failed = kept;
  if (hold == sh::MapRepoHold::kept) cl::refresh_map_pack(files, file);
  return hold != sh::MapRepoHold::kept;
}

void step_map_repo_index(sh::MapRepoIndex& index, const sh::MapRepoHost& repo, double now_s) {
  if (repo.repos.empty()) return;
  if (index.state == sh::MapRepoState::idle) {
    sh::map_repo_index_start(index, repo.repos, repo.folder, repo.options.http, now_s);
  }
  sh::map_repo_index_step(index, now_s);
}

std::vector<std::string> with_repo_maps(std::vector<std::string> local,
                                        const sh::MapRepoIndex& index) {
  const auto folded = [](std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
  };
  std::set<std::string> have;
  for (const std::string& m : local) have.insert(folded(m));
  for (const std::string& m : index.names)
    if (have.insert(m).second) local.push_back(m);
  std::sort(local.begin(), local.end(),
            [&](const std::string& a, const std::string& b) { return folded(a) < folded(b); });
  return local;
}

}  // namespace shooters_edge::net
