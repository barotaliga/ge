// INDEXING A WEB ADDRESS (docs/tv.md § Recordings from the web): which recordings live there,
// discovered through HTTP in small steps so that a node's frame is never blocked.
//
//   - Step one asks the address's own index: an archive item's file table, a git tree, or a
//     hub's paged demo feed (`WebIndex::begin`, `WebIndex::step`).
//   - Step two looks inside each bundle using byte spans only: a zip through its trailer and
//     member table, a game-specific bundle through its leading bytes and member table. Every
//     member named like a recording yields a `WebRecording` to download later by span. When an
//     address holds very many bundles the small ones are skipped: those the game's player runs
//     directly are kept as single recordings, small zips are dropped.
//   - Servers that ignore spans send the full file; the wanted part is sliced out of it. A
//     bundle that fails to read is noted in `log` and skipped; indexing continues.
//
// The parsers (`parse_archive_item`, `parse_git_tree`, `parse_hub_page`, and in web_spans.hpp
// `locate_zip_end`, `parse_zip_members`) take bytes and need no network, so tests call them
// directly.
//
// ge:summary Indexing a web address in small steps: file table, git tree or hub feed, then zip
// ge:summary and game bundles read by byte span into recordings
// ge:keywords tv web-recordings index span zip-trailer member-table git-tree hub-feed bundle
// ge:skill net
// ge:test tests/tv_web_index_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/http_fetch.hpp"
#include "tv/web_source.hpp"

namespace ge::tv {

inline constexpr size_t kIndexMost = 100000;  // cap on recordings per index

struct IndexOptions {
  net::HttpOptions http;
  size_t crowd = 64;                          // bundle count above which small ones are skipped
  uint64_t small = uint64_t{4} << 20;         // the size below which a bundle counts as small
  uint64_t largest_dir = uint64_t{64} << 20;  // member tables above this are not read
};

// A bundle waiting to be looked into.
struct IndexedBundle {
  std::string path, url;
  uint64_t bytes{0};
  bool zip{false};
  int kind{-1};  // bundle format index for game bundles
};

// How far the address's own listing has got: the hub's pages, and whether it was cut short.
struct IndexFeed {
  int at{1}, of{1};
  bool cut_short{false};    // the git tree came back incomplete
  bool capped_said{false};  // the recording cap has been noted once
};

// Where the look into the bundles stands.
struct IndexWalk {
  int step{0};  // 0 the listing, 1 a bundle's tail or lead bytes, 2 its member table
  size_t bundle{0};
  int64_t range_start{0};
  uint64_t table_at{0};
  uint32_t table_count{0};
};

struct WebIndex {
  WebSource source;
  std::vector<WebRecording> recordings;
  std::vector<IndexedBundle> bundles;
  std::vector<std::string> log;  // notes for whoever runs the node, oldest first
  std::string title;
  std::string error;
  bool done{false};  // ended with no error
  bool running{false};
  IndexFeed feed;
  IndexWalk walk;
  IndexOptions options;
  net::HttpFetch http;

  // Starts indexing `from`, dropping whatever this index held before.
  void begin(const WebSource& from, const IndexOptions& with, double now_s);
  // Moves the indexing on; true once it has ended, well or not (`error` says which).
  bool step(const RecordingKinds& kinds, double now_s);
};

// Starts on the bundles from `walk.bundle`; true when there are none left.
bool index_open_bundles(WebIndex& l, const RecordingKinds& kinds, double now_s);
// Classifies one indexed file as a bundle, a recording, or neither.
void index_add_file(WebIndex& l, const RecordingKinds& kinds, std::string_view path, uint64_t size);
// Applies the small-bundle rule and prepares `bundles` for reading.
void index_order_bundles(WebIndex& l, const RecordingKinds& kinds);

bool parse_archive_item(WebIndex& l, const RecordingKinds& kinds, std::string_view json,
                        std::string& why);
bool parse_git_tree(WebIndex& l, const RecordingKinds& kinds, std::string_view json,
                    std::string& why);
// Parses one page of a hub feed and records its page count.
bool parse_hub_page(WebIndex& l, std::string_view json, std::string& why);

}  // namespace ge::tv
