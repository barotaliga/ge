// THE LOCK ON THE HUB'S CONTENT (docs/hub.md § The lock): the hub sends a game's files sealed, and
// the page that draws them holds their keys in memory only. What this is for: a file saved off the
// network, or out of the browser's own store, opens in no other program. What it is not: a page has
// to hold the key to draw, so someone who takes the page apart gets the files.
//
//   a locked file   "GELOCK01", its id (32 bytes), a nonce (24), a tag (16), then the bytes sealed
//                   (net/crypto.hpp's XChaCha20-Poly1305; the head and the id are bound to them)
//   its id          the hash in its URL: a content pack's, a file's own (web/file_list.hpp), or for
//                   a pack beside the viewer the hash of its name (`viewer_lock_id`)
//   its key         one a file, the same for good: so what a browser kept opens on the next visit
//
// A VISIT is how the page gets keys. The page draws a secret and sends its public half; the hub
// answers with the visit's number and its own public half, and both work out the visit's key
// (`visit_key`), which never crosses the network. Keys then come sealed under it (`seal_keys`,
// `open_keys`), so a recorded answer opens nothing. The hub forgets a visit after a quarter of an
// hour (hub/lock.hpp) and the page opens another, whose keys are the same files' same keys.
//
// Every nonce is the caller's, drawn new each time (net/token.hpp's `os_random_bytes`).
//
// ge:summary The lock on the hub's content: a sealed file's bytes, a visit's key, keys on the wire
// ge:keywords web hub lock locked encrypted encryption content key visit seal open drm gelock01
// ge:keywords lock_file open_locked locked_id visit_key seal_keys open_keys viewer_lock_id key-ring
// ge:skill net
// ge:test tests/web_lock_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/crypto.hpp"

namespace ge::web {

using LockId = net::Key;                     // a hash's 32 bytes
using KeyRing = std::map<LockId, net::Key>;  // by the file's id

inline constexpr std::string_view kLockHead = "GELOCK01";
inline constexpr size_t kLockBytes = 8 + 32 + net::kNonceBytes + net::kTagBytes;  // what it adds

// The hash as an id; false when it is not 64 hex digits.
bool lock_id(std::string_view hex, LockId& out);
// The id of a pack beside the viewer (`/viewer/<name>`), as hex.
std::string viewer_lock_id(std::string_view name);

// `plain` locked, in one new string or block of bytes.
std::string lock_file(std::string_view plain, const LockId& id, const net::Key& key,
                      const uint8_t* nonce);
// Whether `bytes` are a locked file, and which.
bool locked_id(std::span<const uint8_t> bytes, LockId& id);
// The locked file in `bytes` opened where it lies: `out` its plain part of them. False, and
// nothing changed, when the key is another's or a byte was.
bool open_locked(std::span<uint8_t> bytes, const net::Key& key, std::span<uint8_t>& out);

// A visit's answer: `ge-visit 1 <number, 32 hex digits> <the hub's public half, 64>`.
std::string write_visit(std::string_view number, const net::Key& hub_public);
bool read_visit(std::string_view text, std::string& number, net::Key& hub_public);
inline constexpr size_t kVisitNumber = 32;
// The key both ends of a visit share, from either's secret and the other's public half.
net::Key visit_key(const net::Key& my_secret, const net::Key& their_public,
                   const net::Key& page_public, const net::Key& hub_public);
// Files' keys as the hub sends them on the visit `number`, and as the page adds them to its ring.
std::string seal_keys(std::span<const std::pair<LockId, net::Key>> keys, const net::Key& visit,
                      std::string_view number, const uint8_t* nonce);
bool open_keys(std::string_view sealed, const net::Key& visit, std::string_view number,
               KeyRing& ring);

// The URLs: a visit opened (the page's public half in the header `kVisitHeader`,
// its ticket in `kTicketHeader`), and on it the
// keys of `of`: one pack's id, or a list's name (`<sha>.files`, `<sha>.finer`: every file in it,
// and the pack's own).
inline constexpr std::string_view kUnlockPath = "/unlock/";
inline constexpr std::string_view kVisitHeader = "x-ge-visit";
inline constexpr std::string_view kTicketHeader = "x-ge-ticket";
// What a page that draws says of the pack it draws from (its hash, or nothing it knows), in the
// text the viewer starts on.
inline constexpr std::string_view kDrawsFrom = ",geFrom:\"";
// A refusal's body (429) that is a wait of the page's, then the seconds.
inline constexpr std::string_view kWaitWord = "wait ";
std::string visit_url();
std::string keys_url(std::string_view number, std::string_view of);

}  // namespace ge::web
