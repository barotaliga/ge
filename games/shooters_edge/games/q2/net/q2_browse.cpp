// Quake II's status query and the master's list, read for the engine's server list
// (games/q2/net/q2_browse.hpp).
//
// ge:summary Quake II's status reply and master reply parsed into the server list's words
// ge:keywords q2 status-query status-reply serverinfo player-line master-reply
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_browse_test.cpp
#include "shooters_edge/games/q2/net/q2_browse.hpp"

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "net/packet.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

namespace gn = ge::net;

using Keys = std::vector<std::pair<std::string, std::string>>;

constexpr std::string_view kPrint("\xff\xff\xff\xffprint\n", 10);
constexpr std::string_view kServers("\xff\xff\xff\xffservers ", 12);

size_t put(uint8_t* out, size_t cap, std::string_view bytes) {
  const size_t n = bytes.size() < cap ? bytes.size() : cap;
  std::memcpy(out, bytes.data(), n);
  return n;
}

const std::string* find(const Keys& keys, std::string_view key) {
  for (const auto& [k, v] : keys)
    if (k == key) return &v;
  return nullptr;
}

int number(const Keys& keys, std::string_view key, int otherwise) {
  const std::string* v = find(keys, key);
  return v == nullptr || v->empty() ? otherwise : std::atoi(v->c_str());
}

bool starts(const uint8_t* data, size_t size, std::string_view with) {
  return size >= with.size() && std::memcmp(data, with.data(), with.size()) == 0;
}

std::string q2_mode(const Keys& keys) {
  if (number(keys, "coop", 0) != 0) return "coop";
  if (number(keys, "deathmatch", 0) == 0) return "single";
  if ((number(keys, "dmflags", 0) & (64 | 128)) != 0) return "team";
  return number(keys, "maxclients", 0) == 2 ? "duel" : "ffa";  // room for no third player
}

// `frags ping "name"`: the name in quotes may hold spaces.
bool read_player(std::string_view line, gn::ServerPlayer& p) {
  const size_t open = line.find('"');
  if (open == std::string_view::npos) return false;
  const size_t close = line.find('"', open + 1);
  const std::string numbers(line.substr(0, open));
  char* end = nullptr;
  p.frags = static_cast<int>(std::strtol(numbers.c_str(), &end, 10));
  if (end == numbers.c_str()) return false;
  const int ping = static_cast<int>(std::strtol(end, nullptr, 10));
  p.ping_ms = ping < 0 ? -ping : ping;
  p.bot = ping == 0;  // the server plays it itself
  p.name = std::string(line.substr(
      open + 1, close == std::string_view::npos ? std::string_view::npos : close - open - 1));
  return true;
}

}  // namespace

size_t q2_status_query(uint8_t* out, size_t cap) {
  return put(out, cap, std::string_view("\xff\xff\xff\xffstatus\n", 11));
}

size_t q2_master_query(uint8_t* out, size_t cap) {
  return put(out, cap, std::string_view("query\n\0", 7));
}

bool q2_read_status(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  if (!starts(data, size, kPrint)) return false;
  const char* at0 = reinterpret_cast<const char*>(data) + kPrint.size();
  const std::string_view text(at0, strnlen(at0, size - kPrint.size()));
  const size_t eol = text.find('\n');
  const std::string info(text.substr(0, eol));
  if (info.empty() || info[0] != '\\') return false;
  out = gn::ServerInfo{};
  if (!info_pairs(info, out.keys)) return false;
  const Keys& k = out.keys;
  if (const std::string* v = find(k, "hostname")) out.name = *v;
  if (const std::string* v = find(k, "mapname")) out.map = *v;
  const std::string* game = find(k, "gamedir");
  if (game == nullptr || game->empty()) game = find(k, "game");
  if (game != nullptr && *game != "baseq2") out.game = *game;
  out.mode = q2_mode(k);
  out.max_players = number(k, "maxclients", 0);
  out.max_spectators = number(k, "maxspectators", 0);
  out.locked = (number(k, "needpass", 0) & 1) != 0;
  size_t at = eol == std::string_view::npos ? text.size() : eol + 1;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    gn::ServerPlayer p;
    if (read_player(text.substr(at, end - at), p)) {
      out.players++;
      out.roster.push_back(std::move(p));
    }
    at = end + 1;
  }
  return true;
}

bool q2_read_master(const uint8_t* data, size_t size, std::vector<gn::Address>& out) {
  if (!starts(data, size, kServers)) return false;
  for (size_t at = kServers.size(); at + 6 <= size; at += 6) {
    const uint16_t port = static_cast<uint16_t>(data[at + 4] << 8 | data[at + 5]);
    if (port == 0) continue;
    out.push_back(gn::ipv4_or_sim(data + at, port));
  }
  return true;
}

gn::ServerQuery q2_query() {
  gn::ServerQuery q;
  q.status = q2_status_query;
  q.read_status = q2_read_status;
  q.master = q2_master_query;
  q.read_master = q2_read_master;
  q.protocol = gn::protocol_id("shooters_edge", 1);  // our servers' beats (sv_master)
  q.listing = listing_protocol("q2");                // the rendezvous's list (sv_rendezvous)
  return q;
}

}  // namespace shooters_edge::net
