// Bytes of our own behind a message's end: put there and read back, and passed over when they are
// not exactly parts.
//
// ge:summary Tests of the parts two ends of ours put behind a third-generation message's end
// ge:keywords test gen3 tail message-end parts mark damaged
// ge:skill gen3 net
#include "gen3/tail.hpp"

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen3/bits.hpp"
#include "gen3/server_message_impl.hpp"

namespace {

namespace g3 = ge::gen3;
using Parts = std::vector<std::pair<int, std::vector<uint8_t>>>;

Parts read_parts(std::span<const uint8_t> tail) {
  Parts out;
  g3::tail_parts(tail, [&out](uint8_t kind, std::span<const uint8_t> bytes) {
    out.emplace_back(int(kind), std::vector<uint8_t>(bytes.begin(), bytes.end()));
  });
  return out;
}

}  // namespace

TEST(parts_behind_an_end_are_read_back_wherever_the_packed_end_falls) {
  for (int filler = 0; filler < 9; filler++) {  // the end at each bit of a byte
    uint8_t room[256] = {};
    g3::BitWriter w{room};
    w.write_long(7);
    if (filler > 0) w.write_bits(1, filler);
    w.write_byte(8);
    std::vector<uint8_t> parts;
    const std::vector<uint8_t> said = {1, 2, 3}, none;
    g3::tail_put(parts, g3::kTailVoice, said);
    g3::tail_put(parts, g3::kTailOwnVoice, none);
    const size_t size = g3::tail_close(room, w.size(), parts);
    CHECK(parts.empty() && size == w.size() + 2 + 3 + 3 + 3);
    const std::span<const uint8_t> message(room, size);
    CHECK(read_parts(g3::tail_bytes(message, w.bit)) == (Parts{{1, said}, {2, none}}));
    // The message alone has none, and neither has one whose tail is cut or is another program's.
    CHECK(g3::tail_bytes(message.first(w.size()), w.bit).empty());
    CHECK(g3::tail_bytes(message.first(size - 1), w.bit).empty());
    room[w.size()] ^= 1;
    CHECK(g3::tail_bytes(message, w.bit).empty());
  }
}

TEST(parts_that_do_not_fit_are_left_out_and_the_message_goes_as_it_was) {
  uint8_t room[16] = {};
  std::vector<uint8_t> parts;
  g3::tail_put(parts, g3::kTailVoice, std::vector<uint8_t>(20));
  CHECK(g3::tail_close(room, 10, parts) == 10);
  CHECK(parts.empty());
  CHECK(room[10] == 0);
}

TEST(the_watched_players_commands_and_a_tail_are_both_read) {
  for (const bool watched : {false, true})
    for (const bool spoken : {false, true})
      for (int before = 0; before < 9; before++) {  // the packed end falls on every bit
        uint8_t room[512] = {};
        ge::gen3::BitWriter w{room};
        for (int i = 0; i < before; i++) w.write_byte(ge::gen3::kSvcNop);
        w.write_byte(ge::gen3::kSvcEnd);
        const std::vector<uint8_t> commands = {9, 0, 200, 47, 45, 3};
        if (watched) {
          w.write_byte(ge::gen3::kSvcWatched);
          w.write_short(int(commands.size()));
          w.write_data(commands);
        }
        std::vector<uint8_t> parts, sent;
        const std::vector<uint8_t> said = {1, 2, 3, 0, 255};
        if (spoken) ge::gen3::tail_put(parts, ge::gen3::kTailVoice, said);
        sent = parts;
        const size_t size = ge::gen3::tail_close(room, w.size(), parts);
        const std::span<const uint8_t> message{room, size};
        ge::gen3::BitReader r{message};
        while (r.read_byte() != ge::gen3::kSvcEnd) {
        }
        ge::gen3::MessageNews news;
        ge::gen3::server_message_detail::read_behind_end(message, r, news);
        CHECK(news.watched == (watched ? commands : std::vector<uint8_t>{}));
        CHECK(news.tail == sent);
      }
}
