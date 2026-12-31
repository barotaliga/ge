// THE RECORDINGS' NUMBERS (docs/ged/README.md): varints, zigzag, texts and word lists as a `.ged`
// and a
// `.geds` hold them, put onto a byte string and read back with every length checked; the sums.
//
// ge:summary The replay files' varints, texts, word lists and sums, written and read with checks
// ge:keywords varint leb128 zigzag word-list text fnv1a replay-v2 geds put_u put_text put_meta
// ge:skill replay
// ge:test tests/replay_stream_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/stream.hpp"

namespace ge::replay::wire {

inline void put_u(std::vector<uint8_t>& o, uint64_t v) {
  while (v >= 0x80) {
    o.push_back(static_cast<uint8_t>(v | 0x80));
    v >>= 7;
  }
  o.push_back(static_cast<uint8_t>(v));
}
inline void put_s(std::vector<uint8_t>& o, int64_t v) {
  put_u(o, (static_cast<uint64_t>(v) << 1) ^ static_cast<uint64_t>(v >> 63));
}
inline void put_bytes(std::vector<uint8_t>& o, std::span<const uint8_t> b) {
  put_u(o, b.size());
  o.insert(o.end(), b.begin(), b.end());
}
inline void put_text(std::vector<uint8_t>& o, std::string_view s) {
  put_bytes(o, {reinterpret_cast<const uint8_t*>(s.data()), s.size()});
}
inline void put_meta(std::vector<uint8_t>& o, const Meta& m) {
  put_u(o, m.size());
  for (const auto& [k, v] : m) {
    put_text(o, k);
    put_text(o, v);
  }
}

inline uint32_t fnv1a32(std::span<const uint8_t> b) {
  uint32_t h = 2166136261u;
  for (const uint8_t c : b) h = (h ^ c) * 16777619u;
  return h;
}

// Reading: anything past the end sets `bad` and gives nothing.
struct In {
  std::span<const uint8_t> b;
  size_t at = 0;
  bool bad = false;
  uint64_t u() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (at >= b.size()) {
        bad = true;
        return 0;
      }
      const uint8_t c = b[at++];
      v |= static_cast<uint64_t>(c & 0x7F) << shift;
      if ((c & 0x80) == 0) return v;
    }
    bad = true;
    return 0;
  }
  int64_t s() {
    const uint64_t z = u();
    return static_cast<int64_t>(z >> 1) ^ -static_cast<int64_t>(z & 1);
  }
  uint8_t byte() {
    if (at >= b.size()) {
      bad = true;
      return 0;
    }
    return b[at++];
  }
  std::span<const uint8_t> take(size_t n) {
    if (n > b.size() - at) {
      bad = true;
      at = b.size();
      return {};
    }
    const auto r = b.subspan(at, n);
    at += n;
    return r;
  }
  std::span<const uint8_t> bytes() { return take(static_cast<size_t>(u())); }
  std::string text() {
    const auto t = bytes();
    return {reinterpret_cast<const char*>(t.data()), t.size()};
  }
  Meta meta() {
    Meta m;
    const uint64_t n = u();
    for (uint64_t i = 0; i < n && !bad; i++) {
      std::string k = text();
      m.emplace_back(std::move(k), text());
    }
    return m;
  }
  bool magic(const uint8_t* want, size_t n) {
    const auto t = take(n);
    return !bad && std::memcmp(t.data(), want, n) == 0;
  }
};

}  // namespace ge::replay::wire
