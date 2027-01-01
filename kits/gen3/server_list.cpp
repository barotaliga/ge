// The status and master asks of a server list (server_list.hpp).
//
// ge:summary A server list's asks and answers for any game on the kit
// ge:keywords server-list getstatus getservers master read_listed_status read_master_list
// ge:keywords getinfo read_listed_info
// ge:skill gen3 net
// ge:test tests/gen3_server_list_test.cpp
#include "gen3/server_list.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

#include "gen3/browse.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {
namespace {

constexpr std::string_view kMark("\xff\xff\xff\xff", 4);
constexpr std::string_view kList = "getserversResponse";

// The datagram's text past its mark, or false for one that has none.
bool marked(const uint8_t* data, size_t size, std::string_view& text) {
  if (size < kMark.size() || std::memcmp(data, kMark.data(), kMark.size()) != 0) return false;
  text = {reinterpret_cast<const char*>(data) + kMark.size(), size - kMark.size()};
  return true;
}

// Every pair of the info string `info`, in the server's order.
void add_pairs(const std::string& info, net::ServerKeys& out) {
  for (size_t at = 1; at <= info.size();) {
    const size_t mid = info.find('\\', at);
    if (mid == info.npos) break;
    const size_t end = std::min(info.find('\\', mid + 1), info.size());
    out.emplace_back(info.substr(at, mid - at), info.substr(mid + 1, end - mid - 1));
    at = end + 1;
  }
}

}  // namespace

size_t write_list_ask(std::string_view words, uint8_t* out, size_t cap) {
  if (kMark.size() + words.size() > cap) return 0;
  std::memcpy(out, kMark.data(), kMark.size());
  std::memcpy(out + kMark.size(), words.data(), words.size());
  return kMark.size() + words.size();
}

bool read_listed_status(const ListedGame& game, const uint8_t* data, size_t size,
                        net::ServerInfo& out) {
  std::string_view text;
  std::string info;
  std::vector<BrowsePlayer> players;
  if (!marked(data, size, text) || !read_status_answer(text, info, players)) return false;
  if (info.empty() || info[0] != '\\') return false;
  out = net::ServerInfo{};
  add_pairs(info, out.keys);
  out.name = packet_info_value(info, "sv_hostname");
  out.map = packet_info_value(info, "mapname");
  out.game = packet_info_value(info, "game");
  if (out.game.empty()) out.game = packet_info_value(info, "gamename");
  if (std::ranges::find(game.own_names, out.game) != game.own_names.end()) out.game.clear();
  const int32_t mode = read_int(packet_info_value(info, "g_gametype"));
  if (mode >= 0 && size_t(mode) < game.modes.size()) out.mode = game.modes[size_t(mode)];
  out.max_players = read_int(packet_info_value(info, "sv_maxclients"));
  out.locked = packet_info_value(info, "g_needpass") == "1";
  for (BrowsePlayer& p : players) {
    net::ServerPlayer one;
    one.name = std::move(p.name);
    one.frags = p.score;
    one.ping_ms = p.ping;
    one.bot = p.ping == 0;  // the server plays it itself
    out.roster.push_back(std::move(one));
  }
  out.players = int(out.roster.size());
  return true;
}

bool read_listed_info(const uint8_t* data, size_t size, net::ServerKeys& out) {
  std::string_view text;
  std::string info;
  if (!marked(data, size, text) || !read_info_answer(text, info)) return false;
  if (info.empty() || info[0] != '\\') return false;
  out.clear();
  add_pairs(info, out);
  return true;
}

bool read_master_list(const uint8_t* data, size_t size, std::vector<net::Address>& out) {
  std::string_view text;
  if (!marked(data, size, text) || text.substr(0, kList.size()) != kList) return false;
  // Each server is a backslash and six bytes, and the next backslash proves it whole; the
  // list's end word is too short to pass for one.
  const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
  for (size_t at = kList.size(); at + 7 < text.size(); at += 7) {
    if (text[at] != '\\' || text[at + 7] != '\\') break;
    const uint16_t port = uint16_t(bytes[at + 5] << 8 | bytes[at + 6]);
    if (port != 0) out.push_back(net::ipv4_or_sim(bytes + at + 1, port));
  }
  return true;
}

std::string plain_listed_name(std::string_view name) {
  // A mark closing on the one before it is taken with it: `^^22` is `^2` with a `^2` inside.
  std::string out;
  for (const char c : name) {
    if (c != '^' && static_cast<unsigned char>(c) > ' ' && !out.empty() && out.back() == '^')
      out.pop_back();
    else if (static_cast<unsigned char>(c) >= ' ' && static_cast<unsigned char>(c) < 127)
      out += c;
  }
  return out;
}

}  // namespace ge::gen3
