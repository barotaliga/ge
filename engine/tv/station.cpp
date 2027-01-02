// A station brought up, kept on the air and taken down; its web sources read at start and again
// while it runs (station.hpp).
//
// ge:summary Station lifecycle: sockets, the host over them, frames, sources read again, the
// ge:summary operator's line, shutdown
// ge:keywords tv station open start frame relist sources status close masters websocket
// ge:skill net
// ge:test tests/tv_station_test.cpp
#include "tv/station.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <optional>
#include <thread>
#include <utility>

#include "net/packet.hpp"

namespace ge::tv {

namespace {

constexpr uint32_t kStationVersion = 1;

std::string mm_ss(int64_t ms) {
  const int64_t whole = ms < 0 ? 0 : ms / 1000;
  const int64_t sec = whole % 60;
  return std::to_string(whole / 60) + (sec < 10 ? ":0" : ":") + std::to_string(sec);
}

bool web_listening(const Station& s) { return s.web.listener.handle >= 0; }

Say into_log(Station& s) {
  return [&s](const std::string& line) { s.log.push_back(line); };
}

// Why a finished reading is of no use, or nothing when it gave recordings.
std::optional<std::string> reading_trouble(const WebIndex& index) {
  if (!index.done) return index.error;
  if (index.recordings.empty()) return std::string("no recording there");
  return std::nullopt;
}

double seconds_since(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// A source read to its end before going on, on a clock from zero; its notes join the log.
void read_through(Station& s, const WebSource& src, WebIndex& index) {
  const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  index.begin(src, s.index_options, 0.0);
  while (!index.step(s.store.kinds, seconds_since(t0))) {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  std::ranges::move(index.log, std::back_inserter(s.log));
  index.log.clear();
}

// One named source and what reading it found.
struct SourceRead {
  WebSource source;
  WebIndex index;
};

// The named source read through, or nothing when it is no address, or gave no recording and is not
// read again; the log says which.
std::optional<SourceRead> read_source(Station& s, const std::string& name) {
  SourceRead r;
  if (!read_web_source(name, r.source)) {
    s.log.push_back(name +
                    ": not a demo source (an archive item, a GitHub owner/repo, or a hub address)");
    return std::nullopt;
  }
  read_through(s, r.source, r.index);
  // A source read again later may be empty now: a hub that waits for its first recording.
  if (r.index.done && r.index.recordings.empty() && s.config.fill.relist_s > 0) {
    s.log.push_back(name + ": no recording there yet; it is read again until there is one");
    return r;
  }
  const std::optional<std::string> trouble = reading_trouble(r.index);
  const std::string said =
      trouble ? *trouble + "; left out"
              : std::to_string(r.index.recordings.size()) + " recordings (" + r.index.title + ")";
  s.log.push_back(name + ": " + said);
  if (trouble) return std::nullopt;
  return r;
}

// What the log says of a watched source's reading that has ended, if anything.
std::optional<std::string> reading_note(Station& s, const WebIndex& got) {
  if (!got.done) return "listed again, " + got.error + "; kept as it was";
  std::string bad;
  if (!s.store.add_index(s.host.tv, got, into_log(s), bad)) return bad;
  const size_t fresh = s.store.added;
  if (fresh == 0) return std::nullopt;
  return "listed again, " + std::to_string(fresh) + " new recordings";
}

void tend_source(Station& s, WatchedSource& w, double now_s) {
  const double every = s.config.fill.relist_s;
  if (w.reading == nullptr) {
    if (w.due_s < 0) w.due_s = now_s + every;
    if (now_s < w.due_s) return;
    w.reading = std::make_unique<WebIndex>();
    w.reading->begin(w.source, s.index_options, now_s);
  }
  if (!w.reading->step(s.store.kinds, now_s)) return;
  const std::unique_ptr<WebIndex> ended = std::move(w.reading);
  w.due_s = now_s + every;
  if (std::optional<std::string> note = reading_note(s, *ended))
    s.log.push_back(w.source.name + ": " + *note);
}

// The entry on the air at `now_ms` when it is not the one the log last named.
std::optional<PlaylistAt> air_changed(const Station& s, int64_t now_ms) {
  const PlaylistAt at = playlist_at(s.host.tv.playlist, now_ms);
  if (at.entry == s.last_on_air || at.entry < 0) return std::nullopt;
  return at;
}

std::string on_air_text(int number, const PlaylistEntry& e, int64_t into_ms) {
  return "on the air: " + std::to_string(number) + ". " + playlist_title(e) + ", " +
         mm_ss(into_ms) + " of " + mm_ss(e.length_ms);
}

// Game windows over UDP on `bind`; browsers on the same address at `web_port` when it is not 0.
bool open_sockets(Station& s, const net::Address& bind, uint16_t web_port, std::string& why) {
  net::Address browsers = bind;
  browsers.port = web_port;
  const bool games = net::open_udp_transport(s.transport, bind, &why);
  return games && (web_port == 0 || tv_web_listen(s.web, browsers, why));
}

bool read_fill(Station& s, const StationFill& fill, std::string& why) {
  if (!fill.list.empty()) {
    NamedPlaylist air;
    if (!s.read_list(fill.list, false, air, why)) return false;
    s.host.tv.playlist = std::move(air.list);
  }
  if (!fill.shelf_dir.empty()) {
    if (std::optional<std::string> trouble = s.read_shelf(fill.shelf_dir)) {
      why = std::move(*trouble);
      return false;
    }
  }
  if (fill.sources.empty()) return true;
  s.store.cache = fill.cache_dir;
  std::optional<std::string> trouble = s.list_sources(fill.sources, true);
  if (trouble) why = std::move(*trouble);
  return !trouble;
}

// What a fresh host must not wipe: the node's contents read before it was made.
struct NodeContents {
  Playlist playlist;
  std::vector<LibraryFile> library;
  std::vector<NamedPlaylist> shelf;
  std::set<std::string> remote;
};

NodeContents lift_contents(Node& n) {
  return {std::move(n.playlist), std::move(n.library), std::move(n.shelf), std::move(n.remote)};
}

void restore_contents(Node& n, NodeContents&& c) {
  n.remote = std::move(c.remote);
  n.shelf = std::move(c.shelf);
  n.library = std::move(c.library);
  n.playlist = std::move(c.playlist);
}

std::string kib_text(uint64_t bytes) { return std::to_string(bytes / 1024) + " KiB"; }

std::optional<std::string> shelf_piece(const Node& node) {
  if (node.shelf.empty()) return std::nullopt;
  return std::to_string(node.shelf.size()) + " to browse";
}

std::optional<std::string> fetch_piece(const Station& s) {
  const size_t far = s.host.tv.remote.size();
  if (far == 0) return std::nullopt;
  return std::to_string(s.store.tally.kept) + " of " + std::to_string(far) + " fetched (" +
         kib_text(s.store.tally.kept_bytes) + ")";
}

std::optional<std::string> air_piece(const Station& s) {
  if (s.last_on_air < 0) return std::nullopt;
  const PlaylistEntry& e = s.host.tv.playlist.entries.at(static_cast<size_t>(s.last_on_air));
  return "on the air " + std::to_string(s.last_on_air + 1) + ". " + playlist_title(e);
}

}  // namespace

std::optional<std::string> Station::list_sources(const std::vector<std::string>& names,
                                                 bool watch) {
  Station& s = *this;
  size_t taken = 0;
  for (const std::string& name : names) {
    std::optional<SourceRead> read = read_source(s, name);
    if (!read) continue;
    std::string bad;
    if (!s.store.add_index(s.host.tv, read->index, into_log(s), bad)) return bad;
    ++taken;
    if (watch) s.watched.emplace_back().source = std::move(read->source);
  }
  if (taken > 0) return std::nullopt;
  return "no demo source listed; check the names and the network";
}

bool Station::open(const StationConfig& settings, const net::Address& bind, int64_t unix_ms,
                   std::string& why) {
  Station& s = *this;
  s.config = settings;
  const StationFill& fill = settings.fill;
  if (!open_sockets(s, bind, settings.reach.web_port, why) || !read_fill(s, fill, why))
    return false;
  const bool named_any = !fill.list.empty() || !fill.shelf_dir.empty() || !fill.sources.empty();
  if (!named_any) {
    why = "nothing to broadcast: give a list, a folder of playlists or a demo source";
    return false;
  }
  s.start(settings, unix_ms);
  return true;
}

void Station::start(const StationConfig& settings, int64_t unix_ms) {
  Station& s = *this;
  if (&settings != &s.config) s.config = settings;
  const StationReach& reach = s.config.reach;
  NodeContents kept = lift_contents(s.host.tv);
  Config wanted;
  wanted.max_viewers = reach.udp_viewers;
  wanted.name = reach.name;
  tv_host_init(s.host, wanted, s.transport, reach.udp_viewers, reach.seed);
  Node& node = s.host.tv;
  restore_contents(node, std::move(kept));
  node.config.max_viewers = reach.udp_viewers;
  node.config.name = reach.name;
  node.playlist.epoch_ms = playlist_epoch(node.playlist, 0, unix_ms);
  s.host.public_protocol = net::protocol_id(s.protocol, kStationVersion);
  s.host.web = web_listening(s) ? &s.web : nullptr;
  if (reach.masters.empty()) return;
  tv_host_list(s.host, reach.masters, kStationVersion, reach.seed + 1);
}

void Station::frame(int64_t now_us) {
  Station& s = *this;
  const double now_s = static_cast<double>(now_us) * 1e-6;
  tv_host_update(s.host, now_us);
  for (WatchedSource& w : s.watched) {
    if (s.config.fill.relist_s <= 0) break;
    tend_source(s, w, now_s);
  }
  if (!s.host.tv.remote.empty()) s.store.serve(s.host.tv, now_s, into_log(s));
  if (const std::optional<PlaylistAt> at = air_changed(s, now_us / 1000)) {
    s.last_on_air = at->entry;
    const auto& e = s.host.tv.playlist.entries[static_cast<size_t>(at->entry)];
    s.log.push_back(on_air_text(at->entry + 1, e, at->offset_ms));
  }
}

std::string Station::status() const {
  const Station& s = *this;
  const Node& node = s.host.tv;
  const std::optional<std::string> pieces[] = {
      "tv: a playlist of " + std::to_string(node.playlist.entries.size()),
      shelf_piece(node),
      fetch_piece(s),
      air_piece(s),
      "viewers " + std::to_string(tv_viewer_count(node)),
      "sent " + kib_text(static_cast<uint64_t>(node.bytes_out)),
  };
  std::string out;
  for (const std::optional<std::string>& p : pieces)
    if (p) out += (out.empty() ? "" : ", ") + *p;
  return out;
}

void Station::close(int64_t now_us) {
  Station& s = *this;
  tv_host_unlist(s.host, now_us);
  if (web_listening(s)) tv_web_close(s.web);
  net::close_transport(s.transport);
}

}  // namespace ge::tv
