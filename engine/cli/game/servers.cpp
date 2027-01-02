// The game CLI's one server (commands.hpp): its info and players, the way to it through
// forwarders, and the remote console's request and reply, on a socket of the CLI's own. Looking
// for a server is servers_find.cpp's. The game's protocol is
// its Spec's (`query`, `rcon`, `read_rcon`); where to look comes from the player's own settings
// (`sb_lan`, `sb_masters`, `sb_servers`, when the game has them) and the flags.
//
// ge:summary The game CLI's one server: its info and players, the way to it, the remote console
// ge:keywords gamecli route server-info players roster rcon remote-console
// ge:keywords status-query masters lan sb_lan sb_masters sb_servers rcon_password ping
// ge:skill agent-interface net
// ge:test tests/gamecli_cli_test.cpp
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#include "cli/game/commands.hpp"
#include "cli/game/server_finder.hpp"
#include "core/json_write.hpp"
#include "hops/forward/routes.hpp"
#include "net/master.hpp"
#include "net/shared_servers.hpp"
#include "net/transport.hpp"
#include "net/udp_socket.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace gn = ge::net;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

namespace {

using Clock = std::chrono::steady_clock;

int64_t since_us(Clock::time_point t0) {
  return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count();
}

std::vector<std::string> split(const std::string& text, const char* seps) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find_first_of(seps, at);
    const std::string w = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    if (!w.empty()) out.push_back(w);
    if (end == std::string::npos) break;
    at = end + 1;
  }
  return out;
}

// A setting from the player's config.cfg (`seta name "value"`), read as text: the browser's own
// sources. "" when the config or the setting is not there.
std::string player_setting(Ctx& ctx, const std::string& name, const std::string& fallback) {
  if (!try_places(ctx)) return fallback;
  // The game's own file, then a series' one config (`Places::series`).
  std::ifstream own(fs::path(ctx.places.settings) / "config.cfg");
  std::stringstream text;
  if (own) text << own.rdbuf() << "\n";
  if (std::ifstream series(ctx.places.series); !ctx.places.series.empty() && series)
    text << series.rdbuf();
  std::string line;
  while (std::getline(text, line)) {
    std::istringstream words(line);
    std::string a, b;
    words >> a >> b;
    if ((a == "seta" || a == "set") && b == name) {
      std::string rest;
      std::getline(words, rest);
      const size_t q0 = rest.find('"'), q1 = rest.rfind('"');
      if (q0 != std::string::npos && q1 > q0) return rest.substr(q0 + 1, q1 - q0 - 1);
      return split(rest, " \t").empty() ? "" : split(rest, " \t")[0];
    }
  }
  return fallback;
}

double wait_s(const Ctx& ctx, double fallback) {
  const std::string w = ctx.flag("wait");
  if (w.empty()) return fallback;
  const double v = std::strtod(w.c_str(), nullptr);
  return v > 0 ? v : fallback;
}

bool resolve(const std::string& text, uint16_t port, gn::Address& out, std::string& error) {
  if (gn::parse_address(text, out)) return true;
  return gn::resolve_ipv4(text, port, out, &error);
}

std::string from_word(uint8_t from) {
  if ((from & gn::kServerFromNamed) != 0) return "named";
  if ((from & gn::kServerFromLan) != 0) return "lan";
  if ((from & gn::kServerFromRendezvous) != 0) return "rendezvous";
  return "master";
}

// What `join --reach` takes for a listed game: its session, and a sealed one's host and its
// master's tag ("" when the rendezvous does not list it).
std::string reach_word(const gn::ServerEntry& e) {
  if (e.session == 0) return "";
  std::string r = std::to_string(e.session);
  if (e.host_id != 0) r += "/" + std::to_string(e.host_id) + "/" + std::to_string(e.tag);
  return r;
}

std::string roster_json(const gn::ServerInfo& info) {
  std::vector<std::string> players;
  players.reserve(info.roster.size());
  for (const gn::ServerPlayer& p : info.roster)
    players.push_back(json_obj({{"name", json_str(p.name)},
                                {"team", json_str(p.team)},
                                {"frags", json_num(p.frags)},
                                {"ping_ms", json_num(p.ping_ms)},
                                {"spectator", json_bool(p.spectator)}}));
  return json_arr(players);
}

std::string entry_json(const gn::ServerEntry& e, bool with_roster) {
  std::vector<std::pair<std::string, std::string>> m = {
      {"address", json_str(gn::to_string(e.address))},
      {"name", json_str(e.info.name)},
      {"map", json_str(e.info.map)},
      {"mode", json_str(e.info.mode)},
      {"game", json_str(e.info.game)},
      {"state", json_str(e.info.state)},
      {"players", json_num(e.info.players)},
      {"max_players", json_num(e.info.max_players)},
      {"spectators", json_num(e.info.spectators)},
      {"ping_ms", json_num(e.ping_ms)},
      {"locked", json_bool(e.info.locked)},
      {"from", json_str(from_word(e.from))},
      {"reach", json_str(reach_word(e))},
      {"sealed", json_bool(e.host_id != 0)}};
  if (with_roster) {
    m.push_back({"roster", roster_json(e.info)});
    std::vector<std::pair<std::string, std::string>> keys;
    keys.reserve(e.info.keys.size());
    for (const auto& [k, v] : e.info.keys) keys.push_back({k, json_str(v)});
    m.push_back({"keys", json_obj(keys)});
  }
  return json_obj(m);
}

std::string entry_text(const gn::ServerEntry& e) {
  return gn::to_string(e.address) + "  " + (e.info.name.empty() ? "(no name)" : e.info.name) +
         "  " + e.info.map + "  " + e.info.mode + "  " + std::to_string(e.info.players) + "/" +
         std::to_string(e.info.max_players) + "  " + std::to_string(e.ping_ms) + " ms" +
         (e.info.locked ? "  password" : "") +
         (e.session != 0 && !e.answered ? "  listed, join --reach=" + reach_word(e) : "") + "\n";
}

// The list refreshed on `config` until every reply is in or `wait` passes; false with a refusal.
bool browse(Ctx& ctx, const gn::ServerListConfig& config, double wait, gn::ServerList& list,
            gn::Transport& t) {
  const Asks ask = asks(ctx);
  if (ask.query.status == nullptr || ask.query.read_status == nullptr) {
    refuse(ctx, 1, std::string(ctx.spec.title) + " names no server protocol",
           std::string(ctx.spec.cli) + " help");
    return false;
  }
  std::string error;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, 0), &error)) {
    refuse(ctx, 1, "the browser's socket did not open: " + error,
           "check that this machine has a network");
    return false;
  }
  gn::server_list_init(list, config, ask.query, t);
  const Clock::time_point t0 = Clock::now();
  gn::server_list_refresh(list, 0);
  const int64_t until = static_cast<int64_t>(wait * 1e6);
  for (int64_t now = since_us(t0); now < until; now = since_us(t0)) {
    gn::server_list_update(list, now);
    if (gn::server_list_done(list, now)) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return true;
}

// The one server a command names, asked in every game's language (`--game` for one), its words as
// plain letters: they are a stranger's. False with the refusal made and its exit code.
bool ask_one(Ctx& ctx, const char* usage, gn::ServerEntry& e, std::string& join, int& rc) {
  const std::string cli = ctx.spec.cli;
  if (ctx.words.size() != 1) {
    rc = refuse(ctx, 2, std::string(usage) + " takes one address, host[:port]",
                cli + " " + usage + " 192.168.1.20:" + std::to_string(asks(ctx).default_port));
    return false;
  }
  const Heard h = hear_server(ctx, ctx.words[0], wait_s(ctx, 2), rc);
  if (h.all.empty()) return false;
  if (!h.all[0].unresolved.empty()) {
    rc = refuse(ctx, 1, ctx.words[0] + " has no address",
                "check how it is written, or find it with " + cli + " servers find");
    return false;
  }
  if (h.search == nullptr) {
    rc = refuse(
        ctx, 1, ctx.words[0] + " did not answer in " + ctx.flag("wait", "2") + " s",
        "check the address and the port (a TV's own port answers its viewers alone); a server "
        "behind a router needs its port forwarded");
    return false;
  }
  const serverlist::ServerBrowser& page = *h.search->page;
  e = page.list().entries[static_cast<size_t>(h.entry)];
  const auto plain = [&](std::string& text) { text = plain_word(page, text, 200); };
  for (std::string* text : {&e.info.name, &e.info.map, &e.info.mode, &e.info.game, &e.info.state})
    plain(*text);
  for (auto& [key, value] : e.info.keys) plain(key), plain(value);
  for (gn::ServerPlayer& p : e.info.roster) plain(p.name), plain(p.team);
  join = cli + " " + join_command(*h.search, h.entry);
  return true;
}

}  // namespace

namespace {

// Where a refresh looks: the LAN (the player's sb_lan or --lan), the masters and the servers named
// (the player's settings, the flags and the places). Names that did not resolve go in
// `unresolved`.
void servers_config(Ctx& ctx, gn::ServerListConfig& config, std::vector<std::string>& unresolved) {
  const Asks ask = asks(ctx);
  const bool lan =
      ctx.has("lan") ? ctx.flag("lan") != "0" : player_setting(ctx, "sb_lan", "1") != "0";
  if (lan)
    for (uint32_t p = ask.lan_first; p <= ask.lan_last; p++)
      config.lan.push_back(gn::ipv4(255, 255, 255, 255, static_cast<uint16_t>(p)));
  const auto add = [&](const std::string& text, uint16_t port, std::vector<gn::Address>& into) {
    gn::Address a;
    std::string error;
    if (!resolve(text, port, a, error)) {
      unresolved.push_back(text);
      return;
    }
    for (const gn::Address& b : into)
      if (b == a) return;
    into.push_back(a);
  };
  std::vector<std::string> masters = split(player_setting(ctx, "sb_masters", ""), " ,");
  for (const std::string& m : split(ctx.flag("master"), ",")) masters.push_back(m);
  if (try_places(ctx))
    for (const std::string& m : ctx.places.masters) masters.push_back(m);
  // The masters every program of the game shares, and the engine's among them.
  const gn::SharedServers shared =
      gn::read_shared_servers(shared_folder(ctx), ctx.spec.masters.shipped);
  gn::SharedWant want;
  want.game = ask.shared_game;
  for (std::string& m : gn::shared_addresses(shared, want)) masters.push_back(std::move(m));
  for (const std::string& m : masters)
    if (m.find("://") == std::string::npos) add(m, ask.master_port, config.masters);
  want = {.kind = gn::SharedKind::master, .game = "", .community = true, .announce = false};
  std::vector<std::string> own = split(player_setting(ctx, "sb_hubmasters", ""), " ,");
  for (std::string& m : gn::shared_addresses(shared, want)) own.push_back(std::move(m));
  if (ask.query.protocol != 0)
    for (const std::string& m : own) add(m, gn::kMasterPort, config.own_masters);
  std::vector<std::string> named = split(player_setting(ctx, "sb_servers", ""), " ,");
  for (const std::string& s : split(ctx.flag("server"), ",")) named.push_back(s);
  for (const std::string& s : named) add(s, ask.default_port, config.servers);
}

}  // namespace

int cmd_server_info(Ctx& ctx) {
  gn::ServerEntry e;
  std::string join;
  int rc = 0;
  if (!ask_one(ctx, "server info", e, join, rc)) return rc;
  std::string text = entry_text(e);
  for (const auto& [k, v] : e.info.keys) {
    text += "  ";
    text += k;
    text += " = ";
    text += v;
    text += "\n";
  }
  for (const gn::ServerPlayer& p : e.info.roster)
    text += "  " + p.name + (p.spectator ? " (spectating)" : "  " + std::to_string(p.frags)) +
            (p.team.empty() ? "" : "  " + p.team) + "  " + std::to_string(p.ping_ms) + " ms\n";
  const std::string result = entry_json(e, true);
  return answer(ctx, result, text, e.info.name + " on " + e.info.map, join);
}

int cmd_players(Ctx& ctx) {
  gn::ServerEntry e;
  std::string join;
  int rc = 0;
  if (!ask_one(ctx, "players", e, join, rc)) return rc;
  std::string text;
  for (const gn::ServerPlayer& p : e.info.roster)
    text += p.name + (p.spectator ? "  (spectating)" : "  " + std::to_string(p.frags) + " frags") +
            (p.team.empty() ? "" : "  team " + p.team) + "  " + std::to_string(p.ping_ms) + " ms\n";
  return answer(ctx,
                json_obj({{"address", json_str(gn::to_string(e.address))},
                          {"name", json_str(e.info.name)},
                          {"map", json_str(e.info.map)},
                          {"players", roster_json(e.info)}}),
                text,
                std::to_string(e.info.roster.size()) + " on " +
                    (e.info.name.empty() ? gn::to_string(e.address) : e.info.name) + " (" +
                    e.info.map + ")");
}

namespace {

// The password for a server's remote console: --password, a file's first line (so that it stands
// in no process list and no shell's history), or the player's own rcon_password. False when it was
// refused, `exit` set.
bool rcon_password(Ctx& ctx, std::string& password, int& exit) {
  if (ctx.has("password") && ctx.has("password-file")) {
    exit = refuse(ctx, 2, "--password and --password-file are both given", "pass one of them");
    return false;
  }
  if (ctx.has("password-file")) {
    const std::string path = ctx.flag("password-file");
    std::ifstream f(path, std::ios::binary);
    if (!f) {
      exit = refuse(ctx, 1, "the password file '" + path + "' does not open", "check its path");
      return false;
    }
    std::getline(f, password);
    while (!password.empty() && (password.back() == '\r' || password.back() == ' '))
      password.pop_back();
    if (password.empty()) {
      exit = refuse(ctx, 1, "the first line of the password file '" + path + "' is empty",
                    "write the server's rcon_password on it");
      return false;
    }
    return true;
  }
  password = ctx.has("password") ? ctx.flag("password") : player_setting(ctx, "rcon_password", "");
  if (!password.empty()) return true;
  exit = refuse(ctx, 1, "no remote console password",
                "pass --password-file=<a file holding the server's>, or settings set "
                "rcon_password <it>");
  return false;
}

}  // namespace

int cmd_rcon(Ctx& ctx) {
  const Asks ask = asks(ctx);
  if (ask.rcon == nullptr || ask.read_rcon == nullptr)
    return refuse(ctx, 1, std::string(ctx.spec.title) + " has no remote console",
                  std::string(ctx.spec.cli) + " help");
  if (ctx.words.size() < 2)
    return refuse(
        ctx, 2, "rcon takes an address and the command",
        std::string(ctx.spec.cli) + " rcon 192.168.1.20 --password-file=<file> -- status");
  std::string command;
  for (size_t i = 1; i < ctx.words.size(); i++) command += (i > 1 ? " " : "") + ctx.words[i];
  std::string password;
  int refused = 0;
  if (!rcon_password(ctx, password, refused)) return refused;
  gn::Address a;
  std::string error;
  if (!resolve(ctx.words[0], ask.default_port, a, error))
    return refuse(ctx, 1, error, "check the address");
  gn::Transport t;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, 0), &error))
    return refuse(ctx, 1, "the socket did not open: " + error,
                  "check that this machine has a network");
  uint8_t packet[1400];
  const size_t n = ask.rcon(password, command, packet, sizeof packet);
  if (n == 0) {
    gn::close_transport(t);
    return refuse(ctx, 2, "the command is too long for one packet", "send a shorter one");
  }
  const Clock::time_point t0 = Clock::now();
  gn::transport_send(t, a, packet, n, 0);
  std::string reply;
  int64_t last = -1;
  const int64_t until = static_cast<int64_t>(wait_s(ctx, 2) * 1e6);
  uint8_t buf[gn::kMaxDatagram];
  for (int64_t now = since_us(t0); now < until; now = since_us(t0)) {
    gn::Address from;
    const int got = gn::transport_receive(t, buf, sizeof buf, from, now);
    if (got > 0 && from == a) {
      std::string text;
      if (ask.read_rcon(buf, static_cast<size_t>(got), text)) {
        reply += text;
        last = now;
      }
      continue;
    }
    if (last >= 0 && now - last > 300000) break;  // a reply in several packets has ended
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  gn::close_transport(t);
  if (last < 0)
    return refuse(ctx, 1, gn::to_string(a) + " did not answer the remote console",
                  "check the address and port; the server may not offer a remote console");
  // Most settings and orders print nothing when they work: say so, where a blank line says neither.
  const bool quiet = reply.find_first_not_of(std::string("\0 \r\n\t", 5)) == std::string::npos;
  return answer(
      ctx,
      json_obj({{"address", json_str(gn::to_string(a))},
                {"command", json_str(command)},
                {"reply", json_str(reply)}}),
      quiet ? "" : reply,
      quiet ? "done: " + gn::to_string(a) + " ran '" + command + "' and had nothing to say" : "");
}

int cmd_route(Ctx& ctx) {
  const Asks ask = asks(ctx);
  if (ask.routes.ask == nullptr)
    return refuse(ctx, 1, std::string(ctx.spec.title) + " has no forwarders to route through",
                  std::string(ctx.spec.cli) + " join <address> connects straight");
  if (ctx.words.size() != 1)
    return refuse(
        ctx, 2, "route takes one address, host[:port]",
        std::string(ctx.spec.cli) + " route 192.168.1.20:" + std::to_string(ask.default_port));
  gn::Address server;
  std::string error;
  if (!resolve(ctx.words[0], ask.default_port, server, error))
    return refuse(ctx, 1, error,
                  "check the address, or find it with " + std::string(ctx.spec.cli) + " servers");
  gn::ServerListConfig config;
  std::vector<std::string> unresolved;
  servers_config(ctx, config, unresolved);
  bool named = false;
  for (const gn::Address& a : config.servers) named = named || a == server;
  if (!named) config.servers.push_back(server);
  gn::ServerList list;
  gn::Transport t;
  if (!browse(ctx, config, wait_s(ctx, 3), list, t)) return 1;
  forward::RouteFinder rf;
  const Clock::time_point t0 = Clock::now();
  forward::route_finder_start(rf, ask.routes, t, list, 0);
  const int64_t until = static_cast<int64_t>(wait_s(ctx, 3) * 1e6);
  for (int64_t now = since_us(t0); now < until; now = since_us(t0)) {
    forward::route_finder_update(rf, now);
    if (forward::route_finder_done(rf, now)) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  gn::close_transport(t);
  const forward::Route r = forward::best_route(forward::route_finder_table(rf, list), server);
  std::vector<std::string> hops;
  hops.reserve(r.forwarders.size());
  for (const gn::Address& a : r.forwarders) hops.push_back(gn::to_string(a));
  const std::string chain = forward::route_chain(r, server);
  std::string text;
  std::string summary;
  std::string next;
  if (!r.found) {
    summary = gn::to_string(server) + " did not answer, and no forwarder reaches it";
    next = "check the address, or name a master that lists forwarders (--master=host:port)";
  } else if (r.forwarders.empty()) {
    summary = "straight is best: " + std::to_string(r.ping_ms) + " ms";
    text = gn::to_string(server) + "  " + std::to_string(r.ping_ms) + " ms straight\n";
    next = std::string(ctx.spec.cli) + " join " + gn::to_string(server);
  } else {
    summary = "through " + std::to_string(r.forwarders.size()) + " forwarder" +
              (r.forwarders.size() == 1 ? "" : "s") + ": " + std::to_string(r.ping_ms) + " ms" +
              (r.direct_ms >= 0 ? " (straight " + std::to_string(r.direct_ms) + " ms)"
                                : " (no straight answer)");
    for (const std::string& h : hops) text += h + "  forwarder\n";
    text += gn::to_string(server) + "  " + std::to_string(r.ping_ms) + " ms in all\n";
    next = "connect to " + hops[0] + " with the route after it as the game's route setting (" +
           chain.substr(hops[0].size() + 1) + ")";
  }
  return answer(ctx,
                json_obj({{"server", json_str(gn::to_string(server))},
                          {"found", json_bool(r.found)},
                          {"forwarders", core::json_strs(hops)},
                          {"chain", json_str(chain)},
                          {"ping_ms", json_num(r.ping_ms)},
                          {"direct_ms", json_num(r.direct_ms)},
                          {"asked", json_num(static_cast<long long>(rf.asked.size()))},
                          {"answered", json_num(static_cast<long long>(rf.replies))}}),
                text, summary, next);
}

}  // namespace ge::gamecli
