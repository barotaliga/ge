// The stream key and the ingest's address (stream_key.hpp).
//
// ge:summary The key wiped and hidden, an ingest address read apart from it, the services' table
// ge:keywords stream-key redact wipe ingest url parse services ge_stream_key
// ge:skill replay net
// ge:test tests/broadcast_key_test.cpp
#include "broadcast/stream_key.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace ge::broadcast {

namespace {

bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

std::string_view trim(std::string_view s) {
  while (!s.empty() && space(s.front())) s.remove_prefix(1);
  while (!s.empty() && space(s.back())) s.remove_suffix(1);
  return s;
}

// Whether the address starts with this scheme, in any case; it is stepped over.
bool takes(std::string_view& address, std::string_view scheme) {
  const auto same = [](char c, char want) { return c == want || (c | 0x20) == want; };
  if (!std::ranges::equal(address.substr(0, scheme.size()), scheme, same)) return false;
  address.remove_prefix(scheme.size());
  return true;
}

void hide(std::string& text, std::string_view secret) {
  // A key of a letter or two would blank half of every message and protects nothing.
  if (secret.size() < 4) return;
  for (size_t at = text.find(secret); at != std::string::npos; at = text.find(secret, at)) {
    text.replace(at, secret.size(), kKeyHidden);
    at += kKeyHidden.size();
  }
}

}  // namespace

StreamKey::StreamKey(std::string_view text) : text_(trim(text)) {}

StreamKey::StreamKey(StreamKey&& o) noexcept : text_(std::move(o.text_)) { o.wipe(); }

StreamKey& StreamKey::operator=(StreamKey o) noexcept {
  std::swap(text_, o.text_);
  return *this;
}

StreamKey::~StreamKey() { wipe(); }

void StreamKey::wipe() {
  // Through a volatile pointer, or the compiler sees writes nobody reads and drops them.
  text_.resize(text_.capacity());
  volatile char* p = text_.data();
  for (size_t i = 0; i < text_.size(); i++) p[i] = 0;
  text_.clear();
}

std::string redact(std::string_view text, const StreamKey& key) {
  std::string s(text);
  const std::string_view k = key.secret();
  hide(s, k);
  hide(s, k.substr(0, k.find('?')));
  return s;
}

std::string Ingest::url() const {
  std::string s = tls ? "rtmps://" : "rtmp://";
  s += host;
  if (port != (tls ? 443 : 1935)) s.append(":").append(std::to_string(port));
  s.append("/").append(app);
  return s;
}

std::string shown(const Ingest& i) {
  std::string s = i.url();
  s.append("/").append(kKeyHidden);
  return s;
}

bool read_ingest(std::string_view text, Ingest& out, StreamKey& key, std::string& error) {
  out = {};
  key = StreamKey();
  std::string_view s = trim(text);
  if (s == "rtmps:" || s == "rtmp:") {
    // The console reads what follows an unquoted // as a comment.
    error = "the stream's address was cut at its //: put it in quotes";
    return false;
  }
  // An address with no scheme is taken for the safe one.
  out.tls = takes(s, "rtmps://") || !takes(s, "rtmp://");
  out.port = out.tls ? 443 : 1935;
  if (s.find("://") != std::string_view::npos) {
    error = "the stream's address does not start with rtmps:// or rtmp://";
    return false;
  }
  const size_t slash = s.find('/');
  std::string_view host = s.substr(0, slash);
  std::string_view rest =
      slash == std::string_view::npos ? std::string_view() : s.substr(slash + 1);
  if (const size_t at = host.rfind('@'); at != std::string_view::npos) {
    error = "the stream's address holds a user name or a password; give the address alone";
    return false;
  }
  if (const size_t colon = host.rfind(':'); colon != std::string_view::npos) {
    uint32_t port = 0;
    const std::string_view digits = host.substr(colon + 1);
    const bool all =
        !digits.empty() && digits.size() <= 5 &&
        std::all_of(digits.begin(), digits.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (all) {
      for (const char c : digits) port = port * 10 + static_cast<uint32_t>(c - '0');
    }
    if (port == 0 || port > 65535) {
      error = "the stream's address has a port that is not 1 to 65535";
      return false;
    }
    out.port = static_cast<uint16_t>(port);
    host = host.substr(0, colon);
  }
  const size_t next = rest.find('/');
  const std::string_view app = rest.substr(0, next);
  if (host.empty() || app.empty()) {
    error = "the stream's address needs a server and an app, as in rtmps://server/app";
    return false;
  }
  out.host = std::string(host);
  out.app = std::string(app);
  if (next != std::string_view::npos) key = StreamKey(rest.substr(next + 1));
  return true;
}

std::span<const Service> services() {
  static constexpr Service kServices[] = {
      {"twitch", "Twitch", "rtmps://ingest.global-contribute.live-video.net/app", true, false,
       6'000'000},
      {"youtube", "YouTube", "rtmps://a.rtmps.youtube.com/live2", true, true, 0},
  };
  return kServices;
}

const Service* service(std::string_view word) {
  for (const Service& s : services()) {
    if (s.word == word) return &s;
  }
  return nullptr;
}

StreamKey key_from_environment() {
  const char* v = std::getenv("GE_STREAM_KEY");
  return v ? StreamKey(v) : StreamKey();
}

}  // namespace ge::broadcast
