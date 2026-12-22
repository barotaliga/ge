// The definitions behind inflate.hpp: a canonical-Huffman decoder (short codes by one table
// look, long ones a bit at a time) and CRC-32 eight bytes a step.
//
// ge:summary The inflater: deflate's stored, fixed and dynamic blocks decoded
// ge:keywords inflate deflate huffman canonical-code length-distance
// ge:skill determinism assets labs
// ge:test tests/lab_raster_test.cpp
#include "core/inflate.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace ge::core {

namespace {

// The bits of a deflate stream, least significant first.
struct Bits {
  std::span<const uint8_t> in;
  size_t at = 0;
  uint32_t acc = 0;
  int have = 0;
  bool bad = false;

  // n is at most 16 (no field is wider), so `have` stays under 24 before a byte goes in.
  uint32_t take(int n) {
    while (have < n && have <= 24) {
      if (at >= in.size()) {
        bad = true;
        return 0;
      }
      acc |= uint32_t(in[at++]) << have;
      have += 8;
    }
    const uint32_t v = acc & (n >= 32 ? ~0u : (1u << n) - 1);
    acc >>= n;
    have -= n;
    return v;
  }
  // Reads ahead until `n` bits are held, as far as the stream goes; whether they are.
  bool fill(int n) {
    while (have < n && have <= 24 && at < in.size()) {
      acc |= uint32_t(in[at++]) << have;
      have += 8;
    }
    return have >= n;
  }
  // To the next byte: the partial byte's bits dropped, and whole bytes read ahead handed back.
  void align() {
    at -= size_t(have / 8);
    acc = 0;
    have = 0;
  }
};

// Codes of up to kFastBits bits are found by one look at the next kFastBits bits; longer ones a
// bit at a time.
constexpr int kFastBits = 9;
struct Fast {
  uint16_t symbol = 0;
  uint8_t length = 0;  // 0: no code of up to kFastBits bits starts so
};

// A canonical Huffman code: how many codes of each length, and the symbols in code order.
struct Code {
  std::array<uint16_t, 16> count{};
  std::vector<uint16_t> symbol;
  std::array<Fast, size_t{1} << kFastBits> fast{};  // by the next kFastBits bits, first bit low
};

bool build(Code& code, std::span<const uint8_t> lengths) {
  code.count.fill(0);
  for (const uint8_t l : lengths) code.count[l]++;
  code.count[0] = 0;
  std::array<uint16_t, 16> offs{};
  int left = 1;
  for (size_t l = 1; l < 16; l++) {
    left = left * 2 - code.count[l];
    if (left < 0) return false;
    offs[l] = static_cast<uint16_t>(offs[l - 1] + code.count[l - 1]);
  }
  code.symbol.assign(lengths.size(), 0);
  for (size_t s = 0; s < lengths.size(); s++) {
    if (lengths[s] != 0) code.symbol[offs[lengths[s]]++] = static_cast<uint16_t>(s);
  }
  // The short codes in the table: canonical codes in symbol order, each read first bit first,
  // so its bits reversed index every entry it begins.
  code.fast.fill(Fast{});
  uint32_t next = 0;
  size_t index = 0;
  for (int l = 1; l < 16; l++) {
    for (int j = 0; j < code.count[size_t(l)]; j++, next++, index++) {
      if (l > kFastBits) continue;
      uint32_t reversed = 0;
      for (int b = 0; b < l; b++) reversed |= ((next >> b) & 1u) << (l - 1 - b);
      for (uint32_t rest = 0; rest < (1u << (kFastBits - l)); rest++)
        code.fast[reversed | (rest << l)] = {code.symbol[index], static_cast<uint8_t>(l)};
    }
    next <<= 1;
  }
  return true;
}

int decode(Bits& bits, const Code& code) {
  if (bits.fill(kFastBits)) {
    const Fast f = code.fast[bits.acc & ((1u << kFastBits) - 1)];
    if (f.length != 0) {
      bits.acc >>= f.length;
      bits.have -= f.length;
      return f.symbol;
    }
  }
  int first = 0;
  int index = 0;
  int value = 0;
  for (size_t l = 1; l < 16; l++) {
    value |= int(bits.take(1));
    if (bits.bad) return -1;
    const int n = code.count[l];
    if (value - n < first) return code.symbol[size_t(index + value - first)];
    index += n;
    first = (first + n) << 1;
    value <<= 1;
  }
  return -1;
}

constexpr std::array<uint16_t, 29> kLenBase{3,  4,  5,  6,   7,   8,   9,   10,  11, 13,
                                            15, 17, 19, 23,  27,  31,  35,  43,  51, 59,
                                            67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::array<uint8_t, 29> kLenExtra{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                            2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::array<uint16_t, 30> kDistBase{
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::array<uint8_t, 30> kDistExtra{0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                             6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

// One block's symbols; false when malformed, or once `out` would pass `most` bytes.
bool codes(Bits& bits, std::vector<uint8_t>& out, const Code& lit, const Code& dist, size_t most) {
  for (;;) {
    const int s = decode(bits, lit);
    if (s < 0) return false;
    if (s < 256) {
      if (out.size() >= most) return false;
      out.push_back(static_cast<uint8_t>(s));
      continue;
    }
    if (s == 256) return true;
    const size_t li = size_t(s - 257);
    if (li >= kLenBase.size()) return false;
    const size_t len = kLenBase[li] + bits.take(kLenExtra[li]);
    const int d = decode(bits, dist);
    if (d < 0 || size_t(d) >= kDistBase.size()) return false;
    const size_t back = kDistBase[size_t(d)] + bits.take(kDistExtra[size_t(d)]);
    if (bits.bad || back > out.size() || len > most - out.size()) return false;
    const size_t from = out.size() - back;
    const size_t at = out.size();
    out.resize(at + len);
    for (size_t k = 0; k < len; k++) out[at + k] = out[from + k];
  }
}

bool dynamic(Bits& bits, Code& lit, Code& dist) {
  const size_t nlen = bits.take(5) + 257;
  const size_t ndist = bits.take(5) + 1;
  const size_t ncode = bits.take(4) + 4;
  constexpr std::array<uint8_t, 19> kOrder{16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                           11, 4,  12, 3, 13, 2, 14, 1, 15};
  std::array<uint8_t, 19> cl{};
  for (size_t i = 0; i < ncode; i++) cl[kOrder[i]] = static_cast<uint8_t>(bits.take(3));
  Code clc;
  if (bits.bad || !build(clc, cl)) return false;
  std::vector<uint8_t> lengths;
  lengths.reserve(nlen + ndist);
  while (lengths.size() < nlen + ndist) {
    const int s = decode(bits, clc);
    if (s < 0) return false;
    if (s < 16) {
      lengths.push_back(static_cast<uint8_t>(s));
      continue;
    }
    uint8_t v = 0;
    size_t rep = 0;
    if (s == 16) {
      if (lengths.empty()) return false;
      v = lengths.back();
      rep = 3 + bits.take(2);
    } else if (s == 17) {
      rep = 3 + bits.take(3);
    } else {
      rep = 11 + bits.take(7);
    }
    if (lengths.size() + rep > nlen + ndist) return false;
    lengths.insert(lengths.end(), rep, v);
  }
  return !bits.bad && build(lit, std::span(lengths).first(nlen)) &&
         build(dist, std::span(lengths).subspan(nlen));
}

// The deflate blocks in `bits` into `out` (empty), to the last block; false when malformed, or as
// soon as they pass `most` bytes, so a small file cannot unpack into all the memory there is.
bool inflate_blocks(Bits& bits, std::vector<uint8_t>& out, size_t most = SIZE_MAX) {
  Code fixed_lit;
  Code fixed_dist;
  {
    std::array<uint8_t, 288> l{};
    for (size_t i = 0; i < 288; i++) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    std::array<uint8_t, 30> d{};
    d.fill(5);
    build(fixed_lit, l);
    build(fixed_dist, d);
  }
  for (bool last = false; !last;) {
    last = bits.take(1) != 0;
    const uint32_t type = bits.take(2);
    if (bits.bad) return false;
    if (type == 0) {
      bits.align();
      if (bits.at + 4 > bits.in.size()) return false;
      const size_t len = bits.in[bits.at] | (size_t(bits.in[bits.at + 1]) << 8);
      const size_t nlen = bits.in[bits.at + 2] | (size_t(bits.in[bits.at + 3]) << 8);
      bits.at += 4;
      if ((len ^ 0xffff) != nlen || bits.at + len > bits.in.size() || len > most - out.size()) {
        return false;
      }
      out.insert(out.end(), bits.in.begin() + long(bits.at), bits.in.begin() + long(bits.at + len));
      bits.at += len;
    } else if (type == 1) {
      if (!codes(bits, out, fixed_lit, fixed_dist, most)) return false;
    } else if (type == 2) {
      Code lit;
      Code dist;
      if (!dynamic(bits, lit, dist) || !codes(bits, out, lit, dist, most)) return false;
    } else {
      return false;
    }
  }
  return true;
}

}  // namespace

std::optional<std::vector<uint8_t>> inflate_zlib(std::span<const uint8_t> stream) {
  if (stream.size() < 6 || (stream[0] & 0x0f) != 8 || ((stream[0] << 8) | stream[1]) % 31 != 0 ||
      (stream[1] & 0x20) != 0) {
    return std::nullopt;
  }
  Bits bits{stream.subspan(2, stream.size() - 6)};
  std::vector<uint8_t> out;
  if (!inflate_blocks(bits, out)) return std::nullopt;
  uint32_t a = 1;
  uint32_t b = 0;
  // The two sums brought back under 65521 every 5552 bytes: the most that cannot overflow them.
  for (size_t i = 0; i < out.size();) {
    const size_t end = i + std::min<size_t>(5552, out.size() - i);
    for (; i < end; i++) {
      a += out[i];
      b += a;
    }
    a %= 65521;
    b %= 65521;
  }
  const size_t t = stream.size() - 4;
  const uint32_t want = (uint32_t(stream[t]) << 24) | (uint32_t(stream[t + 1]) << 16) |
                        (uint32_t(stream[t + 2]) << 8) | uint32_t(stream[t + 3]);
  if (((b << 16) | a) != want) return std::nullopt;
  return out;
}

std::optional<std::vector<uint8_t>> inflate_raw(std::span<const uint8_t> stream,
                                                size_t expected_size) {
  Bits bits{stream};
  std::vector<uint8_t> out;
  // The size is the file's word for it: a damaged one is not worth its memory up front.
  out.reserve(std::min(expected_size, stream.size() * 16));
  if (!inflate_blocks(bits, out, expected_size) || out.size() != expected_size) return std::nullopt;
  return out;
}

std::optional<std::vector<uint8_t>> inflate_raw_any(std::span<const uint8_t> stream, size_t most) {
  Bits bits{stream};
  std::vector<uint8_t> out;
  if (!inflate_blocks(bits, out, most)) return std::nullopt;
  return out;
}

std::optional<std::vector<uint8_t>> inflate_gzip(std::span<const uint8_t> file) {
  // The header (RFC 1952): magic, deflate, flags, time, extra flags, OS; then the optional
  // fields the flags name. The trailer: the CRC-32 and the size mod 2^32.
  if (file.size() < 18 || file[0] != 0x1f || file[1] != 0x8b || file[2] != 8) return std::nullopt;
  const uint8_t flags = file[3];
  size_t at = 10;
  const size_t end = file.size() - 8;
  if ((flags & 4) != 0) {  // extra field
    if (at + 2 > end) return std::nullopt;
    at += 2 + (file[at] | (size_t(file[at + 1]) << 8));
  }
  for (const uint8_t text : {uint8_t{8}, uint8_t{16}}) {  // name, comment: zero-ended
    if ((flags & text) == 0) continue;
    while (at < end && file[at] != 0) at++;
    at++;
  }
  if ((flags & 2) != 0) at += 2;  // header CRC
  if (at > end) return std::nullopt;
  const auto u32 = [&](size_t i) {
    return uint32_t(file[i]) | (uint32_t(file[i + 1]) << 8) | (uint32_t(file[i + 2]) << 16) |
           (uint32_t(file[i + 3]) << 24);
  };
  auto out = inflate_raw(file.subspan(at, end - at), u32(end + 4));
  if (!out || crc32(out->data(), out->size()) != u32(end)) return std::nullopt;
  return out;
}

namespace {

// CRC-32's tables for eight bytes a step: table[0] is the byte-at-a-time table, table[k] a byte's
// effect k bytes further on.
constexpr std::array<std::array<uint32_t, 256>, 8> kCrcTables = [] {
  std::array<std::array<uint32_t, 256>, 8> t{};
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t c = i;
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    t[0][i] = c;
  }
  for (size_t k = 1; k < 8; k++)
    for (size_t i = 0; i < 256; i++) t[k][i] = (t[k - 1][i] >> 8) ^ t[0][t[k - 1][i] & 0xff];
  return t;
}();

}  // namespace

uint32_t crc32(const uint8_t* bytes, size_t n, uint32_t crc) {
  const auto& t = kCrcTables;
  crc = ~crc;
  size_t i = 0;
  for (; i + 8 <= n; i += 8) {
    const uint32_t lo = crc ^ (uint32_t(bytes[i]) | uint32_t(bytes[i + 1]) << 8 |
                               uint32_t(bytes[i + 2]) << 16 | uint32_t(bytes[i + 3]) << 24);
    const uint32_t hi = uint32_t(bytes[i + 4]) | uint32_t(bytes[i + 5]) << 8 |
                        uint32_t(bytes[i + 6]) << 16 | uint32_t(bytes[i + 7]) << 24;
    crc = t[7][lo & 0xff] ^ t[6][(lo >> 8) & 0xff] ^ t[5][(lo >> 16) & 0xff] ^ t[4][lo >> 24] ^
          t[3][hi & 0xff] ^ t[2][(hi >> 8) & 0xff] ^ t[1][(hi >> 16) & 0xff] ^ t[0][hi >> 24];
  }
  for (; i < n; i++) crc = (crc >> 8) ^ t[0][(crc ^ bytes[i]) & 0xff];
  return ~crc;
}

}  // namespace ge::core
