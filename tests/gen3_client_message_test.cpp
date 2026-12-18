// The kit's client messages (gen3/client_message.hpp): the key and its hash, the wire's text, a
// message's head and commands read back step by step, moves through a game's keyed codec (here a
// record of one number), counts the protocol does not allow refused.
//
// ge:summary Test: client messages: key hash, wire text, head, commands, moves over a codec
// ge:keywords test client-message hash-key move-key wire-text clc moves keyed
// ge:skill gen3 net testing
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/client_message.hpp"
#include "gen3/delta.hpp"

namespace gn = ge::gen3;

namespace {

struct Tick {
  int32_t time = 0;
};

void write_tick(gn::BitWriter& w, uint32_t key, const Tick& from, const Tick& to) {
  gn::write_time(w, from.time, to.time);
  gn::write_changed(w, key, 0, 1, 8);  // a marker the key changes
}

void read_tick(gn::BitReader& r, uint32_t key, const Tick& from, Tick& to) {
  to.time = gn::read_time(r, from.time);
  CHECK(gn::read_changed(r, key, 0, 8) == 1);
}

}  // namespace

TEST(the_key_hashes_a_commands_first_characters) {
  CHECK(gn::hash_key("print \"hello\"") == 148046);
  CHECK(gn::hash_key("cs 3 \"The scripted arena, later\" and a long tail beyond thirty-two") ==
        370593);
  CHECK(gn::hash_key("") == 0);
  // Only the first 32 characters count.
  const std::string long_a(32, 'a');
  CHECK(gn::hash_key(long_a + "x") == gn::hash_key(long_a + "y"));
  CHECK(gn::move_key(0x51C0FFEE, 88, "print \"hello\"") == (0x51C0FFEEu ^ 88u ^ 148046u));
}

TEST(the_wire_text_is_what_the_other_end_reads) {
  CHECK(gn::wire_text("say 100% \xc3\xa5") == "say 100. ..");
  CHECK(gn::wire_text(std::string(2000, 'a')).size() == size_t(gn::kMaxString - 1));
}

TEST(a_head_commands_and_moves_read_back_step_by_step) {
  std::vector<uint8_t> buffer(gn::kMaxMessage);
  gn::BitWriter w{buffer};
  gn::write_client_head(w, {7, 8, 9});
  gn::write_client_command(w, 3, "say hello");
  std::vector<Tick> ticks(40);
  for (size_t i = 0; i < ticks.size(); i++) ticks[i].time = int32_t(1000 + i * 16);
  const uint32_t key = gn::move_key(5, 8, "print");
  gn::write_client_moves(w, true, key, std::span<const Tick>(ticks), write_tick);
  gn::write_client_end(w);

  gn::BitReader r{{buffer.data(), w.size()}};
  gn::ClientHead head;
  gn::read_client_head(r, head);
  CHECK(head.server_id == 7 && head.message_acknowledged == 8 && head.command_acknowledged == 9);
  CHECK(gn::read_client_op(r) == gn::kClcCommand);
  int32_t sequence = 0;
  std::string text;
  gn::read_client_command(r, sequence, text);
  CHECK(sequence == 3 && text == "say hello");
  CHECK(gn::read_client_op(r) == gn::kClcMove);
  Tick got[gn::kMovesAMessage];
  // Only the newest 32 of 40 travel.
  CHECK(gn::read_client_moves(r, key, std::span<Tick>(got), read_tick) == gn::kMovesAMessage);
  CHECK(got[0].time == ticks[8].time && got[31].time == ticks[39].time);
  CHECK(gn::read_client_op(r) == gn::kClcEnd);
  CHECK(gn::read_client_op(r) == -1);
}

TEST(a_move_count_the_protocol_does_not_allow_is_refused) {
  for (int count : {0, gn::kMovesAMessage + 1}) {
    std::vector<uint8_t> buffer(64);
    gn::BitWriter w{buffer};
    w.write_byte(count);
    gn::BitReader r{{buffer.data(), w.size()}};
    Tick got[gn::kMovesAMessage];
    CHECK(gn::read_client_moves(r, 0, std::span<Tick>(got), read_tick) == 0);
  }
}
