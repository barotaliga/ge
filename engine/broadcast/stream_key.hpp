// THE STREAM KEY AND WHERE IT GOES (docs/replays.md § Broadcasting to a video service). A stream
// key is a password: whoever has it broadcasts as the player. So it is a type of its own that
// cannot be printed by accident:
//
// - `StreamKey` holds the text and gives it to nobody but the three callers that must have it: the
//   RTMP session that publishes, the key store, and a program's own form. It has no conversion
//   to text and no stream operator, compares only with another key, and wipes its bytes when it
//   goes.
// - `redact` takes a key out of any text that came from elsewhere (a server repeats the stream's
//   name in its refusals), so an error can be shown.
// - `shown(ingest)` is the address as a diagnostic may print it: `rtmps://host/app/<key hidden>`.
//
// AN INGEST is where a stream is sent: `rtmp://` or `rtmps://`, the host, the port (1935, or 443
// for rtmps) and the app. A player who pastes the whole address, key and all, has the key taken off
// it (`read_ingest` gives it back apart), and an address that does not read is never repeated.
//
// THE SERVICES are a short table of addresses, each with what it takes. Nothing here connects.
//
// ge:summary The stream key as a type that cannot be printed, ingest addresses, the services
// ge:keywords stream-key secret redact ingest rtmp rtmps url broadcast service twitch youtube
// ge:skill replay net
// ge:test tests/broadcast_key_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ge::broadcast {

class StreamKey {
 public:
  StreamKey() = default;
  // Spaces and line ends around a pasted key are not part of it.
  explicit StreamKey(std::string_view text);
  StreamKey(const StreamKey& o) : text_(o.text_) {}
  StreamKey(StreamKey&& o) noexcept;
  StreamKey& operator=(StreamKey o) noexcept;
  ~StreamKey();

  bool empty() const { return text_.empty(); }
  bool operator==(const StreamKey& o) const { return text_ == o.text_; }
  // The key itself, for the wire and the store alone: never for a log, a file or a message.
  std::string_view secret() const { return text_; }

 private:
  void wipe();
  std::string text_;
};

inline constexpr std::string_view kKeyHidden = "<key hidden>";

// `text` with every appearance of `key`, and of the key without its query, hidden.
std::string redact(std::string_view text, const StreamKey& key);

struct Ingest {
  bool tls = true;
  std::string host;
  uint16_t port = 443;
  std::string app;  // "app", "live2"

  // The address without a key: what RTMP's `tcUrl` says.
  std::string url() const;
};

// "rtmps://host/app/<key hidden>".
std::string shown(const Ingest& i);

// An address read; what follows the app is a key pasted with it, into `key`. False, with a reason
// that never repeats the text, when it is no RTMP address.
bool read_ingest(std::string_view text, Ingest& out, StreamKey& key, std::string& error);

// A service a player streams to.
struct Service {
  std::string_view word;     // the setting's
  std::string_view name;     // the player's
  std::string_view address;  // its ingest
  bool aac_only;             // takes AAC sound and no Opus
  bool takes_av1;            // AV1 pictures, by Enhanced RTMP
  int64_t most_bitrate;      // bits a second its viewers' side takes (0: no limit named)
};
std::span<const Service> services();
const Service* service(std::string_view word);

// GE_STREAM_KEY, for a program with nobody at it; empty when it is not set.
StreamKey key_from_environment();

}  // namespace ge::broadcast
