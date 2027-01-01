// hub.cfg, defined: the settings bound to the hub's options, the file read, the local words.
//
// ge:summary hub.cfg defined: the settings, the file read, `local` servers and demos, the games
// ge:keywords hub hub-cfg settings load_hub_cfg port-range local
// ge:skill net console
// ge:test tests/hub_config_test.cpp
#include "hub/config.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <limits>
#include <string_view>

#include "console/console.hpp"
#include "console/trace.hpp"
#include "net/master.hpp"
#include "net/rendezvous.hpp"
#include "net/shared_servers.hpp"

namespace ge::hub {

namespace cn = ge::console;
namespace fs = std::filesystem;

namespace {

constexpr double kAny = std::numeric_limits<double>::infinity();

std::string text_of(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

void text(cn::Console& con, std::string_view name, std::string* field, std::string_view help) {
  const std::string now = *field;
  con.cvars().bind({.name = name, .fallback = now, .help = help, .kind = cn::CvarKind::text},
                   field);
}

void number(cn::Console& con, std::string_view name, double* field, double min, double max,
            std::string_view help) {
  const std::string now = text_of(*field);
  con.cvars().bind({.name = name,
                    .fallback = now,
                    .help = help,
                    .kind = cn::CvarKind::number,
                    .min = min,
                    .max = max},
                   field);
}

void integer(cn::Console& con, std::string_view name, int* field, double min, double max,
             std::string_view help) {
  const std::string now = std::to_string(*field);
  static_assert(sizeof(int) == sizeof(int32_t));
  con.cvars().bind({.name = name,
                    .fallback = now,
                    .help = help,
                    .kind = cn::CvarKind::integer,
                    .min = min,
                    .max = max},
                   field);
}

// The words of a setting: split on spaces and commas.
std::vector<std::string> words_of(std::string_view text) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find_first_of(" ,\t", at);
    if (end == std::string_view::npos) end = text.size();
    if (end > at) out.emplace_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

// The file at `path` run on `con`, whose settings are bound.
void run_file(cn::Console& con, const std::string& path) {
  const fs::path p(path);
  con.set_search_path({p.has_parent_path() ? p.parent_path() : fs::path(".")});
  con.set_sink([](std::string_view) {});
  con.exec_file(p.filename().string());
  con.run();
}

// A flag as the setting it is (config.hpp): `--browse-master=x` sets hub_browse_master.
std::vector<std::string> as_setting(const std::string& flag) {
  const size_t eq = std::min(flag.find('='), flag.size());
  std::string name = "hub_" + flag.substr(2, eq - 2);
  std::replace(name.begin(), name.end(), '-', '_');
  if (name == "hub_server") name = "hub_servers";
  std::string value = eq < flag.size() ? flag.substr(eq + 1) : "";
  if (value.empty() && name == "hub_serve_master") value = std::to_string(net::kMasterPort);
  if (value.empty() && name == "hub_rendezvous") value = std::to_string(net::kRendezvousPort);
  return {"+set", std::move(name), std::move(value)};
}

}  // namespace

void bind_hub_settings(cn::Console& con, HubOptions& o) {
  text(con, "hub_master", &o.masters,
       "The masters the hub reads, host:port words; shared: those of the servers folder.");
  text(con, "hub_shared_servers", &o.shared_folder,
       "The servers folder every program shares, a file a master (\"\": the player's own).");
  integer(con, "hub_serve_master", &o.serve_master, 0, 65535,
          "A master run inside the hub on this UDP port (0: none).");
  integer(con, "hub_rendezvous", &o.rendezvous, 0, 65535,
          "A rendezvous run inside the hub on this UDP port (0: none).");
  text(con, "hub_ip", &o.ip,
       "The address the pages and services listen on; 127.0.0.1: this machine alone.");
  integer(con, "hub_port", &o.port, 0, 65535, "The UDP socket's port (0: any).");
  integer(con, "hub_http", &o.http, 0, 65535, "The web port (0: the game's own).");
  number(con, "hub_list_every", &o.list_s, 0.1, kAny, "Seconds between the masters' lists.");
  number(con, "hub_status_every", &o.status_s, 0.1, kAny, "Seconds between a node's status asks.");
  number(con, "hub_busy_every", &o.busy_s, 0.1, kAny, "... while a person plays there.");
  text(con, "hub_browse_master", &o.browse_masters,
       "The game's own masters, host:port words; shared: those the game's browser asks.");
  text(con, "hub_browse_server", &o.browse_servers,
       "Servers on the game's own status query, host:port words.");
  for (auto& [game, words] : o.browse_games) {  // one a game (main.hpp's seed_browse_games)
    text(con, "hub_browse_master_" + game, &words.masters,
         "One game's own masters, host:port words; shared: those that game's browser asks.");
    text(con, "hub_browse_server_" + game, &words.servers,
         "Servers of one game, on its own status query, host:port words.");
  }
  number(con, "hub_browse_every", &o.browse_s, 0.1, kAny, "Seconds between the browse's rounds.");
  text(con, "hub_archive", &o.archive, "The demo archive's folder (\"\": none).");
  text(con, "hub_demo_servers", &o.demo_servers,
       "A file of the servers' keys whose recordings the hub takes (\"\": none).");
  number(con, "hub_upload_max_mb", &o.upload_max_mb, 1, 4096,
         "The largest recording a server may send, in megabytes.");
  number(con, "hub_keep_gb", &o.keep_gb, 0, kAny, "The archive's size cap in gigabytes (0: none).");
  number(con, "hub_keep_days", &o.keep_days, 0, kAny,
         "The archive's age cap for untagged demos, in days (0: none).");
  text(con, "hub_accounts", &o.accounts, "The account service's folder (\"\": none).");
  integer(con, "hub_accounts_port", &o.accounts_port, 0, 65535,
          "The account service's UDP port (0: its own).");
  integer(con, "hub_season_days", &o.season_days, 1, 365, "The ranked ladders' season, in days.");
  text(con, "hub_trusted_servers", &o.trusted_servers,
       "A file of the servers' keys whose match reports count toward players' totals.");
  text(con, "hub_viewer", &o.viewer, "The game's web viewer's built files (\"\": none).");
  text(con, "hub_content", &o.content, "The game's content the maps' stills are drawn from.");
  text(con, "hub_stills", &o.stills, "The folder the maps' stills are kept in.");
  number(con, "hub_status", &o.status_line_s, 0.1, kAny, "Seconds between status lines.");
  text(con, "hub_servers", &o.servers,
       "Servers asked by hand, host:port words, a port range a port each; local: the game's own "
       "on this machine.");
  text(con, "hub_demos", &o.demos,
       "Folders whose recordings the archive takes where they lie; local: the game's own.");
  number(con, "hub_demos_every", &o.demos_every, 1, kAny,
         "Seconds between looks through the demo folders.");
  text(con, "hub_movies", &o.movies,
       "The one folder whose films (.ges, .gesz, or a video: .mp4, .m4v, .mov, .webm) the Movies "
       "page shows, of any game (\"\": none).");
  text(con, "hub_games", &o.games, "The games whose servers and demos are shown (\"\": all).");
  integer(con, "hub_relays", &o.relays, 0, 64,
          "TV nodes the hub may start at once on other relays' broadcasts (0: none).");
  integer(con, "hub_relay_port", &o.relay_port, 1, 65400,
          "Where those TV nodes start: each one takes two numbers from here.");
  number(con, "hub_relay_idle", &o.relay_idle_s, 10, kAny,
         "Seconds one of them runs with no viewer before it is stopped.");
  text(con, "hub_demo_relays", &o.demo_relays,
       "Relays whose recordings the Demos page lists, host:port words; browsed: also every relay a "
       "browsed server names.");
  number(con, "hub_demo_relays_every", &o.demo_relays_every, 10, kAny,
         "Seconds between reads of each relay's list of recordings.");
  integer(con, "hub_lock", &o.lock, 0, 1,
          "1: the game's files are sent locked, and only this hub's own pages get the keys.");
  integer(con, "hub_lock_maps", &o.lock_maps, 0, 100000,
          "How many maps' keys one visitor is given in an hour. 0: no limit.");
  integer(con, "hub_download", &o.download, 0, 2,
          "What the hub sends of a game. 0: nothing, visitors use their own copy; 1: everything "
          "it has; 2: only what is in hub_free, the rest from the visitor's own copy.");
  text(con, "hub_free", &o.free, "The folder of free content, laid out as hub_content.");
  // One a game the hub plays (main.hpp's seed_map_backends), the text the game reads.
  for (auto& [game, text_of_game] : o.map_backends) {
    const std::string name = game.empty() ? "hub_map_backends" : "hub_map_backends_" + game;
    text(con, name, &text_of_game,
         game.empty()
             ? "The game's web map sources: maps the hub lacks are fetched from them."
             : "The web map sources of one game: maps the hub lacks are fetched from them.");
  }
}

std::string hub_cfg_path(const std::vector<std::string>& args) {
  std::string path;
  for (const std::string& a : args)
    if (a.rfind("--cfg=", 0) == 0) path = a.substr(6);
  if (!path.empty()) return path;
  std::error_code ec;
  return fs::is_regular_file("hub.cfg", ec) ? "hub.cfg" : "";
}

bool load_hub_cfg(const std::string& path, HubOptions& o, std::string& error) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) {
    error = "hub.cfg: " + path + " is not there; next: check the path given to --cfg";
    return false;
  }
  cn::Console con(false);
  bind_hub_settings(con, o);
  run_file(con, path);
  for (const cn::Problem& pr : con.problems()) {
    if (pr.severity != cn::Problem::Severity::error) continue;
    error = (pr.where.file.empty() ? path : pr.where.file + ":" + std::to_string(pr.where.line)) +
            ": " + pr.what + (pr.next.empty() ? "" : " (" + pr.next + ")");
    return false;
  }
  o.cfg = path;
  return true;
}

void bind_hub_console(const HubSpec& spec, cn::Console& con, HubOptions& o) {
  seed_map_backends(spec, o);
  seed_browse_games(spec, o);
  bind_hub_settings(con, o);
}

void read_hub_settings(cn::Console& con, const std::vector<std::string>& args) {
  if (const std::string cfg = hub_cfg_path(args); !cfg.empty()) run_file(con, cfg);
  std::vector<std::string> line;
  for (const std::string& a : args) {
    if (!a.starts_with("--") || a.starts_with("--cfg")) continue;
    std::vector<std::string> set = as_setting(a);
    if (con.cvars().find(set[1]) != nullptr)
      line.insert(line.end(), std::make_move_iterator(set.begin()),
                  std::make_move_iterator(set.end()));
  }
  con.append_command_line(line);
  con.run();
}

std::string hub_cfg_trace(const HubSpec& spec, const std::vector<std::string>& args,
                          const std::string& name) {
  HubOptions o;
  cn::Console con(false);
  bind_hub_console(spec, con, o);
  read_hub_settings(con, args);
  std::string out;
  const auto say = [&](const std::string& l) { out += l + "\n"; };
  if (!name.empty()) {
    for (const std::string& l : cn::trace_setting(con, name)) say(l);
    return out;
  }
  for (const std::string& l : cn::trace_reads(con)) say(l);
  std::string folder = o.shared_folder;
  if (folder.empty() && spec.data_folder)
    folder = net::shared_servers_folder(spec.data_folder()).string();
  if (folder.empty()) return out;
  const net::SharedServers shared = net::read_shared_servers(folder, spec.shipped);
  size_t files = 0;
  for (const net::SharedServer& s : shared.all) files += s.shipped ? 0 : 1;
  say("Servers folder " + folder + ": " +
      (files == 0 ? std::string("no files.") : std::to_string(files) + " files read."));
  for (const net::SharedServer& s : shared.all)
    say("  " + (s.shipped ? "shipped" : s.file.string()) + ": " + s.address +
        (s.game.empty() ? "" : " (" + s.game + ")") + (s.ask ? "" : ", switched off"));
  for (const std::string& p : shared.problems) say("  " + p);
  return out;
}

bool hub_server_list(const HubSpec& spec, const std::string& words, std::vector<net::Address>& out,
                     std::string& error) {
  out.clear();
  std::vector<std::string> todo = words_of(words);
  for (size_t i = 0; i < todo.size(); i++) {
    const std::string w = todo[i];
    if (w == "local") {
      if (i < 64)  // the game's own words, once
        for (std::string& more : words_of(spec.local_servers)) todo.push_back(std::move(more));
      continue;
    }
    const size_t colon = w.rfind(':'), dash = w.rfind('-');
    int first = 0, last = 0;
    std::string host = w;
    if (colon != std::string::npos) {
      host = w.substr(0, colon);
      first = std::atoi(w.c_str() + colon + 1);
      last = dash != std::string::npos && dash > colon ? std::atoi(w.c_str() + dash + 1) : first;
    }
    if (first <= 0 || last < first || last > 65535 || last - first > 64) {
      error = "hub_servers: '" + w +
              "' is not host:port or host:first-last (up to 64 ports); next: write "
              "127.0.0.1:27500 or 127.0.0.1:27500-27505";
      return false;
    }
    for (int port = first; port <= last; port++) {
      std::vector<net::Address> one;
      if (!net::master_list(host + ":" + std::to_string(port), one, error)) {
        error.insert(0, "hub_servers: ");
        return false;
      }
      for (const net::Address& a : one)
        if (std::find(out.begin(), out.end(), a) == out.end()) out.push_back(a);
    }
  }
  return true;
}

std::vector<std::string> hub_demo_folders(const HubSpec& spec, const std::string& words) {
  std::vector<std::string> out;
  for (const std::string& w : words_of(words)) {
    if (w == "local") {
      if (spec.local_demos)
        for (const std::string& d : spec.local_demos()) out.push_back(d);
      continue;
    }
    out.push_back(w);
  }
  std::vector<std::string> once;
  for (std::string& d : out)
    if (std::find(once.begin(), once.end(), d) == once.end()) once.push_back(std::move(d));
  return once;
}

bool hub_game_list(const HubSpec& spec, const std::string& words, std::vector<std::string>& out,
                   std::string& error) {
  out.clear();
  for (const std::string& w : words_of(words)) {
    if (std::find(spec.games.begin(), spec.games.end(), w) == spec.games.end()) {
      std::string known;
      for (const std::string& g : spec.games) known += (known.empty() ? "" : " ") + g;
      error =
          "hub_games: '" + w + "' is no game this hub shows; next: name some of: " +
          (known.empty() ? std::string("(none: this hub has one game; leave it empty)") : known);
      return false;
    }
    if (std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
  }
  return true;
}

bool hub_download_ready(HubOptions& o, std::string& error) {
  if (o.download == 1) return true;
  std::error_code ec;
  if (o.download == 0) {
    if (o.archive.empty()) o.archive = "hub-archive";
    o.free = (fs::path(o.archive) / "free" / "none").string();
    fs::create_directories(o.free, ec);
    if (ec || !fs::is_empty(o.free, ec) || ec) {
      error =
          "hub_download 0: '" + o.free +
          "' is not an empty folder; next: empty it, or set hub_download 2 to send free content";
      return false;
    }
  }
  if (o.free.empty() || !fs::is_directory(o.free, ec)) {
    error = "hub_download 2: hub_free " +
            (o.free.empty() ? std::string("names no folder") : "'" + o.free + "' is not a folder") +
            "; next: name the folder your free content lies in, or set hub_download 0 to send none";
    return false;
  }
  // In full: a game reads some words as a place of its own ("local", the games on this machine).
  o.free = fs::absolute(o.free, ec).lexically_normal().string();
  o.content = o.free;
  o.stills = (fs::path(o.stills) / "free").string();
  for (auto& [game, sources] : o.map_backends) sources.clear();
  if (o.archive.empty()) return true;
  for (fs::directory_iterator it(fs::path(o.archive) / "free" / "content", ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code e2;
    if (it->path().extension() == ".txt") fs::remove(it->path(), e2);
  }
  return true;
}

std::string hub_download_warning(const HubOptions& o) {
  if (o.download != 1 || o.viewer.empty() || o.ip.rfind("127.", 0) == 0 || o.ip == "::1" ||
      o.ip == "[::1]")
    return "";
  return std::string("anybody who can open this hub is sent the game's own files") +
         (o.lock != 0 ? " (locked, which slows copying and does not stop it)" : ", unlocked") +
         "; if those are not yours to share, set hub_download 0, or hub_ip 127.0.0.1";
}

bool hub_shows(const HubSpec& spec, const std::vector<std::string>& games,
               const net::Status& record) {
  if (games.empty() || !spec.game_of) return true;
  std::string game;
  if (record.kind == net::NodeKind::tv) {
    // A TV node names its game only by the recording it carries, where that says which.
    const auto said = [&record](std::string_view key) -> std::string {
      for (const auto& [k, v] : record.keys)
        if (k == key) return v;
      return {};
    };
    game = said(net::kVariantKey);
    if (std::find(spec.games.begin(), spec.games.end(), game) == spec.games.end()) {
      if (said("*game").empty()) return true;  // it does not say: better shown than lost
      game = spec.game_of(record);
    }
  } else {
    game = spec.game_of(record);
  }
  return std::find(games.begin(), games.end(), game) != games.end();
}

}  // namespace ge::hub
