// A dedicated server's process, defined: the flags and server.cfg into the settings, the sockets,
// the run loop with its status lines and digest, the input log, the replay.
//
// ge:summary The dedicated server's process: configure, sockets, the run loop, log and replay
// ge:keywords server_main server_configure flags server-cfg run-loop realtime status digest
// ge:skill net
// ge:test tests/server_core_test.cpp
#include "server/main.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <utility>

#if defined(_WIN32)
#include <io.h>
#else
#include <signal.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "console/clock_macros.hpp"
#include "console/commands_file.hpp"
#include "console/lex.hpp"
#include "core/num.hpp"
#include "loop/game_speed.hpp"
#include "net/address.hpp"
#include "net/net_commands.hpp"
#include "net/packet_log.hpp"
#include "net/rates.hpp"
#include "net/udp_socket.hpp"
#include "server/accounts.hpp"
#include "server/admin.hpp"
#include "server/autorecord.hpp"
#include "server/console_log.hpp"
#include "server/demo_folder.hpp"
#include "server/demo_master.hpp"
#include "server/error_storm.hpp"
#include "server/hand_record.hpp"
#include "server/macros.hpp"
#include "server/main_internal.hpp"
#include "server/net_restart.hpp"
#include "server/pace.hpp"
#include "server/pov_record.hpp"
#include "server/record.hpp"
#include "server/router.hpp"
#include "server/scale_run.hpp"
#include "server/spectators.hpp"
#include "server/terminal.hpp"

namespace ge::server {

using namespace main_detail;

namespace {

namespace gn = ge::net;

// THE FLAGS, as data: `server_configure` refuses a flag no row names, and `--help` and the
// reference manual list every one. A row with a cvar sets that cvar (`--name=Arena` is `+set
// sv_hostname Arena`); `group` splits `--help` into its paragraphs.
struct ServerFlag {
  const char* flag;
  const char* arg;   // "" a switch
  const char* cvar;  // the cvar it sets, or nullptr
  const char* help;
  int group;
};
constexpr ServerFlag kServerFlags[] = {
    {"--name", "TEXT", "sv_hostname", "the name in the browser and the lobby", 0},
    {"--description", "TEXT", "sv_description", "a line under the name", 0},
    {"--ip", "ADDR", "net_ip", "the address to listen on (default every interface)", 0},
    {"--port", "N", "net_port", "the UDP port", 0},
    {"--maxclients", "N", "sv_maxclients", "player slots", 0},
    {"--map", "NAME", "sv_map", "the map", 0},
    {"--lobby", "1", "sv_lobby", "warm up every map until everyone is ready", 0},
    {"--seed", "N", "sv_seed", "the run's seed", 0},
    {"--password", "TEXT", "sv_password", "joining takes it", 0},
    {"--visibility", "V", "sv_visibility", "lan, invite or listed", 0},
    {"--motd", "TEXT", "sv_motd", "the message a player sees on joining", 0},
    {"--admin", "TEXT", "sv_admin", "how to reach the server's owner", 0},
    {"--tvport", "N", "sv_tvport", "spectators watch on this port, behind a delay (default none)",
     0},
    {"--tvdelay", "S", "sv_tvdelay", "how far behind the match they see it (default 45 s)", 0},
    {"--root", "PATH", nullptr, "where the game directories are (default here)", 1},
    {"--keep", "PATH", nullptr,
     "where the server's own files go, in folders named as --root's, and where its cfgs are read "
     "after --root's (default --root)",
     1},
    {"--base", "DIR", nullptr, "the base game directory, its server.cfg read first", 1},
    {"--mod", "A,B", nullptr, "mods over the base, lowest first: each one's server.cfg after it",
     1},
    {"--cfg", "NAME", nullptr, "a profile: NAME.cfg from the highest directory that has one", 1},
    {"--explain", "[=PREFIX]", nullptr,
     "print each server value, where it was set and what it overrode", 1},
    {"--for", "S", nullptr,
     "seconds of server time to run, as fast as it can unless --realtime (none: paced to the "
     "wall clock until stopped; 0 runs until stopped)",
     2},
    {"--status", "S", nullptr, "a status line every S seconds of server time (default 5; 0 none)",
     2},
    {"--realtime", "", nullptr, "pace the frames to the wall clock (a server people play on)", 2},
    {"--offline", "", nullptr, "no socket: the game alone", 2},
    {"--log", "PATH", nullptr, "write the run's input log here", 2},
    {"--record", "PATH", nullptr, "record the match, every player's part, as it runs (a .ged file)",
     2},
    {"--replay", "PATH", nullptr, "replay an input log and name the first frame that leaves it", 2},
    {"--commands", "PATH", nullptr,
     "run each console line added to this file (mod NAME switches mods; @PORT LINE runs it on "
     "one server of --ports)",
     2},
    {"--ports", "N,N", nullptr,
     "host a server on each port (or range, 27500-27503) in this one process, each reading "
     "servers/<port>.cfg after server.cfg; typed lines go to one (@PORT picks it)",
     2},
    {"--scale", "[=FILE]", nullptr,
     "serve every game of scaling.cfg, one port a game, starting a server as the last one gets "
     "players and ending it when they have gone (default FILE: scaling.cfg in the servers folder)",
     2},
    {"--manual", "PATH", nullptr,
     "write every setting, command and flag for the reference manual, then quit", 2},
    {"--help", "", nullptr, "this", 2},
};

// The game's own default a flag's help adds ("" none).
std::string flag_default(const ServerFlag& f, const ServerGame& game) {
  const std::string_view name = f.flag;
  if (name == "--port") return "default " + std::to_string(game.default_port);
  if (name == "--maxclients")
    return "1.." + std::to_string(game.max_clients < kMaxClients ? game.max_clients : kMaxClients);
  if (name == "--map") return "default " + std::string(game.default_map);
  if (name == "--base") return "default " + std::string(game.base_dir);
  return "";
}

// Files are named from the root (the layers' own paths: `mymod/server.cfg`); a name the root does
// not have is looked for the way the game looks: in the top mod's directory, the mods under it,
// then the base game's (a mod's server.cfg that runs `exec mymod.cfg`). With `--keep` each of
// those is looked for there first, and the console writes there (its search path's first).
// `sv_mod` says which mods.
void mount(console::Console& con, const ServerCfg& cfg) {
  std::vector<std::filesystem::path> roots;
  if (!cfg.keep.empty()) roots.emplace_back(cfg.keep);
  roots.emplace_back(cfg.root.empty() ? "." : cfg.root);
  std::vector<std::filesystem::path> search = roots;
  const auto add = [&](const std::string& dir) {
    for (const std::filesystem::path& r : roots) search.push_back(r / dir);
  };
  for (auto m = cfg.mods.rbegin(); m != cfg.mods.rend(); ++m) add(*m);
  add(cfg.base);
  con.set_search_path(std::move(search));
  con.cvars().set("sv_mod", joined(cfg.mods), console::Source::code);
  std::vector<std::string> names = console::tokenize(cfg.scope_names);
  names.push_back(cfg.base);
  names.insert(names.end(), cfg.mods.begin(), cfg.mods.end());
  con.cvars().set_scope_names(std::move(names));
}

// The layers read (config.hpp) with the command line kept in `cfg`. Reading sets what a restart
// would: the latched settings take their values at once, quietly, and are latched again for the
// server's own console. With `fresh` every server value goes back to its fallback first (a mod
// switch), so a value only the old mod set does not stay.
bool read_layers(console::Console& con, ServerCfg& cfg, bool fresh, std::string& error) {
  std::vector<console::Cvar*> latched;
  for (console::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & console::kServer) != 0 && (v->flags & console::kLatch) != 0) {
      v->flags &= ~uint32_t{console::kLatch};
      latched.push_back(v);
    }
  }
  if (fresh) {
    for (console::Cvar* v : con.cvars().sorted()) {
      if ((v->flags & console::kServer) == 0 || v->name == "sv_mod") continue;
      con.cvars().reset(*v, console::Source::code);
      v->explicit_set = false;
    }
  }
  const bool ok = load_server_cfg(con, cfg, cfg.line, error);
  for (console::Cvar* v : latched) v->flags |= console::kLatch;
  return ok;
}

bool number(const std::string& key, const std::string& val, double& out, std::string& error) {
  char* end = nullptr;
  out = std::strtod(val.c_str(), &end);
  if (val.empty() || *end != '\0') {
    error = "flag " + key + " needs a number, got '" + val + "'";
    return false;
  }
  return true;
}

bool read_bytes(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

int replay(const ServerGame& game, const ServerConfig& c) {
  std::vector<uint8_t> bytes;
  if (!read_bytes(c.replay, bytes)) {
    std::fprintf(stderr, "%s: cannot read %s: check the path\n", game.binary, c.replay.c_str());
    return 1;
  }
  if (!game.replay) {
    std::fprintf(stderr, "%s: this game keeps no input logs, so --replay does nothing here\n",
                 game.binary);
    return 1;
  }
  ServerReplay r;
  std::string error;
  if (!game.replay(bytes, r, error)) {
    std::fprintf(stderr, "%s: %s: %s\n", game.binary, c.replay.c_str(), error.c_str());
    return 1;
  }
  if (r.first_diverged >= 0) {
    std::printf(
        "replay: %s leaves the log at frame %d of %d; "
        "compare the state there with the run that wrote it\n",
        c.replay.c_str(), r.first_diverged, r.frames);
    return 2;
  }
  std::printf("replay: %s agrees on all %d frames; digest %016llx\n", c.replay.c_str(), r.frames,
              static_cast<unsigned long long>(r.digest));
  return 0;
}

}  // namespace

namespace main_detail {

int ServerProcess::configure(const std::vector<std::string>& args, const ServerGame& game,
                             const console::ManualInfo& manual) {
  // THE MANUAL (`--manual`): the program, its game and every flag, its own main's first.
  console::ManualInfo info = manual;
  if (info.program.id.empty())
    info.program = {game.binary, std::string(game.title) + " server", {}, {}};
  for (console::FlagDoc& f : server_flag_docs(game)) info.flags.push_back(std::move(f));
  con.set_manual(std::move(info));
  con.set_sink([](std::string_view line) {
    std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
  });
  // The clock's macros ($com_date, $com_time, $com_uptime, $com_uptime_long, $random) for an
  // operator's scripts and messages, as a player's console has them.
  const auto born = std::chrono::steady_clock::now();
  console::add_clock_macros(
      con,
      {.local =
           [] {
             const std::time_t t = std::time(nullptr);
             std::tm out{};
#if defined(_WIN32)
             localtime_s(&out, &t);
#else
             localtime_r(&t, &out);
#endif
             return out;
           },
       .uptime_s =
           [born] {
             return std::chrono::duration<double>(std::chrono::steady_clock::now() - born).count();
           },
       .seed = static_cast<uint32_t>(wall_unix_us())});
  // `macrolist [filter]`: each `$` macro (its name in 16 columns, then what it gives now), the
  // filter a wildcard on the name; then "<shown> of <all> macros".
  con.add_command("macrolist", "macrolist [filter]: every $ macro and what it gives now",
                  [](console::Console& cn, const console::Args& a) {
                    cn.print(server_macro_list(cn, a.size() > 1 ? a[1] : ""));
                  });
  con.set_command_related("macrolist", "draw");
  // Each line the terminal prints, as it is.
  con.set_sink([](std::string_view line) { terminal_print("", line); });
  process_features(features, admin, order, game);
  std::string error;
  if (!server_configure(con, args, c, cfg, game, error, &features)) {
    say(stderr, "%s: %s\n", game.binary, error.c_str());
    return 1;
  }
  if (c.explain) {
    std::string read = "read:";
    for (const std::string& f : cfg.read) read += " " + f;
    say(stdout, "%s%s\n%s", read.c_str(), cfg.read.empty() ? " (no cfg file)" : "",
        explain(con, cfg, c.explain_prefix).c_str());
    return 0;
  }
  return -1;
}

}  // namespace main_detail

namespace {

// One server, from its command line `args` (the flags and `+commands`) to its end.
int serve_one(const std::vector<std::string>& args, const ServerGame& game,
              const console::ManualInfo& manual) {
  const auto p = std::make_unique<ServerProcess>();
  if (const int code = p->configure(args, game, manual); code >= 0) return code;
  return p->c.replay.empty() ? run(game, p->con, p->c, p->cfg, p->features) : replay(game, p->c);
}

// `--ports=27500,27501` (or a range, `27500-27503`, or both) taken out of `args` into `ports`, in
// the order given; nothing when it is not there. False with `error` for a port that is no port, one
// given twice, and a flag that cannot be shared by several servers.
bool take_ports(std::vector<std::string>& args, std::vector<int>& ports, std::string& error) {
  std::string list;
  bool found = false;
  for (auto it = args.begin(); it != args.end();) {
    if (it->rfind("--ports", 0) == 0 && (it->size() == 7 || (*it)[7] == '=')) {
      found = true;
      list = it->size() > 8 ? it->substr(8) : "";
      it = args.erase(it);
    } else {
      ++it;
    }
  }
  if (!found) return true;
  const auto number = [](const std::string& w) {
    int v = 0;
    if (w.empty() || w.size() > 5) return 0;
    for (const char ch : w) {
      if (ch < '0' || ch > '9') return 0;
      v = v * 10 + (ch - '0');
    }
    return v <= 65535 ? v : 0;
  };
  for (const std::string& part : split_commas(list)) {
    const size_t dash = part.find('-');
    const int from = number(part.substr(0, dash));
    const int to = dash == std::string::npos ? from : number(part.substr(dash + 1));
    if (from == 0 || to == 0 || to < from || to - from >= 256) {
      error = "--ports: '" + part +
              "' is not a port (1 to 65535) or a range of up to 256 of them; give them as "
              "--ports=27500,27501 or --ports=27500-27503";
      return false;
    }
    for (int p = from; p <= to; p++) {
      if (std::find(ports.begin(), ports.end(), p) != ports.end()) {
        error = "--ports: port " + std::to_string(p) + " is given twice; give each port once";
        return false;
      }
      ports.push_back(p);
    }
  }
  if (ports.empty()) {
    error = "--ports needs the ports: --ports=27500,27501 or --ports=27500-27503";
    return false;
  }
  for (const std::string& a : args) {
    const std::string key = a.substr(0, a.find('='));
    for (const char* lone : {"--port", "--offline", "--replay", "--record", "--log", "--manual"}) {
      if (key != lone) continue;
      error = "--ports cannot go with " + key +
              (key == "--port" ? ": --ports gives each server its port"
                               : ", which one server takes alone; set what differs per port in "
                                 "servers/<port>.cfg, or run that server on its own");
      return false;
    }
  }
  return true;
}

// The servers of `--ports` in one process (the Host above): each its own thread running
// `serve_one` with `--port=<its port>` added, taking turns. 0 when every one ended well, else the
// first failure's code.
int host_main(const std::vector<std::string>& args, const std::vector<int>& ports,
              const ServerGame& game, const console::ManualInfo& manual) {
  const auto args_of = [&](int port) {
    std::vector<std::string> a = args;
    // A flag, so before any `+command` (server_configure turns flags into `+set` lines first).
    a.insert(a.begin(), "--port=" + std::to_string(port));
    return a;
  };
  const bool explaining = std::any_of(
      args.begin(), args.end(), [](const std::string& a) { return a.rfind("--explain", 0) == 0; });
  if (explaining) {  // each server's values, one after the other
    int code = 0;
    for (const int port : ports) {
      g_tag = "[" + std::to_string(port) + "] ";
      const int one = serve_one(args_of(port), game, manual);
      if (code == 0) code = one;
    }
    g_tag.clear();
    return code;
  }
  Host host;
  host.ports = ports;
  host.inbox.resize(ports.size());
  host.running.assign(ports.size(), true);
  std::string list;
  for (const int p : ports) list += (list.empty() ? "" : ", ") + std::to_string(p);
  std::printf(
      "%s: %zu servers in this process, on ports %s; each reads servers/<port>.cfg after "
      "server.cfg. Typed lines go to port %d: @PORT picks another, @PORT LINE runs a line on "
      "one, @all LINE on every one, @ lists them\n",
      game.binary, ports.size(), list.c_str(), ports.front());
  std::fflush(stdout);
  g_host = &host;
  std::vector<int> codes(ports.size(), 0);
  std::vector<std::thread> threads;
  threads.reserve(ports.size());
  for (size_t i = 0; i < ports.size(); i++) {
    threads.emplace_back([&, i] {
      g_index = i;
      g_tag = "[" + std::to_string(ports[i]) + "] ";
      std::unique_lock<std::mutex> hold(host.turn);
      try {
        codes[i] = serve_one(args_of(ports[i]), game, manual);
      } catch (const std::exception& e) {
        say(stderr,
            "%s: stopped by an uncaught exception: %s. This is a bug: run this port's server "
            "alone (--port=%d) under lldb or gdb with a breakpoint on __cxa_throw.\n",
            game.binary, e.what(), ports[i]);
        codes[i] = 1;
      }
      // Ended: the terminal and the untagged lines move on to the next server still running.
      host.running[i] = false;
      for (size_t step = 1; step < ports.size(); step++) {
        const size_t next = (i + step) % ports.size();
        if (!host.running[next]) continue;
        if (host.terminal == i) host.terminal = next;
        if (host.selected == i) host.selected = next;
        break;
      }
      say(stdout, "ended (%d)\n", codes[i]);
      std::fflush(stdout);
    });
  }
  for (std::thread& t : threads) t.join();
  g_host = nullptr;
  for (const int code : codes)
    if (code != 0) return code;
  return 0;
}

int main_body(int argc, char** argv, const ServerGame& game, const console::ManualInfo& manual) {
  std::vector<std::string> args;
  for (int i = 1; i < argc; i++) {
    if (std::strcmp(argv[i], "--help") == 0) {
      std::fputs(server_help(game).c_str(), stdout);
      return 0;
    }
    args.emplace_back(argv[i]);
  }
  std::vector<int> ports;
  std::string error;
#if !defined(GE_NO_PROCESSES)
  for (size_t i = 0; i < args.size(); i++) {
    if (args[i] != "--scale" && args[i].rfind("--scale=", 0) != 0) continue;
    const std::string file = args[i].size() > 8 ? args[i].substr(8) : "";
    args.erase(args.begin() + static_cast<std::ptrdiff_t>(i));
    return scale_main(args, file, game);
  }
#endif
  if (!take_ports(args, ports, error)) {
    std::fprintf(stderr, "%s: %s\n", game.binary, error.c_str());
    return 1;
  }
  return ports.empty() ? serve_one(args, game, manual) : host_main(args, ports, game, manual);
}

}  // namespace

void process_features(Features& f, AdminFeatures& admin, OrderFeatures& order,
                      const ServerGame& game) {
  if (game.serve == nullptr) {
    f.list = admin_features(admin);
    f.list.push_back(order_talk_feature(order));  // sv_talkdebt
  } else {
    f.list.push_back(admin_log_feature(admin));  // the game's own: its lines, sv_log_file
  }
}

bool server_configure(console::Console& con, const std::vector<std::string>& args, ServerConfig& c,
                      ServerCfg& cfg, const ServerGame& game, std::string& error,
                      Features* features) {
  add_server_cvars(con.cvars(), c, game);
  if (features) {
    features_attach(*features, con);
    add_feature_names(con.cvars(), game);
  }
  cfg.base = game.base_dir;
  std::vector<std::string> line;  // the command line as `+commands`, flags first
  std::vector<std::string> rest;  // the `+commands` given, after the flags
  bool timed = false;             // --for given
  for (size_t i = 0; i < args.size(); i++) {
    const std::string& a = args[i];
    if (a.rfind("--", 0) != 0) {
      // The first command needs no `+` (`map dm2`); it gets one here, since the flags' `+set`
      // lines go before it.
      rest.push_back(rest.empty() && (a.empty() || a[0] != '+') ? "+" + a : a);
      continue;
    }
    const size_t eq = a.find('=');
    const std::string key = a.substr(0, eq);
    const std::string val = eq == std::string::npos ? "" : a.substr(eq + 1);
    const bool has_val = eq != std::string::npos;
    bool known = false;
    const ServerFlag* flag = nullptr;
    for (const ServerFlag& f : kServerFlags)
      if (key == f.flag) flag = &f;
    if (flag == nullptr) {
      error = "unknown flag '" + a + "'; see " + game.binary + " --help";
      return false;
    }
    for (const ServerFlag& f : kServerFlags) {
      if (key != f.flag || f.cvar == nullptr) continue;
      known = true;
      if (!has_val) {
        error = "flag ";
        error.append(key).append(" needs a value (").append(key).append("=...); see ");
        error.append(game.binary).append(" --help");
        return false;
      }
      line.insert(line.end(), {std::string("+set"), f.cvar, val});
    }
    if (known) continue;
    if (key == "--for") {
      if (!number(key, val, c.seconds, error)) return false;
      timed = true;
    } else if (key == "--status") {
      if (!number(key, val, c.status_every, error)) return false;
    } else if (key == "--realtime") {
      c.realtime = true;
    } else if (key == "--offline") {
      c.offline = true;
    } else if (key == "--log") {
      c.log = val;
    } else if (key == "--record") {
      c.record = val;
    } else if (key == "--replay") {
      c.replay = val;
    } else if (key == "--commands") {
      c.commands = val;
    } else if (key == "--root") {
      c.root = val;
    } else if (key == "--keep") {
      c.keep = val;
    } else if (key == "--base") {
      cfg.base = val;
    } else if (key == "--mod") {
      cfg.mods = split_commas(val);
    } else if (key == "--cfg") {
      cfg.profile = val;
    } else if (key == "--explain") {
      c.explain = true;
      c.explain_prefix = val;
    } else if (key == "--manual") {
      c.manual = val;
    } else {
      error = "unknown flag '" + a + "'; see " + game.binary + " --help";
      return false;
    }
  }
  // Started with no run of its own asked for (no --for, --offline or --replay): a server people
  // play on, paced to the wall clock until it is stopped.
  if (!timed && !c.offline && c.replay.empty()) {
    c.seconds = 0;
    c.realtime = true;
  }
  if (c.seconds < 0) {
    error = "--for must not be negative";
    return false;
  }
  if (cfg.base.empty()) {
    error = "--base needs a directory; see " + std::string(game.binary) + " --help";
    return false;
  }
  line.insert(line.end(), rest.begin(), rest.end());
  cfg.line = std::move(line);
  // The same folder twice is one: its files are read once.
  std::error_code same;
  if (!c.keep.empty() && std::filesystem::equivalent(c.keep, c.root.empty() ? "." : c.root, same))
    c.keep.clear();
  cfg.root = c.root;
  cfg.keep = c.keep;
  cfg.scope_names = game.scope_names;
  mount(con, cfg);
  // `map dm2` in a cfg or on the command line, before the game that has the word is there: the map
  // the server starts on. Gone after, so the game's own `map` takes its place.
  const bool lent = !con.has_command("map");
  if (lent)
    con.add_command("map", "map <name>: the map the server starts on",
                    [](console::Console& cn, const console::Args& a) {
                      if (a.size() < 2)
                        cn.error("map needs a name", "usage: map <name>");
                      else
                        cn.insert("set sv_map \"" + a[1] + "\"", a.source, a.where);
                    });
  const bool read = read_layers(con, cfg, false, error);
  if (lent) con.remove_command("map");
  return read;
}

bool server_switch_mods(console::Console& con, ServerCfg& cfg, const ServerConfig& config,
                        const std::vector<std::string>& mods, std::string& error) {
  const std::vector<std::string> was = cfg.mods;
  cfg.mods = mods;
  cfg.root = config.root;
  cfg.keep = config.keep;
  mount(con, cfg);
  if (config.fs_autoexec == 0) return true;  // the folders switched, no config run again
  if (read_layers(con, cfg, true, error)) return true;
  std::string ignored;
  cfg.mods = was;
  mount(con, cfg);
  read_layers(con, cfg, true, ignored);
  error += "; the mods stay " + (was.empty() ? std::string("none") : joined(was));
  return false;
}

std::string server_help(const ServerGame& game) {
  std::string out = std::string(game.binary) + ": " + game.title + "'s dedicated server.\n\n";
  out +=
      "Settings come from the base game directory's server.cfg, then each mod's, then a\n"
      "profile, then these flags, then any commands, a + before each after the first\n"
      "(map dm2 +set sv_hostname \"Arena\"). Each flag sets the cvar beside it.\n";
  int group = -1;
  for (const ServerFlag& f : kServerFlags) {
    if (f.group != group) out += '\n';
    group = f.group;
    std::string lead = std::string("  ") + f.flag;
    if (*f.arg != '\0') lead += (f.arg[0] == '[' ? "" : "=") + std::string(f.arg);
    if (lead.size() < 21) lead.resize(21, ' ');
    out += lead;
    if (f.cvar != nullptr) out += std::string(f.cvar) + ": ";
    out += f.help;
    if (const std::string d = flag_default(f, game); !d.empty()) out += " (" + d + ")";
    out += '\n';
  }
  return out;
}

std::vector<console::FlagDoc> server_flag_docs(const ServerGame& game) {
  std::vector<console::FlagDoc> out;
  for (const ServerFlag& f : kServerFlags) {
    std::string help = f.help;
    if (!help.empty())
      help[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(help[0])));
    if (const std::string d = flag_default(f, game); !d.empty()) help += " (" + d + ")";
    help += '.';
    if (f.cvar != nullptr) help += " Sets " + std::string(f.cvar) + ".";
    std::string arg = f.arg;
    out.push_back({std::string(f.flag) + (arg.empty() || arg[0] == '[' ? "" : "="), arg, help});
  }
  return out;
}

std::filesystem::path kept_dir(const ServerConfig& c, const std::string& base) {
  const std::string& dir = c.keep.empty() ? c.root : c.keep;
  return std::filesystem::path(dir.empty() ? "." : dir) / base;
}

int server_main(int argc, char** argv, const ServerGame& game, const console::ManualInfo& manual) {
  // A line at a time even into a file or a pipe (a server started detached writes its log there),
  // so the log reads as the server runs and a crash loses nothing printed before it.
#if defined(_WIN32)
  // Windows has no line buffering (its _IOLBF is full buffering) and refuses a size of 0 by
  // ending the process, so there every write goes straight out instead.
  std::setvbuf(stdout, nullptr, _IONBF, 0);
#else
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
#endif
  // What nothing else caught ends the program here, with a line that says so, rather than in
  // std::terminate's bare abort.
  try {
    return main_body(argc, argv, game, manual);
  } catch (const std::exception& e) {
    std::fprintf(stderr,
                 "%s: stopped by an uncaught exception: %s. This is a bug: run the same command "
                 "under lldb or gdb with a breakpoint on __cxa_throw to see where it was thrown.\n",
                 game.binary, e.what());
  } catch (...) {
    std::fprintf(stderr,
                 "%s: stopped by an uncaught exception that is not a std::exception. This is a "
                 "bug: run the same command under lldb or gdb with a breakpoint on __cxa_throw to "
                 "see where it was thrown.\n",
                 game.binary);
  }
  return 1;
}

namespace {

// The line a setting's move is offered to the game as: as typed, a value the console's reader would
// split quoted.
std::string setting_line(const std::string& name, const std::string& value) {
  const bool bare = !value.empty() && value.find_first_of(" \t;\"") == std::string::npos;
  return name + (bare ? " " + value : " \"" + value + "\"");
}

// The game's declared rules that moved since it last had them, offered to it.
int sync_rules(ServerConfig& c, const ServerGame& game, void* state) {
  int taken = 0;
  for (int i = 0; i < game.rule_count; i++) {
    const std::string name = game.rules[i].name;
    const auto now = c.rules.find(name);
    if (now == c.rules.end()) continue;
    const auto [had, fresh] = c.rules_told.try_emplace(name, now->second);
    if (!fresh && had->second == now->second) continue;
    had->second = now->second;
    // Empty is the game's own default, which only its next create can go back to: a line with no
    // value would set the rule to nothing.
    if (state == nullptr || game.console == nullptr || now->second.empty()) continue;
    if (game.console(state, setting_line(name, now->second))) taken++;
  }
  return taken;
}

}  // namespace

int sync_created(const console::Console& con, ServerConfig& c, const ServerGame& game,
                 void* state) {
  std::map<std::string, std::string> now;
  int taken = sync_rules(c, game, state);
  for (const console::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & console::kCreated) == 0) continue;
    now[v->name] = v->value;
    if (state == nullptr || game.console == nullptr) continue;
    const auto was = c.created.find(v->name);
    if (was != c.created.end() && was->second == v->value) continue;
    if (game.console(state, setting_line(v->name, v->value))) taken++;
  }
  c.created = std::move(now);
  return taken;
}

std::string server_follow_console(Server& s, console::Console& con, ServerConfig& c,
                                  TakenSettings& taken) {
  // Judged first, so a line is sent only for a value that stands: a refused one is put back before
  // the game would have heard it.
  std::string said = server_take_settings(s, c, con.cvars(), taken);
  if (sync_created(con, c, *s.game, s.state) == 0) return said;
  // The game's lines have moved it: the settings are its own again after them.
  if (const std::string more = server_take_settings(s, c, con.cvars(), taken); !more.empty())
    said += (said.empty() ? "" : "\n") + more;
  return said;
}

std::string rule_note(const ServerGame& game, const void* state, const console::Cvar& cvar) {
  if (state == nullptr || game.rule_now == nullptr) return "";
  for (int i = 0; i < game.rule_count; i++) {
    if (cvar.name != game.rules[i].name) continue;
    const std::string now = game.rule_now(state, game.rules[i].name);
    if (now.empty() || now == cvar.value) return "";
    double a = 0, b = 0;
    if (console::parse_number(now, a) && console::parse_number(cvar.value, b) && a == b) return "";
    return "The match plays with " + now + ".";
  }
  return "";
}

void add_game_words(console::Console& con, const ServerGame& game,
                    std::function<GameWordRun(const std::string& line)> run) {
  const std::string& pass = con.manual().pass;
  const console::CvarLayer layer(con.cvars(),
                                 pass.empty() ? "game" : "game:" + pass.substr(0, pass.find(',')));
  const auto shared =
      std::make_shared<std::function<GameWordRun(const std::string&)>>(std::move(run));
  for (int i = 0; i < game.word_count; i++) {
    const GameWord& w = game.words[i];
    if (const auto had = con.commands().find(w.name); had != con.commands().end()) {
      if (w.related != nullptr && had->second.related.empty())
        con.set_command_related(w.name, w.related);
      continue;
    }
    con.add_command(w.name, w.help, [shared](console::Console& c, const console::Args& a) {
      switch ((*shared)(a.raw)) {
        case GameWordRun::taken:
          break;
        case GameWordRun::no_game:
          c.print(a[0] + ": no map is running");
          break;
        case GameWordRun::refused:
          c.print(a[0] + ": the game did not take that line");
          break;
      }
    });
    if (w.related != nullptr) con.set_command_related(w.name, w.related);
    if (w.also != nullptr && con.commands().count(w.also) == 0)
      con.add_command_synonym(w.also, w.name);
  }
}

int add_command_names(console::Console& con, const ServerGame& game) {
  const std::string& pass = con.manual().pass;
  const console::CvarLayer layer(con.cvars(),
                                 pass.empty() ? "game" : "game:" + pass.substr(0, pass.find(',')));
  std::set<std::string> taken;  // the console's synonyms, a game word's `also` among them
  for (auto& [name, target] : con.command_synonyms()) taken.insert(name);
  int added = 0;
  for (int i = 0; i < game.command_name_count; i++) {
    const CommandName& n = game.command_names[i];
    if (con.commands().count(n.name) != 0 || taken.count(n.name) != 0 ||
        con.commands().count(n.command) == 0)
      continue;
    con.add_command_synonym(n.name, n.command);
    taken.insert(n.name);
    added++;
  }
  return added;
}

}  // namespace ge::server
