// A HUB'S PROCESS: what every game's `<game>_hub` binary runs (cmake/Hub.cmake's `ge_add_hub`
// links a three-line main that calls `hub_main` with the game's HubSpec). One UDP socket for the
// masters and the status asks (poller.hpp), one TCP port for HTTP (http.hpp), paced by the wall
// clock in small sleeps; a status line every `--status` seconds.
//
// THE MASTER BESIDE IT: `--serve-master[=port]` runs the master (net/master.hpp) in the same
// process on its own UDP port (27900 by default), so a community runs one binary for both; with
// no `--master` the hub then reads that one.
//
// THE BROWSE BESIDE IT: a game whose spec gives its own status query (spec.hpp's `browse`) reads
// `--browse-master` (the game's masters) and `--browse-server` (servers by hand) on a second UDP
// socket (browse.hpp): the servers already out there, which never heard of the engine's master.
//
// THE FLAGS: --master=<host:port,...> (the masters to read), --serve-master[=port], --ip (where the
// pages and the services listen; servers are asked from every address when it is this machine's),
// --port (the UDP socket's; 0 any), --http (the web port; the game's default),
// --list-every / --status-every / --busy-every (seconds), --for (seconds; 0 runs until killed),
// --status (seconds between status lines), --browse-master / --browse-server (host:port,...),
// --browse-every (seconds), --content=<dir> and --stills=<dir> (the maps' stills under the
// match cards: stills.hpp), --server, --demos, --games, --cfg (config.hpp), --help.
//
// HUB.CFG (config.hpp): every flag is also a setting a `hub.cfg` sets (`hub_http 28080`), read
// before the flags, which win.
//
// ge:summary A hub's process: flags, the poller's socket, the HTTP port, the loop, status lines
// ge:keywords hub hub_main process flags master http port loop status ge_add_hub
// ge:skill net
// ge:test tests/hub_http_test.cpp
#pragma once

#include <map>
#include <string>
#include <vector>

#include "hub/spec.hpp"

namespace ge::hub {

struct HubOptions {
  // `shared` in it and in `browse_masters` stands for the masters of the servers folder every
  // program of the game shares (net/shared_servers.hpp): the ones the player's browser asks.
  std::string masters = "shared";
  std::string ip = "0.0.0.0";
  int port = 0, http = 0;  // http 0: the spec's
  int serve_master = 0;    // the master's own port (0: none run here)
  int rendezvous = 0;      // the rendezvous's port (0: none run here; net/rendezvous.hpp)
  double list_s = 60, status_s = 30, busy_s = 4;
  double for_s = 0, status_line_s = 60;
  // The game's own masters and servers (browse.hpp).
  std::string browse_masters = "shared", browse_servers;
  // ... of each game of a hub of several (browses.hpp), keyed by game: `hub_browse_master_<game>`
  // and `hub_browse_server_<game>`. The first game's start empty: the two above are its own.
  struct BrowseWords {
    std::string masters, servers;
  };
  std::map<std::string, BrowseWords> browse_games;
  std::string shared_folder;          // the servers folder ("": the game's own)
  double browse_s = 30;               // the browse's refresh
  std::string archive;                // the demo archive's directory ("" none)
  double keep_gb = 0, keep_days = 0;  // the archive's retention (0: no limit)
  std::string viewer;                 // the web viewer's built files ("" none, watch.hpp)
  // The maps' stills (stills.hpp): the game's content they are drawn from ("" none drawn) and the
  // folder they are kept in.
  std::string content, stills = "hub-stills";
  std::string accounts;   // the account service's folder ("" none run here; account/host.hpp)
  int accounts_port = 0;  // its UDP port (0: kAccountPort)
  int season_days = 14;   // the ladders' season, days (account/ladder.hpp)
  // The servers whose match reports count toward accounts' totals: a file of their keys, one a
  // line ("": none but the service's own; account/host.hpp).
  std::string trusted_servers;
  // The demo master (upload.hpp): the servers allowed to send their recordings, a file of their
  // keys ("": none taken), and the largest file taken, in megabytes.
  std::string demo_servers;
  double upload_max_mb = 64;
  // THE LOCAL MACHINE BY DEFAULT (config.hpp): the servers asked by hand on the engine's status
  // query, no master between ("local": the game's own ports on this machine), the folders whose
  // recordings the archive takes where they lie ("local": where the game keeps a player's), how
  // often they are looked at, and the games shown ("" every one the hub knows).
  std::string servers = "local", demos = "local", games;
  double demos_every = 10;
  std::string movies = "hub-movies";  // the films' one folder (movies.hpp; "" none)
  // THE HUB'S OWN RELAYS (relays.hpp): TV nodes it starts on another relay's broadcast when a
  // visitor asks (at most `relays` at once, 0 none), on port pairs from `relay_port`, each stopped
  // after `relay_idle_s` with no viewer.
  int relays = 4, relay_port = 27970;
  double relay_idle_s = 120;
  // THE RELAYS' RECORDINGS (relay_demos.hpp): host:port relays and `browsed`, and how often each
  // relay's list is read.
  std::string demo_relays;
  double demo_relays_every = 300;
  // MAPS THE HUB LACKS (map_backends.hpp): each game's web map sources, as the game reads them,
  // keyed by game ("" for a hub of one game). The keys are the settings `hub_map_backends_<game>`.
  std::map<std::string, std::string> map_backends;
  // WHAT IS SENT (docs/hub.md § The lock, § Only free content): the game's files locked (lock.hpp),
  // and `all` the hub has or only what lies in the folder `free`.
  int lock = 1;
  int lock_maps = 40;
  int download = 1;  // 0 no game files, 1 all, 2 only what lies in `free`
  std::string free;
  std::string cfg;  // the hub.cfg read ("" none was)
  bool help = false;
  // `--cfg-trace[=<setting>]`: say what was read and which place set what, and stop.
  bool trace = false;
  std::string trace_name;
};

// One `map_backends` entry for each game the spec plays (one "" for a hub of one game), so its
// setting exists before hub.cfg is read.
void seed_map_backends(const HubSpec& spec, HubOptions& out);
// The same for `browse_games`: one for each game of `HubSpec::plays` with a query of its own.
void seed_browse_games(const HubSpec& spec, HubOptions& out);
// The flags (without the program's name) read into `out`; false with `error` (the flag and the
// next action). `--cfg` is skipped here (config.hpp reads it first).
bool hub_options(const std::vector<std::string>& args, HubOptions& out, std::string& error);
// The servers folder's masters put in the options' words in place of `shared`: `masters` the
// engine's, `browse_masters` the game's own (its known ones too, `HubSpec::known_masters`; none
// for a game with no status query), `browse_games` each game's own the same way. A line for each
// folder file passed by.
std::vector<std::string> hub_shared_masters(const HubSpec& spec, HubOptions& o);
// Whether `out` has anything to read or keep: a master, a server, a browse, an archive or the
// services; false with `error` saying what to pass.
bool hub_has_work(const HubOptions& out, std::string& error);
std::string hub_help(const HubSpec& spec);

// The whole process: 0 done, 1 refused (a flag, a socket).
int hub_main(int argc, char** argv, const HubSpec& spec);

}  // namespace ge::hub
