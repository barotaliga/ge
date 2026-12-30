// THE HUB'S MAPS FROM THE WEB (engine/hub's map-backend seam, docs/hub.md): a demo, a live match or
// a join on a map the packs beside the viewer lack has the map fetched from the game's web map
// sources (`hub_map_backends_<game>`, read as map repositories: shooter/map_repo.hpp) into the
// hub's folder for that game (`<viewer>/fetched-<game>`), which the hub mounts over the packs.
//
// - THE SOURCES: each game's setting's words, map repositories asked in order, each at its top
//   (`.`), so a flat mirror (`https://maps.quakeworld.nu/all/aerowalk.bsp`) and a repository laid
//   out by `maps/` both serve. hub.cfg names one for each game by default.
// - ONE FETCH A MAP: asked again while it runs, the same fetch answers; a map that failed is not
//   asked again for `retry_s` seconds (a page refreshing would ask every second).
// - A VERSION of a map (`dm4-v9c6fe4bf`, classic/content/map_version_name.hpp), which a page asks
//   for when a server refuses the hub's own: only a copy of that checksum is taken, kept under that
//   name beside the hub's.
// - WHAT IS KEPT is checked first: the map's own name only (map_repo's rule), at most `most_bytes`,
//   and a map that is a map: a `.bsp` must start with a BSP header (version 29, BSP2, 2PSB or
//   IBSP), a pack must be this map's (map_repo checks it). Anything else fails with the reason.
//
//   MapFetcher f;  map_fetch_add(f, game, text, cache_dir, error)   once a game
//   map_fetch_want(f, game, map, now_us)   the page's ask   map_fetch_step(f, now_us)   every turn
//
// ge:summary The hub's maps fetched from each game's web map sources into its fetched folder
// ge:keywords hub map-backends hub_map_backends map-repo fetch flat-mirror maps-quakeworld
// ge:keywords map_wanted map_step fetched bsp-header
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_map_fetch_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hub/spec.hpp"
#include "shooter/map_repo.hpp"

namespace shooters_edge::hub {

struct MapFetchGame {
  std::vector<ge::shooter::MapRepo> repos;
  std::string dir;  // the fetched folder: maps/<map>.<ending> under it
};

struct MapFetchOne {
  ge::shooter::MapRepoFetch fetch;
  ge::hub::MapWant state = ge::hub::MapWant::fetching;
  std::string reason;
  int64_t ended_us = 0;
};

struct MapFetcher {
  std::map<std::string, MapFetchGame> games;
  std::map<std::string, std::unique_ptr<MapFetchOne>> maps;  // by "<game>/<map>"
  ge::shooter::MapRepoOptions options;
  int64_t retry_s = 60;
  int64_t now_us = 0;  // the hub loop's clock at the last step (the page's ask reads it)
  MapFetcher();
};

// A game's sources (the setting's text) and its folder; false with the reason when none reads.
bool map_fetch_add(MapFetcher& f, std::string_view game, std::string_view text,
                   const std::string& dir, std::string& error);
ge::hub::MapWanted map_fetch_want(MapFetcher& f, std::string_view game, std::string_view map,
                                  int64_t now_us);
void map_fetch_step(MapFetcher& f, int64_t now_us);
// Whether `bytes` start like a map of one of the classic families.
bool looks_like_bsp(std::span<const uint8_t> bytes);

}  // namespace shooters_edge::hub
