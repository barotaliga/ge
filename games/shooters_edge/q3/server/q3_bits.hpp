// QUAKE III ARENA'S BIT STREAM: what every in-band message of its protocol is written in, a
// server's and a client's alike, and so every block of a `.dm_68` recording too.
//
// A VALUE of n bits goes out low bits first. Its low `n mod 8` bits are written as they are, one
// bit each; the whole bytes above them, low byte first, each as its PREFIX CODE: a fixed code of 2
// to 11 bits a byte value (short for the values a game sends most, zero above all), the same table
// on both ends (q3_bits.cpp), never adapted to the stream. Bits fill each byte of the buffer from
// its lowest bit up. A signed value is written in two's complement and widened by its top bit when
// read.
//
// THE LENGTH of a written message is the byte the next bit would land in, counted in: one more
// than the bits need when they end on a byte's edge, so a message's last value never touches its
// last bit. A reader says it has `run_out` once it stands on or past the buffer's last byte's end
// (a read that ends exactly there has run out too), and from then on reads zeros.
//
// ROOM. A writer takes no value once fewer than four bytes of its buffer are free (`overflowed`,
// the value lost): a snapshot's builder asks before each entity, so both ends of a link agree on
// what fits.
//
// DAMAGE. One 11-bit code stands for no byte value; a stream that holds it is not this protocol's
// (`damaged`, and the byte reads as 0).
//
// ge:summary Quake III Arena's bit stream: values low bits first, whole bytes as fixed prefix codes
// ge:keywords q3 bit-stream bitstream huffman prefix-code q3bitwriter q3bitreader write_bits
// ge:keywords read_bits run_out overflowed damaged message-length dm_68 protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_bits_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace shooters_edge::net {

constexpr size_t kQ3MaxMessage = 16384;  // the largest message, in bytes
constexpr size_t kQ3MaxString = 1024;    // a string's room, its end in
constexpr size_t kQ3BigString = 8192;    // a big string's (a config string's)

// A byte value's prefix code: `length` bits of `bits`, bit 0 first.
struct Q3Code {
  uint16_t bits;
  uint8_t length;
};
// The code of each byte value (256 rows), and the longest one's length.
extern const Q3Code kQ3Codes[256];
constexpr int kQ3LongestCode = 11;

// A message being written into the caller's buffer.
struct Q3BitWriter {
  std::span<uint8_t> out;
  size_t bit = 0;           // the next bit's place
  bool overflowed = false;  // a value did not fit and was left out

  // The message's length in bytes (§ THE LENGTH).
  size_t size() const { return (bit >> 3) + 1; }
  // `value`'s low `bits` bits (1 to 32; a negative count means the same number of bits of a
  // signed value).
  void write_bits(int32_t value, int bits);
  void write_byte(int v) { write_bits(v, 8); }
  void write_short(int v) { write_bits(v, 16); }
  void write_long(int32_t v) { write_bits(v, 32); }
  void write_float(float f);
  void write_data(std::span<const uint8_t> bytes);
  // A string and its end; every character above 127 goes as '.'. One of `room` characters or
  // more goes as the empty string (`room`: kQ3MaxString, or kQ3BigString for a big one).
  void write_string(std::string_view s, size_t room = kQ3MaxString);
};

// A message being read.
struct Q3BitReader {
  std::span<const uint8_t> in;
  size_t bit = 0;
  bool damaged = false;  // a code that is no byte value was read
  // Fields a delta sent as changed that read as what they were (q3_delta.hpp): the sender's
  // record held what the wire does not carry (a negative zero, bits past the field's width).
  uint32_t unchanged_sends = 0;

  // Whether the reader stands on or past the message's end (§ THE LENGTH).
  bool run_out() const { return bit >= in.size() * 8; }
  // `bits` bits as an unsigned value, or widened by its top bit for a negative count.
  int32_t read_bits(int bits);
  // -1 for each of these when the read ran out.
  int read_byte();
  int read_short();  // signed 16 bits
  int32_t read_long();
  float read_float();  // -1 when the read ran out
  void read_data(std::span<uint8_t> into);
  // A string up to its end or the message's: '%' and every character above 127 read as '.';
  // at most `room - 1` characters are kept (a longer one's rest stays in the stream). A big
  // string keeps characters above 127; a line stops at a newline too.
  std::string read_string();
  std::string read_big_string();
  std::string read_string_line();
};

}  // namespace shooters_edge::net
