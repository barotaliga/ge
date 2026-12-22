// The joined window's console words about its connection (q3_remote_words.hpp).
//
// ge:summary Quake III Arena's console words: the lines of configstrings, clientinfo, packs, sweeps
// ge:keywords q3 remote console words configstrings clientinfo fs_referencedlist lines
// ge:keywords localservers globalservers ping server-sweep
// ge:skill net shooter
#include "shooters_edge/q3/net/q3_remote_words.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iterator>
#include <string_view>

#include "net/udp_socket.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_list.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"

namespace shooters_edge::net {
namespace {

namespace gn = ge::net;

const char* const kNowhere = "Not connected to a Quake III Arena server.";

const Q3ClientEnd* joined(const Remote& r) {
  const Q3Join* join = q3_remote(r).join.get();
  return join != nullptr && join->end.stage != Q3ClientStage::idle ? &join->end : nullptr;
}

// `\key\value\key\value` a pair a line, the keys in a column.
void pairs(std::vector<std::string>& lines, std::string_view info) {
  size_t at = info.starts_with('\\') ? 1 : 0;
  while (at < info.size()) {
    const size_t mid = std::min(info.find('\\', at), info.size());
    const size_t stop = mid < info.size() ? std::min(info.find('\\', mid + 1), info.size()) : mid;
    std::string key(info.substr(at, mid - at));
    key.resize(std::max<size_t>(key.size(), 20), ' ');
    lines.push_back("  " + key + " " +
                    std::string(mid < info.size() ? info.substr(mid + 1, stop - mid - 1) : ""));
    at = stop + 1;
  }
}

void print(ge::console::Console& c, const std::vector<std::string>& lines) {
  for (const std::string& line : lines) c.print(line);
}

}  // namespace

std::vector<std::string> q3_remote_strings(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr || end->stage < Q3ClientStage::primed) return {kNowhere};
  std::vector<std::string> lines;
  const std::vector<std::string>& strings = end->stream.game.strings;
  for (size_t i = 0; i < strings.size(); i++)
    if (!strings[i].empty()) lines.push_back(std::to_string(i) + ": " + strings[i]);
  lines.push_back(std::to_string(lines.size()) + " config strings set");
  return lines;
}

std::vector<std::string> q3_remote_client_info(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr) return {kNowhere};
  std::vector<std::string> lines = {
      std::string("state: ") + q3_client_stage_name(end->stage),
      "server: " + ge::net::to_string(end->server),
      "your info:",
  };
  pairs(lines, end->config.info);
  return lines;
}

std::vector<std::string> q3_remote_packs_read(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr) return {kNowhere};
  // The packs the level's map and the game's programs come out of, and any not the game's own.
  std::vector<ge::gen3::Pack> packs = end->config.packs.packs;
  if (r.packs_from != nullptr) ge::gen3::packs_want(packs, *r.packs_from, q3_remote(r).loading);
  std::string names;
  for (const ge::gen3::Pack& pack : packs)
    if (pack.wanted) names += (names.empty() ? "" : " ") + pack.name;
  return {names.empty() ? std::string("No pack has been read from.") : names};
}

bool q3_sweep_start(Q3Sweep& s, bool lan, const std::vector<gn::Address>& masters,
                    const std::vector<gn::Address>& servers, int64_t now_us, std::string& why) {
  if (s.link == nullptr && !s.opened) {
    if (!gn::open_udp_transport(s.own, gn::ipv4(0, 0, 0, 0, 0), &why)) return false;
    s.opened = true;
  }
  gn::ServerListConfig config;
  if (lan)
    for (uint16_t port = kQ3LanFirstPort; port <= kQ3LanLastPort; port++)
      config.lan.push_back(gn::ipv4(255, 255, 255, 255, port));
  config.masters = masters;
  config.servers = servers;
  gn::server_list_init(s.list, config, q3_query(), s.link != nullptr ? *s.link : s.own);
  gn::server_list_refresh(s.list, now_us);
  s.told.clear();
  s.master_addresses_told = 0;
  s.on = true;
  return true;
}

void q3_sweep_step(Q3Sweep& s, int64_t now_us, std::vector<std::string>& said) {
  if (!s.on) return;
  gn::server_list_update(s.list, now_us);
  // A master's list counted as it comes in: how many it named, and how many are known now.
  if (const uint64_t named = s.list.stats.master_addresses; named > s.master_addresses_told) {
    said.push_back(std::to_string(named - s.master_addresses_told) + " servers parsed (total " +
                   std::to_string(s.list.entries.size()) + ")");
    s.master_addresses_told = named;
  }
  s.told.resize(s.list.entries.size(), false);
  for (size_t i = 0; i < s.list.entries.size(); i++) {
    const gn::ServerEntry& e = s.list.entries[i];
    if (s.told[i] || !e.answered) continue;
    s.told[i] = true;
    if (e.ping_ms > s.max_ping_ms) continue;
    said.push_back(gn::to_string(e.address) + " " + std::to_string(e.ping_ms) + " ms " +
                   std::to_string(e.info.players) + "/" + std::to_string(e.info.max_players) + " " +
                   e.info.map + " " + e.info.name);
  }
  if (!gn::server_list_done(s.list, now_us)) return;
  s.on = false;
  int shown = 0;
  for (const gn::ServerEntry& e : s.list.entries)
    shown += e.answered && e.ping_ms <= s.max_ping_ms ? 1 : 0;
  said.push_back(std::to_string(shown) + " of " + std::to_string(s.list.entries.size()) +
                 " servers answered.");
  if (s.opened) {
    gn::close_transport(s.own);
    s.opened = false;
  }
}

namespace {

int64_t steady_us() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// An address as typed, the game's port when none is given; false when it does not read.
bool address_of(std::string_view text, uint16_t port, gn::Address& out) {
  std::string where(text);
  if (where.find(':') == std::string::npos) where += ":" + std::to_string(port);
  return gn::parse_address(where, out) || gn::resolve_ipv4(where, port, out, nullptr);
}

void sweep(ge::console::Console& c, Remote& r, bool lan, const std::vector<gn::Address>& masters,
           const std::vector<gn::Address>& servers) {
  Q3Remote& q = q3_remote(r);
  if (!q.sweep) q.sweep = std::make_shared<Q3Sweep>();
  if (const ge::console::Cvar* v = c.cvars().find("cl_maxping"))
    q.sweep->max_ping_ms = std::max(std::atoi(v->value.c_str()), 1);
  std::string why;
  if (!q3_sweep_start(*q.sweep, lan, masters, servers, steady_us(), why))
    c.print("Couldn't open a network socket to ask the servers.");
}

}  // namespace

bool q3_own_server_line(Remote& r, const std::string& line) {
  static constexpr std::string_view kServerWords[] = {
      "addbot",   "botlist",      "forceteam",   "entitylist",   "addip",  "removeip",
      "listip",   "abort_podium", "game_memory", "map_restart",  "devmap", "spmap",
      "spdevmap", "timelimit",    "fraglimit",   "capturelimit", "dmflags"};
  // What every one of the game's other settings begins with.
  static constexpr std::string_view kSettings[] = {"g_", "sv_", "bot_", "pmove_"};
  if (!r.own_server || r.ignore.con == nullptr) return false;
  const std::string_view word = std::string_view(line).substr(0, line.find_first_of(" \t"));
  const bool known =
      std::find(std::begin(kServerWords), std::end(kServerWords), word) != std::end(kServerWords) ||
      std::any_of(std::begin(kSettings), std::end(kSettings),
                  [word](std::string_view start) { return word.starts_with(start); });
  if (!known) return false;
  // Run right after this line, before the rest of a script that sleeps or waits.
  r.ignore.con->insert("hostline " + line + "\n");
  return true;
}

void add_q3_remote_words(ge::console::Console& con, Remote& r) {
  using ge::console::Args;
  using ge::console::Console;
  con.add_command("localservers",
                  "localservers: Lists the Quake III Arena servers on your network.",
                  [&r](Console& c, const Args&) {
                    c.print("Scanning for servers on the local network...");
                    sweep(c, r, true, {}, {});
                  });
  con.add_command(
      "globalservers",
      "globalservers <master> <protocol> [words]: Lists the Quake III Arena servers a master "
      "knows, the master numbered in sb_masters from 0.",
      [&r](Console& c, const Args& a) {
        if (a.size() < 3) {
          c.print("Usage: globalservers <master# 0-1> <protocol> [keywords]");
          return;
        }
        const ge::console::Cvar* list = c.cvars().find("sb_masters");
        std::vector<std::string> words;
        if (list != nullptr)
          for (size_t at = 0; at < list->value.size();) {
            const size_t stop = std::min(list->value.find(' ', at), list->value.size());
            if (stop > at) words.push_back(list->value.substr(at, stop - at));
            at = stop + 1;
          }
        const int n = std::atoi(a[1].c_str());
        gn::Address master;
        if (n < 0 || size_t(n) >= words.size() ||
            !address_of(words[size_t(n)], kQ3MasterPort, master)) {
          c.print("No master server address given.");
          return;
        }
        c.print("Requesting servers from the master...");
        sweep(c, r, false, {master}, {});
      });
  con.add_command("ping", "ping <server>: Asks one Quake III Arena server how far away it is.",
                  [&r](Console& c, const Args& a) {
                    if (a.size() != 2) {
                      c.print("Usage: ping <server>");
                      return;
                    }
                    gn::Address to;
                    if (!address_of(a[1], kPortQ3, to)) {
                      c.print("Bad server address: " + a[1]);
                      return;
                    }
                    sweep(c, r, false, {}, {to});
                  });
  con.set_command_related("localservers", "globalservers ping cl_maxping");
  con.set_command_related("globalservers", "localservers sb_masters");
  con.set_command_related("ping", "serverstatus cl_maxping");
  con.add_command("configstrings",
                  "configstrings: Lists what the Quake III Arena server joined has set, numbered.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_strings(r)); });
  con.add_command("clientinfo",
                  "clientinfo: Says how far the join to a Quake III Arena server has come, the "
                  "server and your own info.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_client_info(r)); });
  con.add_command("fs_referencedlist",
                  "fs_referencedlist: Names the packs the Quake III Arena level joined is "
                  "played out of.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_packs_read(r)); });
  con.set_command_related("configstrings", "clientinfo");
  con.set_command_related("clientinfo", "userinfo configstrings");
  con.set_command_related("fs_referencedlist", "cl_allowdownload");
}

}  // namespace shooters_edge::net
