// The game CLI's programs (commands.hpp): a game hosted in the window or as a dedicated server
// process, kept in the CLI's state folder (`hosted-<port>.txt`: its process, port, kind and log)
// so `host list` and `host stop` find it from any later call; a friend's game joined; the logs of
// everything started (path.cpp shows the places and programs the CLI works with).
//
// A program is started detached (process.hpp) with its output in `<logs>/<kind>-<port>.log`
// (`join.log` for the window on a server); a dedicated server is then asked for its status once,
// so `host` answers only when it serves (or with the end of its log when it died).
//
// ge:summary The game CLI's programs: hosting, the hosted servers' records, joining, logs
// ge:keywords gamecli host host-list host-stop join logs dedicated listen-server hosted
// ge:keywords record pid port log-tail programs
// ge:skill agent-interface net
// ge:test tests/gamecli_cli_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#include "cli/game/commands.hpp"
#include "core/json_write.hpp"
#include "net/transport.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"
#include "server/spawn.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace gn = ge::net;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using server::process_alive;
using server::process_stop;
using server::program_path;
using server::spawn_detached;

std::string bin_dir(const Ctx& ctx) { return ctx.flag("bin", ctx.self_dir); }

std::string log_tail(const std::string& path, int lines) {
  std::ifstream f(path, std::ios::binary);
  std::vector<std::string> all;
  std::string l;
  while (f && std::getline(f, l)) all.push_back(l);
  std::string out;
  const size_t from =
      all.size() > static_cast<size_t>(lines) ? all.size() - static_cast<size_t>(lines) : 0;
  for (size_t i = from; i < all.size(); i++) out += all[i] + "\n";
  return out;
}

// Whether a shell would read a `~` or a `#` of `w`: only where a word or a value begins, so not in
// a folder's short name on Windows (`C:\Users\RUNNER~1`).
static bool reads_a_start(const std::string& w) {
  for (size_t at = w.find_first_of("~#"); at != w.npos; at = w.find_first_of("~#", at + 1))
    if (at == 0 || (w[at] == '~' && (w[at - 1] == '=' || w[at - 1] == ':'))) return true;
  return false;
}

std::string shown_words(const std::vector<std::string>& argv) {
  std::string s;
  for (const std::string& a : argv) {
    std::string w = a;
#ifndef _WIN32
    // What a shell would still read inside double quotes stands in single ones, so the line can be
    // pasted.
    if (a.find_first_of("\"$`\\!") != std::string::npos) {
      w = "'";
      for (const char c : a) w += c == '\'' ? std::string("'\\''") : std::string(1, c);
      s += (s.empty() ? "" : " ") + w + "'";
      continue;
    }
#endif
    if (a.empty() || a.find_first_of(" \t\"'&|;<>()") != std::string::npos || reads_a_start(a))
      w = "\"" + a + "\"";
    s += (s.empty() ? "" : " ") + w;
  }
  return s;
}

// The line as it is shown and kept: a password is its owner's to share, never printed back. A
// game's words carry it as a flag (`--password=<it>`) or as a word of its own, a setting's value
// (`+sv_password <it>`): either is shown as ***.
std::string shown_line(std::vector<std::string> argv, const std::string& password) {
  for (std::string& a : argv) {
    if (password.empty()) break;
    if (a == "--password=" + password) a = "--password=***";
    if (a == password) a = "***";
  }
  return shown_words(argv);
}

bool server_serves(const Ctx& ctx, int port, int wait_ms) {
  const Asks ask = asks(ctx);
  if (ask.query.status == nullptr) return true;
  gn::Transport t;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, 0), nullptr)) return false;
  uint8_t q[256], buf[gn::kMaxDatagram];
  const size_t n = ask.query.status(q, sizeof q);
  const gn::Address to = gn::loopback_v4(static_cast<uint16_t>(port));
  // Timed by the clock, not by counting sleeps: a loaded machine sleeps longer than asked.
  const auto start = std::chrono::steady_clock::now();
  const auto elapsed_ms = [&] {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                 start)
        .count();
  };
  bool ok = false;
  for (long long sent_at = -400; elapsed_ms() < wait_ms && !ok;) {
    if (elapsed_ms() - sent_at >= 400) {
      gn::transport_send(t, to, q, n, 0);
      sent_at = elapsed_ms();
    }
    gn::Address from;
    for (int got; (got = gn::transport_receive(t, buf, sizeof buf, from, 0)) > 0;) {
      gn::ServerInfo info;
      if (from == to && ask.query.read_status(buf, static_cast<size_t>(got), info)) ok = true;
    }
    if (!ok) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  gn::close_transport(t);
  return ok;
}

namespace {

using server::Hosted;

std::string record_path(const Ctx& ctx, int port) {
  return server::hosted_path(ctx.places.state, port);
}
bool read_record(const std::string& p, Hosted& h) { return server::hosted_read(p, h); }
bool write_record(const Ctx& ctx, const Hosted& h) {
  return server::hosted_write(ctx.places.state, h);
}
// Every record, a service's with the process it runs as now.
std::vector<Hosted> records(const Ctx& ctx) {
  refresh_service_records(ctx);
  return server::hosted_list(ctx.places.state);
}

std::string hosted_json(const Hosted& h, bool alive) {
  return json_obj({{"port", json_num(h.port)},
                   {"kind", json_str(h.kind)},
                   {"pid", json_num(h.pid)},
                   {"running", json_bool(alive)},
                   {"log", json_str(h.log)},
                   {"started", json_num(h.started)},
                   {"command", json_str(h.command)},
                   {"service", json_str(h.service)}});
}

int int_flag(const Ctx& ctx, const char* name, int fallback) {
  const std::string v = ctx.flag(name);
  return v.empty() ? fallback : std::atoi(v.c_str());
}

// The router's line in a server's log, a dedicated server's or a window's (`--open-port`): what
// came of asking it to forward the port, waited for up to `wait_ms` ("" when it has said nothing).
std::string router_line(const std::string& log, int wait_ms) {
  const auto start = std::chrono::steady_clock::now();
  for (;;) {
    std::ifstream f(log, std::ios::binary);
    for (std::string l; f && std::getline(f, l);)
      if (l.rfind("The router ", 0) == 0) return l;
    if (std::chrono::steady_clock::now() - start >= std::chrono::milliseconds(wait_ms)) return "";
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
  }
}

// What `host` answers once a program started: a dedicated server is asked once whether it serves,
// and one that died says why from its log.
int started(Ctx& ctx, const Hosted& h) {
  const bool dedicated = h.kind == "dedicated";
  const std::string port = std::to_string(h.port);
  bool serving = true;
  if (dedicated) {
    serving = server_serves(ctx, h.port, 10000);
    if (!serving && !process_alive(h.pid))
      return refuse(
          ctx, 1, "the server stopped as it started:\n" + log_tail(h.log, 12),
          "fix what its log says, then " + std::string(ctx.spec.cli) + " host --dedicated");
  }
  // Asked to open the port: the router's answer (PCP and NAT-PMP answer in a moment; UPnP's
  // search and a silent router take longer, and the log says it later). A window asks once its
  // match is up, so its line may come after the wait.
  const bool asked = ctx.has("open-port") || ctx.has("gateway");
  const std::string router = asked && serving ? router_line(h.log, 8000) : "";
  const bool forwarded = router.rfind("The router forwards ", 0) == 0;
  std::string where = "friends join this machine's address on port " + port +
                      " (over the internet, with the port forwarded on the router)";
  if (asked)
    where = !router.empty() ? router
                            : "the router has not answered yet; " + std::string(ctx.spec.cli) +
                                  " logs " + h.kind + "-" + port + " says what came of it";
  if (ctx.has("listed"))
    where = "listed at " + ctx.flag("listed") + ": players find it with " + ctx.spec.cli +
            " servers --rendezvous=" + ctx.flag("listed") +
            " (or JOIN A GAME) and join it through there, even behind a home router";
  return answer(
      ctx,
      json_obj({{"kind", json_str(h.kind)},
                {"port", json_num(h.port)},
                {"pid", json_num(h.pid)},
                {"answering", json_bool(serving)},
                {"router", json_str(router)},
                {"forwarded", json_bool(forwarded)},
                {"log", json_str(h.log)},
                {"command", json_str(h.command)}}),
      h.kind + " server on port " + port + ", process " + std::to_string(h.pid) + ", log " + h.log,
      serving ? where
              : "started, but not answering yet; " + std::string(ctx.spec.cli) + " logs " + h.kind +
                    "-" + port + " says why",
      std::string(ctx.spec.cli) + " host stop " + port + " ends it");
}

// A dedicated server started by the engine's launcher (server/spawn.hpp): the cfg handed over
// with --cfg, a console file beside its record for `host send`.
int host_dedicated(Ctx& ctx, const HostAsk& ask) {
  server::SpawnAsk sp;
  sp.program = program_path(bin_dir(ctx), ctx.spec.server);
  sp.root = ctx.places.install;
  sp.keep = ctx.places.keep;
  sp.state = ctx.places.state;
  sp.logs = ctx.places.logs;
  sp.port = ask.port;
  sp.map = ask.map;
  sp.name = ask.name;
  sp.password = ask.password;
  sp.maxclients = ask.maxclients;
  sp.open_port = ask.open_port;
  sp.gateway = ask.gateway;
  sp.rendezvous = ask.rendezvous;
  if (ctx.spec.dedicated_words != nullptr) ctx.spec.dedicated_words(ctx, sp.extra);
  if (ctx.has("cfg")) {
    std::ifstream f(ctx.flag("cfg"), std::ios::binary);
    if (!f)
      return refuse(ctx, 1, "cannot read the cfg " + ctx.flag("cfg"),
                    "check the path, or leave --cfg out");
    std::ostringstream text;
    text << f.rdbuf();
    sp.cfg = text.str();
  }
  if (ctx.has("dry-run")) {
    const std::string shown = server::shown_command(server::spawn_argv(sp), sp.password);
    const std::string log =
        (fs::path(sp.logs) / ("dedicated-" + std::to_string(ask.port) + ".log")).string();
    return answer(ctx,
                  json_obj({{"kind", json_str("dedicated")},
                            {"port", json_num(ask.port)},
                            {"command", json_str(shown)},
                            {"log", json_str(log)}}),
                  shown, "would start a dedicated server (--dry-run: nothing started)");
  }
  if (!fs::exists(sp.program))
    return refuse(
        ctx, 1, sp.program + " is not there",
        "build it, or pass --bin=<the folder holding " + std::string(ctx.spec.server) + ">");
  Hosted h;
  std::string error;
  if (!server::spawn_server(sp, h, error))
    return refuse(ctx, 1, error, std::string(ctx.spec.cli) + " host list");
  return started(ctx, h);
}

}  // namespace

int cmd_host(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  HostAsk ask;
  ask.map = ctx.flag("map");
  ask.name = ctx.flag("name");
  ask.password = ctx.flag("password");
  const bool dedicated = ctx.has("dedicated");
  // A dedicated server's port is the game's it runs, where the CLI serves several.
  const server::ServerGame* served = dedicated ? server_game(ctx) : nullptr;
  const int usual = served != nullptr ? served->default_port : ctx.spec.default_port;
  ask.port = int_flag(ctx, "port", usual);
  ask.maxclients = int_flag(ctx, "maxclients", 0);
  ask.open_port = ctx.has("open-port") || ctx.has("gateway");
  ask.gateway = ctx.flag("gateway");
  ask.rendezvous = ctx.flag("listed");
  if (ask.port <= 0 || ask.port > 65535)
    return refuse(ctx, 2, "--port=" + ctx.flag("port") + " is no port (1..65535)",
                  std::string(ctx.spec.cli) + " host --port=" + std::to_string(usual));
  const char* program = dedicated ? ctx.spec.server : ctx.spec.window;
  if (program[0] == '\0' || (!dedicated && ctx.spec.listen_words == nullptr))
    return refuse(ctx, 1,
                  std::string(ctx.spec.title) + " has no " +
                      (dedicated ? "dedicated server" : "listen server in its window"),
                  std::string(ctx.spec.cli) + " host" + (dedicated ? "" : " --dedicated"));
  refresh_service_records(ctx);
  Hosted was;
  if (read_record(record_path(ctx, ask.port), was) && process_alive(was.pid))
    return refuse(ctx, 1,
                  "this CLI already runs a server on port " + std::to_string(ask.port) +
                      " (process " + std::to_string(was.pid) + ")",
                  std::string(ctx.spec.cli) +
                      (was.service.empty() ? " host stop " + std::to_string(ask.port)
                                           : " service stop " + was.service) +
                      ", or another --port");
  if (dedicated) return host_dedicated(ctx, ask);
  ask.commands = fs::absolute(server::hosted_commands_path(ctx.places.state, ask.port)).string();
  std::vector<std::string> argv = {program_path(bin_dir(ctx), program)};
  ctx.spec.listen_words(ctx, ask, argv);
  const std::string log =
      (fs::path(ctx.places.logs) / ("listen-" + std::to_string(ask.port) + ".log")).string();
  const std::string shown = shown_line(argv, ask.password);
  if (ctx.has("dry-run"))
    return answer(ctx,
                  json_obj({{"kind", json_str("listen")},
                            {"port", json_num(ask.port)},
                            {"command", json_str(shown)},
                            {"log", json_str(log)}}),
                  shown, "would start a listen server (--dry-run: nothing started)");
  if (!fs::exists(argv[0]))
    return refuse(ctx, 1, argv[0] + " is not there",
                  "build it, or pass --bin=<the folder holding " + std::string(program) + ">");
  std::error_code ec;
  fs::create_directories(ctx.places.logs, ec);
  fs::create_directories(ctx.places.state, ec);
  std::ofstream(ask.commands, std::ios::trunc).close();  // `host send`'s lines start empty
  long pid = 0;
  std::string error;
  if (!spawn_detached(argv, "", log, pid, error)) return refuse(ctx, 1, error, "read " + log);
  const Hosted h{pid,   ask.port, "listen", log, static_cast<long long>(std::time(nullptr)),
                 shown, ""};
  write_record(ctx, h);
  return started(ctx, h);
}

int cmd_host_list(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  std::vector<std::string> rows;
  std::string text;
  int running = 0;
  for (const Hosted& h : records(ctx)) {
    const bool alive = process_alive(h.pid);
    running += alive ? 1 : 0;
    rows.push_back(hosted_json(h, alive));
    text += std::to_string(h.port) + "  " + h.kind + "  " + (alive ? "running" : "stopped") +
            "  process " + std::to_string(h.pid) + "  " + h.log +
            (h.service.empty() ? "" : "  (service " + h.service + ")") + "\n";
  }
  return answer(
      ctx, json_obj({{"servers", json_arr(rows)}}), text,
      std::to_string(running) + " of " + std::to_string(rows.size()) + " started servers run");
}

int cmd_host_stop(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  std::vector<Hosted> stop;
  // A service's server is the service's to stop: the system may start it again.
  std::string services;
  if (ctx.has("all")) {
    for (const Hosted& h : records(ctx)) {
      if (h.service.empty())
        stop.push_back(h);
      else
        services += (services.empty() ? "" : ", ") + h.service;
    }
  } else if (ctx.words.size() == 1) {
    Hosted h;
    if (!read_record(record_path(ctx, std::atoi(ctx.words[0].c_str())), h))
      return refuse(ctx, 1, "this CLI started no server on port " + ctx.words[0],
                    std::string(ctx.spec.cli) + " host list");
    if (!h.service.empty())
      return refuse(ctx, 1,
                    "the server on port " + ctx.words[0] + " is the service " + h.service +
                        ", which the system keeps running",
                    std::string(ctx.spec.cli) + " service stop " + h.service);
    stop.push_back(h);
  } else {
    return refuse(ctx, 2, "host stop takes a port, or --all",
                  std::string(ctx.spec.cli) + " host list");
  }
  std::vector<std::string> rows;
  std::string text;
  for (const Hosted& h : stop) {
    std::string error;
    if (!server::stop_hosted(ctx.places.state, h, error))
      return refuse(ctx, 1, error, "stop it by hand");
    rows.push_back(json_num(h.port));
    text += "stopped the " + h.kind + " server on port " + std::to_string(h.port) + "\n";
  }
  return answer(ctx, json_obj({{"stopped", json_arr(rows)}}), text,
                std::to_string(rows.size()) + " stopped" +
                    (services.empty() ? "" : "; left running, as services: " + services),
                services.empty() ? "" : std::string(ctx.spec.cli) + " service stop <name>");
}

int cmd_host_send(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  if (ctx.words.size() < 2)
    return refuse(ctx, 2, "host send takes a port and a console line",
                  std::string(ctx.spec.cli) + " host send 27500 mod arena");
  const int port = std::atoi(ctx.words[0].c_str());
  refresh_service_records(ctx);
  std::string line;
  for (size_t i = 1; i < ctx.words.size(); i++) line.append(i > 1 ? " " : "").append(ctx.words[i]);
  Hosted h;
  if (!read_record(record_path(ctx, port), h))
    return refuse(ctx, 1, "this CLI started no server on port " + ctx.words[0],
                  std::string(ctx.spec.cli) + " host list");
  std::string error;
  if (!server::hosted_command(ctx.places.state, port, line, error))
    return refuse(ctx, 1, error, std::string(ctx.spec.cli) + " host list");
  // A window hosting runs it on its own console as typed there (a setting changed live); either
  // program prints its answer to its log.
  const bool window = h.kind == "listen";
  return answer(
      ctx,
      json_obj({{"port", json_num(port)}, {"kind", json_str(h.kind)}, {"line", json_str(line)}}),
      std::string("sent to the ") + (window ? "window hosting" : "server") + " on port " +
          ctx.words[0] + ": " + line,
      "it runs within a quarter of a second; its answer is in its log",
      std::string(ctx.spec.cli) + " logs " + fs::path(h.log).stem().string());
}

int cmd_join(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(
        ctx, 2, "join takes one address, host[:port]",
        std::string(ctx.spec.cli) + " join 192.168.1.20:" + std::to_string(asks(ctx).default_port));
  if (ctx.spec.window[0] == '\0' || ctx.spec.join_words == nullptr)
    return refuse(ctx, 1, std::string(ctx.spec.title) + " has no window to join with",
                  std::string(ctx.spec.cli) + " help");
  if (ctx.has("reach") && asks(ctx).query.listing == 0)
    return refuse(ctx, 2, std::string(ctx.spec.title) + " lists no games at a rendezvous",
                  std::string(ctx.spec.cli) + " join " + ctx.words[0]);
  if (!need_places(ctx)) return 1;
  std::vector<std::string> argv = {window_path(ctx)};
  ctx.spec.join_words(ctx, ctx.words[0], argv);
  return start_window(ctx, argv, "join", "on " + ctx.words[0], ctx.words[0]);
}

std::string window_path(const Ctx& ctx) { return program_path(bin_dir(ctx), ctx.spec.window); }

int start_window(Ctx& ctx, const std::vector<std::string>& argv, const std::string& log_name,
                 const std::string& what, const std::string& address) {
  const std::string log = (fs::path(ctx.places.logs) / (log_name + ".log")).string();
  const std::string shown = shown_line(argv, ctx.flag("password"));
  if (ctx.has("dry-run"))
    return answer(ctx, json_obj({{"address", json_str(address)}, {"command", json_str(shown)}}),
                  shown, "would start the game " + what + " (--dry-run: nothing started)");
  if (!fs::exists(argv[0]))
    return refuse(
        ctx, 1, argv[0] + " is not there",
        "build it, or pass --bin=<the folder holding " + std::string(ctx.spec.window) + ">");
  std::error_code ec;
  fs::create_directories(ctx.places.logs, ec);
  long pid = 0;
  std::string error;
  if (!spawn_detached(argv, "", log, pid, error)) return refuse(ctx, 1, error, "read " + log);
  return answer(ctx,
                json_obj({{"address", json_str(address)},
                          {"pid", json_num(pid)},
                          {"log", json_str(log)},
                          {"command", json_str(shown)}}),
                "", "the game is starting " + what + " (process " + std::to_string(pid) + ")",
                std::string(ctx.spec.cli) + " logs " + log_name + " says what it did");
}

int cmd_logs(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  const fs::path dir = ctx.places.logs;
  if (ctx.words.empty()) {
    std::vector<std::string> rows;
    std::string text;
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec))
      if (e.path().extension() == ".log") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    for (const fs::path& f : files) {
      const auto size = fs::file_size(f, ec);
      rows.push_back(json_obj({{"name", json_str(f.stem().string())},
                               {"file", json_str(f.string())},
                               {"bytes", json_num(static_cast<long long>(size))}}));
      text += f.stem().string() + "  " + std::to_string(size) + " bytes  " + f.string() + "\n";
    }
    return answer(ctx, json_obj({{"logs", json_arr(rows)}, {"folder", json_str(dir.string())}}),
                  text, std::to_string(rows.size()) + " logs in " + dir.string(),
                  rows.empty() ? "" : std::string(ctx.spec.cli) + " logs <name> prints its end");
  }
  std::string name = ctx.words[0];
  if (fs::path(name).extension() != ".log") name += ".log";
  const fs::path file = dir / name;
  if (!fs::exists(file))
    return refuse(ctx, 1, "no log " + file.string(), std::string(ctx.spec.cli) + " logs");
  const int lines = int_flag(ctx, "lines", 30);
  const std::string text = log_tail(file.string(), lines > 0 ? lines : 30);
  return answer(ctx, json_obj({{"file", json_str(file.string())}, {"text", json_str(text)}}), text,
                "");
}

}  // namespace ge::gamecli
