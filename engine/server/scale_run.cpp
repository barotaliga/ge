// `--scale`, defined: the ports, the plan acted on, the loop; its processes are in
// scale_run_children.cpp, its console in scale_run_console.cpp.
//
// voice: agent (an operator's program: its lines are for whoever hosts; docs/architecture.md
// § Player text).
//
// ge:summary The --scale process defined: ports opened, the plan acted on, settings re-read, loop
// ge:keywords server scaling supervisor children spawn measure plan status state-file drain
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#include "server/scale_run.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/replace_file.hpp"
#include "net/address.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"
#include "server/scale_run_internal.hpp"

namespace ge::server {

namespace scale_detail {

Seen look(const std::string& path) {
  Seen s;
  std::error_code ec;
  s.size = fs::file_size(path, ec);
  if (ec) return Seen{};
  s.time = fs::last_write_time(path, ec);
  s.there = !ec;
  return s;
}

bool Scaler::open_port(Game& g, int slot, std::string& error) {
  net::Address at, near;
  net::parse_address("127.0.0.1:0", near);
  const std::string port = std::to_string(g.port(slot));
  if (!net::parse_address((set.ip.empty() ? "0.0.0.0" : set.ip) + ":" + port, at)) {
    error = "scale_ip '" + set.ip + "' is not an address";
    return false;
  }
  auto f = std::make_unique<Front>();
  std::string why;
  if (!net::open_udp_transport(f->port, at, &why) ||
      !net::open_udp_transport(f->back, near, &why)) {
    net::close_transport(f->port);
    error = g.set.id + ": cannot open port " + port + ": " + why +
            ". Is a server running on it already? Stop that one, or give " + g.set.id +
            " another scale_port";
    return false;
  }
  front_begin(*f, slot, net::os_entropy(), net::os_entropy());
  f->sleep.talk = g.set.talk;
  f->sleep.status_protocol = game.protocol;
  f->shown = false;
  g.fronts.push_back(std::move(f));
  return true;
}

static void close_ports(Game& g) {
  for (auto& f : g.fronts) {
    front_farewell(*f, now_us());
    net::close_transport(f->port);
    net::close_transport(f->back);
  }
}

bool Scaler::open_game(const ScaleGameSettings& s, std::string& error) {
  auto g = std::make_unique<Game>();
  g->set = s;
  for (int slot = 1; slot <= s.count; slot++)
    if (!open_port(*g, slot, error)) {
      close_ports(*g);
      return false;
    }
  say(stdout, "%s (%s): port %s\n", s.id.c_str(), s.title.c_str(), s.ports.c_str());
  games.push_back(std::move(g));
  return true;
}

// The games brought to the settings: new ones opened, those no longer named left to empty. A game
// whose ports changed leaves and comes back on the new ones; one that only got more has them at
// once.
bool Scaler::sync_games(std::string& error) {
  std::vector<const ScaleGameSettings*> served;
  if (!scale_served(set, served, error)) return false;
  bool ok = true;
  for (auto& g : games) {
    const auto it = std::find_if(served.begin(), served.end(), [&](const ScaleGameSettings* s) {
      return s->id == g->set.id && s->port == g->set.port && s->count >= g->set.count;
    });
    const bool leaves = it == served.end();
    if (leaves && !g->leaving)
      say(stdout, "%s: its servers on port %s end as they empty\n", g->set.id.c_str(),
          g->set.ports.c_str());
    g->leaving = leaves;
    if (leaves) continue;
    g->set = **it;
    std::string why;
    for (int slot = static_cast<int>(g->fronts.size()) + 1; slot <= g->set.count; slot++)
      if (!open_port(*g, slot, why)) {
        ok = false;
        error = why;
        g->set.count = slot - 1;  // what it has
        break;
      }
  }
  for (const ScaleGameSettings* s : served) {
    // One still leaving its old ports comes back once those are closed.
    if (std::any_of(games.begin(), games.end(), [&](const auto& g) {
          return g->set.id == s->id ||
                 (s->port < g->set.port + g->set.count && g->set.port < s->port + s->count);
        }))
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
  for (auto& g : games)  // its name or its map may be another
    for (auto& f : g->fronts) sleep_forget(f->sleep);
  if (!sync_games(error)) say(stdout, "%s\n", error.c_str());
  say(stdout, "scaling.cfg read again: %s\n", used().c_str());
}

// Why nobody can be let in now, as a player reads it; "": a server starts for him.
static std::string refusal(const Game& g, const std::string& refused, bool drain, int64_t at) {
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

// The first port whose answers are not known, 0 none. Ports of one game answer alike but for their
// number, so one server is asked for them all; a port with a file of its own (`27501.cfg`) may
// have another name and map, and is asked itself.
int Scaler::learn(Game& g) const {
  const auto own = [&](const Front& f) {
    std::error_code ec;
    return fs::exists(fs::path(folder) / (std::to_string(g.port(f.slot)) + ".cfg"), ec);
  };
  const Front* lender = nullptr;
  for (const auto& f : g.fronts)
    if (lender == nullptr && f->sleep.rounds > 0 && !own(*f)) lender = f.get();
  int first = 0;
  for (auto& f : g.fronts) {
    if (f->sleep.learned) continue;
    if (lender != nullptr && !own(*f))
      sleep_borrow(f->sleep, f->slot, lender->sleep, lender->slot);
    else if (first == 0)
      first = f->slot;
  }
  return first;
}

// Which of its ports are on show, and what one with no server says to a player.
void Scaler::show(Game& g, int empty, const std::string& refused, int64_t at) {
  g.empty = empty;
  const std::string no = refusal(g, refused, drain, at);
  for (auto& f : g.fronts) {
    const Child* c = g.child(f->slot);
    f->ending = c != nullptr && c->s.closing;
    f->sleep.refusal = c != nullptr ? "" : no;
    front_show(*f, f->slot == empty || (c != nullptr && scale_in_use(c->s)), at);
  }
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
      v.ports = g->set.count;
      v.learn = learn(*g);
      for (const auto& f : g->fronts)
        if (sleep_wanted(f->sleep)) v.wanted.push_back(f->slot);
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
      show(*who[i], p.empty[i], p.refused[i], at);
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
              name(g, a.slot).c_str());
        else
          say(stdout, "%s is empty and ends\n", name(g, a.slot).c_str());
      }
    }
  }
  for (auto& g : games)
    for (auto& f : g->fronts) {
      const Child* c = g->child(f->slot);
      const bool quiet = c != nullptr && c->s.people + c->viewers == 0 &&
                         (!f->sleep.learned || at - c->ready_us > kLearnUs);
      front_sleep(*f, quiet, at);
    }
  // A game that has left and is empty gives its ports back; one waiting for them comes back.
  const size_t had = games.size();
  std::erase_if(games, [](const std::unique_ptr<Game>& g) {
    if (!g->leaving || !g->children.empty() || g->forward.pid != 0 || g->proxy.pid != 0)
      return false;
    close_ports(*g);
    return true;
  });
  if (games.size() != had) {
    std::string error;
    if (!sync_games(error)) say(stdout, "%s\n", error.c_str());
  }
}

// The ports asked of the router, while it is wanted; taken down as soon as everything ends.
void Scaler::run_router(int64_t at) {
  std::vector<RouterPort> wanted;
  if (set.open_ports != 0 && !ending)
    for (const ScalePort& p : scale_ports(set)) wanted.push_back({p.port, p.tcp});
  router_ports(router, wanted, set.gateway, at);
  for (const std::string& line : router.said) say(stdout, "%s\n", line.c_str());
  router.said.clear();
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

int Scaler::loop() {
  int64_t next_tick = 0, next_measure = 0, next_state = 0, next_alive = 0;
  std::vector<const net::UdpSocket*> wait;
  std::vector<uint8_t> ready;
  for (;;) {
    wait.clear();
    for (const auto& g : games)
      for (const auto& f : g->fronts) {
        wait.push_back(&f->port.udp);
        wait.push_back(&f->back.udp);
        if (f->door != nullptr) wait.push_back(&f->door->udp);
      }
    const int64_t before = now_us();
    const int64_t left = std::clamp<int64_t>(next_tick - before, 0,
                                             router_ports_busy(router) ? kSecond / 100 : kSecond);
    net::udp_wait(wait, static_cast<int>((left + 999) / 1000), &ready);
    const int64_t at = now_us();
    size_t k = 0;
    for (auto& g : games)
      for (auto& f : g->fronts) {  // only those something came to: there are many, most asleep
        const size_t sockets = f->door != nullptr ? 3 : 2;
        const bool any = std::any_of(ready.begin() + static_cast<std::ptrdiff_t>(k),
                                     ready.begin() + static_cast<std::ptrdiff_t>(k + sockets),
                                     [](uint8_t r) { return r != 0; });
        k += sockets;
        if (!any) continue;
        front_step(*f, at);
        if (f->news) next_tick = at;  // somebody waits, or a server is up: no time is lost
        f->news = false;
      }
    if (router_ports_busy(router)) run_router(at);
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
    run_router(at);
    if (ending || drain) {
      const bool beside_left = std::any_of(games.begin(), games.end(), [](const auto& g) {
        return g->forward.pid != 0 || g->proxy.pid != 0;
      });
      if (!beside_left && running() == 0 && !ending && (hub.pid != 0 || demo_tv.pid != 0))
        end("drained");
      const bool let_go = router_ports_done(router) || at - ending_us > kRouterUs;
      if (running() == 0 && !beside_left && hub.pid == 0 && demo_tv.pid == 0 && let_go) {
        net::close_transport(router.own);
        for (auto& g : games) close_ports(*g);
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
        for (const Child& c : g->children) front_line(g->front(c.s.slot), "", at);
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

}  // namespace scale_detail

using namespace scale_detail;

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
                           ? ": each game's ports are the scale_port in its scope in scaling.cfg"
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
        "%s was written: every game on its own ports, the limits worked out from this "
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
