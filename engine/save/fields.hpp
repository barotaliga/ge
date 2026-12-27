// FIELDS AS BYTES, for an index or a cache the engine writes and reads itself: whole numbers as
// varints, texts with their length, the lot under a checksum. One function template names a
// record's fields for both ways, so they cannot part:
//
//   template <class Io, class T> void every_field(Io& io, T& t) {   // T const when written
//     field(io, t.name);  many(io, t.list);  for (auto& x : t.list) field(io, x.n);
//   }
//
// A reader of damaged bytes goes no further than their end: `good` turns false and stays so. A
// file a later version must still read is save/file.hpp's (tagged chunks) instead.
//
// ge:summary A record's fields as varints and texts, one function for both ways, under a checksum
// ge:keywords fields bytes varint index cache checksum seal damaged field-out field-in serialize
// ge:skill save
// ge:test tests/save_fields_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ge::save {

struct FieldOut {
  std::vector<uint8_t> bytes;

  void whole(uint64_t v) {
    for (; v >= 0x80; v >>= 7) bytes.push_back(static_cast<uint8_t>(v | 0x80));
    bytes.push_back(static_cast<uint8_t>(v));
  }
  void signed_whole(int64_t v) {
    whole(static_cast<uint64_t>(v) << 1 ^ static_cast<uint64_t>(v >> 63));
  }
  void text(std::string_view s) {
    whole(s.size());
    bytes.insert(bytes.end(), s.begin(), s.end());
  }
  // Last: what `sealed_body` holds them to.
  void seal();
};

struct FieldIn {
  std::span<const uint8_t> bytes;
  size_t at = 0;
  bool good = true;

  uint64_t whole() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (at >= bytes.size()) break;
      const uint8_t b = bytes[at++];
      v |= uint64_t{b & 0x7Fu} << shift;
      if (b < 0x80) return v;
    }
    good = false;
    return 0;
  }
  int64_t signed_whole() {
    const uint64_t v = whole();
    return static_cast<int64_t>(v >> 1) ^ -static_cast<int64_t>(v & 1);
  }
  std::string text() {
    const uint64_t n = whole();
    if (n > bytes.size() - at) {
      good = false;
      return "";
    }
    const char* from = reinterpret_cast<const char*>(bytes.data()) + at;
    at += static_cast<size_t>(n);
    return {from, static_cast<size_t>(n)};
  }
  // A list's length: each of its things takes a byte at least.
  size_t count() {
    const uint64_t n = whole();
    if (n > bytes.size() - at) good = false;
    return good ? static_cast<size_t>(n) : 0;
  }
};

// A field of any whole number, enum, bool or text, and a list's length, each way.
template <class T>
void field(FieldOut& io, const T& v) {
  if constexpr (std::is_same_v<T, std::string>)
    io.text(v);
  else if constexpr (std::is_same_v<T, uint64_t>)
    io.whole(v);
  else
    io.signed_whole(static_cast<int64_t>(v));
}
template <class T>
void field(FieldIn& io, T& v) {
  if constexpr (std::is_same_v<T, std::string>)
    v = io.text();
  else if constexpr (std::is_same_v<T, uint64_t>)
    v = io.whole();
  else
    v = static_cast<T>(io.signed_whole());
}
template <class T>
void many(FieldOut& io, const std::vector<T>& v) {
  io.whole(v.size());
}
template <class T>
void many(FieldIn& io, std::vector<T>& v) {
  v.resize(io.count());
}

// The bytes `seal` was called on without their checksum; false: they are not as they were written.
bool sealed_body(std::span<const uint8_t> bytes, std::span<const uint8_t>& body);

}  // namespace ge::save
