// SCALING.CFG (docs/servers.md § Servers that start as they are needed): one file for the whole
// machine, `scaling.cfg` in the servers folder (net/shared_servers.hpp), in the console's own
// language. It says what may be used for serving games and each game's port; what a game plays is
// its server.cfg's, as for any server.
//
//   scale_games "qw q2"      which games ("" every one the program knows)
//   scale_max_servers 16     the most servers at once, in all
//   scale_max_players 0      the most places for players, all servers together (0: no limit); a
//                            server counts with every place it offers, a duel with 2
//   scale_max_cpu 75         the most of the machine's processor, per cent (0: all but one core)
//   scale_max_memory 4096    the most memory, MB (0: half of what is free at the start)
//   scale_close_after 60     seconds a server stays open with nobody on it
//   scale_keep_warm 0        1: the empty server each game shows runs too, so nobody waits for it;
//                            0: none does until somebody joins (scale_sleep.hpp)
//   scale_ip ""              the address the ports are opened on ("": every one)
//   scale_open_ports 0       1: the home router is asked to forward every port of this file here
//                            (router_ports.hpp), and to stop when this ends; scale_gateway "" names
//                            the router when it is not found
//   scale_hub 1              the hub runs beside them, its page on scale_hub_port (28080); 0: not.
//                            Its own settings are hub.cfg's, in the same folder; scale_hub_args ""
//                            more words for it
//   scale_demo_tv_port 0     a TV that plays the hub's recordings, with no server running too (0:
//                            none); scale_demo_tv_web_port its page for browsers,
//                            scale_demo_tv_args "" more words for it
//   scope qw {               one game's (console/scope.hpp); the same names, for it alone
//     scale_port "27500-27507"  its ports, one for each of its servers, and always the same one
//     scale_max_servers 4    the most of them running at once (0: as many as it has ports)
//     scale_max_players 0    the most places of that game's servers together (0: the same)
//     scale_args ""          more words for its servers' command line; never a password, which
//                            belongs in server.cfg: a command line can be read by every user
//     scale_tv_ports "27950-27953"  a TV for each of its servers, the first on the first port; ""
//                            none. scale_tv_web_ports the same for the TVs' web pages;
//                            scale_tv_args "" more words for them
//     scale_stream 0         1: TV relays of others read each of its servers' matches, over TCP
//                            on the number the players join
//     scale_forward_port 0   a forwarder to its port for players with a bad route (0: none)
//     scale_proxy_port 0     the far end of a proxy over a slow link (0: none)
//   }
//   scope qw_duel {          a KIND: qw again with `servers/duel.cfg` over its server.cfg
//     scale_port 27501
//   }
//
// `scale_args` and `scale_keep_warm` outside every scope are every game's, until its own scope says
// something else.
//
// The file is written with its comments the first time, for its owner alone to read. It is read
// again when it changes; one that does not read is said and the settings before it stay.
//
// ge:summary scaling.cfg: the host's limits and each game's ports, written once and re-read
// ge:keywords server scaling scaling-cfg scale_games scale_max_servers scale_max_cpu
// ge:keywords scale_tv_ports scale_tv_web_ports scale_stream scale_forward_port scale_proxy_port scale_hub
// ge:keywords scale_demo_tv_port scale_demo_tv_web_port recordings-tv
// ge:keywords scale_max_players scale_open_ports scale_gateway port-range
// ge:keywords scale_max_memory scale_keep_warm scale_close_after scale_port scale_args
// ge:keywords config servers-folder
// ge:skill net console
// ge:test tests/server_scale_config_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "server/scale_measure.hpp"
#include "server/scale_policy.hpp"
#include "server/server.hpp"

namespace ge::server {

struct ScaleGameSettings {
  std::string id{}, title{};
  std::string own_args{};   // what makes the program serve it (ScaleEntry::args)
  std::string ports{};      // "27500-27507": server 1 on the first, and so on
  int port = 0, count = 0;  // the first of them, and how many
  int most = 0, most_players = 0;
  std::string args{};
  const SleepTalk* talk = nullptr;  // how its port answers with no server running (null: it can't)
  int keep_warm = 0;                // the empty one on show runs too
  // The programs beside its servers (ScaleEntry) and their ports, 0 or "": not run.
  const char *tv = nullptr, *tv_feed = nullptr, *forward = nullptr, *proxy = nullptr;
  const char* stream = nullptr;  // how a server is told to answer TV relays (ScaleEntry::stream)
  int stream_on = 0;
  std::string tv_args{};                   // more words for its TVs
  std::string tv_ports{}, tv_web_ports{};  // "27950-27953": server 1's TV on the first, and so on
  int forward_port = 0, proxy_port = 0;
};

// The port `slot` has in `range` ("27950-27953" or "27950"); 0: none is left for it.
int scale_range_port(const std::string& range, int slot);
// The ports a game has when the file names none: this many from its usual one on.
constexpr int kScalePorts = 8;

struct ScaleSettings {
  std::string games;  // the ids served, "" all
  int max_servers = 16;
  int max_players = 0;
  int max_cpu = 0;
  int max_memory = 0;
  double close_after_s = 60;
  std::string ip;
  int open_ports = 0;  // asked of the home router
  std::string gateway;
  const char* hub = nullptr;  // how the hub is started (ServerGame::scale_hub)
  int hub_on = 1, hub_port = 28080;
  std::string hub_args;
  const char* demo_tv = nullptr;  // how the recordings' TV is started (ServerGame::scale_demo_tv)
  int demo_tv_port = 0, demo_tv_web_port = 0;
  std::string demo_tv_args;
  std::vector<ScaleGameSettings> all;  // every game with settings, served or not
};

// The settings as they stand with no file: the games of `game`'s table.
ScaleSettings scale_defaults(const ServerGame& game);
// The file at `path` over the defaults; a game it names that the table lacks gets settings of its
// own (it needs a port), and `<game>_<kind>` is that game with `servers/<kind>.cfg`. False with its
// line and what to do, `s` then as it was.
bool load_scale_cfg(const std::string& path, const ServerGame& game, ScaleSettings& s,
                    std::string& error);
// The games served, in the order named. False with `error` for one with no port, or two that share
// one.
bool scale_served(const ScaleSettings& s, std::vector<const ScaleGameSettings*>& out,
                  std::string& error);
// Every port those take on this machine, with the hub's and the recordings' TV's.
struct ScalePort {
  uint16_t port = 0;
  bool tcp = false;
};
std::vector<ScalePort> scale_ports(const ScaleSettings& s);
// The limits in cores and megabytes, 0 worked out from the machine as it stood at the start.
ScaleLimits scale_limits(const ScaleSettings& s, const MachineSize& machine);
// The file as it is first written.
std::string scale_cfg_text(const ServerGame& game);
// `<data folder>/servers/scaling.cfg`, "" when the game has no data folder.
std::string scale_cfg_path(const ServerGame& game);

// Words split by spaces, one in double quotes kept whole (`+set sv_hostname "My server"`).
std::vector<std::string> scale_words(const std::string& text);

}  // namespace ge::server
