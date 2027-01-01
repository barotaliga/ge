// A THIRD-GENERATION GAME'S ENDS ON A SOCKET, WITH THE NATIVE LINK BESIDE THE CLASSIC PROTOCOL
// (M18x, docs/goals/M18x.md § The native link). The kit's server end and client end
// (gen3/server_end.hpp, gen3/client_end.hpp) read and write datagrams and know no socket; these
// two put each on a transport and, where both sides are ours, inside the node every game's native
// protocol runs (net/native.hpp): one port serves a stock client and ours at once. Every game on
// the kit uses them over its own end game `EG` (Quake III Arena's, both of Return to Castle
// Wolfenstein's).
//
// THE SERVER'S SIDE (`Gen3Host`). The node sits on the socket and passes what is not its own
// through, so the server end reads one stream of datagrams whoever sent them. `sv_protocol` says
// who may join (`protocol_mode`): hybrid offers the link and serves a classic client beside it,
// classic never offers it, native refuses a client that connects around it, in a player's words.
//
// THE OFFER rides the game's own handshake, so a stock program on either side sees nothing new:
// our client asks for its challenge with `native<version>` after the request's word, and a
// server of that version answers with `native` after the challenge's number. The ask is ONE word:
// a community server program reads a second one as the name of the client's game, and turns away
// a client whose game is not its own. A stock server
// answers with the number alone and a stock client asks plainly; either way the session is the
// classic one. A server of another version makes no offer, and where it takes only its own
// protocol its refusal says which side is behind.
//
// THE CLIENT'S SIDE (`Gen3Join`). On the offer it connects the node to the server and from then on
// its datagrams travel inside it: the connect that follows the challenge is the first, held until
// the node is accepted. With no offer nothing changes and the socket carries the session.
//
// THROUGH FORWARDERS (engine/hops/forward): the route is dialled first, hop by hop, and only then
// does the game's handshake start, with the first hop as its server. The hop copies every datagram
// both ways untouched, so the game's own port number and the link ride through it.
//
// The templates are header-only; the end's own templates are instantiated by the game.
//
// ge:summary A third-generation game's server end and client end on a transport, the native link
// ge:summary offered in the game's own handshake beside the classic protocol on one port
// ge:keywords gen3-host gen3-join host join native-protocol tunnel hybrid sv_protocol classic
// ge:keywords native-only offer getchallenge challengeresponse one-port stock-client carried
// ge:keywords version-mismatch forwarder-route
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_host_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/client_end.hpp"
#include "gen3/server_end.hpp"
#include "hops/forward/forward.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/net/native.hpp"

namespace shooters_edge::net {

struct Gen3HostConfig {
  ge::gen3::ServerConfig server;
  std::string protocol;  // sv_protocol's word ("" is hybrid)
  uint64_t node_seed = 1;
};

template <class EG>
struct Gen3Host {
  ge::gen3::ServerEnd<EG> end;
  ge::net::Transport* socket = nullptr;
  std::unique_ptr<ge::net::Tunnel> tunnel;  // null where sv_protocol is classic
  bool native = false, native_only = false;
  NativeAsks asks;  // who asked with another version, for the refusal's words
  // The game's own say on a client that may otherwise join ("" lets it in); set after opening.
  std::function<std::string(int slot, const std::string& info)> admit;
  int64_t now_us = 0;
  uint64_t offers = 0;           // challenges answered with the link offered
  uint64_t refused_classic = 0;  // connects around the link refused by a native-only server
};

template <class EG>
struct Gen3Join {
  ge::gen3::ClientEnd<EG> end;
  ge::net::Transport* socket = nullptr;
  std::unique_ptr<ge::net::Tunnel> tunnel;  // once the server offered the link
  bool native = true;                       // ask for the link
  bool failed = false;                      // the node could not be connected or was dropped
  uint64_t node_seed = 1;
  int64_t now_us = 0;
  ge::forward::Dial dial;
  bool dialling = false;      // the route is not up yet: nothing of the game's is sent
  bool through_hops = false;  // the session goes by a route
  std::string route_failed;   // why the route did not come up ("": it did, or none was asked)
  std::string answered;       // the server's words to the handshake, as last told the player
  bool silence_told = false;  // that it has not answered at all
};

namespace gen3_host_detail {

inline constexpr size_t kLargestDatagram = 4096;
inline constexpr std::string_view kOfferWord = "native";

inline int32_t ms_of(int64_t us) { return int32_t(us / 1000); }

// The ask for the link: one word (§ THE OFFER).
inline std::string offer_ask(uint32_t version) {
  return std::string(kOfferWord) + std::to_string(version);
}

// The version in an ask of "native<n>" (or "native <n>", as it once was); 0 when the ask is not
// for the link.
inline uint32_t asked_version(std::string_view asked) {
  if (asked.substr(0, kOfferWord.size()) != kOfferWord) return 0;
  std::string_view number = asked.substr(kOfferWord.size());
  while (!number.empty() && number.front() == ' ') number.remove_prefix(1);
  return native_asked_version(std::string(number));
}

// Every datagram waiting on `from`, handed to `take`.
template <typename Take>
void drain(ge::net::Transport& from, int64_t now_us, Take take) {
  uint8_t bytes[kLargestDatagram];
  ge::net::Address sender;
  for (;;) {
    const int size = ge::net::transport_receive(from, bytes, sizeof bytes, sender, now_us);
    if (size <= 0) return;
    take(sender, std::span<const uint8_t>(bytes, size_t(size)));
  }
}

// The node under a session of the game: a silent end is dropped when the game itself would drop
// it and no sooner. An end that makes a level is silent for as long as that takes (many seconds
// on a slow machine), and the game's own patience covers it.
inline ge::net::TunnelConfig link_config(uint64_t seed) {
  ge::net::TunnelConfig c = native_config(seed);
  c.timeout_us = int64_t{ge::gen3::ClientConfig{}.timeout_ms} * 1000;
  return c;
}

}  // namespace gen3_host_detail

// The server end started on `socket` (which must outlive the host; the host must not move after
// this). False with `error` for a word that is no protocol mode or a socket that cannot take
// the node.
template <class EG>
bool gen3_host_open(Gen3Host<EG>& host, ge::net::Transport& socket, const Gen3HostConfig& config,
                    std::string& error) {
  namespace gn = ge::net;
  namespace d = gen3_host_detail;
  if (!protocol_mode(config.protocol, host.native, host.native_only, error)) return false;
  host.socket = &socket;
  if (host.native) {
    host.tunnel = std::make_unique<gn::Tunnel>();
    if (!gn::tunnel_host(*host.tunnel, socket, d::link_config(config.node_seed))) {
      host.tunnel.reset();
      error = "the server's socket could not take the native protocol's node";
      return false;
    }
  }
  Gen3Host<EG>* h = &host;
  ge::gen3::server_start(host.end, config.server,
                         [h](const gn::Address& to, std::span<const uint8_t> datagram) {
                           gn::Transport& out = h->tunnel ? h->tunnel->inner : *h->socket;
                           gn::transport_send(out, to, datagram.data(), datagram.size(), h->now_us);
                         });
  host.end.offer = [h](const gn::Address& from, std::string_view asked) -> std::string {
    const uint32_t version = d::asked_version(asked);
    if (version == 0) return {};
    // An ask with the server's own version forgets an older one from the same address.
    native_ask_keep(h->asks, from, version == kNativeVersion ? 0 : version);
    if (!h->native || version != kNativeVersion) return {};
    h->offers++;
    return std::string(d::kOfferWord);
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

// One pass: every datagram that came is read by the server end, its timers run, and what the
// node holds goes out. The game takes `host.end.events` and sends its snapshots between a pass
// and `gen3_host_flush`, or before the next pass.
template <class EG>
void gen3_host_frame(Gen3Host<EG>& host, int64_t now_us) {
  namespace gn = ge::net;
  host.now_us = now_us;
  if (host.tunnel) gn::tunnel_update(*host.tunnel, now_us);
  gn::Transport& in = host.tunnel ? host.tunnel->inner : *host.socket;
  gen3_host_detail::drain(in, now_us, [&](const gn::Address& from, std::span<const uint8_t> data) {
    ge::gen3::server_receive(host.end, from, data, gen3_host_detail::ms_of(now_us));
  });
  ge::gen3::server_frame(host.end, gen3_host_detail::ms_of(now_us));
}

template <class EG>
void gen3_host_flush(Gen3Host<EG>& host, int64_t now_us) {
  host.now_us = now_us;
  if (host.tunnel) ge::net::tunnel_flush(*host.tunnel, now_us);
}

// Whether slot `slot`'s client came through the link.
template <class EG>
bool gen3_host_carried(const Gen3Host<EG>& host, int slot) {
  if (!host.tunnel || slot < 0 || size_t(slot) >= host.end.slots.size()) return false;
  const auto& s = host.end.slots[size_t(slot)];
  return s.state != ge::gen3::SlotState::free && ge::net::tunnel_carried(*host.tunnel, s.address);
}

// The client end started on `socket`, asking `server` for a challenge through `hops` (the
// forwarders in order, nearest first; none: straight); `native` false asks plainly, as a stock
// client does. A route that does not come up sets `route_failed` and `failed`, and the end stays
// idle. `socket` must outlive the join, which must not move after.
template <class EG>
void gen3_join_start_through(Gen3Join<EG>& join, ge::net::Transport& socket,
                             const ge::gen3::ClientConfig& config,
                             std::span<const ge::net::Address> hops, const ge::net::Address& server,
                             bool native, uint64_t node_seed, int64_t now_us) {
  namespace gn = ge::net;
  namespace d = gen3_host_detail;
  join.socket = &socket;
  join.native = native;
  join.node_seed = node_seed;
  join.now_us = now_us;
  join.tunnel.reset();
  join.failed = false;
  join.route_failed.clear();
  ge::gen3::ClientConfig asking = config;
  asking.ask = native ? d::offer_ask(kNativeVersion) : std::string();
  Gen3Join<EG>* j = &join;
  ge::gen3::client_start(join.end, asking,
                         [j](const gn::Address& to, std::span<const uint8_t> datagram) {
                           gn::Transport& out = j->tunnel ? j->tunnel->inner : *j->socket;
                           gn::transport_send(out, to, datagram.data(), datagram.size(), j->now_us);
                         });
  join.through_hops = !hops.empty();
  join.dialling = join.through_hops;
  if (!join.through_hops) {
    ge::gen3::client_connect(join.end, server, d::ms_of(now_us));
    return;
  }
  std::vector<gn::Address> chain(hops.begin(), hops.end());
  chain.push_back(server);
  join.dial = {};
  ge::forward::dial_start(join.dial, chain, node_seed * 7919u + 1, now_us);
}

template <class EG>
void gen3_join_start(Gen3Join<EG>& join, ge::net::Transport& socket,
                     const ge::gen3::ClientConfig& config, const ge::net::Address& server,
                     bool native, uint64_t node_seed, int64_t now_us) {
  gen3_join_start_through(join, socket, config, {}, server, native, node_seed, now_us);
}

// One pass: what came is read, the link is taken up when it is offered, the end's timers run.
// The game queues moves and commands on `join.end` and reads its events after it.
template <class EG>
void gen3_join_frame(Gen3Join<EG>& join, int64_t now_us) {
  namespace gn = ge::net;
  namespace d = gen3_host_detail;
  using ge::gen3::ClientStage;
  join.now_us = now_us;
  if (join.tunnel) {
    gn::tunnel_update(*join.tunnel, now_us);
    if (join.tunnel->failed) {
      // A node that never got through leaves the handshake to the socket; one lost later is the
      // session lost, and the end's own timeout says so.
      if (join.end.stage < ClientStage::connected) {
        join.tunnel.reset();
        join.native = false;
      }
      join.failed = true;
    }
  }
  gn::Transport& in = join.tunnel ? join.tunnel->inner : *join.socket;
  d::drain(in, now_us, [&](const gn::Address& from, std::span<const uint8_t> datagram) {
    // The first hop's own answers (the route, its alive) are the dial's, not the game's.
    if (join.through_hops &&
        ge::forward::dial_read(join.dial, datagram.data(), datagram.size(), from, now_us))
      return;
    if (!join.dialling) ge::gen3::client_receive(join.end, from, datagram, d::ms_of(now_us));
  });
  if (join.through_hops) {
    ge::forward::dial_update(join.dial, in, now_us);
    if (join.dialling && join.dial.state == ge::forward::DialState::routed) {
      join.dialling = false;
      ge::gen3::client_connect(join.end, join.dial.first, d::ms_of(now_us));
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
  if (join.native && !join.tunnel && join.end.stage == ClientStage::connecting &&
      join.end.offered == d::kOfferWord) {
    join.tunnel = std::make_unique<gn::Tunnel>();
    if (!gn::tunnel_connect(*join.tunnel, *join.socket, join.end.server,
                            d::link_config(join.node_seed), now_us)) {
      join.tunnel.reset();
      join.failed = true;
    }
  }
  ge::gen3::client_frame(join.end, d::ms_of(now_us));
}

template <class EG>
void gen3_join_flush(Gen3Join<EG>& join, int64_t now_us) {
  join.now_us = now_us;
  if (join.tunnel) ge::net::tunnel_flush(*join.tunnel, now_us);
}

// Whether the session travels inside the link.
template <class EG>
bool gen3_join_carried(const Gen3Join<EG>& join) {
  return join.tunnel != nullptr && ge::net::tunnel_joined(*join.tunnel);
}

}  // namespace shooters_edge::net
