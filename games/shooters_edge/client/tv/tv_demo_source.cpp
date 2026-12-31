// A demo source for a TV node: the address, the listing, the archives read by their directory,
// the playlists, one recording fetched (tv_demo_source.hpp).
//
// ge:summary A TV demo source: an Internet Archive item or a GitHub repository listed as playlists
// ge:keywords tv demo-source archive-org github listing dzip zip range fetch demo-archive
// ge:skill replay net
// ge:test tests/shooters_edge_tv_demo_source_test.cpp
#include "shooters_edge/client/tv/tv_demo_source.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <map>
#include <system_error>
#include <utility>

#include "core/json_read.hpp"
#include "mod/sha256.hpp"
#include "shooter/map_repo.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "shooters_edge/classic/content/recording_name.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "vfs/zip.hpp"

namespace shooters_edge::client {

namespace gn = ge::net;
namespace tv = ge::tv;

namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool starts(std::string_view s, std::string_view head) { return s.substr(0, head.size()) == head; }

std::string ending(std::string_view name) {
  const size_t slash = name.find_last_of('/');
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash)) return {};
  return lower(name.substr(dot + 1));
}

uint32_t u32(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}
uint16_t u16(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint16_t>(b[at] | b[at + 1] << 8);
}

// A path's parts escaped for a URL, the slashes kept.
std::string escaped_path(std::string_view path) { return gn::url_escape(path); }

std::string key_of(const std::string& named, const std::string& path) {
  const std::string text = named + "\n" + path;
  return ge::mod::sha256_hex(text.data(), text.size());
}

void add_recording(SourceListing& l, SourceRecording r) {
  if (l.recordings.size() >= kMostSourceRecordings) {
    if (l.recordings.size() == kMostSourceRecordings)
      l.said.push_back(l.source.named + ": more than " + std::to_string(kMostSourceRecordings) +
                       " recordings; the rest passed over");
    return;
  }
  if (r.key.empty()) r.key = key_of(l.source.named, r.path);
  if (r.told == nullptr) {
    ge::replay::RecordingFacts f;
    if (ge::classic::facts_from_name(r.path.substr(r.path.find_last_of('/') + 1), f))
      r.told = std::make_shared<const ge::replay::RecordingFacts>(std::move(f));
  }
  l.recordings.push_back(std::move(r));
}

void ask(SourceListing& l, const std::string& url, int64_t from, int64_t to, double now_s) {
  gn::HttpOptions o = l.options.http;
  o.from = from;
  o.to = to;
  // A range's answer is held near its size (a server that sends the whole file instead is cut
  // off rather than read whole).
  if (to >= 0)
    o.most_bytes = std::max<size_t>(static_cast<size_t>(to - std::max<int64_t>(from, 0) + 1),
                                    size_t{64} << 20);
  gn::http_start(l.http, url, o, now_s);
}

void fail(SourceListing& l, std::string why) {
  l.error = std::move(why);
  l.state = SourceState::failed;
}

// The piece of a ranged answer from `from` on (a server that sent the whole file: cut from it).
std::span<const uint8_t> piece(const gn::HttpFetch& h, int64_t from, size_t n) {
  std::span<const uint8_t> b = h.body;
  const int64_t skip = from - h.offset;
  if (skip < 0 || static_cast<uint64_t>(skip) > b.size()) return {};
  b = b.subspan(static_cast<size_t>(skip));
  return b.first(std::min(n, b.size()));
}

// The next archive's head asked for, or the listing done.
void next_archive(SourceListing& l, double now_s) {
  while (l.archive < l.archives.size()) {
    const SourceListing::Archive& a = l.archives[l.archive];
    l.stage = 1;
    if (a.zip) {
      const uint64_t tail = std::min<uint64_t>(a.bytes, 65557);
      ask(l, a.url, static_cast<int64_t>(a.bytes - tail), static_cast<int64_t>(a.bytes) - 1, now_s);
    } else {
      ask(l, a.url, 0, static_cast<int64_t>(a.game->head_bytes) - 1, now_s);
    }
    return;
  }
  l.state = SourceState::done;
}

void archive_failed(SourceListing& l, const std::string& why, double now_s) {
  l.said.push_back(l.source.named + ": " + l.archives[l.archive].path + " is passed over: " + why);
  l.archive++;
  next_archive(l, now_s);
}

void game_recordings(SourceListing& l, const std::vector<ArchiveEntry>& entries) {
  const SourceListing::Archive& a = l.archives[l.archive];
  for (const ArchiveEntry& e : entries) {
    if (!e.file || !is_recording_name(e.name)) continue;
    SourceRecording r;
    r.path = a.path + "/" + e.name;
    r.url = a.url;
    r.from = e.data;
    r.to = static_cast<int64_t>(e.data) + e.packed - 1;
    r.pack = SourceRecording::Pack::game;
    r.archive = a.game;
    r.type = e.kind;
    r.size = e.size;
    r.packed = e.packed;
    r.middle = e.middle;
    r.check = e.check;
    r.bytes = e.size;
    if (e.packed == 0) continue;
    add_recording(l, std::move(r));
  }
}

// An archive's answer taken: its head (stage 1) or its directory (stage 2).
void archive_answer(SourceListing& l, double now_s) {
  const SourceListing::Archive& a = l.archives[l.archive];
  if (l.http.state != gn::HttpState::done || (l.http.status != 200 && l.http.status != 206)) {
    archive_failed(l, l.http.error.empty() ? gn::http_status_text(l.http.status) : l.http.error,
                   now_s);
    return;
  }
  std::string error;
  if (!a.zip) {
    if (l.stage == 1) {
      const std::span<const uint8_t> head = piece(l.http, 0, a.game->head_bytes);
      if (!a.game->head(head, l.dir, l.count, error)) {
        archive_failed(l, error, now_s);
        return;
      }
      if (l.dir >= a.bytes || a.bytes - l.dir > l.options.most_directory) {
        archive_failed(l, "its directory is outside the file or too large", now_s);
        return;
      }
      l.stage = 2;
      ask(l, a.url, l.dir, static_cast<int64_t>(a.bytes) - 1, now_s);
      return;
    }
    std::vector<ArchiveEntry> entries;
    // The directory to the file's end: under most_directory (checked before it was asked for).
    const std::span<const uint8_t> dir = piece(l.http, l.dir, static_cast<size_t>(a.bytes - l.dir));
    if (!a.game->directory(dir, l.count, a.bytes, entries, error)) {
      archive_failed(l, error, now_s);
      return;
    }
    game_recordings(l, entries);
  } else {
    const uint64_t tail_n = std::min<uint64_t>(a.bytes, 65557);
    if (l.stage == 1) {
      uint64_t at = 0, n = 0;
      const std::span<const uint8_t> tail =
          piece(l.http, static_cast<int64_t>(a.bytes - tail_n), static_cast<size_t>(tail_n));
      if (!zip_tail(tail, a.bytes, at, n, l.count)) {
        archive_failed(l, "no zip directory at its end", now_s);
        return;
      }
      if (n > l.options.most_directory) {
        archive_failed(l, "its directory is too large", now_s);
        return;
      }
      l.dir = static_cast<uint32_t>(at);
      l.stage = 2;
      ask(l, a.url, static_cast<int64_t>(at), static_cast<int64_t>(at + n) - 1, now_s);
      return;
    }
    std::vector<SourceRecording> found;
    // The directory and the end record after it: what was fetched for it, a few pieces at most.
    const std::span<const uint8_t> dir = piece(l.http, l.dir, static_cast<size_t>(a.bytes - l.dir));
    if (!zip_directory(dir, l.count, a.bytes, a, l.source.named, found, error)) {
      archive_failed(l, error, now_s);
      return;
    }
    for (SourceRecording& r : found) add_recording(l, std::move(r));
  }
  l.archive++;
  next_archive(l, now_s);
}

// A file of the source: a recording, an archive to open, or nothing of ours.
void take_file(SourceListing& l, const std::string& path, uint64_t bytes, const std::string& url,
               std::vector<SourceListing::Archive>& archives) {
  const std::string end = ending(path);
  if (end == "zip") {
    archives.push_back({path, url, bytes, true});
    return;
  }
  if (const DemoArchive* game = demo_archive_by_ending(end); game != nullptr) {
    archives.push_back({path, url, bytes, false, game});
    return;
  }
  if (!is_recording_name(path)) return;
  SourceRecording r;
  r.path = path;
  r.url = url;
  r.bytes = bytes;
  add_recording(l, std::move(r));
}

// The archives found: the small ones of a crowd taken whole, the rest opened.
void sort_archives(SourceListing& l, std::vector<SourceListing::Archive> archives) {
  const bool crowd = archives.size() > l.options.small_archives;
  for (SourceListing::Archive& a : archives) {
    if (a.bytes == 0) continue;
    if (crowd && a.bytes < l.options.small_bytes) {
      if (a.game != nullptr) {  // a game archive the demo player opens whole
        SourceRecording r;
        r.path = a.path;
        r.url = a.url;
        r.bytes = a.bytes;
        add_recording(l, std::move(r));
      }
      continue;
    }
    l.archives.push_back(std::move(a));
  }
}

}  // namespace

bool is_recording_name(std::string_view name) {
  const std::string end = ending(name);
  return std::find(kRecordingEndings.begin(), kRecordingEndings.end(), end) !=
         kRecordingEndings.end();
}

bool read_demo_source(std::string_view text, DemoSource* out) {
  *out = DemoSource{};
  out->named = std::string(text);
  const std::string low = lower(text);
  if (starts(low, "hub:")) {  // a hub's demo archive: its web address, http when none is said
    std::string base(text.substr(4));
    while (!base.empty() && (base.back() == '/' || base.back() == ' ')) base.pop_back();
    while (!base.empty() && base.front() == ' ') base.erase(0, 1);
    if (base.find("://") == std::string::npos) base = "http://" + base;
    gn::HttpUrl u;
    if (!gn::read_http_url(base, u) || u.path != "/") return false;
    out->kind = DemoSource::Kind::hub;
    out->item = u.host;
    out->files = base + "/";
    out->list = base + "/v1/demos?per=500&scores=1&page=";
    out->page = base + "/demos";
    return true;
  }
  if (starts(low, "relay:")) {
    std::string base(text.substr(6));
    if (starts(lower(base), "http://")) base = base.substr(7);
    while (!base.empty() && (base.back() == '/' || base.back() == ' ')) base.pop_back();
    gn::HttpUrl u;
    if (!gn::read_http_url("http://" + base, u) || u.path != "/") return false;
    out->kind = DemoSource::Kind::relay;
    out->item = base;
    out->files = "http://" + base + "/demos/";
    out->list = "http://" + base + "/demo_filenames";
    out->page = "http://" + base + "/";
    return true;
  }
  std::string rest;
  for (const char* head :
       {"archive:", "https://archive.org/details/", "https://archive.org/download/",
        "http://archive.org/details/", "http://archive.org/download/"})
    if (starts(low, head)) rest = std::string(text.substr(std::string_view(head).size()));
  if (!rest.empty()) {
    while (!rest.empty() && rest.back() == '/') rest.pop_back();
    const size_t slash = rest.find('/');
    out->item = rest.substr(0, slash);
    out->path = slash == std::string::npos ? std::string() : rest.substr(slash + 1);
    if (out->item.empty()) return false;
    for (const char c : out->item)
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.'))
        return false;
    out->kind = DemoSource::Kind::archive;
    out->files = "https://archive.org/download/" + out->item + "/";
    out->list = "https://archive.org/metadata/" + out->item;
    out->page = "https://archive.org/details/" + out->item;
    return true;
  }
  if (!starts(low, "github:") && !starts(low, "https://github.com/") &&
      !starts(low, "http://github.com/"))
    return false;
  ge::shooter::MapRepo repo;
  if (!ge::shooter::read_map_repo(text, &repo) || repo.list_head.empty()) return false;
  out->kind = DemoSource::Kind::github;
  out->files = repo.files;
  out->list = repo.list_head + repo.list_tail;
  out->page = repo.page;
  const size_t at = repo.page.find("github.com/");
  std::string tail = repo.page.substr(at + 11);
  const size_t a = tail.find('/');
  const size_t b = tail.find('/', a + 1);
  out->item = tail.substr(0, b);
  return true;
}

bool source_read_metadata(SourceListing& l, std::string_view json) {
  ge::core::FlatJson flat;
  std::string why;
  if (!ge::core::read_flat(json, flat, why, true)) {
    fail(l, "the item's metadata does not read: " + why);
    return false;
  }
  if (const auto t = flat.find("metadata.title"); t != flat.end()) l.title = t->second.text;
  if (l.title.empty()) l.title = l.source.item;
  std::vector<SourceListing::Archive> archives;
  const std::string keep = lower(l.source.path);
  bool any = false;
  for (size_t i = 0;; ++i) {
    const std::string k = "files." + std::to_string(i);
    const auto name = flat.find(k + ".name");
    if (name == flat.end()) break;
    any = true;
    const std::string& path = name->second.text;
    if (!keep.empty() && lower(path) != keep && !starts(lower(path), keep + "/")) continue;
    uint64_t bytes = 0;
    if (const auto s = flat.find(k + ".size"); s != flat.end())
      bytes = std::strtoull(s->second.text.c_str(), nullptr, 10);
    take_file(l, path, bytes, l.source.files + escaped_path(path), archives);
  }
  if (!any) {
    fail(l, "the item " + l.source.item + " has no files (is its name right?)");
    return false;
  }
  sort_archives(l, std::move(archives));
  return true;
}

bool source_read_tree(SourceListing& l, std::string_view json) {
  ge::core::FlatJson flat;
  std::string why;
  if (!ge::core::read_flat(json, flat, why, true)) {
    fail(l, "the repository's listing does not read: " + why);
    return false;
  }
  if (const auto t = flat.find("truncated"); t != flat.end() && t->second.boolean)
    l.said.push_back(l.source.named + ": the repository's listing was cut short by GitHub");
  l.title = l.source.item;
  std::vector<SourceListing::Archive> archives;
  for (size_t i = 0;; ++i) {
    const std::string k = "tree." + std::to_string(i);
    const auto path = flat.find(k + ".path");
    if (path == flat.end()) break;
    const auto type = flat.find(k + ".type");
    if (type == flat.end() || type->second.text != "blob") continue;
    uint64_t bytes = 0;
    if (const auto s = flat.find(k + ".size"); s != flat.end())
      bytes = static_cast<uint64_t>(std::max(s->second.number, 0.0));
    take_file(l, path->second.text, bytes, l.source.files + escaped_path(path->second.text),
              archives);
  }
  sort_archives(l, std::move(archives));
  return true;
}

bool zip_tail(std::span<const uint8_t> tail, uint64_t archive_bytes, uint64_t& dir_at,
              uint64_t& dir_bytes, uint32_t& count) {
  if (tail.size() < 22) return false;
  for (size_t at = tail.size() - 22;; --at) {
    if (u32(tail, at) == 0x06054b50u) {
      count = u16(tail, at + 10);
      dir_bytes = u32(tail, at + 12);
      dir_at = u32(tail, at + 16);
      return dir_at + dir_bytes <= archive_bytes;
    }
    if (at == 0) return false;
  }
}

bool zip_directory(std::span<const uint8_t> dir, uint32_t count, uint64_t archive_bytes,
                   const SourceListing::Archive& a, const std::string& named,
                   std::vector<SourceRecording>& out, std::string& error) {
  size_t at = 0;
  for (uint32_t i = 0; i < count; i++) {
    if (at + 46 > dir.size() || u32(dir, at) != 0x02014b50u) {
      error = "its zip directory is damaged at entry " + std::to_string(i);
      return false;
    }
    SourceRecording r;
    r.type = u16(dir, at + 10);
    r.check = u32(dir, at + 16);
    r.packed = u32(dir, at + 20);
    r.size = u32(dir, at + 24);
    const size_t n = u16(dir, at + 28), m = u16(dir, at + 30), k = u16(dir, at + 32);
    const uint32_t local = u32(dir, at + 42);
    if (at + 46 + n > dir.size()) {
      error = "its zip directory runs past its end";
      return false;
    }
    std::string name(reinterpret_cast<const char*>(dir.data() + at + 46), n);
    std::replace(name.begin(), name.end(), '\\', '/');
    at += 46 + n + m + k;
    if (name.empty() || name.back() == '/' || !is_recording_name(name)) continue;
    if (r.packed == 0xFFFFFFFFu || local + uint64_t{30} + n + r.packed > archive_bytes) continue;
    r.path = a.path + "/" + name;
    r.url = a.url;
    r.from = local;
    r.to = std::min<int64_t>(
        static_cast<int64_t>(local) + 30 + static_cast<int64_t>(n) + r.packed + 1023,
        static_cast<int64_t>(archive_bytes) - 1);
    r.pack = SourceRecording::Pack::zip;
    r.bytes = r.size;
    r.key = key_of(named, r.path);
    out.push_back(std::move(r));
  }
  return true;
}

bool source_read_hub(SourceListing& l, std::string_view json, int& pages) {
  ge::core::FlatJson flat;
  std::string why;
  if (!ge::core::read_flat(json, flat, why, true)) {
    fail(l, "the hub's demo list does not read: " + why);
    return false;
  }
  const auto n = flat.find("pages");
  if (n == flat.end()) {
    fail(l, "the hub answered no demo list (is it a hub with --archive?)");
    return false;
  }
  pages = static_cast<int>(std::max(n->second.number, 1.0));
  l.title = l.source.item + "'s demos";
  const auto text = [&](const std::string& k) {
    const auto it = flat.find(k);
    return it == flat.end() ? std::string() : it->second.text;
  };
  const auto figure = [&](const std::string& k, double none) {
    const auto it = flat.find(k);
    return it == flat.end() ? none : it->second.number;
  };
  for (size_t i = 0;; ++i) {
    const std::string k = "demos." + std::to_string(i);
    const std::string sha = text(k + ".sha256");
    if (sha.empty()) break;
    const std::string file = text(k + ".file");
    if (text(k + ".kind") != "demo" || sha.size() != 64 || file.empty() || file[0] != '/')
      continue;  // a run (an input log) plays in no TV
    std::string server = text(k + ".server");
    if (server.empty()) server = "unnamed server";
    std::replace(server.begin(), server.end(), '/', '-');
    const auto start = flat.find(k + ".start");
    const time_t t = start == flat.end() ? 0 : static_cast<time_t>(start->second.number);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char when[32];
    std::snprintf(when, sizeof when, "%04d-%02d-%02d %02d%02d", tm.tm_year + 1900, tm.tm_mon + 1,
                  tm.tm_mday, tm.tm_hour, tm.tm_min);
    std::string name = std::string(when);
    for (const std::string& part : {text(k + ".mode"), text(k + ".map")})
      if (!part.empty()) name += " " + part;
    std::replace(name.begin(), name.end(), '/', '-');
    SourceRecording r;
    r.path = server;
    r.path += "/";
    r.path += name;
    r.path += ".ged";
    r.url = l.source.files + file.substr(1);
    const auto size = flat.find(k + ".size");
    r.bytes = size == flat.end() ? 0 : static_cast<uint64_t>(std::max(size->second.number, 0.0));
    r.key = sha;
    r.check_sha = true;
    namespace gr = ge::replay;
    gr::RecordingFacts f;
    f.map = text(k + ".map");
    f.mode = text(k + ".mode");
    f.server = text(k + ".server");
    f.game = text(k + ".plays");
    f.start_s = static_cast<int64_t>(t);
    f.duration_ms = static_cast<int64_t>(figure(k + ".duration_ms", -1));
    for (size_t n_side = 0;; n_side++) {
      const std::string at = k + ".teams." + std::to_string(n_side);
      if (flat.find(at + ".name") == flat.end()) break;
      f.teams.push_back(
          {text(at + ".name"), static_cast<int32_t>(figure(at + ".score", gr::kNoFigure))});
    }
    for (size_t n_player = 0;; n_player++) {
      const std::string at = k + ".players." + std::to_string(n_player);
      if (flat.find(at + ".name") == flat.end()) break;
      gr::RecordedPlayer p;
      p.name = text(at + ".name");
      p.team = text(at + ".team");
      p.score = static_cast<int32_t>(figure(at + ".score", gr::kNoFigure));
      f.players.push_back(std::move(p));
    }
    f.teamplay = f.teams.size() >= 2;
    r.told = std::make_shared<const gr::RecordingFacts>(std::move(f));
    add_recording(l, std::move(r));
  }
  return true;
}

void source_read_relay(SourceListing& l, std::string_view names) {
  l.title = l.source.item + "'s demos";
  while (!names.empty()) {  // a name a line; `<hash> <name>` gives its last word
    const size_t end = names.find('\n');
    std::string_view name = names.substr(0, end);
    names.remove_prefix(end == std::string_view::npos ? names.size() : end + 1);
    while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.remove_suffix(1);
    if (const size_t space = name.rfind(' '); space != std::string_view::npos)
      name.remove_prefix(space + 1);
    const std::string_view plain =
        lower(name).ends_with(".gz") ? name.substr(0, name.size() - 3) : name;
    if (name.empty() || name.front() == '.' || name.size() > 200 || !is_recording_name(plain) ||
        name.find_first_of("/\\") != std::string_view::npos)
      continue;
    SourceRecording r;
    r.path = std::string(name);
    r.url = l.source.files + escaped_path(name);
    add_recording(l, std::move(r));
  }
}

void source_list_start(SourceListing& l, DemoSource source, const SourceOptions& options,
                       double now_s) {
  l = SourceListing{};
  l.source = std::move(source);
  l.options = options;
  l.state = SourceState::running;
  l.stage = 0;
  l.page = 1;
  ask(l, l.source.kind == DemoSource::Kind::hub ? l.source.list + "1" : l.source.list, 0, -1,
      now_s);
}

bool source_list_step(SourceListing& l, double now_s) {
  if (l.state != SourceState::running) return true;
  if (!gn::http_step(l.http, now_s)) return false;
  if (l.stage == 0) {
    const bool relay = l.source.kind == DemoSource::Kind::relay;
    if (l.http.state != gn::HttpState::done || l.http.status != 200) {
      if (relay && l.page == 1) {  // some keep the list as a text file
        l.page = 2;
        ask(l, l.source.list + ".txt", 0, -1, now_s);
        return false;
      }
      fail(l, "its listing (" + l.source.list + ") did not come: " +
                  (l.http.error.empty() ? gn::http_status_text(l.http.status) : l.http.error));
      return true;
    }
    const std::string text(l.http.body.begin(), l.http.body.end());
    if (relay) {
      source_read_relay(l, text);
      l.state = SourceState::done;
      return true;
    }
    if (l.source.kind == DemoSource::Kind::hub) {  // page after page, then done
      int pages = 1;
      if (!source_read_hub(l, text, pages)) return true;
      if (l.page < pages && l.recordings.size() < kMostSourceRecordings) {
        l.page++;
        ask(l, l.source.list + std::to_string(l.page), 0, -1, now_s);
        return false;
      }
      l.state = SourceState::done;
      return true;
    }
    const bool read = l.source.kind == DemoSource::Kind::archive ? source_read_metadata(l, text)
                                                                 : source_read_tree(l, text);
    if (!read) return true;
    l.archive = 0;
    next_archive(l, now_s);
    return l.state != SourceState::running;
  }
  archive_answer(l, now_s);
  return l.state != SourceState::running;
}

std::vector<tv::NamedPlaylist> source_playlists(const SourceListing& l,
                                                std::vector<std::string>& taken) {
  // Folders in the order first met, each its recordings in name order.
  std::vector<std::string> order;
  std::map<std::string, std::vector<const SourceRecording*>> by;
  for (const SourceRecording& r : l.recordings) {
    const size_t slash = r.path.find_last_of('/');
    const std::string folder = slash == std::string::npos ? std::string() : r.path.substr(0, slash);
    auto [it, fresh] = by.try_emplace(folder);
    if (fresh) order.push_back(folder);
    it->second.push_back(&r);
  }
  std::sort(order.begin(), order.end());
  std::vector<tv::NamedPlaylist> out;
  for (const std::string& folder : order) {
    std::vector<const SourceRecording*>& rs = by[folder];
    std::sort(rs.begin(), rs.end(),
              [](const SourceRecording* a, const SourceRecording* b) { return a->path < b->path; });
    const size_t parts = (rs.size() + ge::tv::kMostPlaylist - 1) / ge::tv::kMostPlaylist;
    for (size_t part = 0; part < parts; part++) {
      if (out.size() >= ge::tv::kMostShelf) return out;
      tv::NamedPlaylist p;
      const size_t slash = folder.find_last_of('/');
      const std::string last = slash == std::string::npos ? folder : folder.substr(slash + 1);
      p.title = folder.empty() ? l.title : last;
      if (parts > 1)
        p.title += " (" + std::to_string(part + 1) + " of " + std::to_string(parts) + ")";
      p.description = l.title + (folder.empty() ? "" : ": " + folder);
      std::string id = tv::playlist_id(lower(l.source.item) + "-" +
                                       (folder.empty() ? std::string("all") : folder) + ".x");
      if (parts > 1) id += "-" + std::to_string(part + 1);
      std::string unique = id;
      for (int n = 2; std::find(taken.begin(), taken.end(), unique) != taken.end(); n++)
        unique = id + "-" + std::to_string(n);
      taken.push_back(unique);
      p.id = unique;
      const size_t first = part * ge::tv::kMostPlaylist;
      const size_t last_i = std::min(rs.size(), first + ge::tv::kMostPlaylist);
      for (size_t i = first; i < last_i; i++) {
        const SourceRecording& r = *rs[i];
        tv::PlaylistEntry e;
        e.sha256 = r.key;
        const size_t s = r.path.find_last_of('/');
        e.name = s == std::string::npos ? r.path : r.path.substr(s + 1);
        e.bytes = r.bytes;
        p.list.entries.push_back(std::move(e));
      }
      out.push_back(std::move(p));
    }
  }
  return out;
}

bool source_unpack(const SourceRecording& r, std::span<const uint8_t> body, int64_t offset,
                   std::vector<uint8_t>& out, std::string& error) {
  if (r.from < 0) {
    out.assign(body.begin(), body.end());
    return true;
  }
  const int64_t skip = r.from - offset;
  if (skip < 0 || static_cast<uint64_t>(skip) > body.size()) {
    error = "the answer did not hold the recording's bytes";
    return false;
  }
  body = body.subspan(static_cast<size_t>(skip));
  if (r.pack == SourceRecording::Pack::game && r.archive != nullptr) {
    if (body.size() < r.packed) {
      error = "the answer was short of the recording's bytes";
      return false;
    }
    ArchiveEntry e;
    e.name = r.path;
    e.kind = r.type;
    e.data = 0;
    e.packed = r.packed;
    e.size = r.size;
    e.middle = r.middle;
    e.check = r.check;
    return r.archive->entry(body.first(r.packed), e, out, error);
  }
  if (r.pack == SourceRecording::Pack::zip) {
    if (body.size() < 30 || u32(body, 0) != 0x04034b50u) {
      error = "the zip entry's local header is not where its directory says";
      return false;
    }
    const size_t data = 30 + u16(body, 26) + u16(body, 28);
    if (data + r.packed > body.size()) {
      error = "the answer was short of the recording's bytes";
      return false;
    }
    ge::vfs::ZipEntry z;
    z.name = r.path;
    z.method = static_cast<uint16_t>(r.type);
    z.crc = r.check;
    z.packed = r.packed;
    z.size = r.size;
    z.data = static_cast<uint32_t>(data);
    return ge::vfs::zip_unpack(body, z, &out, &error);
  }
  out.assign(body.begin(), body.end());
  return true;
}

void source_fetch_start(SourceFetch& f, const SourceRecording& r, const gn::HttpOptions& o,
                        double now_s) {
  f = SourceFetch{};
  f.recording = r;
  f.state = SourceState::running;
  gn::HttpOptions ho = o;
  ho.from = r.from < 0 ? 0 : r.from;
  ho.to = r.to;
  gn::http_start(f.http, r.url, ho, now_s);
}

bool source_fetch_step(SourceFetch& f, double now_s) {
  if (f.state != SourceState::running) return true;
  if (!gn::http_step(f.http, now_s)) return false;
  if (f.http.state != gn::HttpState::done || (f.http.status != 200 && f.http.status != 206)) {
    f.error = f.http.error.empty() ? gn::http_status_text(f.http.status) : f.http.error;
    f.state = SourceState::failed;
    return true;
  }
  const SourceRecording& r = f.recording;
  // A zip entry whose local header holds more than the slack: its data asked again exactly.
  if (r.pack == SourceRecording::Pack::zip && f.stage == 0) {
    const std::span<const uint8_t> b = piece(f.http, r.from, f.http.body.size());
    if (b.size() >= 30 && u32(b, 0) == 0x04034b50u) {
      const size_t data = 30 + u16(b, 26) + u16(b, 28);
      if (data + r.packed > b.size()) {
        f.stage = 1;
        gn::HttpOptions ho = f.http.options;
        ho.from = r.from + static_cast<int64_t>(data);
        ho.to = ho.from + r.packed - 1;
        // The data alone comes back: put behind the header (its name and extra lengths 0) below.
        f.bytes.assign(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(30));
        gn::http_start(f.http, r.url, ho, now_s);
        return false;
      }
    }
  }
  if (f.stage == 1) {  // the header kept from the first answer, the data from this one
    std::vector<uint8_t> whole = f.bytes;
    whole[26] = 0;
    whole[27] = 0;
    whole[28] = 0;
    whole[29] = 0;
    const std::span<const uint8_t> data = piece(f.http, f.http.options.from, r.packed);
    whole.insert(whole.end(), data.begin(), data.end());
    if (!source_unpack(r, whole, r.from, f.bytes, f.error)) {
      f.state = SourceState::failed;
      return true;
    }
    f.state = SourceState::done;
    return true;
  }
  if (!source_unpack(r, f.http.body, f.http.offset, f.bytes, f.error)) {
    f.state = SourceState::failed;
    return true;
  }
  if (r.check_sha && ge::mod::sha256_hex(f.bytes.data(), f.bytes.size()) != r.key) {
    f.error = "the file that came is not the one the hub listed (its SHA-256 differs)";
    f.state = SourceState::failed;
    return true;
  }
  f.state = SourceState::done;
  return true;
}

namespace {

void hold(ge::tv::Node& node, const std::string& key, const std::string& name,
          const std::filesystem::path& path, uint64_t bytes) {
  ge::tv::LibraryFile f;
  f.sha256 = key;
  f.name = name;
  f.path = path.string();
  f.bytes = bytes;
  f.listed = false;
  node.library.push_back(std::move(f));
}

std::string name_of(const SourceRecording& r) {
  const size_t s = r.path.find_last_of('/');
  return s == std::string::npos ? r.path : r.path.substr(s + 1);
}

}  // namespace

bool source_hold_add(SourceHold& h, ge::tv::Node& node, const SourceListing& l,
                     std::vector<std::string>& log, std::string& error) {
  std::error_code ec;
  std::filesystem::create_directories(h.cache, ec);
  if (ec) {
    error = "the cache folder " + h.cache + " cannot be made; give --cache=<a folder>";
    return false;
  }
  std::vector<std::string>& mine = h.shelf_of[l.source.named];
  std::vector<std::string> taken;  // every id but this source's own, which come again the same
  taken.reserve(node.shelf.size());
  for (const ge::tv::NamedPlaylist& p : node.shelf)
    if (std::find(mine.begin(), mine.end(), p.id) == mine.end()) taken.push_back(p.id);
  std::vector<ge::tv::NamedPlaylist> lists = source_playlists(l, taken);
  h.added = 0;
  for (const SourceRecording& r : l.recordings) {
    node.remote.insert(r.key);
    if (h.recordings.emplace(r.key, r).second) h.added++;
  }
  for (ge::tv::NamedPlaylist& p : lists) {
    const auto at = std::find_if(node.shelf.begin(), node.shelf.end(),
                                 [&](const ge::tv::NamedPlaylist& o) { return o.id == p.id; });
    const bool again = at != node.shelf.end();
    if (again && at->list.entries.size() == p.list.entries.size() &&
        ge::tv::playlist_entries_bytes(at->list) == ge::tv::playlist_entries_bytes(p.list))
      continue;  // the same as before
    if (!again && node.shelf.size() >= ge::tv::kMostShelf) {
      log.push_back(l.source.named + ": " + p.title + " left out, a node keeps at most " +
                    std::to_string(ge::tv::kMostShelf) + " playlists");
      continue;
    }
    if (p.list.entries.size() > ge::tv::kShelfInline) {
      const std::vector<uint8_t> bytes = ge::tv::playlist_entries_bytes(p.list);
      p.entries_key = ge::mod::sha256_hex(bytes.data(), bytes.size());
      const std::filesystem::path file = std::filesystem::path(h.cache) / (p.entries_key + ".list");
      if (ge::classic::content::put_file(file, bytes)) {
        error = "the cache folder " + h.cache + " cannot be written; give --cache=<a folder>";
        return false;
      }
      std::erase_if(node.library,
                    [&](const ge::tv::LibraryFile& f) { return f.sha256 == p.entries_key; });
      hold(node, p.entries_key, p.id + ".list", file, bytes.size());
    }
    const size_t n = p.list.entries.size();
    log.push_back("playlist " + p.id + ": " + p.title + ", " + std::to_string(n) +
                  (n == 1 ? " recording from " : " recordings from ") + l.source.named +
                  (again ? " (renewed)" : ""));
    if (again) {
      *at = std::move(p);
    } else {
      mine.push_back(p.id);
      node.shelf.push_back(std::move(p));
    }
  }
  return true;
}

void source_hold_step(SourceHold& h, ge::tv::Node& node, double now_s,
                      std::vector<std::string>& log) {
  for (const std::string& key : node.wanted) {
    const auto r = h.recordings.find(key);
    if (r == h.recordings.end()) {
      node.unfetched.insert(key);
      continue;
    }
    const std::filesystem::path at = std::filesystem::path(h.cache) / key;
    std::error_code ec;
    if (const uint64_t n = std::filesystem::file_size(at, ec); !ec) {
      hold(node, key, name_of(r->second), at, n);  // an earlier fetch left it in the cache
      continue;
    }
    const bool going = std::any_of(h.fetches.begin(), h.fetches.end(),
                                   [&](const SourceFetch& f) { return f.recording.key == key; });
    if (!going && std::find(h.queue.begin(), h.queue.end(), key) == h.queue.end())
      h.queue.push_back(key);
  }
  node.wanted.clear();
  while (h.fetches.size() < kSourceFetches && !h.queue.empty()) {
    const std::string key = h.queue.front();
    h.queue.pop_front();
    h.fetches.emplace_back();
    source_fetch_start(h.fetches.back(), h.recordings.at(key), h.http, now_s);
  }
  for (size_t i = 0; i < h.fetches.size();) {
    SourceFetch& f = h.fetches[i];
    if (!source_fetch_step(f, now_s)) {
      i++;
      continue;
    }
    const std::string& key = f.recording.key;
    const std::filesystem::path at = std::filesystem::path(h.cache) / key;
    if (f.state == SourceState::done && !ge::classic::content::put_file(at, f.bytes)) {
      hold(node, key, name_of(f.recording), at, f.bytes.size());
      h.fetched++;
      h.bytes += f.bytes.size();
      log.push_back("fetched " + f.recording.path + " (" + std::to_string(f.bytes.size() / 1024) +
                    " KiB)");
    } else {
      node.unfetched.insert(key);
      h.failed++;
      log.push_back(f.recording.path + " did not come: " +
                    (f.error.empty() ? "the cache folder cannot be written" : f.error));
    }
    h.fetches.erase(h.fetches.begin() + static_cast<std::ptrdiff_t>(i));
  }
}

}  // namespace shooters_edge::client
