// setv --playlist: a list of recordings broadcast on one shared clock (tv_playlist_host.hpp).
//
// ge:summary setv --playlist defined: the list read, each recording measured, the node run
// ge:keywords setv playlist tv-node measure library clock
// ge:skill net replay
// ge:test tests/shooters_edge_tv_program_test.cpp
#include "shooters_edge/client/tv/tv_playlist_host.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <thread>
#include <utility>

#include "mod/sha256.hpp"
#include "net/packet.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace {

constexpr uint32_t kListedVersion = 1;

const char* game_of(DemoFormat f) {
  switch (f) {
    case DemoFormat::single:
      return "Quake";
    case DemoFormat::client:
    case DemoFormat::multiview:
      return "QuakeWorld";
    case DemoFormat::q2:
    case DemoFormat::q2_multiview:
      return "Quake II";
    case DemoFormat::q3:
      return "Quake III Arena";
    case DemoFormat::gen3:  // its module knows which; the list names none
      return "";
  }
  return "";
}

std::string clock_of(int64_t ms) {
  const int64_t s = ms / 1000;
  const std::string sec = std::to_string(s % 60);
  return std::to_string(s / 60) + ":" + (sec.size() < 2 ? "0" + sec : sec);
}

}  // namespace

bool playlist_measure(std::vector<uint8_t> bytes, ge::tv::PlaylistEntry& out, std::string& error) {
  Demo demo;
  if (!open_demo(std::move(bytes), demo, error)) return false;
  double length_s = 0;
  for (bool first = true;; first = false) {  // a series: every recording of it in turn
    DemoScan scan;
    if (!scan_demo(demo, scan, error)) return false;
    length_s += scan.length_s;
    if (first) {
      out.game = game_of(scan.format);
      out.map = scan.map;
    }
    const int more = demo_series_next(demo, error);
    if (more < 0) return false;
    if (more == 0) break;
  }
  out.length_ms = static_cast<int64_t>(length_s * 1000);
  if (out.length_ms <= 0) {
    error = "the recording holds no frames; record it again or take it off the list";
    return false;
  }
  return true;
}

namespace {

// A list file's recordings measured into `out` and added to the node's library; its head's
// title and description when `named` is given. False when the file does not read or names no
// recording that plays.
bool load_list(const std::string& path, ge::tv::Node& node, std::vector<std::string>& log,
               ge::tv::Playlist& out, ge::tv::NamedPlaylist* named, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "the playlist " + path + " did not open; name a text file of recordings, one a line";
    return false;
  }
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (named != nullptr) text = ge::tv::playlist_head(text, named->title, named->description);
  std::vector<ge::tv::PlaylistLine> lines;
  if (!ge::tv::playlist_parse(text, lines, error)) {
    error = path + ", " + error;
    return false;
  }
  const std::filesystem::path dir = std::filesystem::path(path).parent_path();
  out.entries.clear();
  for (const ge::tv::PlaylistLine& l : lines) {
    std::filesystem::path file = l.file;
    if (file.is_relative()) file = dir / file;
    const std::string where = path + ", line " + std::to_string(l.line) + ": ";
    std::ifstream f(file, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                               std::istreambuf_iterator<char>());
    if (bytes.empty()) {
      log.push_back(where + file.string() + " did not open; left out");
      continue;
    }
    ge::tv::PlaylistEntry e;
    e.bytes = bytes.size();
    e.sha256 = ge::mod::sha256_hex(bytes.data(), bytes.size());
    e.name = file.filename().string();
    e.title = l.title;
    // A recording another list of this node holds was measured then.
    const ge::tv::PlaylistEntry* known = nullptr;
    const auto same = [&](const ge::tv::PlaylistEntry& o) { return o.sha256 == e.sha256; };
    if (const auto it =
            std::find_if(node.playlist.entries.begin(), node.playlist.entries.end(), same);
        it != node.playlist.entries.end())
      known = &*it;
    for (const ge::tv::NamedPlaylist& n : node.shelf)
      if (const auto it = std::find_if(n.list.entries.begin(), n.list.entries.end(), same);
          known == nullptr && it != n.list.entries.end())
        known = &*it;
    std::string why;
    if (known != nullptr) {
      e.game = known->game;
      e.map = known->map;
      e.length_ms = known->length_ms;
    } else if (!playlist_measure(std::move(bytes), e, why)) {
      std::string line = where;
      line += e.name;
      line += " cannot be played, left out: ";
      line += why;
      log.push_back(std::move(line));
      continue;
    }
    const bool held =
        std::any_of(node.library.begin(), node.library.end(),
                    [&](const ge::tv::LibraryFile& lf) { return lf.sha256 == e.sha256; });
    if (!held) {
      ge::tv::LibraryFile lf;
      lf.sha256 = e.sha256;
      lf.name = e.name;
      lf.path = file.string();
      lf.bytes = e.bytes;
      lf.game = e.game;
      node.library.push_back(std::move(lf));
    }
    log.push_back(std::to_string(out.entries.size() + 1) + ". " + ge::tv::playlist_title(e) + " (" +
                  e.game + ", " + e.map + ", " + clock_of(e.length_ms) + ")");
    out.entries.push_back(std::move(e));
  }
  if (out.entries.empty()) {
    error = "the playlist " + path + " names no recording that plays; list a recording's file";
    return false;
  }
  return true;
}

}  // namespace

bool playlist_tv_load(const std::string& path, ge::tv::Node& node, std::vector<std::string>& log,
                      std::string& error) {
  ge::tv::Playlist list;
  if (!load_list(path, node, log, list, nullptr, error)) return false;
  node.playlist = std::move(list);
  return true;
}

bool playlist_tv_shelf(const std::string& folder, ge::tv::Node& node, std::vector<std::string>& log,
                       std::string& error) {
  std::error_code ec;
  std::vector<std::filesystem::path> files;
  for (const auto& f : std::filesystem::directory_iterator(folder, ec))
    if (f.is_regular_file() && f.path().extension() == ".txt") files.push_back(f.path());
  if (ec) {
    error = "the playlists folder " + folder + " did not open; name a folder of playlist files";
    return false;
  }
  std::sort(files.begin(), files.end());
  node.shelf.clear();
  for (const std::filesystem::path& file : files) {
    if (node.shelf.size() >= ge::tv::kMostShelf) {
      log.push_back(file.string() + ": left out, a node keeps at most " +
                    std::to_string(ge::tv::kMostShelf) + " playlists");
      continue;
    }
    ge::tv::NamedPlaylist one;
    one.id = ge::tv::playlist_id(file.filename().string());
    std::string why;
    if (one.id.empty() || ge::tv::shelf_find(node.shelf, one.id) >= 0) {
      log.push_back(file.string() + ": left out, its name gives no id of its own; rename it");
      continue;
    }
    log.push_back("playlist " + one.id + ":");
    if (!load_list(file.string(), node, log, one.list, &one, why)) {
      log.push_back(why + "; left out");
      continue;
    }
    if (one.title.empty()) one.title = one.id;
    node.shelf.push_back(std::move(one));
  }
  if (node.shelf.empty()) {
    error = "the playlists folder " + folder +
            " holds no playlist that plays; put a .txt file there (title:, description:, then a "
            "recording a line)";
    return false;
  }
  return true;
}

bool playlist_tv_sources(const std::vector<std::string>& sources, SourceHold& hold,
                         ge::tv::Node& node, std::vector<std::string>& log, std::string& error,
                         std::vector<SourceWatch>* watching) {
  size_t listed = 0;
  for (const std::string& named : sources) {
    DemoSource source;
    if (!read_demo_source(named, &source)) {
      log.push_back(
          named +
          ": not a demo source; name archive:<item>, github:<owner>/<repo> or hub:<address>");
      continue;
    }
    SourceListing l;
    SourceOptions options;
    options.http = hold.http;
    const auto t0 = std::chrono::steady_clock::now();
    const auto now = [&] {
      return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };
    source_list_start(l, source, options, now());
    while (!source_list_step(l, now())) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    for (const std::string& line : l.said) log.push_back(line);
    if (l.state != SourceState::done) {
      log.push_back(named + ": " + l.error + "; left out");
      continue;
    }
    if (l.recordings.empty()) {
      // A hub's first match is still to be played: watched, it is on the shelf once there is one.
      if (watching == nullptr) {
        log.push_back(named + ": no recording there; left out");
        continue;
      }
      log.push_back(named + ": no recording there yet; looked at again every now and then");
      SourceWatch w;
      w.source = l.source;
      watching->push_back(std::move(w));
      listed++;
      continue;
    }
    log.push_back(named + ": " + std::to_string(l.recordings.size()) + " recordings (" + l.title +
                  ")");
    if (!source_hold_add(hold, node, l, log, error)) return false;
    if (watching != nullptr) {
      SourceWatch w;
      w.source = l.source;
      watching->push_back(std::move(w));
    }
    listed++;
  }
  if (listed == 0) {
    error = "no demo source listed (the log says why); check the names and the network";
    return false;
  }
  return true;
}

bool playlist_tv_open(PlaylistTv& p, const ge::net::Address& bind, const std::string& list,
                      const PlaylistTvConfig& config, int64_t unix_ms, std::string& error) {
  if (!ge::net::open_udp_transport(p.down, bind, &error)) return false;
  if (config.web_port != 0) {
    ge::net::Address at = bind;
    at.port = config.web_port;
    if (!ge::tv::tv_web_listen(p.web, at, error)) return false;
    p.has_web = true;
  }
  if (!list.empty() && !playlist_tv_load(list, p.host.tv, p.log, error)) return false;
  if (!config.shelf.empty() && !playlist_tv_shelf(config.shelf, p.host.tv, p.log, error))
    return false;
  p.sources.cache = config.cache;
  if (!config.sources.empty() &&
      !playlist_tv_sources(config.sources, p.sources, p.host.tv, p.log, error,
                           config.source_refresh_s > 0 ? &p.watching : nullptr))
    return false;
  if (list.empty() && config.shelf.empty() && config.sources.empty()) {
    error =
        "no playlist was named; give --playlist=<list>, --playlists=<folder> or --source=<address>";
    return false;
  }
  playlist_tv_start(p, config, unix_ms);
  return true;
}

void playlist_tv_start(PlaylistTv& p, const PlaylistTvConfig& config, int64_t unix_ms) {
  p.config = config;
  ge::tv::Playlist list = std::move(p.host.tv.playlist);
  std::vector<ge::tv::LibraryFile> library = std::move(p.host.tv.library);
  std::vector<ge::tv::NamedPlaylist> shelf = std::move(p.host.tv.shelf);
  std::set<std::string> remote = std::move(p.host.tv.remote);
  ge::tv::tv_host_init(p.host, {}, p.down, config.max_viewers, config.seed);
  p.host.tv.remote = std::move(remote);
  p.host.tv.playlist = std::move(list);
  p.host.tv.library = std::move(library);
  p.host.tv.shelf = std::move(shelf);
  p.host.tv.config.name = config.name;
  p.host.tv.config.max_viewers = config.max_viewers;
  p.host.public_protocol = ge::net::protocol_id("shooters_edge", 1);
  p.host.tv.playlist.epoch_ms = ge::tv::playlist_epoch(p.host.tv.playlist, 0, unix_ms);
  if (p.has_web) p.host.web = &p.web;
  if (!config.masters.empty())
    ge::tv::tv_host_list(p.host, config.masters, kListedVersion, config.seed + 1);
}

void playlist_tv_refresh(PlaylistTv& p, double now_s) {
  if (p.config.source_refresh_s <= 0) return;
  for (SourceWatch& w : p.watching) {
    if (!w.listing_now) {
      if (w.next_s == 0) w.next_s = now_s + p.config.source_refresh_s;
      if (now_s < w.next_s) continue;
      SourceOptions options;
      options.http = p.sources.http;
      w.listing = {};
      source_list_start(w.listing, w.source, options, now_s);
      w.listing_now = true;
    }
    if (!source_list_step(w.listing, now_s)) continue;
    w.listing_now = false;
    w.next_s = now_s + p.config.source_refresh_s;
    const std::string& named = w.source.named;
    if (w.listing.state != SourceState::done) {
      p.log.push_back(named + ": listed again, " + w.listing.error + "; kept as it was");
      continue;
    }
    std::string error;
    if (!source_hold_add(p.sources, p.host.tv, w.listing, p.log, error)) {
      error.insert(0, named + ": ");
      p.log.push_back(error);
      continue;
    }
    if (p.sources.added > 0)
      p.log.push_back(named + ": listed again, " + std::to_string(p.sources.added) +
                      " new recordings");
    w.listing = {};  // its recordings live on in the hold
  }
}

void playlist_tv_update(PlaylistTv& p, int64_t now_us) {
  ge::tv::tv_host_update(p.host, now_us);
  playlist_tv_refresh(p, static_cast<double>(now_us) / 1e6);
  if (!p.host.tv.remote.empty())
    source_hold_step(p.sources, p.host.tv, static_cast<double>(now_us) / 1e6, p.log);
  const ge::tv::PlaylistAt at = ge::tv::playlist_at(p.host.tv.playlist, now_us / 1000);
  if (at.entry == p.on_air || at.entry < 0) return;
  p.on_air = at.entry;
  const ge::tv::PlaylistEntry& e = p.host.tv.playlist.entries[static_cast<size_t>(at.entry)];
  p.log.push_back("on the air: " + std::to_string(at.entry + 1) + ". " + ge::tv::playlist_title(e) +
                  ", " + clock_of(at.offset_ms) + " of " + clock_of(e.length_ms));
}

std::string playlist_tv_status(const PlaylistTv& p) {
  const ge::tv::Node& n = p.host.tv;
  std::string s = "tv: a playlist of " + std::to_string(n.playlist.entries.size());
  if (!n.shelf.empty()) s += ", " + std::to_string(n.shelf.size()) + " to browse";
  if (!n.remote.empty())
    s += ", " + std::to_string(p.sources.fetched) + " of " + std::to_string(n.remote.size()) +
         " fetched (" + std::to_string(p.sources.bytes / 1024) + " KiB)";
  if (p.on_air >= 0) {
    const ge::tv::PlaylistEntry& e = n.playlist.entries[static_cast<size_t>(p.on_air)];
    s += ", on the air " + std::to_string(p.on_air + 1) + ". " + ge::tv::playlist_title(e);
  }
  return s + ", viewers " + std::to_string(ge::tv::tv_viewer_count(n)) + ", sent " +
         std::to_string(n.bytes_out / 1024) + " KiB";
}

void playlist_tv_close(PlaylistTv& p, int64_t now_us) {
  ge::tv::tv_host_unlist(p.host, now_us);
  if (p.has_web) ge::tv::tv_web_close(p.web);
  ge::net::close_transport(p.down);
}

}  // namespace shooters_edge::client
