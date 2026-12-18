// Quake III Arena's adaptive packing (q3/server/q3_adaptive.hpp): packed bytes the original
// program wrote for the same plain bytes, short ones in full and long ones by digest; every one
// unpacked again; the byte added when the bits end on an edge; and damage: a length beyond the
// room, a packed form cut short, nothing at all.
//
// ge:summary Test: Quake III Arena's adaptive packing against the original program's bytes
// ge:keywords test q3 adaptive huffman pack unpack connect measured-bytes cut room
// ge:skill net shooter testing
#include <cstdint>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/adaptive.hpp"

namespace {

std::vector<uint8_t> bytes_of(std::string_view s) { return {s.begin(), s.end()}; }

uint64_t digest(std::span<const uint8_t> bytes) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (const uint8_t b : bytes) h = (h ^ b) * 0x100000001b3ull;
  return h;
}

bool comes_back(const std::vector<uint8_t>& plain) {
  bool cut = true;
  const std::vector<uint8_t> packed = ge::gen3::adaptive_pack(plain);
  return ge::gen3::adaptive_unpack(packed, 65536, cut) == plain && !cut;
}

// What a client's connect packet packs: its settings in quotes.
constexpr std::string_view kConnect =
    "\"\\challenge\\-1403256822\\qport\\48879\\protocol\\68\\name\\UnnamedPlayer\\rate\\25000"
    "\\snaps\\20\\model\\sarge\\headmodel\\sarge\\team_model\\james\\team_headmodel\\*james"
    "\\color1\\4\\color2\\5\\handicap\\100\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1"
    "\\teamtask\\0\\cl_guid\\0123456789ABCDEF0123456789ABCDEF\"";

TEST(short_runs_pack_to_the_measured_bytes) {
  // One new byte value: its eight bits high first, then the byte the edge adds.
  CHECK(ge::gen3::adaptive_pack(bytes_of("a")) == (std::vector<uint8_t>{0x00, 0x01, 0x86, 0x00}));
  CHECK(ge::gen3::adaptive_pack(bytes_of("abababab")) ==
        (std::vector<uint8_t>{0x00, 0x08, 0x86, 0x8c, 0xda, 0x02}));
  CHECK(ge::gen3::adaptive_pack(bytes_of("hello, world")) ==
        (std::vector<uint8_t>{0x00, 0x0c, 0x16, 0x4c, 0xb1, 0x69, 0xec, 0x87, 0x26, 0x08, 0xc4,
                              0xbd, 0xe0, 0xd4, 0x30, 0x01}));
  CHECK(comes_back(bytes_of("a")) && comes_back(bytes_of("abababab")));
  CHECK(comes_back(bytes_of("hello, world")));
}

TEST(a_connect_packets_text_packs_to_the_measured_bytes) {
  const std::vector<uint8_t> packed = ge::gen3::adaptive_pack(bytes_of(kConnect));
  CHECK(kConnect.size() == 279);
  CHECK(packed.size() == 222);
  CHECK(digest(packed) == 0xe815c43430e7224aull);
  CHECK(comes_back(bytes_of(kConnect)));
}

TEST(every_byte_value_packs_to_the_measured_bytes) {
  // 512 bytes that meet every value and many again: the tree at its fullest.
  std::vector<uint8_t> all(512);
  for (size_t i = 0; i < all.size(); i++) all[i] = uint8_t(i * 7 + (i >> 3));
  const std::vector<uint8_t> packed = ge::gen3::adaptive_pack(all);
  CHECK(packed.size() == 797);
  CHECK(digest(packed) == 0x3c82935d6468baeaull);
  CHECK(comes_back(all));
  // One value over and over costs a bit each after the first.
  const std::vector<uint8_t> same(4000, 0x5c);
  CHECK(ge::gen3::adaptive_pack(same).size() == 2 + (8 + 3999 + 8) / 8);
  CHECK(comes_back(same));
}

TEST(nothing_and_too_much_pack_to_nothing) {
  CHECK(ge::gen3::adaptive_pack({}).empty());
  CHECK(ge::gen3::adaptive_pack(std::vector<uint8_t>(ge::gen3::kAdaptiveMost + 1, 1)).empty());
  CHECK(comes_back(std::vector<uint8_t>(ge::gen3::kAdaptiveMost, 1)));
}

TEST(damage_unpacks_to_zeros_and_says_cut) {
  bool cut = false;
  CHECK(ge::gen3::adaptive_unpack({}, 100, cut).empty() && cut);
  const uint8_t one[1] = {0};
  CHECK(ge::gen3::adaptive_unpack(one, 100, cut).empty() && cut);

  // A length beyond the room is cut to the room.
  std::vector<uint8_t> packed = ge::gen3::adaptive_pack(bytes_of("hello, world"));
  std::vector<uint8_t> got = ge::gen3::adaptive_unpack(packed, 5, cut);
  CHECK(got == bytes_of("hello") && !cut);

  // A length that promises more than the bits hold: what is there, then zeros.
  packed[0] = 0x40;
  got = ge::gen3::adaptive_unpack(packed, 65536, cut);
  CHECK(cut && got.size() == 0x400c);
  CHECK(std::vector<uint8_t>(got.begin(), got.begin() + 12) == bytes_of("hello, world"));
  CHECK(got.back() == 0);

  // A packed form cut short keeps its length.
  packed = ge::gen3::adaptive_pack(bytes_of(kConnect));
  packed.resize(40);
  got = ge::gen3::adaptive_unpack(packed, 65536, cut);
  CHECK(cut && got.size() == kConnect.size());
  CHECK(std::vector<uint8_t>(got.begin(), got.begin() + 20) == bytes_of(kConnect.substr(0, 20)));
}

}  // namespace
