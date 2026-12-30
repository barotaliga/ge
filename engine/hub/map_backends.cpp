// Maps the hub lacks, defined: the fetched folders, the names handed on, the start and the page's
// notice (map_backends.hpp).
//
// ge:summary Maps the hub lacks defined: fetched folders, names, the start, the page's notice
// ge:keywords hub map-backends fetched map_gate map_of_path
// ge:skill net
// ge:test tests/hub_map_backends_test.cpp
#include "hub/map_backends.hpp"

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <utility>

#include "hub/pages.hpp"
#include "hub/poller.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"

namespace ge::hub {

namespace fs = std::filesystem;

namespace {

constexpr size_t kMostMap = 64;

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

std::string kb(int64_t bytes) { return std::to_string((bytes + 512) / 1024); }

// A map followed for the log: its game, its name, the source and the bytes last heard.
struct Followed {
  std::string game, map, source;
  int64_t bytes = 0;
};

struct FetchLog {
  std::mutex lock;
  std::vector<Followed> going;
  std::vector<std::string> lines;
  int64_t next_us = 0;
};

FetchLog& fetch_log() {
  static FetchLog log;
  return log;
}

std::string map_words(std::string_view game, std::string_view map) {
  return "the map " + std::string(map) + (game.empty() ? "" : " of " + std::string(game));
}

// What the game said of a map, noted: a fetch begun starts a line and is followed; a followed one
// that came or failed ends with its line. A map never seen on its way says nothing.
void note(FetchLog& log, std::string_view game, std::string_view map, const MapWanted& w) {
  auto it = std::find_if(log.going.begin(), log.going.end(),
                         [&](const Followed& f) { return f.game == game && f.map == map; });
  if (w.state == MapWant::fetching) {
    if (it != log.going.end()) {
      it->bytes = w.bytes;
      if (!w.source.empty()) it->source = w.source;
      return;
    }
    log.going.push_back({std::string(game), std::string(map), w.source, w.bytes});
    log.lines.push_back("fetching " + map_words(game, map) +
                        (w.source.empty() ? std::string() : " from " + w.source));
    return;
  }
  if (it == log.going.end()) return;
  if (w.state == MapWant::ready) {
    log.lines.push_back(map_words(game, map) + " fetched" +
                        (it->source.empty() ? std::string() : " from " + it->source) +
                        (it->bytes > 0 ? ": " + kb(it->bytes) + " kB" : std::string()));
  } else {
    log.lines.push_back(map_words(game, map) + " could not be fetched" +
                        (w.reason.empty() ? std::string() : ": " + w.reason));
  }
  log.going.erase(it);
}

// What the hub's games say of `map`. A record that does not say which game it is of (a classic
// server's own status need not) is asked of every game in turn: the first that has the map or is
// fetching it answers, else the first that says why it could not come.
MapWanted ask(const HubSpec& spec, std::string_view game, const std::string& map) {
  if (!spec.map_wanted || !map_fetch_name_ok(map)) return {};
  std::vector<std::string> games = {std::string(game)};
  if (game.empty() && !spec.games.empty()) games = spec.games;
  MapWanted first;
  for (const std::string& g : games) {
    MapWanted w = spec.map_wanted(g, map);
    {
      FetchLog& log = fetch_log();
      const std::lock_guard<std::mutex> hold(log.lock);
      note(log, g, map, w);
    }
    if (w.state == MapWant::fetching || w.state == MapWant::ready) return w;
    if (first.state == MapWant::none) first = std::move(w);
  }
  return first;
}

// The maps visitors asked for by address, and when each was first asked for.
struct Asks {
  std::mutex lock;
  std::map<std::string, int64_t> first;
};
Asks& asks() {
  static Asks a;
  return a;
}

}  // namespace

MapWanted map_asked(const HubSpec& spec, std::string_view game, const std::string& map,
                    int64_t unix_s) {
  if (!spec.map_wanted) return {};
  {
    Asks& a = asks();
    const std::lock_guard<std::mutex> hold(a.lock);
    std::erase_if(a.first, [&](const auto& e) { return unix_s - e.second >= kAsksEveryS; });
    const std::string key = std::string(game) + "/" + map;
    if (a.first.count(key) == 0 && a.first.size() >= kAsksEach)
      return {MapWant::failed, 0, "", "too many maps have been asked for just now; try later"};
    a.first.emplace(key, unix_s);
  }
  return ask(spec, game, map);
}

std::vector<std::string> map_fetch_lines(const HubSpec& spec, int64_t now_us) {
  FetchLog& log = fetch_log();
  const std::lock_guard<std::mutex> hold(log.lock);
  if (!log.going.empty() && spec.map_wanted && now_us >= log.next_us) {
    log.next_us = now_us + 1'000'000;
    const std::vector<Followed> going = log.going;
    for (const Followed& f : going) note(log, f.game, f.map, spec.map_wanted(f.game, f.map));
  }
  std::vector<std::string> out;
  out.swap(log.lines);
  return out;
}

void map_fetch_log_reset() {
  FetchLog& log = fetch_log();
  const std::lock_guard<std::mutex> hold(log.lock);
  log.going.clear();
  log.lines.clear();
  log.next_us = 0;
}

std::string fetched_dir(const std::string& viewer_dir, std::string_view game) {
  const std::string name = game.empty() ? "fetched" : "fetched-" + std::string(game);
  return (fs::path(viewer_dir) / name).string();
}

bool map_fetch_name_ok(std::string_view map) {
  if (map.empty() || map.size() > kMostMap || map.front() == '.') return false;
  return std::all_of(map.begin(), map.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-' || c == '+' || c == '.';
  });
}

std::string map_of_path(const HubSpec& spec, std::string_view path) {
  const std::string p = lower(path);
  constexpr std::string_view kDir = "maps/";
  if (p.rfind(kDir, 0) != 0) return "";
  for (const std::string& e : spec.map_endings) {
    const std::string end = lower(e);
    if (end.empty() || p.size() <= kDir.size() + end.size() || !p.ends_with(end)) continue;
    const std::string map = p.substr(kDir.size(), p.size() - kDir.size() - end.size());
    return map_fetch_name_ok(map) ? map : "";
  }
  return "";
}

std::vector<std::string> map_backends_start(const HubSpec& spec,
                                            const std::map<std::string, std::string>& texts,
                                            const std::string& viewer_dir) {
  std::vector<std::string> lines;
  if (!spec.map_backends) return lines;
  for (const auto& [game, text] : texts) {
    if (text.empty()) continue;
    const bool known = spec.games.empty() ? game.empty()
                                          : std::find(spec.games.begin(), spec.games.end(), game) !=
                                                spec.games.end();
    const std::string setting = game.empty() ? "hub_map_backends" : "hub_map_backends_" + game;
    if (!known) {
      lines.push_back(setting + " names no game this hub plays; left out");
      continue;
    }
    if (viewer_dir.empty()) {
      lines.push_back(setting + " needs the viewer's folder (hub_viewer) to keep the maps in; " +
                      "left out");
      continue;
    }
    const std::string dir = fetched_dir(viewer_dir, game);
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
      std::string line = setting;
      line += ": the folder " + dir;
      line += " could not be made (" + ec.message();
      line += "); left out";
      lines.push_back(std::move(line));
      continue;
    }
    std::string error;
    if (!spec.map_backends(game, text, dir, error))
      lines.push_back(setting + ": " + (error.empty() ? "refused" : error) + "; left out");
  }
  return lines;
}

MapGate map_gate(const HubSpec& spec, std::string_view game,
                 const std::vector<std::string>& missing) {
  MapGate g;
  if (missing.empty()) {
    g.state = MapWant::ready;
    return g;
  }
  MapGate lacking;  // the first map the hub does not have
  bool all_ready = true;
  for (const std::string& map : missing) {
    const MapWanted w = ask(spec, game, map);
    if (w.state == MapWant::fetching) {
      g.state = MapWant::fetching;
      g.map = map;
      g.refresh_s = 1;
      g.bytes = w.bytes;
      g.total = w.total;
      g.html = "Fetching the map" +
               (w.source.empty() ? std::string() : " from " + html_escape(w.source)) +
               (w.bytes <= 0   ? "..."
                : w.total <= 0 ? ": " + kb(w.bytes) + " kB"
                               : ": " + kb(w.bytes) + " of " + kb(w.total) + " kB");
      return g;
    }
    if (w.state == MapWant::ready) continue;
    all_ready = false;
    if (lacking.map.empty()) {
      lacking.state = w.state;
      lacking.map = map;
      lacking.html = "<p class=\"none\">This hub does not have the map <b>" + html_escape(map) +
                     "</b>, so the picture may not be drawn here: " +
                     (w.state != MapWant::failed ? "it knows no web address to fetch maps from"
                      : w.reason.empty()         ? "its map sources did not have it"
                                                 : html_escape(w.reason)) +
                     ".</p>";
    }
  }
  if (all_ready) {
    g.state = MapWant::ready;
    g.map = missing.front();
    return g;
  }
  return lacking;
}

void maps_ahead(MapsAhead& a, const HubSpec& spec, const Poller& p, const Stills& stills,
                int64_t now_us) {
  constexpr int64_t kEveryUs = 2'000'000;
  if (!spec.map_wanted || now_us < a.next_us) return;
  a.next_us = now_us + kEveryUs;
  if (!a.map.empty() && ask(spec, a.game, a.map).state == MapWant::fetching) return;
  a.map.clear();
  for (const HubNode& n : p.nodes) {
    if (!n.have || n.kind != net::NodeKind::game || n.status.players.empty()) continue;
    const std::string game = skin_game(spec, &stills, n.status);
    if (!still_name_ok(n.status.map) || stills.holds(game, n.status.map)) continue;
    if (!a.asked.insert(game + "/" + n.status.map).second) continue;
    if (ask(spec, game, n.status.map).state != MapWant::fetching) continue;
    a.game = game;
    a.map = n.status.map;
    return;
  }
}

}  // namespace ge::hub
