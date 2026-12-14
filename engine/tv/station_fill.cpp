// What a station broadcasts and offers: recordings measured, list files read, a folder of them
// (station.hpp).
//
// ge:summary A station's list file and folder of list files read, each recording measured once
// ge:keywords tv station list-file shelf folder measure gauge library hash
// ge:skill net
// ge:test tests/tv_station_test.cpp
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <span>
#include <system_error>

#include "mod/sha256.hpp"
#include "tv/station.hpp"

namespace ge::tv {

namespace {

namespace fs = std::filesystem;

bool whole_file(const std::string& path, std::vector<uint8_t>& out) {
  out.clear();
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[1 << 14];
  for (size_t got; (got = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + got);
  std::fclose(f);
  return true;
}

std::string clock_text(int64_t ms) {
  const int64_t s = std::max<int64_t>(ms, 0) / 1000;
  char buf[32];
  std::snprintf(buf, sizeof buf, "%lld:%02lld", static_cast<long long>(s / 60),
                static_cast<long long>(s % 60));
  return buf;
}

// An entry with this hash already measured, on the air or on a shelf playlist (the air first).
const PlaylistEntry* known_entry(const Node& node, const std::string& hash) {
  auto in = [&](const Playlist& p) -> const PlaylistEntry* {
    const int at = playlist_find(p, hash);
    return at < 0 ? nullptr : &p.entries[static_cast<size_t>(at)];
  };
  if (const PlaylistEntry* e = in(node.playlist)) return e;
  for (const NamedPlaylist& n : node.shelf)
    if (const PlaylistEntry* e = in(n.list)) return e;
  return nullptr;
}

bool in_library(const Node& node, const std::string& hash) {
  return std::ranges::any_of(node.library, [&](const LibraryFile& f) { return f.sha256 == hash; });
}

std::string beside(const std::string& list_path, const std::string& file) {
  const fs::path p(file);
  if (p.is_absolute()) return file;
  return (fs::path(list_path).parent_path() / p).string();
}

// The game, map and length on `e`: copied from an entry the node already has by hash, else gauged
// off the bytes. The gauge's reason when it cannot read them.
std::optional<std::string> measure_entry(Station& s, std::span<const uint8_t> bytes,
                                         PlaylistEntry& e) {
  Gauged g;
  if (const PlaylistEntry* seen = known_entry(s.host.tv, e.sha256)) {
    g = Gauged{.game = seen->game, .map = seen->map, .length_ms = seen->length_ms};
  } else if (std::string why; !gauge_recording(s.gauge, bytes, g, why)) {
    return why;
  }
  e.length_ms = g.length_ms;
  e.map = std::move(g.map);
  e.game = std::move(g.game);
  return std::nullopt;
}

// The file put in the node's library once, so viewers can fetch it by its hash.
void add_to_library(Node& node, const PlaylistEntry& e, const std::string& path) {
  if (in_library(node, e.sha256)) return;
  node.library.push_back(LibraryFile{.sha256 = e.sha256,
                                     .name = e.name,
                                     .path = path,
                                     .bytes = e.bytes,
                                     .game = e.game,
                                     .meta = {},
                                     .listed = true});
}

// One line's recording as an entry: false (with a log line) when it is left out.
bool line_entry(Station& s, const std::string& list_path, const PlaylistLine& line,
                PlaylistEntry& e) {
  const std::string path = beside(list_path, line.file);
  const std::string where = list_path + ", line " + std::to_string(line.line) + ": ";
  std::vector<uint8_t> bytes;
  const bool opened = whole_file(path, bytes) && !bytes.empty();
  if (!opened) {
    s.log.push_back(where + line.file + " did not open; left out");
    return false;
  }
  e.title = line.title;
  e.name = fs::path(path).filename().string();
  e.sha256 = mod::sha256_hex(bytes.data(), bytes.size());
  e.bytes = bytes.size();
  if (std::optional<std::string> why = measure_entry(s, bytes, e)) {
    s.log.push_back(where + e.name + " cannot be played, left out: " + *why);
    return false;
  }
  add_to_library(s.host.tv, e, path);
  return true;
}

}  // namespace

namespace {

// The list file's lines, its head taken into `into` first when asked.
std::optional<std::vector<PlaylistLine>> list_lines(const std::string& path, bool head,
                                                    NamedPlaylist& into, std::string& why) {
  std::vector<uint8_t> raw;
  if (!whole_file(path, raw)) {
    why = path + " did not open; name a text file of recordings, one a line";
    return std::nullopt;
  }
  std::string text(raw.begin(), raw.end());
  if (head) text = playlist_head(text, into.title, into.description);
  std::vector<PlaylistLine> lines;
  if (playlist_parse(text, lines, why)) return lines;
  why = path + ": " + why;
  return std::nullopt;
}

std::string entry_line(size_t number, const PlaylistEntry& e) {
  return std::to_string(number) + ". " + playlist_title(e) + " (" + e.game + ", " + e.map + ", " +
         clock_text(e.length_ms) + ")";
}

std::vector<std::string> list_files_in(const std::string& dir, std::error_code& ec) {
  std::vector<std::string> found;
  fs::directory_iterator it(dir, ec);
  for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
    const fs::directory_entry& d = *it;
    if (d.path().extension() == ".txt" && d.is_regular_file()) found.push_back(d.path().string());
  }
  std::ranges::sort(found);
  return found;
}

// Why the file at `name` cannot join the shelf as it stands, or nothing; its id in `id`.
std::optional<std::string> shelf_refusal(const std::vector<NamedPlaylist>& shelf,
                                         const std::string& name, std::string& id) {
  if (shelf.size() >= kMostShelf)
    return "the node keeps at most " + std::to_string(kMostShelf) + " playlists";
  id = playlist_id(name);
  if (id.empty() || shelf_find(shelf, id) >= 0)
    return std::string("its name gives no id of its own; rename it");
  return std::nullopt;
}

}  // namespace

bool Station::read_list(const std::string& path, bool head, NamedPlaylist& into, std::string& why) {
  Station& s = *this;
  const std::optional<std::vector<PlaylistLine>> lines = list_lines(path, head, into, why);
  if (!lines) return false;
  std::vector<PlaylistEntry>& kept = into.list.entries;
  kept.clear();
  for (const PlaylistLine& line : *lines) {
    PlaylistEntry e;
    if (!line_entry(s, path, line, e)) continue;
    s.log.push_back(entry_line(kept.size() + 1, e));
    kept.push_back(std::move(e));
  }
  if (kept.empty()) why = path + " names no recording that plays";
  return !kept.empty();
}

std::optional<std::string> Station::read_shelf(const std::string& dir) {
  Station& s = *this;
  std::error_code ec;
  const std::vector<std::string> files = list_files_in(dir, ec);
  if (ec) return dir + " did not open: " + ec.message() + "; name a folder of playlist files";
  std::vector<NamedPlaylist>& shelf = s.host.tv.shelf;
  shelf.clear();
  for (const std::string& file : files) {
    const std::string name = fs::path(file).filename().string();
    NamedPlaylist p;
    if (std::optional<std::string> no = shelf_refusal(shelf, name, p.id)) {
      s.log.push_back(name + " left out: " + *no);
      continue;
    }
    s.log.push_back("playlist " + p.id + ":");
    std::string bad;
    if (s.read_list(file, true, p, bad)) {
      if (p.title.empty()) p.title = p.id;
      shelf.push_back(std::move(p));
    } else {
      s.log.push_back(bad + "; left out");
    }
  }
  if (!shelf.empty()) return std::nullopt;
  return dir +
         " holds no playlist that plays; write a .txt with title:, description:, then a "
         "recording a line";
}

}  // namespace ge::tv
