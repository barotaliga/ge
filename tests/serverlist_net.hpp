// A master and its servers on the simulated network, for the server browser's tests: each host says
// what a test writes for it, counts what it is asked, and time is the test's own.
//
// ge:summary A simulated master and its servers for the server browser's tests
// ge:keywords test server-browser simulated-master sim-servers harness unix-clock
// ge:skill net testing
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "serverlist/server_browser.hpp"

namespace browser_net {

using namespace ge;
using serverlist::BrowserGame;
using serverlist::BrowserInput;
using serverlist::ServerBrowser;

inline size_t put(uint8_t* out, size_t cap, char c) {
  if (cap < 1) return 0;
  out[0] = static_cast<uint8_t>(c);
  return 1;
}
inline size_t ask(uint8_t* out, size_t cap) { return put(out, cap, '?'); }
inline size_t ask_master(uint8_t* out, size_t cap) { return put(out, cap, 'm'); }

// "!name|map|players", then "|a,b": who is on, "*" before a bot
inline bool hear(const uint8_t* data, size_t size, net::ServerInfo& out) {
  const std::string text(reinterpret_cast<const char*>(data), size);
  if (text.empty() || text[0] != '!') return false;
  std::vector<std::string> part(1);
  for (const char c : text.substr(1)) c == '|' ? part.emplace_back() : part.back() += c;
  if (part.size() < 3) return false;
  out = {};
  out.name = part[0];
  out.map = part[1];
  out.mode = out.map == "dm3" ? "duel" : "ffa";
  out.players = std::atoi(part[2].c_str());
  out.max_players = 8;
  out.keys = {{"timelimit", "20"}};
  if (part.size() < 4) return true;
  part[3] += ',';
  for (size_t at = 0, end = 0; (end = part[3].find(',', at)) != std::string::npos; at = end + 1) {
    net::ServerPlayer p;
    p.name = part[3].substr(at, end - at);
    p.bot = p.name.starts_with('*');
    out.roster.push_back(std::move(p));
  }
  return true;
}
// "M" and a byte a node.
inline bool hear_master(const uint8_t* data, size_t size, std::vector<net::Address>& out) {
  if (size < 1 || data[0] != 'M') return false;
  for (size_t i = 1; i < size; i++) out.push_back(net::sim_address(data[i], 27500));
  return true;
}

// A master and its servers; `asked` counts what reached each.
struct Net {
  struct Host {
    net::Transport t;
    std::string says;  // "": silent
    int asked = 0;
  };
  net::SimNetwork sim = net::make_sim_network(3, net::LinkConditions{});
  net::Transport mine, master;
  std::vector<std::unique_ptr<Host>> hosts;
  int master_asked = 0;
  int64_t start_s = 1000000;
  std::vector<int> order;  // hosts by when they were first asked

  Net() {
    net::open_sim_transport(mine, sim, net::sim_address(1, 27001));
    net::open_sim_transport(master, sim, net::sim_address(2, 27000));
  }
  ~Net() {
    net::close_transport(mine);
    net::close_transport(master);
    for (auto& h : hosts) net::close_transport(h->t);
  }
  Host& host(std::string says) {
    hosts.push_back(std::make_unique<Host>());
    Host& h = *hosts.back();
    h.says = std::move(says);
    net::open_sim_transport(h.t, sim,
                            net::sim_address(static_cast<uint32_t>(9 + hosts.size()), 27500));
    return h;
  }
  BrowserGame game(const ServerBrowser& page) {
    BrowserGame g;
    g.query.status = ask;
    g.query.read_status = hear;
    g.query.master = ask_master;
    g.query.read_master = hear_master;
    g.list_net = &mine;
    g.lan_first = 1;  // no broadcast
    g.lan_last = 0;
    g.masters = {net::to_string(net::sim_address(2, 27000))};
    g.unix_now = [this, &page] { return start_s + page.clock_us() / 1000000; };
    return g;
  }
  void run(ServerBrowser& page, double seconds, double step = 0.01) {
    uint8_t buf[512];
    net::Address from;
    for (int n = static_cast<int>(std::lround(seconds / step)); n > 0; n--) {
      page.frame(step);
      const int64_t now = page.clock_us();
      net::sim_advance(sim, now);
      while (net::transport_receive(master, buf, sizeof buf, from, now) >= 0) {
        master_asked++;
        std::vector<uint8_t> all{'M'};
        for (size_t i = 0; i < hosts.size(); i++) all.push_back(static_cast<uint8_t>(10 + i));
        net::transport_send(master, from, all.data(), all.size(), now);
      }
      for (size_t i = 0; i < hosts.size(); i++) {
        Host& h = *hosts[i];
        while (net::transport_receive(h.t, buf, sizeof buf, from, now) >= 0) {
          if (h.asked++ == 0) order.push_back(static_cast<int>(i));
          if (h.says.empty()) continue;
          const std::string r = "!" + h.says;
          net::transport_send(h.t, from, reinterpret_cast<const uint8_t*>(r.data()), r.size(), now);
        }
      }
    }
  }
  int asked() const {
    int all = 0;
    for (const auto& h : hosts) all += h->asked;
    return all;
  }
  void forget_asked() {
    for (auto& h : hosts) h->asked = 0;
    master_asked = 0;
    order.clear();
  }
};

inline std::vector<std::string> names(const ServerBrowser& page) {
  std::vector<std::string> out;
  for (const int i : page.rows())
    out.push_back(page.list().entries[static_cast<size_t>(i)].info.name);
  std::sort(out.begin(), out.end());
  return out;
}
using Names = std::vector<std::string>;

struct TempFolder {
  std::filesystem::path at =
      std::filesystem::temp_directory_path() / ("ge_known_" + std::to_string(std::rand()));
  ~TempFolder() {
    std::error_code none;
    std::filesystem::remove_all(at, none);
  }
};

inline BrowserInput pressed(bool BrowserInput::*key) {
  BrowserInput in;
  in.*key = true;
  return in;
}

}  // namespace browser_net
