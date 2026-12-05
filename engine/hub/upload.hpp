// THE DEMO MASTER (docs/hub.md § The demo master): a hub with an archive (`--archive`) takes the
// recordings game servers send it, so one community's demos from a hundred servers land in one
// place, searched on the Demos page, watched in the browser and read by the bots' training. Off
// until the operator names the servers it takes (`--demo-servers=<file>`); a server sends its
// recordings with `sv_demo_master` (server/demo_master.hpp).
//
// WHO MAY SEND: only a server whose public key is on the operator's list, one a line:
//   <64 hex digits> <name> [uploads an hour] [megabytes a day]    # a comment
// (60 an hour and 4096 MB a day when not given). Each upload is signed with that server's own key
// (net/demo_upload.hpp), so nothing secret is ever sent, and taking a key off the list (the file is
// read again when it changes) stops that server at once.
//
// WHAT IS CHECKED, in this order, every refusal answered with what failed and what to do:
//   1. the head, before one byte of the body is read (`upload_head`): an archive is kept; the
//      sender's address has not failed ten signatures in ten minutes; the three headers read; the
//      key is on the list; the signature holds; the claim's time is within kUploadSkewS of the
//      hub's clock; the size is within the cap (`max_bytes`, 64 MiB by default); a file the
//      archive already keeps is answered "already kept" and not sent; the key's uploads this hour
//      and bytes this day are within its caps (both charged here, so a refused body still counts);
//      no more than `max_open` bodies come at once, `max_open_address` from one address.
//   2. the body (`upload_body`): exactly the claimed size; its SHA-256 is the claim's; it is a
//      whole replay file (`upload_whole`: the header, every block whose sum holds, and the
//      trailer a finished recording ends with); then `archive_add` reads its row and keeps it by
//      its hash. No name the sender gives is ever used for a file.
// Every outcome is one line of `<archive>/uploads.log` (time, server, address, hash, size, code).
//
// ge:summary The demo master: allowed servers' signed recordings taken into the hub's archive
// ge:keywords demo-master upload uploads demo-servers allow-list quota rate-limit signature
// ge:keywords upload_head upload_body upload_whole load_upload_servers uploads-log strikes
// ge:keywords per-key-caps retry-after already-kept whole-demo
// ge:skill net
// ge:test tests/hub_upload_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "hub/archive.hpp"
#include "net/demo_upload.hpp"

namespace ge::hub {

struct UploadServer {
  net::Key key{};
  std::string name;
  int per_hour = 60;
  int64_t mb_per_day = 4096;
};

struct UploadConfig {
  int64_t max_bytes = int64_t{64} << 20;  // a file's most
  int max_open = 8;                       // bodies coming at once
  int max_open_address = 2;               // ... from one address
  int strikes = 10;                       // failed signatures from one address before it waits
  int64_t strike_window_s = 600;          // ... counted over this long, and the wait
};

struct UploadUse {
  std::deque<int64_t> times;  // this key's uploads in the last hour
  int64_t day = -1;           // the day (Unix days) `day_bytes` counts
  int64_t day_bytes = 0;
};

struct UploadStats {
  uint64_t kept = 0, duplicates = 0, refused = 0;
};

struct Uploads {
  std::vector<UploadServer> servers;
  UploadConfig config;
  std::unordered_map<std::string, UploadUse> use;                // by key hex
  std::unordered_map<std::string, std::deque<int64_t>> strikes;  // by address: failed signatures
  std::unordered_map<std::string, int> open_by_address;
  int open = 0;
  std::string log_path;  // "" no log
  UploadStats stats;
};

// The operator's list read from `path` into `out.servers` (replacing it); false with the line and
// what is wrong in `error`.
bool load_upload_servers(const std::string& path, Uploads& out, std::string& error);

struct UploadVerdict {
  int code = 0;      // the answer's HTTP status (0: read the body, then `upload_body`)
  std::string what;  // what happened, for the answer and the log
  std::string next;  // what the sender does now
  int retry_s = 0;   // > 0: try again after this long (429, 503)
  net::UploadClaim claim;
  std::string name;      // the sender's name from the list ("" unknown)
  bool counted = false;  // an open body is counted (released by `upload_release`)
};

// The head of an upload judged from its headers' values, `address` the sender's, `now_s` the
// hub's Unix time. `code` 0: read `claim.size` bytes of body and pass them to `upload_body`.
UploadVerdict upload_head(Uploads& u, const Archive* a, std::string_view server_hex,
                          std::string_view claim_text, std::string_view signature_hex,
                          std::string_view address, int64_t now_s);
// The body judged and, when whole, kept: 201 kept, 200 already kept, 400 or 422 refused.
// Releases the open body `head` counted.
UploadVerdict upload_body(Uploads& u, Archive& a, const UploadVerdict& head,
                          std::span<const uint8_t> body, std::string_view address, int64_t now_s);
// An open body dropped (its connection closed before it came whole).
void upload_release(Uploads& u, const UploadVerdict& head, std::string_view address);
// Whether `bytes` are a whole replay file: its header, every block's sum, and the trailer at the
// end. False with where it breaks in `error`.
bool upload_whole(std::span<const uint8_t> bytes, std::string& error);
// The verdict as an HTTP response (a JSON body; `Retry-After` when it has one).
std::string upload_response(const UploadVerdict& v);

}  // namespace ge::hub
