// QUAKE III ARENA'S CHANNEL: what every in-band datagram of protocol 68 carries round a message,
// on either side. No socket here: `channel_transmit` fills a datagram and `channel_process`
// reads one, so the endpoints own the sending.
//
// THE HEADER, plain little-endian bytes: a u32 sequence (bit 31 set on a PIECE of a message too
// long for one datagram); from a client, a u16 qport after it, so a server finds the client when
// a NAT moves its port; on a piece, a u16 start and a u16 length. A datagram whose first word is
// 0xFFFFFFFF is out of band, never a channel's. Nothing here is acknowledged or sent again: what
// must arrive (commands either way) rides inside the messages, repeated until the other end says
// it has it.
//
// PIECES: a message of kPieceBytes or more goes as pieces that share one sequence, each
// kPieceBytes long but the last, which is shorter (empty, when the message is an exact
// multiple: the short piece is the end mark). The first goes at once, one more at each
// `channel_next_piece`; the sequence moves on after the last. The receiver joins pieces in
// order: one that does not start where the last ended is dropped (what was joined is kept, in
// case it comes again), and a new sequence starts a new message. A message whose piece was lost
// is lost whole.
//
// RECEIVING: a sequence not newer than the last accepted is stale or a duplicate and dropped;
// `dropped` is how many were lost before an accepted one.
//
// THE MASK: each end XORs a message's bytes past its plain start (4 bytes from a server: the
// acknowledged command; 12 from a client: the server's id, the acknowledged message and command)
// with a running key, before the channel cuts it into pieces and after it joins them. The key
// starts from the connection's challenge and numbers both ends know (a server's message: its
// sequence; a client's: the server's id and the acknowledged message, read from the message), and
// each byte mixes in the next character of a command both ends hold (a server's message: the last
// command the client sent; a client's: the server command it acknowledges), over and over; a
// character above 127 or a percent sign counts as a full stop, and odd byte places shift the
// character left once. The same call masks and unmasks.
//
// ge:summary Quake III Arena's channel: the sequence, qport, a long message in pieces, the mask
// ge:keywords q3 channel netchan sequence qport fragment piece fragment-bit out-of-band dropped
// ge:keywords channel_transmit channel_process channel_next_piece mask xor challenge
// ge:keywords mask_server_message mask_client_message protocol-68
// ge:skill gen3 net
// ge:test tests/gen3_channel_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/bits.hpp"

namespace ge::gen3 {

constexpr size_t kMaxPacket = 1400;   // a datagram, at most
constexpr size_t kPieceBytes = 1300;  // a piece's message bytes
constexpr uint32_t kPieceBit = 1u << 31;
constexpr size_t kServerPlain = 4, kClientPlain = 12;  // a message's unmasked start

struct Channel {
  size_t longest = kMaxMessage;  // the longest whole message this channel sends or joins
  bool client = false;           // a client's channel writes its qport; a server's reads it
  uint16_t qport = 0;
  int32_t outgoing_sequence = 1;  // the next message's
  int32_t incoming_sequence = 0;  // the newest accepted
  int32_t dropped = 0;            // lost before the newest accepted

  std::vector<uint8_t> unsent;  // the message going out in pieces
  size_t unsent_at = 0;
  bool sending_pieces = false;

  int32_t piece_sequence = 0;   // the message being joined
  std::vector<uint8_t> joined;  // its pieces so far; after the last, the whole message

  uint64_t sent = 0, accepted = 0, stale = 0, pieces_out = 0, pieces_in = 0, pieces_lost = 0,
           refused = 0;
};

// A channel for a game whose messages run up to `longest` bytes (its `WireLimits`).
inline Channel channel_with(size_t longest) {
  Channel c;
  c.longest = longest;
  return c;
}

// One message into a datagram (`out`: kMaxPacket bytes), its length returned. A long message's
// first piece: `c.sending_pieces` then stays set until `channel_next_piece` has sent the last,
// and a caller sends nothing else on the channel meanwhile. 0 for a message past `c.longest`.
size_t channel_transmit(Channel& c, std::span<const uint8_t> message, uint8_t* out);
size_t channel_next_piece(Channel& c, uint8_t* out);

enum class ChannelRead : uint8_t {
  message,  // `message` is one, whole
  piece,    // a piece was joined; more are to come
  stale,    // old, a duplicate, or a piece out of its place
  refused,  // not a channel's datagram: too short, a piece past the datagram or the message's room
};
// One datagram read. `message` points into `datagram` or into `c.joined` and holds until the next
// call.
ChannelRead channel_process(Channel& c, std::span<const uint8_t> datagram,
                            std::span<const uint8_t>& message);

// True when a datagram is out of band (its first word 0xFFFFFFFF).
bool is_out_of_band(std::span<const uint8_t> datagram);
// The qport a client's datagram carries (after the sequence); false when too short.
bool peek_qport(std::span<const uint8_t> datagram, uint16_t& qport);

// THE MASK (above). A server's message, by either end: `sequence` the channel's for it,
// `client_command` the last command the client sent that the message acknowledges (a client
// looks it up by the message's first word, `peek_acknowledged`).
void mask_server_message(std::span<uint8_t> message, int32_t challenge, int32_t sequence,
                         std::string_view client_command);
// A client's message, by either end: `server_commands` the server commands held by sequence
// (server_message.hpp's ring, or a server's own of what it sent), a power of two of them (the
// game's `reliable_commands`), looked up by the acknowledged sequence masked to their count.
void mask_client_message(std::span<uint8_t> message, int32_t challenge,
                         std::span<const std::string> server_commands);
// The first word of a message: the command sequence it acknowledges.
int32_t peek_acknowledged(std::span<const uint8_t> message);

}  // namespace ge::gen3
