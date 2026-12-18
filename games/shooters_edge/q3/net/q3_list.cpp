// ge:summary Quake III Arena's status and master asks for the engine's server list
// ge:keywords q3 server-list getstatus getservers master q3_query mode roster
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_browse_test.cpp
#include "shooters_edge/q3/net/q3_list.hpp"

#include <cstring>
#include <string>
#include <string_view>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "net/packet.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"

namespace shooters_edge::net {
namespace {

namespace gn = ge::net;

constexpr std::string_view kMark("\xff\xff\xff\xff", 4);
constexpr std::string_view kList = "getserversResponse";

size_t ask(std::string_view words, uint8_t* out, size_t cap) {
  if (kMark.size() + words.size() > cap) return 0;
  std::memcpy(out, kMark.data(), kMark.size());
  std::memcpy(out + kMark.size(), words.data(), words.size());
  return kMark.size() + words.size();
}

// The datagram's text past its mark, or false for one that has none.
bool marked(const uint8_t* data, size_t size, std::string_view& text) {
  if (size < kMark.size() || std::memcmp(data, kMark.data(), kMark.size()) != 0) return false;
  text = {reinterpret_cast<const char*>(data) + kMark.size(), size - kMark.size()};
  return true;
}

const char* mode_of(int game_type) {
  static constexpr const char* kModes[] = {"ffa", "duel",    "single",   "team",
                                           "ctf", "oneflag", "overload", "harvester"};
  return game_type >= 0 && game_type < 8 ? kModes[game_type] : "";
}

}  // namespace

size_t q3_status_query(uint8_t* out, size_t cap) { return ask("getstatus", out, cap); }

bool q3_read_status(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  std::string_view text;
  std::string info;
  std::vector<ge::gen3::BrowsePlayer> players;
  if (!marked(data, size, text) || !ge::gen3::read_status_answer(text, info, players)) return false;
  if (info.empty() || info[0] != '\\') return false;
  out = gn::ServerInfo{};
  // Every pair, in the server's order.
  for (size_t at = 1; at <= info.size();) {
    const size_t mid = info.find('\\', at);
    if (mid == info.npos) break;
    const size_t end = std::min(info.find('\\', mid + 1), info.size());
    out.keys.emplace_back(info.substr(at, mid - at), info.substr(mid + 1, end - mid - 1));
    at = end + 1;
  }
  out.name = ge::gen3::packet_info_value(info, "sv_hostname");
  out.map = ge::gen3::packet_info_value(info, "mapname");
  out.game = ge::gen3::packet_info_value(info, "game");
  // A mod names itself in `gamename` when its server does not say the folder.
  if (out.game.empty()) out.game = ge::gen3::packet_info_value(info, "gamename");
  if (out.game == "baseq3") out.game.clear();
  out.mode = mode_of(ge::gen3::read_int(ge::gen3::packet_info_value(info, "g_gametype")));
  out.max_players = ge::gen3::read_int(ge::gen3::packet_info_value(info, "sv_maxclients"));
  out.locked = ge::gen3::packet_info_value(info, "g_needpass") == "1";
  for (ge::gen3::BrowsePlayer& p : players) {
    gn::ServerPlayer one;
    one.name = std::move(p.name);
    one.frags = p.score;
    one.ping_ms = p.ping;
    out.roster.push_back(std::move(one));
  }
  out.players = int(out.roster.size());
  return true;
}

size_t q3_master_query(uint8_t* out, size_t cap) {
  return ask("getservers 68 empty full", out, cap);
}

bool q3_read_master(const uint8_t* data, size_t size, std::vector<gn::Address>& out) {
  std::string_view text;
  if (!marked(data, size, text) || text.substr(0, kList.size()) != kList) return false;
  // Each server is a backslash and six bytes, and the next backslash proves it whole; the
  // list's end word is too short to pass for one.
  const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
  for (size_t at = kList.size(); at + 7 < text.size(); at += 7) {
    if (text[at] != '\\' || text[at + 7] != '\\') break;
    const uint16_t port = uint16_t(bytes[at + 5] << 8 | bytes[at + 6]);
    if (port != 0) out.push_back(gn::ipv4_or_sim(bytes + at + 1, port));
  }
  return true;
}

gn::ServerQuery q3_query() {
  gn::ServerQuery q;
  q.status = q3_status_query;
  q.read_status = q3_read_status;
  q.master = q3_master_query;
  q.read_master = q3_read_master;
  q.protocol = gn::protocol_id("shooters_edge", 1);  // our servers' beats (sv_master)
  q.listing = listing_protocol("q3");                // the rendezvous's list (sv_rendezvous)
  return q;
}

}  // namespace shooters_edge::net
