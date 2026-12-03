// engine/net/packet.hpp: every packet type round trips, messages read back, an unpadded request
// is refused, and describe_packet says what a packet is.
//
// ge:summary Test: the wire format's packets, messages, protocol id and description
// ge:keywords test net packet handshake payload message describe protocol-id
// ge:skill net testing
#include "net/packet.hpp"

#include "check.hpp"

using namespace ge::net;

TEST(packet_handshakes_round_trip) {
  const uint32_t proto = protocol_id("test", 1);
  CHECK(proto == protocol_id("test", 1) && proto != protocol_id("test", 2));
  for (const PacketType t : {PacketType::request, PacketType::challenge, PacketType::response,
                             PacketType::accept, PacketType::deny, PacketType::disconnect}) {
    uint8_t buf[kMaxPacket];
    Writer w = make_writer(buf, sizeof buf);
    const Handshake h{0x1122334455667788ull, 0x99aabbccddeeff00ull, 3, 32, 1};
    write_handshake(w, proto, t, h);
    CHECK(!w.overflow);
    if (t == PacketType::request || t == PacketType::response) CHECK(w.size == kMaxPacket);
    Reader r = make_reader(buf, w.size);
    uint32_t p = 0;
    PacketType back{};
    CHECK(read_packet_start(r, p, back) && p == proto && back == t);
    Handshake g;
    CHECK(read_handshake(r, t, g));
    if (t != PacketType::disconnect) CHECK(g.salt == h.salt);
    if (t == PacketType::challenge || t == PacketType::response || t == PacketType::accept ||
        t == PacketType::disconnect) {
      CHECK(g.value == h.value);
    }
    if (t == PacketType::accept) CHECK(g.slot == 3 && g.most == 32);
    if (t == PacketType::deny) CHECK(g.reason == 1);
    CHECK(describe_packet(buf, w.size).find(packet_type_name(t)) == 0);
  }
}

TEST(packet_refuses_an_unpadded_request) {
  uint8_t buf[64];
  Writer w = make_writer(buf, sizeof buf);
  write_u32(w, 1);
  write_u8(w, static_cast<uint8_t>(PacketType::request));
  write_u64(w, 5);
  Reader r = make_reader(buf, w.size);
  uint32_t p;
  PacketType t;
  CHECK(read_packet_start(r, p, t));
  Handshake h;
  CHECK(!read_handshake(r, t, h));
}

TEST(packet_payload_messages_round_trip) {
  uint8_t buf[kMaxPacket];
  Writer w = make_writer(buf, sizeof buf);
  write_payload_header(w, 9, {42, 17, 15, 0xfffffffd});
  CHECK(w.size == kPayloadHeader);
  const uint8_t a[24] = {1}, b[12] = {2};
  write_message(w, 0, false, 0, a, sizeof a);
  write_message(w, 2, true, 5, b, sizeof b);
  CHECK(w.size == kPayloadHeader + message_wire_size(false, 24) + message_wire_size(true, 12));
  CHECK(describe_packet(buf, w.size) ==
        "payload seq=17 ack=15 bits=fffffffd 2 msgs [ch0 24B] [ch2#5 12B]");
  Reader r = make_reader(buf, w.size);
  uint32_t p;
  PacketType t;
  read_packet_start(r, p, t);
  PayloadHeader h;
  CHECK(read_payload_header(r, h) && h.key == 42 && h.seq == 17 && h.ack == 15);
  MessageView m;
  CHECK(read_message(r, m) && m.channel == 0 && !m.has_id && m.size == 24 && m.data[0] == 1);
  CHECK(read_message(r, m) && m.channel == 2 && m.has_id && m.id == 5 && m.data[0] == 2);
  CHECK(!read_message(r, m) && !r.bad);
  // A length past the end is malformed.
  buf[kPayloadHeader + 1] = 100;
  Reader bad = make_reader(buf, w.size);
  read_packet_start(bad, p, t);
  read_payload_header(bad, h);
  CHECK(!read_message(bad, m) && bad.bad);
  CHECK(describe_packet(buf, 3) == "not a packet (3 bytes)");
  CHECK(kMaxMessage + kPayloadHeader + message_wire_size(true, kMaxMessage) - kMaxMessage <=
        kMaxPacket);
}

TEST(packet_the_last_message_runs_to_the_end_without_a_length) {
  uint8_t buf[kMaxPacket];
  Writer w = make_writer(buf, sizeof buf);
  write_payload_header(w, 9, {42, 17, 15, 0});
  const uint8_t a[24] = {1}, b[200] = {2};
  write_message(w, 0, false, 0, a, sizeof a);
  const size_t last = w.size;
  write_message(w, 2, true, 5, b, sizeof b);
  const size_t closed = close_last_message(buf, w.size, last);
  CHECK(closed == w.size - 2);  // 200 takes a two-byte varint
  CHECK((buf[last] & kMessageLast) != 0 && (buf[last] & kMessageChannel) == 2);
  Reader r = make_reader(buf, closed);
  uint32_t p;
  PacketType t;
  read_packet_start(r, p, t);
  PayloadHeader h;
  CHECK(read_payload_header(r, h));
  MessageView m;
  CHECK(read_message(r, m) && m.channel == 0 && m.size == 24);
  CHECK(read_message(r, m) && m.channel == 2 && m.id == 5 && m.size == 200 && m.data[199] == 0 &&
        m.data[0] == 2);
  CHECK(!read_message(r, m) && !r.bad);
}

TEST(packet_a_sealed_payload_s_short_counter_widens_to_the_one_nearest_the_newest) {
  CHECK(widen_counter(0, 1) == 1);
  CHECK(widen_counter(5, 3) == 3);  // behind: the window refuses it later, not here
  CHECK(widen_counter(0xfffffff0ull, 0x10) == 0x100000010ull);         // past the wrap
  CHECK(widen_counter(0x100000010ull, 0xfffffff0u) == 0xfffffff0ull);  // late, from before it
  CHECK(widen_counter(0x300000005ull, 0x7) == 0x300000007ull);
  CHECK(widen_counter(0, 0xffffffffu) == 0xffffffffull);  // nothing below 0 to fall back to
}

TEST(packet_a_big_message_s_piece_carries_its_more_bit) {
  uint8_t buf[kMaxPacket];
  Writer w = make_writer(buf, sizeof buf);
  write_payload_header(w, 9, {42, 3, 0, 0});
  const uint8_t a[8] = {7}, b[4] = {8};
  write_message(w, 2, true, 11, a, sizeof a, true);
  write_message(w, 2, true, 12, b, sizeof b);
  CHECK(describe_packet(buf, w.size) ==
        "payload seq=3 ack=0 bits=00000000 2 msgs [ch2#11 8B+] "
        "[ch2#12 4B]");
  Reader r = make_reader(buf, w.size);
  uint32_t p;
  PacketType t;
  PayloadHeader h;
  read_packet_start(r, p, t);
  read_payload_header(r, h);
  MessageView m;
  CHECK(read_message(r, m) && m.channel == 2 && m.more && m.id == 11);
  CHECK(read_message(r, m) && m.channel == 2 && !m.more && m.id == 12);
  // A piece without an id is malformed: only a reliable channel's messages come in pieces.
  Writer w2 = make_writer(buf, sizeof buf);
  write_payload_header(w2, 9, {42, 4, 0, 0});
  write_u8(w2, 1 | kMessageMore);
  write_varint(w2, 1);
  write_u8(w2, 0);
  Reader r2 = make_reader(buf, w2.size);
  read_packet_start(r2, p, t);
  read_payload_header(r2, h);
  CHECK(!read_message(r2, m) && r2.bad);
}

TEST(packet_an_empty_payload_carries_its_hold) {
  uint8_t buf[kMaxPacket];
  Writer w = make_writer(buf, sizeof buf);
  write_payload_header(w, 7, {0xabcd, 3, 2, 1});
  write_hold(w, 20);  // under a unit: not written
  CHECK(w.size == kPayloadHeader);
  write_hold(w, 87650);
  CHECK(w.size == kPayloadHeader + 3);
  Reader r = make_reader(buf, w.size);
  uint32_t protocol;
  PacketType type;
  PayloadHeader h;
  CHECK(read_packet_start(r, protocol, type) && read_payload_header(r, h));
  int64_t held = -1;
  CHECK(read_hold(r, held) && held == 87600);
  MessageView m;
  CHECK(!read_message(r, m) && !r.bad);
  CHECK(describe_packet(buf, w.size) ==
        "payload seq=3 ack=2 bits=00000001 0 msgs (keepalive) held=87.6ms");
  // Messages follow it.
  write_message(w, 2, true, 9, reinterpret_cast<const uint8_t*>("line"), 4);
  CHECK(describe_packet(buf, w.size) ==
        "payload seq=3 ack=2 bits=00000001 1 msg [ch2#9 4B] held=87.6ms");
  // No hold: nothing taken, the messages read as before. A hold cut short is malformed.
  Reader none = make_reader(buf, kPayloadHeader);
  read_packet_start(none, protocol, type);
  read_payload_header(none, h);
  CHECK(read_hold(none, held) && held == 0 && !none.bad);
  Reader cut = make_reader(buf, kPayloadHeader + 1);
  read_packet_start(cut, protocol, type);
  read_payload_header(cut, h);
  CHECK(!read_hold(cut, held) && cut.bad);
}
