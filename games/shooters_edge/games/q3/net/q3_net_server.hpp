// QUAKE III ARENA'S SERVER END: the kit's server end (gen3/server_end.hpp: the handshake, slots,
// the game state, commands until acknowledged, snapshots as deltas, client messages into events)
// over the game's records, its move, protocol 68, its 64 seats, its single-player game type and
// its own packs. The names below are the game's for the kit's; the templates are instantiated in
// q3_net_server.cpp.
//
// ge:summary Quake III Arena's server end: the kit's server end over the game's records and move
// ge:keywords q3 server-end q3serverend handshake challenge connect slot zombie primed active
// ge:keywords gamestate snapshot delta-base reliable server-command usercmd events rate snaps
// ge:keywords q3_server_receive q3_server_snapshot q3_server_command q3_server_drop protocol-68
// ge:keywords single-player-local q3_this_machine q3endgame
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/server_end.hpp"
#include "net/address.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

namespace shooters_edge::net {

// What the kit's server and client ends need of Quake III Arena (gen3/server_end.hpp and
// client_end.hpp say each).
struct Q3EndGame {
  using Records = Q3Records;
  using Command = Q3Command;
  static constexpr int kProtocol = kQ3Protocol;
  static constexpr int kMaxClients = ge::classic::kQ3MaxClients;
  static constexpr int kSinglePlayerGame = ge::classic::kQ3GameSinglePlayer;
  static bool stock_pack(std::string_view bare) { return q3_stock_pack(bare); }
  static void read_command_keyed(ge::gen3::BitReader& r, uint32_t key, const Command& from,
                                 Command& to) {
    q3_read_command_keyed(r, key, from, to);
  }
  static void write_command_keyed(ge::gen3::BitWriter& w, uint32_t key, const Command& from,
                                  const Command& to) {
    q3_write_command_keyed(w, key, from, to);
  }
};

inline constexpr int kQ3Challenges = ge::gen3::kChallenges;
inline constexpr int kQ3SnapshotEntities = ge::gen3::kSnapshotEntities;
inline constexpr size_t kQ3RconPacket = ge::gen3::kRconPacket;

using Q3SlotState = ge::gen3::SlotState;
using Q3ServerConfig = ge::gen3::ServerConfig;
using Q3RconAsk = ge::gen3::RconAsk;
using Q3Send = ge::gen3::Send;
using Q3ServerEvent = ge::gen3::ServerEvent<Q3EndGame>;
using Q3SentFrame = ge::gen3::SentFrame<Q3Records>;
using Q3ServerSlot = ge::gen3::ServerSlot<Q3EndGame>;
using Q3ServerEnd = ge::gen3::ServerEnd<Q3EndGame>;

inline const char* q3_slot_state_name(Q3SlotState s) { return ge::gen3::slot_state_name(s); }
inline bool q3_this_machine(const ge::net::Address& a) { return ge::gen3::this_machine(a); }

inline void q3_server_rcon_answer(Q3ServerEnd& end, const ge::net::Address& to,
                                  std::string_view text) {
  ge::gen3::server_rcon_answer(end, to, text);
}
inline void q3_server_start(Q3ServerEnd& end, const Q3ServerConfig& config, Q3Send send) {
  ge::gen3::server_start(end, config, std::move(send));
}
inline bool q3_server_set_seats(Q3ServerEnd& end, int seats, std::string& error) {
  return ge::gen3::server_set_seats(end, seats, error);
}
inline void q3_server_level(Q3ServerEnd& end, int32_t server_id) {
  ge::gen3::server_level(end, server_id);
}
inline void q3_server_restart(Q3ServerEnd& end, int32_t server_id) {
  ge::gen3::server_restart(end, server_id);
}
inline ge::gen3::BrowseFacts q3_server_browse_facts(const Q3ServerEnd& end) {
  return ge::gen3::server_browse_facts(end);
}
inline void q3_server_receive(Q3ServerEnd& end, const ge::net::Address& from,
                              std::span<const uint8_t> datagram, int32_t now_ms) {
  ge::gen3::server_receive(end, from, datagram, now_ms);
}
inline void q3_server_frame(Q3ServerEnd& end, int32_t now_ms) {
  ge::gen3::server_frame(end, now_ms);
}
inline bool q3_server_snapshot_due(const Q3ServerEnd& end, int slot, int32_t now_ms) {
  return ge::gen3::server_snapshot_due(end, slot, now_ms);
}
inline void q3_server_snapshot(Q3ServerEnd& end, int slot, const Q3SnapshotOut& snap,
                               int32_t now_ms) {
  ge::gen3::server_snapshot(end, slot, snap, now_ms);
}
inline void q3_server_command(Q3ServerEnd& end, int slot, std::string_view text) {
  ge::gen3::server_command(end, slot, text);
}
inline void q3_server_set_string(Q3ServerEnd& end, int index, std::string_view value,
                                 uint64_t not_to = 0) {
  ge::gen3::server_set_string(end, index, value, not_to);
}
inline void q3_server_drop(Q3ServerEnd& end, int slot, std::string_view reason) {
  ge::gen3::server_drop(end, slot, reason);
}

}  // namespace shooters_edge::net
