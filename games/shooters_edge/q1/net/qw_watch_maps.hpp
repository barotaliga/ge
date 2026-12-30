// THE WATCHER'S MAPS (qw_watch_tv.hpp): most servers ask everyone who joins, spectators too, for
// the checksum of his copy of the map and drop whoever sends another, so a watcher has to hold the
// map itself. A map is looked for in each folder in turn, as a pack folder lies (`maps/<map>.bsp`,
// `maps/<map>.pak` or `.pk3`, any `.pak` or `.pk3` in it) and in its `<gamedir>`, `qw` and `id1`,
// read afresh at every join: a map put there meanwhile is found.
//
// SEVERAL VERSIONS of a map go round, and a server takes one. A copy whose checksum the server
// refused is passed over from then on, so the next folder's is tried, then the web's, then the
// server's own. A copy the watcher fetched and got in with is kept for its next joins.
//
//   maps.folders = {...};   watch_map_file(maps, gamedir, "maps/dm3.bsp")   (empty: none is left)
//
// ge:summary The maps a watcher answers a server's map check with: folders, packs, versions refused
// ge:keywords watch-maps map-check checksum map-version refused folders setv watcher map_file
// ge:skill net vfs
// ge:test tests/shooters_edge_qw_watch_maps_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace shooters_edge::net {

struct WatchMaps {
  std::vector<std::string> folders;
  std::vector<uint32_t> refused;                     // the checksums the server would not take
  std::map<std::string, std::vector<uint8_t>> kept;  // fetched and taken, by path
};

// The map at `path` ("maps/dm3.bsp") as the first folder that has a version not refused holds it;
// empty for any other path and when none is left.
std::vector<uint8_t> watch_map_file(const WatchMaps& m, const std::string& gamedir,
                                    const std::string& path);
// A copy the server took, kept (the newest few; a map is megabytes).
void watch_map_keep(WatchMaps& m, const std::string& path, const std::vector<uint8_t>& bytes);

}  // namespace shooters_edge::net
