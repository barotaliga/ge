// Quake III Arena's client messages (q3/server/q3_client_message.hpp): a message the original
// program wrote for the same numbers, byte for byte, and read back step by step; the key and its
// hash against the original's; a message read with another key giving other moves; counts the
// protocol does not allow refused; a message cut short ending in -1.
//
// ge:summary Test: Quake III Arena's client messages against the original program's bytes
// ge:keywords test q3 client-message clc moves keyed hash-key move-key measured-bytes
// ge:skill net shooter testing
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_client_message.hpp"

namespace {

namespace cn = shooters_edge::net;

// The three moves of the measured message.
std::vector<cn::Q3Command> measured_moves() {
  cn::Q3Command a = {};
  a.server_time = 100000;
  a.angles[0] = 100;
  a.angles[1] = -20000;
  a.forward_move = 127;
  a.buttons = 1;
  a.weapon = 5;
  cn::Q3Command b = a;
  b.server_time = 100016;
  b.angles[1] = -19900;
  b.right_move = -127;
  cn::Q3Command c = b;
  c.server_time = 100300;
  c.up_move = 127;
  c.buttons = 2049;
  return {a, b, c};
}

// What the original program wrote for: server id 1234567, server message 88, server command 9;
// client command 3 `say hello`; three moves wanting deltas, keyed by the feed 0x51C0FFEE, the
// message and the command `print "hello"`; the end.
const std::vector<uint8_t> kMeasured = {0x87, 0xcd, 0xc1, 0xf7, 0x1a, 0x95, 0xa6, 0x86, 0xb2, 0xd5,
                                        0x3c, 0x9e, 0xf0, 0x9b, 0x83, 0x61, 0x62, 0xce, 0x8a, 0x64,
                                        0xa3, 0x18, 0xb0, 0x7d, 0xa4, 0xc8, 0x4e, 0x7f, 0x65, 0xf3,
                                        0x5c, 0x36, 0xb2, 0x05, 0x97, 0x3a, 0x39, 0x27, 0x8b, 0xd0,
                                        0xd1, 0xe1, 0x36, 0x18, 0xf7, 0xd8, 0x77, 0x11, 0x00};

constexpr int32_t kFeed = 0x51C0FFEE;

TEST(the_key_hashes_a_commands_first_characters) {
  CHECK(cn::q3_hash_key("print \"hello\"") == 148046);
  CHECK(cn::q3_hash_key("cs 3 \"The scripted arena, later\" and a long tail beyond thirty-two") ==
        370593);
  CHECK(cn::q3_hash_key("") == 0);
  // Only the first 32 characters count.
  const std::string long_a(32, 'a');
  CHECK(cn::q3_hash_key(long_a + "x") == cn::q3_hash_key(long_a + "y"));
  CHECK(cn::q3_move_key(kFeed, 88, "print \"hello\"") == (0x51C0FFEEu ^ 88u ^ 148046u));
}

TEST(a_message_is_the_original_programs_bytes) {
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  cn::q3_write_client_head(w, {1234567, 88, 9});
  cn::q3_write_client_command(w, 3, "say hello");
  const std::vector<cn::Q3Command> moves = measured_moves();
  cn::q3_write_client_moves(w, true, cn::q3_move_key(kFeed, 88, "print \"hello\""), moves);
  cn::q3_write_client_end(w);
  CHECK(w.size() == kMeasured.size());
  CHECK(std::memcmp(buffer.data(), kMeasured.data(), kMeasured.size()) == 0);
}

TEST(a_message_reads_back_step_by_step) {
  ge::gen3::BitReader r{kMeasured};
  cn::Q3ClientHead head;
  cn::q3_read_client_head(r, head);
  CHECK(head.server_id == 1234567 && head.message_acknowledged == 88);
  CHECK(head.command_acknowledged == 9);
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcCommand);
  int32_t sequence = 0;
  std::string text;
  cn::q3_read_client_command(r, sequence, text);
  CHECK(sequence == 3 && text == "say hello");
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcMove);
  cn::Q3Command got[cn::kQ3MovesAMessage];
  const uint32_t key = cn::q3_move_key(kFeed, head.message_acknowledged, "print \"hello\"");
  CHECK(cn::q3_read_client_moves(r, key, got) == 3);
  const std::vector<cn::Q3Command> want = measured_moves();
  for (size_t i = 0; i < 3; i++) {
    CHECK(got[i].server_time == want[i].server_time && got[i].buttons == want[i].buttons);
    // Angles come back as their 16 bits.
    CHECK(got[i].angles[0] == want[i].angles[0]);
    CHECK(got[i].angles[1] == (want[i].angles[1] & 0xFFFF));
    CHECK(got[i].forward_move == want[i].forward_move && got[i].up_move == want[i].up_move);
    CHECK(got[i].right_move == want[i].right_move && got[i].weapon == want[i].weapon);
  }
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcEnd);
  CHECK(cn::q3_read_client_op(r) == -1);
}

TEST(another_key_reads_other_moves) {
  ge::gen3::BitReader r{kMeasured};
  cn::Q3ClientHead head;
  cn::q3_read_client_head(r, head);
  int32_t sequence = 0;
  std::string text;
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcCommand);
  cn::q3_read_client_command(r, sequence, text);
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcMove);
  cn::Q3Command got[cn::kQ3MovesAMessage];
  // The server acknowledged another command than the client keyed with.
  const uint32_t key = cn::q3_move_key(kFeed, head.message_acknowledged, "print \"other\"");
  CHECK(cn::q3_read_client_moves(r, key, got) == 3);
  CHECK(got[0].server_time == 100000);  // the time is not keyed
  CHECK(got[0].forward_move != 127 || got[0].weapon != 5 || got[0].buttons != 1);
}

TEST(counts_the_protocol_does_not_allow_are_refused) {
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3Command got[cn::kQ3MovesAMessage];
  for (const int count : {0, 33, 255}) {
    ge::gen3::BitWriter w{buffer};
    w.write_byte(count);
    w.write_long(0);
    ge::gen3::BitReader r{std::span<const uint8_t>(buffer.data(), w.size())};
    CHECK(cn::q3_read_client_moves(r, 7, got) == 0);
  }
  // Nothing is written for no moves; more than a message carries keeps the newest.
  ge::gen3::BitWriter none{buffer};
  cn::q3_write_client_moves(none, true, 7, {});
  CHECK(none.bit == 0);
  std::vector<cn::Q3Command> many(40);
  for (size_t i = 0; i < many.size(); i++) many[i].server_time = int32_t(1000 + 8 * i);
  ge::gen3::BitWriter w{buffer};
  cn::q3_write_client_moves(w, false, 7, many);
  cn::q3_write_client_end(w);
  ge::gen3::BitReader r{std::span<const uint8_t>(buffer.data(), w.size())};
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcMoveNoDelta);
  CHECK(cn::q3_read_client_moves(r, 7, got) == 32);
  CHECK(got[0].server_time == 1000 + 8 * 8 && got[31].server_time == 1000 + 8 * 39);
  CHECK(cn::q3_read_client_op(r) == cn::kQ3ClcEnd);
}

TEST(a_message_cut_short_ends) {
  const std::span<const uint8_t> cut(kMeasured.data(), 6);
  ge::gen3::BitReader r{cut};
  cn::Q3ClientHead head;
  cn::q3_read_client_head(r, head);
  CHECK(head.server_id == 1234567 && head.command_acknowledged == -1 && r.run_out());
  CHECK(cn::q3_read_client_op(r) == -1);
}

}  // namespace
