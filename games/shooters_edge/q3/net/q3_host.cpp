// The transport side of Quake III Arena's two ends, and the native link's offer between them
// (q3_host.hpp).
//
// ge:summary Quake III Arena's ends pumped over a transport; the link offered, taken and refused
// ge:keywords q3 host join pump tunnel offer refusal native-only carried
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_host_test.cpp
#include "shooters_edge/q3/net/q3_host.hpp"

#include <span>

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

constexpr size_t kLargestDatagram = 4096;
const std::string kOfferWord = "native";

int32_t ms_of(int64_t us) { return int32_t(us / 1000); }

// The version in an ask of "native <n>"; 0 when the ask is not for the link.
uint32_t asked_version(std::string_view asked) {
  if (asked.substr(0, kOfferWord.size()) != kOfferWord) return 0;
  std::string_view number = asked.substr(kOfferWord.size());
  while (!number.empty() && number.front() == ' ') number.remove_prefix(1);
  return native_asked_version(std::string(number));
}

// Every datagram waiting on `from`, handed to `take`.
template <typename Take>
void drain(gn::Transport& from, int64_t now_us, Take take) {
  uint8_t bytes[kLargestDatagram];
  gn::Address sender;
  for (;;) {
    const int size = gn::transport_receive(from, bytes, sizeof bytes, sender, now_us);
    if (size <= 0) return;
    take(sender, std::span<const uint8_t>(bytes, size_t(size)));
  }
}

// The node under a session of this game: a silent end is dropped when the game itself would
// drop it and no sooner. An end that makes a level is silent for as long as that takes (many
// seconds on a slow machine), and the game's own patience covers it.
gn::TunnelConfig link_config(uint64_t seed) {
  gn::TunnelConfig c = native_config(seed);
  c.timeout_us = int64_t{Q3ClientConfig{}.timeout_ms} * 1000;
  return c;
}

}  // namespace

bool q3_host_open(Q3Host& host, gn::Transport& socket, const Q3HostConfig& config,
                  std::string& error) {
  if (!protocol_mode(config.protocol, host.native, host.native_only, error)) return false;
  host.socket = &socket;
  if (host.native) {
    host.tunnel = std::make_unique<gn::Tunnel>();
    if (!gn::tunnel_host(*host.tunnel, socket, link_config(config.node_seed))) {
      host.tunnel.reset();
      error = "the server's socket could not take the native protocol's node";
      return false;
    }
  }
  Q3Host* h = &host;
  q3_server_start(host.end, config.server,
                  [h](const gn::Address& to, std::span<const uint8_t> datagram) {
                    gn::Transport& out = h->tunnel ? h->tunnel->inner : *h->socket;
                    gn::transport_send(out, to, datagram.data(), datagram.size(), h->now_us);
                  });
  host.end.offer = [h](const gn::Address& from, std::string_view asked) -> std::string {
    const uint32_t version = asked_version(asked);
    if (version == 0) return {};
    // An ask with the server's own version forgets an older one from the same address.
    native_ask_keep(h->asks, from, version == kNativeVersion ? 0 : version);
    if (!h->native || version != kNativeVersion) return {};
    h->offers++;
    return kOfferWord;
  };
  host.end.admit = [h](int slot, const std::string& info) -> std::string {
    const gn::Address& from = h->end.slots[size_t(slot)].address;
    if (h->native_only && !gn::tunnel_carried(*h->tunnel, from)) {
      h->refused_classic++;
      return native_refusal(h->asks, from);
    }
    return h->admit ? h->admit(slot, info) : std::string();
  };
  return true;
}

void q3_host_frame(Q3Host& host, int64_t now_us) {
  host.now_us = now_us;
  if (host.tunnel) gn::tunnel_update(*host.tunnel, now_us);
  gn::Transport& in = host.tunnel ? host.tunnel->inner : *host.socket;
  drain(in, now_us, [&](const gn::Address& from, std::span<const uint8_t> datagram) {
    q3_server_receive(host.end, from, datagram, ms_of(now_us));
  });
  q3_server_frame(host.end, ms_of(now_us));
}

void q3_host_flush(Q3Host& host, int64_t now_us) {
  host.now_us = now_us;
  if (host.tunnel) gn::tunnel_flush(*host.tunnel, now_us);
}

bool q3_host_carried(const Q3Host& host, int slot) {
  if (!host.tunnel || slot < 0 || size_t(slot) >= host.end.slots.size()) return false;
  const Q3ServerSlot& s = host.end.slots[size_t(slot)];
  return s.state != Q3SlotState::free && gn::tunnel_carried(*host.tunnel, s.address);
}

void q3_join_start(Q3Join& join, gn::Transport& socket, const Q3ClientConfig& config,
                   const gn::Address& server, bool native, uint64_t node_seed, int64_t now_us) {
  q3_join_start_through(join, socket, config, {}, server, native, node_seed, now_us);
}

void q3_join_start_through(Q3Join& join, gn::Transport& socket, const Q3ClientConfig& config,
                           std::span<const gn::Address> hops, const gn::Address& server,
                           bool native, uint64_t node_seed, int64_t now_us) {
  join.socket = &socket;
  join.native = native;
  join.node_seed = node_seed;
  join.now_us = now_us;
  join.tunnel.reset();
  join.failed = false;
  join.route_failed.clear();
  Q3ClientConfig asking = config;
  asking.ask = native ? kOfferWord + " " + std::to_string(kNativeVersion) : std::string();
  Q3Join* j = &join;
  q3_client_start(join.end, asking, [j](const gn::Address& to, std::span<const uint8_t> datagram) {
    gn::Transport& out = j->tunnel ? j->tunnel->inner : *j->socket;
    gn::transport_send(out, to, datagram.data(), datagram.size(), j->now_us);
  });
  join.through_hops = !hops.empty();
  join.dialling = join.through_hops;
  if (!join.through_hops) {
    q3_client_connect(join.end, server, ms_of(now_us));
    return;
  }
  std::vector<gn::Address> chain(hops.begin(), hops.end());
  chain.push_back(server);
  join.dial = {};
  ge::forward::dial_start(join.dial, chain, node_seed * 7919u + 1, now_us);
}

void q3_join_frame(Q3Join& join, int64_t now_us) {
  join.now_us = now_us;
  if (join.tunnel) {
    gn::tunnel_update(*join.tunnel, now_us);
    if (join.tunnel->failed) {
      // A node that never got through leaves the handshake to the socket; one lost later is the
      // session lost, and the end's own timeout says so.
      if (join.end.stage < Q3ClientStage::connected) {
        join.tunnel.reset();
        join.native = false;
      }
      join.failed = true;
    }
  }
  gn::Transport& in = join.tunnel ? join.tunnel->inner : *join.socket;
  drain(in, now_us, [&](const gn::Address& from, std::span<const uint8_t> datagram) {
    // The first hop's own answers (the route, its alive) are the dial's, not the game's.
    if (join.through_hops &&
        ge::forward::dial_read(join.dial, datagram.data(), datagram.size(), from, now_us))
      return;
    if (!join.dialling) q3_client_receive(join.end, from, datagram, ms_of(now_us));
  });
  if (join.through_hops) {
    ge::forward::dial_update(join.dial, in, now_us);
    if (join.dialling && join.dial.state == ge::forward::DialState::routed) {
      join.dialling = false;
      q3_client_connect(join.end, join.dial.first, ms_of(now_us));
    } else if (join.dialling && (join.dial.state == ge::forward::DialState::refused ||
                                 join.dial.state == ge::forward::DialState::timed_out)) {
      join.dialling = false;
      join.failed = true;
      join.route_failed = "The route through the forwarders failed: " + join.dial.why;
    }
    if (join.dialling) return;
  }
  // The offer came with the challenge: from here on the session travels inside the node, the
  // connect first (the node holds it until it is accepted).
  if (join.native && !join.tunnel && join.end.stage == Q3ClientStage::connecting &&
      join.end.offered == kOfferWord) {
    join.tunnel = std::make_unique<gn::Tunnel>();
    if (!gn::tunnel_connect(*join.tunnel, *join.socket, join.end.server,
                            link_config(join.node_seed), now_us)) {
      join.tunnel.reset();
      join.failed = true;
    }
  }
  q3_client_frame(join.end, ms_of(now_us));
}

void q3_join_flush(Q3Join& join, int64_t now_us) {
  join.now_us = now_us;
  if (join.tunnel) gn::tunnel_flush(*join.tunnel, now_us);
}

bool q3_join_carried(const Q3Join& join) {
  return join.tunnel != nullptr && gn::tunnel_joined(*join.tunnel);
}

}  // namespace shooters_edge::net
