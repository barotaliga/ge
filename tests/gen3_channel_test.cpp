// Quake III Arena's channel (gen3/channel.hpp): a message through a datagram each way
// with the header's bytes held; a long message cut into pieces and joined, the empty end piece of
// an exact multiple; a lost piece losing its message and nothing after it; stale and duplicate
// datagrams dropped and the lost counted; damage refused; and the mask undone by the other end.
//
// ge:summary Test: Quake III Arena's channel: headers, pieces joined, losses, the mask both ways
// ge:keywords test q3 channel netchan qport fragment piece lost stale mask challenge longest
// ge:skill net shooter testing
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/channel.hpp"

namespace {

std::vector<uint8_t> pattern(size_t n, uint32_t seed) {
  std::vector<uint8_t> out(n);
  for (size_t i = 0; i < n; i++) out[i] = uint8_t((seed = seed * 1664525u + 1013904223u) >> 24);
  return out;
}

// Every datagram of one message, in order.
std::vector<std::vector<uint8_t>> send(ge::gen3::Channel& c, std::span<const uint8_t> message) {
  std::vector<std::vector<uint8_t>> out;
  uint8_t buffer[ge::gen3::kMaxPacket];
  size_t n = ge::gen3::channel_transmit(c, message, buffer);
  out.emplace_back(buffer, buffer + n);
  while (c.sending_pieces) {
    n = ge::gen3::channel_next_piece(c, buffer);
    out.emplace_back(buffer, buffer + n);
  }
  return out;
}

struct Pair {
  ge::gen3::Channel client, server;
  Pair() {
    client.client = true;
    client.qport = 0xBEEF;
  }
};

TEST(a_message_rides_one_datagram_each_way) {
  Pair p;
  const std::vector<uint8_t> hello = {1, 2, 3, 4, 5};
  auto up = send(p.client, hello);
  CHECK(up.size() == 1 && up[0].size() == 4 + 2 + 5);
  const std::vector<uint8_t> want_up = {1, 0, 0, 0, 0xEF, 0xBE, 1, 2, 3, 4, 5};
  CHECK(up[0] == want_up);
  uint16_t qport = 0;
  CHECK(ge::gen3::peek_qport(up[0], qport) && qport == 0xBEEF);
  CHECK(!ge::gen3::is_out_of_band(up[0]));
  std::span<const uint8_t> got;
  CHECK(ge::gen3::channel_process(p.server, up[0], got) == ge::gen3::ChannelRead::message);
  CHECK(got.size() == 5 && got[4] == 5 && p.server.incoming_sequence == 1);

  auto down = send(p.server, hello);
  const std::vector<uint8_t> want_down = {1, 0, 0, 0, 1, 2, 3, 4, 5};
  CHECK(down.size() == 1 && down[0] == want_down);
  CHECK(ge::gen3::channel_process(p.client, down[0], got) == ge::gen3::ChannelRead::message);
  CHECK(got.size() == 5 && p.client.incoming_sequence == 1 && p.client.outgoing_sequence == 2);

  // An empty message is still a datagram.
  down = send(p.server, {});
  CHECK(down[0].size() == 4);
  CHECK(ge::gen3::channel_process(p.client, down[0], got) == ge::gen3::ChannelRead::message);
  CHECK(got.empty());
  const uint8_t oob[] = {0xFF, 0xFF, 0xFF, 0xFF, 'g'};
  CHECK(ge::gen3::is_out_of_band(oob));
}

TEST(a_long_message_goes_in_pieces) {
  for (const size_t size : {size_t(1299), size_t(1300), size_t(1301), size_t(2600), size_t(4000),
                            ge::gen3::kMaxMessage}) {
    Pair p;
    const std::vector<uint8_t> message = pattern(size, uint32_t(size));
    const auto datagrams = send(p.server, message);
    // Whole pieces, then a shorter one: empty when the message is an exact multiple.
    const size_t want = size < ge::gen3::kPieceBytes ? 1 : size / ge::gen3::kPieceBytes + 1;
    CHECK(datagrams.size() == want);
    CHECK(p.server.outgoing_sequence == 2 && !p.server.sending_pieces);
    std::span<const uint8_t> got;
    for (size_t i = 0; i < datagrams.size(); i++) {
      CHECK(datagrams[i].size() <= ge::gen3::kMaxPacket);
      const ge::gen3::ChannelRead read = ge::gen3::channel_process(p.client, datagrams[i], got);
      CHECK(read == (i + 1 == datagrams.size() ? ge::gen3::ChannelRead::message
                                               : ge::gen3::ChannelRead::piece));
    }
    CHECK(got.size() == size && std::equal(got.begin(), got.end(), message.begin()));
    CHECK(p.client.incoming_sequence == 1);
  }
  // A client's pieces carry its qport before the piece's place.
  Pair p;
  const auto datagrams = send(p.client, pattern(1300, 7));
  CHECK(datagrams.size() == 2 && datagrams[1].size() == 4 + 2 + 4);
  const std::vector<uint8_t> end_piece = {1, 0, 0, 0x80, 0xEF, 0xBE, 0x14, 0x05, 0, 0};
  CHECK(datagrams[1] == end_piece);
}

TEST(a_lost_piece_loses_its_message_only) {
  Pair p;
  const std::vector<uint8_t> first = pattern(4000, 1), second = pattern(3000, 2);
  auto a = send(p.server, first);
  auto b = send(p.server, second);
  std::span<const uint8_t> got;
  CHECK(ge::gen3::channel_process(p.client, a[0], got) == ge::gen3::ChannelRead::piece);
  // a[1] never comes: the pieces after it have no place.
  CHECK(ge::gen3::channel_process(p.client, a[2], got) == ge::gen3::ChannelRead::stale);
  CHECK(ge::gen3::channel_process(p.client, a[3], got) == ge::gen3::ChannelRead::stale);
  CHECK(p.client.incoming_sequence == 0 && p.client.pieces_lost == 2);
  // A piece that comes twice is dropped, and the message still joins.
  CHECK(ge::gen3::channel_process(p.client, b[0], got) == ge::gen3::ChannelRead::piece);
  CHECK(ge::gen3::channel_process(p.client, b[0], got) == ge::gen3::ChannelRead::stale);
  CHECK(ge::gen3::channel_process(p.client, b[1], got) == ge::gen3::ChannelRead::piece);
  CHECK(ge::gen3::channel_process(p.client, b[2], got) == ge::gen3::ChannelRead::message);
  CHECK(got.size() == second.size() && std::equal(got.begin(), got.end(), second.begin()));
  CHECK(p.client.incoming_sequence == 2 && p.client.dropped == 1);
}

TEST(old_datagrams_are_dropped_and_the_lost_counted) {
  Pair p;
  std::vector<std::vector<uint8_t>> sent;
  for (uint8_t i = 0; i < 6; i++) {
    const uint8_t body[1] = {i};
    sent.push_back(send(p.server, body)[0]);
  }
  std::span<const uint8_t> got;
  CHECK(ge::gen3::channel_process(p.client, sent[0], got) == ge::gen3::ChannelRead::message);
  CHECK(p.client.dropped == 0);
  CHECK(ge::gen3::channel_process(p.client, sent[4], got) == ge::gen3::ChannelRead::message);
  CHECK(p.client.dropped == 3 && got[0] == 4);
  CHECK(ge::gen3::channel_process(p.client, sent[2], got) == ge::gen3::ChannelRead::stale);
  CHECK(ge::gen3::channel_process(p.client, sent[4], got) == ge::gen3::ChannelRead::stale);
  CHECK(ge::gen3::channel_process(p.client, sent[5], got) == ge::gen3::ChannelRead::message);
  CHECK(p.client.dropped == 0 && p.client.stale == 2 && p.client.accepted == 3);
}

TEST(damage_is_refused) {
  Pair p;
  std::span<const uint8_t> got;
  const uint8_t tiny[3] = {1, 0, 0};
  CHECK(ge::gen3::channel_process(p.client, tiny, got) == ge::gen3::ChannelRead::refused);
  const uint8_t no_qport[5] = {1, 0, 0, 0, 9};
  CHECK(ge::gen3::channel_process(p.server, no_qport, got) == ge::gen3::ChannelRead::refused);
  // A piece that says it is longer than its datagram.
  const uint8_t long_piece[] = {1, 0, 0, 0x80, 0, 0, 100, 0, 1, 2, 3};
  CHECK(ge::gen3::channel_process(p.client, long_piece, got) == ge::gen3::ChannelRead::refused);
  const uint8_t no_place[] = {1, 0, 0, 0x80, 0, 0};
  CHECK(ge::gen3::channel_process(p.client, no_place, got) == ge::gen3::ChannelRead::refused);
  CHECK(p.client.refused == 3 && p.client.incoming_sequence == 0);
  // A message past what a message may be is not sent.
  uint8_t buffer[ge::gen3::kMaxPacket];
  CHECK(ge::gen3::channel_transmit(p.server, pattern(ge::gen3::kMaxMessage + 1, 3), buffer) == 0);
  CHECK(p.server.outgoing_sequence == 1);
}

// A game whose messages run longer sets the channel's `longest`: a message past the default is
// cut, sent and joined whole, and one past the game's own longest is still refused.
TEST(a_game_with_longer_messages_sends_and_joins_them) {
  Pair p;
  p.client.longest = p.server.longest = 32768;
  const std::vector<uint8_t> message = pattern(30000, 5);
  const auto datagrams = send(p.server, message);
  CHECK(datagrams.size() == 30000 / ge::gen3::kPieceBytes + 1);
  std::span<const uint8_t> got;
  ge::gen3::ChannelRead read = ge::gen3::ChannelRead::refused;
  for (const auto& d : datagrams) read = ge::gen3::channel_process(p.client, d, got);
  CHECK(read == ge::gen3::ChannelRead::message);
  CHECK(got.size() == message.size() && std::equal(got.begin(), got.end(), message.begin()));
  uint8_t buffer[ge::gen3::kMaxPacket];
  CHECK(ge::gen3::channel_transmit(p.server, pattern(32769, 3), buffer) == 0);
  // The default channel joins no message past its own longest.
  Pair narrow;
  const auto wide = send(p.server, pattern(20000, 9));
  read = ge::gen3::ChannelRead::refused;
  for (const auto& d : wide) read = ge::gen3::channel_process(narrow.client, d, got);
  CHECK(read != ge::gen3::ChannelRead::message);
}

// A message's start as its writer makes it: the leading words through the bit stream.
std::vector<uint8_t> message_of(std::initializer_list<int32_t> words, size_t more, uint32_t seed) {
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  for (const int32_t word : words) w.write_long(word);
  for (const uint8_t b : pattern(more, seed)) w.write_byte(b);
  buffer.resize(w.size());
  return buffer;
}

TEST(the_mask_is_undone_by_the_other_end) {
  // A server's message: the key from the challenge and the channel's sequence, the text the
  // client's last command.
  const std::vector<uint8_t> plain = message_of({5}, 300, 11);
  std::vector<uint8_t> wire = plain;
  ge::gen3::mask_server_message(wire, 0x12345678, 41, "say \"100% of it\"");
  CHECK(wire != plain);
  CHECK(std::equal(wire.begin(), wire.begin() + 4, plain.begin()));  // the start stays plain
  CHECK(ge::gen3::peek_acknowledged(wire) == 5);
  std::vector<uint8_t> back = wire;
  ge::gen3::mask_server_message(back, 0x12345678, 41, "say \"100% of it\"");
  CHECK(back == plain);
  // Another sequence, challenge or command is another key.
  for (int k = 0; k < 3; k++) {
    std::vector<uint8_t> other = wire;
    ge::gen3::mask_server_message(other, k == 0 ? 0x12345679 : 0x12345678, k == 1 ? 42 : 41,
                                  k == 2 ? "say \"100. of it\" " : "say \"100% of it\"");
    CHECK(other != plain);
  }
  // A percent sign and a character above 127 count as a full stop, as the wire carries them.
  std::vector<uint8_t> dotted = wire;
  ge::gen3::mask_server_message(dotted, 0x12345678, 41, "say \"100. of it\"");
  CHECK(dotted == plain);
  // No command yet: the key alone.
  std::vector<uint8_t> bare = plain;
  ge::gen3::mask_server_message(bare, 7, 1, "");
  for (size_t i = 4; i < bare.size(); i++) CHECK(bare[i] == uint8_t(plain[i] ^ 6));

  // A client's message: the key from the challenge, the server's id and the message it
  // acknowledges, the text the server command it acknowledges.
  std::array<std::string, 64> commands;
  commands[9] = "print \"hello\"";
  const std::vector<uint8_t> up = message_of({1234567, 88, 9 + 64}, 200, 12);
  std::vector<uint8_t> up_wire = up;
  ge::gen3::mask_client_message(up_wire, 0x0BADCAFE, commands);
  CHECK(up_wire != up && std::equal(up_wire.begin(), up_wire.begin() + 12, up.begin()));
  ge::gen3::mask_client_message(up_wire, 0x0BADCAFE, commands);
  CHECK(up_wire == up);
  // A game holding 256 commands looks them up by the sequence masked to 256: 9 + 64 is its own.
  std::array<std::string, 256> wide;
  wide[9 + 64] = "print \"hello\"";
  std::vector<uint8_t> wide_wire = up;
  ge::gen3::mask_client_message(wide_wire, 0x0BADCAFE, wide);
  std::vector<uint8_t> narrow_wire = up;
  ge::gen3::mask_client_message(narrow_wire, 0x0BADCAFE, commands);
  CHECK(wide_wire == narrow_wire);  // the same text, found at its own place in each ring
  wide[9 + 64].clear(), wide[9] = "print \"hello\"";
  std::vector<uint8_t> missed = up;
  ge::gen3::mask_client_message(missed, 0x0BADCAFE, wide);
  CHECK(missed != narrow_wire);
  // By hand: no challenge, sequence 0, the command "AB". The key takes 'A', then 'B' shifted
  // once at the odd place, then the text over again.
  std::vector<uint8_t> small(8, 0);
  ge::gen3::mask_server_message(small, 0, 0, "AB");
  const std::vector<uint8_t> want = {0, 0, 0, 0, 0x41, 0xC5, 0x84, 0x00};
  CHECK(small == want);
}

}  // namespace
