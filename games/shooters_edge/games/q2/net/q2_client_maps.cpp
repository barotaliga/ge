// The scripted Quake II client, the version of the map it joins with (q2_client.hpp).
//
// A server states the checksum of its map among the level's settings (Q2ClientEnd's
// `map_checksum`). A player's copy of a map that is another version (an older release's, one
// rebuilt) would be another place to walk in, so before `begin`:
// 1. his own copy, when it is the server's version;
// 2. a version kept from a server before (`maps/versions/`);
// 3. the server's own file, from its map repositories, its web address or its channel;
// 4. his map sites (`cl_map_sources`), a copy of another version passed over.
// What is fetched is kept beside his copy, never over it. A map he has no copy of at all goes to
// the sites the same way once the server has not sent it.
//
// ge:summary The scripted Quake II client's map version: chosen by checksum, fetched, told
// ge:keywords q2-client map-version map-checksum choose_map_version take_version map-sites
// ge:keywords cl_map_sources map_still_lacked wanted-version
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_map_version_test.cpp
#include <cstdlib>

#include "shooters_edge/games/q2/net/q2_client_internal.hpp"
#include "shooters_edge/net/map_sites.hpp"

namespace shooters_edge::net {

using namespace detail::q2_client;

namespace detail::q2_client {

// The level's map as its path in the game ("" none).
std::string level_map(Q2ClientEnd& c) {
  const std::vector<std::string>& models = q2_demo(c).state.models;
  return models.size() > 1 && !map_word(models[1]).empty() ? models[1] : std::string();
}

// Whether `bsp` is the server's version: any is, for a server that states none.
bool version_right(Q2ClientEnd& c, std::span<const uint8_t> bsp) {
  const std::string& told = q2_demo(c).state.map_checksum;
  if (told.empty()) return true;
  return static_cast<int32_t>(std::strtoll(told.c_str(), nullptr, 10)) ==
         server::q2_map_checksum(bsp);
}

static void draw_version(Q2ClientEnd& c, const std::string& map, const std::string& version) {
  if (!c.cfg.use_map) return;
  c.cfg.use_map(map, version);
  c.versions_drawn.insert(map);
}

void choose_map_version(Q2ClientEnd& c) {
  c.version_wanted = c.sites_asked = c.from_sites = false;
  c.map_nowhere.clear();
  const std::string map = level_map(c);
  if (map.empty() || !c.cfg.keep_version) return;
  if (const auto it = c.downloaded.find(map); it != c.downloaded.end()) {
    if (version_right(c, it->second)) return;
    c.downloaded.erase(it);  // the server took another version of it up since
  }
  if (c.cfg.use_map) c.cfg.use_map(map, "");
  const std::vector<uint8_t> own = c.cfg.read_file ? c.cfg.read_file(map) : std::vector<uint8_t>{};
  if (!own.empty() && version_right(c, own)) return;
  if (c.cfg.map_versions)
    for (auto& [path, bytes] : c.cfg.map_versions(map))
      if (version_right(c, bytes)) {
        draw_version(c, map, path);
        c.downloaded[map] = std::move(bytes);
        return;
      }
  c.asked.erase(map);
  if (own.empty()) return;  // no copy of any version: fetched as any file he lacks
  c.version_wanted = true;
  c.http.said.push_back("The server plays another version of " + map_word(map) +
                        " than yours. Looking for its version.");
}

bool take_version(Q2ClientEnd& c, const std::string& path, const std::vector<uint8_t>& bytes) {
  if (!c.version_wanted || path != level_map(c)) return false;
  if (!version_right(c, bytes)) {
    c.http.said.push_back("What came for " + map_word(path) + " is another version again.");
    return true;
  }
  const uint32_t sum = static_cast<uint32_t>(server::q2_map_checksum(bytes));
  const std::string kept = c.cfg.keep_version(path, sum, bytes);
  if (!kept.empty()) draw_version(c, path, kept);
  c.downloaded[path] = bytes;
  c.version_wanted = false;
  return true;
}

bool map_still_lacked(Q2ClientEnd& c) {
  if (c.repo.state == ge::shooter::MapRepoState::running) return true;
  const std::string map = level_map(c);
  if (map.empty() || !c.cfg.keep_version || !lacks(c, map)) return false;
  const bool allowed = q2_download_allowed(c.cfg.allow, map);
  if (!c.sites_asked && allowed) {
    c.sites_asked = true;
    ge::shooter::MapRepoOptions o;
    if (!q2_demo(c).state.map_checksum.empty())
      o.accept = [&c](std::span<const uint8_t> bsp) { return version_right(c, bsp); };
    c.from_sites =
        map_sites_ask(c.repo, c.cfg.map_sources, map_word(map), c.cfg.http, std::move(o), c.now);
    if (c.from_sites) return true;
  }
  const std::string word = map_word(map);
  if (allowed)
    c.map_nowhere = map_nowhere_words(
        word, !c.version_wanted, !ge::shooter::read_map_repos(c.cfg.map_sources).empty(),
        word + ".bsp");
  else
    c.map_nowhere = (c.version_wanted
                         ? "the server plays another version of " + word + " than yours"
                         : "you don't have " + word) +
                    ". Set allow_download and allow_download_maps to 1 to fetch it";
  // No copy at all may still be another game's map, which the window reads from that game: said, and
  // the window ends the join if it finds none either.
  if (!c.version_wanted) {
    if (c.sites_asked && !c.cfg.map_sources.empty())
      c.http.said.push_back("None of your map sites (cl_map_sources) has " + word + ".");
    return false;
  }
  c.held_begin.clear();
  c.refused = c.map_nowhere;
  q2_client_stop(c);
  return true;
}

}  // namespace detail::q2_client

}  // namespace shooters_edge::net
