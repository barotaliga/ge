// THE BYTES BOTH RECORDINGS WRITE (qw_record.cpp's multiview, qw_client_record.cpp's client
// recording): little-endian numbers, a scratch writer, and a packed recorder's stream.
//
// ge:summary The little-endian writers, scratch buffer and packed stream both QW recordings share
// ge:keywords record-bytes put_i32 scratch packed-stream zstd-feed
// ge:skill net
// ge:test tests/shooters_edge_qw_record_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

#include "net/wire.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::net::record_bytes {

inline constexpr size_t kBuffer = size_t{1} << 18;  // one record's messages at most, bytes

inline void put_u8(std::vector<uint8_t>& b, int v) { b.push_back(static_cast<uint8_t>(v)); }
inline void put_i32(std::vector<uint8_t>& b, int32_t v) {
  const auto u = static_cast<uint32_t>(v);
  for (int i = 0; i < 4; i++) put_u8(b, static_cast<int>((u >> (8 * i)) & 0xFF));
}
inline void put_f32(std::vector<uint8_t>& b, float f) {
  uint32_t u = 0;
  std::memcpy(&u, &f, sizeof u);
  put_i32(b, static_cast<int32_t>(u));
}
inline void put_i16(std::vector<uint8_t>& b, int v) {
  put_u8(b, v & 0xFF);
  put_u8(b, (v >> 8) & 0xFF);
}

// A scratch writer of up to kBuffer bytes.
struct Scratch {
  std::vector<uint8_t> buf = std::vector<uint8_t>(kBuffer);
  gn::Writer w = gn::make_writer(buf.data(), buf.size());
  std::span<const uint8_t> bytes() const { return {buf.data(), w.overflow ? 0 : w.size}; }
};

// A packed recorder's new plain bytes fed to its stream (flushed every kPackFlushBytes).
template <typename R>
inline void feed(R& r) {
  if (!r.packed || r.bytes.empty()) return;
  ge::vfs::zstd_write(r.pack, r.bytes);
  r.plain += static_cast<int64_t>(r.bytes.size());
  r.bytes.clear();
  if (r.plain - r.flushed_at >= kPackFlushBytes) {
    ge::vfs::zstd_flush(r.pack);
    r.flushed_at = r.plain;
  }
}

template <typename R>
inline void begin_pack(R& r, int level) {
  r.packed = level > 0;
  if (r.packed) ge::vfs::zstd_begin(r.pack, {std::clamp(level, 1, 22), 0, false});
}

// A packed recorder's stream ended and its file moved into `bytes`.
template <typename R>
inline void end_pack(R& r) {
  if (!r.packed || r.pack.ended) return;
  feed(r);
  ge::vfs::zstd_end(r.pack);
  r.bytes = std::move(r.pack.out);
}

}  // namespace shooters_edge::net::record_bytes
