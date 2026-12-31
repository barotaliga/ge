// The lock on the hub's content, defined (lock.hpp).
//
// ge:summary The lock on the hub's content defined: seal, open, the visit's text and its keys
// ge:keywords web lock seal open visit key-ring gelock01
// ge:skill net
// ge:test tests/web_lock_test.cpp
#include "web/lock.hpp"

#include <algorithm>
#include <cstring>

#include "mod/sha256.hpp"

namespace ge::web {

namespace {

constexpr size_t kBound = 8 + 32;  // the head and the id: read as they are, and bound to the rest
constexpr size_t kTagAt = kBound + net::kNonceBytes;
constexpr std::string_view kVisitHead = "ge-visit 1 ";
constexpr size_t kPair = 64;

const uint8_t* bytes_of(std::string_view s) { return reinterpret_cast<const uint8_t*>(s.data()); }

bool hex_digits(std::string_view s) {
  return std::all_of(s.begin(), s.end(),
                     [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

}  // namespace

bool lock_id(std::string_view hex, LockId& out) {
  std::string why;
  return hex.size() == 64 && hex_digits(hex) && net::key_from_hex(hex, out, why);
}

std::string viewer_lock_id(std::string_view name) {
  const std::string of = "viewer/" + std::string(name);
  return mod::sha256_hex(of.data(), of.size());
}

std::string lock_file(std::string_view plain, const LockId& id, const net::Key& key,
                      const uint8_t* nonce) {
  std::string out(kLockBytes + plain.size(), '\0');
  auto* const p = reinterpret_cast<uint8_t*>(out.data());
  std::memcpy(p, kLockHead.data(), kLockHead.size());
  std::memcpy(p + kLockHead.size(), id.data(), id.size());
  std::memcpy(p + kBound, nonce, net::kNonceBytes);
  if (!plain.empty()) std::memcpy(p + kLockBytes, plain.data(), plain.size());
  net::seal(p + kLockBytes, plain.size(), p + kTagAt, key, nonce, p, kBound);
  return out;
}

bool locked_id(std::span<const uint8_t> bytes, LockId& id) {
  if (bytes.size() < kLockBytes || std::memcmp(bytes.data(), kLockHead.data(), 8) != 0)
    return false;
  std::copy_n(bytes.begin() + 8, id.size(), id.begin());
  return true;
}

bool open_locked(std::span<uint8_t> bytes, const net::Key& key, std::span<uint8_t>& out) {
  LockId id;
  if (!locked_id(bytes, id)) return false;
  const std::span<uint8_t> text = bytes.subspan(kLockBytes);
  if (!net::open(text.data(), text.size(), bytes.data() + kTagAt, key, bytes.data() + kBound,
                 bytes.data(), kBound))
    return false;
  out = text;
  return true;
}

std::string write_visit(std::string_view number, const net::Key& hub_public) {
  return std::string(kVisitHead) + std::string(number) + " " + net::key_to_hex(hub_public) + "\n";
}

bool read_visit(std::string_view text, std::string& number, net::Key& hub_public) {
  if (text.substr(0, kVisitHead.size()) != kVisitHead) return false;
  text.remove_prefix(kVisitHead.size());
  if (text.size() < kVisitNumber + 1 + 64 || text[kVisitNumber] != ' ' ||
      !hex_digits(text.substr(0, kVisitNumber)) ||
      !lock_id(text.substr(kVisitNumber + 1, 64), hub_public))
    return false;
  number = std::string(text.substr(0, kVisitNumber));
  return true;
}

net::Key visit_key(const net::Key& my_secret, const net::Key& their_public,
                   const net::Key& page_public, const net::Key& hub_public) {
  return net::box_key(my_secret, their_public, page_public, hub_public);
}

std::string seal_keys(std::span<const std::pair<LockId, net::Key>> keys, const net::Key& visit,
                      std::string_view number, const uint8_t* nonce) {
  constexpr size_t kAt = net::kNonceBytes + net::kTagBytes;
  std::string out(kAt + keys.size() * kPair, '\0');
  auto* const p = reinterpret_cast<uint8_t*>(out.data());
  std::memcpy(p, nonce, net::kNonceBytes);
  uint8_t* to = p + kAt;
  for (const auto& [id, key] : keys) {
    std::memcpy(to, id.data(), 32);
    std::memcpy(to + 32, key.data(), 32);
    to += kPair;
  }
  net::seal(p + kAt, keys.size() * kPair, p + net::kNonceBytes, visit, nonce, bytes_of(number),
            number.size());
  return out;
}

bool open_keys(std::string_view sealed, const net::Key& visit, std::string_view number,
               KeyRing& ring) {
  constexpr size_t kAt = net::kNonceBytes + net::kTagBytes;
  if (sealed.size() < kAt || (sealed.size() - kAt) % kPair != 0) return false;
  std::string text(sealed.substr(kAt));
  auto* const p = reinterpret_cast<uint8_t*>(text.data());
  if (!net::open(p, text.size(), bytes_of(sealed) + net::kNonceBytes, visit, bytes_of(sealed),
                 bytes_of(number), number.size()))
    return false;
  for (size_t at = 0; at < text.size(); at += kPair) {
    LockId id;
    net::Key key;
    std::memcpy(id.data(), p + at, 32);
    std::memcpy(key.data(), p + at + 32, 32);
    ring[id] = key;
  }
  net::wipe(text.data(), text.size());
  return true;
}

std::string visit_url() { return std::string(kUnlockPath) + "visit"; }

std::string keys_url(std::string_view number, std::string_view of) {
  return std::string(kUnlockPath) + std::string(number) + "/" + std::string(of);
}

}  // namespace ge::web
