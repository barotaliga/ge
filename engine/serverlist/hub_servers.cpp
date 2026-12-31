// ge:summary A hub's /v1/servers answer read as servers for the browser page's list
// ge:keywords hub-source sb_hubs hub-servers read_hub_servers server-browser json streams relays
// ge:skill net
// ge:test tests/serverlist_hub_servers_test.cpp
#include "serverlist/hub_servers.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <map>

#include "core/json_read.hpp"

namespace ge::serverlist {
namespace {

using core::JsonValue;

// The next part of a dotted path, taken off its front.
std::string_view part(std::string_view& path) {
  const size_t dot = path.find('.');
  const std::string_view first = path.substr(0, dot);
  path = dot == std::string_view::npos ? std::string_view{} : path.substr(dot + 1);
  return first;
}

int number(const JsonValue& v) {
  return static_cast<int>(std::clamp(v.number, -2147483647.0, 2147483647.0));
}

// The item of `all` a path's next part counts to, made if it is the next one; null past `most`.
template <class T>
T* item(std::vector<T>& all, std::string_view& path) {
  constexpr size_t kMost = 512;
  const std::string_view digits = part(path);
  size_t at = 0;
  const auto [end, err] = std::from_chars(digits.data(), digits.data() + digits.size(), at);
  if (err != std::errc{} || end != digits.data() + digits.size() || at >= kMost) return nullptr;
  if (at >= all.size()) all.resize(at + 1);
  return &all[at];
}

void player(net::ServerPlayer& p, std::string_view field, const JsonValue& v) {
  if (field == "name")
    p.name = v.text;
  else if (field == "team")
    p.team = v.text;
  else if (field == "ping_ms")
    p.ping_ms = number(v);
  else if (field == "minutes")
    p.minutes = number(v);
  else if (field == "bot")
    p.bot = v.boolean;
  else if (field == "spectator" || field == "viewer")
    p.spectator = p.spectator || v.boolean;
  else if (v.kind == JsonValue::Kind::number)  // the score, under the game's own word for it
    p.frags = number(v);
}

void team(net::StatusTeam& t, std::string_view field, const JsonValue& v) {
  if (field == "name")
    t.name = v.text;
  else if (field == "colour")
    t.colour = v.text.size() == 7
                   ? static_cast<uint32_t>(std::strtoul(v.text.c_str() + 1, nullptr, 16))
                   : 0;
  else if (v.kind == JsonValue::Kind::number)
    t.score = number(v);
}

void relay(net::ServerRelay& r, std::string_view field, const JsonValue& v) {
  if (field == "at") {
    if (!net::parse_address(v.text, r.at)) r.host = v.text;
  } else if (field == "id")
    r.id = v.text;
  else if (field == "title")
    r.title = v.text;
  else if (field == "viewers")
    r.viewers = number(v);
}

void stream(net::StatusStream& s, std::string_view field, const JsonValue& v) {
  const int n = std::max(0, number(v));
  if (field == "node")
    net::parse_address(v.text, s.node);
  else if (field == "stream")
    s.stream = static_cast<uint32_t>(n);
  else if (field == "delay_s")
    s.delay_s = static_cast<uint16_t>(std::min(n, 65535));
  else if (field == "viewers")
    s.viewers = static_cast<uint16_t>(std::min(n, 65535));
  else if (field == "locked" && v.boolean)
    s.flags = net::kStreamLocked;
}

// A field of a server's by its kind. Named out here: MSVC refuses `std::string net::ServerInfo::*`
// written inside a template's arguments in a class of its own.
using Word = std::string net::ServerInfo::*;
using Count = int net::ServerInfo::*;

struct Reading {
  HubServer server;
  bool answered = false;

  void take(std::string_view path, const JsonValue& v) {
    net::ServerInfo& s = server.info;
    static const std::map<std::string_view, Word> kWords = {{"name", &net::ServerInfo::name},
                                                            {"map", &net::ServerInfo::map},
                                                            {"mode", &net::ServerInfo::mode},
                                                            {"phase", &net::ServerInfo::state},
                                                            {"country", &net::ServerInfo::country}};
    static const std::map<std::string_view, Count> kCounts = {
        {"time_left_s", &net::ServerInfo::time_left_s},
        {"max_players", &net::ServerInfo::max_players},
        {"max_spectators", &net::ServerInfo::max_spectators},
        {"spectators", &net::ServerInfo::spectators},
        {"bots", &net::ServerInfo::bots}};
    const std::string_view field = part(path);
    if (const auto w = kWords.find(field); w != kWords.end())
      s.*w->second = v.text;
    else if (const auto n = kCounts.find(field); n != kCounts.end())
      s.*n->second = number(v);
    else if (field == "address")
      net::parse_address(v.text, server.address);
    else if (field == "game")
      server.game = v.text;
    else if (field == "age_s")
      server.age_s = std::max(0, number(v));
    else if (field == "answered")
      answered = v.boolean;
    else if (field == "locked")
      s.locked = v.boolean;
    else if (field == "keys")
      s.keys.emplace_back(path, v.text);  // a key may have a dot in it
    else if (field == "players")
      into(s.roster, path, v, player);
    else if (field == "teams")
      into(s.team_scores, path, v, team);
    else if (field == "relays")
      into(s.relays, path, v, relay);
    else if (field == "streams")
      into(server.streams, path, v, stream);
  }

  template <class T>
  static void into(std::vector<T>& all, std::string_view path, const JsonValue& v,
                   void (*set)(T&, std::string_view, const JsonValue&)) {
    if (T* one = item(all, path)) set(*one, path, v);
  }
};

}  // namespace

bool read_hub_servers(std::string_view json, std::vector<HubServer>& out) {
  out.clear();
  core::FlatJson flat;
  std::string why;
  if (!core::read_flat(json, flat, why, true) || flat.count("count") == 0) return false;
  // The paths come sorted as text, so one server's fields stand together.
  std::map<std::string_view, Reading> all;
  for (const auto& [whole, value] : flat) {
    std::string_view path = whole;
    if (part(path) != "servers") continue;
    all[part(path)].take(path, value);
  }
  for (auto& [at, r] : all) {
    if (!r.answered || r.server.address.family == net::Family::none) continue;
    net::ServerInfo& s = r.server.info;
    if (s.state == "unknown") s.state.clear();
    s.players = static_cast<int>(std::count_if(
        s.roster.begin(), s.roster.end(), [](const net::ServerPlayer& p) { return !p.spectator; }));
    for (const auto& [key, value] : s.keys)
      if (key == "*gamedir" || key == "gamedir" || key == "gamename") s.game = value;
    out.push_back(std::move(r.server));
  }
  return true;
}

}  // namespace ge::serverlist
