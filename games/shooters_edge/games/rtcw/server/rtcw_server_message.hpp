// RETURN TO CASTLE WOLFENSTEIN'S SERVER MESSAGES: the kit's server messages
// (gen3/server_message.hpp) over the game's records (games/rtcw/defs/rtcw_state.hpp) and their
// deltas (rtcw_delta.hpp), one set of records per release. Each block of a recording holds one such
// message.
//
// THE PATTERN FOR A GAME ON THE KIT. A game hands the kit a `Records` struct (its entity and
// player state types, the entity number's width, the four delta functions) and, when its wire is
// wider than the kit's defaults, `kLimits`: this game keeps 2048 config strings, holds 256 reliable
// commands and sends messages of up to 32768 bytes. The kit's templates are instantiated for each
// records struct in one file (rtcw_server_message.cpp); everyone else includes this header and
// names the aliases below.
//
// ge:summary Return to Castle Wolfenstein's server messages: the kit's stream over its records
// ge:keywords rtcw server-message rtcwsprecords rtcwmprecords rtcw_read_server_message
// ge:keywords rtcw_write_snapshot rtcw_write_game_state wire-limits dm_49 dm_60 protocol-49
// ge:keywords protocol-60 records-struct
// ge:skill net shooter
// ge:test tests/rtcw_server_message_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "gen3/server_message.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_delta.hpp"

namespace shooters_edge::net {

// The wire's limits both releases keep.
inline constexpr ge::gen3::WireLimits kRtcwWireLimits = {2048, 256, 32768};

// One release's records, as the kit's server messages take them.
template <RtcwRelease kRelease>
struct RtcwRecords {
  using Entity = RtcwEntityState;
  using Player = RtcwPlayerState;
  static constexpr RtcwRelease kReleaseOf = kRelease;
  static constexpr int kEntityBits = kRtcwEntityBits;
  static constexpr ge::gen3::WireLimits kLimits = kRtcwWireLimits;
  static void write_entity(ge::gen3::BitWriter& w, const Entity& from, const Entity* to,
                           bool force) {
    rtcw_write_entity(kRelease, w, from, to, force);
  }
  static bool read_entity(ge::gen3::BitReader& r, const Entity& from, Entity& to, int number) {
    return rtcw_read_entity(kRelease, r, from, to, number);
  }
  static void write_player(ge::gen3::BitWriter& w, const Player* from, const Player& to) {
    rtcw_write_player(kRelease, w, from, to);
  }
  static void read_player(ge::gen3::BitReader& r, const Player* from, Player& to) {
    rtcw_read_player(kRelease, r, from, to);
  }
};
using RtcwSpRecords = RtcwRecords<RtcwRelease::kSingle>;
using RtcwMpRecords = RtcwRecords<RtcwRelease::kMulti>;
static_assert(ge::gen3::kMaxEntitiesOf<RtcwSpRecords> == kRtcwMaxEntities);
static_assert(ge::gen3::kEntityNoneOf<RtcwSpRecords> == kRtcwEntityNone);

template <class R>
using RtcwGameState = ge::gen3::GameState<R>;
template <class R>
using RtcwServerStream = ge::gen3::ServerStream<R>;
template <class R>
using RtcwSnapshotOut = ge::gen3::SnapshotOut<R>;

// The kit's reader and writers for the game's records (instantiated in rtcw_server_message.cpp
// for both releases).
template <class R>
bool rtcw_read_server_message(RtcwServerStream<R>& stream, int32_t sequence,
                              std::span<const uint8_t> message, ge::gen3::MessageNews& news,
                              std::string& error) {
  return ge::gen3::read_server_message(stream, sequence, message, news, error);
}
template <class R>
void rtcw_write_game_state(ge::gen3::BitWriter& w, const RtcwGameState<R>& game) {
  ge::gen3::write_game_state(w, game);
}
template <class R>
void rtcw_write_snapshot(ge::gen3::BitWriter& w, const RtcwSnapshotOut<R>& to,
                         const RtcwSnapshotOut<R>* from, int frames_back,
                         std::span<const RtcwEntityState> baselines) {
  ge::gen3::write_snapshot<R>(w, to, from, frames_back, baselines);
}

}  // namespace shooters_edge::net
