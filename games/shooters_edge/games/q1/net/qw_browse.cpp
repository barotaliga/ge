// The QuakeWorld status query and the master's list, read for the engine's server list
// (qw_browse.hpp).
//
// ge:summary The QuakeWorld status reply and master reply parsed into the server list's words
// ge:keywords qw status-query status-reply serverinfo player-line master-reply sources
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_browse_test.cpp
#include "shooters_edge/games/q1/net/qw_browse.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>

#include "net/packet.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

namespace gn = ge::net;

const uint8_t kHeader[4] = {0xff, 0xff, 0xff, 0xff};

size_t put(uint8_t* out, size_t cap, std::string_view bytes) {
  const size_t n = bytes.size() < cap ? bytes.size() : cap;
  std::memcpy(out, bytes.data(), n);
  return n;
}

const std::string* find(const std::vector<std::pair<std::string, std::string>>& keys,
                        std::string_view key) {
  for (const auto& [k, v] : keys)
    if (k == key) return &v;
  return nullptr;
}

int number(const std::vector<std::pair<std::string, std::string>>& keys, std::string_view key,
           int otherwise) {
  const std::string* v = find(keys, key);
  return v == nullptr || v->empty() ? otherwise : std::atoi(v->c_str());
}

// A player line's words: bare, or in double quotes (which may hold spaces).
std::vector<std::string> words(std::string_view line) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < line.size()) {
    while (at < line.size() && (line[at] == ' ' || line[at] == '\t' || line[at] == '\r')) at++;
    if (at >= line.size()) break;
    if (line[at] == '"') {
      const size_t end = line.find('"', at + 1);
      const size_t stop = end == std::string_view::npos ? line.size() : end;
      out.emplace_back(line.substr(at + 1, stop - at - 1));
      at = stop + 1;
    } else {
      size_t end = at;
      while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '\r') end++;
      out.emplace_back(line.substr(at, end - at));
      at = end;
    }
  }
  return out;
}

bool read_player(std::string_view line, gn::ServerPlayer& p) {
  const std::vector<std::string> w = words(line);
  if (w.size() < 5) return false;
  p.frags = std::atoi(w[1].c_str());
  const int ping = std::atoi(w[3].c_str());
  p.name = w[4];
  p.spectator = w[1] == "S" || p.frags == -9999 || ping < 0;
  if (p.name.rfind("\\s\\", 0) == 0) {
    p.spectator = true;
    p.name.erase(0, 3);
  }
  if (p.spectator) p.frags = 0;
  p.ping_ms = ping < 0 ? -ping : ping;
  p.minutes = std::max(0, std::atoi(w[2].c_str()));
  p.bot = ping == 0 && !p.spectator;  // the server plays it itself
  if (w.size() >= 8) {
    const auto row = [](const std::string& word) {
      return static_cast<uint8_t>(std::clamp(std::atoi(word.c_str()), 0, 13));
    };
    p.top = row(w[6]), p.bottom = row(w[7]);
  }
  if (w.size() >= 9) p.team = w[8];
  return true;
}

// `<name>:<port>` as a relay names its place by its host's name: letters, digits, dots and dashes.
bool named_place(std::string_view text) {
  const size_t colon = text.rfind(':');
  if (colon == std::string_view::npos || colon == 0 || colon > 253) return false;
  for (const char c : text.substr(0, colon))
    if (!(std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '.' || c == '-')) return false;
  if (text[0] == '-' || text[0] == '.') return false;
  int port = 0;
  const std::string_view digits = text.substr(colon + 1);
  if (digits.empty() || digits.size() > 5) return false;
  for (const char c : digits) {
    if (c < '0' || c > '9') return false;
    port = port * 10 + (c - '0');
  }
  return port > 0 && port <= 65535;
}

// A stream line, `qtv <id> "<title>" "<stream>@<host>:<port>" <viewers>`: the relay carrying the
// match, the stream named by the number before `@` (the one its viewers ask for). A host's name is
// kept as text (`ServerRelay::host`): it is looked up by whoever dials it, never here.
bool read_relay(std::string_view line, gn::ServerRelay& r) {
  const std::vector<std::string> w = words(line);
  if (w.size() < 4 || w[0] != "qtv") return false;
  const size_t at = w[3].find('@');
  r.id = at == std::string::npos ? w[1] : w[3].substr(0, at);
  r.title = w[2];
  const std::string place = at == std::string::npos ? w[3] : w[3].substr(at + 1);
  if (!gn::parse_address(place, r.at)) {
    if (!named_place(place)) return false;
    r.at = {};
    r.host = place;
  }
  r.viewers = w.size() >= 5 ? std::atoi(w[4].c_str()) : 0;
  return !r.id.empty();
}

}  // namespace

size_t qw_status_query(uint8_t* out, size_t cap) {
  return put(out, cap, std::string_view("\xff\xff\xff\xffstatus 55\n", 14));
}

size_t qw_master_query(uint8_t* out, size_t cap) {
  return put(out, cap, std::string_view("c\n\0", 3));
}

bool qw_read_print(const uint8_t* data, size_t size, std::string& text) {
  if (size < 5 || std::memcmp(data, kHeader, 4) != 0 || data[4] != 'n') return false;
  text.assign(reinterpret_cast<const char*>(data) + 5,
              strnlen(reinterpret_cast<const char*>(data) + 5, size - 5));
  return true;
}

std::string qw_mode(const std::vector<std::pair<std::string, std::string>>& keys) {
  if (const std::string* m = find(keys, "mode"); m != nullptr && !m->empty()) return *m;
  if (number(keys, "coop", 0) != 0) return "coop";
  if (number(keys, "deathmatch", 0) == 0) return "single";
  if (number(keys, "teamplay", 0) != 0) return "team";
  return number(keys, "maxclients", 0) == 2 ? "duel" : "ffa";  // room for no third player
}

bool qw_read_status(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  if (size < 6 || std::memcmp(data, kHeader, 4) != 0 || data[4] != 'n') return false;
  const std::string_view text(reinterpret_cast<const char*>(data) + 5,
                              strnlen(reinterpret_cast<const char*>(data) + 5, size - 5));
  const size_t eol = text.find('\n');
  const std::string info(text.substr(0, eol));
  if (info.empty() || info[0] != '\\') return false;
  out = gn::ServerInfo{};
  if (!info_pairs(info, out.keys)) return false;
  const auto& k = out.keys;
  if (const std::string* v = find(k, "hostname")) out.name = *v;
  if (const std::string* v = find(k, "map")) out.map = *v;
  if (const std::string* v = find(k, "*gamedir")) out.game = *v;
  if (const std::string* v = find(k, "status")) {
    out.state = *v;
    if (const int left = std::atoi(v->c_str()); left > 0 && v->ends_with(" min left"))
      out.time_left_s = left * 60;
  }
  out.mode = qw_mode(k);
  out.max_players = number(k, "maxclients", 0);
  out.max_spectators = number(k, "maxspectators", 0);
  out.skill = number(k, "skill", -1);
  out.locked = (number(k, "needpass", 0) & 1) != 0;
  if (const std::string* v = find(k, "*mods")) {  // "name version, name version"
    size_t at = 0;
    while (at < v->size()) {
      size_t end = v->find(", ", at);
      if (end == std::string::npos) end = v->size();
      if (end > at) out.mods.push_back(v->substr(at, end - at));
      at = end + 2;
    }
  }
  size_t at = eol == std::string_view::npos ? text.size() : eol + 1;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view line = text.substr(at, end - at);
    gn::ServerPlayer p;
    gn::ServerRelay relay;
    if (line.starts_with("qtv ")) {
      if (read_relay(line, relay)) out.relays.push_back(std::move(relay));
    } else if (read_player(line, p)) {
      (p.spectator ? out.spectators : out.players)++;
      out.roster.push_back(std::move(p));
    }
    at = end + 1;
  }
  return true;
}

bool qw_read_master(const uint8_t* data, size_t size, std::vector<gn::Address>& out) {
  if (size < 6 || std::memcmp(data, kHeader, 4) != 0 || data[4] != 'd' || data[5] != '\n')
    return false;
  for (size_t at = 6; at + 6 <= size; at += 6) {
    const uint16_t port = static_cast<uint16_t>(data[at + 4] << 8 | data[at + 5]);
    if (port == 0) continue;
    out.push_back(gn::ipv4_or_sim(data + at, port));
  }
  return true;
}

gn::ServerQuery qw_query() {
  gn::ServerQuery q;
  q.status = qw_status_query;
  q.read_status = qw_read_status;
  q.master = qw_master_query;
  q.read_master = qw_read_master;
  q.protocol = gn::protocol_id("shooters_edge", 1);  // our servers' beats (sv_master)
  q.listing = listing_protocol("qw");                // the rendezvous's list (sv_rendezvous)
  return q;
}

std::vector<std::string> qw_masters_in(const std::string& text) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::vector<std::string> w = words(std::string_view(text).substr(at, end - at));
    if (w.size() >= 3 && w[0] == "master") out.push_back(w[2]);
    at = end + 1;
  }
  return out;
}

std::vector<std::string> qw_install_masters(const std::string& basedir) {
  namespace fs = std::filesystem;
  std::vector<std::string> out;
  std::error_code ec;
  if (basedir.empty() || !fs::is_directory(basedir, ec)) return out;
  std::vector<fs::path> lists;
  for (const fs::directory_entry& d : fs::directory_iterator(basedir, ec)) {
    const fs::path p = d.path() / "sb" / "sources.txt";
    if (d.is_directory(ec) && fs::is_regular_file(p, ec)) lists.push_back(p);
  }
  std::sort(lists.begin(), lists.end());  // the same order on every OS
  for (const fs::path& p : lists) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    for (std::string& m : qw_masters_in(text.str()))
      if (std::find(out.begin(), out.end(), m) == out.end()) out.push_back(std::move(m));
  }
  return out;
}

bool qw_is_forwarder(const gn::ServerInfo& info) {
  for (const auto& [k, v] : info.keys)
    if (k == "*version") return v.rfind("qwfwd", 0) == 0;
  return false;
}

size_t qw_pingstatus_query(uint8_t* out, size_t cap) {
  static constexpr char kAsk[] = "\xff\xff\xff\xffpingstatus";
  const size_t n = sizeof kAsk - 1;
  if (cap < n) return 0;
  std::memcpy(out, kAsk, n);
  return n;
}

bool qw_read_pingstatus(const uint8_t* data, size_t size,
                        std::vector<std::pair<gn::Address, int>>& out) {
  out.clear();
  if (size < 5 || data[0] != 0xff || data[1] != 0xff || data[2] != 0xff || data[3] != 0xff ||
      data[4] != 'n' || (size - 5) % 8 != 0)
    return false;
  for (size_t at = 5; at + 8 <= size; at += 8) {
    const auto port = static_cast<uint16_t>(data[at + 4] | (data[at + 5] << 8));
    const int ping = data[at + 6] | (data[at + 7] << 8);
    out.emplace_back(gn::ipv4_or_sim(data + at, port), ping);
  }
  return true;
}

ge::forward::RouteQuery qw_route_query() {
  ge::forward::RouteQuery q;
  q.is_forwarder = qw_is_forwarder;
  q.ask = qw_pingstatus_query;
  q.read = qw_read_pingstatus;
  return q;
}

}  // namespace shooters_edge::net
