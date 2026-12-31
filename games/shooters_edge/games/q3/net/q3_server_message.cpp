// The shared server messages' templates instantiated for Quake III Arena's records, and a
// snapshot's player read with its numbers in our places whichever game's order the server sends
// them in.
//
// ge:summary Quake III Arena's server messages: the shared templates instantiated for its records
// ge:keywords q3_player_of team-arena-stats q3 server-message instantiate q3records
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_server_message_test.cpp
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

#include <algorithm>

#include "gen3/server_message_impl.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"

using shooters_edge::net::Q3Records;

template bool ge::gen3::read_server_message<Q3Records>(ge::gen3::ServerStream<Q3Records>&, int32_t,
                                                       std::span<const uint8_t>,
                                                       ge::gen3::MessageNews&, std::string&);
template void ge::gen3::write_game_state<Q3Records>(ge::gen3::BitWriter&,
                                                    const ge::gen3::GameState<Q3Records>&);
template void ge::gen3::write_snapshot<Q3Records>(ge::gen3::BitWriter&,
                                                  const ge::gen3::SnapshotOut<Q3Records>&,
                                                  const ge::gen3::SnapshotOut<Q3Records>*, int,
                                                  std::span<const Q3Records::Entity>);
template bool ge::gen3::rewrite_server_message<Q3Records>(const ge::gen3::ServerStream<Q3Records>&,
                                                          const ge::gen3::MessageNews&,
                                                          ge::gen3::BitWriter&);

namespace shooters_edge::net {

namespace {

// Where Team Arena's order puts the persistent power, and where ours does (`Q3Stat`).
constexpr int kTheirPower = 2, kOurPower = ge::classic::kQ3StatPersistent;

}  // namespace

Q3PlayerState q3_player_of(const Q3ServerStream& stream) {
  Q3PlayerState player = stream.newest.player;
  const std::string& system = stream.game.strings[static_cast<size_t>(kQ3CsSystemInfo)];
  if (q3_team_arena_folder(ge::gen3::info_get(system, "fs_game")))
    std::rotate(player.stats + kTheirPower, player.stats + kTheirPower + 1,
                player.stats + kOurPower + 1);
  return player;
}

void q3_player_to_team_arena(Q3PlayerState& player) {
  std::rotate(player.stats + kTheirPower, player.stats + kOurPower, player.stats + kOurPower + 1);
}

}  // namespace shooters_edge::net
