// ge:summary Return to Castle Wolfenstein's asks and answers for the engine's server list
// ge:keywords rtcw server-list getstatus getservers master rtcw_query match-kind roster
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#include "shooters_edge/rtcw/net/rtcw_list.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/browse.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "net/packet.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::net {
namespace {

namespace g3 = ge::gen3;
namespace gn = ge::net;

size_t put(const std::string& words, uint8_t* out, size_t cap) {
  const auto packet = g3::oob_text(words);
  if (packet.size() > cap) return 0;
  std::copy(packet.begin(), packet.end(), out);
  return packet.size();
}

// What a connectionless datagram says; empty for any other.
std::string_view said(const uint8_t* data, size_t size) {
  constexpr size_t kMark = 4;
  if (size <= kMark || !std::all_of(data, data + kMark, [](uint8_t b) { return b == 0xff; }))
    return {};
  return std::string_view(reinterpret_cast<const char*>(data), size).substr(kMark);
}

std::string kind_of(int32_t game_type) {
  switch (game_type) {
    case 5:
      return "objective";
    case 6:
      return "stopwatch";
    case 7:
      return "checkpoint";
    case 8:
      return "capture-hold";
    default:
      return {};
  }
}

// The info text's pairs in their order: every other piece between its strokes is a key.
void split_pairs(std::string_view info, gn::ServerInfo& out) {
  std::string key;
  bool value = false;
  info.remove_prefix(1);
  while (true) {
    const std::string_view piece = info.substr(0, info.find('\\'));
    if (value) out.keys.emplace_back(std::exchange(key, {}), piece);
    if (!value) key = piece;
    value = !value;
    if (piece.size() == info.size()) return;
    info.remove_prefix(piece.size() + 1);
  }
}

bool read_status(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  std::string info;
  std::vector<g3::BrowsePlayer> in;
  if (!g3::read_status_answer(said(data, size), info, in) || !info.starts_with('\\')) return false;
  out = {};
  split_pairs(info, out);
  const auto of = [&info](std::string_view key) { return g3::info_get(info, key); };
  const auto number = [&of](std::string_view key) { return g3::read_int(of(key)); };
  out.name = of("sv_hostname");
  out.map = of("mapname");
  out.mode = kind_of(number("g_gametype"));
  out.max_players = number("sv_maxclients");
  out.locked = number("g_needpass") != 0;
  // The base folder is no mod; the program's own name for itself is not one either.
  for (const std::string_view key : {"gamename", "game"})
    if (const std::string folder = of(key); !folder.empty())
      out.game = folder == "main" || folder == "wolfmp" ? std::string() : folder;
  for (const g3::BrowsePlayer& p : in) {
    gn::ServerPlayer& one = out.roster.emplace_back();
    one.name = p.name;
    one.frags = p.score;
    one.ping_ms = p.ping;
  }
  out.players = int(in.size());
  return true;
}

// After the answer's word come the servers, a stroke before each; what follows the last whole one
// (the end's word, or nothing) begins with a stroke too, which tells a whole one from a cut one.
bool read_master(const uint8_t* data, size_t size, std::vector<gn::Address>& out) {
  constexpr std::string_view kWord = "getserversResponse";
  constexpr size_t kPiece = 7;  // the stroke, the address, the port with its high byte first
  std::string_view left = said(data, size);
  if (!left.starts_with(kWord)) return false;
  left.remove_prefix(kWord.size());
  for (; left.size() > kPiece && left[0] == '\\' && left[kPiece] == '\\';
       left.remove_prefix(kPiece)) {
    uint8_t piece[kPiece];
    std::copy_n(left.begin(), kPiece, piece);
    if (const auto port = uint16_t(piece[5] * 256 + piece[6]); port > 0)
      out.push_back(gn::ipv4_or_sim(piece + 1, port));
  }
  return true;
}

}  // namespace

gn::ServerQuery rtcw_query() {
  return {.status = [](uint8_t* out, size_t cap) { return put("getstatus", out, cap); },
          .read_status = &read_status,
          .master =
              [](uint8_t* out, size_t cap) {
                const int32_t protocol =
                    ge::classic::rtcw_protocol(ge::classic::RtcwRelease::kMulti);
                return put("getservers " + std::to_string(protocol) + " empty full", out, cap);
              },
          .read_master = &read_master,
          .protocol = gn::protocol_id("shooters_edge", 1),
          .listing = listing_protocol("rtcw")};
}

}  // namespace shooters_edge::net
