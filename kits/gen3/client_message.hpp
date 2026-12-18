// CLIENT MESSAGES: what a client sends its server in band. A message is a bit stream (bits.hpp):
//
//   the server's id as the client knows it (32)       which run of the level the client is in
//   the newest server message it has (32)             the snapshot a delta may start from
//   the newest server command it has (32)             everything up to it need not be repeated
//   COMMANDS, each: a byte, its sequence (32), a string
//   MOVES: a byte (deltas wanted, or not), a count (a byte, 1 to 32), that many commands
//   the END byte
//
// THE THREE NUMBERS that open it stay unmasked on the wire (channel.hpp's mask keys on them).
//
// COMMANDS are a client's reliable words (`userinfo "..."`, `disconnect`, a chat line): each has
// the next sequence, and a client repeats every one the server has not acknowledged. A server
// takes the one after the last it took, skips repeats, and treats a gap as a broken link.
//
// MOVES are the client's newest frames' wishes, oldest first, each a KEYED delta from the one
// before (the game's command codec over delta.hpp), the first from zeros. A client sends the last
// few again in every message so a lost message loses no move; a server skips those it has by their
// time. The first byte says whether the server may send its next snapshot as a delta from the
// message acknowledged.
//
// THE KEY of a message's moves is worked out alike by both ends: the level's checksum feed (the
// game state's), XOR the server message acknowledged, XOR a hash of the server command
// acknowledged (its first 32 characters). A message tampered with or misread reads as nonsense
// moves, never as another message's.
//
// THE MOVES go through the game's own command codec (its command record differs): the game hands
// its keyed writer or reader to `write_client_moves` and `read_client_moves`.
//
// ge:summary Client messages: acknowledgements, client commands, keyed moves, step readers
// ge:keywords client-message clc usercmd move move-no-delta client-command reliable acknowledge
// ge:keywords server-id key hash-key checksum-feed write_client_head read_client_head
// ge:keywords write_client_moves read_client_moves move_key wire_text
// ge:skill gen3 net
// ge:test tests/gen3_client_message_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "gen3/bits.hpp"

namespace ge::gen3 {

constexpr uint8_t kClcNop = 1, kClcMove = 2, kClcMoveNoDelta = 3, kClcCommand = 4, kClcEnd = 5;
constexpr int kMovesAMessage = 32;  // the most moves one message carries

// A command as either end keeps it once it is to be sent: what the wire will carry and the other
// end will read (a string's room at most; a byte above 127 or a percent sign as a full stop).
// The key above and the channel's mask are worked out from what each end holds, so both must
// hold the same text.
std::string wire_text(std::string_view text);

// The hash of a command's first `most` characters (§ THE KEY).
int32_t hash_key(std::string_view text, int most = 32);
// A message's key for its moves.
uint32_t move_key(int32_t checksum_feed, int32_t message_acknowledged,
                  std::string_view server_command);

struct ClientHead {
  int32_t server_id = 0;
  int32_t message_acknowledged = 0;
  int32_t command_acknowledged = 0;
};

// WRITING, in the message's order; `write_client_end` closes it.
void write_client_head(BitWriter& w, const ClientHead& head);
void write_client_command(BitWriter& w, int32_t sequence, std::string_view text);
// `moves` oldest first (1 to kMovesAMessage of them, the newest kept; nothing is written for
// none), each by `write_keyed(w, key, from, to)`, the game's keyed command writer.
template <class Command, class WriteKeyed>
void write_client_moves(BitWriter& w, bool delta, uint32_t key, std::span<const Command> moves,
                        WriteKeyed write_keyed) {
  if (moves.empty()) return;
  if (moves.size() > size_t(kMovesAMessage)) moves = moves.last(size_t(kMovesAMessage));
  w.write_byte(delta ? kClcMove : kClcMoveNoDelta);
  w.write_byte(int(moves.size()));
  Command from = {};
  for (const Command& move : moves) {
    write_keyed(w, key, from, move);
    from = move;
  }
}
void write_client_end(BitWriter& w);

// READING, a server's side, step by step: what it does next depends on what each step read.
void read_client_head(BitReader& r, ClientHead& head);
// The next operation's byte, or -1 past the message's end.
int read_client_op(BitReader& r);
void read_client_command(BitReader& r, int32_t& sequence, std::string& text);
// The moves after a move byte into `moves` (room for kMovesAMessage), oldest first, each by
// `read_keyed(r, key, from, to)`. The count, or 0 for a count the protocol does not allow (the
// message's rest is then not to be read).
template <class Command, class ReadKeyed>
int read_client_moves(BitReader& r, uint32_t key, std::span<Command> moves, ReadKeyed read_keyed) {
  const int count = r.read_byte();
  if (count < 1 || count > kMovesAMessage || size_t(count) > moves.size()) return 0;
  Command from = {};
  for (int i = 0; i < count; i++) {
    read_keyed(r, key, from, moves[size_t(i)]);
    from = moves[size_t(i)];
  }
  return count;
}

}  // namespace ge::gen3
