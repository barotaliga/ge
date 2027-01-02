// scaling.cfg, defined: the settings bound, the file read and first written, the limits.
//
// ge:summary scaling.cfg defined: bind, read, the first file, the limits worked out
// ge:keywords server scaling scaling-cfg settings load_scale_cfg
// ge:skill net console
// ge:test tests/server_scale_config_test.cpp
#include "server/scale_config.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "console/scope.hpp"
#include "net/shared_servers.hpp"

namespace ge::server {

namespace cn = ge::console;
namespace fs = std::filesystem;

namespace {

constexpr const char* kHelpGames = "The games served, by name, a space between. \"\": every one.";
constexpr const char* kHelpServers =
    "The most servers running at once, every game's together. In a game's scope: the most of that "
    "game's (0: as many as it has ports).";
constexpr const char* kHelpPlayers =
    "The most places for players, every running server's together. A server counts with all the "
    "places it offers, taken or not: a duel with 2, a 4on4 with 8. In a game's scope: for that "
    "game's servers. 0: no limit.";
constexpr const char* kHelpCpu =
    "The most of this machine's processor the servers may use, in per cent. 0: all but one core.";
constexpr const char* kHelpMemory =
    "The most memory the servers may use, in megabytes. 0: half of what is free when they start.";
constexpr const char* kHelpClose = "How many seconds a server stays open with nobody on it.";
constexpr const char* kHelpWarm =
    "1: the empty server each game shows runs too, so nobody waits for it to start. "
    "0: it sleeps until somebody joins; its port answers all the same.";
constexpr const char* kHelpIp = "The address the ports are opened on. \"\": every one.";
constexpr const char* kHelpOpen =
    "1: the home router is asked to let players in from the internet on every port named in this "
    "file, and to stop when this program ends, so nothing has to be set up in the router by hand. "
    "It needs UPnP or NAT-PMP switched on there. 0: the router is left alone.";
constexpr const char* kHelpGateway =
    "The router's own address at home, such as 192.168.1.1. \"\": found by itself.";
constexpr const char* kHelpPort =
    "This game's ports, the first and the last: \"27500-27507\". Each is always the same server: "
    "the "
    "lists show every one in use and one empty one, for whoever wants a new game.";
constexpr const char* kHelpArgs =
    "More words for this game's servers' command line, such as +set sv_maxclients 8. Never a "
    "password: put that in server.cfg.";

constexpr const char* kHelpHub =
    "1: a hub runs beside the servers, a web page with every game here to join, matches to watch "
    "and "
    "recordings to play, with no server running too. 0: none. Its settings are in hub.cfg beside "
    "this "
    "file; without one it gives nobody the games' own files, only what is free to give.";
constexpr const char* kHelpHubPort = "The hub's web port.";
constexpr const char* kHelpHubArgs = "More words for the hub's command line.";
constexpr const char* kHelpDemoTv =
    "A TV that plays the recordings of every game here, for anyone to watch, with no server "
    "running too: its port. The recordings are the hub's (scale_hub). 0: none.";
constexpr const char* kHelpDemoTvWeb = "That TV's port for browsers. 0: none.";
constexpr const char* kHelpDemoTvArgs =
    "More words for that TV's command line, such as --playlist=<list> for recordings of your own "
    "choice, played round and round.";
constexpr const char* kHelpTv =
    "The ports for this game's TVs, one for each of its servers: \"27950-27953\". A TV lets many "
    "watch on one spectator's place. \"\": no TV.";
constexpr const char* kHelpTvWeb =
    "The ports for the TVs' web pages, to watch in a browser. \"\": none.";
constexpr const char* kHelpTvArgs =
    "More words for the TVs' command line, such as a file with the passwords. Never a password "
    "itself: every user of the machine can read a command line.";
constexpr const char* kHelpStream =
    "1: TV relays elsewhere, such as a QTV, can show this game's matches: each server answers them "
    "over TCP on the same port number its players join. Nothing is there to show while it sleeps. "
    "0: none.";
constexpr const char* kHelpForward =
    "The port a forwarder holds for this game, for players whose own way here is bad. 0: none.";
constexpr const char* kHelpProxy =
    "The port the far end of a proxy to this game holds, for a slow or lossy line. 0: none.";

void text(cn::Console& con, const std::string& name, std::string* field, const char* help) {
  const std::string now = *field;
  con.cvars().bind({.name = name, .fallback = now, .help = help, .kind = cn::CvarKind::text},
                   field);
}

void integer(cn::Console& con, const std::string& name, int* field, double min, double max,
             const char* help) {
  const std::string now = std::to_string(*field);
  con.cvars().bind({.name = name,
                    .fallback = now,
                    .help = help,
                    .kind = cn::CvarKind::integer,
                    .min = min,
                    .max = max},
                   field);
}

void bind_host(cn::Console& con, ScaleSettings& s) {
  text(con, "scale_games", &s.games, kHelpGames);
  integer(con, "scale_max_servers", &s.max_servers, 1, 256, kHelpServers);
  integer(con, "scale_max_players", &s.max_players, 0, 65536, kHelpPlayers);
  integer(con, "scale_max_cpu", &s.max_cpu, 0, 100, kHelpCpu);
  integer(con, "scale_max_memory", &s.max_memory, 0, 16'777'216, kHelpMemory);
  con.cvars().bind({.name = "scale_close_after",
                    .fallback = "60",
                    .help = kHelpClose,
                    .kind = cn::CvarKind::number,
                    .min = 10,
                    .max = 86'400},
                   &s.close_after_s);
  integer(con, "scale_hub", &s.hub_on, 0, 1, kHelpHub);
  integer(con, "scale_hub_port", &s.hub_port, 1, 65535, kHelpHubPort);
  text(con, "scale_hub_args", &s.hub_args, kHelpHubArgs);
  integer(con, "scale_demo_tv_port", &s.demo_tv_port, 0, 65535, kHelpDemoTv);
  integer(con, "scale_demo_tv_web_port", &s.demo_tv_web_port, 0, 65535, kHelpDemoTvWeb);
  text(con, "scale_demo_tv_args", &s.demo_tv_args, kHelpDemoTvArgs);
  text(con, "scale_ip", &s.ip, kHelpIp);
  integer(con, "scale_open_ports", &s.open_ports, 0, 1, kHelpOpen);
  text(con, "scale_gateway", &s.gateway, kHelpGateway);
}

// What a game's servers take; in its scope, or outside every scope for all the games.
void bind_game(cn::Console& con, ScaleGameSettings& g) {
  text(con, "scale_port", &g.ports, kHelpPort);
  text(con, "scale_args", &g.args, kHelpArgs);
  integer(con, "scale_keep_warm", &g.keep_warm, 0, 1, kHelpWarm);
}

// What only one game can have: its own share of the servers, and where its TVs, its forwarder and
// its proxy are found.
struct GameWords {
  const char* name;
  std::string ScaleGameSettings::*field;
  const char* help;
};
constexpr GameWords kTvWords[] = {
    {"scale_tv_ports", &ScaleGameSettings::tv_ports, kHelpTv},
    {"scale_tv_web_ports", &ScaleGameSettings::tv_web_ports, kHelpTvWeb},
    {"scale_tv_args", &ScaleGameSettings::tv_args, kHelpTvArgs},
};
struct GamePort {
  const char* name;
  int ScaleGameSettings::*field;
  const char* help;
};
constexpr GamePort kHopPorts[] = {
    {"scale_forward_port", &ScaleGameSettings::forward_port, kHelpForward},
    {"scale_proxy_port", &ScaleGameSettings::proxy_port, kHelpProxy},
};
void bind_beside(cn::Console& con, ScaleGameSettings& g) {
  for (const GamePort& hop : kHopPorts) integer(con, hop.name, &(g.*hop.field), 0, 65535, hop.help);
  integer(con, "scale_stream", &g.stream_on, 0, 1, kHelpStream);
  for (const GameWords& tv : kTvWords) text(con, tv.name, &(g.*tv.field), tv.help);
  integer(con, "scale_max_servers", &g.most, 0, 256, kHelpServers);
  integer(con, "scale_max_players", &g.most_players, 0, 65536, kHelpPlayers);
}

// Both ends of a range of ports; false when it is none.
bool range_of(const std::string& range, int& from, int& to) {
  const char* end = range.data() + range.size();
  const auto a = std::from_chars(range.data(), end, from);
  to = from;
  if (a.ec != std::errc()) return false;
  if (a.ptr != end) {
    if (*a.ptr != '-') return false;
    const auto b = std::from_chars(a.ptr + 1, end, to);
    if (b.ec != std::errc() || b.ptr != end) return false;
  }
  return from > 0 && to >= from && to <= 65535;
}

// The game's first port and how many it has, read from `ports`; false when that is no range.
constexpr int kMostPorts = 256;
bool read_ports(ScaleGameSettings& g) {
  int from = 0, to = 0;
  g.port = g.count = 0;
  if (g.ports.empty()) return true;
  if (!range_of(g.ports, from, to) || to - from >= kMostPorts) return false;
  g.port = from;
  g.count = to - from + 1;
  return true;
}
std::string range_text(int from, int count) {
  return std::to_string(from) + (count > 1 ? "-" + std::to_string(from + count - 1) : "");
}

// What is wrong with the programs a game asks for beside its servers; "" when nothing is.
std::string wrong_beside(const ScaleGameSettings& g) {
  for (const auto& [name, range] :
       {std::pair<const char*, const std::string&>{"scale_tv_ports", g.tv_ports},
        {"scale_tv_web_ports", g.tv_web_ports}}) {
    int from = 0, to = 0;
    if (!range.empty() && !range_of(range, from, to))
      return std::string(name) + " of " + g.id + " is '" + range +
             "': write the first and the last port, such as 27950-27953";
  }
  const auto lacks = [&g](bool asked, const char* program, const char* setting) {
    return asked && program == nullptr
               ? std::string(setting) + ": " + g.title + " has none here; take the line away"
               : std::string();
  };
  if (std::string s = lacks(!g.tv_ports.empty(), g.tv, "scale_tv_ports"); !s.empty()) return s;
  if (std::string s = lacks(g.stream_on != 0, g.stream, "scale_stream"); !s.empty()) return s;
  if (std::string s = lacks(g.forward_port != 0, g.forward, "scale_forward_port"); !s.empty())
    return s;
  if (std::string s = lacks(g.proxy_port != 0, g.proxy, "scale_proxy_port"); !s.empty()) return s;
  if (!g.tv_web_ports.empty() && g.tv_ports.empty())
    return "scale_tv_web_ports of " + g.id + " needs scale_tv_ports beside it: the page is a TV's";
  return "";
}

// Every port a game takes on this machine, first and last, with the setting's name.
struct Taken {
  const char* what;
  int from, to;
  bool tcp = false;
};
std::vector<Taken> taken(const ScaleGameSettings& g) {
  std::vector<Taken> out{{"scale_port", g.port, g.port + g.count - 1}};
  if (g.stream_on != 0) out.push_back({"scale_port", g.port, g.port + g.count - 1, true});
  int from = 0, to = 0;
  if (range_of(g.tv_ports, from, to)) out.push_back({"scale_tv_ports", from, to});
  if (range_of(g.tv_web_ports, from, to)) out.push_back({"scale_tv_web_ports", from, to, true});
  if (g.forward_port != 0) out.push_back({"scale_forward_port", g.forward_port, g.forward_port});
  if (g.proxy_port != 0) out.push_back({"scale_proxy_port", g.proxy_port, g.proxy_port});
  return out;
}

// A game's id as a scope names it.
bool good_id(const std::string& id) {
  return !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

ScaleGameSettings* find(ScaleSettings& s, const std::string& id) {
  for (ScaleGameSettings& g : s.all)
    if (g.id == id) return &g;
  return nullptr;
}

// A KIND of a game the program knows: `qw_duel` is qw's servers with `servers/duel.cfg` read over
// its server.cfg. Null when `id` is none.
const ScaleGameSettings* kind_of(const ScaleSettings& s, const std::string& id, std::string& kind) {
  const ScaleGameSettings* base = nullptr;
  for (const ScaleGameSettings& g : s.all) {
    if (!id.starts_with(g.id + "_") || id.size() == g.id.size() + 1) continue;
    if (base != nullptr && base->id.size() > g.id.size()) continue;
    base = &g;
    kind = id.substr(g.id.size() + 1);
  }
  return base;
}

// `text` run on `con` as the file at `path`; its first error with the line, "" when it read.
std::string run_text(cn::Console& con, const fs::path& path, const std::string& text) {
  con.set_search_path({path.has_parent_path() ? path.parent_path() : fs::path(".")});
  con.set_sink([](std::string_view) {});
  con.append(text, cn::Source::local, {path.filename().string(), 1});
  con.run();
  for (const cn::Problem& p : con.problems()) {
    if (p.severity != cn::Problem::Severity::error) continue;
    return path.string() + " line " + std::to_string(p.where.line) + ": " + p.what +
           (p.next.empty() ? "" : " (" + p.next + ")");
  }
  return "";
}

// A scope that names no game: a mistake, unless it is a kind that is not served for now.
std::string wrong_scope(const ScaleSettings& s, const fs::path& path, const std::string& text) {
  std::string kind;
  for (const cn::ScopePart& p : cn::scope_parts(text))
    for (const std::string& n : p.names) {
      if (!p.mark || kind_of(s, n, kind) != nullptr) continue;
      if (std::any_of(s.all.begin(), s.all.end(), [&](const auto& g) { return g.id == n; }))
        continue;
      return path.string() + " line " + std::to_string(p.line) + ": scope " + n +
             ": no game here has that name (add it to scale_games, or check the name)";
    }
  return "";
}

}  // namespace

std::vector<std::string> scale_words(const std::string& line) {
  std::vector<std::string> out;
  std::string word;
  bool quoted = false, any = false;
  for (const char c : line) {
    if (c == '"') {
      quoted = !quoted;
      any = true;
    } else if (!quoted && (c == ' ' || c == '\t' || c == ',')) {
      if (any) out.push_back(std::move(word));
      word.clear();
      any = false;
    } else {
      word += c;
      any = true;
    }
  }
  if (any) out.push_back(std::move(word));
  return out;
}

int scale_range_port(const std::string& range, int slot) {
  int from = 0, to = 0;
  if (!range_of(range, from, to) || slot < 1 || slot > to - from + 1) return 0;
  return from + slot - 1;
}

ScaleSettings scale_defaults(const ServerGame& game) {
  ScaleSettings s;
  s.hub = game.scale_hub;
  s.demo_tv = game.scale_demo_tv;
  for (int i = 0; i < game.scale_count; i++) {
    const ScaleEntry& e = game.scale_games[i];
    ScaleGameSettings g{.id = e.id, .title = e.title, .own_args = e.args};
    // Its usual port and those after it, up to the next game's.
    int count = kScalePorts;
    for (int k = 0; k < game.scale_count; k++)
      if (const int gap = game.scale_games[k].port - e.port; gap > 0) count = std::min(count, gap);
    g.ports = range_text(e.port, count);
    g.talk = e.sleep;
    g.tv = e.tv;
    g.tv_feed = e.tv_feed;
    g.stream = e.stream;
    g.forward = e.forward;
    g.proxy = e.proxy;
    s.all.push_back(std::move(g));
  }
  if (s.all.empty())
    s.all.push_back({.id = game.base_dir,
                     .title = game.title,
                     .ports = range_text(game.default_port, kScalePorts)});
  for (ScaleGameSettings& g : s.all) read_ports(g);
  return s;
}

bool load_scale_cfg(const std::string& path, const ServerGame& game, ScaleSettings& s,
                    std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = path + " is not there";
    return false;
  }
  std::ostringstream read;
  read << in.rdbuf();
  const std::string text = read.str();
  const auto refuse = [&](const std::string& why) {
    error = why;
    return false;
  };

  // What stands outside every scope: the host's own, and what every game's servers take.
  ScaleSettings next = scale_defaults(game);
  ScaleGameSettings shared;
  {
    cn::Console con(false);
    bind_host(con, next);
    bind_game(con, shared);
    const std::string why =
        run_text(con, path, cn::text_for(text, [](const std::string&) { return false; }));
    if (!why.empty()) return refuse(why);
  }
  for (const std::string& id : scale_words(next.games)) {
    if (find(next, id) != nullptr) continue;
    if (!good_id(id))
      return refuse(std::string(path)
                        .append(": scale_games: '")
                        .append(id)
                        .append("' is not a game's name (small letters, digits and _)"));
    std::string kind;
    ScaleGameSettings own;
    if (const ScaleGameSettings* base = kind_of(next, id, kind); base != nullptr) {
      own = *base;
      own.ports.clear();
      own.title = base->title + " " + kind;
      own.own_args = base->own_args + " --cfg=servers/" + kind;
    }
    own.id = id;
    if (own.title.empty()) own.title = id;
    next.all.push_back(std::move(own));
  }
  if (const std::string why = wrong_scope(next, path, text); !why.empty()) return refuse(why);

  for (ScaleGameSettings& g : next.all) {
    if (!shared.ports.empty()) g.ports = shared.ports;
    g.args = shared.args;
    g.keep_warm = shared.keep_warm;
    cn::Console con(false);
    bind_game(con, g);
    bind_beside(con, g);
    std::string why = run_text(
        con, path, cn::with_scopes_settled(text, [&](const cn::ScopePart& p) {
          const bool mine = std::find(p.names.begin(), p.names.end(), g.id) != p.names.end();
          return mine ? text.substr(p.from, p.to - p.from) : std::string();
        }));
    if (!why.empty())
      return refuse(
          why +
          ". In a scope stand only scale_port, scale_max_servers, scale_max_players, scale_args, "
          "scale_keep_warm, scale_stream, scale_tv_ports, scale_tv_web_ports, scale_tv_args, "
          "scale_forward_port and scale_proxy_port");
    if (!read_ports(g))
      return refuse(path + ": scale_port of " + g.id + " is '" + g.ports +
                    "': write the first and the last port, such as 27500-27507 (at most " +
                    std::to_string(kMostPorts) + ")");
    if (why = wrong_beside(g); !why.empty()) return refuse(why.insert(0, path + ": "));
  }
  std::vector<const ScaleGameSettings*> served;
  if (!scale_served(next, served, error)) {
    error.insert(0, path + ": ");
    return false;
  }
  s = std::move(next);
  return true;
}

bool scale_served(const ScaleSettings& s, std::vector<const ScaleGameSettings*>& out,
                  std::string& error) {
  out.clear();
  const std::vector<std::string> ids = scale_words(s.games);
  for (const ScaleGameSettings& g : s.all)
    if (ids.empty()) out.push_back(&g);
  for (const std::string& id : ids)
    for (const ScaleGameSettings& g : s.all)
      if (g.id == id && std::find(out.begin(), out.end(), &g) == out.end()) out.push_back(&g);
  for (size_t i = 0; i < out.size(); i++) {
    if (out[i]->port == 0) {
      error = "scale_games names " + out[i]->id + ", which has no port: give it some, scope " +
              out[i]->id + " { scale_port <first>-<last> }";
      return false;
    }
    for (size_t k = 0; k <= i; k++) {
      const std::vector<Taken> mine = taken(*out[i]), theirs = taken(*out[k]);
      for (size_t m = 0; m < mine.size(); m++)
        for (size_t t = 0; t < (k == i ? m : theirs.size()); t++) {
          if (mine[m].tcp != theirs[t].tcp) continue;
          if (mine[m].from > theirs[t].to || theirs[t].from > mine[m].to) continue;
          error = "the " + std::string(theirs[t].what) + " of " + out[k]->id + " and the " +
                  mine[m].what + " of " + out[i]->id + " are both " +
                  std::to_string(std::max(mine[m].from, theirs[t].from)) +
                  ": give each its own ports";
          return false;
        }
    }
  }
  // The ports that are no game's: against the games' and one another.
  std::vector<Taken> ours;
  if (s.hub != nullptr && s.hub_on != 0)
    ours.push_back({"scale_hub_port", s.hub_port, s.hub_port, true});
  if (s.demo_tv_port != 0) {
    if (s.demo_tv == nullptr) {
      error = "scale_demo_tv_port: there is no TV for recordings here; take the line away";
      return false;
    }
    if ((s.hub == nullptr || s.hub_on == 0) && s.demo_tv_args.empty()) {
      error =
          "scale_demo_tv_port: the recordings are the hub's, and there is none; set scale_hub 1, "
          "or name yours with scale_demo_tv_args \"--playlist=<list>\"";
      return false;
    }
    ours.push_back({"scale_demo_tv_port", s.demo_tv_port, s.demo_tv_port});
  }
  if (s.demo_tv_web_port != 0) {
    if (s.demo_tv_port == 0) {
      error = "scale_demo_tv_web_port needs scale_demo_tv_port beside it: the page is that TV's";
      return false;
    }
    ours.push_back({"scale_demo_tv_web_port", s.demo_tv_web_port, s.demo_tv_web_port, true});
  }
  for (size_t i = 0; i < ours.size(); i++) {
    const auto both = [&](const Taken& other, const std::string& of) {
      if (ours[i].tcp != other.tcp || ours[i].from < other.from || ours[i].from > other.to)
        return false;
      error = "the " + std::string(ours[i].what) + " and the " + other.what + of + " are both " +
              std::to_string(ours[i].from) + ": give each its own port";
      return true;
    };
    for (const ScaleGameSettings* g : out)
      for (const Taken& other : taken(*g))
        if (both(other, " of " + g->id)) return false;
    for (size_t k = 0; k < i; k++)
      if (both(ours[k], "")) return false;
  }
  return true;
}

std::vector<ScalePort> scale_ports(const ScaleSettings& s) {
  std::vector<ScalePort> out;
  std::vector<const ScaleGameSettings*> served;
  std::string error;
  if (!scale_served(s, served, error)) return out;
  for (const ScaleGameSettings* g : served)
    for (const Taken& t : taken(*g))
      for (int port = t.from; port <= t.to; port++)
        out.push_back({static_cast<uint16_t>(port), t.tcp});
  if (s.hub != nullptr && s.hub_on != 0) out.push_back({static_cast<uint16_t>(s.hub_port), true});
  if (s.demo_tv != nullptr && s.demo_tv_port != 0)
    out.push_back({static_cast<uint16_t>(s.demo_tv_port), false});
  if (s.demo_tv != nullptr && s.demo_tv_web_port != 0)
    out.push_back({static_cast<uint16_t>(s.demo_tv_web_port), true});
  return out;
}

ScaleLimits scale_limits(const ScaleSettings& s, const MachineSize& machine) {
  ScaleLimits l;
  l.most = s.max_servers;
  l.most_players = s.max_players;
  // One core is left for everything else; a machine of one gives three quarters of it.
  if (s.max_cpu > 0)
    l.cpu = machine.cores * s.max_cpu / 100.0;
  else
    l.cpu = machine.cores >= 2 ? machine.cores - 1 : machine.cores * 0.75;
  l.memory_mb = s.max_memory > 0 ? s.max_memory : std::max(machine.free_mb / 2, 64.0);
  l.close_after_us = static_cast<int64_t>(s.close_after_s * 1e6);
  return l;
}

std::string scale_cfg_path(const ServerGame& game) {
  if (game.data_folder == nullptr) return "";
  const fs::path folder = net::shared_servers_folder(game.data_folder());
  return folder.empty() ? "" : (folder / "scaling.cfg").string();
}

std::string scale_cfg_text(const ServerGame& game) {
  const ScaleSettings s = scale_defaults(game);
  std::string out =
      "// Servers that start when they are needed. Every game below has a range of ports, and "
      "each\n"
      "// is always the same server. The server lists show those in use and one empty one, which\n"
      "// sleeps until somebody joins it; then the next one is shown. Each ends when nobody has\n"
      "// been on it for a while.\n"
      "// What a game plays (its name, its maps, its password) is set in its own server.cfg, as "
      "for\n"
      "// any server.\n"
      "//\n"
      "// What stands outside a scope is for the whole machine, or for every game. What stands in\n"
      "// a game's scope is for that game. A game may be served twice: qw_duel is qw again with\n"
      "// servers/duel.cfg read over its server.cfg; name it in scale_games and give it ports.\n"
      "//\n"
      "// A change to this file is taken while the servers run, and nobody is thrown out.\n\n";
  const auto line = [&out](const std::string& name, const std::string& value,
                           const std::string& help) {
    std::string said = "// " + help;
    for (size_t from = 0; said.size() - from > 96;) {  // folded at a space
      const size_t at = said.rfind(' ', from + 96);
      said.replace(at, 1, "\n// ");
      from = at + 1;
    }
    out += said + "\n" + name + " " + value + "\n\n";
  };
  std::string ids;
  for (const ScaleGameSettings& g : s.all) ids += (ids.empty() ? "" : " ") + g.id;
  line("scale_games", "\"" + ids + "\"", kHelpGames);
  line("scale_max_servers", std::to_string(s.max_servers), kHelpServers);
  line("scale_max_players", "0", kHelpPlayers);
  line("scale_max_cpu", "0", kHelpCpu);
  line("scale_max_memory", "0", kHelpMemory);
  line("scale_close_after", "60", kHelpClose);
  line("scale_keep_warm", "0", kHelpWarm);
  line("scale_open_ports", "0", kHelpOpen);
  if (s.hub != nullptr) {
    line("scale_hub", "1", kHelpHub);
    line("scale_hub_port", std::to_string(s.hub_port), kHelpHubPort);
  }
  if (s.demo_tv != nullptr) {
    line("scale_demo_tv_port", "0", kHelpDemoTv);
    line("scale_demo_tv_web_port", "0", kHelpDemoTvWeb);
  }
  out +=
      "// Each game: its ports, the most of its servers running at once (0: one on each port), "
      "and\n"
      "// more words for its servers' command line (never a password).\n";
  const auto any = [&s](const char* ScaleGameSettings::*of) {
    return std::any_of(s.all.begin(), s.all.end(),
                       [of](const auto& g) { return g.*of != nullptr; });
  };
  if (any(&ScaleGameSettings::tv))
    out +=
        "// scale_tv_ports: a TV for each of its servers, so many can watch: the first port and "
        "the\n"
        "// last, \"27950-27953\"; scale_tv_web_ports the same for watching in a browser.\n";
  if (any(&ScaleGameSettings::stream))
    out +=
        "// scale_stream 1: TV relays elsewhere (a QTV) can show its matches, over TCP on the "
        "same\n"
        "// ports.\n";
  if (any(&ScaleGameSettings::forward) || any(&ScaleGameSettings::proxy))
    out +=
        "// scale_forward_port: a forwarder, for players whose own way here is bad.\n"
        "// scale_proxy_port: the far end of a proxy, for a slow or lossy line.\n";
  for (const ScaleGameSettings& g : s.all) {
    out += "scope " + g.id + " {  // " + g.title + "\n";
    out += "  scale_port \"" + g.ports + "\"\n";
    out += "  scale_max_servers 0\n  scale_args \"\"\n";
    if (g.tv != nullptr) out += "  scale_tv_ports \"\"\n  scale_tv_web_ports \"\"\n";
    if (g.stream != nullptr) out += "  scale_stream 0\n";
    if (g.forward != nullptr) out += "  scale_forward_port 0\n";
    if (g.proxy != nullptr) out += "  scale_proxy_port 0\n";
    out += "}\n";
  }
  return out;
}

}  // namespace ge::server
