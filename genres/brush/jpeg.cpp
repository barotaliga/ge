// Copyright (C) 1991-1995 Thomas G. Lane, the Independent JPEG Group (the arithmetic of the
// inverse transform, the chroma filter and the colour conversion, kept so a picture decodes to
// the same bytes).
// Changed for gameengine2: written in C++ in this engine's structure, names and number rules.
//
// The JPEG reader (jpeg.hpp): the file's segments into a frame, its tables and its scans; each
// scan's bits into blocks of coefficients; each block into samples; the planes into RGBA.
//
// ge:summary The JPEG reader: segments, Huffman scans, the 8-point transform, chroma spread, colour
// ge:keywords jpeg decode_jpeg huffman scan restart quantizer transform chroma triangle-filter
// ge:skill brush
// ge:test tests/brush_jpeg_test.cpp
#include "brush/jpeg.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace ge::brush {

namespace {

// Where each of a block's 64 coefficients goes, in the order the file keeps them: entry k is the
// place (row * 8 + column) of the kth, walking the block's diagonals back and forth.
constexpr std::array<uint8_t, 64> diagonal_places() {
  std::array<uint8_t, 64> at{};
  size_t k = 0;
  for (int sum = 0; sum < 15; ++sum) {
    for (int i = 0; i <= sum; ++i) {
      const int row = sum % 2 == 1 ? i : sum - i;
      const int col = sum - row;
      if (row < 8 && col < 8) at[k++] = uint8_t(row * 8 + col);
    }
  }
  return at;
}
constexpr std::array<uint8_t, 64> kPlace = diagonal_places();

// The file read a byte at a time; past its end every byte is 0 and `ran_out` is set.
struct Bytes {
  std::span<const uint8_t> all;
  size_t at = 0;
  bool ran_out = false;

  int u8() {
    if (at < all.size()) return all[at++];
    ran_out = true;
    return 0;
  }
  int u16() {
    const int high = u8();
    return high << 8 | u8();
  }
  void skip(size_t n) {
    if (n > all.size() - at) ran_out = true;
    at = std::min(all.size(), at + n);
  }
};

// One Huffman table: codes of 1 to 16 bits handed out in counting order, shortest first.
struct Codes {
  bool given = false;
  int count[17] = {};            // how many codes have each length
  int first[17] = {};            // the first code of each length
  int start[17] = {};            // where that length's symbols begin
  uint8_t symbol[256] = {};      // the symbols in code order
  uint8_t quick_bits[256] = {};  // by the next 8 bits: the code's length when 8 or under, else 0
  uint8_t quick_symbol[256] = {};

  // False when the lengths ask for more codes than exist.
  bool build() {
    int code = 0, index = 0;
    std::memset(quick_bits, 0, sizeof(quick_bits));
    for (int bits = 1; bits <= 16; ++bits) {
      first[bits] = code;
      start[bits] = index;
      for (int i = 0; i < count[bits]; ++i, ++code, ++index) {
        if (code >= 1 << bits) return false;
        if (bits > 8) continue;
        const int room = 8 - bits;
        for (int low = 0; low < 1 << room; ++low) {
          quick_bits[size_t(code << room | low)] = uint8_t(bits);
          quick_symbol[size_t(code << room | low)] = symbol[index];
        }
      }
      code <<= 1;
    }
    given = true;
    return true;
  }
};

// A scan's entropy-coded bytes read as bits, most significant first. A 0xFF byte is followed by a
// stuffed 0 the reader drops; any other byte after it is a marker, and from a marker or the end
// of the file on the bits are zeros (`dry`).
struct Bits {
  const uint8_t* at;
  const uint8_t* end;
  uint32_t window = 0;  // the bits held, from the top
  int held = 0;
  bool dry = false;

  void fill() {
    while (held <= 24) {
      uint32_t byte = 0;
      if (!dry && at < end) {
        byte = *at;
        if (byte != 0xFF) {
          ++at;
        } else if (at + 1 < end && at[1] == 0) {
          at += 2;
        } else {
          dry = true;
          byte = 0;
        }
      } else {
        dry = true;
      }
      window |= byte << (24 - held);
      held += 8;
    }
  }
  // The next `n` bits (1 to 16) without taking them.
  int peek(int n) {
    if (held < n) fill();
    return int(window >> (32 - n));
  }
  void drop(int n) {
    window <<= n;
    held -= n;
  }
  int take(int n) {
    if (n == 0) return 0;
    const int v = peek(n);
    drop(n);
    return v;
  }
  // One symbol of `codes`; 0 when no code matches (damage).
  int symbol(const Codes& codes) {
    const int next = peek(16);
    if (const int quick = codes.quick_bits[size_t(next >> 8)]; quick != 0) {
      drop(quick);
      return codes.quick_symbol[size_t(next >> 8)];
    }
    for (int bits = 9; bits <= 16; ++bits) {
      const int nth = (next >> (16 - bits)) - codes.first[bits];
      if (nth >= 0 && nth < codes.count[bits]) {
        drop(bits);
        return codes.symbol[size_t(codes.start[bits] + nth)];
      }
    }
    drop(16);
    return 0;
  }
  // A coefficient's value from its `size` bits: the top half of the range is positive, the
  // bottom half the negatives counted up from the most negative.
  int value(int size) {
    if (size == 0) return 0;
    const int raw = take(size);
    return raw < 1 << (size - 1) ? raw - (1 << size) + 1 : raw;
  }
  // At a restart: the bits held are dropped and the reader moves past the next restart marker.
  void restart() {
    window = 0;
    held = 0;
    while (at + 1 < end && !(at[0] == 0xFF && at[1] >= 0xD0 && at[1] <= 0xD7)) {
      if (at[0] == 0xFF && at[1] != 0 && at[1] != 0xFF) return;  // another marker: the scan is over
      ++at;
    }
    if (at + 1 < end) {
      at += 2;
      dry = false;
    }
  }
};

// The transform's scale for each frequency k: 1 for 0 and 4, else sqrt(2) cos(k pi / 16). Kept as
// the cosine and the sine of 1, 2 and 3 sixteenths of pi (frequency 8 - k has the sine of k), at
// the nine decimals the bytes depend on.
constexpr double kTurnScale[3][2] = {
    {1.387039845, 0.275899379}, {1.306562965, 0.541196100}, {1.175875602, 0.785694958}};
constexpr double scale_of(int k) {
  if (k % 4 == 0) return 1.0;
  return k < 4 ? kTurnScale[k - 1][0] : kTurnScale[7 - k][1];
}
// The transform's four turns, at the nine decimals the bytes depend on: with c the cosine and s
// the sine of pi / 8, they are 2 (c + s) negated, 2 (c - s), 2 c, and the square root of 2.
const float kMore = float(-2.613125930);
const float kLess = float(1.082392200);
const float kTurn = float(1.847759065);
const float kRoot2 = float(1.414213562);

// Eight samples of a line from its eight scaled frequencies. The frequencies meet in four pairs,
// each as a sum and a gap. The even pairs make the half of the line that mirrors about its
// middle, the odd pairs the half that flips; a sample is the two halves' sum on one side of the
// middle and their difference on the other.
void unfold(const float f[8], float out[8]) {
  static constexpr int kPair[4][2] = {{0, 4}, {2, 6}, {5, 3}, {1, 7}};
  float sum[4], gap[4];
  for (int p = 0; p < 4; ++p) {
    const float a = f[kPair[p][0]], b = f[kPair[p][1]];
    sum[p] = a + b;
    gap[p] = a - b;
  }
  const float bend = gap[1] * kRoot2 - sum[1];
  const float mirrored[4] = {sum[0] + sum[1], gap[0] + bend, gap[0] - bend, sum[0] - sum[1]};
  const float shared = (gap[2] + gap[3]) * kTurn;
  float flipped[4];
  flipped[0] = sum[3] + sum[2];
  flipped[1] = (kMore * gap[2] + shared) - flipped[0];
  flipped[2] = (sum[3] - sum[2]) * kRoot2 - flipped[1];
  flipped[3] = (kLess * gap[3] - shared) + flipped[2];

  // The fourth pair of samples lands either side of the middle, the sum on the right.
  static constexpr int kSumAt[4] = {0, 1, 2, 4}, kGapAt[4] = {7, 6, 5, 3};
  for (int k = 0; k < 4; ++k) {
    out[kSumAt[k]] = mirrored[k] + flipped[k];
    out[kGapAt[k]] = mirrored[k] - flipped[k];
  }
}

// A transform's output as a sample: cut toward zero, divided by 8 to the nearest (halves up),
// lifted by 128 and held to a byte, the whole wrapping every 1024 as a 10-bit table would.
uint8_t sample_of(float v) {
  const int64_t whole = int64_t(v);
  const int wrapped = int((whole + 4) >> 3) & 1023;
  if (wrapped < 128) return uint8_t(wrapped + 128);
  if (wrapped < 512) return 255;
  if (wrapped < 896) return 0;
  return uint8_t(wrapped - 896);
}

struct Component {
  int id = 0;
  int across = 1, down = 1;  // samples a block group, each way
  int quantizer = 0;
  int wide = 0, high = 0;    // its own samples across and down the picture
  int stride = 0, rows = 0;  // its plane: whole blocks
  std::vector<uint8_t> plane;
  float multiplier[64] = {};  // by place: the quantizer's step times the transform's scales
  int dc_codes = 0, ac_codes = 0;
  int last_dc = 0;

  // One block's samples from its coefficients (by place), written at block (bx, by).
  void put_block(const int16_t coefficient[64], int bx, int by) {
    float work[64], line[8], made[8];
    for (int col = 0; col < 8; ++col) {
      for (int k = 0; k < 8; ++k)
        line[k] = float(coefficient[k * 8 + col]) * multiplier[k * 8 + col];
      unfold(line, made);
      for (int k = 0; k < 8; ++k) work[k * 8 + col] = made[k];
    }
    uint8_t* to = plane.data() + size_t(by) * 8 * size_t(stride) + size_t(bx) * 8;
    for (int row = 0; row < 8; ++row, to += stride) {
      unfold(work + size_t(row) * 8, made);
      for (int k = 0; k < 8; ++k) to[k] = sample_of(made[k]);
    }
  }
};

// The widest and the highest picture read: no texture is larger.
constexpr int kMostSide = 8192;

enum class Colour : uint8_t { grey, luma_chroma, rgb };

struct Picture {
  int width = 0, height = 0;
  int most_across = 1, most_down = 1;
  std::vector<Component> parts;
  uint16_t quantizer[4][64] = {};  // by place
  bool quantizer_given[4] = {};
  Codes dc[4], ac[4];
  int restart_every = 0;
  bool jfif = false;
  int adobe_transform = -1;

  Colour colour() const {
    if (parts.size() == 1) return Colour::grey;
    if (jfif) return Colour::luma_chroma;
    if (adobe_transform == 0) return Colour::rgb;
    if (adobe_transform < 0 && parts[0].id == 'R' && parts[1].id == 'G' && parts[2].id == 'B')
      return Colour::rgb;
    return Colour::luma_chroma;
  }
};

bool fail(std::string* why, const char* reason) {
  if (why != nullptr) *why = reason;
  return false;
}

bool read_quantizers(Bytes& in, Picture& pic, std::string* why) {
  int left = in.u16() - 2;
  while (left > 0) {
    const int head = in.u8();
    const int wide = head >> 4, slot = head & 15;
    if (slot > 3 || wide > 1) return fail(why, "a quantizer table's header is damaged");
    for (uint8_t place : kPlace) pic.quantizer[slot][place] = uint16_t(wide ? in.u16() : in.u8());
    pic.quantizer_given[slot] = true;
    left -= 1 + 64 * (wide + 1);
  }
  return !in.ran_out || fail(why, "the file ends inside a quantizer table");
}

bool read_codes(Bytes& in, Picture& pic, std::string* why) {
  int left = in.u16() - 2;
  while (left > 0) {
    const int head = in.u8();
    const int kind = head >> 4, slot = head & 15;
    if (slot > 3 || kind > 1) return fail(why, "a Huffman table's header is damaged");
    Codes& codes = kind == 0 ? pic.dc[slot] : pic.ac[slot];
    int total = 0;
    for (int bits = 1; bits <= 16; ++bits) total += codes.count[bits] = in.u8();
    if (total > 256) return fail(why, "a Huffman table holds more than 256 symbols");
    for (int i = 0; i < total; ++i) codes.symbol[i] = uint8_t(in.u8());
    if (!codes.build()) return fail(why, "a Huffman table's code lengths do not fit");
    left -= 17 + total;
  }
  return !in.ran_out || fail(why, "the file ends inside a Huffman table");
}

bool read_frame(Bytes& in, Picture& pic, std::string* why) {
  in.u16();
  if (in.u8() != 8) return fail(why, "its samples are not 8 bits");
  pic.height = in.u16();
  pic.width = in.u16();
  const int count = in.u8();
  if (count != 1 && count != 3)
    return fail(why, "it has neither one component nor three (a four-colour print picture?)");
  if (pic.width == 0 || pic.height == 0) return fail(why, "its width or height is zero");
  if (pic.width > kMostSide || pic.height > kMostSide)
    return fail(why, "it is more than 8192 samples wide or high");
  if (!pic.parts.empty()) return fail(why, "it holds more than one frame");
  pic.parts.resize(size_t(count));
  for (Component& c : pic.parts) {
    c.id = in.u8();
    const int factors = in.u8();
    c.across = factors >> 4;
    c.down = factors & 15;
    c.quantizer = in.u8();
    if (c.across < 1 || c.across > 4 || c.down < 1 || c.down > 4 || c.quantizer > 3)
      return fail(why, "a component's sampling or quantizer number is out of range");
    pic.most_across = std::max(pic.most_across, c.across);
    pic.most_down = std::max(pic.most_down, c.down);
  }
  if (in.ran_out) return fail(why, "the file ends inside its frame header");
  const int groups_across = (pic.width + 8 * pic.most_across - 1) / (8 * pic.most_across);
  const int groups_down = (pic.height + 8 * pic.most_down - 1) / (8 * pic.most_down);
  for (Component& c : pic.parts) {
    if (pic.most_across % c.across != 0 || pic.most_down % c.down != 0)
      return fail(why, "a component is kept at a size that is no whole fraction of the picture");
    c.wide = (pic.width * c.across + pic.most_across - 1) / pic.most_across;
    c.high = (pic.height * c.down + pic.most_down - 1) / pic.most_down;
    c.stride = groups_across * c.across * 8;
    c.rows = groups_down * c.down * 8;
    c.plane.assign(size_t(c.stride) * size_t(c.rows), 128);
  }
  return true;
}

// One block of `c` off the bits, into samples at block (bx, by).
void read_block(Bits& bits, const Picture& pic, Component& c, int bx, int by) {
  int16_t coefficient[64] = {};
  c.last_dc += bits.value(bits.symbol(pic.dc[c.dc_codes]) & 15);
  coefficient[0] = int16_t(c.last_dc);
  const Codes& ac = pic.ac[c.ac_codes];
  for (int k = 1; k < 64;) {
    const int packed = bits.symbol(ac);
    const int zeros = packed >> 4, size = packed & 15;
    if (size == 0) {
      if (zeros != 15) break;  // the rest of the block is zero
      k += 16;
      continue;
    }
    k += zeros;
    if (k > 63) break;
    coefficient[kPlace[size_t(k++)]] = int16_t(bits.value(size));
  }
  c.put_block(coefficient, bx, by);
}

// A scan: its header at `in`, then its bits. Leaves `in` at the first byte after them.
bool read_scan(Bytes& in, Picture& pic, std::string* why) {
  if (pic.parts.empty()) return fail(why, "a scan comes before the frame header");
  in.u16();
  const int count = in.u8();
  if (count < 1 || count > int(pic.parts.size()))
    return fail(why, "a scan names more components than the picture has");
  Component* scanned[3] = {};
  for (int i = 0; i < count; ++i) {
    const int id = in.u8(), tables = in.u8();
    for (Component& c : pic.parts) {
      if (c.id == id && scanned[i] == nullptr) scanned[i] = &c;
    }
    if (scanned[i] == nullptr) return fail(why, "a scan names a component the picture lacks");
    Component& c = *scanned[i];
    c.dc_codes = tables >> 4;
    c.ac_codes = tables & 15;
    if (c.dc_codes > 3 || c.ac_codes > 3 || !pic.dc[c.dc_codes].given || !pic.ac[c.ac_codes].given)
      return fail(why, "a scan names a Huffman table the file never gave");
    if (!pic.quantizer_given[c.quantizer])
      return fail(why, "a component names a quantizer table the file never gave");
    for (int row = 0; row < 8; ++row) {
      for (int col = 0; col < 8; ++col) {
        c.multiplier[row * 8 + col] = float(double(pic.quantizer[c.quantizer][row * 8 + col]) *
                                            scale_of(row) * scale_of(col));
      }
    }
    c.last_dc = 0;
  }
  const int from = in.u8(), to = in.u8(), approx = in.u8();
  if (in.ran_out) return fail(why, "the file ends inside a scan's header");
  if (from != 0 || to != 63 || approx != 0)
    return fail(why, "a scan covers part of the coefficients (a progressive picture)");

  Bits bits{in.all.data() + in.at, in.all.data() + in.all.size()};
  // The scan's units: block groups when it carries every component, one component's own blocks
  // when it carries one.
  const bool alone = count == 1;
  const Component& one = *scanned[0];
  const int units_across = alone ? (one.wide + 7) / 8 : one.stride / (8 * one.across);
  const int units_down = alone ? (one.high + 7) / 8 : one.rows / (8 * one.down);
  int until_restart = pic.restart_every;
  for (int uy = 0; uy < units_down; ++uy) {
    for (int ux = 0; ux < units_across; ++ux) {
      if (pic.restart_every != 0 && until_restart == 0) {
        bits.restart();
        for (int i = 0; i < count; ++i) scanned[i]->last_dc = 0;
        until_restart = pic.restart_every;
      }
      --until_restart;
      for (int i = 0; i < count; ++i) {
        Component& c = *scanned[i];
        const int bw = alone ? 1 : c.across, bh = alone ? 1 : c.down;
        for (int by = 0; by < bh; ++by) {
          for (int bx = 0; bx < bw; ++bx) read_block(bits, pic, c, ux * bw + bx, uy * bh + by);
        }
      }
    }
  }
  in.at = size_t(bits.at - in.all.data());
  return true;
}

// A component's samples spread to the picture's size, row after row.
std::vector<uint8_t> spread(const Component& c, const Picture& pic) {
  const int by_x = pic.most_across / c.across, by_y = pic.most_down / c.down;
  const size_t w = size_t(pic.width), h = size_t(pic.height);
  std::vector<uint8_t> out(w * h);
  const auto at = [&c](int x, int y) {
    return int(c.plane[size_t(std::clamp(y, 0, c.high - 1)) * size_t(c.stride) +
                       size_t(std::clamp(x, 0, c.wide - 1))]);
  };
  const bool triangle = by_x == 2 && by_y <= 2 && c.wide > 2;
  for (size_t y = 0; y < h; ++y) {
    uint8_t* row = out.data() + y * w;
    const int sy = int(y) / by_y;
    if (!triangle) {
      for (size_t x = 0; x < w; ++x) row[x] = uint8_t(at(int(x) / by_x, sy));
      continue;
    }
    // Each output sample is 3/4 the near input and 1/4 the far one, along the row and, at half
    // height, down the column too (sixteenths then); the right sample of a pair rounds lower.
    const bool tall = by_y == 2;
    const int far_y = y % 2 == 0 ? sy - 1 : sy + 1;
    const auto column = [&](int x) { return tall ? 3 * at(x, sy) + at(x, far_y) : at(x, sy); };
    for (size_t x = 0; x < w; ++x) {
      const int sx = int(x) / 2;
      const bool right = x % 2 == 1;
      const int sum = 3 * column(sx) + column(right ? sx + 1 : sx - 1);
      row[x] = tall ? uint8_t((sum + (right ? 7 : 8)) >> 4) : uint8_t((sum + (right ? 2 : 1)) >> 2);
    }
  }
  return out;
}

uint8_t byte_of(int v) { return uint8_t(std::clamp(v, 0, 255)); }

}  // namespace

std::optional<assets::Image> decode_jpeg(std::span<const uint8_t> bytes, std::string* why) {
  Bytes in{bytes};
  if (in.u8() != 0xFF || in.u8() != 0xD8) {
    fail(why, "it does not start as a JPEG does");
    return std::nullopt;
  }
  Picture pic;
  bool scanned = false;
  for (bool more = true; more && !in.ran_out;) {
    // The next marker: 0xFF, then a byte that is neither 0 nor 0xFF.
    int marker = 0;
    while (!in.ran_out) {
      if (in.u8() != 0xFF) continue;
      do marker = in.u8();
      while (marker == 0xFF && !in.ran_out);
      if (marker != 0) break;
    }
    if (in.ran_out) break;
    bool ok = true;
    const int frame_kind = marker - 0xC0;  // 0 to 15 for a frame header or one of three tables
    if (marker == 0xD9) {
      more = false;
    } else if (marker == 0xC4) {
      ok = read_codes(in, pic, why);
    } else if (marker == 0xDB) {
      ok = read_quantizers(in, pic, why);
    } else if (marker == 0xDA) {
      ok = read_scan(in, pic, why);
      scanned = scanned || ok;
    } else if (marker == 0xDD) {
      in.u16();
      pic.restart_every = in.u16();
    } else if (frame_kind == 0 || frame_kind == 1) {
      ok = read_frame(in, pic, why);
    } else if (frame_kind > 1 && frame_kind < 16 && frame_kind % 4 != 0) {
      // Every frame header past the two sequential Huffman kinds.
      ok = fail(why, frame_kind == 2
                         ? "it is a progressive JPEG, which is not read: save it as a baseline JPEG"
                         : "it is a lossless, layered or arithmetic-coded JPEG, which is not "
                           "read: save it as a baseline JPEG");
    } else if (marker == 0xE0 || marker == 0xEE) {
      // The two application segments that say how the components are colour.
      // The segment's start is read before its length moves past it: the operands of a sum
      // have no order, and one compiler reads the length first.
      const size_t start = in.at;
      const size_t next = start + size_t(in.u16());
      char tag[5] = {};
      for (char& c : tag) c = char(in.u8());
      if (marker == 0xE0) {
        pic.jfif = pic.jfif || std::memcmp(tag, "JFIF", 4) == 0;
      } else if (std::memcmp(tag, "Adobe", 5) == 0 && next - in.at >= 7) {
        in.skip(6);
        pic.adobe_transform = in.u8();
      }
      in.at = std::min(next, bytes.size());
    } else if (marker != 0x01 && (marker < 0xD0 || marker > 0xD8)) {
      // Any other segment is skipped by its length; a restart or a second start stands alone.
      const int length = in.u16();
      in.skip(size_t(std::max(length - 2, 0)));
    }
    if (!ok) return std::nullopt;
  }
  if (!scanned) {
    fail(why, pic.parts.empty() ? "the file ends before its frame header"
                                : "the file ends before any picture data");
    return std::nullopt;
  }

  assets::Image image;
  image.width = pic.width;
  image.height = pic.height;
  const size_t pixels = size_t(pic.width) * size_t(pic.height);
  image.rgba.resize(pixels * 4);
  std::vector<uint8_t> plane[3];
  for (size_t i = 0; i < pic.parts.size(); ++i) plane[i] = spread(pic.parts[i], pic);
  const Colour colour = pic.colour();
  uint8_t* out = image.rgba.data();
  for (size_t i = 0; i < pixels; ++i, out += 4) {
    const int a = plane[0][i];
    if (colour == Colour::grey) {
      out[0] = out[1] = out[2] = uint8_t(a);
    } else if (colour == Colour::rgb) {
      out[0] = uint8_t(a);
      out[1] = plane[1][i];
      out[2] = plane[2][i];
    } else {
      // Luma and two chroma to red, green and blue in 16-bit fixed point: 1.402 of the red
      // chroma, 1.772 of the blue, and 0.34414 and 0.71414 of them off the green.
      const int blue = plane[1][i] - 128, red = plane[2][i] - 128;
      out[0] = byte_of(a + ((91881 * red + 32768) >> 16));
      out[1] = byte_of(a + ((-22554 * blue + 32768 - 46802 * red) >> 16));
      out[2] = byte_of(a + ((116130 * blue + 32768) >> 16));
    }
    out[3] = 255;
  }
  return image;
}

}  // namespace ge::brush
