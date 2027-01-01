// The scripted Quake II client, the parts its files share: its limits, its sends and the
// calls one file makes into another. Not part of the public API (q2_client.hpp).
//
// ge:summary The scripted Quake II client: the helpers and cross-file calls of q2_client*.cpp
// ge:keywords q2-client client-helpers
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iterator>
#include <string_view>
#include <utility>

#include "net/voice_trial.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q2/net/q2_fetch.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/net/ge_ext.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/voice_route.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {
namespace cl = shooters_edge::client;
namespace wd = ge::classic::content;

namespace detail::q2_client {
constexpr double kRetry = 1.0;  // s between connectionless retries, and keep-alives in the signon
constexpr size_t kKept = 256;   // stuffed lines and prints kept
constexpr double kQ2QuietClassicS =
    0.05;  // through the node: a classic packet with nothing to carry, s

inline void send_raw(Q2ClientEnd& c, const uint8_t* data, size_t size) {
  gn::transport_send(*c.transport, c.server, data, size, static_cast<int64_t>(c.now * 1e6));
  c.bytes_out += static_cast<int64_t>(size);
}

inline void send_oob(Q2ClientEnd& c, const std::string& text) {
  const std::vector<uint8_t> b = q2_oob(text);
  send_raw(c, b.data(), b.size());
}

void tick_body(Q2ClientEnd& c, int64_t now_us);
std::string userinfo_of(const Q2ClientEnd& c);
uint16_t qport_of(const Q2ClientEnd& c);
int choose_protocol(int asked, const std::vector<std::string>& w);
int msglen_of(const Q2ClientConfig& cfg);
void send_connect(Q2ClientEnd& c);
void send_setting(Q2ClientEnd& c, int index, int value);
void connected(Q2ClientEnd& c, int chan);
void read_oob(Q2ClientEnd& c, const uint8_t* data, size_t size);
bool lacks(Q2ClientEnd& c, const std::string& path);
bool wanted(Q2ClientEnd& c, const std::string& path);
void queue_fetch(Q2ClientEnd& c, const std::string& path);
std::vector<uint8_t> held_file(const Q2ClientEnd& c, const std::string& path);
void queue_next_stage(Q2ClientEnd& c);
void queue_level(Q2ClientEnd& c);
void take_map_pack(Q2ClientEnd& c, const std::string& name, const std::vector<uint8_t>& bytes);
// The map come from the server's map repositories (or not), then the level's own fetch.
void take_map_repo(Q2ClientEnd& c);
void fetch_level(Q2ClientEnd& c);
// The level's map in the version the server plays (q2_client_maps.cpp): chosen among the copies
// held or wanted; taken when `path` came and is it (true: handled, nothing else keeps it); the
// player's map sites asked for a map that did not come (true: `begin` waits on them, or the join
// is over); and their answer.
std::string level_map(Q2ClientEnd& c);
bool version_right(Q2ClientEnd& c, std::span<const uint8_t> bsp);
void choose_map_version(Q2ClientEnd& c);
bool take_version(Q2ClientEnd& c, const std::string& path, const std::vector<uint8_t>& bytes);
bool map_still_lacked(Q2ClientEnd& c);
void next_fetch(Q2ClientEnd& c);
void start_fetch(Q2ClientEnd& c, const std::string& begin);
std::string files_left(const Q2ClientEnd& c);
void take_downloads(Q2ClientEnd& c);
void step_http(Q2ClientEnd& c);
std::string expand_settings(const Q2ClientEnd& c, const std::string& line);
void run_stuffed(Q2ClientEnd& c);
void read_payload(Q2ClientEnd& c, const uint8_t* data, size_t size);
void speak(Q2ClientEnd& c, gn::Writer& w, int samples);
bool batch_due(const Q2ClientEnd& c);
void send_packet(Q2ClientEnd& c, int64_t now_us);
bool open_reached(Q2ClientEnd& c, const gn::ConnectToken* token);

}  // namespace detail::q2_client

}  // namespace shooters_edge::net
