// QUAKE III ARENA'S CLIENT MESSAGES: what a client sends its server in band. A message is a bit
// stream (q3_bits.hpp):
//
//   the server's id as the client knows it (32)       which run of the level the client is in
//   the newest server message it has (32)             the snapshot a delta may start from
//   the newest server command it has (32)             everything up to it need not be repeated
//   COMMANDS, each: a byte, its sequence (32), a string
//   MOVES: a byte (deltas wanted, or not), a count (a byte, 1 to 32), that many commands
//   the END byte
//
// THE THREE NUMBERS that open it stay unmasked on the wire (q3_channel.hpp's mask keys on them).
//
// COMMANDS are a client's reliable words (`userinfo "..."`, `disconnect`, a chat line): each has
// the next sequence, and a client repeats every one the server has not acknowledged. A server
// takes the one after the last it took, skips repeats, and treats a gap as a broken link.
//
// MOVES are the client's newest frames' wishes, oldest first, each a KEYED delta from the one
// before (q3_delta.hpp), the first from zeros. A client sends the last few again in every message
// so a lost message loses no move; a server skips those it has by their time. The first byte
// says whether the server may send its next snapshot as a delta from the message acknowledged.
//
// THE KEY of a message's moves is worked out alike by both ends: the level's checksum feed (the
// game state's), XOR the server message acknowledged, XOR a hash of the server command
// acknowledged (its first 32 characters). A message tampered with or misread reads as nonsense
// moves, never as another message's.
//
// ge:summary Quake III Arena's client messages: acknowledgements, client commands, keyed moves,
// ge:summary written and read step by step
// ge:keywords q3 client-message clc usercmd move move-no-delta client-command reliable
// ge:keywords acknowledge server-id key hash-key checksum-feed q3_write_client_message
// ge:keywords q3_read_client_head q3_read_client_moves q3_move_key q3_wire_text protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_client_message_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "gen3/bits.hpp"
#include "shooters_edge/q3/server/q3_delta.hpp"

namespace shooters_edge::net {

constexpr uint8_t kQ3ClcNop = 1, kQ3ClcMove = 2, kQ3ClcMoveNoDelta = 3, kQ3ClcCommand = 4,
                  kQ3ClcEnd = 5;
constexpr int kQ3MovesAMessage = 32;  // the most moves one message carries

// A command as either end keeps it once it is to be sent: what the wire will carry and the other
// end will read (a string's room at most; a byte above 127 or a percent sign as a full stop).
// The key above and the channel's mask are worked out from what each end holds, so both must
// hold the same text.
std::string q3_wire_text(std::string_view text);

// The hash of a command's first `most` characters (§ THE KEY).
int32_t q3_hash_key(std::string_view text, int most = 32);
// A message's key for its moves.
uint32_t q3_move_key(int32_t checksum_feed, int32_t message_acknowledged,
                     std::string_view server_command);

struct Q3ClientHead {
  int32_t server_id = 0;
  int32_t message_acknowledged = 0;
  int32_t command_acknowledged = 0;
};

// WRITING, in the message's order; `q3_write_client_end` closes it.
void q3_write_client_head(ge::gen3::BitWriter& w, const Q3ClientHead& head);
void q3_write_client_command(ge::gen3::BitWriter& w, int32_t sequence, std::string_view text);
// `moves` oldest first (1 to kQ3MovesAMessage of them; nothing is written for none).
void q3_write_client_moves(ge::gen3::BitWriter& w, bool delta, uint32_t key,
                           std::span<const Q3Command> moves);
void q3_write_client_end(ge::gen3::BitWriter& w);

// READING, a server's side, step by step: what it does next depends on what each step read.
void q3_read_client_head(ge::gen3::BitReader& r, Q3ClientHead& head);
// The next operation's byte, or -1 past the message's end.
int q3_read_client_op(ge::gen3::BitReader& r);
void q3_read_client_command(ge::gen3::BitReader& r, int32_t& sequence, std::string& text);
// The moves after a move byte into `moves` (room for kQ3MovesAMessage), oldest first. The count,
// or 0 for a count the protocol does not allow (the message's rest is then not to be read).
int q3_read_client_moves(ge::gen3::BitReader& r, uint32_t key, std::span<Q3Command> moves);

}  // namespace shooters_edge::net
