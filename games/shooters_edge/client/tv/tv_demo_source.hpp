// A DEMO SOURCE for a TV node (docs/tv.md § Demo sources, M57m): recordings kept somewhere on the
// web, an Internet Archive item or a GitHub repository, offered to the node's viewers as playlists
// to browse, each recording fetched only when a viewer first picks it.
//
// THE ADDRESS (`read_demo_source`): `archive:<item>[/<path>]` or the item's page,
// `https://archive.org/details/<item>` or `.../download/<item>[/<path>]`; `github:<owner>/<repo>
// [@<ref>][/<folder>]` or the repository's page (map_repo.hpp's forms); `hub:<address>`, a hub's
// demo archive (its web address: `hub:https://hub.example.org` or `hub:203.0.113.7:28080`), where
// a community's demo master keeps what its servers send (docs/hub.md § The demo master);
// `relay:<host>:<port>`, a community relay's own recordings (engine/hub/relay_demos.hpp: its list
// of names over HTTP, newest first).
//
// THE LISTING (`source_list_start`, stepped by `source_list_step`): an item's files from its
// metadata (`https://archive.org/metadata/<item>`), a repository's from its tree, a hub's demos
// from its search (`/v1/demos?per=500&page=N`, page after page): a hub's recording is named
// `<server>/<date time> <mode> <map>.ged`, so each server is a playlist, and its key is its own
// SHA-256 (the archive's name for it, checked again when it is fetched). A file whose
// ending is a recording's (`kRecordingEndings`) is a recording. A game's own archive (a module
// row's, demo_archive.hpp) or a zip archive is opened by its directory alone, fetched as ranges of
// the file (its head, then its directory at its end), so an archive of thousands of recordings is
// listed for a few hundred KB; each entry that is a recording is a recording of the source, fetched
// later as its own range. An item with more than `small_archives` archives takes the small ones
// (under `small_bytes`) as one recording each (the demo player opens a packed recording), and lists
// the large ones.
//
// THE PLAYLISTS (`source_playlists`): one a folder (an archive's folders are folders too), titled
// by the folder's last part, described by the item's title and the folder's path; a folder of more
// than `kMostPlaylist` recordings is cut into parts. Each recording's key (what a viewer asks the
// node for) is the SHA-256 of the source's address and the recording's path, so it is the same
// every run and a shared link keeps working.
//
// THE FETCH (`source_fetch_start`, `source_fetch_step`): one recording's bytes, a whole file or
// its range of an archive, unpacked (a game archive's entry written back, a zip entry
// inflated) and checked
// against the archive's checksum.
//
// ge:summary A TV demo source: an Internet Archive item or a GitHub repository listed as playlists
// ge:keywords tv demo-source archive-org internet-archive github repository listing metadata
// ge:keywords demo-archive dzip zip range central-directory playlist browse fetch-on-demand
// ge:keywords read_demo_source
// ge:keywords hub demo-master source_read_hub relay source_read_relay
// ge:skill replay net
// ge:test tests/shooters_edge_tv_demo_source_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "net/http_fetch.hpp"
#include "replay/library_rows.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"

namespace shooters_edge::client {

struct DemoArchive;

// The endings (lower case, no dot) of the files a source offers as recordings.
inline constexpr std::array<std::string_view, 13> kRecordingEndings = {
    "dem",  "qwd",   "mvd",   "mvdz",  "qwz", "dz",  "dm2",
    "mvd2", "dm_66", "dm_67", "dm_68", "ged", "geds"};
inline constexpr size_t kMostSourceRecordings = 100000;

struct DemoSource {
  enum class Kind : uint8_t { archive, github, hub, relay };
  Kind kind = Kind::archive;
  std::string named;  // as it was spelled
  std::string item;   // archive: the item's identifier; github: owner/repo; hub: its host
  std::string path;   // archive: a file or folder of the item kept to ("": all of it)
  std::string files;  // the address files are asked under, a `/` at its end
  std::string list;   // the listing's address
  std::string page;   // an address a person opens in a browser
};

// `text` as a source; false when it is none of the forms above.
bool read_demo_source(std::string_view text, DemoSource* out);

// One recording a source offers.
struct SourceRecording {
  std::string path;   // in the source, `/` between folders; in an archive `<archive>/<entry>`
  std::string url;    // where its bytes are
  int64_t from = -1;  // the range of `url` it is (-1: the whole file)
  int64_t to = -1;
  enum class Pack : uint8_t { none, game, zip } pack = Pack::none;
  const DemoArchive* archive = nullptr;  // `game`: whose archive (demo_archive.hpp)
  uint32_t type = 0;                     // a game archive entry's kind; a zip entry's method
  uint32_t size = 0, packed = 0, middle = 0, check = 0;  // the archive's numbers for it
  uint64_t bytes = 0;                                    // its size as offered
  std::string key;                                       // what a viewer asks the node for
  bool check_sha = false;  // the key is the file's SHA-256 (a hub's): the bytes fetched held to it
  // What the source, or else the name, says of the match; null: neither says anything.
  std::shared_ptr<const ge::replay::RecordingFacts> told;
};

struct SourceOptions {
  ge::net::HttpOptions http;
  size_t small_archives = 64;           // an item with more archives takes the small ones whole
  uint64_t small_bytes = 4u << 20;      // ... under this
  uint64_t most_directory = 64u << 20;  // an archive's directory larger is passed over
};

enum class SourceState : uint8_t { idle, running, done, failed };

struct SourceListing {
  SourceState state = SourceState::idle;
  DemoSource source;
  SourceOptions options;
  std::string title;  // the item's or the repository's
  std::vector<SourceRecording> recordings;
  std::vector<std::string> said;  // a line for each thing worth telling the operator
  std::string error;
  // The work: the listing, then each archive's head and directory.
  struct Archive {
    std::string path, url;
    uint64_t bytes = 0;
    bool zip = false;
    const DemoArchive* game = nullptr;  // not a zip: the game's archive it is
  };
  std::vector<Archive> archives;
  size_t archive = 0;
  int stage = 0;
  uint32_t dir = 0, count = 0;  // a game archive's, from its head
  int page = 1;                 // a hub: the search's page asked
  ge::net::HttpFetch http;
};

void source_list_start(SourceListing& l, DemoSource source, const SourceOptions& options,
                       double now_s);
// True once it is over (`done` or `failed`).
bool source_list_step(SourceListing& l, double now_s);

// What a listing read from its answers (exposed for the tests): an item's metadata, a
// repository's tree, a zip's end of central directory and its directory.
bool source_read_metadata(SourceListing& l, std::string_view json);
bool source_read_tree(SourceListing& l, std::string_view json);
// A hub's search page read into recordings; `pages` its count of pages.
bool source_read_hub(SourceListing& l, std::string_view json, int& pages);
// A relay's list of names.
void source_read_relay(SourceListing& l, std::string_view names);
// The zip directory's place in a zip of `archive_bytes` whose last bytes are `tail`; false when
// the tail holds no end record.
bool zip_tail(std::span<const uint8_t> tail, uint64_t archive_bytes, uint64_t& dir_at,
              uint64_t& dir_bytes, uint32_t& count);
bool zip_directory(std::span<const uint8_t> dir, uint32_t count, uint64_t archive_bytes,
                   const SourceListing::Archive& a, const std::string& named,
                   std::vector<SourceRecording>& out, std::string& error);
bool is_recording_name(std::string_view name);

// The playlists a finished listing makes (ids made unique against `taken`, which grows).
std::vector<ge::tv::NamedPlaylist> source_playlists(const SourceListing& l,
                                                    std::vector<std::string>& taken);

struct SourceFetch {
  SourceState state = SourceState::idle;
  SourceRecording recording;
  ge::net::HttpFetch http;
  int stage = 0;               // a zip entry: its local header first
  std::vector<uint8_t> bytes;  // the recording's own bytes, once `done`
  std::string error;
};

void source_fetch_start(SourceFetch& f, const SourceRecording& r, const ge::net::HttpOptions& o,
                        double now_s);
bool source_fetch_step(SourceFetch& f, double now_s);
// A recording's bytes from what came for it (`body` from `offset` in the file); false with why.
bool source_unpack(const SourceRecording& r, std::span<const uint8_t> body, int64_t offset,
                   std::vector<uint8_t>& out, std::string& error);

// THE NODE'S HOLD of its sources' recordings: every recording's key is one the node fetches on
// demand (`Node::remote`); a key a viewer asks for is read from the cache folder when an earlier
// fetch left it there, else fetched (`kSourceFetches` at once), written to the cache and put in
// the node's library; one that fails is told to the viewers as missing and said in the log.
inline constexpr size_t kSourceFetches = 4;

struct SourceHold {
  std::string cache;  // the folder fetched recordings and long playlists' entries are kept in
  ge::net::HttpOptions http;
  std::unordered_map<std::string, SourceRecording> recordings;  // by key
  std::deque<std::string> queue;
  std::vector<SourceFetch> fetches;
  int64_t fetched = 0, failed = 0;
  uint64_t bytes = 0;
  // Each source's playlists on the shelf, by the source's name: what a later listing of the same
  // source replaces in place.
  std::unordered_map<std::string, std::vector<std::string>> shelf_of;
  int64_t added = 0;  // the recordings the last `source_hold_add` made new
};

// A finished listing's playlists put on `node`'s shelf (after any already there) and its
// recordings made fetchable; a playlist longer than `kShelfInline` has its entries written to the
// cache as a file the viewers fetch by key (the hash of the entries, so a changed list is a new
// file). Listed again (a refresh), the source's playlists are replaced where they stand and a new
// one goes after the rest; a playlist the source no longer has stays, so nothing a viewer watches
// is taken away. False with why when the cache cannot be written.
bool source_hold_add(SourceHold& h, ge::tv::Node& node, const SourceListing& l,
                     std::vector<std::string>& log, std::string& error);
// The node's wanted keys taken and the fetches moved on.
void source_hold_step(SourceHold& h, ge::tv::Node& node, double now_s,
                      std::vector<std::string>& log);

}  // namespace shooters_edge::client
