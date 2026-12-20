// THE MODEL READERS' CURSOR: a walk over a file's bytes that refuses a read past the end, an
// offset past it and a count outside its bounds, with the fault naming the file, the part and
// the next step; shared by every reader of the morph kit (read.cpp, compressed.cpp).
//
// ge:summary The morph readers' byte cursor: bounded reads, seeks, counts and the refusal
// ge:keywords cursor refuse bounded-read seek count magic name-field surface-name
// ge:skill morph
// ge:test tests/morph_read_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>

namespace ge::morph::read_detail {

inline constexpr int kMaxSide = 4096;  // a skin or a sprite frame larger than this is damage
inline constexpr int kMaxCount = 1
                                 << 20;  // so is a count of vertices, triangles or frames past this
inline constexpr int kMaxTags3 =
    64;  // the third family's tags a frame (its tools write 16 at most)

class Cursor {
 public:
  Cursor(std::span<const uint8_t> b, const std::string& where, std::string* error)
      : b_(b), where_(where), error_(error) {}
  bool ok() const { return ok_; }
  size_t at() const { return at_; }
  bool need(size_t n, const char* what) {
    if (!ok_) return false;
    if (n > b_.size() - at_) {
      refuse(std::string(what) + " runs past the end (" + std::to_string(n) + " bytes at offset " +
             std::to_string(at_) + " of " + std::to_string(b_.size()) + ")");
    }
    return ok_;
  }
  int32_t i32(const char* what) {
    if (!need(4, what)) return 0;
    const uint8_t* p = b_.data() + at_;
    at_ += 4;
    return int32_t(uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
                   (uint32_t(p[3]) << 24));
  }
  float f32(const char* what) {
    const int32_t v = i32(what);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
  }
  // Moves to `to`, an offset the header gave (refused past the end).
  bool seek(int64_t to, const char* what) {
    if (!ok_) return false;
    if (to < 0 || static_cast<uint64_t>(to) > b_.size()) {
      refuse(std::string(what) + " is at offset " + std::to_string(to) + ", past the end (" +
             std::to_string(b_.size()) + " bytes)");
      return false;
    }
    at_ = static_cast<size_t>(to);
    return true;
  }
  int16_t i16(const char* what) {
    if (!need(2, what)) return 0;
    const uint8_t* p = b_.data() + at_;
    at_ += 2;
    return int16_t(uint16_t(p[0] | (p[1] << 8)));
  }
  const uint8_t* bytes(size_t n, const char* what) {
    if (!need(n, what)) return nullptr;
    const uint8_t* p = b_.data() + at_;
    at_ += n;
    return p;
  }
  // Refuses the file: `what` was wrong; the next step (fetch it again or skip it) is added here.
  void refuse(const std::string& what) {
    if (!ok_) return;
    ok_ = false;
    *error_ = where_ + ": " + what +
              "; next: the file is damaged or not this format, so fetch it again or skip it "
              "(skill: morph)";
  }
  // A count read and held to [lo, hi].
  int count(const char* what, int lo, int hi) {
    const int32_t v = i32(what);
    if (ok_ && (v < lo || v > hi)) {
      refuse(std::string(what) + " is " + std::to_string(v) + ", outside " + std::to_string(lo) +
             ".." + std::to_string(hi));
    }
    return ok_ ? v : 0;
  }

 private:
  std::span<const uint8_t> b_;
  const std::string& where_;
  std::string* error_;
  size_t at_ = 0;
  bool ok_ = true;
};

// A fixed-length name field: up to its first zero.
inline std::string name_of(const uint8_t* p, size_t n) {
  return {reinterpret_cast<const char*>(p), strnlen(reinterpret_cast<const char*>(p), n)};
}

inline bool magic(Cursor& c, const char* m, int version) {
  const uint8_t* p = c.bytes(4, "the magic");
  if (p == nullptr) return false;
  if (std::memcmp(p, m, 4) != 0) {
    c.refuse(std::string("no '") + m + "' magic");
    return false;
  }
  const int32_t v = c.i32("the version");
  if (c.ok() && v != version)
    c.refuse("version " + std::to_string(v) + ", not " + std::to_string(version));
  return c.ok();
}

inline bool starts(std::span<const uint8_t> b, const char* m) {
  return b.size() >= 4 && std::memcmp(b.data(), m, 4) == 0;
}

inline std::string surface_name(const uint8_t* field) {
  std::string name = name_of(field, 64);
  for (char& ch : name) ch = (ch >= 'A' && ch <= 'Z') ? char(ch - 'A' + 'a') : ch;
  if (name.size() > 2 && name[name.size() - 2] == '_') name.resize(name.size() - 2);
  return name;
}

}  // namespace ge::morph::read_detail
