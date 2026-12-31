// QUAKE III ARENA'S CLIENT END: the kit's client end (gen3/client_end.hpp: the handshake's steps,
// messages out with moves repeated, the server's stream in, events, a recording of what it plays)
// over the game's records, its move and protocol 68. The names below are the game's for the
// kit's; the templates are instantiated in q3_net_client.cpp. A recording's blocks are what
// games/q3/client/q3_demo_dm68.hpp reads as `.dm_68`.
//
// ge:summary Quake III Arena's client end: the kit's client end over the game's records and move
// ge:keywords q3 client-end q3clientend handshake getchallenge connect primed active usercmd
// ge:keywords q3_client_record q3_client_record_stop q3recording record dm_68 mid-match
// ge:keywords packet-repeats reliable client-command server-command config-string disconnect
// ge:keywords q3_client_connect q3_client_receive q3_client_move q3_client_command protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "gen3/client_end.hpp"
#include "net/address.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

namespace shooters_edge::net {

inline constexpr int kQ3MovesHeld = ge::gen3::kMovesHeld;

using Q3ClientStage = ge::gen3::ClientStage;
using Q3ClientConfig = ge::gen3::ClientConfig;
using Q3ClientEvent = ge::gen3::ClientEvent;
using Q3Recording = ge::gen3::ClientRecording;
using Q3ClientEnd = ge::gen3::ClientEnd<Q3EndGame>;

inline const char* q3_client_stage_name(Q3ClientStage s) { return ge::gen3::client_stage_name(s); }

inline void q3_client_start(Q3ClientEnd& end, const Q3ClientConfig& config, Q3Send send) {
  ge::gen3::client_start(end, config, std::move(send));
}
inline void q3_client_connect(Q3ClientEnd& end, const ge::net::Address& server, int32_t now_ms) {
  ge::gen3::client_connect(end, server, now_ms);
}
inline void q3_client_receive(Q3ClientEnd& end, const ge::net::Address& from,
                              std::span<const uint8_t> datagram, int32_t now_ms) {
  ge::gen3::client_receive(end, from, datagram, now_ms);
}
inline void q3_client_frame(Q3ClientEnd& end, int32_t now_ms) {
  ge::gen3::client_frame(end, now_ms);
}
inline void q3_client_move(Q3ClientEnd& end, const Q3Command& move, int32_t now_ms) {
  ge::gen3::client_move(end, move, now_ms);
}
inline void q3_client_idle(Q3ClientEnd& end, int32_t now_ms) { ge::gen3::client_idle(end, now_ms); }
inline void q3_client_command(Q3ClientEnd& end, std::string_view text) {
  ge::gen3::client_command(end, text);
}
inline void q3_client_fetch(Q3ClientEnd& end, std::string_view name) {
  ge::gen3::client_fetch(end, name);
}
inline void q3_client_record(Q3ClientEnd& end) { ge::gen3::client_record(end); }
inline void q3_client_record_stop(Q3ClientEnd& end) { ge::gen3::client_record_stop(end); }
inline void q3_client_set_info(Q3ClientEnd& end, std::string_view info) {
  ge::gen3::client_set_info(end, info);
}
inline void q3_client_disconnect(Q3ClientEnd& end, int32_t now_ms) {
  ge::gen3::client_disconnect(end, now_ms);
}

}  // namespace shooters_edge::net
