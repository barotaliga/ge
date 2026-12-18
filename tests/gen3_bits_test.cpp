// Quake III Arena's bit stream (q3/server/q3_bits.hpp): the code table held by its digest and by
// its shape (a full prefix code with the one spare leaf), a message of mixed values written to the
// bytes the game's own program writes for them (measured) and read back, a message's length and
// where a reader runs out, the writer's room, strings, and the code that is no value.
//
// ge:summary Test: Quake III Arena's bit stream against measured bytes, its code table, its edges
// ge:keywords test q3 bit-stream huffman prefix-code code-table run-out overflow damaged strings
// ge:skill net shooter testing
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/bits.hpp"

namespace {

std::vector<uint8_t> hex(const char* text) {
  std::vector<uint8_t> out;
  for (const char* p = text; *p;) {
    if (*p == ' ') {
      p++;
      continue;
    }
    unsigned v = 0;
    std::sscanf(p, "%2x", &v);
    out.push_back(uint8_t(v));
    p += 2;
  }
  return out;
}

TEST(the_code_table_is_a_full_prefix_code_and_holds_its_digest) {
  // Every code with the spare 11-bit leaf fills the code space exactly (Kraft's sum is 1), and
  // no code begins another.
  uint32_t space = 1u << (ge::gen3::kLongestCode - 11);  // the spare leaf
  uint32_t digest = 2166136261u;
  for (int v = 0; v < 256; v++) {
    const ge::gen3::PrefixCode c = ge::gen3::kPrefixCodes[v];
    CHECK(c.length >= 2 && c.length <= ge::gen3::kLongestCode);
    CHECK(c.bits < (1u << c.length));
    space += 1u << (ge::gen3::kLongestCode - c.length);
    for (int o = 0; o < v; o++) {
      const ge::gen3::PrefixCode d = ge::gen3::kPrefixCodes[o];
      const int shared = c.length < d.length ? c.length : d.length;
      CHECK((c.bits & ((1u << shared) - 1)) != (d.bits & ((1u << shared) - 1)));
    }
    for (uint32_t b : {uint32_t(c.bits & 0xFF), uint32_t(c.bits >> 8), uint32_t(c.length)})
      digest = (digest ^ b) * 16777619u;
  }
  CHECK(space == (1u << ge::gen3::kLongestCode));
  CHECK(ge::gen3::kPrefixCodes[0].length == 2);  // zero, the commonest byte, has the shortest code
  CHECK_MSG(digest == 0x462b0b26u, "the code table's digest moved: " + std::to_string(digest));
}

TEST(mixed_values_match_the_measured_bytes_and_read_back) {
  // What the game's own program writes for this run of values.
  const auto want =
      hex("2b f9 22 97 c6 9b 82 5f 57 57 aa f9 38 18 26 e6 ec 4d ff ce 98 3d c2 bc "
          "a4 9f 36 17");
  uint8_t buf[256];
  std::memset(buf, 0xAA, sizeof(buf));
  ge::gen3::BitWriter w{buf};
  w.write_bits(1, 1);
  w.write_bits(5, 3);
  w.write_byte(0);
  w.write_byte(255);
  w.write_short(-2);
  w.write_long(0x12345678);
  w.write_bits(777, 10);
  w.write_bits(-3, -5);
  w.write_float(1.5f);
  w.write_string("hello \xe9 world");
  w.write_bits(0x1ABCDE, 21);
  CHECK(!w.overflowed);
  CHECK(w.size() == want.size());
  CHECK(std::memcmp(buf, want.data(), want.size()) == 0);

  ge::gen3::BitReader r{{buf, w.size()}};
  CHECK(r.read_bits(1) == 1);
  CHECK(r.read_bits(3) == 5);
  CHECK(r.read_byte() == 0);
  CHECK(r.read_byte() == 255);
  CHECK(r.read_short() == -2);
  CHECK(r.read_long() == 0x12345678);
  CHECK(r.read_bits(10) == 777);
  CHECK(r.read_bits(-5) == -3);
  CHECK(r.read_float() == 1.5f);
  CHECK(r.read_string() == "hello . world");
  CHECK(r.read_bits(21) == 0x1ABCDE);
  CHECK(!r.damaged && !r.run_out() && r.bit == w.bit);
}

TEST(a_message_keeps_a_byte_past_a_value_that_ends_on_an_edge) {
  uint8_t buf[16];
  std::memset(buf, 0xAA, sizeof(buf));
  ge::gen3::BitWriter w{buf};
  w.write_bits(0, 8);  // zero's code is 2 bits
  w.write_bits(0x3F, 6);
  CHECK(w.bit == 8 && w.size() == 2 && buf[1] == 0);

  // A reader of exactly the written bytes reads the values and has not run out; one of a byte
  // fewer has, on its last value.
  ge::gen3::BitReader whole{{buf, 2}};
  CHECK(whole.read_byte() == 0 && whole.read_bits(6) == 0x3F && !whole.run_out());
  ge::gen3::BitReader cut{{buf, 1}};
  CHECK(cut.read_byte() == 0 && !cut.run_out());
  cut.read_bits(6);
  CHECK(cut.run_out());
  CHECK(cut.read_byte() == -1 && cut.read_long() == -1 && cut.read_float() == -1.0f);
  CHECK(cut.read_string().empty());
}

TEST(a_writer_takes_nothing_with_fewer_than_four_bytes_free) {
  uint8_t buf[8];
  ge::gen3::BitWriter w{buf};
  int taken = 0;
  while (!w.overflowed && taken < 100) {
    w.write_byte(0xF7);  // an 11-bit code
    if (!w.overflowed) taken++;
  }
  // 11 bits a value: the message is 2, 3, 5 bytes long after the first three, and the fourth is
  // refused with 3 bytes free.
  CHECK(taken == 3 && w.size() == 5);
  ge::gen3::BitReader r{{buf, w.size()}};
  for (int i = 0; i < taken; i++) CHECK(r.read_byte() == 0xF7);
}

TEST(strings_keep_their_rules) {
  uint8_t buf[4096];
  ge::gen3::BitWriter w{buf};
  w.write_string("100% \xff ok");
  w.write_string(std::string(ge::gen3::kMaxString, 'x'));  // too long: goes as empty
  w.write_string(std::string(ge::gen3::kMaxString, 'y'), ge::gen3::kBigString);
  w.write_string("one\ntwo");
  w.write_string("after");
  ge::gen3::BitReader r{{buf, w.size()}};
  CHECK(r.read_string() == "100. . ok");
  CHECK(r.read_string().empty());
  CHECK(r.read_big_string() == std::string(ge::gen3::kMaxString, 'y'));
  CHECK(r.read_string_line() == "one");
  CHECK(r.read_string() == "two");
  CHECK(r.read_string() == "after");
  CHECK(!r.run_out());
}

TEST(the_spare_code_marks_a_stream_damaged) {
  // 11 bits: 0b00100000000 low bit first is the one code no byte value has.
  const uint8_t bytes[4] = {0x00, 0x01, 0x00, 0x00};
  ge::gen3::BitReader r{bytes};
  CHECK(r.read_byte() == 0 && r.damaged && r.bit == 11);
}

}  // namespace
