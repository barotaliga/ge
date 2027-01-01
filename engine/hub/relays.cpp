// ge:summary The hub's own relays: started on a visitor's ask, kept by viewers, stopped when idle
// ge:keywords hub relays relay spawn idle stop pool pin
// ge:skill net
// ge:test tests/hub_relays_test.cpp
#include "hub/relays.hpp"
#include "hub/board.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"
#include "hub/spec.hpp"
#include "hub/stills.hpp"
#include "hub/waiting.hpp"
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

constexpr int64_t kLogEveryUs = 250'000;          // a node's log looked at this often
constexpr uint64_t kLogBite = uint64_t{1} << 16;  // ... and this much of it read at once
constexpr size_t kLogLine = 300;                  // a line longer than this is cut

// What the node of `x` has written since, said with the server's address before it.
void say_log(Relays& r, RelayRun& x, bool ended) {
  for (const std::string& line : log_lines(x.log, ended))
    r.said.push_back("relay for " + gn::to_string(x.server) + ": " + line);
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

// A full pool's room for one more: the run unwatched for the longest time stopped, when that is
// long enough (viewers renew `wanted_us` every turn).
bool give_up_one(Relays& r, Poller& p, int64_t now_us) {
  const auto it = std::min_element(
      r.runs.begin(), r.runs.end(),
      [](const RelayRun& a, const RelayRun& b) { return a.wanted_us < b.wanted_us; });
  if (it == r.runs.end() || now_us - it->wanted_us < r.config.yield_us) return false;
  stop_node(r, it->pid);
  poller_unpin(p, it->node);
  r.said.push_back("relay for " + gn::to_string(it->server) + " on port " +
                   std::to_string(it->port) + " stopped: nobody watched it, and another was asked");
  r.stats.stopped_idle++;
  r.runs.erase(it);
  return true;
}

}  // namespace

LogTail log_tail(std::string path) {
  LogTail t;
  std::error_code ec;
  const auto size = fs::file_size(path, ec);
  t.at = ec ? 0 : static_cast<uint64_t>(size);
  t.path = std::move(path);
  return t;
}

std::vector<std::string> log_lines(LogTail& t, bool ended) {
  std::vector<std::string> out;
  std::error_code ec;
  const auto size = fs::file_size(t.path, ec);
  if (!ec && size < t.at) t.at = 0;  // begun again
  std::string text;
  if (!ec && size > t.at) {
    std::ifstream f(t.path, std::ios::binary);
    if (size - t.at > kLogBite && ended) t.at = size - kLogBite;  // the end matters most
    f.seekg(static_cast<std::streamoff>(t.at));
    text.resize(static_cast<size_t>(std::min<uint64_t>(size - t.at, kLogBite)));
    f.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(std::max<std::streamsize>(f.gcount(), 0)));
    t.at += text.size();
  }
  if (ended && (!text.empty() || !t.part.empty())) text += '\n';
  for (const char c : text) {
    if (c != '\n') {
      const bool shown = static_cast<unsigned char>(c) >= ' ' && c != '\x7f';
      if (shown && t.part.size() < kLogLine) t.part += c;  // no terminal's own codes passed on
      continue;
    }
    if (!t.part.empty() && t.part != t.last) {
      t.last = t.part;
      out.push_back(t.part);
    }
    t.part.clear();
  }
  return out;
}

void relays_init(Relays& r, const RelayConfig& config, const HubSpec& spec) {
  r.config = config;
  if (!r.args) r.args = spec.relay_args;
  if (!r.watch) r.watch = spec.watch_server;
  if (!r.game_of) r.game_of = spec.game_of;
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
  if (!r.alive) r.alive = [](long pid, int& code) { return ge::server::process_alive(pid, &code); };
  if (!r.stop) {
    r.stop = [](long pid) {
      std::string ignored;
      ge::server::process_stop(pid, 2000, ignored);
    };
  }
}

bool relays_offered(const Relays& r, const HubNode& server) {
  return r.config.most > 0 && r.args &&
         (!server.relays.empty() || (r.watch && r.watch(server.status)));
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
    error = r.config.most <= 0 || !r.args
                ? "this hub carries no matches of its own"
                : "the server names no broadcast of its match, and the hub cannot watch it itself";
    return nullptr;
  }
  // `server` lives in the poller's list, which a pin or its end may move: copied first.
  const gn::Address at = server.address;
  RelayAsk ask;
  ask.server = at;
  ask.direct = server.relays.empty();
  if (r.game_of) ask.game = r.game_of(server.status);
  if (!ask.direct) ask.relay = server.relays.front();
  if (static_cast<int>(r.runs.size()) >= r.config.most && !give_up_one(r, p, now_us)) {
    r.stats.refused++;
    error = "this hub already carries " + std::to_string(r.runs.size()) +
            " matches, as many as it may; try again when one ends";
    return nullptr;
  }
  const int port = free_port(r);
  if (port == 0) {
    r.stats.refused++;
    error = "every port from " + std::to_string(r.config.first_port) +
            " on is taken by another program";
    return nullptr;
  }
  ask.port = port;
  ask.web_port = port + 1;
  ask.master = r.config.master;
  std::vector<std::string> argv = r.args(ask);
  if (argv.empty()) {
    error = ask.direct ? "the hub cannot watch this kind of server itself"
                       : "the hub cannot read this kind of broadcast";
    return nullptr;
  }
  argv.insert(argv.begin(), r.config.program);
  if (!r.config.bind.empty()) argv.push_back("--bind=" + r.config.bind);
  const std::string log = (fs::path(r.config.logs.empty() ? "." : r.config.logs) /
                           ("relay-" + std::to_string(port) + ".log"))
                              .string();
  LogTail tail = log_tail(log);
  long pid = 0;
  const std::string from = ask.direct ? std::string("the server itself")
                                      : gn::relay_place(ask.relay) + " stream " + ask.relay.id;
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
  run.log = std::move(tail);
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
    if (now_us >= x.log.next_us) {
      say_log(r, x, false);
      x.log.next_us = now_us + kLogEveryUs;
    }
    const HubNode* n = poller_find(p, x.node);
    if (n == nullptr || !n->have) continue;
    x.answered = true;
    if (std::atoi(key_of(n->status, "viewers").c_str()) > 0) x.wanted_us = now_us;
  }
  std::erase_if(r.runs, [&](RelayRun& x) {
    std::string why, how;
    int code = -1;
    if (!r.alive(x.pid, code)) {
      r.stats.ended++;
      why = "the broadcast broke off";
      say_log(r, x, true);
      how = "its TV node ended" + (code >= 0 ? " with code " + std::to_string(code) : "") +
            (x.log.last.empty() ? "" : ", its last words: " + x.log.last) + "; ";
    } else if (!x.answered && now_us - x.started_us > r.config.start_us) {
      r.stats.silent++;
      why = "the broadcast did not answer in time";
    } else if (now_us - x.wanted_us > r.config.idle_us) {
      r.stats.stopped_idle++;
    } else {
      return false;
    }
    stop_node(r, x.pid);
    poller_unpin(p, x.node);
    r.said.push_back("relay for " + gn::to_string(x.server) + " on port " + std::to_string(x.port) +
                     " stopped: " +
                     (why.empty()
                          ? "no viewer for " + std::to_string(r.config.idle_us / 1000000) + " s"
                          : why + " (" + how + "the TV node's log is relay-" +
                                std::to_string(x.port) + ".log)"));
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
                  int64_t now_us, Answer& out, const Stills* stills) {
  constexpr std::string_view kPrefix = "/relay/";
  constexpr int kAskEveryS = 1;
  const std::string path = target_path(target);
  if (path.rfind(kPrefix, 0) != 0) return false;
  const std::string text = path.substr(kPrefix.size());
  gn::Address at;
  const HubNode* server = gn::parse_address(text, at) ? poller_find(p, at) : nullptr;
  if (server == nullptr || !server->have) {
    out = html(
        404,
        head(spec, "Watch", false) + nav(spec, "Servers") +
            "<main><h2>No such server</h2><p class=\"none\">The hub lists no server at <code>" +
            html_escape(text) +
            "</code>. Pick a match on the <a href=\"/\">Servers</a> page.</p></main>" + foot(),
        0);
    return true;
  }
  // The broadcast has reached the server's card: on to its Watch page (`data-go`: the waiting
  // page's script goes there at once).
  if (!server->status.streams.empty()) {
    const gn::StatusStream& st = server->status.streams.front();
    const std::string to = watch_path(st.node, st.stream);
    for (RelayRun& x : r.runs)
      if (x.server == at) x.wanted_us = now_us;
    out =
        html(200,
             "<!doctype html><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" "
             "content=\"0;url=" +
                 to + "\"><title>Watch</title><body style=\"background:#111\"><a data-go href=\"" +
                 to + "\">Watch the match</a>",
             0);
    return true;
  }
  // A relay that failed is not started again on the page's own refresh, only when asked again.
  std::string why;
  bool failed = false;
  if (relays_find(r, at) == nullptr && query_param(target, "again") != "1") {
    for (const auto& [a, reason] : r.failed) {
      if (a != at) continue;
      why = "The match could not be shown: " + html_escape(reason) + ".";
      failed = true;
    }
  }
  std::string starting;
  if (!failed) {
    std::string error;
    const RelayRun* run = relays_want(r, p, *server, now_us, error);
    server = poller_find(p, at);  // the pin may have moved the poller's list
    if (server == nullptr) error = "the server has gone";
    if (run == nullptr || server == nullptr) {
      why = "This match cannot be watched here: " + html_escape(error) + ".";
    } else {
      starting = run->id.empty() ? "Joining the server to watch" : "Starting the broadcast";
      for (const net::ServerRelay& x : server->relays) {
        if (run->id.empty() || x.id != run->id) continue;
        starting += " from " + html_escape(x.title.empty() ? gn::relay_place(x) : x.title);
        break;
      }
      starting += "...";
    }
  }
  static const gn::Status kGone;
  const gn::Status& s = server ? server->status : kGone;
  const std::string game = skin_game(spec, stills, s);
  const GameSkin* skin = stills ? stills->skin(game) : nullptr;
  const LoadingLook scene{s.map, game, stills, &s};
  const std::string title = s.name.empty() ? text : s.name;
  const std::string top = head(spec, said_name(skin, title), false);
  std::string h = top + nav(spec, "") + "<main class=\"watch\"><div class=\"head\"><h2>" +
                  letters_html(skin, title) + "</h2><p class=\"meta\"><b>" +
                  html_escape(s.mode.empty() ? "-" : s.mode) + "</b> · " + html_escape(s.map) +
                  "</p></div><section class=\"stage\">";
  if (starting.empty()) {
    h += loading_stop(spec, scene, why,
                      failed ? "<a class=\"btn watch\" href=\"/relay/" +
                                   html_escape(gn::to_string(at)) + "?again=1\">Try again</a>"
                             : std::string());
  } else {
    h += loading_wait(spec, scene, {starting, 0, 0});
  }
  h += "<p class=\"act\">" +
       ways_in(spec, s, gn::to_string(at), poller_page_forward(p, at) != nullptr) +
       "</p></section><aside>" + side_scores(spec, s, game, skin) + "</aside></main>" + foot(true);
  out = starting.empty() ? html(503, std::move(h), 0)
                         : loading_page(spec, title, top, std::move(h), kAskEveryS);
  if (skin != nullptr) wear_page(out.body, game);
  return true;
}

}  // namespace ge::hub
