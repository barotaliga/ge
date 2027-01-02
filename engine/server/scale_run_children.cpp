// `--scale`'s processes: each server started and heard, what stands beside them, what all of them
// use.
//
// voice: agent (an operator's program: its lines are for whoever hosts; docs/architecture.md
// § Player text).
//
// ge:summary --scale's children: a server's start, reports and end, the TVs and the hub, measuring
// ge:keywords server scaling supervisor children spawn reap measure hub tv
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#include <cstdlib>
#include <tuple>
#include <utility>

#include "net/address.hpp"
#include "net/front_link.hpp"
#include "server/process.hpp"
#include "server/scale_run_internal.hpp"

namespace ge::server::scale_detail {

namespace {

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

}  // namespace

void Scaler::start(Game& g, int slot) {
  Child c;
  c.s.slot = slot;
  c.started_us = now_us();
  c.woken = sleep_wanted(g.front(slot).sleep);
  c.log = (fs::path(folder) / "logs" / (g.set.id + "-" + std::to_string(slot) + ".log")).string();
  std::error_code ec;
  if (fs::exists(c.log, ec)) fs::rename(c.log, c.log + ".old", ec);  // one before it is kept
  std::vector<std::string> argv{program};
  argv.insert(argv.end(), args.begin(), args.end());
  argv.push_back("--port=" + std::to_string(g.port(slot)));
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
  if (g.set.stream != nullptr && g.set.stream_on != 0)
    for (std::string& w : beside_words(g.set.stream, {{"port", std::to_string(g.port(slot))}}))
      argv.push_back(std::move(w));
  net::FrontPlace place;
  place.front = g.front(slot).back.local;
  place.key = g.front(slot).key;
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
    const Front& f = g.front(c.s.slot);
    if (!front_up(f)) continue;
    if (!c.s.ready) {
      c.s.ready = true;
      c.ready_us = at;
      g.fails = 0;
      g.trouble.clear();
      say(stdout, "%s is up after %.1f s, on %s\n", name(g, c.s.slot).c_str(),
          static_cast<double>(at - c.started_us) / 1e6, f.report.map.c_str());
    }
    // Its own TV takes a spectator's place by the door, or is the one that watches its feed.
    c.viewers = front_door_seated(f, at);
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
    // A join on its way in, or waiting for this one, is not nobody.
    if (c.s.empty_us != 0) c.s.empty_us = std::max(c.s.empty_us, f.knock_us);
    c.played = c.played || c.s.people > 0;
    c.s.coming = c.woken && !c.played;
    // Started to be asked: until it was asked twice, the second time when it had settled.
    c.s.brief =
        g.sleeps() && f.sleep.rounds > 1 && !c.woken && !c.played && at - f.knock_us > kLearnUs;
  }
}

void Scaler::reap(Game& g, int64_t at) {
  for (size_t i = 0; i < g.children.size();) {
    Child& c = g.children[i];
    if (c.s.closing) {
      if (at - c.asked_us >= kSecond) {  // said again, should the word have been lost
        c.asked_us = at;
        front_line(g.front(c.s.slot), "quit", at);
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
    front_drop(g.front(c.s.slot));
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
          g.set.tv_feed != nullptr ? c.feed : front_door(g.front(c.s.slot), near).port;
      const int web = scale_range_port(g.set.tv_web_ports, c.s.slot);
      if (at_port != 0) {
        words =
            beside_words(g.set.tv, {{"server", address(at_port)},
                                    {"public", address(static_cast<uint16_t>(g.port(c.s.slot)))},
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
      ask(g->set.ports);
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

}  // namespace ge::server::scale_detail
