// THE NODE SIDE OF WEB RECORDINGS (docs/tv.md § Recordings from the web): turning an index into
// browsable playlists, and getting a recording to viewers the first time one of them asks.
//
//   - `playlists_from_index` sorts recordings into one playlist per directory (directories and
//     files in name order), splits a directory that exceeds the playlist size limit, and gives
//     every piece an id not yet used on the node. `WebStore::add_index` places them in the node's
//     menu, replaces those whose contents changed and leaves the others alone; nothing is ever
//     removed. A big playlist's item table is saved in the cache under the hash of its bytes, so
//     different contents always get a different file.
//   - No recording is local at first; each id is registered with the node as remote.
//     `WebStore::serve` handles requests: cache hits are registered at once, misses are downloaded
//     (up to four in parallel) into the cache, and ids that cannot be had are reported as such.
//
// ge:summary Node side of web recordings: an index turned into menu playlists, downloads into a
// ge:summary cache on a viewer's first request
// ge:keywords tv web-recordings menu playlists cache download remote request missing library
// ge:keywords add_index serve playlists_from_index
// ge:skill net
// ge:test tests/tv_web_store_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "net/http_fetch.hpp"
#include "tv/node.hpp"
#include "tv/web_download.hpp"
#include "tv/web_index.hpp"

namespace ge::tv {

// One line of news for whoever runs the node.
using Say = std::function<void(const std::string& line)>;

// Builds playlists from an index; ids in `taken` are avoided, and every new id is appended there.
std::vector<NamedPlaylist> playlists_from_index(const WebIndex& l, std::vector<std::string>& taken);

// What the downloads came to so far.
struct StoreTally {
  size_t kept{0}, lost{0};
  uint64_t kept_bytes{0};
};

using IdList = std::vector<std::string>;

struct WebStore {
  static constexpr size_t kAtOnce = 4;  // the most downloads under way together

  RecordingKinds kinds;
  std::string cache;  // where downloaded files are kept
  net::HttpOptions http;
  std::map<std::string, WebRecording, std::less<>> known;  // each recording found, by its id
  std::map<std::string, IdList, std::less<>> owns;         // the playlist ids each address made
  IdList queue;                                            // ids waiting for a download slot
  std::vector<std::unique_ptr<WebDownload>> running;
  size_t added{0};  // ids new in the last `add_index`
  StoreTally tally;

  // Puts an index's playlists on `node`'s shelf; false, with `error`, when the cache folder cannot
  // be made or a big playlist's table cannot be written.
  bool add_index(Node& node, const WebIndex& l, const Say& say, std::string& error);
  // Once a frame: answers what viewers asked for and moves the downloads along.
  void serve(Node& node, double now_s, const Say& say);
};

}  // namespace ge::tv
