// The game CLI's services (commands.hpp): one of the game's programs kept running by the system,
// added, listed, stopped and taken out again. What each system needs is service_plan.hpp's; this
// shows it (`--dry-run`), writes it, runs the system's own tool and sees that the program lives.
//
// WHAT IS KEPT. `<state>/service-<name>.txt` records each service: its program, folder, log, port
// and the system's file, so `list` finds them and `remove` takes out exactly what `add` put in.
// `<state>/services/<name>/` is the folder it runs in, where it finds the cfg it reads from its
// own folder; `remove` leaves it when anything is in it. A dedicated server gets the record `host`
// writes too (server/spawn.hpp), so `host list` and `host send` reach it.
//
// ADD UNDOES ITSELF. A program that does not stay up is taken out again and the end of its log
// said, so nothing half-made starts at the next boot.
//
// THE MACHINE'S OWN (`--system`). The file is written to the state folder and the commands that
// put it in place are answered for the person to run with sudo (or in an administrator's prompt):
// the CLI never runs as an administrator, and refuses to add a service as root, since the program
// would then run as root.
//
// ge:summary The game CLI's services: a program kept running by the system, added, listed, removed
// ge:keywords gamecli service service-add service-list service-remove reboot autostart systemd
// ge:keywords launchd task-scheduler linger sudo cmd_service_add refresh_service_records
// ge:skill agent-interface net
// ge:test tests/gamecli_service_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

#include "cli/game/commands.hpp"
#include "cli/game/service_plan.hpp"
#include "core/json_write.hpp"
#include "net/tcp_socket.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"
#include "server/spawn.hpp"

#ifndef _WIN32
#include <pwd.h>
#include <unistd.h>
#endif

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace gn = ge::net;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using core::json_strs;
using server::process_alive;

namespace {

// A service as its record keeps it.
struct Service {
  std::string name;
  std::vector<std::string> argv;
  std::string folder, log, file;
  int port = 0;  // a dedicated server's ("host list" knows it by it); 0 for the others
  bool system = false;
  long long added = 0;
};

std::string record_path(const Ctx& ctx, const std::string& name) {
  return (fs::path(ctx.places.state) / ("service-" + name + ".txt")).string();
}
// Windows: the process the runner started, kept beside the record while it runs.
std::string pid_path(const Ctx& ctx, const std::string& name) {
  return (fs::path(ctx.places.state) / ("service-" + name + ".pid")).string();
}

bool read_service(const std::string& path, Service& s) {
  std::ifstream f(path, std::ios::binary);
  for (std::string line; f && std::getline(f, line);) {
    const size_t at = line.find(' ');
    const std::string key = line.substr(0, at);
    const std::string rest = at == line.npos ? "" : line.substr(at + 1);
    if (key == "name") s.name = rest;
    if (key == "word") s.argv.push_back(rest);
    if (key == "folder") s.folder = rest;
    if (key == "log") s.log = rest;
    if (key == "file") s.file = rest;
    if (key == "port") s.port = std::atoi(rest.c_str());
    if (key == "system") s.system = rest == "1";
    if (key == "added") s.added = std::atoll(rest.c_str());
  }
  return !s.name.empty() && !s.argv.empty();
}

std::string service_text(const Service& s) {
  std::string t = "name " + s.name + "\n";
  for (const std::string& w : s.argv) t += "word " + w + "\n";
  return t + "folder " + s.folder + "\nlog " + s.log + "\nfile " + s.file + "\nport " +
         std::to_string(s.port) + "\nsystem " + (s.system ? "1" : "0") + "\nadded " +
         std::to_string(s.added) + "\n";
}

std::vector<Service> services(const Ctx& ctx) {
  std::vector<Service> out;
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(ctx.places.state, ec)) {
    const std::string n = e.path().filename().string();
    Service s;
    if (n.starts_with("service-") && n.ends_with(".txt") && read_service(e.path().string(), s))
      out.push_back(s);
  }
  std::ranges::sort(out, {}, &Service::name);
  return out;
}

// A file only its owner reads, its folder made.
bool write_private(const std::string& path, const std::string& text) {
  std::error_code ec;
  fs::create_directories(fs::path(path).parent_path(), ec);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write, ec);
  f << text;
  f.close();
  return !f.fail();
}

bool is_root() {
#ifdef _WIN32
  return false;  // a task runs without the prompt's own rights (RunLevel LeastPrivilege)
#else
  return ::geteuid() == 0;
#endif
}

std::string env(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr ? v : "";
}

std::string user_name() {
#ifdef _WIN32
  return env("USERDOMAIN") + "\\" + env("USERNAME");
#else
  const passwd* p = ::getpwuid(::geteuid());
  return p != nullptr ? p->pw_name : env("USER");
#endif
}

// `text` as UTF-8 (Windows' narrow strings are in the machine's own code page).
std::string utf8(const std::string& text) {
#ifdef _WIN32
  const auto u = fs::path(text).u8string();
  return {u.begin(), u.end()};
#else
  return text;
#endif
}

ServicePlan plan_of(const Ctx& ctx, const Service& s) {
  ServiceAsk a;
  a.cli = ctx.spec.cli;
  a.title = ctx.spec.title;
  a.name = s.name;
  a.argv = s.argv;
  a.folder = s.folder;
  a.log = s.log;
  a.home = home_dir();
  a.config = env("XDG_CONFIG_HOME");
  if (a.config.empty()) a.config = (fs::path(a.home) / ".config").string();
  a.user = user_name();
#ifndef _WIN32
  a.uid = static_cast<long>(::getuid());
#endif
  a.state = fs::absolute(ctx.places.state).string();
  a.logs = fs::absolute(ctx.places.logs).string();
  a.cli_path = server::program_path(ctx.self_dir, ctx.spec.cli);
  a.system = s.system;
  return service_plan(a, this_service_os());
}

// The system's tool run, what it printed in `printed`; false when it is not there or failed.
bool ask_system(const Ctx& ctx, const std::vector<std::string>& argv, std::string& printed) {
  const std::string out = (fs::path(ctx.places.state) / "service-ask.out").string();
  std::error_code ec;
  fs::create_directories(ctx.places.state, ec);
  fs::remove(out, ec);
  int code = 0;
  std::string error;
  const bool ran = server::run_wait(argv, out, code, error);
  std::ifstream f(out, std::ios::binary);
  printed.assign(std::istreambuf_iterator<char>(f), {});
  f.close();
  fs::remove(out, ec);
  if (!ran) printed = error;
  return ran && code == 0;
}

// The commands run in order; false with `error`, the one that failed and what it said.
bool run_all(const Ctx& ctx, const ServiceCommands& commands, std::string& error) {
  for (const std::vector<std::string>& c : commands) {
    std::string printed;
    if (ask_system(ctx, c, printed)) continue;
    while (!printed.empty() && (printed.back() == '\n' || printed.back() == '\r'))
      printed.pop_back();
    error = "`" + shown_words(c) + "` failed: " + printed;
    return false;
  }
  return true;
}

// The process the service runs as now; 0 when it does not.
long service_process(const Ctx& ctx, const Service& s, const ServicePlan& p) {
  if (p.ask.empty()) {
    std::ifstream f(pid_path(ctx, s.name));
    long pid = 0;
    return f >> pid && process_alive(pid) ? pid : 0;
  }
  std::string printed;
  return ask_system(ctx, p.ask, printed) ? service_pid(printed, this_service_os()) : 0;
}

std::string commands_text(const ServiceCommands& commands, const char* before = "") {
  std::string t;
  for (const std::vector<std::string>& c : commands) t += before + shown_words(c) + "\n";
  return t;
}
std::string one_line(const ServiceCommands& commands) {
  std::string t;
  for (const std::vector<std::string>& c : commands)
    t += (t.empty() ? "" : " && ") + shown_words(c);
  return t;
}
std::vector<std::string> shown_all(const ServiceCommands& commands) {
  std::vector<std::string> out;
  for (const std::vector<std::string>& c : commands) out.push_back(shown_words(c));
  return out;
}

const char* who_runs_them() {
#ifdef _WIN32
  return "in a prompt opened as administrator";
#else
  return "in a terminal, with the administrator's password";
#endif
}

// When the system starts it, for people.
std::string starts_when(const ServicePlan&, bool system) {
  if (system) return "when the machine starts";
  return this_service_os() == ServiceOs::systemd ? "with the machine, or when you log in"
                                                 : "when you log in";
}

std::string cli(const Ctx& ctx) { return ctx.spec.cli; }

// The service the command names, its record read; 0, or the refusal's exit code.
int named(Ctx& ctx, Service& s) {
  const std::string verb = ctx.command.substr(ctx.command.find(' ') + 1);
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "service " + verb + " takes one service's name",
                  cli(ctx) + " service list");
  if (!need_places(ctx)) return 1;
  if (!service_name(ctx.words[0]) || !read_service(record_path(ctx, ctx.words[0]), s))
    return refuse(ctx, 1, "no service here is called '" + ctx.words[0] + "'",
                  cli(ctx) + " service list");
  return 0;
}

std::string state_word(const ServicePlan& p, const Service& s, long pid) {
  if (pid > 0) return "running";
  std::error_code ec;
  // A machine's service is in place once its commands were run.
  return s.system && !p.file.empty() && !fs::exists(p.file, ec) ? "waiting" : "stopped";
}

std::string service_json(const ServicePlan& p, const Service& s, long pid) {
  return json_obj({{"name", json_str(s.name)},
                   {"state", json_str(state_word(p, s, pid))},
                   {"pid", json_num(pid)},
                   {"program", json_str(fs::path(s.argv[0]).stem().string())},
                   {"command", json_str(shown_words(s.argv))},
                   {"port", json_num(s.port)},
                   {"system", json_bool(s.system)},
                   {"folder", json_str(s.folder)},
                   {"log", json_str(s.log)},
                   {"id", json_str(p.id)},
                   {"file", json_str(s.file)},
                   {"added", json_num(s.added)}});
}

// Everything `add` wrote taken away (the log stays); the folder too when nothing is in it.
void forget(const Ctx& ctx, const Service& s, const ServicePlan& p) {
  std::error_code ec;
  if (!s.system && !p.file.empty()) fs::remove(p.file, ec);
  if (!p.staged.empty()) fs::remove(p.staged, ec);
  fs::remove(pid_path(ctx, s.name), ec);
  fs::remove(record_path(ctx, s.name), ec);
  const fs::path all = fs::absolute(fs::path(ctx.places.state) / "services");
  for (const fs::path& own : {all / s.name, all})
    if ((own == all || fs::path(s.folder) == own) && fs::is_empty(own, ec) && !ec)
      fs::remove(own, ec);
  server::Hosted h;
  if (s.port > 0 && (!server::hosted_read(server::hosted_path(ctx.places.state, s.port), h) ||
                     h.service == s.name))
    server::hosted_forget(ctx.places.state, s.port);
}

// The user's own service ended now. Where the runner is ours its program is ended first, which
// ends the runner; the system's tools then fail only on what has ended already.
void end_now(const Ctx& ctx, const Service& s, const ServicePlan& p) {
  std::string error;
  if (p.ask.empty()) {
    if (const long pid = service_process(ctx, s, p); pid > 0)
      server::process_stop(pid, 3000, error);
  }
  run_all(ctx, p.stop, error);
}

// `--key=value` or `--key` in `args`; null when it is not there.
const std::string* flag_word(const std::vector<std::string>& args, std::string_view key) {
  for (const std::string& a : args)
    if (a == key || (a.starts_with(key) && a[key.size()] == '=')) return &a;
  return nullptr;
}
int port_of(const std::vector<std::string>& args, std::string_view key) {
  const std::string* w = flag_word(args, key);
  return w == nullptr || w->size() <= key.size() ? 0 : std::atoi(w->c_str() + key.size() + 1);
}

// A port another program holds, in words ("" none): a server's or a hop's datagrams, a web port.
std::string held_port(const std::vector<std::string>& args, int server_port) {
  const int udp = server_port > 0 ? server_port : port_of(args, "--port");
  std::string error;
  if (udp > 0) {
    gn::UdpSocket s;
    if (!gn::udp_open(s, gn::ipv4(0, 0, 0, 0, static_cast<uint16_t>(udp)), &error))
      return "port " + std::to_string(udp) + " is taken by another program";
    gn::udp_close(s);
  }
  for (const char* key : {"--http", "--web", "--websocket"}) {
    const int tcp = port_of(args, key);
    if (tcp <= 0) continue;
    gn::TcpListener l;
    if (!gn::tcp_listen(l, gn::ipv4(0, 0, 0, 0, static_cast<uint16_t>(tcp)), &error))
      return "web port " + std::to_string(tcp) + " is taken by another program";
    gn::tcp_close_listener(l);
  }
  return "";
}

// A file named from the folder the command is run in, named whole: the service runs in another.
void make_whole(std::vector<std::string>& args) {
  for (std::string& a : args) {
    const size_t eq = a.find('=');
    const size_t from = a.starts_with("--") ? (eq == a.npos ? a.npos : eq + 1) : 0;
    if (from == a.npos) continue;
    const std::string path = a.substr(from);
    if (path.find_first_of("./\\") == path.npos || path.find("://") != path.npos) continue;
    std::error_code ec;
    if (fs::path(path).is_relative() && fs::exists(path, ec))
      a = a.substr(0, from) + fs::absolute(path, ec).lexically_normal().string();
  }
}

// A dedicated server's words: what `host` starts one with, each only when the player's own do not
// say it. `port`: its port, 0 for several servers in one process (`--ports`).
std::vector<std::string> server_words(const Ctx& ctx, const std::vector<std::string>& own,
                                      int& port) {
  const server::ServerGame* game = server_game(ctx);
  port = port_of(own, "--port");
  if (port == 0) port = game != nullptr ? game->default_port : ctx.spec.default_port;
  server::SpawnAsk sp;
  sp.root = ctx.places.install.empty() ? "" : fs::absolute(ctx.places.install).string();
  sp.keep = ctx.places.keep;
  sp.state = ctx.places.state;
  sp.port = port;
  std::vector<std::string> out = server::spawn_argv(sp);
  out.erase(out.begin());  // the program
  const bool several = flag_word(own, "--ports") != nullptr;
  std::erase_if(out, [&](const std::string& w) {
    const std::string key = w.substr(0, w.find('='));
    return flag_word(own, key) != nullptr || (several && (key == "--port" || key == "--commands"));
  });
  if (several) port = 0;
  // The game it runs, unless the player's words set it.
  std::vector<std::string> extra;
  if (ctx.spec.dedicated_words != nullptr) ctx.spec.dedicated_words(ctx, extra);
  const bool said = extra.size() > 1 && std::ranges::find(own, extra[1]) != own.end();
  // The flags come before the console's lines.
  const auto lines = std::ranges::find_if(own, [](const auto& w) { return w.starts_with('+'); });
  out.insert(out.end(), own.begin(), lines);
  if (!said) out.insert(out.end(), extra.begin(), extra.end());
  out.insert(out.end(), lines, own.end());
  return out;
}

// A flag of the game's own (which game of a series, where its files are) set in the server's own
// words (`+set <flag> <value>`) counts as given to this command: the folders are worked out with
// it, and never written over what the player said.
void take_own_flags(Ctx& ctx, const std::vector<std::string>& args) {
  const auto known = [&](const std::string& name) {
    return std::ranges::any_of(
               ctx.spec.flags,
               [&](const Flag& f) { return f.value[0] != '\0' && name == f.name; }) ||
           std::ranges::any_of(ctx.spec.game_words,
                               [&](const GameWord& g) { return name == g.flag; });
  };
  for (size_t i = 0; i + 2 < args.size(); i++)
    if (args[i] == "+set" && known(args[i + 1]) && !ctx.has(args[i + 1]))
      ctx.flags[args[i + 1]] = args[i + 2];
}

// Whether the service's program stays up, and a server answers: waited for. `pid` as it runs.
bool stays_up(const Ctx& ctx, const Service& s, const ServicePlan& p, long& pid, bool& serving) {
  using clock = std::chrono::steady_clock;
  const auto start = clock::now();
  const auto past = [&](int ms) { return clock::now() - start >= std::chrono::milliseconds(ms); };
  pid = 0;
  serving = false;
  for (; pid == 0 && !past(5000);) {
    pid = service_process(ctx, s, p);
    if (pid == 0) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  if (pid == 0) return false;
  while (!past(s.port > 0 ? 15000 : 2000)) {
    if (!process_alive(pid)) return false;
    if (s.port > 0 && server_serves(ctx, s.port, 500)) {
      serving = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return process_alive(pid);
}

// Whether the system's own service keeper is there and answers ("" it is, else why not).
std::string no_keeper(const Ctx& ctx, bool system) {
  if (this_service_os() != ServiceOs::systemd) return "";
  std::error_code ec;
  std::string printed;
  if (!fs::exists("/run/systemd/system", ec)) return "this machine has no systemd running";
  if (!system && !ask_system(ctx, {"systemctl", "--user", "show-environment"}, printed))
    return "systemd answers nobody here (log in as this user, not through su or sudo)";
  return "";
}

// A user's unit starts with the machine only when the system lets the user's linger.
std::string linger_next(const Ctx& ctx) {
  if (this_service_os() != ServiceOs::systemd) return "";
  std::string printed;
  if (!ask_system(ctx, {"loginctl", "show-user", user_name(), "--property=Linger"}, printed) ||
      printed.find("Linger=no") == printed.npos)
    return "";
  return "`loginctl enable-linger` once, or it starts only when you log in and ends when you log "
         "out";
}

}  // namespace

void refresh_service_records(const Ctx& ctx) {
  for (const Service& s : services(ctx)) {
    if (s.port <= 0) continue;
    // Asked every time: after a restart the number kept may be another program's.
    const long pid = service_process(ctx, s, plan_of(ctx, s));
    server::Hosted h;
    const bool there = server::hosted_read(server::hosted_path(ctx.places.state, s.port), h);
    if (there && h.service != s.name && process_alive(h.pid)) continue;
    if (pid > 0 && (!there || h.pid != pid || h.service != s.name))
      server::hosted_write(ctx.places.state,
                           {pid, s.port, "dedicated", s.log, s.added, shown_words(s.argv), s.name});
    if (pid <= 0 && there && h.service == s.name) server::hosted_forget(ctx.places.state, s.port);
  }
}

int cmd_service_add(Ctx& ctx) {
  const std::string usage = cli(ctx) + " service add friday --dry-run -- " +
                            (ctx.spec.server[0] ? ctx.spec.server : "<program>") +
                            " --port=" + std::to_string(ctx.spec.default_port);
  if (ctx.words.size() < 2)
    return refuse(ctx, 2, "service add takes a name, then -- and the program with its arguments",
                  usage);
  Service s;
  s.name = ctx.words[0];
  s.system = ctx.has("system");
  s.added = static_cast<long long>(std::time(nullptr));
  const std::string program = ctx.words[1];
  std::vector<std::string> args(ctx.words.begin() + 2, ctx.words.end());
  if (!service_name(s.name))
    return refuse(ctx, 2, "'" + s.name + "' is no service's name: a to z, 0 to 9 and dashes",
                  usage);
  if (!std::ranges::all_of(program, [](char c) { return std::isalnum(c) || c == '_' || c == '-'; }))
    return refuse(ctx, 2,
                  "'" + program + "' is no program's name: only the game's own programs are run",
                  "name the one beside " + cli(ctx) + ", without its folder: " + usage);
  if (program == ctx.spec.window || program == ctx.spec.cli)
    return refuse(ctx, 2, program + " is not a program to keep running", usage);
  for (const std::string& a : args)
    if (a.find_first_of("\r\n") != a.npos || a.find('\0') != a.npos)
      return refuse(ctx, 2, "an argument holds a line break",
                    "put the lines in a cfg and name that");
  const bool server = program == ctx.spec.server;
  if (const std::string secret = secret_word(args); !secret.empty())
    return refuse(ctx, 1,
                  secret +
                      " would stand in the service's file and in the list of programs, where "
                      "others on this machine can read it",
                  server ? "keep it in the server's own cfg (" + cli(ctx) +
                               " server set <setting> <value>) and leave it out here"
                         : "keep it in the file of settings the program reads, or leave it out");
  take_own_flags(ctx, args);
  if (!need_places(ctx)) return 1;
  const fs::path state = fs::absolute(ctx.places.state);
  s.folder = ctx.has("folder") ? fs::absolute(ctx.flag("folder")).lexically_normal().string()
                               : (state / "services" / s.name).string();
  s.log = (fs::absolute(ctx.places.logs) / (s.name + ".log")).string();
  make_whole(args);
  if (server) args = server_words(ctx, args, s.port);
  s.argv = {fs::absolute(server::program_path(bin_dir(ctx), program)).lexically_normal().string()};
  s.argv.insert(s.argv.end(), args.begin(), args.end());
  const ServicePlan p = plan_of(ctx, s);
  s.file = p.file.empty() ? p.staged : p.file;
  const std::string written = p.staged.empty() ? p.file : p.staged;

  const std::string result = json_obj({{"name", json_str(s.name)},
                                       {"id", json_str(p.id)},
                                       {"file", json_str(s.file)},
                                       {"written", json_str(written)},
                                       {"text", json_str(p.text)},
                                       {"commands", json_strs(shown_all(p.add))},
                                       {"by_hand", json_bool(s.system)},
                                       {"command", json_str(shown_words(s.argv))},
                                       {"folder", json_str(s.folder)},
                                       {"log", json_str(s.log)},
                                       {"port", json_num(s.port)}});
  const std::string shown = "writes " + written + ":\n" + p.text + "\nkeeps its record in " +
                            record_path(ctx, s.name) + "\nruns in " + s.folder + "\nlogs to " +
                            s.log + "\n" + (s.system ? "to run by hand:\n" : "runs:\n") +
                            commands_text(p.add, "  ");
  if (ctx.has("dry-run"))
    return answer(ctx, result, shown,
                  "would keep " + program + " running, started " + starts_when(p, s.system) +
                      " (--dry-run: nothing written)");

  std::error_code ec;
  if (!fs::exists(s.argv[0], ec))
    return refuse(ctx, 1, s.argv[0] + " is not there",
                  "build it, or pass --bin=<the folder holding " + program + ">");
  Service was;
  if (read_service(record_path(ctx, s.name), was) || fs::exists(s.file, ec))
    return refuse(ctx, 1, "a service called " + s.name + " is there already",
                  cli(ctx) + " service remove " + s.name + ", or another name");
  if (is_root())
    return refuse(ctx, 1, "as root the program would run as root, with the whole machine in reach",
                  "make a user for it (useradd -m games), log in as them and run this there; "
                  "--system then gives the commands that need root");
  if (const std::string why = no_keeper(ctx, s.system); !why.empty())
    return refuse(ctx, 1, why,
                  server ? cli(ctx) +
                               " host --dedicated keeps a server running until the machine "
                               "restarts"
                         : "run " + program + " under the keeper this machine has");
  if (const std::string held = held_port(args, s.port); !held.empty())
    return refuse(ctx, 1, held, "stop that one (" + cli(ctx) + " host list), or pick another port");

  fs::create_directories(s.folder, ec);
  fs::create_directories(ctx.places.logs, ec);
  const bool had_log = fs::exists(s.log, ec);
  std::ofstream(s.log, std::ios::app).close();
  if (!fs::is_directory(s.folder, ec) || !fs::exists(s.log, ec))
    return refuse(ctx, 1, s.folder + " or " + s.log + " cannot be made",
                  "check the folders' permissions, or pass --state and --logs");
  if (!write_private(written, p.utf16 ? utf16_file(utf8(p.text)) : p.text) ||
      !write_private(record_path(ctx, s.name), service_text(s))) {
    forget(ctx, s, p);
    return refuse(ctx, 1, written + " cannot be written", "check the folder's permissions");
  }
  if (s.port > 0)
    std::ofstream(server::hosted_commands_path(ctx.places.state, s.port), std::ios::trunc).close();
  if (s.system)
    return answer(
        ctx, result,
        "wrote " + written + "; run these " + who_runs_them() + ":\n" + commands_text(p.add, "  "),
        "it then starts at once, and " + starts_when(p, true),
        one_line(p.add) + ", then " + cli(ctx) + " service show " + s.name);

  const auto undo = [&] {
    std::string ignored;
    end_now(ctx, s, p);
    run_all(ctx, p.remove, ignored);
    forget(ctx, s, p);
    run_all(ctx, p.removed, ignored);
    if (!had_log) fs::remove(s.log, ec);
  };
  std::string error;
  if (!run_all(ctx, p.add, error)) {
    undo();
    return refuse(ctx, 1, error + "; nothing is left of it", usage);
  }
  long pid = 0;
  bool serving = false;
  if (!stays_up(ctx, s, p, pid, serving)) {
    const std::string said = log_tail(s.log, 12);
    undo();
    return refuse(ctx, 1,
                  program + " stopped as it started, so the service is taken out again:\n" + said,
                  "fix what it says, then add it once more");
  }
  refresh_service_records(ctx);
  const std::string linger = linger_next(ctx);
  return answer(
      ctx, result,
      s.name + " runs as process " + std::to_string(pid) + ", log " + s.log + "\n" +
          "its file is " + s.file + "\n" +
          (s.port > 0 && !serving
               ? "it does not answer on port " + std::to_string(s.port) + " yet; its log says why\n"
               : ""),
      "started again when it fails, and " + starts_when(p, false),
      linger.empty()
          ? cli(ctx) + " service show " + s.name + "; service remove " + s.name + " takes it out"
          : linger);
}

int cmd_service_list(Ctx& ctx) {
  if (!need_places(ctx)) return 1;
  std::vector<std::string> rows;
  std::string text;
  int running = 0;
  for (const Service& s : services(ctx)) {
    const ServicePlan p = plan_of(ctx, s);
    const long pid = service_process(ctx, s, p);
    running += pid > 0 ? 1 : 0;
    rows.push_back(service_json(p, s, pid));
    text += s.name + "  " + state_word(p, s, pid) + "  " + fs::path(s.argv[0]).stem().string() +
            (s.port > 0 ? "  port " + std::to_string(s.port) : "") + "  starts " +
            starts_when(p, s.system) + "\n";
  }
  return answer(ctx, json_obj({{"services", core::json_arr(rows)}}), text,
                std::to_string(running) + " of " + std::to_string(rows.size()) + " services run",
                rows.empty() ? "" : cli(ctx) + " service show <name>");
}

int cmd_service_show(Ctx& ctx) {
  Service s;
  if (const int rc = named(ctx, s)) return rc;
  const ServicePlan p = plan_of(ctx, s);
  const long pid = service_process(ctx, s, p);
  const std::string state = state_word(p, s, pid);
  return answer(ctx, service_json(p, s, pid),
                "state    " + state + (pid > 0 ? ", process " + std::to_string(pid) : "") +
                    "\nruns     " + shown_words(s.argv) + "\nin       " + s.folder + "\nlog      " +
                    s.log + "\nfile     " + s.file + "\nstarts   " + starts_when(p, s.system) +
                    "\n",
                "", state == "waiting" ? one_line(p.add) : cli(ctx) + " logs " + s.name);
}

namespace {

// Start, stop and restart: the machine's are the administrator's to run.
int control(Ctx& ctx, ServiceCommands ServicePlan::*what, bool runs_after) {
  Service s;
  if (const int rc = named(ctx, s)) return rc;
  const ServicePlan p = plan_of(ctx, s);
  if (s.system)
    return refuse(ctx, 1, s.name + " is the machine's: an administrator's command",
                  one_line(p.*what) + " (" + who_runs_them() + ")");
  long pid = service_process(ctx, s, p);
  const bool stop = !runs_after;
  const bool restart = what == &ServicePlan::restart;
  if (stop && pid == 0)
    return answer(ctx, service_json(p, s, 0), s.name + " was not running\n", "");
  if (runs_after && !restart && pid > 0)
    return answer(ctx, service_json(p, s, pid), s.name + " runs already\n", "");
  std::string error;
  if (stop) {
    end_now(ctx, s, p);
    for (int i = 0; i < 50 && (pid = service_process(ctx, s, p)) > 0; i++)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    if (pid > 0)
      return refuse(ctx, 1, s.name + " did not stop (process " + std::to_string(pid) + ")",
                    one_line(p.stop));
    return answer(ctx, service_json(p, s, 0), "stopped " + s.name + "\n",
                  "the system starts it again " + starts_when(p, false),
                  cli(ctx) + " service start " + s.name + ", or service remove " + s.name);
  }
  // A program our runner keeps is ended before the system is asked; a stopped one is started.
  if (restart && p.ask.empty()) end_now(ctx, s, p);
  if (!run_all(ctx, restart && pid > 0 && !p.ask.empty() ? p.restart : p.start, error))
    return refuse(ctx, 1, error, cli(ctx) + " service show " + s.name);
  bool serving = false;
  if (!stays_up(ctx, s, p, pid, serving))
    return refuse(ctx, 1, s.name + " stopped as it started:\n" + log_tail(s.log, 12),
                  "fix what it says, then " + cli(ctx) + " service start " + s.name);
  refresh_service_records(ctx);
  return answer(ctx, service_json(p, s, pid),
                s.name + " runs as process " + std::to_string(pid) + "\n", "");
}

}  // namespace

int cmd_service_start(Ctx& ctx) { return control(ctx, &ServicePlan::start, true); }
int cmd_service_stop(Ctx& ctx) { return control(ctx, &ServicePlan::stop, false); }
int cmd_service_restart(Ctx& ctx) { return control(ctx, &ServicePlan::restart, true); }

int cmd_service_remove(Ctx& ctx) {
  Service s;
  if (const int rc = named(ctx, s)) return rc;
  const ServicePlan p = plan_of(ctx, s);
  std::error_code ec;
  std::string error;
  if (s.system) {
    // The file tells it: gone (or never put in place), what is left is ours. A task has none to
    // look at, so the system is asked.
    const bool there = p.file.empty() ? ask_system(ctx, {"schtasks", "/query", "/tn", p.id}, error)
                                      : fs::exists(p.file, ec);
    if (there) {
      ServiceCommands all = p.remove;
      all.insert(all.end(), p.removed.begin(), p.removed.end());
      return refuse(ctx, 1, s.name + " is the machine's: an administrator takes it out",
                    one_line(all) + " (" + who_runs_them() + "), then " + cli(ctx) +
                        " service remove " + s.name + " once more");
    }
  } else {
    end_now(ctx, s, p);
    run_all(ctx, p.remove, error);
    if (const long pid = service_process(ctx, s, p); pid > 0)
      return refuse(ctx, 1, s.name + " still runs (process " + std::to_string(pid) + "): " + error,
                    one_line(p.remove) + ", then once more");
  }
  forget(ctx, s, p);
  if (!s.system) run_all(ctx, p.removed, error);
  const bool kept = fs::exists(s.folder, ec);
  return answer(ctx,
                json_obj({{"name", json_str(s.name)},
                          {"file", json_str(s.file)},
                          {"folder_kept", json_bool(kept)}}),
                "removed " + s.name + " and " + s.file + "\n",
                kept ? "its folder " + s.folder + " and its log stay" : "its log stays");
}

// What the task runs on Windows: the program kept up, its log kept, its process beside the record.
int cmd_service_run(Ctx& ctx) {
  Service s;
  if (const int rc = named(ctx, s)) return rc;
  const std::string pid_file = pid_path(ctx, s.name);
  std::error_code ec;
  for (;;) {
    int code = 0;
    std::string error;
    const bool ran = server::run_wait(s.argv, s.log, code, error, s.folder, [&](long pid) {
      write_private(pid_file, std::to_string(pid));
    });
    fs::remove(pid_file, ec);
    if (!ran) return refuse(ctx, 1, error, cli(ctx) + " service show " + s.name);
    if (code == 0) return answer(ctx, "", s.name + " ended\n", "");
    std::this_thread::sleep_for(std::chrono::seconds(kRestartSeconds));
  }
}

}  // namespace ge::gamecli
