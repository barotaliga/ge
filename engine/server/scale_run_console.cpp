// `--scale`'s console and its state file.
//
// voice: agent (an operator's program: its lines are for whoever hosts; docs/architecture.md
// § Player text).
//
// ge:summary --scale's console: status, tell, drain, quit; scaling-state.json written
// ge:keywords server scaling status tell drain state-file scaling-state
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#include <cstdlib>
#include <tuple>

#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "server/process.hpp"
#include "server/scale_run.hpp"
#include "server/scale_run_internal.hpp"

namespace ge::server::scale_detail {

void Scaler::tell(const std::string& whom, const std::string& line) {
  const size_t hash = whom.find('#');
  const std::string id = whom.substr(0, hash);
  const int slot = hash == std::string::npos ? 0 : std::atoi(whom.c_str() + hash + 1);
  int told = 0;
  for (auto& g : games) {
    if (id != "all" && g->set.id != id) continue;
    for (const Child& c : g->children)
      if ((slot == 0 || c.s.slot == slot) && front_line(g->front(c.s.slot), line, now_us())) told++;
  }
  if (told == 0)
    con.print("No server is called " + whom + "; status lists them.");
  else
    con.print("Sent to " + std::to_string(told) + (told == 1 ? " server" : " servers") +
              "; the answer is in its log.");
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
  if (const std::string open = router_ports_text(router, true); !open.empty())
    out += "\nopen on the router: " + open;
  if (const std::string shut = router_ports_text(router, false); !shut.empty())
    out += "\nnot open on the router: " + shut;
  for (const auto& g : games) {
    out += "\n" + g->set.id + " (" + g->set.title + "), port " + g->set.ports + ":";
    if (g->children.empty())
      out += g->sleeps() && g->front(1).sleep.learned
                 ? " asleep, a server starts when somebody joins"
                 : " no server";
    if (const size_t n = g->waiting(); n > 0) out += " " + std::to_string(n) + " waiting to join";
    for (const Child& c : g->children) {
      out +=
          "\n  #" + std::to_string(c.s.slot) + "  port " + std::to_string(g->port(c.s.slot)) + ", ";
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
      if (c.tv.pid != 0)
        out += ", its TV on " + std::to_string(scale_range_port(g->set.tv_ports, c.s.slot));
      if (!c.tv.trouble.empty()) out += "\n      TV: " + c.tv.trouble;
    }
    for (const auto& [b, port, what] : {std::tuple{&g->forward, g->set.forward_port, "forwarder"},
                                        std::tuple{&g->proxy, g->set.proxy_port, "proxy"}}) {
      if (b->pid != 0) out += "\n  " + std::string(what) + " on port " + std::to_string(port);
      if (!b->trouble.empty()) out += "\n  " + std::string(what) + ": " + b->trouble;
    }
    if (g->empty != 0) out += "\n  a new game: port " + std::to_string(g->port(g->empty));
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
           {"port", json_num(g->port(c.s.slot))},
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
                  {"ports", json_str(g->set.ports)},
                  {"open", json_num(g->empty)},
                  {"asleep", json_bool(g->sleeps() && g->children.empty())},
                  {"waiting", json_num(static_cast<long long>(g->waiting()))},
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
                {"router_open", json_str(router_ports_text(router, true))},
                {"router_not_open", json_str(router_ports_text(router, false))},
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

}  // namespace ge::server::scale_detail
