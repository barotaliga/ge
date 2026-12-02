// Quake III Arena's channel (q3/server/q3_channel.hpp): a message through a datagram each way
// with the header's bytes held; a long message cut into pieces and joined, the empty end piece of
// an exact multiple; a lost piece losing its message and nothing after it; stale and duplicate
// datagrams dropped and the lost counted; damage refused; and the mask undone by the other end.
//
// ge:summary Test: Quake III Arena's channel: headers, pieces joined, losses, the mask both ways
// ge:keywords test q3 channel netchan qport fragment piece lost stale mask challenge
// ge:skill net shooter testing
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_channel.hpp"

namespace {

namespace cn = shooters_edge::net;

std::vector<uint8_t> pattern(size_t n, uint32_t seed) {
  std::vector<uint8_t> out(n);
  for (size_t i = 0; i < n; i++) out[i] = uint8_t((seed = seed * 1664525u + 1013904223u) >> 24);
  return out;
}

// Every datagram of one message, in order.
std::vector<std::vector<uint8_t>> send(cn::Q3Channel& c, std::span<const uint8_t> message) {
  std::vector<std::vector<uint8_t>> out;
  uint8_t buffer[cn::kQ3MaxPacket];
  size_t n = cn::q3_channel_transmit(c, message, buffer);
  out.emplace_back(buffer, buffer + n);
  while (c.sending_pieces) {
    n = cn::q3_channel_next_piece(c, buffer);
    out.emplace_back(buffer, buffer + n);
  }
  return out;
}

struct Pair {
  cn::Q3Channel client, server;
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
  CHECK(cn::q3_peek_qport(up[0], qport) && qport == 0xBEEF);
  CHECK(!cn::q3_is_out_of_band(up[0]));
  std::span<const uint8_t> got;
  CHECK(cn::q3_channel_process(p.server, up[0], got) == cn::Q3ChannelRead::message);
  CHECK(got.size() == 5 && got[4] == 5 && p.server.incoming_sequence == 1);

  auto down = send(p.server, hello);
  const std::vector<uint8_t> want_down = {1, 0, 0, 0, 1, 2, 3, 4, 5};
  CHECK(down.size() == 1 && down[0] == want_down);
  CHECK(cn::q3_channel_process(p.client, down[0], got) == cn::Q3ChannelRead::message);
  CHECK(got.size() == 5 && p.client.incoming_sequence == 1 && p.client.outgoing_sequence == 2);

  // An empty message is still a datagram.
  down = send(p.server, {});
  CHECK(down[0].size() == 4);
  CHECK(cn::q3_channel_process(p.client, down[0], got) == cn::Q3ChannelRead::message);
  CHECK(got.empty());
  const uint8_t oob[] = {0xFF, 0xFF, 0xFF, 0xFF, 'g'};
  CHECK(cn::q3_is_out_of_band(oob));
}

TEST(a_long_message_goes_in_pieces) {
  for (const size_t size :
       {size_t(1299), size_t(1300), size_t(1301), size_t(2600), size_t(4000), cn::kQ3MaxMessage}) {
    Pair p;
    const std::vector<uint8_t> message = pattern(size, uint32_t(size));
    const auto datagrams = send(p.server, message);
    // Whole pieces, then a shorter one: empty when the message is an exact multiple.
    const size_t want = size < cn::kQ3PieceBytes ? 1 : size / cn::kQ3PieceBytes + 1;
    CHECK(datagrams.size() == want);
    CHECK(p.server.outgoing_sequence == 2 && !p.server.sending_pieces);
    std::span<const uint8_t> got;
    for (size_t i = 0; i < datagrams.size(); i++) {
      CHECK(datagrams[i].size() <= cn::kQ3MaxPacket);
      const cn::Q3ChannelRead read = cn::q3_channel_process(p.client, datagrams[i], got);
      CHECK(read ==
            (i + 1 == datagrams.size() ? cn::Q3ChannelRead::message : cn::Q3ChannelRead::piece));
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
  CHECK(cn::q3_channel_process(p.client, a[0], got) == cn::Q3ChannelRead::piece);
  // a[1] never comes: the pieces after it have no place.
  CHECK(cn::q3_channel_process(p.client, a[2], got) == cn::Q3ChannelRead::stale);
  CHECK(cn::q3_channel_process(p.client, a[3], got) == cn::Q3ChannelRead::stale);
  CHECK(p.client.incoming_sequence == 0 && p.client.pieces_lost == 2);
  // A piece that comes twice is dropped, and the message still joins.
  CHECK(cn::q3_channel_process(p.client, b[0], got) == cn::Q3ChannelRead::piece);
  CHECK(cn::q3_channel_process(p.client, b[0], got) == cn::Q3ChannelRead::stale);
  CHECK(cn::q3_channel_process(p.client, b[1], got) == cn::Q3ChannelRead::piece);
  CHECK(cn::q3_channel_process(p.client, b[2], got) == cn::Q3ChannelRead::message);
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
  CHECK(cn::q3_channel_process(p.client, sent[0], got) == cn::Q3ChannelRead::message);
  CHECK(p.client.dropped == 0);
  CHECK(cn::q3_channel_process(p.client, sent[4], got) == cn::Q3ChannelRead::message);
  CHECK(p.client.dropped == 3 && got[0] == 4);
  CHECK(cn::q3_channel_process(p.client, sent[2], got) == cn::Q3ChannelRead::stale);
  CHECK(cn::q3_channel_process(p.client, sent[4], got) == cn::Q3ChannelRead::stale);
  CHECK(cn::q3_channel_process(p.client, sent[5], got) == cn::Q3ChannelRead::message);
  CHECK(p.client.dropped == 0 && p.client.stale == 2 && p.client.accepted == 3);
}

TEST(damage_is_refused) {
  Pair p;
  std::span<const uint8_t> got;
  const uint8_t tiny[3] = {1, 0, 0};
  CHECK(cn::q3_channel_process(p.client, tiny, got) == cn::Q3ChannelRead::refused);
  const uint8_t no_qport[5] = {1, 0, 0, 0, 9};
  CHECK(cn::q3_channel_process(p.server, no_qport, got) == cn::Q3ChannelRead::refused);
  // A piece that says it is longer than its datagram.
  const uint8_t long_piece[] = {1, 0, 0, 0x80, 0, 0, 100, 0, 1, 2, 3};
  CHECK(cn::q3_channel_process(p.client, long_piece, got) == cn::Q3ChannelRead::refused);
  const uint8_t no_place[] = {1, 0, 0, 0x80, 0, 0};
  CHECK(cn::q3_channel_process(p.client, no_place, got) == cn::Q3ChannelRead::refused);
  CHECK(p.client.refused == 3 && p.client.incoming_sequence == 0);
  // A message past what a message may be is not sent.
  uint8_t buffer[cn::kQ3MaxPacket];
  CHECK(cn::q3_channel_transmit(p.server, pattern(cn::kQ3MaxMessage + 1, 3), buffer) == 0);
  CHECK(p.server.outgoing_sequence == 1);
}

// A message's start as its writer makes it: the leading words through the bit stream.
std::vector<uint8_t> message_of(std::initializer_list<int32_t> words, size_t more, uint32_t seed) {
  std::vector<uint8_t> buffer(cn::kQ3MaxMessage);
  cn::Q3BitWriter w{buffer};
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
  cn::q3_mask_server_message(wire, 0x12345678, 41, "say \"100% of it\"");
  CHECK(wire != plain);
  CHECK(std::equal(wire.begin(), wire.begin() + 4, plain.begin()));  // the start stays plain
  CHECK(cn::q3_peek_acknowledged(wire) == 5);
  std::vector<uint8_t> back = wire;
  cn::q3_mask_server_message(back, 0x12345678, 41, "say \"100% of it\"");
  CHECK(back == plain);
  // Another sequence, challenge or command is another key.
  for (int k = 0; k < 3; k++) {
    std::vector<uint8_t> other = wire;
    cn::q3_mask_server_message(other, k == 0 ? 0x12345679 : 0x12345678, k == 1 ? 42 : 41,
                               k == 2 ? "say \"100. of it\" " : "say \"100% of it\"");
    CHECK(other != plain);
  }
  // A percent sign and a character above 127 count as a full stop, as the wire carries them.
  std::vector<uint8_t> dotted = wire;
  cn::q3_mask_server_message(dotted, 0x12345678, 41, "say \"100. of it\"");
  CHECK(dotted == plain);
  // No command yet: the key alone.
  std::vector<uint8_t> bare = plain;
  cn::q3_mask_server_message(bare, 7, 1, "");
  for (size_t i = 4; i < bare.size(); i++) CHECK(bare[i] == uint8_t(plain[i] ^ 6));

  // A client's message: the key from the challenge, the server's id and the message it
  // acknowledges, the text the server command it acknowledges.
  std::array<std::string, 64> commands;
  commands[9] = "print \"hello\"";
  const std::vector<uint8_t> up = message_of({1234567, 88, 9 + 64}, 200, 12);
  std::vector<uint8_t> up_wire = up;
  cn::q3_mask_client_message(up_wire, 0x0BADCAFE, commands);
  CHECK(up_wire != up && std::equal(up_wire.begin(), up_wire.begin() + 12, up.begin()));
  cn::q3_mask_client_message(up_wire, 0x0BADCAFE, commands);
  CHECK(up_wire == up);
  // By hand: no challenge, sequence 0, the command "AB". The key takes 'A', then 'B' shifted
  // once at the odd place, then the text over again.
  std::vector<uint8_t> small(8, 0);
  cn::q3_mask_server_message(small, 0, 0, "AB");
  const std::vector<uint8_t> want = {0, 0, 0, 0, 0x41, 0xC5, 0x84, 0x00};
  CHECK(small == want);
}

}  // namespace
