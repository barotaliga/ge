// Node side of web recordings (web_store.hpp): indexes into menu playlists, downloads into a cache.
//
// ge:summary Node side of web recordings: menu playlists from an index, cached downloads
// ge:keywords tv web-recordings menu cache download remote
// ge:skill net
// ge:test tests/tv_web_store_test.cpp
#include "tv/web_store.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <utility>

#include "console/cvar.hpp"
#include "mod/sha256.hpp"

namespace ge::tv {

namespace fs = std::filesystem;

namespace {

// A path's folder and its file's name, parted at the last slash; with no slash the folder is "".
std::pair<std::string, std::string> folder_and_name(std::string_view path) {
  const size_t slash = path.rfind('/');
  const size_t name_from = slash == std::string_view::npos ? 0 : slash + 1;
  const size_t folder_ends = name_from == 0 ? 0 : slash;
  return {std::string(path.substr(0, folder_ends)), std::string(path.substr(name_from))};
}

bool contains(const std::vector<std::string>& list, std::string_view s) {
  return std::ranges::find(list, s) != list.end();
}

std::string unused_id(const std::string& wanted, std::vector<std::string>& taken) {
  int suffix = 1;
  std::string id = wanted;
  while (contains(taken, id)) id = wanted + "-" + std::to_string(++suffix);
  taken.push_back(id);
  return id;
}

// Saves `bytes` beside `target` first, then swaps the finished file into place.
bool save_then_swap(const fs::path& target, std::span<const uint8_t> bytes) {
  const fs::path temp = target.string() + ".part";
  std::FILE* out = std::fopen(temp.string().c_str(), "wb");
  if (out == nullptr) return false;
  const size_t wrote = std::fwrite(bytes.data(), 1, bytes.size(), out);
  const bool closed = std::fclose(out) == 0;
  std::error_code ec;
  if (wrote != bytes.size() || !closed) {
    fs::remove(temp, ec);
    return false;
  }
  fs::rename(temp, target, ec);
  return !ec;
}

PlaylistEntry entry_for(const WebRecording& r) {
  PlaylistEntry e;
  e.bytes = r.bytes;
  e.name = folder_and_name(r.path).second;
  e.sha256 = r.key;
  return e;
}

// One piece of a directory: `piece` counts from 1 out of `pieces`.
NamedPlaylist directory_piece(const WebIndex& l, const std::string& dir,
                              std::span<const WebRecording* const> rows, int piece, int pieces) {
  NamedPlaylist p;
  p.description = dir.empty() ? l.title : l.title + ": " + dir;
  p.title = dir.empty() ? l.title : folder_and_name(dir).second;
  if (pieces > 1) {
    p.title += " (" + std::to_string(piece) + " of " + std::to_string(pieces) + ")";
  }
  std::ranges::transform(rows, std::back_inserter(p.list.entries),
                         [](const WebRecording* r) { return entry_for(*r); });
  return p;
}

fs::path cache_file(const WebStore& h, const std::string& name) { return fs::path(h.cache) / name; }

// Writes a big playlist's table into the cache, named by the hash of its bytes; the library row
// that serves it, or nothing with `error` set.
std::optional<LibraryFile> table_file(const WebStore& h, const NamedPlaylist& p,
                                      std::string& error) {
  const std::vector<uint8_t> table = playlist_entries_bytes(p.list);
  LibraryFile f;
  f.listed = false;
  f.bytes = table.size();
  f.sha256 = mod::sha256_hex(table.data(), table.size());
  f.name = p.id + ".list";
  f.path = cache_file(h, f.sha256 + ".list").string();
  if (save_then_swap(f.path, table)) return f;
  error = "the playlist " + p.id + " cannot be written to " + f.path;
  return std::nullopt;
}

bool attach_table(const WebStore& h, Node& node, NamedPlaylist& p, std::string& error) {
  std::optional<LibraryFile> row = table_file(h, p, error);
  if (!row) return false;
  p.entries_key = row->sha256;
  std::erase_if(node.library, [&](const LibraryFile& f) { return f.sha256 == p.entries_key; });
  node.library.push_back(std::move(*row));
  return true;
}

bool cache_ready(const std::string& dir, std::string& error) {
  std::error_code ec;
  fs::create_directories(dir, ec);
  if (!ec && fs::is_directory(dir, ec)) return true;
  error = "the cache folder " + dir + " cannot be made; give a folder that can be written";
  return false;
}

// Menu ids that belong to other addresses (or to nobody), which this index must not reuse.
std::vector<std::string> foreign_ids(const Node& node, const std::vector<std::string>& mine) {
  std::vector<std::string> out;
  for (const NamedPlaylist& p : node.shelf) {
    if (!contains(mine, p.id)) out.push_back(p.id);
  }
  return out;
}

size_t note_recordings(WebStore& h, Node& node, const WebIndex& l) {
  const size_t before = h.known.size();
  for (const WebRecording& r : l.recordings) {
    h.known.try_emplace(r.key, r);
    node.remote.insert(r.key);
  }
  return h.known.size() - before;
}

enum class Placing : uint8_t { unchanged, replace, append, no_room };

Placing placing_of(const Node& node, const NamedPlaylist& p, int at) {
  if (at < 0) return node.shelf.size() < kMostShelf ? Placing::append : Placing::no_room;
  const NamedPlaylist& old = node.shelf[static_cast<size_t>(at)];
  const bool same = old.list.entries.size() == p.list.entries.size() &&
                    playlist_entries_bytes(old.list) == playlist_entries_bytes(p.list);
  return same ? Placing::unchanged : Placing::replace;
}

std::string count_words(size_t n) {
  return std::to_string(n) + (n == 1 ? " recording" : " recordings");
}

bool download_pending(const WebStore& h, const std::string& id) {
  const bool running =
      std::ranges::any_of(h.running, [&](const auto& d) { return d->rec.key == id; });
  return running || contains(h.queue, id);
}

// The library's row for a recording now in the cache: fetched by its key, never listed.
LibraryFile cached_row(const WebStore& h, const WebRecording& r, uint64_t size) {
  return LibraryFile{.sha256 = r.key,
                     .name = folder_and_name(r.path).second,
                     .path = cache_file(h, r.key).string(),
                     .bytes = size,
                     .game = {},
                     .meta = {},
                     .listed = false};
}

void take_request(WebStore& h, Node& node, const std::string& id) {
  const auto found = h.known.find(id);
  if (found == h.known.end()) {
    node.unfetched.insert(id);
    return;
  }
  const fs::path local = cache_file(h, id);
  std::error_code ec;
  if (fs::is_regular_file(local, ec)) {
    node.library.push_back(cached_row(h, found->second, found->second.bytes));
  } else if (!download_pending(h, id)) {
    h.queue.push_back(id);
  }
}

// The reason a finished download is unusable, or nothing when it is saved.
std::optional<std::string> keep_download(const WebStore& h, const WebDownload& d) {
  if (!d.done) return d.error;
  if (!save_then_swap(cache_file(h, d.rec.key), d.bytes)) return "the cache cannot be written";
  return std::nullopt;
}

void finish_download(WebStore& h, Node& node, const WebDownload& d, const Say& say) {
  const WebRecording& r = d.rec;
  if (const std::optional<std::string> trouble = keep_download(h, d)) {
    ++h.tally.lost;
    node.unfetched.insert(r.key);
    say(r.path + " did not come: " + *trouble);
    return;
  }
  const uint64_t size = d.bytes.size();
  node.library.push_back(cached_row(h, r, size));
  h.tally.kept_bytes += size;
  ++h.tally.kept;
  say("fetched " + r.path + " (" + std::to_string(size / 1024) + " KiB)");
}

using Rows = std::vector<const WebRecording*>;

// Recordings by directory, each directory's rows in path order.
std::map<std::string, Rows> by_directory(const WebIndex& l) {
  std::map<std::string, Rows> out;
  for (const WebRecording& r : l.recordings) out[folder_and_name(r.path).first].push_back(&r);
  for (auto& entry : out) {
    std::ranges::sort(entry.second, std::less<>{}, [](const WebRecording* r) { return r->path; });
  }
  return out;
}

// Rows cut into runs of at most one playlist's size.
std::vector<std::span<const WebRecording* const>> slices_of(const Rows& rows) {
  std::vector<std::span<const WebRecording* const>> out;
  for (size_t start = 0; start < rows.size(); start += kMostPlaylist) {
    out.push_back(std::span(rows).subspan(start, std::min(kMostPlaylist, rows.size() - start)));
  }
  return out;
}

Say or_silent(const Say& say) {
  return say ? say : Say([](const std::string&) {});
}

}  // namespace

std::vector<NamedPlaylist> playlists_from_index(const WebIndex& l,
                                                std::vector<std::string>& taken) {
  std::vector<NamedPlaylist> made;
  const std::string prefix = console::lower(l.source.item) + "-";
  for (const auto& [dir, rows] : by_directory(l)) {
    const std::string stem = playlist_id(prefix + (dir.empty() ? std::string("all") : dir) + ".x");
    const std::vector<std::span<const WebRecording* const>> slices = slices_of(rows);
    const int pieces = static_cast<int>(slices.size());
    for (int piece = 1; piece <= pieces; ++piece) {
      if (made.size() == kMostShelf) return made;
      NamedPlaylist p =
          directory_piece(l, dir, slices[static_cast<size_t>(piece - 1)], piece, pieces);
      p.id = unused_id(pieces == 1 ? stem : stem + "-" + std::to_string(piece), taken);
      made.push_back(std::move(p));
    }
  }
  return made;
}

namespace {

// The line said for a playlist put on the shelf.
std::string shelved_line(const NamedPlaylist& p, const std::string& from, bool renewed) {
  std::string line = "playlist " + p.id + ": " + p.title + ", " + count_words(p.count);
  line += " from " + from;
  return renewed ? line + " (renewed)" : line;
}

// Puts one playlist on the node's shelf as `how` says; false only when its table cannot be saved.
bool shelve(WebStore& h, Node& node, NamedPlaylist& p, int at, Placing how, const std::string& from,
            const Say& say, std::string& error) {
  if (how == Placing::unchanged) return true;
  if (how == Placing::no_room) {
    say("playlist " + p.id + " left out: the node keeps at most " + std::to_string(kMostShelf) +
        " playlists");
    return true;
  }
  const bool big = p.list.entries.size() > kShelfInline;
  if (big && !attach_table(h, node, p, error)) return false;
  p.count = p.list.entries.size();
  say(shelved_line(p, from, how == Placing::replace));
  if (how == Placing::replace) {
    node.shelf[static_cast<size_t>(at)] = std::move(p);
  } else {
    h.owns[from].push_back(p.id);
    node.shelf.push_back(std::move(p));
  }
  return true;
}

}  // namespace

bool WebStore::add_index(Node& node, const WebIndex& l, const Say& said, std::string& error) {
  WebStore& h = *this;
  if (!cache_ready(h.cache, error)) return false;
  const Say say = or_silent(said);
  const std::string& from = l.source.name;
  std::vector<std::string> taken = foreign_ids(node, h.owns[from]);
  std::vector<NamedPlaylist> lists = playlists_from_index(l, taken);
  h.added = note_recordings(h, node, l);
  for (NamedPlaylist& p : lists) {
    const int at = shelf_find(node.shelf, p.id);
    if (!shelve(h, node, p, at, placing_of(node, p, at), from, say, error)) return false;
  }
  return true;
}

void WebStore::serve(Node& node, double now_s, const Say& said) {
  WebStore& h = *this;
  const Say say = or_silent(said);
  for (const std::string& id : std::exchange(node.wanted, {})) take_request(h, node, id);
  size_t started = 0;
  while (h.running.size() < WebStore::kAtOnce && started < h.queue.size()) {
    auto d = std::make_unique<WebDownload>();
    d->begin(h.known[h.queue[started++]], h.http, now_s);
    h.running.push_back(std::move(d));
  }
  h.queue.erase(h.queue.begin(), h.queue.begin() + static_cast<std::ptrdiff_t>(started));
  std::erase_if(h.running, [&](const std::unique_ptr<WebDownload>& d) {
    if (!d->step(h.kinds, now_s)) return false;
    finish_download(h, node, *d, say);
    return true;
  });
}

}  // namespace ge::tv
