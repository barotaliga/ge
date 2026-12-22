// The enhanced cache's own PNGs read row by row (stored_png.hpp): the header, the stored blocks.
//
// ge:summary The stored PNG's header and size checked, its blocks crossed, its rows handed out
// ge:keywords classicenhance cache png stored-png ihdr idat stored-block
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_stored_png_test.cpp
#include "shooters_edge/classic/enhance/stored_png.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <system_error>

#include "core/inflate.hpp"

namespace ge::classic {

namespace {

constexpr size_t kReadAhead = size_t{128} << 10;
constexpr size_t kBlock = 65535;  // the writer's stored blocks
constexpr uint32_t kMostSide = 1u << 15;
// The signature, the header's chunk, the picture's chunk's length and type and its stream's two
// first bytes; and after the picture its Adler-32 and its chunk's checksum, then the end's chunk.
constexpr size_t kHead = 8 + 25 + 8 + 2, kTail = 4 + 4 + 12;

uint32_t get32(const uint8_t* p) {
  return uint32_t{p[0]} << 24 | uint32_t{p[1]} << 16 | uint32_t{p[2]} << 8 | uint32_t{p[3]};
}

}  // namespace

bool StoredPng::open(const std::filesystem::path& path) {
  width = height = 0;
  block_ = 0;
  last_ = false;
  std::error_code ec;
  const uintmax_t size = std::filesystem::file_size(path, ec);
  if (ec || size < kHead + kTail) return false;
  // The stream's own buffer, set before the file is opened, holds the read-ahead: some libraries
  // else fill a read of any size a few kilobytes at a time.
  file_.close();
  held_.resize(kReadAhead);
  file_.pubsetbuf(held_.data(), std::streamsize(held_.size()));
  if (file_.open(path, std::ios::in | std::ios::binary) == nullptr) return false;
  std::array<uint8_t, kHead> head;
  if (!take(head.data(), head.size())) return false;
  static constexpr uint8_t kStart[16] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n',
                                         0,    0,   0,   13,  'I',  'H',  'D',  'R'};
  static constexpr uint8_t kRgba8[5] = {8, 6, 0, 0, 0};
  if (std::memcmp(head.data(), kStart, sizeof kStart) != 0 ||
      std::memcmp(&head[24], kRgba8, sizeof kRgba8) != 0 ||
      core::crc32(&head[12], 17) != get32(&head[29]) || std::memcmp(&head[37], "IDAT", 4) != 0 ||
      (head[41] & 0x0f) != 8 || (head[42] & 0x20) != 0)
    return false;
  const uint32_t w = get32(&head[16]), h = get32(&head[20]);
  if (w == 0 || h == 0 || w > kMostSide || h > kMostSide) return false;
  const uint64_t raw = (uint64_t{w} * 4 + 1) * h;
  const uint64_t blocks = (raw + kBlock - 1) / kBlock;
  if (size != kHead + raw + blocks * 5 + kTail) return false;  // packed, or cut short
  width = int(w);
  height = int(h);
  return true;
}

bool StoredPng::row(uint8_t* rgba) {
  uint8_t filter = 0;
  return data(&filter, 1) && filter == 0 && data(rgba, size_t(width) * 4);
}

bool StoredPng::take(uint8_t* to, size_t n) {
  if (n == 1) {  // a row's filter, from the read-ahead without a call
    const int byte = file_.sbumpc();
    if (byte < 0) return false;
    *to = uint8_t(byte);
    return true;
  }
  return file_.sgetn(reinterpret_cast<char*>(to), std::streamsize(n)) == std::streamsize(n);
}

bool StoredPng::data(uint8_t* to, size_t n) {
  while (n > 0) {
    if (block_ == 0) {
      uint8_t b[5];
      if (last_ || !take(b, sizeof b) || b[0] > 1) return false;  // over 1: a packed block
      const uint32_t length = uint32_t{b[1]} | uint32_t{b[2]} << 8;
      if ((length ^ (uint32_t{b[3]} | uint32_t{b[4]} << 8)) != 0xffff) return false;
      last_ = b[0] == 1;
      block_ = length;
      continue;
    }
    const size_t some = std::min(n, block_);
    if (!take(to, some)) return false;
    block_ -= some;
    to += some;
    n -= some;
  }
  return true;
}

}  // namespace ge::classic
