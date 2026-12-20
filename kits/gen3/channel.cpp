// The channel's datagrams written and read, pieces cut and joined, and the mask.
//
// ge:summary Quake III Arena's channel: datagrams written and read, pieces, the mask
// ge:keywords q3 channel netchan pieces fragments join mask xor
// ge:skill gen3 net
// ge:test tests/gen3_channel_test.cpp
#include "gen3/channel.hpp"

#include <algorithm>
#include <cstring>

namespace ge::gen3 {

namespace {

void put_u16(uint8_t*& at, uint32_t v) {
  *at++ = uint8_t(v);
  *at++ = uint8_t(v >> 8);
}
void put_u32(uint8_t*& at, uint32_t v) {
  put_u16(at, v);
  put_u16(at, v >> 16);
}
uint32_t get_u16(const uint8_t* at) { return uint32_t(at[0]) | uint32_t(at[1]) << 8; }
uint32_t get_u32(const uint8_t* at) { return get_u16(at) | get_u16(at + 2) << 16; }

// The key run over `message` from `from`: each byte takes the next character of `text`, which
// starts over at its end.
void mask(std::span<uint8_t> message, size_t from, uint8_t key, std::string_view text) {
  size_t at = 0;
  for (size_t i = from; i < message.size(); i++) {
    if (at >= text.size()) at = 0;
    if (!text.empty()) {
      uint8_t ch = uint8_t(text[at]);
      if (ch > 127 || ch == '%') ch = '.';
      key ^= uint8_t(ch << (i & 1));
    }
    at++;
    message[i] ^= key;
  }
}

}  // namespace

size_t channel_next_piece(Channel& c, uint8_t* out) {
  if (!c.sending_pieces) return 0;
  uint8_t* at = out;
  put_u32(at, uint32_t(c.outgoing_sequence) | kPieceBit);
  if (c.client) put_u16(at, c.qport);
  const size_t length = std::min(kPieceBytes, c.unsent.size() - c.unsent_at);
  put_u16(at, uint32_t(c.unsent_at));
  put_u16(at, uint32_t(length));
  std::memcpy(at, c.unsent.data() + c.unsent_at, length);
  at += length;
  c.unsent_at += length;
  c.pieces_out++;
  // A message that ends on a full piece still owes an empty one: the short piece is the end.
  if (c.unsent_at == c.unsent.size() && length != kPieceBytes) {
    c.outgoing_sequence++;
    c.sending_pieces = false;
    c.sent++;
  }
  return size_t(at - out);
}

size_t channel_transmit(Channel& c, std::span<const uint8_t> message, uint8_t* out) {
  if (message.size() > c.longest) return 0;
  if (message.size() >= kPieceBytes) {
    c.unsent.assign(message.begin(), message.end());
    c.unsent_at = 0;
    c.sending_pieces = true;
    return channel_next_piece(c, out);
  }
  uint8_t* at = out;
  put_u32(at, uint32_t(c.outgoing_sequence));
  c.outgoing_sequence++;
  if (c.client) put_u16(at, c.qport);
  std::memcpy(at, message.data(), message.size());
  c.sent++;
  return size_t(at - out) + message.size();
}

ChannelRead channel_process(Channel& c, std::span<const uint8_t> datagram,
                            std::span<const uint8_t>& message) {
  // A server's channel reads the client's qport; a client's reads none.
  const size_t header = 4 + (c.client ? 0 : 2);
  if (datagram.size() < header) {
    c.refused++;
    return ChannelRead::refused;
  }
  const uint32_t word = get_u32(datagram.data());
  const bool piece = (word & kPieceBit) != 0;
  const int32_t sequence = int32_t(word & ~kPieceBit);
  if (piece && datagram.size() < header + 4) {
    c.refused++;
    return ChannelRead::refused;
  }
  if (sequence <= c.incoming_sequence) {
    c.stale++;
    return ChannelRead::stale;
  }
  c.dropped = sequence - (c.incoming_sequence + 1);
  if (!piece) {
    c.incoming_sequence = sequence;
    c.accepted++;
    message = datagram.subspan(header);
    return ChannelRead::message;
  }

  const size_t start = get_u16(datagram.data() + header);
  const size_t length = get_u16(datagram.data() + header + 2);
  const std::span<const uint8_t> body = datagram.subspan(header + 4);
  if (sequence != c.piece_sequence) {
    c.piece_sequence = sequence;
    c.joined.clear();
  }
  if (start != c.joined.size()) {  // one before it was lost, or this one came twice
    c.pieces_lost++;
    return ChannelRead::stale;
  }
  if (length > body.size() || c.joined.size() + length > c.longest) {
    c.refused++;
    return ChannelRead::refused;
  }
  c.joined.insert(c.joined.end(), body.begin(), body.begin() + ptrdiff_t(length));
  c.pieces_in++;
  if (length == kPieceBytes) return ChannelRead::piece;
  c.incoming_sequence = sequence;
  c.accepted++;
  message = c.joined;
  // The next message's first piece finds an empty buffer by its new sequence.
  return ChannelRead::message;
}

bool is_out_of_band(std::span<const uint8_t> datagram) {
  return datagram.size() >= 4 && get_u32(datagram.data()) == 0xFFFFFFFFu;
}

bool peek_qport(std::span<const uint8_t> datagram, uint16_t& qport) {
  if (datagram.size() < 6) return false;
  qport = uint16_t(get_u16(datagram.data() + 4));
  return true;
}

int32_t peek_acknowledged(std::span<const uint8_t> message) {
  BitReader r{message};
  return r.read_long();
}

void mask_server_message(std::span<uint8_t> message, int32_t challenge, int32_t sequence,
                         std::string_view client_command) {
  mask(message, kServerPlain, uint8_t(uint32_t(challenge) ^ uint32_t(sequence)), client_command);
}

void mask_client_message(std::span<uint8_t> message, int32_t challenge,
                         std::span<const std::string> server_commands) {
  if (message.size() <= kClientPlain || server_commands.empty()) return;
  BitReader r{message};
  const uint32_t server_id = uint32_t(r.read_long());
  const uint32_t message_acknowledged = uint32_t(r.read_long());
  const uint32_t command_acknowledged = uint32_t(r.read_long());
  mask(message, kClientPlain, uint8_t(uint32_t(challenge) ^ server_id ^ message_acknowledged),
       server_commands[command_acknowledged & (server_commands.size() - 1)]);
}

}  // namespace ge::gen3
