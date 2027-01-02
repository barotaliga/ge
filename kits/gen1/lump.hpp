// A LUMP READ SAFELY: a walk over one lump's bytes that refuses a read past the end, with the
// fault naming the lump, the record, the field and the next step; the eight-letter names lumps
// call one another by. Shared by every reader of the kit.
//
// ge:summary The kit's byte cursor over a lump, its refusals, and eight-letter lump names
// ge:keywords lump cursor bounded-read refuse lump-name eight-letters upper-case
// ge:keywords lump_reader same_name
// ge:skill gen1
// ge:test tests/gen1_picture_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

namespace ge::gen1 {

using Bytes = std::span<const uint8_t>;

inline char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c; }

// A stored name: up to eight letters, zero padded, turned to upper case.
inline std::string lump_name(const uint8_t* p) {
  std::string name;
  for (int i = 0; i < 8 && p[i] != 0; i++) name.push_back(upper(char(p[i])));
  return name;
}

// Names are compared without regard to case.
inline bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (upper(a[i]) != upper(b[i])) return false;
  return true;
}

// `*error` filled with a lump's fault and the next step; always false, so a reader returns it.
inline bool refuse(std::string* error, std::string_view where, const std::string& what) {
  *error = std::string(where) + ": " + what +
           "; next: the archive is damaged or made for another game, so copy it again from the "
           "original or leave it out (skill: gen1)";
  return false;
}

class LumpReader {
 public:
  LumpReader(Bytes bytes, std::string_view where, std::string* error)
      : bytes_(bytes), where_(where), error_(error) {}

  bool ok() const { return ok_; }
  size_t at() const { return at_; }
  size_t left() const { return bytes_.size() - at_; }

  bool need(size_t n, std::string_view what) {
    if (ok_ && n > left()) {
      fail(std::string(what) + " runs past the end (" + std::to_string(n) + " bytes at " +
           std::to_string(at_) + " of " + std::to_string(bytes_.size()) + ")");
    }
    return ok_;
  }
  bool seek(uint64_t to, std::string_view what) {
    if (ok_ && to > bytes_.size()) {
      fail(std::string(what) + " is at " + std::to_string(to) + ", past the end (" +
           std::to_string(bytes_.size()) + " bytes)");
    }
    if (ok_) at_ = size_t(to);
    return ok_;
  }
  const uint8_t* take(size_t n, std::string_view what) {
    if (!need(n, what)) return nullptr;
    const uint8_t* p = bytes_.data() + at_;
    at_ += n;
    return p;
  }
  uint8_t u8(std::string_view what) {
    const uint8_t* p = take(1, what);
    return p != nullptr ? *p : uint8_t{0};
  }
  uint16_t u16(std::string_view what) {
    const uint8_t* p = take(2, what);
    return p != nullptr ? uint16_t(p[0] | (p[1] << 8)) : uint16_t{0};
  }
  int16_t i16(std::string_view what) { return int16_t(u16(what)); }
  uint32_t u32(std::string_view what) {
    const uint8_t* p = take(4, what);
    if (p == nullptr) return 0;
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
  }
  std::string name(std::string_view what) {
    const uint8_t* p = take(8, what);
    return p != nullptr ? lump_name(p) : std::string();
  }
  // The first fault is kept; the ones it causes are not.
  void fail(const std::string& what) {
    if (!ok_) return;
    ok_ = false;
    refuse(error_, where_, what);
  }

 private:
  Bytes bytes_;
  std::string_view where_;
  std::string* error_;
  size_t at_ = 0;
  bool ok_ = true;
};

}  // namespace ge::gen1
