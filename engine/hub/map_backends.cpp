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
#include <utility>

#include "hub/pages.hpp"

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

}  // namespace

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
    const MapWanted w =
        spec.map_wanted && map_fetch_name_ok(map) ? spec.map_wanted(game, map) : MapWanted{};
    if (w.state == MapWant::fetching) {
      g.state = MapWant::fetching;
      g.map = map;
      g.refresh_s = 1;
      g.html = "<p class=\"sum\">Fetching the map <b>" + html_escape(map) + "</b>" +
               (w.source.empty() ? std::string() : " from " + html_escape(w.source)) + ": " +
               kb(w.bytes) + " kB so far. This page opens by itself once it is in.</p>";
      return g;
    }
    if (w.state == MapWant::ready) continue;
    all_ready = false;
    if (lacking.map.empty()) {
      lacking.state = w.state;
      lacking.map = map;
      lacking.html = "<p class=\"none\">This hub does not have the map <b>" + html_escape(map) +
                     "</b>, so the picture may not be drawn here" +
                     (w.state == MapWant::failed && !w.reason.empty() ? ": " + html_escape(w.reason)
                                                                      : std::string()) +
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

}  // namespace ge::hub
