// ge:summary The hub's own relays: started on a visitor's ask, kept by viewers, stopped when idle
// ge:keywords hub relays relay spawn idle stop pool pin
// ge:skill net
// ge:test tests/hub_relays_test.cpp
#include "hub/relays.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"
#include "hub/watch.hpp"
#include "net/tcp_socket.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"

namespace ge::hub {

namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

std::string key_of(const gn::Status& s, std::string_view key) {
  for (const auto& [k, v] : s.keys)
    if (k == key) return v;
  return {};
}

void set_failed(Relays& r, const gn::Address& server, std::string why) {
  for (auto& [a, w] : r.failed) {
    if (a == server) {
      w = std::move(why);
      return;
    }
  }
  r.failed.emplace_back(server, std::move(why));
  if (r.failed.size() > 64) r.failed.erase(r.failed.begin());
}

constexpr int kPairs = 32;  // pairs of ports looked at past the pool's own

// The first pair of ports from the config's first that neither a run nor another program has.
int free_port(const Relays& r) {
  for (int i = 0; i < std::max(r.config.most, 1) + kPairs; i++) {
    const int port = r.config.first_port + 2 * i;
    const bool used = std::any_of(r.runs.begin(), r.runs.end(),
                                  [&](const RelayRun& x) { return x.port == port; });
    if (!used && port + 1 <= 65535 && r.free(port)) return port;
  }
  return 0;
}

void stop_node(Relays& r, long pid) {
  r.stop(pid);
  ge::server::keeper_drop(r.keeper, pid);
}

}  // namespace

void relays_init(Relays& r, const RelayConfig& config, const HubSpec& spec) {
  r.config = config;
  if (!r.args) r.args = spec.relay_args;
  if (!r.free) {
    r.free = [](int port) {
      gn::UdpSocket node;
      gn::TcpListener web;
      gn::Address at;
      const bool open = gn::parse_address("0.0.0.0:" + std::to_string(port), at) &&
                        gn::udp_open(node, at, nullptr) &&
                        gn::parse_address("0.0.0.0:" + std::to_string(port + 1), at) &&
                        gn::tcp_listen(web, at, nullptr);
      gn::udp_close(node);
      gn::tcp_close_listener(web);
      return open;
    };
  }
  if (!r.spawn) {
    std::string why;
    if (!ge::server::keeper_open(r.keeper, why))
      r.said.push_back("a hub that is killed will leave its TV nodes running: " + why);
    r.spawn = [](const std::vector<std::string>& argv, const std::string& log, long& pid,
                 std::string& error) {
      return ge::server::spawn_detached(argv, "", log, pid, error);
    };
  }
  if (!r.alive) r.alive = [](long pid) { return ge::server::process_alive(pid); };
  if (!r.stop) {
    r.stop = [](long pid) {
      std::string ignored;
      ge::server::process_stop(pid, 2000, ignored);
    };
  }
}

bool relays_offered(const Relays& r, const HubNode& server) {
  return r.config.most > 0 && r.args && !server.relays.empty();
}

const RelayRun* relays_find(const Relays& r, const gn::Address& server) {
  for (const RelayRun& x : r.runs)
    if (x.server == server) return &x;
  return nullptr;
}

const RelayRun* relays_want(Relays& r, Poller& p, const HubNode& server, int64_t now_us,
                            std::string& error) {
  for (RelayRun& x : r.runs) {
    if (x.server == server.address) {
      x.wanted_us = now_us;
      return &x;
    }
  }
  if (!relays_offered(r, server)) {
    error = r.config.most <= 0 ? "this hub starts no relays (hub_relays is 0)"
                               : "the server names no relay broadcasting its match";
    return nullptr;
  }
  if (static_cast<int>(r.runs.size()) >= r.config.most) {
    r.stats.refused++;
    error = "this hub already carries " + std::to_string(r.runs.size()) +
            " broadcasts, as many as it may (hub_relays); try again when one ends";
    return nullptr;
  }
  const int port = free_port(r);
  if (port == 0) {
    r.stats.refused++;
    error = "every port from " + std::to_string(r.config.first_port) +
            " on is taken by another program (hub_relay_port)";
    return nullptr;
  }
  // `server` lives in the poller's list, which the pin below may move: copied first.
  const gn::Address at = server.address;
  RelayAsk ask;
  ask.server = at;
  ask.relay = server.relays.front();
  ask.port = port;
  ask.web_port = port + 1;
  ask.master = r.config.master;
  std::vector<std::string> argv = r.args(ask);
  if (argv.empty()) {
    error = "the game cannot carry this relay's broadcast";
    return nullptr;
  }
  argv.insert(argv.begin(), r.config.program);
  const std::string log = (fs::path(r.config.logs.empty() ? "." : r.config.logs) /
                           ("relay-" + std::to_string(port) + ".log"))
                              .string();
  long pid = 0;
  const std::string from = gn::to_string(ask.relay.at) + " stream " + ask.relay.id;
  if (!r.spawn(argv, log, pid, error)) {
    error = "the relay's TV node did not start: " + error;
    r.said.push_back("relay for " + gn::to_string(at) + " from " + from +
                     " did not start: " + error);
    set_failed(r, at, error);
    return nullptr;
  }
  ge::server::keeper_add(r.keeper, pid);
  RelayRun run;
  run.server = at;
  run.id = ask.relay.id;
  gn::parse_address("127.0.0.1:" + std::to_string(port), run.node);
  run.port = port;
  run.web_port = port + 1;
  run.pid = pid;
  run.started_us = now_us;
  run.wanted_us = now_us;
  if (!poller_pin(p, run.node, now_us)) {
    stop_node(r, pid);
    error = "the hub lists as many nodes as it may, so it cannot ask the relay's TV node";
    r.said.push_back("relay for " + gn::to_string(at) + " stopped at once: " + error);
    set_failed(r, at, error);
    return nullptr;
  }
  r.said.push_back("relay for " + gn::to_string(at) + " started: TV node on port " +
                   std::to_string(port) + " (pid " + std::to_string(pid) + ") carrying " + from +
                   ", log " + log);
  r.runs.push_back(run);
  r.stats.started++;
  std::erase_if(r.failed, [&](const auto& f) { return f.first == at; });
  return &r.runs.back();
}

void relays_update(Relays& r, Poller& p, int64_t now_us) {
  for (RelayRun& x : r.runs) {
    const HubNode* n = poller_find(p, x.node);
    if (n == nullptr || !n->have) continue;
    x.answered = true;
    if (std::atoi(key_of(n->status, "viewers").c_str()) > 0) x.wanted_us = now_us;
  }
  std::erase_if(r.runs, [&](const RelayRun& x) {
    std::string why;
    if (!r.alive(x.pid)) {
      r.stats.ended++;
      why = "the relay's TV node ended (its log is relay-" + std::to_string(x.port) +
            ".log beside the hub)";
    } else if (!x.answered && now_us - x.started_us > r.config.start_us) {
      r.stats.silent++;
      why = "the relay's TV node did not answer in time (its log is relay-" +
            std::to_string(x.port) + ".log beside the hub)";
    } else if (now_us - x.wanted_us > r.config.idle_us) {
      r.stats.stopped_idle++;
    } else {
      return false;
    }
    stop_node(r, x.pid);
    poller_unpin(p, x.node);
    r.said.push_back(
        "relay for " + gn::to_string(x.server) + " on port " + std::to_string(x.port) +
        " stopped: " +
        (why.empty() ? "no viewer for " + std::to_string(r.config.idle_us / 1000000) + " s" : why));
    if (!why.empty()) set_failed(r, x.server, why);
    return true;
  });
}

void relays_stop_all(Relays& r, Poller& p) {
  for (const RelayRun& x : r.runs) {
    stop_node(r, x.pid);
    poller_unpin(p, x.node);
    r.said.push_back("relay for " + gn::to_string(x.server) + " on port " + std::to_string(x.port) +
                     " stopped: the hub is ending");
  }
  r.runs.clear();
  ge::server::keeper_close(r.keeper);
}

bool relay_answer(Relays& r, Poller& p, const HubSpec& spec, std::string_view target,
                  int64_t now_us, Answer& out) {
  constexpr std::string_view kPrefix = "/relay/";
  std::string path = target_path(target);
  if (path.rfind(kPrefix, 0) != 0) return false;
  const std::string text = path.substr(kPrefix.size());
  gn::Address at;
  const HubNode* server = gn::parse_address(text, at) ? poller_find(p, at) : nullptr;
  std::string h = head(spec, "Watch", true) + nav(spec, "Servers") + "<main>";
  if (server == nullptr || !server->have) {
    h += "<h2>No such server</h2><p class=\"none\">The hub lists no server at <code>" +
         html_escape(text) + "</code>. Pick a match on the <a href=\"/\">Servers</a> page.</p>";
    out = html(404, h + "</main>" + foot(), 0);
    return true;
  }
  // The broadcast has reached the server's card: on to its Watch page.
  if (!server->status.streams.empty()) {
    const gn::StatusStream& st = server->status.streams.front();
    const std::string to = watch_path(st.node, st.stream);
    for (RelayRun& x : r.runs)
      if (x.server == server->address) x.wanted_us = now_us;
    out = html(
        200,
        "<!doctype html><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"0;url=" +
            to + "\"><title>Watch</title><p><a href=\"" + to + "\">Watch the match</a></p>",
        0);
    return true;
  }
  h += "<h2>" + html_escape(server->status.name) + "</h2>";
  // A relay that failed is not started again on the page's own refresh, only when asked again.
  if (relays_find(r, server->address) == nullptr && query_param(target, "again") != "1") {
    for (const auto& [a, why] : r.failed) {
      if (a != server->address) continue;
      h += "<p class=\"none\">The broadcast could not be carried: " + html_escape(why) +
           ".</p><p class=\"act\"><a class=\"btn\" href=\"/relay/" + html_escape(gn::to_string(a)) +
           "?again=1\">Try again</a></p>";
      out = html(503, h + "</main>" + foot(), 0);
      return true;
    }
  }
  std::string error;
  const RelayRun* run = relays_want(r, p, *server, now_us, error);
  server = poller_find(p, at);  // the pin may have moved the poller's list
  if (run == nullptr || server == nullptr) {
    h += "<p class=\"none\">This match cannot be watched here: " + html_escape(error) + ".</p>";
    out = html(503, h + "</main>" + foot(), 0);
    return true;
  }
  const net::ServerRelay* relay = nullptr;
  for (const net::ServerRelay& x : server->relays)
    if (x.id == run->id) relay = &x;
  h += "<p class=\"sum\">Starting the broadcast";
  if (relay != nullptr) {
    h += " from <b>" + html_escape(relay->title.empty() ? gn::to_string(relay->at) : relay->title) +
         "</b> <code>" + html_escape(gn::to_string(relay->at)) + "</code>";
  }
  h += ". The match opens here by itself as soon as its first moments arrive.</p>";
  out = html(200, h + "</main>" + foot(), 0);
  return true;
}

}  // namespace ge::hub
