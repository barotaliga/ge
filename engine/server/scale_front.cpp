// One public port of a game and the server behind it, defined.
//
// ge:summary The front defined: the datagrams carried each way, the door, who is a stranger
// ge:keywords server scaling front route
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#include "server/scale_front.hpp"

#include <algorithm>
#include <cstddef>

#include "net/packet.hpp"

namespace ge::server {

namespace gn = ge::net;

namespace {

constexpr int kSeatedAnswers = 2;

// The bit of `peer` in Heard, and the two windows moved on with the clock.
uint64_t& bit_of(Front& f, const gn::Address& peer, bool before, uint64_t& bit) {
  uint64_t h = gn::address_hash(peer) ^ f.seed;
  h = (h ^ (h >> 31)) * 0x9e3779b97f4a7c15ull;
  bit = uint64_t{1} << (h >> 58);
  return (before ? f.heard.before : f.heard.now)[(h >> 32) % f.heard.now.size()];
}

void hear(Front& f, const gn::Address& peer) {
  uint64_t bit = 0;
  uint64_t& word = bit_of(f, peer, false, bit);
  word |= bit;
}

bool was_heard(Front& f, const gn::Address& peer) {
  uint64_t bit = 0;
  return (bit_of(f, peer, false, bit) & bit) != 0 || (bit_of(f, peer, true, bit) & bit) != 0;
}

void turn_heard(Front& f, int64_t now_us) {
  if (now_us - f.heard.since_us < kHeardUs) return;
  f.heard.before = f.heard.now;
  f.heard.now = {};
  f.heard.since_us = now_us;
}

// A server that was asked to end is there for its last words alone: who comes waits for the next.
bool serves(const Front& f) { return front_up(f) && !f.ending; }

Front::Visitor* visitor(Front& f, const gn::Address& peer) {
  for (Front::Visitor& v : f.visitors)
    if (v.peer == peer) return &v;
  return nullptr;
}

void to_server(Front& f, const gn::Address& peer, const uint8_t* data, size_t size,
               int64_t now_us) {
  const size_t n = front_up(f) ? gn::front_wrap(f.frame, peer, data, size) : 0;
  if (n == 0 || !gn::transport_send(f.back, f.at, f.frame, n, now_us)) {
    f.dropped++;
    return;
  }
  f.in++;
}

// What the sleeper had to say sent: to the public side, or to the server as if from a peer.
void carry(Front& f, int64_t now_us) {
  for (const SleepOut& o : f.said) {
    const auto* data = reinterpret_cast<const uint8_t*>(o.bytes.data());
    if (o.inward) {
      if (sleep_join(f.sleep, data, o.bytes.size())) f.knock_us = now_us;
      to_server(f, o.to, data, o.bytes.size(), now_us);
      continue;
    }
    if (!gn::transport_send(f.port, o.to, data, o.bytes.size(), now_us)) f.dropped++;
    f.out++;
  }
  f.said.clear();
}

void from_peer(Front& f, size_t size, const gn::Address& peer, int64_t now_us) {
  hear(f, peer);
  const bool up = serves(f);
  if (f.sleep.talk != nullptr && front_handshake(f.buffer, size)) {
    const SleepTakes takes = up ? SleepTakes::ours : f.shown ? SleepTakes::all : SleepTakes::joins;
    const size_t waited = f.sleep.waiting.size();
    f.said.clear();
    if (sleep_hear(f.sleep, takes, f.buffer, size, peer, now_us, f.said)) {
      f.news = f.news || f.sleep.waiting.size() > waited;
      carry(f, now_us);
      return;
    }
    if (up && !f.shown && sleep_asks(f.sleep, f.buffer, size)) return;
    if (up && sleep_join(f.sleep, f.buffer, size)) f.knock_us = now_us;
  }
  to_server(f, peer, f.buffer, size, now_us);
}

// What came by the door goes in the same way, and its answer leaves by it.
void from_door(Front& f, size_t size, const gn::Address& peer, int64_t now_us) {
  hear(f, peer);
  Front::Visitor* v = visitor(f, peer);
  if (v == nullptr) {
    v = &*std::min_element(f.visitors.begin(), f.visitors.end(),
                           [](const auto& a, const auto& b) { return a.played_us < b.played_us; });
    *v = {peer, 0, now_us};
  }
  if (!front_handshake(f.buffer, size)) v->played_us = now_us;
  to_server(f, peer, f.buffer, size, now_us);
}

void from_server(Front& f, size_t size, const gn::Address& from, int64_t now_us) {
  const gn::FrontFrame type = gn::front_frame(f.buffer, size);
  if (type == gn::FrontFrame::report) {
    uint64_t key = 0;
    gn::FrontReport r;
    if (!gn::front_read_report(f.buffer, size, key, r) || key != f.key || r.slot != f.slot) {
      f.dropped++;
      return;
    }
    f.news = f.news || !front_up(f);
    f.at = from;
    f.report = std::move(r);
    return;
  }
  gn::Address peer;
  if (type != gn::FrontFrame::data || !gn::front_peer(f.buffer, size, peer)) return;
  if (!front_up(f) || !(from == f.at)) {
    f.dropped++;
    return;
  }
  const uint8_t* body = f.buffer + gn::kFrontHeader;
  const size_t length = size - gn::kFrontHeader;
  const bool game = !front_handshake(body, length);
  if (Front::Visitor* v = visitor(f, peer); v != nullptr && f.door != nullptr) {
    if (game) {
      v->answers++;
      v->played_us = now_us;
    }
    if (!gn::transport_send(*f.door, peer, body, length, now_us)) f.dropped++;
    f.out++;
    return;
  }
  if (f.sleep.talk != nullptr) {
    if (peer == sleep_probe_address()) {
      sleep_learn(f.sleep, body, length);
      return;
    }
    f.said.clear();
    if (!f.ending && sleep_number(f.sleep, peer, body, length, now_us, f.said)) {
      carry(f, now_us);
      return;
    }
    if (f.ending && sleep_beat(f.sleep, peer, body, length, now_us, true)) return;
  }
  if (!game && !was_heard(f, peer)) {
    sleep_beat(f.sleep, peer, body, length, now_us, false);
    if (!f.shown) return;
    f.listed = true;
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

bool front_up(const Front& f) { return f.at.family != gn::Family::none; }

void front_begin(Front& f, int slot, uint64_t key, uint64_t seed) {
  f.slot = slot;
  f.key = key;
  f.sleep.secret = gn::front_secret(key);
  f.seed = seed;
}

size_t front_step(Front& f, int64_t now_us, size_t most) {
  turn_heard(f, now_us);
  size_t carried = 0;
  for (bool more = true; more && carried < most;) {
    more = false;
    gn::Address from;
    const auto take = [&](gn::Transport& t, size_t room, auto&& then) {
      const int n = gn::transport_receive(t, f.buffer, room, from, now_us);
      if (n < 0) return;
      then(f, static_cast<size_t>(n), from, now_us);
      more = true;
      carried++;
    };
    take(f.back, sizeof f.buffer, from_server);
    take(f.port, gn::kMaxDatagram, from_peer);
    if (f.door != nullptr) take(*f.door, gn::kMaxDatagram, from_door);
  }
  return carried;
}

void front_show(Front& f, bool shown, int64_t now_us) {
  if (shown && !f.shown)
    for (Sleeper::Beat& b : f.sleep.beats) b.sent_us = now_us - kBeatUs;  // told at once
  f.shown = shown;
}

void front_sleep(Front& f, bool quiet, int64_t now_us) {
  if (f.sleep.talk == nullptr) return;
  const bool up = serves(f);
  f.said.clear();
  if (up && quiet) sleep_probe(f.sleep, now_us, f.said);
  // A port not on show tells nobody of itself, and takes back what it told.
  sleep_step(f.sleep, up || !f.shown, up, now_us, f.said);
  if (!up && f.shown && !f.sleep.beats.empty()) f.listed = true;
  if (!f.shown) front_farewell(f, now_us);
  carry(f, now_us);
}

void front_farewell(Front& f, int64_t now_us) {
  if (!f.listed || f.sleep.farewell.empty()) return;
  for (const Sleeper::Beat& b : f.sleep.farewell)
    gn::transport_send(f.port, b.to, reinterpret_cast<const uint8_t*>(b.bytes.data()),
                       b.bytes.size(), now_us);
  f.listed = false;
}

void front_drop(Front& f) {
  if (f.door != nullptr) gn::close_transport(*f.door);
  f.door.reset();
  f.visitors = {};
  f.at = {};
  f.report = {};
  f.ending = false;
}

gn::Address front_door(Front& f, const gn::Address& at) {
  if (f.door == nullptr) {
    auto door = std::make_unique<gn::Transport>();
    if (!gn::open_udp_transport(*door, at, nullptr)) return {};
    f.door = std::move(door);
  }
  return f.door->local;
}

int front_door_seated(const Front& f, int64_t now_us) {
  return static_cast<int>(
      std::count_if(f.visitors.begin(), f.visitors.end(), [&](const Front::Visitor& v) {
        return v.answers >= kSeatedAnswers && now_us - v.played_us < kHeardUs;
      }));
}

bool front_line(Front& f, std::string_view line, int64_t now_us) {
  if (!front_up(f)) return false;
  const size_t n = gn::front_write_line(f.frame, sizeof f.frame, line);
  return n > 0 && gn::transport_send(f.back, f.at, f.frame, n, now_us);
}

}  // namespace ge::server
