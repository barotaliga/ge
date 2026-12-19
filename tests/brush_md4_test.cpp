// MD4 (brush/md4.hpp) held to RFC 1320's test vectors, and its folded word.
//
// ge:summary Test: MD4 against the RFC 1320 vectors
// ge:keywords test md4 rfc1320 md4_digest md4_word
// ge:skill brush testing
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>

#include "brush/md4.hpp"
#include "check.hpp"

namespace {

std::string md4_hex(const std::string& text) {
  uint8_t d[16];
  ge::brush::md4_digest({reinterpret_cast<const uint8_t*>(text.data()), text.size()}, d);
  std::string out;
  char b[3];
  for (uint8_t v : d) {
    std::snprintf(b, sizeof b, "%02x", v);
    out += b;
  }
  return out;
}

}  // namespace

TEST(md4_holds_the_rfc_vectors) {
  CHECK(md4_hex("") == "31d6cfe0d16ae931b73c59d7e0c089c0");
  CHECK(md4_hex("a") == "bde52cb31de33e46245e05fbdbd6fb24");
  CHECK(md4_hex("abc") == "a448017aaf21d8525fc10ae87aa6729d");
  CHECK(md4_hex("message digest") == "d9130a8164549fe818874806e1c7014b");
  CHECK(md4_hex("abcdefghijklmnopqrstuvwxyz") == "d79e1c308aa5bbcdeea8ed63df412da9");
  CHECK(md4_hex("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") ==
        "043f8582f241db351ce627e153e7f0e4");
  CHECK(md4_hex("1234567890123456789012345678901234567890123456789012345678901234567890123456"
                "7890") == "e33b4ddc9c38f2199c3e7b164fcc0536");
}

TEST(the_word_folds_the_digest) {
  const std::string text = "abc";
  const std::span<const uint8_t> bytes{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
  uint8_t d[16];
  ge::brush::md4_digest(bytes, d);
  uint32_t fold = 0;
  for (int w = 0; w < 4; w++)
    for (int b = 0; b < 4; b++) fold ^= uint32_t(d[w * 4 + b]) << (8 * b);
  CHECK(ge::brush::md4_word(bytes) == fold);
}
