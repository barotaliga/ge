// The host page's dedicated server, defined (host_dedicated.hpp).
//
// ge:summary The host page's dedicated server, defined: the ask, start or join, stop
// ge:keywords hostdedicated stopdedicated dedicated_ask add_dedicated_commands
// ge:skill net ui
// ge:test tests/shooters_edge_host_dedicated_test.cpp
#include "shooters_edge/client/host_dedicated.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>

#include "server/process.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/host_local.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace gs = ge::server;

gs::SpawnAsk dedicated_ask(const DedicatedHost& host, const std::string& map,
                           const std::vector<std::pair<std::string, std::string>>& settings) {
  gs::SpawnAsk ask;
  ask.program = host.program;
  ask.root = host.root;
  ask.state = host.state;
  ask.logs = host.logs;
  ask.port = host.port;
  ask.map = map;
  if (!host.base_game.empty()) ask.extra = {"+set", "fs_basegame", std::string(host.base_game)};
  if (!host.mod.empty()) ask.extra.push_back("--mod=" + host.mod);
  for (const auto& [name, value] : settings) {
    // The server's name, password and bots go on its command line, the password never into the
    // cfg file left on the disk; every other rule is a cfg line.
    if (name == "sv_hostname") {
      ask.name = value;
    } else if (name == "sv_password") {
      ask.password = value;
    } else if (name == "sv_bots") {
      ask.bots = std::atoi(value.c_str());
    } else {
      // `set`, not the bare name: a rule may be the game's own, made only once its rules load,
      // after the cfg has run.
      ask.cfg.append("set ").append(name).append(" \"").append(value).append("\"\n");
    }
  }
  return ask;
}

namespace {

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
    std::function<const ge::server::ServerGame*(std::string_view id)> own_server) {
  if (prefs.empty() || root == nullptr || game == nullptr) return;
  DedicatedHost host;
  host.program = gs::program_path(gs::self_dir(nullptr), "sesv");
  host.state = (std::filesystem::path(prefs) / "cli").string();
  host.logs = (std::filesystem::path(prefs) / "logs").string();
  host.own_server = std::move(own_server);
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

// `host` with the window's game and install as they stand now (DedicatedHost::now).
DedicatedHost current(const DedicatedHost& host) {
  DedicatedHost h = host;
  if (h.now) h.now(h);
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
  if (local_running(local) && word == "map") {
    for (const auto& [name, value] : rules) {
      std::string set_line = "set ";
      set_line.append(name).append(" \"").append(value).append("\"");
      local.run.console(set_line);
    }
    std::string map_line = std::string(word) + " " + map;
    for (const auto& [name, value] : rules)
      map_line.append(" ").append(name).append(" \"").append(value).append("\"");
    local.run.console(map_line);
    c.insert("connect 127.0.0.1:" + std::to_string(local.port) + "\n");
    return;
  }
  DedicatedHost h = host;
  h.program.clear();
  std::string why;
  if (!local_start(local, dedicated_ask(h, map, rules), game, why)) {
    c.print("The game could not be started: " + why);
    return;
  }
  c.insert("connect 127.0.0.1:" + std::to_string(local.port) + "\n");
}

// The match `a` names (a map, then rules and values) started on this machine's own server, or the
// running one changed to it, and joined. `word` is the server's word for the map: `map`, or the
// single-player game's (`spmap`). A running server is told each rule (`set`) before the word; a
// new one is started with them, so a caller starting the single-player game names its rules too.
// The single-player word always starts a new one, the running one stopped first.
void host_match(ge::console::Console& c, const DedicatedHost& host, const ge::console::Args& a,
                std::string_view word) {
  const std::string here = "127.0.0.1:" + std::to_string(host.port);
  if (a.size() < 2 || a.size() % 2 != 0) {
    c.print("Name a map, then each rule and its value.");
    return;
  }
  std::vector<std::pair<std::string, std::string>> rules;
  for (size_t i = 2; i + 1 < a.size(); i += 2) rules.emplace_back(a[i], a[i + 1]);
  const bool single = word != "map";
  if (const gs::ServerGame* own = local_game(host); own != nullptr) {
    host_local_match(c, host, *own, a[1], rules, word);
    return;
  }
  gs::Hosted was;
  bool alive =
      gs::hosted_read(gs::hosted_path(host.state, host.port), was) && gs::hosted_alive(was);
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
        told = told && gs::hosted_command(host.state, host.port, line, why);
      }
      // The rules go on the map's line too: the server's console may hand the lines before it
      // to the match only on its next frame, after the map has started.
      std::string map_line = std::string(word) + " " + a[1];
      for (const auto& [name, value] : rules)
        map_line.append(" ").append(name).append(" \"").append(value).append("\"");
      if (!told || !gs::hosted_command(host.state, host.port, map_line, why)) {
        c.print("Your server did not take the map: " + why + ".");
        return;
      }
      c.print("Your server on port " + std::to_string(host.port) + " changes to " + a[1] + ".");
      c.insert("connect " + here + "\n");
      return;
    }
    c.print("Your server is already running on port " + std::to_string(host.port) +
            ": joining it. Stop it from the host page to start another.");
    c.insert("connect " + here + "\n");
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
  gs::Hosted h;
  std::string why;
  if (!gs::spawn_server(dedicated_ask(host, a[1], rules), h, why)) {
    c.print("The server could not be started: " + why + ".");
    return;
  }
  c.print("Started your server on port " + std::to_string(host.port) +
          ". It keeps running when you quit; friends join this machine on that port.");
  c.insert("connect " + here + "\n");
}

}  // namespace

void add_dedicated_commands(ge::console::Console& con, const DedicatedHost& host) {
  con.add_command(
      "hostdedicated",
      "hostdedicated <map> [<setting> <value>]...: Starts this game's own server program on this "
      "machine with those settings, and joins it.",
      [host](ge::console::Console& c, const ge::console::Args& a) {
        host_match(c, current(host), a, "map");
      });
  con.add_command(
      "hostspmap",
      "hostspmap <map> [<setting> <value>]...: Starts a single-player arena on this game's own "
      "server on this machine, and joins it.",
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
  con.add_command(
      "stopdedicated", "stopdedicated: Stops the server this computer started from the host page.",
      [host](ge::console::Console& c, const ge::console::Args&) {
        if (LocalServer& local = local_server(); local_running(local)) {
          local_stop(local);
          c.print("Stopped your game's server.");
          return;
        }
        gs::Hosted h;
        if (!gs::hosted_read(gs::hosted_path(host.state, host.port), h) || !gs::hosted_alive(h)) {
          c.print("No server you started is running.");
          return;
        }
        std::string why;
        if (!gs::stop_hosted(host.state, h, why)) {
          c.print("The server did not stop: " + why + ".");
          return;
        }
        c.print("Stopped your server on port " + std::to_string(host.port) + ".");
      });
  con.set_command_related("stopdedicated", "hostdedicated");
  con.add_command("hostline",
                  "hostline <line>: Runs a line on the console of the server this computer "
                  "started (a single-player arena played again).",
                  [host](ge::console::Console& c, const ge::console::Args& a) {
                    std::string why;
                    if (a.size() < 2) {
                      c.print("Say what your server should run.");
                    } else if (LocalServer& local = local_server(); local_running(local)) {
                      local.run.console(a.rest(0));
                    } else if (!gs::hosted_command(host.state, host.port, a.rest(0), why)) {
                      c.print("Your server did not take it: " + why + ".");
                    }
                  });
  con.set_command_related("hostline", "hostdedicated stopdedicated");
}

}  // namespace shooters_edge::client
