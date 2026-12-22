// The transport's backends behind one switch, and the capture hook.
//
// ge:summary The transport's UDP, TCP and simulated backends and its capture hook
// ge:keywords net transport backend switch capture tcp stream accept
// ge:skill net
// ge:test tests/net_node_test.cpp
#include "net/transport.hpp"

#include "net/packet_log.hpp"
#include "net/tap.hpp"

#include <cstring>
#include <utility>

namespace ge::net {

namespace {

TcpStream* stream_to(Transport& t, const Address& to) {
  for (TcpStream& s : t.streams) {
    if (!s.closed && s.peer == to) return &s;
  }
  return nullptr;
}

// A TCP host takes every stream waiting and lets the closed ones go once they are read out.
void tend_streams(Transport& t) {
  if (t.listener.handle != -1) {
    TcpStream s;
    while (tcp_accept(t.listener, s)) {
      if (t.streams.size() < kMaxStreams) {
        t.streams.push_back(std::move(s));
        s = TcpStream{};
      } else {
        tcp_close(s);
      }
    }
  }
  for (size_t i = 0; i < t.streams.size();) {
    TcpStream& s = t.streams[i];
    if (s.closed && s.in_head == s.in.size()) {
      tcp_close(s);
      t.streams.erase(t.streams.begin() + static_cast<std::ptrdiff_t>(i));
    } else {
      i++;
    }
  }
}

int tcp_receive(Transport& t, uint8_t* buffer, size_t capacity, Address& from) {
  if (t.next_stream == 0) tend_streams(t);
  while (t.next_stream < t.streams.size()) {
    TcpStream& s = t.streams[t.next_stream];
    int n = tcp_next_frame(s, buffer, capacity);
    if (n < 0) {
      tcp_pump(s);
      n = tcp_next_frame(s, buffer, capacity);
    }
    if (n >= 0) {
      from = s.peer;
      return n;  // the same stream again next, until it has no whole frame
    }
    t.next_stream++;
  }
  t.next_stream = 0;  // every stream read out: the next receive starts a new round
  return -1;
}

}  // namespace

bool open_tcp_host_transport(Transport& t, const Address& bind, std::string* error) {
  close_transport(t);
  if (!tcp_listen(t.listener, bind, error)) return false;
  t.kind = TransportKind::tcp;
  t.local = t.listener.local;
  t.streams.reserve(kMaxStreams);
  return true;
}

bool open_tcp_client_transport(Transport& t, const Address& host, std::string* error) {
  close_transport(t);
  t.streams.resize(1);
  if (!tcp_connect(t.streams[0], host, error)) {
    t.streams.clear();
    return false;
  }
  t.kind = TransportKind::tcp;
  t.local = t.streams[0].local;
  return true;
}

bool open_sim_transport(Transport& t, SimNetwork& net, const Address& local) {
  close_transport(t);
  if (!sim_bind(net, local)) return false;
  t.kind = TransportKind::sim;
  t.sim = &net;
  t.local = local;
  return true;
}

bool open_udp_transport(Transport& t, const Address& bind, std::string* error) {
  close_transport(t);
  if (!udp_open(t.udp, bind, error)) return false;
  t.kind = TransportKind::udp;
  t.local = t.udp.local;
  return true;
}

bool open_udp6_beside(Transport& t, const Address& bind, std::string* error) {
  if (t.kind != TransportKind::udp || t.local.family != Family::ipv4 ||
      bind.family != Family::ipv6) {
    if (error) *error = "an IPv6 socket goes beside an IPv4 UDP socket, at an IPv6 address";
    return false;
  }
  return udp_open(t.udp6, bind, error);
}

bool open_pipe_transport(Transport& t, const DatagramPipe& pipe) {
  close_transport(t);
  if (pipe.send == nullptr || pipe.receive == nullptr) return false;
  t.kind = TransportKind::pipe;
  t.pipe = pipe;
  return true;
}

uint64_t secret_seed(const Transport& t, uint64_t seed) {
  return t.kind == TransportKind::sim || t.kind == TransportKind::none ? seed : os_entropy();
}

void close_transport(Transport& t) {
  if (t.kind == TransportKind::udp) udp_close(t.udp);
  udp_close(t.udp6);
  if (t.kind == TransportKind::sim && t.sim) sim_unbind(*t.sim, t.local);
  for (TcpStream& s : t.streams) tcp_close(s);
  t.streams.clear();
  t.next_stream = 0;
  tcp_close_listener(t.listener);
  t.kind = TransportKind::none;
  t.sim = nullptr;
  t.pipe = DatagramPipe{};
  t.local = Address{};
}

namespace {

bool send_now(Transport& t, const Address& to, const uint8_t* data, size_t size, int64_t now_us) {
  bool ok = false;
  switch (t.kind) {
    case TransportKind::udp:
      ok = udp_send(to.family == Family::ipv6 && t.udp6.handle != -1 ? t.udp6 : t.udp, to, data,
                    size);
      break;
    case TransportKind::sim:
      ok = sim_send(*t.sim, t.local, to, data, size);
      break;
    case TransportKind::tcp:
      if (TcpStream* s = stream_to(t, to)) ok = tcp_send_frame(*s, data, size);
      break;
    case TransportKind::pipe:
      ok = t.pipe.send(t.pipe.ctx, to, data, size);
      break;
    case TransportKind::none:
      break;
  }
  if (!ok) {
    t.send_failures++;
    return false;
  }
  t.sent_packets++;
  t.sent_bytes += size;
  if (t.capture) capture_datagram(*t.capture, now_us, t.local, to, data, size);
  if (t.tap) tap_datagram(*t.tap, now_us, t.local, to, data, size);
  if (t.log)
    packet_log_datagram(*t.log, now_us, t.kind == TransportKind::tcp, true, to, data, size);
  return true;
}

}  // namespace

void transport_fake(Transport& t, FakeLink* fake, const LinkConditions& c, uint64_t seed,
                    size_t pool) {
  t.fake = fake;
  if (!fake) return;
  fake->conditions = c;
  fake->state = LinkState{};
  fake->rng = core::make_rng(static_cast<uint32_t>(seed ^ (seed >> 32)));
  fake->held.resize(pool);
  fake->waiting.clear();
  fake->waiting.reserve(pool);
  fake->free.clear();
  for (size_t i = pool; i-- > 0;) fake->free.push_back(static_cast<int>(i));
}

void transport_pump(Transport& t, int64_t now_us) {
  FakeLink* f = t.fake;
  if (!f || f->waiting.empty()) return;
  size_t keep = 0;
  for (size_t i = 0; i < f->waiting.size(); i++) {
    const int k = f->waiting[i];
    FakeLink::Held& h = f->held[static_cast<size_t>(k)];
    if (h.at_us <= now_us) {
      send_now(t, h.to, h.data, h.size, now_us);
      f->free.push_back(k);
    } else {
      f->waiting[keep++] = k;
    }
  }
  f->waiting.resize(keep);
}

bool transport_send(Transport& t, const Address& to, const uint8_t* data, size_t size,
                    int64_t now_us) {
  FakeLink* f = t.fake;
  if (!f) return send_now(t, to, data, size, now_us);
  transport_pump(t, now_us);
  const Fate fate = decide(f->conditions, f->state, f->rng, now_us, size);
  if (fate.copies == 0) {
    f->lost++;  // as the line would: the sender never knows
    return true;
  }
  for (int c = 0; c < fate.copies; c++) {
    if (fate.arrive_us[c] <= now_us) {
      send_now(t, to, data, size, now_us);
      continue;
    }
    if (f->free.empty() || size > kMaxDatagram) {
      f->overflow++;
      continue;
    }
    const int k = f->free.back();
    f->free.pop_back();
    FakeLink::Held& h = f->held[static_cast<size_t>(k)];
    h.at_us = fate.arrive_us[c];
    h.to = to;
    h.size = static_cast<uint32_t>(size);
    std::memcpy(h.data, data, size);
    f->waiting.push_back(k);
    f->delayed++;
  }
  return true;
}

namespace {

int receive_one(Transport& t, uint8_t* buffer, size_t capacity, Address& from, int64_t now_us) {
  int n = -1;
  switch (t.kind) {
    case TransportKind::udp:
      n = udp_receive(t.udp, buffer, capacity, from);
      if (n < 0 && t.udp6.handle != -1) n = udp_receive(t.udp6, buffer, capacity, from);
      break;
    case TransportKind::sim:
      n = sim_receive_bytes(*t.sim, t.local, buffer, capacity, from);
      break;
    case TransportKind::tcp:
      n = tcp_receive(t, buffer, capacity, from);
      break;
    case TransportKind::pipe:
      n = t.pipe.receive(t.pipe.ctx, buffer, capacity, from);
      break;
    case TransportKind::none:
      break;
  }
  if (n >= 0) {
    t.received_packets++;
    t.received_bytes += static_cast<uint64_t>(n);
  }
  if (n >= 0 && t.tap) tap_datagram(*t.tap, now_us, from, t.local, buffer, static_cast<size_t>(n));
  if (n >= 0 && t.log)
    packet_log_datagram(*t.log, now_us, t.kind == TransportKind::tcp, false, from, buffer,
                        static_cast<size_t>(n));
  if (n >= 0 && t.capture) {
    capture_datagram(*t.capture, now_us, from, t.local, buffer, static_cast<size_t>(n));
  }
  return n;
}

}  // namespace

int transport_receive(Transport& t, uint8_t* buffer, size_t capacity, Address& from,
                      int64_t now_us) {
  transport_pump(t, now_us);
  for (;;) {
    const int n = receive_one(t, buffer, capacity, from, now_us);
    if (n < 0 || !t.on_public ||
        !t.on_public(t.public_ctx, buffer, static_cast<size_t>(n), from, now_us)) {
      return n;
    }
  }
}

}  // namespace ge::net
