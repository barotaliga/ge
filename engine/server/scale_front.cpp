// A game's one port in front of its servers, defined.
//
// ge:summary The front defined: the flow table and the datagrams carried each way
// ge:keywords server scaling front flow-table route
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#include "server/scale_front.hpp"

#include <algorithm>
#include <cstring>

#include "net/packet.hpp"

namespace ge::server {

namespace gn = ge::net;

namespace {

constexpr size_t kRows = 1024, kWays = 8;
constexpr uint8_t kSeatedAnswers = 2;

bool seated(const Flow& w, int64_t now_us) {
  return w.answers >= kSeatedAnswers && now_us - w.played_us < kFlowQuietUs;
}

Flow* row_of(Front& f, const gn::Address& peer) {
  uint64_t h = gn::address_hash(peer) ^ f.seed;
  h = (h ^ (h >> 31)) * 0x9e3779b97f4a7c15ull;
  return &f.flows[((h >> 32) % kRows) * kWays];
}

Flow* find(Front& f, const gn::Address& peer) {
  Flow* row = row_of(f, peer);
  for (size_t i = 0; i < kWays; i++)
    if (row[i].peer == peer) return &row[i];
  return nullptr;
}

// A place for `peer`: a free one, else the row's oldest unseated. Null when every one is seated.
Flow* make(Front& f, const gn::Address& peer, int slot, int64_t now_us) {
  Flow* row = row_of(f, peer);
  Flow* best = nullptr;
  for (size_t i = 0; i < kWays; i++) {
    Flow& w = row[i];
    if (w.peer.family == gn::Family::none) {
      best = &w;
      break;
    }
    if (seated(w, now_us)) continue;
    if (best == nullptr || w.heard_us < best->heard_us) best = &w;
  }
  if (best == nullptr) return nullptr;
  *best = Flow{};
  best->peer = peer;
  best->slot = static_cast<int16_t>(slot);
  best->since_us = now_us;
  best->heard_us = now_us;
  return best;
}

FrontServer* server_at(Front& f, int slot) {
  if (slot < 1 || static_cast<size_t>(slot) > f.servers.size()) return nullptr;
  FrontServer& s = f.servers[static_cast<size_t>(slot) - 1];
  return s.at.family == gn::Family::none ? nullptr : &s;
}

// The server that seats another address of `peer`'s host: a player whose router moved its port.
int same_host_slot(const Front& f, const gn::Address& peer, int64_t now_us) {
  for (const Flow& w : f.flows)
    if (w.peer.family != gn::Family::none && gn::same_host(w.peer, peer) && seated(w, now_us))
      return w.slot;
  return 0;
}

void from_peer(Front& f, size_t size, const gn::Address& peer, int64_t now_us) {
  const bool handshake = front_handshake(f.buffer, size);
  const bool movable = handshake && !front_answers_challenge(f.buffer, size);
  Flow* w = find(f, peer);
  if (w != nullptr && server_at(f, w->slot) == nullptr) {
    w->peer = gn::Address{};
    w = nullptr;
  }
  if (w != nullptr && movable && w->slot != f.open && !seated(*w, now_us) &&
      now_us - w->since_us > kFlowMoveUs && server_at(f, f.open) != nullptr) {
    w->slot = static_cast<int16_t>(f.open);
    w->since_us = now_us;
    w->answers = 0;
  }
  int slot = w != nullptr ? w->slot : f.open;
  if (w == nullptr) {
    // Looked for through the whole table, so a few times a second and no more: a flood of game
    // packets from nowhere buys no walk each.
    if (!handshake && now_us >= f.look_us) {
      f.look_us = now_us + 5'000;
      if (const int had = same_host_slot(f, peer, now_us); had != 0) slot = had;
    }
    w = make(f, peer, slot, now_us);
  }
  FrontServer* s = server_at(f, slot);
  if (s == nullptr) {
    f.dropped++;
    return;
  }
  if (w != nullptr) {
    w->heard_us = now_us;
    if (!handshake) w->played_us = now_us;
  }
  const size_t n = gn::front_wrap(f.frame, peer, f.buffer, size);
  if (n == 0 || !gn::transport_send(f.back, s->at, f.frame, n, now_us)) f.dropped++;
  f.in++;
}

void from_server(Front& f, size_t size, const gn::Address& from, int64_t now_us) {
  const gn::FrontFrame type = gn::front_frame(f.buffer, size);
  if (type == gn::FrontFrame::report) {
    uint64_t key = 0;
    gn::FrontReport r;
    if (!gn::front_read_report(f.buffer, size, key, r) || key != f.key || r.slot < 1 ||
        r.slot > f.servers.size()) {
      f.dropped++;
      return;
    }
    FrontServer& s = f.servers[r.slot - size_t{1}];
    s.at = from;
    s.report = std::move(r);
    s.heard_us = now_us;
    return;
  }
  gn::Address peer;
  if (type != gn::FrontFrame::data || !gn::front_peer(f.buffer, size, peer)) return;
  int slot = 0;
  for (size_t i = 0; i < f.servers.size() && slot == 0; i++)
    if (f.servers[i].at == from) slot = static_cast<int>(i) + 1;
  if (slot == 0) {
    f.dropped++;
    return;
  }
  const uint8_t* body = f.buffer + gn::kFrontHeader;
  const size_t length = size - gn::kFrontHeader;
  Flow* w = find(f, peer);
  const bool mine = w != nullptr && w->slot == slot;
  // Its own peer's answer, or the open server's word to anyone.
  const bool answer = mine && (seated(*w, now_us) || now_us - w->heard_us < kFlowQuietUs);
  if (!answer) {
    if (slot != f.open || (w != nullptr && !mine && seated(*w, now_us))) {
      f.dropped++;
      return;
    }
    w = make(f, peer, slot, now_us);
  }
  if (w != nullptr && !front_handshake(body, length)) {
    if (w->answers < kSeatedAnswers) w->answers++;
    w->played_us = now_us;
  }
  if (!gn::transport_send(f.port, peer, body, length, now_us)) f.dropped++;
  f.out++;
}

}  // namespace

bool front_handshake(const uint8_t* data, size_t size) {
  if (size < 4) return true;
  if (data[0] == 0xff && data[1] == 0xff && data[2] == 0xff && data[3] == 0xff) return true;
  if (data[0] == 'g' && data[1] == 'e' && data[2] >= 'A' && data[2] <= 'Z' && data[3] >= 'A' &&
      data[3] <= 'Z')
    return true;
  // The oldest games' control word: the top bit, and the datagram's own length below it.
  if (data[0] == 0x80 && data[1] == 0 && size == (size_t{data[2]} << 8 | data[3])) return true;
  // The engine's own handshake, known by its type byte and its exact size (sealed: 16 more).
  const auto sized = [size](size_t plain) { return size == plain || size == plain + 16; };
  if (size < 5) return false;
  switch (static_cast<gn::PacketType>(data[4])) {
    case gn::PacketType::request:
    case gn::PacketType::response:
      return sized(gn::kMaxPacket);
    case gn::PacketType::challenge:
      return size == 21;
    case gn::PacketType::accept:
      return sized(23);
    case gn::PacketType::deny:
      return sized(14);
    default:
      return false;
  }
}

bool front_answers_challenge(const uint8_t* data, size_t size) {
  constexpr std::string_view kConnect =
      "\xff\xff\xff\xff"
      "connect";
  if (size >= kConnect.size() && std::memcmp(data, kConnect.data(), kConnect.size()) == 0)
    return true;
  return size == gn::kMaxPacket || size == gn::kMaxPacket + 16
             ? static_cast<gn::PacketType>(data[4]) == gn::PacketType::response
             : false;
}

void front_begin(Front& f, uint64_t key, uint64_t seed) {
  f.key = key;
  f.seed = seed;
  f.flows.assign(kRows * kWays, Flow{});
  f.servers.clear();
  f.open = 0;
}

size_t front_step(Front& f, int64_t now_us, size_t most) {
  size_t carried = 0;
  for (bool more = true; more && carried < most;) {
    more = false;
    gn::Address from;
    int n = gn::transport_receive(f.back, f.buffer, sizeof f.buffer, from, now_us);
    if (n >= 0) {
      from_server(f, static_cast<size_t>(n), from, now_us);
      more = true;
      carried++;
    }
    n = gn::transport_receive(f.port, f.buffer, gn::kMaxDatagram, from, now_us);
    if (n >= 0) {
      from_peer(f, static_cast<size_t>(n), from, now_us);
      more = true;
      carried++;
    }
  }
  return carried;
}

void front_open(Front& f, int slot) { f.open = slot; }

void front_drop(Front& f, int slot) {
  if (slot >= 1 && static_cast<size_t>(slot) <= f.servers.size())
    f.servers[static_cast<size_t>(slot) - 1] = FrontServer{};
  for (Flow& w : f.flows)
    if (w.slot == slot) w = Flow{};
  if (f.open == slot) f.open = 0;
}

bool front_line(Front& f, int slot, std::string_view line, int64_t now_us) {
  const FrontServer* s = server_at(f, slot);
  if (s == nullptr) return false;
  const size_t n = gn::front_write_line(f.frame, sizeof f.frame, line);
  return n > 0 && gn::transport_send(f.back, s->at, f.frame, n, now_us);
}

}  // namespace ge::server
