// The demo master's upload words, defined: the message signed, the headers written and read.
//
// ge:summary The demo master's upload words defined: the message, the headers, the check
// ge:keywords demo-upload claim signature headers hex
// ge:skill net
// ge:test tests/net_demo_upload_test.cpp
#include "net/demo_upload.hpp"

#include <algorithm>
#include <charconv>

namespace ge::net {

namespace {

// A signature is two key-sized halves, so it is written and read as two keys' hex side by side.
Key signature_half(const Signature& s, size_t half) {
  Key k{};
  std::copy_n(s.begin() + static_cast<std::ptrdiff_t>(half * k.size()), k.size(), k.begin());
  return k;
}

std::string signature_hex(const Signature& s) {
  return key_to_hex(signature_half(s, 0)) + key_to_hex(signature_half(s, 1));
}

bool read_int(std::string_view text, int64_t& out) {
  if (text.empty()) return false;
  const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
  return ec == std::errc() && end == text.data() + text.size();
}

std::string_view trimmed(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
  return s;
}

}  // namespace

std::string upload_message(const UploadClaim& c) {
  return "ge-demo-upload 1\n" + key_to_hex(c.server) + "\n" + std::to_string(c.unix_s) + "\n" +
         std::to_string(c.size) + "\n" + c.sha + "\n";
}

std::string upload_headers(const UploadClaim& c, const SignKeys& keys) {
  const std::string m = upload_message(c);
  const Signature s = sign(keys, reinterpret_cast<const uint8_t*>(m.data()), m.size());
  return "X-Ge-Server: " + key_to_hex(c.server) + "\r\nX-Ge-Claim: " + std::to_string(c.unix_s) +
         " " + std::to_string(c.size) + " " + c.sha + "\r\nX-Ge-Signature: " + signature_hex(s) +
         "\r\n";
}

bool upload_read(std::string_view server_hex, std::string_view claim_text, std::string_view sig_hex,
                 UploadClaim& out, Signature& signature, std::string& error) {
  out = {};
  server_hex = trimmed(server_hex);
  claim_text = trimmed(claim_text);
  sig_hex = trimmed(sig_hex);
  if (server_hex.empty() || claim_text.empty() || sig_hex.empty()) {
    error = "an upload carries the headers X-Ge-Server, X-Ge-Claim and X-Ge-Signature";
    return false;
  }
  std::string why;
  if (!key_from_hex(server_hex, out.server, why)) {
    error = "X-Ge-Server: " + why;
    return false;
  }
  const size_t a = claim_text.find(' ');
  const size_t b = a == std::string_view::npos ? a : claim_text.find(' ', a + 1);
  if (b == std::string_view::npos || !read_int(claim_text.substr(0, a), out.unix_s) ||
      !read_int(claim_text.substr(a + 1, b - a - 1), out.size) || out.size < 1) {
    error = "X-Ge-Claim is '<unix seconds> <size in bytes> <sha-256 hex>'";
    return false;
  }
  out.sha = std::string(claim_text.substr(b + 1));
  bool hex = out.sha.size() == 64;
  for (const char ch : out.sha) hex = hex && ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'));
  if (!hex) {
    error = "X-Ge-Claim's hash is 64 lower-case hex digits";
    return false;
  }
  if (sig_hex.size() != signature.size() * 2) {
    error = "X-Ge-Signature is 128 hex digits";
    return false;
  }
  Key first{};
  Key second{};
  std::string unread;
  if (!key_from_hex(sig_hex.substr(0, 64), first, unread) ||
      !key_from_hex(sig_hex.substr(64), second, unread)) {
    error = "X-Ge-Signature is 128 hex digits";
    return false;
  }
  std::copy(first.begin(), first.end(), signature.begin());
  std::copy(second.begin(), second.end(), signature.begin() + 32);
  return true;
}

bool upload_signed(const UploadClaim& c, const Signature& signature) {
  const std::string m = upload_message(c);
  return sign_check(c.server, signature, reinterpret_cast<const uint8_t*>(m.data()), m.size());
}

}  // namespace ge::net
