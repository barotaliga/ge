// ge:summary The hub's maps fetched from each game's web map sources into its fetched folder
// ge:keywords hub map-backends map-repo fetch fetched
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_map_fetch_test.cpp
#include "shooters_edge/hub/map_fetch.hpp"

#include <cstring>
#include <filesystem>
#include <system_error>

#include "shooters_edge/classic/content/map_version_name.hpp"
#if defined(SE_HUB_Q1)
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#endif

namespace shooters_edge::hub {

namespace fs = std::filesystem;
namespace sh = ge::shooter;
using ge::hub::MapWant;
using ge::hub::MapWanted;

namespace {

double seconds(int64_t us) { return static_cast<double>(us) / 1e6; }

// The host a source's address names, for the page ("maps.example.org").
std::string host_of(const std::string& address) {
  std::string_view s = address;
  if (const size_t at = s.find("://"); at != std::string_view::npos) s.remove_prefix(at + 3);
  return std::string(s.substr(0, s.find('/')));
}

bool have(const MapFetchGame& g, std::string_view map) {
  std::error_code ec;
  for (const char* ending : {".bsp", ".pak", ".pk3"}) {
    if (fs::is_regular_file(fs::path(g.dir) / "maps" / (std::string(map) + ending), ec))
      return true;
  }
  return false;
}

// Takes only a map in the version of checksum `sum`; a build without Quake tells no version.
bool is_version([[maybe_unused]] const std::string& map, [[maybe_unused]] uint32_t sum,
                [[maybe_unused]] std::span<const uint8_t> bsp) {
#if defined(SE_HUB_Q1)
  return net::sum_wanted("maps/" + map + ".bsp", net::map_checksums(bsp), std::span(&sum, 1))
      .has_value();
#else
  return false;
#endif
}

// A version of a map kept under its version's name, the map alone.
bool keep_version(const MapFetchGame& g, const sh::MapRepoFetch& f, const std::string& name,
                  std::string& reason) {
  sh::MapRepoFetch bare;
  bare.map = name;
  bare.state = sh::MapRepoState::done;
  bare.shape = sh::MapRepoShape::map;
  std::vector<uint8_t> bsp;
  if (!sh::map_repo_map(f, &bsp, &reason)) return false;
  bare.files.emplace_back("maps/" + name + ".bsp", std::move(bsp));
  std::string kept;
  return sh::map_repo_keep(bare, g.dir, &kept, &reason);
}

// A finished fetch checked and kept; false with the reason.
bool keep(const MapFetchGame& g, const sh::MapRepoFetch& f, const std::string& name,
          std::string& reason) {
  if (ge::classic::content::read_map_version_name(name)) return keep_version(g, f, name, reason);
  if (f.shape == sh::MapRepoShape::map &&
      (f.files.empty() || !looks_like_bsp(f.files.front().second))) {
    reason = "what the map source sent is not a map";
    return false;
  }
  std::string kept;
  if (!sh::map_repo_keep(f, g.dir, &kept, &reason)) return false;
  return true;
}

}  // namespace

MapFetcher::MapFetcher() {
  options.http.user_agent = "sehub";
  options.http.stall_s = 20;
  options.most_bytes = uint64_t{128} << 20;
  options.most_files = 500;
}

bool looks_like_bsp(std::span<const uint8_t> bytes) {
  if (bytes.size() < 8) return false;
  const uint8_t v29[4] = {29, 0, 0, 0};
  return std::memcmp(bytes.data(), v29, 4) == 0 || std::memcmp(bytes.data(), "BSP2", 4) == 0 ||
         std::memcmp(bytes.data(), "2PSB", 4) == 0 || std::memcmp(bytes.data(), "IBSP", 4) == 0;
}

bool map_fetch_add(MapFetcher& f, std::string_view game, std::string_view text,
                   const std::string& dir, std::string& error) {
  MapFetchGame g;
  g.repos = sh::read_map_repos(text);
  g.dir = dir;
  if (g.repos.empty()) {
    error = "no map source in '" + std::string(text) +
            "' reads: write the web addresses the maps lie under (https://host/folder/)";
    return false;
  }
  f.games[std::string(game)] = std::move(g);
  return true;
}

MapWanted map_fetch_want(MapFetcher& f, std::string_view game, std::string_view map,
                         int64_t now_us) {
  MapWanted out;
  const auto g = f.games.find(std::string(game));
  if (g == f.games.end()) return out;  // none: no source for that game
  if (have(g->second, map)) {
    out.state = MapWant::ready;
    return out;
  }
  const std::string key = std::string(game) + "/" + std::string(map);
  auto& one = f.maps[key];
  if (one && one->state == MapWant::failed && now_us - one->ended_us >= f.retry_s * 1'000'000)
    one.reset();
  if (!one) {
    one = std::make_unique<MapFetchOne>();
    sh::MapRepoOptions options = f.options;
    std::string asked(map);
    if (const auto v = ge::classic::content::read_map_version_name(map)) {
      asked = v->map;
      options.accept = [v = *v](std::span<const uint8_t> bsp) {
        return is_version(v.map, v.sum, bsp);
      };
    }
    sh::map_repo_start(one->fetch, g->second.repos, ".", asked, options, seconds(now_us));
    if (one->fetch.state == sh::MapRepoState::failed) {
      one->state = MapWant::failed;
      one->reason = one->fetch.error;
      one->ended_us = now_us;
    }
  }
  out.state = one->state;
  if (one->state == MapWant::fetching) {
    out.bytes = static_cast<int64_t>(sh::map_repo_received(one->fetch));
    out.total = static_cast<int64_t>(sh::map_repo_total(one->fetch));
    const auto& repos = one->fetch.repos;
    out.source = one->fetch.repo < repos.size() ? host_of(repos[one->fetch.repo].files) : "";
  } else if (one->state == MapWant::failed) {
    out.reason = one->reason;
  }
  return out;
}

void map_fetch_step(MapFetcher& f, int64_t now_us) {
  f.now_us = now_us;
  for (auto& [key, one] : f.maps) {
    if (!one || one->state != MapWant::fetching) continue;
    if (!sh::map_repo_step(one->fetch, seconds(now_us))) continue;
    one->ended_us = now_us;
    if (one->fetch.state != sh::MapRepoState::done) {
      one->state = MapWant::failed;
      one->reason = one->fetch.error;
      continue;
    }
    const size_t cut = key.find('/');
    const auto g = f.games.find(key.substr(0, cut));
    std::string reason;
    if (g != f.games.end() && keep(g->second, one->fetch, key.substr(cut + 1), reason)) {
      one->state = MapWant::ready;
    } else {
      one->state = MapWant::failed;
      one->reason = reason.empty() ? "the game has no folder for it" : reason;
    }
    one->fetch.files.clear();
  }
}

}  // namespace shooters_edge::hub
