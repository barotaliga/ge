// QUAKE III ARENA'S CLIENT MESSAGES: the kit's message (gen3/client_message.hpp) with the game's
// moves, each a keyed delta of its command record (q3_delta.hpp).
//
// ge:summary Quake III Arena's client messages: its command record's moves over the kit's message
// ge:keywords q3 client-message usercmd moves keyed q3_write_client_moves q3_read_client_moves
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_client_message_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/client_message.hpp"
#include "shooters_edge/games/q3/net/q3_delta.hpp"

namespace shooters_edge::net {

inline void q3_write_client_moves(ge::gen3::BitWriter& w, bool delta, uint32_t key,
                                  std::span<const Q3Command> moves) {
  ge::gen3::write_client_moves(w, delta, key, moves, q3_write_command_keyed);
}

inline int q3_read_client_moves(ge::gen3::BitReader& r, uint32_t key, std::span<Q3Command> moves) {
  return ge::gen3::read_client_moves(r, key, moves, q3_read_command_keyed);
}

}  // namespace shooters_edge::net
