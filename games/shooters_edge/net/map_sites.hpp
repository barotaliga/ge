// THE PLAYER'S MAP SITES (`cl_map_sources`), for every game's join: asked last, for a map the
// server does not hand out and for the server's version of one the player has in another. Each
// game says how it knows a version (a map's checksum, a pack's id) in `MapRepoOptions`; the sites
// are asked at their top, by the map's name alone (genres/shooter/map_repo.hpp).
//
// The words a player reads when it ends well, and when no site has the map, are here too, so every
// game says the same and says what he can do.
//
// ge:summary The player's map sites asked for a map or the server's version of it, every game's
// ge:summary join; the words told when one has it and when none has
// ge:keywords map-sites cl_map_sources map_sites_ask map_nowhere_words map_came_words map_word
// ge:keywords map-version wanted-version refusal
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_map_version_test.cpp tests/shooters_edge_q3_map_version_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooter/map_repo.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"

namespace shooters_edge::net {

// "dm4" of "maps/dm4.bsp" ("" when the path is no map's).
inline std::string map_word(std::string_view path) {
  if (!path.starts_with("maps/") || !path.ends_with(".bsp") || path.size() < 10) return {};
  return std::string(path.substr(5, path.size() - 9));
}

// The sites in `sources` asked for the map `map` (its word), as `web` says to ask; true when the
// fetch in `f` is on its way.
inline bool map_sites_ask(ge::shooter::MapRepoFetch& f, std::string_view sources,
                          const std::string& map, const ge::classic::content::WebConfig& web,
                          ge::shooter::MapRepoOptions options, double now_s) {
  std::vector<ge::shooter::MapRepo> sites = ge::shooter::read_map_repos(sources);
  if (sites.empty() || map.empty()) return false;
  options.http.user_agent = web.user_agent;
  options.http.proxy = web.proxy;
  ge::shooter::map_repo_start(f, std::move(sites), ".", map, options, now_s);
  return f.state == ge::shooter::MapRepoState::running;
}

inline std::string map_came_words(const std::string& map, const std::string& page) {
  return "Got the server's version of " + map + " from " + page + ".";
}

// Why the join ends, or the match may differ: the server hands its `map` out to nobody and no site
// has it (`sites`: some were named). `lacked`: the player has no copy at all; `file`: what he would
// put in his folder then ("dm4.bsp"), `folder` that folder's name.
inline std::string map_nowhere_words(const std::string& map, bool lacked, bool sites,
                                     const std::string& file, const std::string& folder = "maps") {
  const std::string nowhere = sites ? ", and none of your map sites (cl_map_sources) has it" : "";
  if (lacked)
    return "you don't have " + map + ". The server does not hand it out" + nowhere +
           ". To play here, put " + file + " in your " + folder + " folder";
  return "the server plays another version of " + map +
         " than yours. It does not hand its version out" + nowhere +
         ". To play here, ask the people who run the server where its " + map + " is from";
}

}  // namespace shooters_edge::net
