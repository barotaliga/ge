// A hub's process, defined: the flags, the sockets, the wall-clock loop and its status lines.
//
// ge:summary A hub's process defined: flags, sockets, the wall-clock loop, status lines
// ge:keywords hub hub_main flags loop wall-clock status archive inbox retention accounts-flag
// ge:keywords rendezvous-flag
// ge:skill net
// ge:test tests/hub_http_test.cpp
#include "hub/main.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>

#include "account/host.hpp"
#include "hub/archive.hpp"
#include "hub/browse.hpp"
#include "hub/browses.hpp"
#include "hub/config.hpp"
#include "hub/content.hpp"
#include "hub/demo_folders.hpp"
#include "hub/finer.hpp"
#include "hub/games.hpp"
#include "hub/http.hpp"
#include "hub/lock.hpp"
#include "hub/map_backends.hpp"
#include "hub/movies.hpp"
#include "hub/pick_window.hpp"
#include "hub/poller.hpp"
#include "hub/relay_demos.hpp"
#include "hub/relays.hpp"
#include "hub/stills.hpp"
#include "hub/watch.hpp"
#include "net/address.hpp"
#include "net/master.hpp"
#include "net/rendezvous.hpp"
#include "net/shared_servers.hpp"
#include "net/transport.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

// The address a person opens the hub at: a hub bound to every address is `localhost` on this
// machine, the host a browser counts as secure (http.hpp, local_host).
std::string page_at(const std::string& bound) {
  const std::string local = local_host(bound);
  return local.empty() ? bound : local;
}

std::string join_words(const std::vector<std::string>& words) {
  std::string out;
  for (const std::string& w : words) out += (out.empty() ? "" : " ") + w;
  return out;
}

bool number(const std::string& v, double& out) {
  char* end = nullptr;
  out = std::strtod(v.c_str(), &end);
  return !v.empty() && end && *end == 0 && out >= 0;
}

}  // namespace

void seed_map_backends(const HubSpec& spec, HubOptions& out) {
  if (spec.games.empty()) out.map_backends.try_emplace("");
  for (const std::string& g : spec.games) out.map_backends.try_emplace(g);
}

void seed_browse_games(const HubSpec& spec, HubOptions& out) {
  for (size_t i = 0; i < spec.plays.size(); i++) {
    if (!spec.plays[i].browse.status) continue;
    out.browse_games.try_emplace(spec.plays[i].id,
                                 HubOptions::BrowseWords{i == 0 ? "" : "shared", ""});
  }
}

bool hub_options(const std::vector<std::string>& args, HubOptions& out, std::string& error) {
  for (const std::string& a : args) {
    if (a == "--help" || a == "-h") {
      out.help = true;
      continue;
    }
    const size_t eq = a.find('=');
    const std::string key = a.substr(0, eq),
                      value = eq == std::string::npos ? "" : a.substr(eq + 1);
    double d = 0;
    bool ok = true;
    if (key == "--serve-master") {
      ok = value.empty() || (number(value, d) && d >= 1 && d <= 65535 && d == static_cast<int>(d));
      out.serve_master = value.empty() ? gn::kMasterPort : static_cast<int>(d);
    } else if (key == "--rendezvous") {
      ok = value.empty() || (number(value, d) && d >= 1 && d <= 65535 && d == static_cast<int>(d));
      out.rendezvous = value.empty() ? gn::kRendezvousPort : static_cast<int>(d);
    } else if (key == "--master") {
      out.masters = value;
    } else if (key == "--ip") {
      out.ip = value;
    } else if (key == "--port" || key == "--http") {
      ok = number(value, d) && d <= 65535 && d == static_cast<int>(d);
      (key == "--port" ? out.port : out.http) = static_cast<int>(d);
    } else if (key == "--list-every") {
      ok = number(value, out.list_s) && out.list_s > 0;
    } else if (key == "--status-every") {
      ok = number(value, out.status_s) && out.status_s > 0;
    } else if (key == "--busy-every") {
      ok = number(value, out.busy_s) && out.busy_s > 0;
    } else if (key == "--browse-master") {
      out.browse_masters = value;
    } else if (key == "--browse-server") {
      out.browse_servers = value;
    } else if (key.starts_with("--browse-master-")) {
      out.browse_games[key.substr(16)].masters = value;
      ok = key.size() > 16;
    } else if (key.starts_with("--browse-server-")) {
      out.browse_games[key.substr(16)].servers = value;
      ok = key.size() > 16;
    } else if (key == "--browse-every") {
      ok = number(value, out.browse_s) && out.browse_s > 0;
    } else if (key == "--archive") {
      out.archive = value;
      ok = !value.empty();
    } else if (key == "--accounts") {
      out.accounts = value;
      ok = !value.empty();
    } else if (key == "--trusted-servers") {
      out.trusted_servers = value;
      ok = !value.empty();
    } else if (key == "--demo-servers") {
      out.demo_servers = value;
      ok = !value.empty();
    } else if (key == "--upload-max-mb") {
      ok = number(value, out.upload_max_mb) && out.upload_max_mb >= 1 && out.upload_max_mb <= 4096;
    } else if (key == "--accounts-port") {
      ok = number(value, d) && d >= 1 && d <= 65535 && d == static_cast<int>(d);
      out.accounts_port = static_cast<int>(d);
    } else if (key == "--season-days") {
      ok = number(value, d) && d >= 1 && d <= 365 && d == static_cast<int>(d);
      out.season_days = static_cast<int>(d);
    } else if (key == "--viewer") {
      out.viewer = value;
      ok = !value.empty();
    } else if (key == "--content") {
      out.content = value;
      ok = !value.empty();
    } else if (key == "--stills") {
      out.stills = value;
      ok = !value.empty();
    } else if (key == "--keep-gb") {
      ok = number(value, out.keep_gb);
    } else if (key == "--keep-days") {
      ok = number(value, out.keep_days);
    } else if (key == "--server") {
      out.servers = value;
    } else if (key == "--demos") {
      out.demos = value;
    } else if (key == "--demos-every") {
      ok = number(value, out.demos_every) && out.demos_every >= 1;
    } else if (key == "--movies") {
      out.movies = value;
    } else if (key == "--games") {
      out.games = value;
    } else if (key == "--relays") {
      ok = number(value, d) && d >= 0 && d <= 64 && d == static_cast<int>(d);
      out.relays = static_cast<int>(d);
    } else if (key == "--relay-port") {
      ok = number(value, d) && d >= 1 && d <= 65400 && d == static_cast<int>(d);
      out.relay_port = static_cast<int>(d);
    } else if (key == "--relay-idle") {
      ok = number(value, out.relay_idle_s) && out.relay_idle_s >= 10;
    } else if (key == "--demo-relays") {
      out.demo_relays = value;
    } else if (key == "--demo-relays-every") {
      ok = number(value, out.demo_relays_every) && out.demo_relays_every >= 10;
    } else if (key == "--map-backends") {
      out.map_backends[""] = value;
    } else if (key.rfind("--map-backends-", 0) == 0 && key.size() > 15) {
      out.map_backends[key.substr(15)] = value;
    } else if (key == "--lock") {
      ok = value == "0" || value == "1";
      out.lock = value == "1" ? 1 : 0;
    } else if (key == "--lock-maps") {
      double n = 0;
      ok = number(value, n) && n >= 0 && n <= 100000;
      out.lock_maps = static_cast<int>(n);
    } else if (key == "--download") {
      ok = value == "0" || value == "1" || value == "2";
      if (ok) out.download = value[0] - '0';
    } else if (key == "--free") {
      out.free = value;
    } else if (key == "--cfg") {
      continue;  // read before the flags (config.hpp)
    } else if (key == "--shared-servers") {
      out.shared_folder = value;
    } else if (key == "--cfg-trace") {
      out.trace = true;
      out.trace_name = value;
    } else if (key == "--for") {
      ok = number(value, out.for_s);
    } else if (key == "--status") {
      ok = number(value, out.status_line_s) && out.status_line_s > 0;
    } else {
      error = "unknown flag '" + a + "'; next: --help lists the flags";
      return false;
    }
    if (!ok) {
      error = "flag ";
      error += key;
      error += " needs a number in range, not '";
      error += value;
      error += "'; next: --help";
      return false;
    }
  }
  return true;
}

std::vector<std::string> hub_shared_masters(const HubSpec& spec, HubOptions& o) {
  if (o.shared_folder.empty() && spec.data_folder)
    o.shared_folder = gn::shared_servers_folder(spec.data_folder()).string();
  bool named = gn::names_shared(o.masters) || gn::names_shared(o.browse_masters);
  for (const auto& [id, words] : o.browse_games) named = named || gn::names_shared(words.masters);
  if (!named) return {};
  gn::SharedServers folder = gn::read_shared_servers(o.shared_folder, spec.shipped);
  gn::SharedWant want;
  want.community = true;
  o.masters = gn::expand_shared(o.masters, gn::shared_addresses(folder, want));
  want.community = false;
  // One game's masters: what its own install names, then the folder's of that game.
  const auto masters_of = [&](const HubGame& g, const std::string& folder_name) {
    std::vector<std::string> own;
    if (!g.browse.status) return own;
    if (g.known_masters) own = g.known_masters();
    want.game = folder_name;
    for (std::string& a : gn::shared_addresses(folder, want)) own.push_back(std::move(a));
    std::erase_if(own, [](const std::string& a) { return a.find("://") != std::string::npos; });
    return own;
  };
  const std::vector<HubGame> plays = hub_plays(spec);
  for (size_t i = 0; i < plays.size(); i++) {
    const HubGame& g = plays[i];
    const auto words = o.browse_games.find(g.id);
    const bool own = words != o.browse_games.end() && gn::names_shared(words->second.masters);
    if (!own && !(i == 0 && gn::names_shared(o.browse_masters))) continue;
    const std::vector<std::string> masters =
        masters_of(g, spec.plays.empty() ? spec.browse_game : g.id);
    if (i == 0) o.browse_masters = gn::expand_shared(o.browse_masters, masters);
    if (own) words->second.masters = gn::expand_shared(words->second.masters, masters);
  }
  return std::move(folder.problems);
}

bool hub_has_work(const HubOptions& out, std::string& error) {
  if (!out.masters.empty() || out.help || out.serve_master != 0 || !out.browse_masters.empty() ||
      !out.browse_servers.empty() || !out.accounts.empty() || out.rendezvous != 0 ||
      !out.archive.empty() || !out.servers.empty() || !out.demos.empty() ||
      !out.demo_relays.empty() || (!out.movies.empty() && out.movies != HubOptions{}.movies))
    return true;
  for (const auto& [id, words] : out.browse_games)
    if (!words.masters.empty() || !words.servers.empty()) return true;
  error =
      "nothing to read; next: pass --master=<host:port> (several: comma-separated), or "
      "--serve-master to run one here, or --server=local for the servers on this machine, or "
      "--browse-master for the game's own, or --archive=<dir> alone for a hub of demos and runs "
      "(each is also a hub.cfg setting: --help)";
  return false;
}

std::string hub_help(const HubSpec& spec) {
  return spec.game +
         "'s hub: every live server and broadcast its masters list, and its demos, as web pages "
         "and a JSON API.\n"
         "  --master=<host:port,...>  the masters to read (port 27900 when none is given); shared "
         "(the default) those of the servers folder\n"
         "  --shared-servers=<dir>    the servers folder every program shares, a file a master "
         "(default: the player's own, " +
         (spec.data_folder ? gn::shared_servers_folder(spec.data_folder()).string()
                           : std::string("which this game has none of")) +
         ")\n"
         "  --serve-master[=<port>]   run the master here too (port 27900 by default)\n"
         "  --ip=<address>            where the pages and services listen (default 0.0.0.0)\n"
         "  --port=<n>                the UDP socket's port (default any)\n"
         "  --http=<n>                the web port (default " +
         std::to_string(spec.http_port) +
         ")\n"
         "  --list-every=<s>          the masters' lists this often (default 60)\n"
         "  --status-every=<s>        each node's status this often (default 30)\n"
         "  --busy-every=<s>          ... while a human plays there (default 4)\n"
         "  --browse-master=<h:p,...> the game's own masters, read by its own status query" +
         std::string(spec.browse.status || !spec.plays.empty() ? "" : " (this game has none)") +
         "\n"
         "  --browse-server=<h:p,...> servers on the game's own status query, named by hand\n" +
         (spec.plays.empty()
              ? std::string()
              : std::string(
                    "  --browse-master-<game>=, --browse-server-<game>=  the same for one of its "
                    "games (default shared: every game's own are read)\n")) +
         "  --browse-every=<s>        the browse's refresh (default 30)\n"
         "  --archive=<dir>           keep demos there: replay files (and a game's runs, input "
         "logs) dropped in <dir>/inbox are taken\n"
         "  --demo-servers=<file>     be a demo master: take the recordings of the servers whose "
         "keys the file lists, one a line: <key> <name> [uploads an hour] [megabytes a day] "
         "(needs --archive; the file is read again when it changes)\n"
         "  --upload-max-mb=<n>       the largest recording taken (default 64)\n"
         "  --keep-gb=<n>             the archive's size cap, oldest untagged first (default "
         "none)\n"
         "  --keep-days=<n>           the archive's age cap for untagged demos (default none)\n"
         "  --rendezvous[=<port>]     run the rendezvous here (default port 3478): hosts behind "
         "home routers register, players join them by id, STUN, and a relay when no hole opens\n"
         "  --accounts=<dir>          run the account service here: the store and its key in "
         "<dir> (docs/accounts.md)\n"
         "  --accounts-port=<n>       the account service's UDP port (default 27901)\n"
         "  --season-days=<n>         the ranked ladders' season, after which its champions are "
         "kept and the season ratings start again (default 14)\n"
         "  --trusted-servers=<file>  game servers' keys, one a line, whose match reports count "
         "toward players' totals\n"
         "  --viewer=<dir>            serve the game's web viewer from <dir> (the build's "
         "<game>_viewer folder) on the Watch and Demo pages\n"
         "  --content=<dir>           the game's content (its installed games' folders): each "
         "live match's card shows its map from the map's own intermission view, under its board "
         "in the game's charset\n"
         "  --stills=<dir>            keep the maps' pictures there (default hub-stills); a "
         "changed map or a new build draws them again\n"
         "  --server=<h:p,...>        servers asked by hand, no master between; a port range "
         "asks each (127.0.0.1:27500-27505); local: the game's own on this machine (default "
         "local; \"\" none)\n"
         "  --demos=<dir,...>         folders whose recordings the archive takes where they lie; "
         "local: where the game keeps a player's own (default local; \"\" none; with no "
         "--archive they are kept in hub-archive)\n"
         "  --demos-every=<s>         how often those folders are looked through (default 10)\n"
         "  --movies=<dir>            the one folder whose films (.ges, .gesz, or a video: .mp4, "
         ".m4v, .mov, .webm) the Movies page shows, of any game; a film's poster and words lie "
         "beside it (default hub-movies; \"\" none)\n"
         "  --games=<id ...>          the games whose servers and demos are shown" +
         (spec.games.empty() ? std::string(" (this hub has one)")
                             : " (" + join_words(spec.games) + "; default all)") +
         "\n"
         "  --relays=<n>              TV nodes the hub may start at once on the broadcasts of "
         "relays the game's own servers name, so a visitor watches them in the page (default 4; "
         "0 none)\n"
         "  --relay-port=<n>          where those TV nodes start, two numbers each (default "
         "27970)\n"
         "  --relay-idle=<s>          one of them with no viewer this long is stopped (default "
         "120)\n"
         "  --demo-relays=<h:p ...>   relays whose recordings the Demos page lists (their HTTP "
         "list on the stream port), fetched into the archive when watched; browsed: also every "
         "relay a browsed server names (default none)\n"
         "  --demo-relays-every=<s>   how often each relay's list is read (default 300, at least "
         "10)\n"
         "  --map-backends" +
         (spec.games.empty() ? std::string() : std::string("-<game>")) +
         "=<text>   the game's web map sources, as the game reads them: a map a page needs and "
         "the hub lacks is fetched from them into the viewer's folder (needs --viewer)\n"
         "  --lock=<0|1>              send the game's files locked, the keys only to this hub's "
         "own pages (default 1; it slows copying, it cannot stop it)\n"
         "  --lock-maps=<n>           how many maps' keys one visitor is given in an hour (default "
         "40; 0 no limit)\n"
         "  --download=<0|1|2>        what is sent of a game: 0 nothing, 1 everything here "
         "(default), "
         "2 only what lies in --free; the rest from each visitor's own copy of the game\n"
         "  --free=<dir>              the folder of free content, laid out as --content\n"
         "  --cfg=<file>              the settings file read first (default hub.cfg in the "
         "folder the hub starts in): each flag is a setting there, hub_ and the name with _ for "
         "- (hub_http 28080), the flags winning\n"
         "  --cfg-trace[=<setting>]   say which settings files were read, or every place that set "
         "one setting and which is in force, and stop\n"
         "  --status=<s>              a status line this often (default 60)\n"
         "  --for=<s>                 stop after this long (default 0: run until killed)\n"
         "Then open http://<ip>:<http>/ in a browser (http://localhost:<http>/ on this machine: a "
         "browser draws the game only on a secure page, https or localhost); GET /v1 lists the "
         "API's paths.\n";
}

int hub_main(int argc, char** argv, const HubSpec& spec) {
  std::vector<std::string> args(argv + 1, argv + argc);
  HubOptions o;
  std::string error;
  seed_browse_games(spec, o);
  seed_map_backends(spec, o);  // each game's hub_map_backends_<game> setting exists for hub.cfg
  // hub.cfg first (config.hpp), then the flags over it.
  const std::string cfg = hub_cfg_path(args);
  bool ok = (cfg.empty() || load_hub_cfg(cfg, o, error)) && hub_options(args, o, error);
  if (ok && o.trace) {
    std::fputs(hub_cfg_trace(spec, args, o.trace_name).c_str(), stdout);
    return 0;
  }
  const bool with_shared = gn::names_shared(o.masters);
  if (ok) {
    for (const std::string& line : hub_shared_masters(spec, o))
      std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), line.c_str());
    ok = hub_has_work(o, error);
  }
  if (!ok) {
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    return 1;
  }
  if (o.help) {
    std::fputs(hub_help(spec).c_str(), stdout);
    return 0;
  }
  if (!o.cfg.empty()) std::printf("%s_hub: settings from %s\n", spec.id.c_str(), o.cfg.c_str());
  PollerConfig pc;
  std::vector<std::string> games;
  if (!hub_server_list(spec, o.servers, pc.servers, error) ||
      !hub_game_list(spec, o.games, games, error)) {
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    return 1;
  }
  // The games shown: a record or a demo of another is passed by (config.hpp's `hub_games`).
  const auto shown_game = [games](const std::string& g) {
    return std::find(games.begin(), games.end(), g) != games.end();
  };
  if (!games.empty() && spec.game_of)
    pc.shown = [&spec, games](const gn::Status& st) { return hub_shows(spec, games, st); };
  DemoFolders folders;
  folders.dirs = hub_demo_folders(spec, o.demos);
  if (!folders.dirs.empty() && o.archive.empty()) o.archive = "hub-archive";
  // THE RELAYS' RECORDINGS (relay_demos.hpp): only for a game that packs its own recordings.
  RelayDemosConfig rdc;
  if (!relay_demo_words(o.demo_relays, rdc, error)) {
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    return 1;
  }
  rdc.every_us = static_cast<int64_t>(o.demo_relays_every * 1e6);
  bool relay_demos_on = !rdc.relays.empty() || rdc.browsed;
  if (relay_demos_on && (!spec.demo_pack || spec.demo_endings.empty())) {
    std::fprintf(stderr,
                 "%s_hub: hub_demo_relays: %s packs none of its own recordings, so the relays' "
                 "lists are not read\n",
                 spec.id.c_str(), spec.game.c_str());
    relay_demos_on = false;
  }
  if (relay_demos_on && o.archive.empty()) o.archive = "hub-archive";
  Lock lock;
  if (!hub_download_ready(o, error) || (o.lock != 0 && !lock.open(o.archive, error))) {
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    return 1;
  }
  if ((o.masters.empty() || with_shared) && o.serve_master)
    o.masters += " 127.0.0.1:" + std::to_string(o.serve_master);
  // A master that does not resolve is said and left out, as below: the hub starts offline.
  for (const std::string& line : browse_words(o.masters, pc.masters))
    std::fprintf(stderr, "%s_hub: hub_master: %s\n", spec.id.c_str(), line.c_str());
  pc.protocol = spec.protocol;
  pc.list_us = static_cast<int64_t>(o.list_s * 1e6);
  pc.status_us = static_cast<int64_t>(o.status_s * 1e6);
  pc.busy_us = static_cast<int64_t>(o.busy_s * 1e6);
  gn::Address udp_at, http_at;
  const uint16_t http_port = static_cast<uint16_t>(o.http ? o.http : spec.http_port);
  if (!gn::parse_address(o.ip + ":" + std::to_string(o.port), udp_at) ||
      !gn::parse_address(o.ip + ":" + std::to_string(http_port), http_at)) {
    std::fprintf(stderr, "%s_hub: --ip '%s' is not an address; next: pass --ip=0.0.0.0\n",
                 spec.id.c_str(), o.ip.c_str());
    return 1;
  }
  // `hub_ip` says who may open the pages and the services here, never whom the hub may ask.
  const bool kept_here = loopback(http_at);
  udp_at = asking_from(udp_at);
  gn::Transport udp;
  if (!gn::open_udp_transport(udp, udp_at, &error)) {
    std::fprintf(stderr, "%s_hub: cannot open UDP on %s: %s; next: pass another --port\n",
                 spec.id.c_str(), gn::to_string(udp_at).c_str(), error.c_str());
    return 1;
  }
  Browses browses;
  std::vector<std::string> browse_said;
  const bool browses_ok =
      browses_open(browses, spec, o, games, pc.max_nodes, udp_at, 0, browse_said, error);
  for (const std::string& line : browse_said)
    std::printf("%s_hub: %s\n", spec.id.c_str(), line.c_str());
  if (!browses_ok) {
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    gn::close_transport(udp);
    return 1;
  }
  const bool browsing = !browses.games.empty();
  const auto close_udp = [&] {
    gn::close_transport(udp);
    browses_close(browses);
  };
  gn::Transport master_port;
  gn::Master master;
  if (o.serve_master) {
    gn::Address master_at;
    if (!gn::parse_address(o.ip + ":" + std::to_string(o.serve_master), master_at) ||
        !gn::open_udp_transport(master_port, master_at, &error)) {
      std::fprintf(stderr,
                   "%s_hub: cannot run the master on port %d: %s; next: pass another "
                   "--serve-master port\n",
                   spec.id.c_str(), o.serve_master, error.c_str());
      close_udp();
      return 1;
    }
    gn::master_init(master, gn::MasterConfig{}, master_port);
  }
  // The rendezvous: its own port beside the master's (the relays' ports are the system's).
  gn::Transport rendezvous_port;
  gn::Rendezvous rendezvous;
  if (o.rendezvous) {
    gn::Address rendezvous_at;
    if (!gn::parse_address(o.ip + ":" + std::to_string(o.rendezvous), rendezvous_at) ||
        !gn::open_udp_transport(rendezvous_port, rendezvous_at, &error)) {
      std::fprintf(stderr,
                   "%s_hub: cannot run the rendezvous on port %d: %s; next: pass another "
                   "--rendezvous port\n",
                   spec.id.c_str(), o.rendezvous, error.c_str());
      close_udp();
      if (o.serve_master) gn::close_transport(master_port);
      return 1;
    }
    gn::RendezvousConfig rc;
    rc.seed = gn::os_entropy();
    gn::rendezvous_init(rendezvous, rc, rendezvous_port);
    std::printf("%s_hub: rendezvous on %s (STUN, joins by id, relays)\n", spec.id.c_str(),
                gn::to_string(rendezvous_at).c_str());
  }
  const auto close_rendezvous = [&] {
    if (!o.rendezvous) return;
    gn::rendezvous_close(rendezvous);
    gn::close_transport(rendezvous_port);
  };
  const auto unix_us = [] {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  };
  ge::account::Host accounts;
  if (!o.accounts.empty()) {
    gn::Address accounts_at;
    const int port = o.accounts_port ? o.accounts_port : ge::account::kAccountPort;
    std::vector<gn::Key> trusted;
    if ((!o.trusted_servers.empty() &&
         !ge::account::load_trusted(o.trusted_servers, trusted, error)) ||
        !gn::parse_address(o.ip + ":" + std::to_string(port), accounts_at) ||
        !ge::account::host_open(accounts, o.accounts, accounts_at, ge::account::HashCost{},
                                unix_us(), error, trusted, o.season_days)) {
      std::fprintf(stderr, "%s_hub: --accounts: %s\n", spec.id.c_str(), error.c_str());
      close_rendezvous();
      close_udp();
      if (o.serve_master) gn::close_transport(master_port);
      return 1;
    }
    if (!accounts.warning.empty()) {
      std::fprintf(stderr, "%s_hub: --accounts: %s\n", spec.id.c_str(), accounts.warning.c_str());
    }
    std::printf(
        "%s_hub: accounts in %s, %zu held, service on %s, key %s; %zu match reports, "
        "%zu trusted servers\n",
        spec.id.c_str(), o.accounts.c_str(), accounts.svc.store.accounts.size(),
        gn::to_string(accounts_at).c_str(),
        gn::key_to_hex(ge::account::service_key(accounts.svc)).c_str(),
        accounts.svc.matches.kept.size(), trusted.size());
  }
  const auto close_accounts = [&] { ge::account::host_close(accounts); };
  HttpServer http;
  if (!http_open(http, http_at, error)) {
    close_accounts();
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
    close_rendezvous();
    close_udp();
    if (o.serve_master) gn::close_transport(master_port);
    return 1;
  }
  using clock = std::chrono::steady_clock;
  const clock::time_point start = clock::now();
  const auto now_us = [&] {
    return std::chrono::duration_cast<std::chrono::microseconds>(clock::now() - start).count();
  };
  Archive archive;
  if (!o.archive.empty()) {
    archive.run_row = spec.run_row;  // a game that keeps runs as input logs reads them
    archive.plays = spec.demo_game;
    if (!games.empty() && spec.demo_game)
      archive.shown = [shown_game, of = spec.demo_game](const DemoRow& r) {
        return shown_game(of(r));
      };
    if (!archive_open(archive, o.archive, error)) {
      std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
      close_accounts();
      http_close(http);
      close_rendezvous();
      close_udp();
      if (o.serve_master) gn::close_transport(master_port);
      return 1;
    }
    http.archive = &archive;
    http.store = &archive;
    std::printf("%s_hub: archive %s: %zu demos, %.1f MB\n", spec.id.c_str(), o.archive.c_str(),
                archive.rows.size(), static_cast<double>(archive.bytes) / 1e6);
  }
  for (const std::string& d : folders.dirs)
    std::printf("%s_hub: demos taken from %s as they are recorded\n", spec.id.c_str(), d.c_str());
  if (!pc.servers.empty())
    std::printf("%s_hub: asking %zu servers by hand (hub_servers %s)\n", spec.id.c_str(),
                pc.servers.size(), o.servers.c_str());
  if (!games.empty())
    std::printf("%s_hub: showing the games %s\n", spec.id.c_str(), o.games.c_str());
  // THE DEMO MASTER (upload.hpp): the servers whose recordings are taken, read again when the
  // file changes.
  Uploads uploads;
  std::filesystem::file_time_type uploads_seen{};
  const auto read_uploads = [&](bool first) {
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(o.demo_servers, ec);
    if (!first && (ec || t == uploads_seen)) return true;
    uploads_seen = t;
    if (!load_upload_servers(o.demo_servers, uploads, error)) {
      std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), error.c_str());
      return false;
    }
    std::printf("%s_hub: demo master: %zu servers may send their recordings to /v1/upload\n",
                spec.id.c_str(), uploads.servers.size());
    std::fflush(stdout);
    return true;
  };
  if (!o.demo_servers.empty()) {
    if (o.archive.empty() || !read_uploads(true)) {
      if (o.archive.empty())
        std::fprintf(stderr, "%s_hub: --demo-servers needs --archive=<dir> to keep them in\n",
                     spec.id.c_str());
      close_accounts();
      http_close(http);
      close_rendezvous();
      close_udp();
      if (o.serve_master) gn::close_transport(master_port);
      return 1;
    }
    uploads.config.max_bytes = static_cast<int64_t>(o.upload_max_mb * 1048576.0);
    uploads.log_path = o.archive + "/uploads.log";
    http.uploads = &uploads;
  }
  if (accounts.open) http.accounts = &accounts.svc;  // the Account page works its store
  HubSpec site_spec = spec;
  site_spec.stats = accounts.open;  // the pages link the Leaders page
  site_spec.results = browsing;     // ... and the classic servers' Results
  http.content = o.content;
  std::unique_ptr<Stills> stills, picks;
  const auto turn = std::make_shared<std::mutex>();  // the two draw one at a time
  if (!o.content.empty() && spec.stills.render) {
    StillsConfig sc;
    sc.cache = o.stills;
    sc.content = o.content;
    sc.turn = turn;
    for (const std::string& game : spec.games)
      if (!games.empty() && std::find(games.begin(), games.end(), game) == games.end())
        sc.left_out.push_back(game);
    stills = std::make_unique<Stills>(spec.stills, sc);
    http.stills = stills.get();
    // The games' finer letters are begun now, not at the first visit.
    for (const std::string& game : spec.games) stills->skin(game);
    std::printf("%s_hub: map stills from %s, kept in %s\n", spec.id.c_str(), o.content.c_str(),
                o.stills.c_str());
  } else if (!o.content.empty() && spec.plays.empty()) {
    std::printf("%s_hub: this build draws no map stills (--content ignored)\n", spec.id.c_str());
  }
  if (!o.content.empty() && spec.setting_pictures.draw) {
    picks = std::make_unique<Stills>(
        pick_hooks(spec.setting_pictures),
        pick_config((std::filesystem::path(o.stills) / "settings").string(), o.content, turn));
    http.picks = picks.get();
  }
  if (!o.viewer.empty()) {
    http.viewer_dir = o.viewer;
    Site site;
    site.viewer_dir = o.viewer;
    if (viewer_built(site, spec) || player_built(site, spec))
      std::printf("%s_hub: viewer files from %s\n", spec.id.c_str(), o.viewer.c_str());
    else
      std::printf(
          "%s_hub: no viewer in %s, so no page draws the game; next: put the build's viewer there, "
          "or name its folder (hub_viewer)\n",
          spec.id.c_str(), o.viewer.c_str());
  }
  // THE SEVERAL GAMES' OWN FILES (games.hpp), opened on a thread of their own: --content is handed
  // on as it is, a folder or a word the game knows.
  Games several;
  const bool free = o.download != 1;
  several.start(spec, games, o.content, free ? "" : o.viewer, true, free);
  if (free) http.free_dir = o.free;
  if (o.lock != 0) {
    lock.viewer_dir = o.viewer;
    lock.maps_an_hour = o.lock_maps;
    http.lock = &lock;
  }
  if (const std::string line = hub_download_warning(o); !line.empty())
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), line.c_str());
  if (!several.list().empty()) http.games = &several;
  // THE PACKS' FINER FILES (finer.hpp), kept with the packs: after `several`, whose files the game
  // makes them of.
  std::unique_ptr<Finer> finer;
  if (!free && spec.finer_files && !o.archive.empty() && !o.viewer.empty()) {
    finer = std::make_unique<Finer>(spec, o.archive);
    http.finer = finer.get();
  }
  // MAPS THE HUB LACKS (map_backends.hpp): each game's sources handed over, its folder made.
  for (const auto& [game, text] : o.map_backends) {
    if (text.empty()) continue;
    if (!spec.map_backends) {
      std::fprintf(stderr, "%s_hub: %s fetches no maps; hub_map_backends left out\n",
                   spec.id.c_str(), spec.game.c_str());
      break;
    }
    std::printf("%s_hub: maps the hub lacks%s fetched into %s\n", spec.id.c_str(),
                game.empty() ? "" : (" of " + game).c_str(), fetched_dir(o.viewer, game).c_str());
    if (stills && spec.stills.also_read)  // ... and their pictures drawn from there
      spec.stills.also_read(game, fetched_dir(o.viewer, game));
  }
  for (const std::string& line : map_backends_start(spec, o.map_backends, o.viewer))
    std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), line.c_str());
  Movies movies;  // the films' one folder (movies.hpp)
  movies.dir = o.movies;
  if (!o.archive.empty()) movies.live.packs = o.archive + "/films";
  http.movies = &movies;
  const auto look_at_movies = [&](int64_t at_s) {
    const bool was = movies.there, changed = movies_scan(movies, at_s);
    site_spec.movies = movies.there;  // the bar links the page while the folder is there
    for (const std::string& line : movies.said)
      std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), line.c_str());
    movies.said.clear();
    if (movies.there && (changed || !was)) {
      std::printf("%s_hub: %zu movies in %s\n", spec.id.c_str(), movies.list.size(),
                  o.movies.c_str());
      std::fflush(stdout);
    }
  };
  if (!o.movies.empty() && o.movies != HubOptions{}.movies && !std::filesystem::exists(o.movies))
    std::fprintf(stderr,
                 "%s_hub: hub_movies: there is no folder %s yet; next: make it, the Movies page "
                 "shows when it is there\n",
                 spec.id.c_str(), o.movies.c_str());
  const auto unix_s = [] {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  };
  int64_t next_archive = 0, next_folders = 0, next_movies = 0;
  Poller p;
  poller_init(p, pc, 0);
  if (browsing) http.results = &browses.results;
  // THE HUB'S OWN RELAYS (relays.hpp): only where the game's own servers are read and the game
  // can carry another relay's broadcast.
  RelayDemos relay_demos;
  if (relay_demos_on) {
    relay_demos_init(relay_demos, rdc, spec.demo_endings, 0);
    http.relay_demos = &relay_demos;
    std::printf("%s_hub: the recordings of %zu relays listed%s, read every %.0f s\n",
                spec.id.c_str(), rdc.relays.size(),
                rdc.browsed ? ", and of every relay a browsed server names" : "",
                o.demo_relays_every);
  }
  Relays relays;
  MapsAhead ahead;
  if (browsing && o.relays > 0 && spec.relay_args && !spec.relay_program.empty()) {
    RelayConfig rc;
    rc.most = o.relays;
    rc.first_port = o.relay_port;
    rc.idle_us = static_cast<int64_t>(o.relay_idle_s * 1e6);
    if (kept_here) rc.bind = o.ip;
    rc.program = ge::server::program_path(ge::server::self_dir(argv[0]), spec.relay_program);
    relays_init(relays, rc, spec);
    std::printf("%s_hub: up to %d relays' broadcasts carried by %s on ports from %d\n",
                spec.id.c_str(), o.relays, rc.program.c_str(), o.relay_port);
  }
  // The paths the process answers itself: the relays' recordings, then a server's Watch page before
  // it has a broadcast (with no relays it says so: every card opens something).
  http.relays = true;
  http.own = [&](std::string_view target, int64_t at_us, Answer& out) {
    return (relay_demos_on && relay_demo_answer(relay_demos, site_spec, target, at_us, out)) ||
           relay_answer(relays, p, site_spec, target, at_us, out, http.stills);
  };
  std::printf("%s_hub: reading %zu master(s) and %zu games' own, serving http://%s/\n",
              spec.id.c_str(), pc.masters.size(), browses.games.size(),
              page_at(gn::to_string(http_at)).c_str());
  if (kept_here)
    std::printf(
        "%s_hub: only this machine can open it (hub_ip %s); servers elsewhere are still asked\n",
        spec.id.c_str(), o.ip.c_str());
  std::fflush(stdout);
  int64_t next_line = static_cast<int64_t>(o.status_line_s * 1e6);
  // The relays started and stopped, and the maps fetched, each one line in the log.
  const auto say_events = [&](int64_t now) {
    std::vector<std::string> lines = map_fetch_lines(spec, now);
    lines.insert(lines.begin(), relays.said.begin(), relays.said.end());
    relays.said.clear();
    for (std::string& line : several.take_said()) lines.push_back(std::move(line));
    for (std::string& line : poller_silent(p)) lines.push_back(std::move(line));
    if (finer)
      for (std::string& line : finer->take_said()) lines.push_back(std::move(line));
    for (const std::string& line : lines)
      std::printf("%s_hub: %s\n", spec.id.c_str(), line.c_str());
    if (!lines.empty()) std::fflush(stdout);
  };
  std::unordered_set<std::string> packed;  // demos whose content pack is made or failed
  std::unordered_set<std::string> linked;  // demos joined to their match (matches_link_demo)
  for (;;) {
    const int64_t now = now_us();
    if (o.for_s > 0 && now >= static_cast<int64_t>(o.for_s * 1e6)) break;
    if (o.serve_master) gn::master_update(master, now);
    if (o.rendezvous) gn::rendezvous_update(rendezvous, now);
    ge::account::host_update(accounts, unix_us());
    gn::transport_pump(udp, now);
    poller_pump(p, udp, now);
    browses_update(browses, p, now, unix_s());
    http.unix_s = unix_s();
    if (http.stills) maps_ahead(ahead, spec, p, *http.stills, now);
    if (spec.map_step) spec.map_step(now);
    if (relay_demos_on) {
      relay_demos_learn(relay_demos, p);
      relay_demos_update(relay_demos, spec, &archive, now, http.unix_s);
    }
    if (!o.movies.empty() && now >= next_movies) {
      look_at_movies(http.unix_s);
      next_movies = now + 5000000;
    }
    if (!o.archive.empty() && now >= next_archive) {
      std::vector<std::string> refused;
      int taken = archive_ingest(archive, http.unix_s, refused);
      if (!folders.dirs.empty() && now >= next_folders) {
        taken += demo_folders_scan(folders, archive, spec, http.unix_s, refused);
        next_folders = now + static_cast<int64_t>(o.demos_every * 1e6);
      }
      for (const std::string& r : refused) {
        std::fprintf(stderr, "%s_hub: refused %s\n", spec.id.c_str(), r.c_str());
      }
      const int dropped = archive_prune(archive, static_cast<int64_t>(o.keep_gb * 1e9),
                                        static_cast<int64_t>(o.keep_days * 86400), http.unix_s);
      if (taken || dropped) {
        std::printf("%s_hub: archive: %d demos in, %d dropped, %zu kept\n", spec.id.c_str(), taken,
                    dropped, archive.rows.size());
        std::fflush(stdout);
      }
      next_archive = now + 5000000;                      // the inbox every 5 s
      if (http.uploads != nullptr) read_uploads(false);  // a changed list, taken at once
      // A demo that closes with a match's report links that match's page to it (the join by the
      // closing summary, docs/accounts.md § The match report); tried again until the report is in.
      if (accounts.open) {
        for (const DemoRow& r : archive.rows) {
          if (r.report_id == 0 || linked.count(r.sha)) continue;
          if (ge::account::matches_link_demo(accounts.svc.matches, r.report_id, r.report_start_s,
                                             r.report_server, r.sha))
            linked.insert(r.sha);
        }
      }
      // Each new demo's content pack made now, a few a pass, so no visitor waits on the first.
      if (!http.viewer_dir.empty() && spec.demo_files) {
        Site site{&archive, http.unix_s, "", http.viewer_dir};
        site.games = http.games;
        site.free_dir = http.free_dir;
        int made = 0;
        for (const DemoRow& r : archive.rows) {
          if (made == 4) break;
          if (site.games != nullptr && spec.demo_game) {  // its game's files opened first
            const FilesState st = several.files(spec.demo_game(r)).state;
            if (st != FilesState::open) continue;
          }
          if (!packed.insert(r.sha).second) continue;
          ContentPack pack;
          std::string why;
          if (!viewer_built(site, spec)) break;
          if (!demo_content(site, spec, r.sha, pack, why)) {
            std::fprintf(stderr, "%s_hub: content pack for %s: %s\n", spec.id.c_str(),
                         r.sha.c_str(), why.c_str());
          } else if (!pack.missing_maps.empty() && spec.map_wanted) {
            // A map it lacks asked for now, so it may be in before anyone watches.
            map_gate(spec, spec.demo_game ? spec.demo_game(r) : std::string(), pack.missing_maps);
          }
          made++;
        }
      }
    }
    if (!relays.runs.empty()) relays_update(relays, p, now);
    http_update(http, p, site_spec, now);
    say_events(now);
    if (now >= next_line) {
      std::printf(
          "%s_hub: %d servers, %d broadcasts, %zu nodes listed; %llu asks, %llu records, "
          "%llu http answers, %zu open\n",
          spec.id.c_str(), poller_count(p, gn::kind_bit(gn::NodeKind::game)),
          poller_count(p, gn::kind_bit(gn::NodeKind::tv)), p.nodes.size(),
          static_cast<unsigned long long>(p.stats.asks),
          static_cast<unsigned long long>(p.stats.records),
          static_cast<unsigned long long>(http.stats.answered), http.conns.size());
      for (const std::string& line : browses_lines(browses))
        std::printf("%s_hub: %s\n", spec.id.c_str(), line.c_str());
      if (o.rendezvous) {
        const gn::RendezvousStats& r = rendezvous.stats;
        std::printf("%s_hub: rendezvous: %llu registered, %llu joined, %llu STUN, %d relays open\n",
                    spec.id.c_str(), static_cast<unsigned long long>(r.registered),
                    static_cast<unsigned long long>(r.joined),
                    static_cast<unsigned long long>(r.stun),
                    gn::rendezvous_open_relays(rendezvous));
      }
      std::fflush(stdout);
      next_line = now + static_cast<int64_t>(o.status_line_s * 1e6);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  relays_stop_all(relays, p);
  say_events(now_us());
  close_accounts();
  http_close(http);
  close_rendezvous();
  close_udp();
  if (o.serve_master) gn::close_transport(master_port);
  return 0;
}

}  // namespace ge::hub
