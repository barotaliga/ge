// The front link's frames and the server's end of it, defined.
//
// ge:summary The front link defined: wrapping, reports, lines, the server's pipe
// ge:keywords net front-link wrap report line pipe
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#include "net/front_link.hpp"
#include "net/crypto.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace ge::net {

namespace {

constexpr uint8_t kMagic[4] = {'g', 'e', 'F', 'L'};
constexpr size_t kReportFixed = 5 + 8 + 2 * 6 + 1;
constexpr int64_t kReportEveryUs = 1'000'000;

void put(uint8_t* at, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; i++) at[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint64_t take(const uint8_t* at, int bytes) {
  uint64_t v = 0;
  for (int i = 0; i < bytes; i++) v |= static_cast<uint64_t>(at[i]) << (8 * i);
  return v;
}

bool pipe_send(void* ctx, const Address& to, const uint8_t* data, size_t size) {
  auto& l = *static_cast<FrontLink*>(ctx);
  uint8_t out[kFrontFrame];
  const size_t n = front_wrap(out, to, data, size);
  return n > 0 && transport_send(l.link, l.place.front, out, n, l.now_us);
}

int pipe_receive(void* ctx, uint8_t* buffer, size_t capacity, Address& from) {
  auto& l = *static_cast<FrontLink*>(ctx);
  for (;;) {
    Address sender;
    const int n = transport_receive(l.link, l.frame, sizeof l.frame, sender, l.now_us);
    if (n < 0) return -1;
    if (sender != l.place.front) continue;  // another program of this machine
    const auto size = static_cast<size_t>(n);
    const FrontFrame type = front_frame(l.frame, size);
    if (type == FrontFrame::none) continue;
    l.heard_us = l.now_us;
    if (type == FrontFrame::line) {
      if (size > 5) l.lines.emplace_back(reinterpret_cast<const char*>(l.frame) + 5, size - 5);
      continue;
    }
    if (type != FrontFrame::data || !front_peer(l.frame, size, from)) continue;
    l.players++;
    const size_t body = std::min(size - kFrontHeader, capacity);
    std::memcpy(buffer, l.frame + kFrontHeader, body);
    return static_cast<int>(body);
  }
}

}  // namespace

FrontFrame front_frame(const uint8_t* data, size_t size) {
  if (size < 5 || std::memcmp(data, kMagic, 4) != 0 || data[4] < 1 || data[4] > 3)
    return FrontFrame::none;
  return static_cast<FrontFrame>(data[4]);
}

size_t front_wrap(uint8_t* out, const Address& peer, const uint8_t* data, size_t size) {
  if (size > kMaxDatagram) return 0;
  std::memcpy(out, kMagic, 4);
  out[4] = static_cast<uint8_t>(FrontFrame::data);
  out[5] = static_cast<uint8_t>(peer.family);
  std::memcpy(out + 6, peer.bytes, 16);
  put(out + 22, peer.port, 2);
  if (size > 0) std::memcpy(out + kFrontHeader, data, size);
  return kFrontHeader + size;
}

bool front_peer(const uint8_t* frame, size_t size, Address& peer) {
  if (size < kFrontHeader || frame[5] > static_cast<uint8_t>(Family::sim)) return false;
  peer.family = static_cast<Family>(frame[5]);
  std::memcpy(peer.bytes, frame + 6, 16);
  peer.port = static_cast<uint16_t>(take(frame + 22, 2));
  return peer.family != Family::none;
}

size_t front_write_report(uint8_t* out, size_t capacity, uint64_t key, const FrontReport& r) {
  if (capacity < kReportFixed) return 0;
  std::memcpy(out, kMagic, 4);
  out[4] = static_cast<uint8_t>(FrontFrame::report);
  put(out + 5, key, 8);
  put(out + 13, r.slot, 2);
  put(out + 15, r.people, 2);
  put(out + 17, r.seats, 2);
  put(out + 19, r.seated, 2);
  put(out + 21, r.watchers, 2);
  put(out + 23, r.bots, 2);
  out[25] = static_cast<uint8_t>((r.match ? 1 : 0) | (r.recording ? 2 : 0));
  const size_t n = std::min({r.map.size(), capacity - kReportFixed, size_t{64}});
  std::copy_n(r.map.begin(), n, out + kReportFixed);
  return kReportFixed + n;
}

bool front_read_report(const uint8_t* frame, size_t size, uint64_t& key, FrontReport& r) {
  if (size < kReportFixed || front_frame(frame, size) != FrontFrame::report) return false;
  key = take(frame + 5, 8);
  r.slot = static_cast<uint16_t>(take(frame + 13, 2));
  r.people = static_cast<uint16_t>(take(frame + 15, 2));
  r.seats = static_cast<uint16_t>(take(frame + 17, 2));
  r.seated = static_cast<uint16_t>(take(frame + 19, 2));
  r.watchers = static_cast<uint16_t>(take(frame + 21, 2));
  r.bots = static_cast<uint16_t>(take(frame + 23, 2));
  r.match = (frame[25] & 1) != 0;
  r.recording = (frame[25] & 2) != 0;
  r.map.assign(reinterpret_cast<const char*>(frame) + kReportFixed, size - kReportFixed);
  return true;
}

size_t front_write_line(uint8_t* out, size_t capacity, std::string_view line) {
  if (capacity < 5 + line.size()) return 0;
  std::memcpy(out, kMagic, 4);
  out[4] = static_cast<uint8_t>(FrontFrame::line);
  if (!line.empty()) std::memcpy(out + 5, line.data(), line.size());
  return 5 + line.size();
}

std::string front_place_text(const FrontPlace& p) {
  char key[20];
  std::snprintf(key, sizeof key, "%016llx", static_cast<unsigned long long>(p.key));
  return to_string(p.front) + " " + key + " " + std::to_string(p.slot);
}

bool front_place_read(std::string_view text, FrontPlace& p) {
  const size_t a = text.find(' ');
  const size_t b = a == std::string_view::npos ? a : text.find(' ', a + 1);
  if (b == std::string_view::npos || !parse_address(text.substr(0, a), p.front)) return false;
  const std::string_view key = text.substr(a + 1, b - a - 1), slot = text.substr(b + 1);
  const auto k = std::from_chars(key.data(), key.data() + key.size(), p.key, 16);
  const auto s = std::from_chars(slot.data(), slot.data() + slot.size(), p.slot);
  return k.ec == std::errc{} && k.ptr == key.data() + key.size() && s.ec == std::errc{} &&
         s.ptr == slot.data() + slot.size() && p.slot > 0;
}

uint64_t front_secret(uint64_t key) { return secret_hash(key, 0x66726f6e74, 0, 0); }

DatagramPipe front_link_pipe(FrontLink& l) { return {pipe_send, pipe_receive, &l}; }

bool front_link_update(FrontLink& l, const FrontReport& r, int64_t now_us) {
  if (l.said_us < 0) l.heard_us = now_us;
  l.now_us = now_us;
  const bool news = r.people != l.said.people || r.bots != l.said.bots || r.match != l.said.match ||
                    r.seats != l.said.seats;
  if (l.said_us < 0 || news || now_us - l.said_us >= kReportEveryUs) {
    l.said_us = now_us;
    l.said = r;
    uint8_t out[128];
    FrontReport mine = r;
    mine.slot = l.place.slot;
    const size_t n = front_write_report(out, sizeof out, l.place.key, mine);
    transport_send(l.link, l.place.front, out, n, now_us);
  }
  return now_us - l.heard_us < kFrontGoneUs;
}

}  // namespace ge::net
