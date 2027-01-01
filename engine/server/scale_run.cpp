// `--scale`, defined: the ports, the processes behind them, the console, the state file.
//
// voice: agent (an operator's program: its lines are for whoever hosts; docs/architecture.md
// § Player text).
//
// ge:summary The --scale process defined: children, measuring, the plan acted on, status, state
// ge:keywords server scaling supervisor children spawn measure plan status state-file drain
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#include "server/scale_run.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "console/commands_file.hpp"
#include "console/console.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "net/address.hpp"
#include "net/front_link.hpp"
#include "net/udp_socket.hpp"
#include "server/keeper.hpp"
#include "server/main_internal.hpp"
#include "server/process.hpp"
#include "server/scale_beside.hpp"
#include "server/scale_config.hpp"
#include "server/scale_front.hpp"
#include "server/scale_measure.hpp"
#include "server/scale_policy.hpp"
#include "server/terminal.hpp"

namespace ge::server {

namespace {

namespace fs = std::filesystem;
namespace cn = ge::console;
using main_detail::say;

constexpr int kMostSlots = 256;
constexpr int64_t kSecond = 1'000'000;
constexpr int64_t kMeasureUs = 2 * kSecond;
constexpr int64_t kStateUs = 5 * kSecond;
constexpr int64_t kLearnUs = 5 * kSecond;  // up so long, a server knows all of its own answers
constexpr int64_t kEndUs = 20 * kSecond;   // asked to end and still there: made to

int64_t now_us() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// One server behind a port.
struct Child {
  ScaleServer s;
  long pid = 0;
  std::string log, map;
  int seated = 0, watchers = 0;
  int64_t started_us = 0, ready_us = 0, closing_us = 0, asked_us = 0;
  double own_cpu = 0, own_mb = 0;  // without its TV
  double cpu_s = -1;               // its processor time at the last measure
  int code = -1;                   // what it ended with
  int64_t measured_us = 0;
  bool played = false;  // people have been on it
  bool woken = false;   // started for somebody who waits
  int viewers = 0;      // its TV's place on it, which is nobody's
  uint16_t feed = 0;    // the port its TV reads it on, when the game has one for that
  Beside tv;
};

struct Game {
  ScaleGameSettings set;
  Front front;
  std::vector<Child> children;
  ScaleCost cost;
  bool learned_busy = false, learned_memory = false;
  int fails = 0;  // starts in a row that came to nothing
  int64_t not_before_us = 0;
  bool leaving = false;  // off the list, or its port changed: ends as it empties
  std::string why, trouble;
  Beside forward, proxy;
  bool sleeps() const { return front.sleep.talk != nullptr; }
};

// A file's change, seen by its time and size.
struct Seen {
  fs::file_time_type time;
  uintmax_t size = 0;
  bool there = false;
  bool operator==(const Seen&) const = default;
};
Seen look(const std::string& path) {
  Seen s;
  std::error_code ec;
  s.size = fs::file_size(path, ec);
  if (ec) return Seen{};
  s.time = fs::last_write_time(path, ec);
  s.there = !ec;
  return s;
}

std::string text_of(const char* format, double v) {
  char b[48];
  std::snprintf(b, sizeof b, format, v);
  return b;
}

// A port on this machine nobody has now.
uint16_t free_port() {
  net::Address at;
  net::parse_address("127.0.0.1:0", at);
  net::Transport t;
  if (!net::open_udp_transport(t, at, nullptr)) return 0;
  const uint16_t port = t.local.port;
  net::close_transport(t);
  return port;
}

// The environment a server is started in, taken back after.
void set_env(const char* name, const std::string& value) {
#if defined(_WIN32)
  _putenv_s(name, value.c_str());
#else
  if (value.empty())
    unsetenv(name);
  else
    setenv(name, value.c_str(), 1);
#endif
}

struct Scaler {
  const ServerGame& game;
  std::vector<std::string> args;  // every server's
  std::string cfg, folder, program, commands;
  ScaleSettings set;
  ScaleLimits limits;
  ScaleMemory memory;
  MachineSize machine;
  std::vector<std::unique_ptr<Game>> games;
  Keeper keeper;
  Seen seen;
  bool drain = false, ending = false;
  int64_t ending_us = 0;
  BesideHost beside;
  // The hub gives way to the servers, so what processor it takes (its maps' pictures, drawn once)
  // is never held against a start.
  Beside hub, demo_tv;
  double own_cpu = 0, own_cpu_s = -1;
  int64_t own_us = 0;
  cn::Console con{true};
  cn::CommandsFile typed;
  TermEdit edit;
  main_detail::TerminalLines* terminal = nullptr;
  bool edit_on = false;

  explicit Scaler(const ServerGame& g) : game(g) {
    hub.name = "hub";
    hub.gives_way = true;
    demo_tv.name = "recordings TV";
  }

  std::string name(const Game& g, int slot) const { return g.set.id + "#" + std::to_string(slot); }
  size_t running() const {
    size_t n = 0;
    for (const auto& g : games) n += g->children.size();
    return n;
  }
  int places() const {
    int n = 0;
    for (const auto& g : games)
      for (const Child& c : g->children) n += c.s.ready ? c.s.seats : std::max(1, g->cost.seats);
    return n;
  }
  double cores() const {
    double v = own_cpu + demo_tv.cpu;
    for (const auto& g : games) {
      v += g->forward.cpu + g->proxy.cpu;
      for (const Child& c : g->children) v += c.s.cpu;
    }
    return v;
  }
  double megabytes() const {
    double v = hub.memory_mb + demo_tv.memory_mb;
    for (const auto& g : games) {
      v += g->forward.memory_mb + g->proxy.memory_mb;
      for (const Child& c : g->children) v += c.s.memory_mb;
    }
    return v;
  }
  std::string used() const {
    return std::to_string(running()) + " of " + std::to_string(limits.most) + " servers, " +
           std::to_string(places()) +
           (limits.most_players > 0 ? " of " + std::to_string(limits.most_players) : "") +
           " player places, " + text_of("%.2f", cores()) + " of " + text_of("%.2f", limits.cpu) +
           " cores, " + text_of("%.0f", megabytes()) + " of " + text_of("%.0f", limits.memory_mb) +
           " MB";
  }

  bool open_game(const ScaleGameSettings& s, std::string& error);
  bool sync_games(std::string& error);
  void reload();
  void start(Game& g, int slot);
  void hear(Game& g, int64_t at);
  void reap(Game& g, int64_t at);
  void run_beside(Game& g, int64_t at);
  void run_hub(int64_t at);
  void measure(int64_t at);
  void plan(int64_t at);
  void tell(const std::string& whom, const std::string& line);
  void end(const std::string& why);
  std::string status() const;
  void write_state() const;
  void add_commands();
  void read_lines();
  int loop();
};

bool Scaler::open_game(const ScaleGameSettings& s, std::string& error) {
  auto g = std::make_unique<Game>();
  g->set = s;
  net::Address at, near;
  net::parse_address("127.0.0.1:0", near);
  const std::string where = (set.ip.empty() ? "0.0.0.0" : set.ip) + ":" + std::to_string(s.port);
  if (!net::parse_address(where, at)) {
    error = "scale_ip '" + set.ip + "' is not an address";
    return false;
  }
  std::string why;
  if (!net::open_udp_transport(g->front.port, at, &why) ||
      !net::open_udp_transport(g->front.back, near, &why)) {
    error = s.id + ": cannot open port " + std::to_string(s.port) + ": " + why +
            ". Is a server running on it already? Stop that one, or give " + s.id +
            " another scale_port";
    return false;
  }
  front_begin(g->front, net::os_entropy(), net::os_entropy());
  g->front.sleep.talk = s.keep_warm != 0 ? nullptr : s.talk;
  g->front.sleep.status_protocol = game.protocol;
  g->front.servers.resize(kMostSlots);
  say(stdout, "%s (%s): port %d\n", s.id.c_str(), s.title.c_str(), s.port);
  games.push_back(std::move(g));
  return true;
}

// The games brought to the settings: new ones opened, those no longer named left to empty. A game
// whose port changed leaves and comes back on the new one.
bool Scaler::sync_games(std::string& error) {
  std::vector<const ScaleGameSettings*> served;
  if (!scale_served(set, served, error)) return false;
  for (auto& g : games) {
    const auto it = std::find_if(served.begin(), served.end(), [&](const ScaleGameSettings* s) {
      return s->id == g->set.id && s->port == g->set.port;
    });
    const bool leaves = it == served.end();
    if (leaves && !g->leaving)
      say(stdout, "%s: its servers on port %d end as they empty\n", g->set.id.c_str(), g->set.port);
    g->leaving = leaves;
    if (leaves) continue;
    g->set = **it;
    g->front.sleep.talk = g->set.keep_warm != 0 ? nullptr : g->set.talk;
  }
  bool ok = true;
  for (const ScaleGameSettings* s : served) {
    // One still leaving its old port comes back once that is closed.
    if (std::any_of(games.begin(), games.end(),
                    [&](const auto& g) { return g->set.id == s->id || g->set.port == s->port; }))
      continue;
    std::string why;
    if (open_game(*s, why)) continue;
    ok = false;
    error = why;
  }
  return ok;
}

void Scaler::reload() {
  const Seen now = look(cfg);
  if (now == seen || !now.there) return;
  seen = now;
  std::string error;
  if (!load_scale_cfg(cfg, game, set, error)) {
    say(stdout, "scaling.cfg was changed but does not read, so nothing changes: %s\n",
        error.c_str());
    return;
  }
  limits = scale_limits(set, machine);
  for (auto& g : games) sleep_forget(g->front.sleep);  // its name or its map may be another
  if (!sync_games(error)) say(stdout, "%s\n", error.c_str());
  say(stdout, "scaling.cfg read again: %s\n", used().c_str());
}

void Scaler::start(Game& g, int slot) {
  Child c;
  c.s.slot = slot;
  c.started_us = now_us();
  c.woken = sleep_wanted(g.front.sleep);
  c.log = (fs::path(folder) / "logs" / (g.set.id + "-" + std::to_string(slot) + ".log")).string();
  std::error_code ec;
  if (fs::exists(c.log, ec)) fs::rename(c.log, c.log + ".old", ec);  // one before it is kept
  std::vector<std::string> argv{program};
  argv.insert(argv.end(), args.begin(), args.end());
  argv.push_back("--port=" + std::to_string(g.set.port));
  // The flags go first: the words after the first `+` are the console's.
  std::vector<std::string> after;
  for (const std::string& more : {g.set.own_args, g.set.args})
    for (std::string& w : scale_words(more)) {
      const bool flag = w.rfind("--", 0) == 0;
      (flag ? argv : after).push_back(std::move(w));
    }
  argv.insert(argv.end(), after.begin(), after.end());
  if (g.set.tv != nullptr && g.set.tv_feed != nullptr &&
      scale_range_port(g.set.tv_ports, slot) != 0) {
    c.feed = free_port();
    for (std::string& w : beside_words(g.set.tv_feed, {{"feed", std::to_string(c.feed)}}))
      argv.push_back(std::move(w));
  }
  net::FrontPlace place;
  place.front = g.front.back.local;
  place.key = g.front.key;
  place.slot = static_cast<uint16_t>(slot);
  set_env(net::kFrontEnv, net::front_place_text(place));
  std::string error;
  const bool ok = spawn_detached(argv, "", c.log, c.pid, error);
  set_env(net::kFrontEnv, "");
  if (!ok) {
    g.fails++;
    g.not_before_us = now_us() + 30 * kSecond;
    g.trouble = error;
    say(stdout, "%s did not start: %s\n", name(g, slot).c_str(), error.c_str());
    return;
  }
  keeper_add(keeper, c.pid);
  g.children.push_back(std::move(c));
  say(stdout, "%s starts (%s)\n", name(g, slot).c_str(), used().c_str());
}

// What the servers said last, and since when it has been so.
void Scaler::hear(Game& g, int64_t at) {
  for (Child& c : g.children) {
    const FrontServer& f = g.front.servers[static_cast<size_t>(c.s.slot) - 1];
    if (f.at.family == net::Family::none) continue;
    if (!c.s.ready) {
      c.s.ready = true;
      c.ready_us = at;
      g.fails = 0;
      g.trouble.clear();
      say(stdout, "%s is up after %.1f s, on %s\n", name(g, c.s.slot).c_str(),
          static_cast<double>(at - c.started_us) / 1e6, f.report.map.c_str());
    }
    // Its own TV takes a spectator's place by the door, or is the one that watches its feed.
    c.viewers = front_door_seated(g.front, c.s.slot, at);
    c.s.people = std::max(0, f.report.people - c.viewers);
    c.s.bots = f.report.bots;
    c.s.seats = f.report.seats;
    g.cost.seats = c.s.seats;
    c.s.match = f.report.match;
    const int own = c.feed != 0 && beside_up(c.tv) ? 1 : 0;
    c.watchers = std::max(0, f.report.watchers - own);
    c.s.held = f.report.recording || c.watchers > 0;
    c.map = f.report.map;
    c.seated = f.report.seated;
    const auto since = [at](int64_t& t, bool is) {
      if (!is)
        t = 0;
      else if (t == 0)
        t = at;
    };
    since(c.s.people_us, c.s.people > 0);
    since(c.s.empty_us, c.s.people == 0);
    since(c.s.full_us, c.s.people + c.s.bots >= c.s.seats || (c.s.people > 0 && c.s.match));
    // A join on its way in, or waiting for this one, is not nobody.
    if (g.sleeps() && c.s.empty_us != 0 && c.s.slot == g.front.open)
      c.s.empty_us = std::max(c.s.empty_us, g.front.knock_us);
    c.played = c.played || c.s.people > 0;
    // Started to be asked: until it was asked twice, the second time when it had settled.
    c.s.brief = g.sleeps() && g.front.sleep.rounds > 1 && !c.woken && !c.played &&
                at - g.front.knock_us > kLearnUs;
  }
}

void Scaler::reap(Game& g, int64_t at) {
  for (size_t i = 0; i < g.children.size();) {
    Child& c = g.children[i];
    if (c.s.closing) {
      if (at - c.asked_us >= kSecond) {  // said again, should the word have been lost
        c.asked_us = at;
        front_line(g.front, c.s.slot, "quit", at);
      }
      std::string error;
      if (at - c.closing_us > kEndUs) process_stop(c.pid, 2000, error);
    } else if (!c.s.ready && at - c.started_us > kStartingUs) {
      std::string error;
      say(stdout, "%s has said nothing for %lld s and is stopped; its log: %s\n",
          name(g, c.s.slot).c_str(), static_cast<long long>(kStartingUs / kSecond), c.log.c_str());
      process_stop(c.pid, 2000, error);
    }
    int code = -1;
    if (c.pid != 0 && process_alive(c.pid, &code)) {
      i++;
      continue;
    }
    if (c.pid != 0 && c.tv.pid != 0) {
      // Its TV goes with it: asked to end now, and gone before the server is forgotten.
      c.code = code;
      keeper_drop(keeper, c.pid);
      c.pid = 0;
    }
    if (c.tv.pid != 0) {
      i++;
      continue;
    }
    if (c.pid == 0) code = c.code;
    if (c.pid != 0) keeper_drop(keeper, c.pid);
    front_drop(g.front, c.s.slot);
    if (c.s.closing) {
      say(stdout, "%s has ended\n", name(g, c.s.slot).c_str());
    } else if (c.s.ready && at - c.started_us > 60 * kSecond) {
      say(stdout, "%s ended by itself (%d) with %d on it and is started again when needed: %s\n",
          name(g, c.s.slot).c_str(), code, c.s.people, last_line(c.log).c_str());
    } else {
      // It came to nothing: tried again after 15 s, 30 s, a minute, to ten minutes.
      g.fails++;
      const int64_t wait = std::min<int64_t>(600, 15ll << std::min(g.fails - 1, 6)) * kSecond;
      g.not_before_us = at + wait;
      const std::string line = last_line(c.log);
      g.trouble = "it does not start: " + (line.empty() ? "its log is empty" : line);
      say(stdout, "%s did not start (%d), tried again in %lld s: %s\n", name(g, c.s.slot).c_str(),
          code, static_cast<long long>(wait / kSecond), line.c_str());
    }
    g.children.erase(g.children.begin() + static_cast<std::ptrdiff_t>(i));
  }
}

// What stands beside the servers: a TV from the first person on a server until it ends, a
// forwarder and a proxy while the game is served.
void Scaler::run_beside(Game& g, int64_t at) {
  std::vector<std::string> said;
  const auto address = [](uint16_t port) { return "127.0.0.1:" + std::to_string(port); };
  for (Child& c : g.children) {
    std::vector<std::string> words;
    const int port = scale_range_port(g.set.tv_ports, c.s.slot);
    if (g.set.tv != nullptr && port != 0 && c.pid != 0 && c.s.ready && c.played && !c.s.closing) {
      net::Address near;
      net::parse_address("127.0.0.1:0", near);
      const uint16_t at_port =
          g.set.tv_feed != nullptr ? c.feed : front_door(g.front, c.s.slot, near).port;
      const int web = scale_range_port(g.set.tv_web_ports, c.s.slot);
      if (at_port != 0) {
        words = beside_words(g.set.tv, {{"server", address(at_port)},
                                        {"public", address(static_cast<uint16_t>(g.set.port))},
                                        {"port", std::to_string(port)},
                                        {"web", web != 0 ? std::to_string(web) : ""}});
        for (std::string& w : scale_words(g.set.tv_args)) words.push_back(std::move(w));
      }
    }
    if (c.tv.name.empty()) c.tv.name = g.set.id + " TV " + std::to_string(c.s.slot);
    beside_step(c.tv, beside, words, at, said);
  }
  const bool serves = !ending && !g.leaving && !drain;
  for (const auto& [b, tool, port, what] :
       {std::tuple{&g.forward, g.set.forward, g.set.forward_port, " forwarder"},
        std::tuple{&g.proxy, g.set.proxy, g.set.proxy_port, " proxy"}}) {
    std::vector<std::string> words;
    if (serves && tool != nullptr && port != 0)
      words = beside_words(tool, {{"server", address(static_cast<uint16_t>(g.set.port))},
                                  {"port", std::to_string(port)}});
    b->name = g.set.id + what;
    beside_step(*b, beside, words, at, said);
  }
  for (const std::string& line : said) say(stdout, "%s\n", line.c_str());
}

// The hub runs as long as `--scale` does: with every game asleep its pages still list the ports.
void Scaler::run_hub(int64_t at) {
  std::vector<std::string> words, said;
  if (set.hub != nullptr && set.hub_on != 0 && !ending) {
    // scale_port and scale_tv_ports of each game: a TV's own record puts Watch on its server.
    std::string servers;
    const auto ask = [&servers](const std::string& ports) {
      servers += (servers.empty() ? "127.0.0.1:" : ",127.0.0.1:") + ports;
    };
    for (const auto& g : games) {
      if (g->leaving) continue;
      ask(std::to_string(g->set.port));
      if (!g->set.tv_ports.empty()) ask(g->set.tv_ports);
    }
    if (set.demo_tv != nullptr && set.demo_tv_port != 0) ask(std::to_string(set.demo_tv_port));
    std::error_code ec;
    const fs::path own = fs::path(folder) / "hub.cfg";
    const bool has = fs::exists(own, ec);
    words = beside_words(set.hub, {{"port", std::to_string(set.hub_port)},
                                   {"servers", servers},
                                   {"cfg", has ? own.string() : ""},
                                   {"careful", has ? "" : "0"}});
    for (std::string& w : scale_words(set.hub_args)) words.push_back(std::move(w));
  }
  beside_step(hub, beside, words, at, said);

  // Its TV of recordings reads the list as it starts, so the hub is given a moment to have one.
  std::vector<std::string> tv;
  const bool from_hub = set.hub != nullptr && set.hub_on != 0;
  const bool hub_there = beside_up(hub) && at - hub.started_us > 10 * kSecond;
  if (set.demo_tv != nullptr && set.demo_tv_port != 0 && !ending &&
      (!from_hub || hub_there || beside_up(demo_tv))) {
    tv = beside_words(
        set.demo_tv,
        {{"port", std::to_string(set.demo_tv_port)},
         {"web", set.demo_tv_web_port != 0 ? std::to_string(set.demo_tv_web_port) : ""},
         {"hub", from_hub ? "http://127.0.0.1:" + std::to_string(set.hub_port) : ""}});
    for (std::string& w : scale_words(set.demo_tv_args)) tv.push_back(std::move(w));
  }
  beside_step(demo_tv, beside, tv, at, said);
  for (const std::string& line : said) say(stdout, "%s\n", line.c_str());
}

void Scaler::measure(int64_t at) {
  const auto step = [at](long pid, double& cpu, double& last_s, int64_t& last_us, double* mb) {
    ProcessUse u;
    if (!process_use(pid, u)) return;
    if (mb != nullptr) *mb = u.memory_mb;
    if (last_s >= 0 && at > last_us) {
      const double now = (u.cpu_s - last_s) / (static_cast<double>(at - last_us) / 1e6);
      cpu += (now - cpu) * 0.2;  // over about ten seconds
    }
    last_s = u.cpu_s;
    last_us = at;
  };
  step(own_process(), own_cpu, own_cpu_s, own_us, nullptr);
  const auto step_beside = [&step](Beside& b) {
    if (b.pid != 0) step(b.pid, b.cpu, b.cpu_s, b.measured_us, &b.memory_mb);
  };
  step_beside(hub);
  step_beside(demo_tv);
  for (auto& g : games) {
    step_beside(g->forward);
    step_beside(g->proxy);
    for (Child& c : g->children) {
      if (c.pid == 0) continue;
      step_beside(c.tv);
      step(c.pid, c.own_cpu, c.cpu_s, c.measured_us, &c.own_mb);
      c.s.cpu = c.own_cpu + c.tv.cpu;  // a server costs what its TV does too
      c.s.memory_mb = c.own_mb + c.tv.memory_mb;
      if (!c.s.ready || at - c.started_us < 30 * kSecond) continue;
      // One that nobody has been on yet will take more than it does now.
      const double memory_mb = c.s.memory_mb * (c.played ? 1.0 : 1.5);
      g->cost.memory_mb =
          g->learned_memory ? std::max(g->cost.memory_mb * 0.9995, memory_mb) : memory_mb;
      g->learned_memory = true;
      if (c.s.people_us != 0 && at - c.s.people_us > 30 * kSecond) {
        // The most one has taken, slowly forgotten.
        g->cost.busy_cpu = g->learned_busy ? std::max(g->cost.busy_cpu * 0.9995, c.s.cpu)
                                           : std::max(c.s.cpu, 0.01);
        g->learned_busy = true;
      }
    }
  }
}

// Why nobody can be let in now, as a player reads it; "": a server starts for him.
std::string refusal(const Game& g, const std::string& refused, bool drain, int64_t at) {
  if (g.leaving || drain) return "This server is closing down.";
  if (bool never = false; scale_no_places(refused, never))
    return never
               ? "This server can't be started: it has more places for players than are served "
                 "here."
               : "This server can't be started right now: every place for players here is in use. "
                 "Try again in a while.";
  if (!refused.empty())
    return "This server can't be started right now: the machine has no room for another one. Try "
           "again in a while.";
  if (at < g.not_before_us) return "This server can't be started right now. Try again in a while.";
  return "";
}

void Scaler::plan(int64_t at) {
  for (const bool leaving : {false, true}) {
    std::vector<ScaleGameState> view;
    std::vector<Game*> who;
    for (auto& g : games) {
      ScaleGameState v;
      v.id = g->set.id;
      v.most = g->set.most;
      v.most_players = g->set.most_players;
      v.cost = g->cost;
      v.sleeps = g->sleeps();
      v.wanted = sleep_wanted(g->front.sleep);
      v.learn = !g->front.sleep.learned;
      v.not_before_us = g->leaving ? std::numeric_limits<int64_t>::max() : g->not_before_us;
      for (const Child& c : g->children) v.servers.push_back(c.s);
      view.push_back(std::move(v));
      who.push_back(g.get());
    }
    ScaleLimits l = limits;
    l.cpu = std::max(0.0, l.cpu - own_cpu - demo_tv.cpu);
    l.memory_mb = std::max(0.0, l.memory_mb - hub.memory_mb - demo_tv.memory_mb);
    for (const auto& g : games) {
      l.cpu = std::max(0.0, l.cpu - g->forward.cpu - g->proxy.cpu);
      l.memory_mb = std::max(0.0, l.memory_mb - g->forward.memory_mb - g->proxy.memory_mb);
    }
    ScaleMemory scratch = memory;
    ScalePlan p = scale_plan(view, l, leaving ? scratch : memory, drain || leaving, at);
    for (size_t i = 0; i < who.size(); i++) {
      if (who[i]->leaving != leaving) continue;
      const bool room = std::any_of(
          view[i].servers.begin(), view[i].servers.end(),
          [&](const ScaleServer& s) { return s.slot == p.open[i] && scale_joinable(s); });
      front_open(who[i]->front, p.open[i], room);
      who[i]->front.sleep.refusal = refusal(*who[i], p.refused[i], drain, at);
      if (p.why[i] != who[i]->why) {
        who[i]->why = p.why[i];
        if (!p.why[i].empty())
          say(stdout, "%s: no more servers are started: %s\n", who[i]->set.id.c_str(),
              p.why[i].c_str());
      }
    }
    for (const ScaleAct& a : p.acts) {
      Game& g = *who[static_cast<size_t>(a.game)];
      if (g.leaving != leaving) continue;
      if (a.kind == ScaleAct::Kind::start) {
        start(g, a.slot);
        continue;
      }
      for (Child& c : g.children) {
        if (c.s.slot != a.slot) continue;
        c.s.closing = true;
        c.closing_us = at;
        c.asked_us = 0;
        if (c.s.brief)
          say(stdout, "%s: its port answers, and a server starts when somebody joins\n",
              g.set.id.c_str());
        else
          say(stdout, "%s is empty and ends\n", name(g, a.slot).c_str());
      }
    }
  }
  for (auto& g : games) {
    const bool first = !g->front.sleep.learned;
    const bool quiet = std::all_of(g->children.begin(), g->children.end(), [&](const Child& c) {
      return c.s.people + c.viewers == 0 &&
             (c.s.slot != g->front.open || first || at - c.ready_us > kLearnUs);
    });
    front_sleep(g->front, quiet, at);
  }
  // A game that has left and is empty gives its port back; one waiting for the port comes back.
  const size_t had = games.size();
  std::erase_if(games, [](const std::unique_ptr<Game>& g) {
    if (!g->leaving || !g->children.empty() || g->forward.pid != 0 || g->proxy.pid != 0)
      return false;
    front_farewell(g->front, now_us());
    net::close_transport(g->front.port);
    net::close_transport(g->front.back);
    return true;
  });
  if (games.size() != had) {
    std::string error;
    if (!sync_games(error)) say(stdout, "%s\n", error.c_str());
  }
}

void Scaler::tell(const std::string& whom, const std::string& line) {
  const size_t hash = whom.find('#');
  const std::string id = whom.substr(0, hash);
  const int slot = hash == std::string::npos ? 0 : std::atoi(whom.c_str() + hash + 1);
  int told = 0;
  for (auto& g : games) {
    if (id != "all" && g->set.id != id) continue;
    for (const Child& c : g->children)
      if ((slot == 0 || c.s.slot == slot) && front_line(g->front, c.s.slot, line, now_us())) told++;
  }
  if (told == 0)
    con.print("No server is called " + whom + "; status lists them.");
  else
    con.print("Sent to " + std::to_string(told) + (told == 1 ? " server" : " servers") +
              "; the answer is in its log.");
}

void Scaler::end(const std::string& why) {
  if (ending) return;
  ending = true;
  ending_us = now_us();
  say(stdout, "%s: every server ends\n", why.c_str());
  for (auto& g : games)
    for (Child& c : g->children) {
      c.s.closing = true;
      c.closing_us = ending_us;
      c.asked_us = 0;
      std::string error;
      if (!c.s.ready && c.pid != 0) process_stop(c.pid, 0, error);
    }
}

std::string Scaler::status() const {
  std::string out = used() + (drain ? " (draining: each server ends as it empties)" : "");
  if (hub.pid != 0)
    out += "\nhub: http://localhost:" + std::to_string(set.hub_port) + "/, " +
           text_of("%.1f", hub.cpu * 100) + "% of a core, " + text_of("%.0f", hub.memory_mb) +
           " MB";
  if (!hub.trouble.empty()) out += "\nhub: " + hub.trouble;
  if (demo_tv.pid != 0)
    out += "\nrecordings TV: port " + std::to_string(set.demo_tv_port) + ", " +
           text_of("%.1f", demo_tv.cpu * 100) + "% of a core, " +
           text_of("%.0f", demo_tv.memory_mb) + " MB";
  if (!demo_tv.trouble.empty()) out += "\nrecordings TV: " + demo_tv.trouble;
  for (const auto& g : games) {
    out += "\n" + g->set.id + " (" + g->set.title + "), port " + std::to_string(g->set.port) + ":";
    if (g->children.empty())
      out += g->sleeps() && g->front.sleep.learned ? " asleep, a server starts when somebody joins"
                                                   : " no server";
    if (const size_t n = g->front.sleep.waiting.size(); n > 0)
      out += " " + std::to_string(n) + " waiting to join";
    for (const Child& c : g->children) {
      out += "\n  #" + std::to_string(c.s.slot) + "  ";
      if (!c.s.ready) {
        out += "starting";
        continue;
      }
      out += std::to_string(c.s.people) + "/" + std::to_string(c.s.seats) + " people on " + c.map +
             ", " + text_of("%.1f", c.s.cpu * 100) + "% of a core, " +
             text_of("%.0f", c.s.memory_mb) + " MB";
      if (const int bots = c.seated - c.s.people - c.viewers; bots > 0)
        out += ", " + std::to_string(bots) + " bots";
      if (c.watchers > 0) out += ", " + std::to_string(c.watchers) + " watching";
      if (c.s.match) out += ", in a match";
      if (c.s.closing) out += ", ending";
      if (c.s.slot == g->front.open) out += ", takes the next player";
      if (c.tv.pid != 0)
        out += ", its TV on " + std::to_string(scale_range_port(g->set.tv_ports, c.s.slot));
      if (!c.tv.trouble.empty()) out += "\n      TV: " + c.tv.trouble;
    }
    for (const auto& [b, port, what] : {std::tuple{&g->forward, g->set.forward_port, "forwarder"},
                                        std::tuple{&g->proxy, g->set.proxy_port, "proxy"}}) {
      if (b->pid != 0) out += "\n  " + std::string(what) + " on port " + std::to_string(port);
      if (!b->trouble.empty()) out += "\n  " + std::string(what) + ": " + b->trouble;
    }
    if (!g->why.empty()) out += "\n  No more are started: " + g->why + ".";
    if (!g->trouble.empty()) out += "\n  " + g->trouble;
  }
  return out;
}

void Scaler::write_state() const {
  using namespace core;
  const auto real = [](double v) { return text_of("%.3f", v); };
  std::vector<std::string> list;
  for (const auto& g : games) {
    std::vector<std::string> servers;
    for (const Child& c : g->children)
      servers.push_back(json_obj(
          {{"slot", json_num(c.s.slot)},
           {"pid", json_num(c.pid)},
           {"ready", json_bool(c.s.ready)},
           {"ending", json_bool(c.s.closing)},
           {"people", json_num(c.s.people)},
           {"seats", json_num(c.s.seats)},
           {"bots", json_num(std::max(0, c.seated - c.s.people - c.viewers))},
           {"tv_port", json_num(c.tv.pid == 0 ? 0 : scale_range_port(g->set.tv_ports, c.s.slot))},
           {"watching", json_num(c.watchers)},
           {"match", json_bool(c.s.match)},
           {"map", json_str(c.map)},
           {"cores", real(c.s.cpu)},
           {"memory_mb", real(c.s.memory_mb)},
           {"log", json_str(c.log)}}));
    list.push_back(
        json_obj({{"id", json_str(g->set.id)},
                  {"title", json_str(g->set.title)},
                  {"port", json_num(g->set.port)},
                  {"open", json_num(g->front.open)},
                  {"asleep", json_bool(g->sleeps() && g->children.empty())},
                  {"waiting", json_num(static_cast<long long>(g->front.sleep.waiting.size()))},
                  {"forward_port", json_num(g->forward.pid != 0 ? g->set.forward_port : 0)},
                  {"proxy_port", json_num(g->proxy.pid != 0 ? g->set.proxy_port : 0)},
                  {"why_no_more", json_str(g->why)},
                  {"trouble", json_str(g->trouble)},
                  {"servers", json_arr(servers)}}));
  }
  const std::string all =
      json_obj({{"pid", json_num(own_process())},
                {"written", json_num(main_detail::wall_unix_us() / 1000000)},
                {"cfg", json_str(cfg)},
                {"draining", json_bool(drain)},
                {"hub_port", json_num(hub.pid != 0 ? set.hub_port : 0)},
                {"demo_tv_port", json_num(demo_tv.pid != 0 ? set.demo_tv_port : 0)},
                {"servers", json_num(static_cast<long long>(running()))},
                {"max_servers", json_num(limits.most)},
                {"places", json_num(places())},
                {"max_players", json_num(limits.most_players)},
                {"cores", real(cores())},
                {"max_cores", real(limits.cpu)},
                {"memory_mb", real(megabytes())},
                {"max_memory_mb", real(limits.memory_mb)},
                {"games", json_arr(list)}});
  core::replace_file(scale_state_path(cfg), all + "\n", nullptr, core::FileGuard::kOwnerOnly);
}

void Scaler::add_commands() {
  con.set_sink([](std::string_view line) { main_detail::terminal_print("", line); });
  con.add_command("status", "status: every game's port and servers, who is on them, what is used",
                  [this](cn::Console& c, const cn::Args&) { c.print(status()); });
  con.add_command("tell",
                  "tell GAME LINE, tell GAME#N LINE, tell all LINE: run a console line on a game's "
                  "servers, on one of them, or on every one",
                  [this](cn::Console& c, const cn::Args& a) {
                    if (a.size() < 3) {
                      c.print("tell: name the game and the line (tell q2#1 map q2dm3)");
                      return;
                    }
                    const size_t at = a.raw.find(a[1]);
                    const size_t line = a.raw.find_first_not_of(" \t\"", at + a[1].size());
                    tell(a[1], a.raw.substr(line));
                  });
  con.add_command("drain",
                  "drain: start nothing more, end each server when nobody is on it, then end; "
                  "drain 0 goes back",
                  [this](cn::Console& c, const cn::Args& a) {
                    drain = a.size() < 2 || a[1] != "0";
                    c.print(drain ? "Draining: each server ends as it empties."
                                  : "Servers are started again as they are needed.");
                  });
  con.add_command("quit", "quit: end every server now and then this program; the players are told",
                  [this](cn::Console&, const cn::Args&) { end("quit"); });
}

void Scaler::read_lines() {
  std::string lines = cn::commands_added(typed);
  if (terminal != nullptr) {
    const std::string keys = main_detail::terminal_typed(*terminal);
    if (edit_on) {
      std::string shown;
      std::vector<std::string> done;
      for (const char k : keys) term_feed(edit, con, k, shown, done);
      std::fputs(shown.c_str(), stdout);
      for (const std::string& l : done) lines += l + "\n";
    } else {
      lines += keys;
    }
  }
  if (!lines.empty()) con.execute(lines);
  std::fflush(stdout);
}

int Scaler::loop() {
  int64_t next_tick = 0, next_measure = 0, next_state = 0, next_alive = 0;
  for (;;) {
    std::vector<const net::UdpSocket*> wait;
    for (const auto& g : games) {
      wait.push_back(&g->front.port.udp);
      wait.push_back(&g->front.back.udp);
      for (size_t i = 0; i < g->front.doors; i++)
        if (g->front.servers[i].door != nullptr) wait.push_back(&g->front.servers[i].door->udp);
    }
    const int64_t before = now_us();
    const int64_t left = std::clamp<int64_t>(next_tick - before, 0, kSecond);
    net::udp_wait(wait, static_cast<int>((left + 999) / 1000));
    const int64_t at = now_us();
    for (auto& g : games) {
      front_step(g->front, at);
      if (g->front.news) next_tick = at;  // somebody waits, or a server is up: no time is lost
      g->front.news = false;
    }
    if (at < next_tick) continue;
    next_tick = at + kSecond / 4;
    read_lines();
    if (main_detail::stop_asked()) end("stopped by a signal");
    for (auto& g : games) {
      hear(*g, at);
      reap(*g, at);
      run_beside(*g, at);
    }
    run_hub(at);
    if (ending || drain) {
      const bool beside_left = std::any_of(games.begin(), games.end(), [](const auto& g) {
        return g->forward.pid != 0 || g->proxy.pid != 0;
      });
      if (!beside_left && running() == 0 && !ending && (hub.pid != 0 || demo_tv.pid != 0))
        end("drained");
      if (running() == 0 && !beside_left && hub.pid == 0 && demo_tv.pid == 0) {
        for (auto& g : games) front_farewell(g->front, at);
        std::error_code ec;
        fs::remove(scale_state_path(cfg), ec);
        say(stdout, "done: every server has ended\n");
        return 0;
      }
    }
    if (ending) continue;
    if (at >= next_alive) {
      next_alive = at + kSecond;
      for (auto& g : games)
        for (const Child& c : g->children) front_line(g->front, c.s.slot, "", at);
      reload();
    }
    if (at >= next_measure) {
      next_measure = at + kMeasureUs;
      measure(at);
    }
    plan(at);
    if (at >= next_state) {
      next_state = at + kStateUs;
      write_state();
    }
  }
}

}  // namespace

std::string scale_state_path(const std::string& cfg) {
  return (fs::path(cfg).parent_path() / "scaling-state.json").string();
}

int scale_main(const std::vector<std::string>& args, const std::string& file,
               const ServerGame& game) {
  const auto refuse = [&](const std::string& why) {
    std::fprintf(stderr, "%s: %s\n", game.binary, why.c_str());
    return 1;
  };
  const auto made = std::make_unique<Scaler>(game);
  Scaler& s = *made;
  for (const std::string& a : args) {
    const std::string key = a.substr(0, a.find('='));
    for (const char* lone : {"--port", "--ports", "--offline", "--replay", "--record", "--log",
                             "--manual", "--explain", "--for"})
      if (key == lone)
        return refuse("--scale cannot go with " + key +
                      (key.rfind("--port", 0) == 0
                           ? ": each game's port is the scale_port in its scope in scaling.cfg"
                           : ", which one server takes alone"));
    if (key == "--commands" && a.size() > 11)
      s.commands = a.substr(11);
    else
      s.args.push_back(a);
  }
  s.cfg = file.empty() ? scale_cfg_path(game) : file;
  if (s.cfg.empty()) return refuse("this game has no servers folder: name the file, --scale=FILE");
  std::error_code ec;
  s.cfg = fs::absolute(s.cfg, ec).string();
  s.folder = fs::path(s.cfg).parent_path().string();
  fs::create_directories(fs::path(s.folder) / "logs", ec);
  if (!fs::exists(s.cfg, ec)) {
    std::string why;
    if (!core::replace_file(s.cfg, scale_cfg_text(game), &why, core::FileGuard::kOwnerOnly))
      return refuse("cannot write " + s.cfg + ": " + why);
    say(stdout,
        "%s was written: every game on its own port, the limits worked out from this "
        "machine\n",
        s.cfg.c_str());
  }
  std::string error;
  if (!load_scale_cfg(s.cfg, game, s.set, error)) return refuse(error);
  s.seen = look(s.cfg);
  s.program = self_program(nullptr);
  if (!fs::exists(s.program, ec))
    return refuse("cannot tell this program's own file, to start servers with");
  s.beside = {fs::path(s.program).parent_path().string(), (fs::path(s.folder) / "logs").string(),
              &s.keeper};
  s.machine = machine_size();
  s.limits = scale_limits(s.set, s.machine);
  say(stdout, "%s: servers start as they are needed: at most %d, %.2f of %.0f cores, %.0f MB\n",
      game.binary, s.limits.most, s.limits.cpu, s.machine.cores, s.limits.memory_mb);
  if (!keeper_open(s.keeper, error))  // before any socket of ours, which it would hold
    say(stdout, "the servers will outlive this program by a minute if it is killed: %s\n",
        error.c_str());
  // At the start a port that cannot be had is refused; later it is only said.
  if (!s.sync_games(error)) {
    keeper_close(s.keeper);
    return refuse(error);
  }
  main_detail::stop_signals();
  s.add_commands();
  s.typed = cn::commands_file_open(s.commands);
  if (main_detail::terminal_ours()) {
    s.terminal = &main_detail::terminal_lines();
    s.edit_on = s.terminal->raw;
    if (s.edit_on) {
      main_detail::g_edit = &s.edit;
      std::fputs(term_redraw(s.edit).c_str(), stdout);
    }
  }
  std::fflush(stdout);
  const int code = s.loop();
  main_detail::g_edit = nullptr;
  if (s.edit_on) std::fputs(term_hide().c_str(), stdout);
  keeper_close(s.keeper);
  return code;
}

}  // namespace ge::server
