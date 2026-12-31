// QUAKE III ARENA'S SERVER MESSAGES: the shared server messages (gen3/server_message.hpp) over
// Quake III Arena's records, its entity and player states and their delta codecs (q3_delta.hpp).
// Each block of a `.dm_68` recording holds one such message.
//
// ge:summary Quake III Arena's server messages: the shared stream and writers over its records
// ge:keywords q3 server-message q3serverstream q3_read_server_message q3_write_snapshot
// ge:keywords q3_player_of team-arena-stats stat-places armour-misread
// ge:keywords q3_write_game_state q3_take_string_command q3records dm_68 protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_server_message_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "gen3/server_message.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/net/q3_delta.hpp"

namespace shooters_edge::net {

constexpr int kQ3Protocol = 68;

// The config strings every game on the wire has, in Quake III Arena's table.
constexpr int kQ3CsServerInfo = ge::gen3::kCsServerInfo, kQ3CsSystemInfo = ge::gen3::kCsSystemInfo;

// Quake III Arena's records, as the shared server messages take them.
struct Q3Records {
  using Entity = Q3EntityState;
  using Player = Q3PlayerState;
  static constexpr int kEntityBits = kQ3EntityBits;
  static void write_entity(ge::gen3::BitWriter& w, const Entity& from, const Entity* to,
                           bool force) {
    q3_write_entity(w, from, to, force);
  }
  static bool read_entity(ge::gen3::BitReader& r, const Entity& from, Entity& to, int number) {
    return q3_read_entity(r, from, to, number);
  }
  static void write_player(ge::gen3::BitWriter& w, const Player* from, const Player& to) {
    q3_write_player(w, from, to);
  }
  static void read_player(ge::gen3::BitReader& r, const Player* from, Player& to) {
    q3_read_player(r, from, to);
  }
};
static_assert(ge::gen3::kMaxEntitiesOf<Q3Records> == kQ3MaxEntities);
static_assert(ge::gen3::kEntityNoneOf<Q3Records> == kQ3EntityNone);

using Q3GameState = ge::gen3::GameState<Q3Records>;
using Q3Snapshot = ge::gen3::Snapshot<Q3Records>;
using Q3ServerStream = ge::gen3::ServerStream<Q3Records>;
using Q3SnapshotOut = ge::gen3::SnapshotOut<Q3Records>;
using Q3MessageNews = ge::gen3::MessageNews;
using Q3DownloadBlock = ge::gen3::DownloadBlock;

// The shared reader and writers for Quake III Arena's records (instantiated in
// q3_server_message.cpp).
inline bool q3_read_server_message(Q3ServerStream& stream, int32_t sequence,
                                   std::span<const uint8_t> message, Q3MessageNews& news,
                                   std::string& error) {
  return ge::gen3::read_server_message(stream, sequence, message, news, error);
}
inline int q3_take_string_command(Q3GameState& game, std::string& pieces, std::string& text) {
  return ge::gen3::take_string_command(game.strings, pieces, text);
}
inline void q3_write_game_state(ge::gen3::BitWriter& w, const Q3GameState& game) {
  ge::gen3::write_game_state(w, game);
}
inline void q3_write_server_command(ge::gen3::BitWriter& w, int32_t sequence,
                                    std::string_view text) {
  ge::gen3::write_server_command(w, sequence, text);
}
inline void q3_write_snapshot(ge::gen3::BitWriter& w, const Q3SnapshotOut& to,
                              const Q3SnapshotOut* from, int frames_back,
                              std::span<const Q3EntityState> baselines) {
  ge::gen3::write_snapshot<Q3Records>(w, to, from, frames_back, baselines);
}
inline bool q3_rewrite_server_message(const Q3ServerStream& stream, const Q3MessageNews& news,
                                      ge::gen3::BitWriter& w) {
  return ge::gen3::rewrite_server_message(stream, news, w);
}

// The newest snapshot's player with its numbers in our places (defs/q3_defs.hpp's `Q3Stat`). Team
// Arena's server sends the persistent power third and every later number one place on; read raw,
// the weapons owned would be the armour. Every reader of a snapshot's player but the pack's own
// hosted client goes through this.
Q3PlayerState q3_player_of(const Q3ServerStream& stream);

// The same swap the other way, as a server of Team Arena's rules sends it.
void q3_player_to_team_arena(Q3PlayerState& player);

}  // namespace shooters_edge::net
