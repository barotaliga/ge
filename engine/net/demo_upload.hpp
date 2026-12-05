// A RECORDING SENT TO A DEMO MASTER (docs/hub.md § The demo master): the words a game server and
// a hub share for one upload, so the two sides sign and check the same bytes. The server signs
// with its own Ed25519 key (`server.key` in its game folder, the key its match reports are signed
// with): no shared secret is ever sent or kept, and the hub's operator allows a server by its
// public key alone.
//
// The upload is an HTTP POST of the replay file's bytes to `kUploadPath`, with three headers:
//   X-Ge-Server:    the server's public key, 64 hex digits
//   X-Ge-Claim:     "<unix seconds> <size in bytes> <sha-256 in 64 lower-case hex>"
//   X-Ge-Signature: 128 hex digits, the signature of `upload_message(claim)`
// The claim says, before one byte of the body is read, who sends, when, how much and which file,
// so a hub refuses a stranger, a stale or replayed claim, a body over its cap or a file it already
// keeps without reading the body; the body's own hash is then held to the claim.
//
//   UploadClaim c{keys.pub, now_s, size, sha_hex};
//   request headers += upload_headers(c, keys)            // the server
//   upload_read(server_hex, claim_text, signature_hex, c, error) && upload_signed(c, sig)  // hub
//
// ge:summary The demo master's upload words: the claim, its message, its headers and its signature
// ge:keywords demo-master demo-upload upload claim signature ed25519 x-ge-server x-ge-claim
// ge:keywords x-ge-signature upload_message upload_headers upload_read upload_signed server-key
// ge:skill net
// ge:test tests/net_demo_upload_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "net/crypto.hpp"

namespace ge::net {

inline constexpr std::string_view kUploadPath = "/v1/upload";
// How far a claim's time may be from the hub's clock, either way, in seconds.
inline constexpr int64_t kUploadSkewS = 300;

struct UploadClaim {
  Key server{};        // the sender's public key
  int64_t unix_s = 0;  // when it was signed
  int64_t size = 0;    // the body's bytes
  std::string sha;     // the body's SHA-256, 64 lower-case hex digits
};

// The bytes a claim's signature covers: "ge-demo-upload 1\n<key hex>\n<unix_s>\n<size>\n<sha>\n".
std::string upload_message(const UploadClaim& c);
// The three request headers, each ending in "\r\n", signed with `keys` (whose public key is
// `c.server`).
std::string upload_headers(const UploadClaim& c, const SignKeys& keys);
// The three headers' values read into `out` and `signature`; false with what is wrong in `error`
// (a header missing, not hex, a size below 1, a hash not 64 lower-case hex digits).
bool upload_read(std::string_view server_hex, std::string_view claim_text,
                 std::string_view signature_hex, UploadClaim& out, Signature& signature,
                 std::string& error);
// Whether `signature` is the claim's server's over the claim's message.
bool upload_signed(const UploadClaim& c, const Signature& signature);

}  // namespace ge::net
