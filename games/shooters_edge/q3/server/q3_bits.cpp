// The bit stream's writer and reader, and the code table both ends share. The table's rows are
// the codes an adaptive coder holds after being fed each byte value as many times as the game's
// own count of it in its traffic; they are a fact of the protocol, held by the test's digest of
// the table and by recordings the original program wrote.
//
// The table's codes derive from the frequency table of Quake III Arena's source release:
// Copyright (C) 1999-2005 Id Software, Inc., GPL-2.0-or-later.
//
// ge:summary Quake III Arena's bit stream: the code table, the writer, the table-driven reader
// ge:keywords q3 bit-stream huffman code-table decode-table kq3codes write_bits read_bits
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_bits_test.cpp
#include "shooters_edge/q3/server/q3_bits.hpp"

#include <array>
#include <bit>
#include <cstring>

namespace shooters_edge::net {

constexpr Q3Code kQ3Codes[256] = {
    {2, 2},    {27, 5},   {72, 7},   {108, 7},  {161, 8},  {17, 8},    {16, 7},    {63, 6},
    {21, 5},   {52, 7},   {105, 7},  {11, 7},   {19, 7},   {45, 6},    {57, 8},    {172, 9},
    {37, 7},   {88, 9},   {496, 9},  {504, 9},  {477, 10}, {1011, 10}, {555, 10},  {803, 10},
    {244, 9},  {397, 10}, {171, 10}, {867, 10}, {491, 10}, {67, 8},    {79, 9},    {212, 8},
    {55, 6},   {211, 10}, {68, 9},   {717, 10}, {965, 10}, {1017, 10}, {781, 10},  {973, 10},
    {148, 9},  {428, 10}, {51, 10},  {20, 10},  {625, 10}, {752, 10},  {500, 9},   {120, 8},
    {39, 7},   {195, 8},  {239, 8},  {407, 9},  {83, 8},   {177, 8},   {13, 9},    {353, 9},
    {7, 9},    {241, 9},  {409, 9},  {401, 10}, {291, 10}, {188, 9},   {324, 9},   {499, 10},
    {207, 8},  {80, 7},   {124, 7},  {4, 7},    {33, 8},   {81, 8},    {128, 9},   {112, 9},
    {317, 9},  {99, 10},  {727, 10}, {881, 10}, {413, 9},  {683, 10},  {455, 10},  {819, 10},
    {300, 9},  {157, 10}, {363, 10}, {875, 10}, {467, 10}, {369, 10},  {483, 10},  {563, 10},
    {215, 10}, {715, 10}, {368, 9},  {168, 9},  {199, 9},  {261, 9},   {235, 9},   {216, 8},
    {243, 9},  {60, 8},   {427, 9},  {399, 9},  {151, 9},  {48, 7},    {65, 8},    {335, 9},
    {28, 6},   {40, 8},   {189, 9},  {196, 9},  {152, 8},  {143, 9},   {12, 8},    {179, 8},
    {133, 8},  {140, 8},  {71, 8},   {121, 8},  {89, 7},   {64, 7},    {23, 8},    {25, 8},
    {75, 8},   {225, 8},  {163, 8},  {115, 8},  {111, 8},  {104, 7},   {8, 7},     {101, 7},
    {31, 6},   {41, 7},   {76, 7},   {125, 7},  {15, 8},   {131, 8},   {1, 8},     {135, 8},
    {103, 8},  {231, 8},  {87, 8},   {116, 8},  {459, 9},  {452, 9},   {129, 9},   {77, 9},
    {305, 9},  {355, 10}, {384, 9},  {983, 10}, {43, 10},  {325, 10},  {107, 10},  {61, 10},
    {811, 10}, {249, 10}, {227, 10}, {581, 10}, {299, 10}, {49, 10},   {1003, 10}, {441, 10},
    {276, 9},  {505, 10}, {307, 10}, {44, 10},  {733, 10}, {449, 10},  {797, 10},  {465, 10},
    {312, 9},  {97, 10},  {739, 10}, {837, 10}, {619, 10}, {205, 10},  {203, 10},  {333, 10},
    {56, 9},   {961, 10}, {573, 10}, {956, 10}, {197, 10}, {940, 10},  {995, 10},  {665, 10},
    {979, 10}, {532, 10}, {515, 10}, {444, 10}, {669, 10}, {897, 10},  {611, 10},  {141, 10},
    {84, 8},   {259, 9},  {93, 8},   {32, 6},   {9, 7},    {967, 10},  {775, 10},  {184, 8},
    {497, 9},  {556, 10}, {69, 10},  {3, 10},   {285, 10}, {453, 10},  {845, 10},  {29, 10},
    {0, 9},    {953, 10}, {221, 10}, {385, 10}, {269, 10}, {185, 10},  {461, 10},  {916, 10},
    {445, 10}, {404, 10}, {909, 10}, {344, 10}, {957, 10}, {193, 10},  {989, 10},  {248, 10},
    {209, 9},  {145, 9},  {153, 10}, {760, 10}, {35, 10},  {113, 10},  {723, 10},  {913, 10},
    {73, 7},   {561, 10}, {263, 10}, {609, 10}, {547, 10}, {24, 8},    {517, 10},  {705, 10},
    {471, 10}, {240, 10}, {709, 10}, {768, 10}, {977, 10}, {936, 10},  {541, 10},  {1280, 11},
    {5, 10},   {856, 10}, {761, 10}, {424, 10}, {697, 10}, {653, 10},  {47, 7},    {36, 6},
};

namespace {

// The one code that stands for no byte value.
constexpr Q3Code kNoValue = {256, 11};
constexpr uint16_t kNoValueRow = 0xFFFF;

// Every pattern of the next kQ3LongestCode bits to the byte value its leading code stands for
// (bits 4 up) and that code's length (bits 0 to 3); kNoValueRow for the one that is none.
constexpr std::array<uint16_t, 1 << kQ3LongestCode> decode_rows() {
  std::array<uint16_t, 1 << kQ3LongestCode> rows{};
  for (int v = 0; v <= 256; v++) {
    const Q3Code c = v < 256 ? kQ3Codes[v] : kNoValue;
    for (uint32_t high = 0; high < (1u << (kQ3LongestCode - c.length)); high++)
      rows[c.bits | (high << c.length)] = v < 256 ? uint16_t((v << 4) | c.length) : kNoValueRow;
  }
  return rows;
}
constexpr std::array<uint16_t, 1 << kQ3LongestCode> kDecode = decode_rows();

// `count` bits (at most 16) of `bits` put at `bit`, each byte cleared as its first bit lands.
inline void put(uint8_t* out, size_t& bit, uint32_t bits, int count) {
  while (count > 0) {
    const size_t at = bit >> 3;
    const int used = int(bit & 7);
    const int take = count < 8 - used ? count : 8 - used;
    const uint8_t piece = uint8_t((bits & ((1u << take) - 1)) << used);
    out[at] = used ? uint8_t(out[at] | piece) : piece;
    bits >>= take;
    bit += size_t(take);
    count -= take;
  }
}

// The next `count` bits (at most 16) from `bit`, zeros past the buffer's end; `bit` not moved.
inline uint32_t peek(std::span<const uint8_t> in, size_t bit, int count) {
  uint32_t window = 0;
  const size_t at = bit >> 3;
  for (size_t i = 0; i < 3; i++)
    if (at + i < in.size()) window |= uint32_t(in[at + i]) << (8 * i);
  return (window >> (bit & 7)) & ((1u << count) - 1);
}

}  // namespace

void Q3BitWriter::write_bits(int32_t value, int bits) {
  if (bits < 0) bits = -bits;
  if (bits == 0 || bits > 32) {
    overflowed = true;
    return;
  }
  // Fewer than four bytes free past the message so far: the value is left out. An empty writer's
  // length counts as 0 here, as its first byte is not begun.
  const size_t length = bit ? size() : 0;
  if (out.size() < length + 4) {
    overflowed = true;
    return;
  }
  uint32_t v = bits == 32 ? uint32_t(value) : uint32_t(value) & ((1u << bits) - 1);
  if (const int loose = bits & 7) {
    put(out.data(), bit, v, loose);
    v >>= loose;
    bits -= loose;
  }
  for (; bits > 0; bits -= 8, v >>= 8) {
    const Q3Code c = kQ3Codes[v & 0xFF];
    put(out.data(), bit, c.bits, c.length);
  }
  // The byte the next bit lands in belongs to the message: cleared now, so a message that ends on
  // a byte's edge ends in a zero byte.
  if ((bit & 7) == 0 && (bit >> 3) < out.size()) out[bit >> 3] = 0;
}

void Q3BitWriter::write_float(float f) { write_bits(std::bit_cast<int32_t>(f), 32); }

void Q3BitWriter::write_data(std::span<const uint8_t> bytes) {
  for (uint8_t b : bytes) write_bits(b, 8);
}

void Q3BitWriter::write_string(std::string_view s, size_t room) {
  if (s.size() >= room) s = {};
  for (char ch : s) write_bits(uint8_t(ch) > 127 ? '.' : ch, 8);
  write_bits(0, 8);
}

int32_t Q3BitReader::read_bits(int bits) {
  const bool widen = bits < 0;
  if (widen) bits = -bits;
  if (bits == 0 || bits > 32) return 0;
  const int count = bits;
  uint32_t v = 0;
  int shift = 0;
  if (const int loose = bits & 7) {
    v = peek(in, bit, loose);
    bit += size_t(loose);
    shift = loose;
    bits -= loose;
  }
  for (; bits > 0; bits -= 8, shift += 8) {
    const uint16_t row = kDecode[peek(in, bit, kQ3LongestCode)];
    if (row == kNoValueRow) {
      damaged = true;
      bit += kNoValue.length;
      continue;
    }
    v |= uint32_t(row >> 4) << shift;
    bit += row & 15;
  }
  if (widen && count < 32 && (v & (1u << (count - 1)))) v |= ~((1u << count) - 1);
  return int32_t(v);
}

int Q3BitReader::read_byte() {
  const int v = read_bits(8);
  return run_out() ? -1 : v;
}

int Q3BitReader::read_short() {
  const int v = read_bits(-16);
  return run_out() ? -1 : v;
}

int32_t Q3BitReader::read_long() {
  const int32_t v = read_bits(32);
  return run_out() ? -1 : v;
}

float Q3BitReader::read_float() {
  const int32_t v = read_bits(32);
  return run_out() ? -1.0f : std::bit_cast<float>(v);
}

void Q3BitReader::read_data(std::span<uint8_t> into) {
  for (uint8_t& b : into) b = uint8_t(read_byte());
}

namespace {

std::string read_text(Q3BitReader& r, size_t room, bool plain, bool line) {
  std::string s;
  while (s.size() < room - 1) {
    int ch = r.read_byte();
    if (ch <= 0 || (line && ch == '\n')) break;
    if (ch == '%' || (plain && ch > 127)) ch = '.';
    s.push_back(char(ch));
  }
  return s;
}

}  // namespace

std::string Q3BitReader::read_string() { return read_text(*this, kQ3MaxString, true, false); }
std::string Q3BitReader::read_big_string() { return read_text(*this, kQ3BigString, false, false); }
std::string Q3BitReader::read_string_line() { return read_text(*this, kQ3MaxString, false, true); }

}  // namespace shooters_edge::net
