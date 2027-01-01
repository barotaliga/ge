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

// What the sleeper had to say sent: to the public side, or to the open server as if from a peer.
void carry(Front& f, int64_t now_us) {
  for (const SleepOut& o : f.said) {
    const auto* data = reinterpret_cast<const uint8_t*>(o.bytes.data());
    if (!o.inward) {
      if (!gn::transport_send(f.port, o.to, data, o.bytes.size(), now_us)) f.dropped++;
      f.out++;
      continue;
    }
    const FrontServer* s = server_at(f, f.open);
    if (s == nullptr) {
      f.dropped++;
      continue;
    }
    if (!(o.to == sleep_probe_address())) {
      Flow* w = find(f, o.to);
      if (w == nullptr) w = make(f, o.to, f.open, now_us);
      if (w != nullptr) {
        if (w->slot != f.open) {
          w->slot = static_cast<int16_t>(f.open);
          w->since_us = now_us;
          w->answers = 0;
        }
        w->heard_us = now_us;
        if (sleep_join(f.sleep, data, o.bytes.size())) w->joined_us = now_us;
      }
    }
    const size_t n = gn::front_wrap(f.frame, o.to, data, o.bytes.size());
    if (n == 0 || !gn::transport_send(f.back, s->at, f.frame, n, now_us)) f.dropped++;
  }
  f.said.clear();
}

// A stranger's datagram offered to the sleeper; true when it took it.
bool asleep(Front& f, const Flow* w, size_t size, const gn::Address& peer, int64_t now_us) {
  if (f.sleep.talk == nullptr) return false;
  if (w != nullptr && seated(*w, now_us)) return false;
  // His join has just gone to a server, which has yet to say what it makes of him.
  const bool joined = w != nullptr && w->joined_us != 0 && now_us - w->joined_us < kFlowMoveUs;
  SleepTakes takes = SleepTakes::ours;
  if (server_at(f, f.open) == nullptr)
    takes = SleepTakes::all;
  else if (!f.room && f.sleep.refusal.empty() && !joined)
    takes = SleepTakes::joins;
  const size_t waited = f.sleep.waiting.size();
  f.said.clear();
  if (!sleep_hear(f.sleep, takes, f.buffer, size, peer, now_us, f.said)) return false;
  f.news = f.news || f.sleep.waiting.size() > waited;
  carry(f, now_us);
  return true;
}

// What came by a server's door goes to that server, and its answer leaves the same way.
void from_door(Front& f, size_t size, const gn::Address& peer, int slot, int64_t now_us) {
  Flow* w = find(f, peer);
  if (w != nullptr && (!w->door || w->slot != slot)) *w = Flow{};
  if (w == nullptr || w->peer.family == gn::Family::none) w = make(f, peer, slot, now_us);
  const FrontServer* s = server_at(f, slot);
  if (w == nullptr || s == nullptr) {
    f.dropped++;
    return;
  }
  w->door = true;
  w->heard_us = now_us;
  if (!front_handshake(f.buffer, size)) w->played_us = now_us;
  const size_t n = gn::front_wrap(f.frame, peer, f.buffer, size);
  if (n == 0 || !gn::transport_send(f.back, s->at, f.frame, n, now_us)) f.dropped++;
  f.in++;
}

void from_peer(Front& f, size_t size, const gn::Address& peer, int64_t now_us) {
  const bool handshake = front_handshake(f.buffer, size);
  const bool joins = front_answers_challenge(f.buffer, size);
  const bool movable = handshake && !joins;
  const bool knocks = joins || sleep_join(f.sleep, f.buffer, size);
  Flow* w = find(f, peer);
  if (w != nullptr && server_at(f, w->slot) == nullptr) {
    w->peer = gn::Address{};
    w = nullptr;
  }
  if (handshake && asleep(f, w, size, peer, now_us)) return;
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
    if (knocks) w->joined_us = now_us;
  }
  if (knocks) f.knock_us = now_us;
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
    f.news = f.news || s.at.family == gn::Family::none;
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
  if (f.sleep.talk != nullptr) {
    if (peer == sleep_probe_address()) {
      sleep_learn(f.sleep, body, length);
      return;
    }
    f.said.clear();
    if (slot == f.open && sleep_number(f.sleep, peer, body, length, now_us, f.said)) {
      carry(f, now_us);
      return;
    }
    // The last server's goodbye to the masters: the port is still there, so it is kept.
    if (f.open == 0 && sleep_beat(f.sleep, peer, body, length, now_us, true)) return;
  }
  Flow* w = find(f, peer);
  const bool mine = w != nullptr && w->slot == slot;
  // Its own peer's answer, or the open server's word to anyone.
  const bool answer = mine && (seated(*w, now_us) || now_us - w->heard_us < kFlowQuietUs);
  if (!answer) {
    if (slot != f.open || (w != nullptr && !mine && seated(*w, now_us))) {
      f.dropped++;
      return;
    }
    if (front_handshake(body, length)) sleep_beat(f.sleep, peer, body, length, now_us, false);
    if (w != nullptr) *w = Flow{};
    w = make(f, peer, slot, now_us);
    if (w != nullptr) w->heard_us = now_us - kFlowQuietUs;  // he has said nothing himself
  }
  if (w != nullptr && !front_handshake(body, length)) {
    if (w->answers < kSeatedAnswers) w->answers++;
    w->played_us = now_us;
  }
  gn::Transport& by =
      w != nullptr && w->door ? *f.servers[static_cast<size_t>(slot) - 1].door : f.port;
  if (!gn::transport_send(by, peer, body, length, now_us)) f.dropped++;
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
  f.sleep.secret = gn::front_secret(key);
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
    for (size_t i = 0; i < f.doors; i++) {
      if (f.servers[i].door == nullptr) continue;
      n = gn::transport_receive(*f.servers[i].door, f.buffer, gn::kMaxDatagram, from, now_us);
      if (n < 0) continue;
      from_door(f, static_cast<size_t>(n), from, static_cast<int>(i) + 1, now_us);
      more = true;
      carried++;
    }
  }
  return carried;
}

void front_open(Front& f, int slot, bool room) {
  f.open = slot;
  f.room = room;
}

void front_sleep(Front& f, bool quiet, int64_t now_us) {
  if (f.sleep.talk == nullptr) return;
  const bool up = server_at(f, f.open) != nullptr;
  f.said.clear();
  if (up && quiet) sleep_probe(f.sleep, now_us, f.said);
  sleep_step(f.sleep, up, up && f.room, now_us, f.said);
  carry(f, now_us);
}

void front_farewell(Front& f, int64_t now_us) {
  for (const Sleeper::Beat& b : f.sleep.farewell)
    gn::transport_send(f.port, b.to, reinterpret_cast<const uint8_t*>(b.bytes.data()),
                       b.bytes.size(), now_us);
  f.sleep.farewell.clear();
}

void front_drop(Front& f, int slot) {
  if (slot >= 1 && static_cast<size_t>(slot) <= f.servers.size()) {
    FrontServer& s = f.servers[static_cast<size_t>(slot) - 1];
    if (s.door != nullptr) gn::close_transport(*s.door);
    s = FrontServer{};
  }
  for (Flow& w : f.flows)
    if (w.slot == slot) w = Flow{};
  if (f.open == slot) f.open = 0;
}

gn::Address front_door(Front& f, int slot, const gn::Address& at) {
  if (slot < 1 || static_cast<size_t>(slot) > f.servers.size()) return {};
  FrontServer& s = f.servers[static_cast<size_t>(slot) - 1];
  if (s.door == nullptr) {
    auto door = std::make_unique<gn::Transport>();
    if (!gn::open_udp_transport(*door, at, nullptr)) return {};
    s.door = std::move(door);
    f.doors = std::max(f.doors, static_cast<size_t>(slot));
  }
  return s.door->local;
}

int front_door_seated(const Front& f, int slot, int64_t now_us) {
  if (static_cast<size_t>(slot) > f.doors) return 0;
  return static_cast<int>(std::count_if(f.flows.begin(), f.flows.end(), [&](const Flow& w) {
    return w.door && w.slot == slot && seated(w, now_us);
  }));
}

bool front_line(Front& f, int slot, std::string_view line, int64_t now_us) {
  const FrontServer* s = server_at(f, slot);
  if (s == nullptr) return false;
  const size_t n = gn::front_write_line(f.frame, sizeof f.frame, line);
  return n > 0 && gn::transport_send(f.back, s->at, f.frame, n, now_us);
}

}  // namespace ge::server
