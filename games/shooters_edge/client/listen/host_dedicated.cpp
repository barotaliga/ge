// The host page's dedicated server, defined (host_dedicated.hpp).
//
// ge:summary The host page's dedicated server, defined: the ask, start or join, stop
// ge:keywords hostdedicated stopdedicated dedicated_ask add_dedicated_commands free_port
// ge:keywords stop_window_servers game-switch port-taken game_port
// ge:skill net ui
// ge:test tests/shooters_edge_host_dedicated_test.cpp
#include "shooters_edge/client/listen/host_dedicated.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>

#include "input/controls_file.hpp"
#include "net/transport.hpp"
#include "server/process.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace gs = ge::server;

gs::SpawnAsk dedicated_ask(const DedicatedHost& host, const std::string& map,
                           const std::vector<std::pair<std::string, std::string>>& settings) {
  gs::SpawnAsk ask;
  ask.program = host.program;
  ask.root = host.root;
  ask.keep = ge::classic::content::kept_root(host.root);
  ask.state = host.state;
  ask.logs = host.logs;
  ask.port = host.port;
  ask.map = map;
  if (!host.base_game.empty()) ask.extra = {"+set", "fs_basegame", std::string(host.base_game)};
  if (!host.mod.empty()) ask.extra.push_back("--mod=" + host.mod);
  for (const auto& [name, value] : settings) {
    // The server's name and password go on its command line, the password never into the cfg
    // file left on the disk; the bots are the window's (`sebot`); every other rule is a cfg line.
    if (name == "sv_hostname") {
      ask.name = value;
    } else if (name == "sv_password") {
      ask.password = value;
    } else if (name == "cl_bots") {
      continue;  // the window's `sebot` children join it (host_match), not the server's seats
    } else {
      // `set`, not the bare name: a rule may be the game's own, made only once its rules load,
      // after the cfg has run.
      ask.cfg.append("set ").append(name).append(" \"").append(value).append("\"\n");
    }
  }
  return ask;
}

int free_port(int first, const std::string& ip, int tries) {
  ge::net::Address at = ge::net::ipv4(0, 0, 0, 0, 0);
  if (!ip.empty() && !ge::net::parse_address(ip + ":0", at)) return 0;
  for (int i = 0; i < tries; i++) {
    const int port = first + i;
    if (port < 1 || port > 65535) break;
    at.port = static_cast<uint16_t>(port);
    ge::net::Transport t;
    if (!ge::net::open_udp_transport(t, at, nullptr)) continue;
    ge::net::close_transport(t);
    return port;
  }
  return 0;
}

namespace {

// A server program this window started: its state folder and record, as started.
struct Started {
  std::string state;
  gs::Hosted h;
  std::vector<std::pair<std::string, std::string>> remix;  // the window's, as it was last told
};

std::vector<Started>& window_started() {
  static std::vector<Started> all;
  return all;
}

// Whether `s` still runs as started: its record names the same process, alive.
bool still_ours(const Started& s) {
  gs::Hosted now;
  return gs::hosted_read(gs::hosted_path(s.state, s.h.port), now) && now.pid == s.h.pid &&
         gs::hosted_alive(now);
}

// The server this window started for `state` that still runs (its record into `out`), else the
// one on the game's port that the record says runs; false when neither does.
bool running_one(const DedicatedHost& host, gs::Hosted& out) {
  for (const Started& s : window_started())
    if (s.state == host.state && still_ours(s) &&
        gs::hosted_read(gs::hosted_path(s.state, s.h.port), out))
      return true;
  return gs::hosted_read(gs::hosted_path(host.state, host.port), out) && gs::hosted_alive(out);
}

// The port a new server takes: the game's, or the next free one, said when another; 0 (said)
// when none of them is free.
int port_for_new(ge::console::Console& c, int wanted, const std::string& ip) {
  const int port = free_port(wanted, ip);
  if (port == 0) {
    c.print("Ports " + std::to_string(wanted) + " to " + std::to_string(wanted + kPortTries - 1) +
            " are all taken by other programs on this computer, so the game cannot start. Close "
            "them, or quit the other game holding them.");
  } else if (port != wanted) {
    c.print("Port " + std::to_string(wanted) + " is taken by another program on this computer, " +
            "so your game uses port " + std::to_string(port) + ".");
  }
  return port;
}

bool same_folder(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}

}  // namespace

void add_window_dedicated(
    ge::console::Console& con, const std::string& prefs, const std::string* root,
    const profiles::GameProfile* const* game, const std::string* folder,
    std::function<const ge::server::ServerGame*(std::string_view id)> own_server,
    std::function<int(std::string_view id)> game_port,
    std::function<void(const std::string& server, int bots)> sebot_bots,
    std::function<std::vector<std::pair<std::string, std::string>>()> remix,
    std::function<bool(const std::string& address)> joined) {
  if (prefs.empty() || root == nullptr || game == nullptr) return;
  DedicatedHost host;
  host.program = gs::program_path(gs::self_dir(nullptr), "sesv");
  host.state = (std::filesystem::path(prefs) / "cli").string();
  host.logs = (std::filesystem::path(prefs) / "logs").string();
  host.own_server = std::move(own_server);
  host.game_port = std::move(game_port);
  host.sebot_bots = std::move(sebot_bots);
  host.remix = std::move(remix);
  host.joined = std::move(joined);
  host.now = [root, game, folder](DedicatedHost& h) {
    h.root = *root;
    const profiles::GameProfile& loaded = *game != nullptr ? **game : profiles::q1_game();
    h.game_id = loaded.id;
    h.base_game = &loaded != &profiles::q1_game() ? loaded.id : std::string_view();
    h.only = loaded.module_rules;
    // A mod's folder over the base one: the server plays it too.
    const ge::classic::content::Profile* content = ge::classic::content::find_profile(loaded.id);
    h.mod.clear();
    if (folder != nullptr && !folder->empty() && content != nullptr &&
        !same_folder(*folder, content->base_dir))
      h.mod = *folder;
  };
  add_dedicated_commands(con, host);
}

namespace {

// `host` with the window's game and install as they stand now (DedicatedHost::now), its port the
// game's own when none is set.
DedicatedHost current(const DedicatedHost& host) {
  DedicatedHost h = host;
  if (h.now) h.now(h);
  if (h.port <= 0 && h.game_port) h.port = h.game_port(h.game_id);
  if (h.port <= 0) h.port = 27500;
  return h;
}

// The server game the window plays `host`'s game on itself (DedicatedHost::own_server), or null.
const gs::ServerGame* local_game(const DedicatedHost& host) {
  return host.only && host.own_server ? host.own_server(host.game_id) : nullptr;
}

// The match on the window's own server (host_local.hpp): the running one told the rules and the
// map, or a new one started (always for a single-player arena, as the game's own `spmap` starts a
// new game); then joined.
void host_local_match(ge::console::Console& c, const DedicatedHost& host,
                      const gs::ServerGame& game, const std::string& map,
                      const std::vector<std::pair<std::string, std::string>>& rules,
                      std::string_view word) {
  LocalServer& local = local_server();
  const bool single = word != "map";
  local.asked = single ? "hostspmap" : "hostdedicated";
  for (const auto& [name, value] : rules)
    if (!ge::input::secret_setting(name))
      local.asked.append(" ").append(name).append(" \"").append(value).append("\"");
  // A match others join is never played on an arena's server, which listens to this computer alone.
  if (local_running(local) && !single && !local.loopback) {
    for (const auto& [name, value] : rules) {
      std::string set_line = "set ";
      set_line.append(name).append(" \"").append(value).append("\"");
      local.run.console(set_line);
    }
    std::string map_line = std::string(word) + " " + map;
    for (const auto& [name, value] : rules)
      map_line.append(" ").append(name).append(" \"").append(value).append("\"");
    local.run.console(map_line);
    const std::string there = "127.0.0.1:" + std::to_string(local.port);
    if (!host.joined || !host.joined(there)) c.insert("connect " + there + "\n");
    return;
  }
  DedicatedHost h = host;
  h.program.clear();
  local_stop(local);  // its port free for the new one
  // A single-player arena is the window's alone: its server listens on 127.0.0.1, nothing opened
  // to the network.
  const std::string ip = single ? "127.0.0.1" : "";
  h.port = port_for_new(c, host.port, ip);
  if (h.port == 0) return;
  gs::SpawnAsk ask = dedicated_ask(h, map, rules);
  if (single) ask.extra.insert(ask.extra.end(), {"+set", "net_ip", ip});
  std::string why;
  if (!local_start(local, ask, game, why)) {
    c.print("The game could not be started: " + why);
    return;
  }
  local.loopback = single;
  c.insert("connect 127.0.0.1:" + std::to_string(local.port) + "\n");
}

// The match `a` names (a map, then rules and values) started on this machine's own server, or the
// running one changed to it, and joined. `word` is the server's word for the map: `map`, or the
// single-player game's (`spmap`). A running server is told each rule (`set`) before the word; a
// new one is started with them, so a caller starting the single-player game names its rules too.
// The single-player word always starts a new one, the running one stopped first.
void host_match(ge::console::Console& c, const DedicatedHost& host, const ge::console::Args& a,
                std::string_view word) {
  if (a.size() < 2 || a.size() % 2 != 0) {
    c.print("Name a map, then each rule and its value.");
    return;
  }
  std::vector<std::pair<std::string, std::string>> rules;
  // The window's remix first, the rules asked after it.
  std::vector<std::pair<std::string, std::string>> remix;
  if (host.remix) remix = host.remix();
  const bool plays_remix =
      host.only || std::find(remix.begin(), remix.end(),
                             std::pair<std::string, std::string>("cr_enabled", "1")) != remix.end();
  if (plays_remix)
    for (const auto& [name, value] : remix) {
      bool asked = false;
      for (size_t i = 2; i + 1 < a.size(); i += 2) asked = asked || a[i] == name;
      if (!asked) rules.emplace_back(name, value);
    }
  for (size_t i = 2; i + 1 < a.size(); i += 2) rules.emplace_back(a[i], a[i + 1]);
  const bool single = word != "map";
  // The window's own match relays its players' voices when he wants voice himself (`cl_voip`), as
  // a match of its own rules does.
  const ge::console::Cvar* voip = host.only && !single ? c.cvars().find("cl_voip") : nullptr;
  if (voip != nullptr && voip->on() &&
      std::none_of(rules.begin(), rules.end(), [](const auto& r) { return r.first == "sv_voip"; }))
    rules.emplace_back("sv_voip", "1");
  if (const gs::ServerGame* own = local_game(host); own != nullptr) {
    host_local_match(c, host, *own, a[1], rules, word);
    return;
  }
  gs::Hosted was;
  bool alive = running_one(host, was);
  const std::string there = "127.0.0.1:" + std::to_string(alive ? was.port : host.port);
  // A single-player arena is a new game on a fresh server, as the game's own `spmap` starts one:
  // the one running (another match, its bots, a program older than this window) is stopped and
  // the arena started in its place, so the window joins the arena and never the map before it.
  if (alive && single) {
    std::string why;
    if (!gs::stop_hosted(host.state, was, why)) {
      c.print("Your server did not stop for the arena: " + why + ".");
      return;
    }
    alive = false;
  }
  if (alive) {
    if (host.only) {  // the map asked for is the match wanted: the server changes to it
      std::string why;
      bool told = true;
      for (const auto& [name, value] : rules) {
        std::string line = "set ";
        line.append(name).append(" \"").append(value).append("\"");
        told = told && gs::hosted_command(host.state, was.port, line, why);
      }
      // The rules go on the map's line too: the server's console may hand the lines before it
      // to the match only on its next frame, after the map has started.
      std::string map_line = std::string(word) + " " + a[1];
      for (const auto& [name, value] : rules)
        map_line.append(" ").append(name).append(" \"").append(value).append("\"");
      if (!told || !gs::hosted_command(host.state, was.port, map_line, why)) {
        c.print("Your server did not take the map: " + why + ".");
        return;
      }
      c.print("Your server on port " + std::to_string(was.port) + " changes to " + a[1] + ".");
      c.insert("connect " + there + "\n");
      return;
    }
    c.print("Your server is already running on port " + std::to_string(was.port) +
            ": joining it. Stop it from the host page to start another.");
    c.insert("connect " + there + "\n");
    return;
  }
  if (!std::filesystem::exists(host.program) && (host.only || single)) {
    c.print(
        "The game's server is not installed beside the game, so the match cannot be started "
        "here.");
    return;
  }
  if (!std::filesystem::exists(host.program)) {
    c.print(
        "The dedicated server is not installed beside the game, so the match is hosted here "
        "instead.");
    c.insert("map " + a[1] + "\n");
    return;
  }
  DedicatedHost at = host;
  at.port = port_for_new(c, host.port, "");
  if (at.port == 0) return;
  gs::Hosted h;
  std::string why;
  if (!gs::spawn_server(dedicated_ask(at, a[1], rules), h, why)) {
    c.print("The server could not be started: " + why + ".");
    return;
  }
  window_started().push_back({host.state, h, host.only ? decltype(remix){} : std::move(remix)});
  if (at.sebot_bots)
    for (const auto& [name, value] : rules)
      if (name == "cl_bots" && std::atoi(value.c_str()) > 0)
        at.sebot_bots("127.0.0.1:" + std::to_string(at.port), std::atoi(value.c_str()));
  c.print("Started your server on port " + std::to_string(at.port) +
          ". It stops when you quit or switch games; friends join this machine on that port.");
  c.insert("connect 127.0.0.1:" + std::to_string(at.port) + "\n");
}

}  // namespace

void add_dedicated_commands(ge::console::Console& con, const DedicatedHost& host) {
  con.add_command(
      "hostdedicated",
      "hostdedicated <map> [<setting> <value>]...: Starts this game's own server program on this "
      "machine with those settings, and joins it.",
      // Held in a std::function: what it throws reaches its caller.
      // NOLINTNEXTLINE(bugprone-exception-escape)
      [host](ge::console::Console& c, const ge::console::Args& a) {
        host_match(c, current(host), a, "map");
      });
  con.add_command(
      "hostspmap",
      "hostspmap <map> [<setting> <value>]...: Starts a single-player arena on this game's own "
      "server on this machine, and joins it.",
      // Held in a std::function: what it throws reaches its caller.
      // NOLINTNEXTLINE(bugprone-exception-escape)
      [host](ge::console::Console& c, const ge::console::Args& a) {
        const DedicatedHost h = current(host);
        if (!h.only) {
          c.print("This game has no single-player arenas of its own server's.");
          return;
        }
        host_match(c, h, a, "spmap");
      });
  con.set_command_related("hostdedicated", "stopdedicated");
  con.set_command_related("hostspmap", "hostdedicated hostline");
  con.add_command("stopdedicated",
                  "stopdedicated: Stops the server this computer started from the host page.",
                  // Held in a std::function: what it throws reaches its caller.
                  // NOLINTNEXTLINE(bugprone-exception-escape)
                  [host](ge::console::Console& c, const ge::console::Args&) {
                    if (LocalServer& local = local_server(); local_running(local)) {
                      local_stop(local);
                      c.print("Stopped your game's server.");
                      return;
                    }
                    const DedicatedHost now = current(host);
                    gs::Hosted h;
                    if (!running_one(now, h)) {
                      c.print("No server you started is running.");
                      return;
                    }
                    std::string why;
                    if (!gs::stop_hosted(now.state, h, why)) {
                      c.print("The server did not stop: " + why + ".");
                      return;
                    }
                    c.print("Stopped your server on port " + std::to_string(h.port) + ".");
                  });
  con.set_command_related("stopdedicated", "hostdedicated");
  con.add_command("hostline",
                  "hostline <line>: Runs a line on the console of the server this computer "
                  "started (a single-player arena played again).",
                  // Held in a std::function: what it throws reaches its caller.
                  // NOLINTNEXTLINE(bugprone-exception-escape)
                  [host](ge::console::Console& c, const ge::console::Args& a) {
                    std::string why;
                    if (a.size() < 2) {
                      c.print("Say what your server should run.");
                    } else if (LocalServer& local = local_server(); local_running(local)) {
                      local.run.console(a.rest(0));
                    } else if (gs::Hosted h; !running_one(current(host), h)) {
                      c.print("No server you started is running.");
                    } else if (!gs::hosted_command(host.state, h.port, a.rest(0), why)) {
                      c.print("Your server did not take it: " + why + ".");
                    }
                  });
  con.set_command_related("hostline", "hostdedicated stopdedicated");
}

namespace {
constexpr std::string_view kHeldWords[] = {"hostdedicated", "hostspmap"};
}

void hold_host_words(ge::console::Console& con, HeldHosts& held) {
  for (const std::string_view word : kHeldWords)
    con.add_command(word,
                    std::string(word) +
                        " <map> [<setting> <value>]...: Starts a match on this "
                        "machine once the game is up.",
                    [&held](ge::console::Console&, const ge::console::Args& a) {
                      held.lines.push_back(a[0] + " " + std::string(a.rest(0)));
                    });
}

bool run_held_hosts(ge::console::Console& con, HeldHosts& held) {
  // Every hosting window has `stopdedicated` beside them.
  if (!con.has_command("stopdedicated"))
    for (const std::string_view word : kHeldWords) con.remove_command(word);
  const std::vector<std::string> lines = std::exchange(held.lines, {});
  for (const std::string& line : lines) con.execute(line);
  return !lines.empty();
}

bool window_servers_run() { return !window_started().empty(); }

int window_servers_told(const std::vector<std::pair<std::string, std::string>>& rules) {
  int sent = 0;
  for (Started& s : window_started()) {
    if (s.remix.empty() || s.remix == rules || !still_ours(s)) continue;
    for (const auto& [name, value] : rules) {
      if (std::find(s.remix.begin(), s.remix.end(), std::pair(name, value)) != s.remix.end())
        continue;
      std::string why;
      std::string line = "set ";
      line.append(name).append(" \"").append(value).append("\"");
      sent += gs::hosted_command(s.state, s.h.port, line, why);
    }
    s.remix = rules;
  }
  return sent;
}

bool stop_window_servers() {
  bool any = false;
  if (LocalServer& local = local_server(); local_running(local)) {
    local_stop(local);
    any = true;
  }
  for (const Started& s : window_started()) {
    if (!still_ours(s)) continue;
    std::string why;  // a server that will not stop is left; the next start passes its port over
    any = gs::stop_hosted(s.state, s.h, why) || any;
  }
  window_started().clear();
  return any;
}

}  // namespace shooters_edge::client
