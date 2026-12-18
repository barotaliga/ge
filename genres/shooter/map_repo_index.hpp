// A MAP REPOSITORY'S INDEX: the maps a repository offers, listed in one text file beside them
// (`<folder>/maps/index.txt`, `kMapRepoIndex`), so a server can list maps it has not fetched yet
// (its map list, `listmaps`, a vote's choices) and fetch one only when it is asked for.
//
// THE FILE: one map a line, its plain name first (`dm6`, no folder, no ending); anything after
// the name on the line (a title, a size) is passed over; `#` starts a note to the line's end;
// blank lines are passed over. A name that may not be asked (map_repo_name_ok) is passed over and
// counted. At most `kMapRepoIndexMost` names a repository, at most 1 MB of text.
//
// THE FETCH (`MapRepoIndex`): each repository's index asked in the order named, stepped a frame at
// a time like a map's fetch, never blocking. A repository without one (or out of reach) adds
// nothing and a line to `said`; the names of all of them are kept together, lower case, sorted,
// each once.
//
// ge:summary A map repository's index file: the maps it offers, read and fetched for a map list
// ge:keywords map-repo map-repository index maps-index listmaps map-list map_repo_index
// ge:skill shooter net
// ge:test tests/shooter_map_repo_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "net/http_fetch.hpp"
#include "shooter/map_repo.hpp"

namespace ge::shooter {

inline constexpr std::string_view kMapRepoIndex = "maps/index.txt";
inline constexpr size_t kMapRepoIndexMost = 20000;

// `text` read as an index: its names, lower case, in its order, each once; `*passed`, when given,
// counts the lines whose name may not be asked.
std::vector<std::string> read_map_repo_index(std::string_view text, size_t* passed = nullptr);

struct MapRepoIndex {
  MapRepoState state = MapRepoState::idle;
  std::vector<MapRepo> repos;
  std::string folder;  // as MapRepoHost::folder (`.`: the repository's top)
  ge::net::HttpOptions http;
  size_t repo = 0;
  ge::net::HttpFetch one;
  std::vector<std::string> names;  // `done`: every repository's maps, sorted, each once
  std::vector<std::string> said;   // a line a repository that gave none, and why
};

// Starts asking `repos` for their indexes under `folder` at `now_s`; no repository: done at once,
// with no names.
void map_repo_index_start(MapRepoIndex& x, std::vector<MapRepo> repos, std::string folder,
                          const ge::net::HttpOptions& http, double now_s);
// Moves it on; true once it is `done` (an index that fails only adds a line to `said`).
bool map_repo_index_step(MapRepoIndex& x, double now_s);

}  // namespace ge::shooter
