// QUAKE III ARENA'S ENDS ON A SOCKET, WITH THE NATIVE LINK BESIDE THE CLASSIC PROTOCOL (M18x,
// docs/goals/M18x.md § The native link). The server end and the client end
// (q3_net_server.hpp, q3_net_client.hpp) read and write datagrams and know no socket; these two
// put each on a transport and, where both sides are ours, inside the node every game's native
// protocol runs (net/native.hpp): one port serves a stock client and ours at once.
//
// THE SERVER'S SIDE (`Q3Host`). The node sits on the socket and passes what is not its own
// through, so the server end reads one stream of datagrams whoever sent them. `sv_protocol` says
// who may join (`protocol_mode`): hybrid offers the link and serves a classic client beside it,
// classic never offers it, native refuses a client that connects around it, in a player's words.
//
// THE OFFER rides the game's own handshake, so a stock program on either side sees nothing new:
// our client asks for its challenge with `native <version>` after the request's word, and a
// server of that version answers with `native` after the challenge's number. A stock server
// answers with the number alone and a stock client asks plainly; either way the session is the
// classic one. A server of another version makes no offer, and where it takes only its own
// protocol its refusal says which side is behind.
//
// THE CLIENT'S SIDE (`Q3Join`). On the offer it connects the node to the server and from then on
// its datagrams travel inside it: the connect that follows the challenge is the first, held until
// the node is accepted. With no offer nothing changes and the socket carries the session.
//
// ge:summary Quake III Arena's server end and client end on a transport, the native link offered
// ge:summary in the game's own handshake beside the classic protocol on one port
// ge:keywords q3 host join native-protocol tunnel hybrid sv_protocol classic native-only offer
// ge:keywords getchallenge challengeresponse q3_host_open q3_host_frame q3_join_start q3_join_frame
// ge:keywords one-port stock-client carried version-mismatch
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_host_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "forward/forward.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_net_server.hpp"

namespace shooters_edge::net {

struct Q3HostConfig {
  Q3ServerConfig server;
  std::string protocol;  // sv_protocol's word ("" is hybrid)
  uint64_t node_seed = 1;
};

struct Q3Host {
  Q3ServerEnd end;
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

// The server end started on `socket` (which must outlive the host; the host must not move after
// this). False with `error` for a word that is no protocol mode or a socket that cannot take
// the node.
bool q3_host_open(Q3Host& host, ge::net::Transport& socket, const Q3HostConfig& config,
                  std::string& error);
// One pass: every datagram that came is read by the server end, its timers run, and what the
// node holds goes out. The game takes `host.end.events` and sends its snapshots between a
// pass and `q3_host_flush`, or before the next pass.
void q3_host_frame(Q3Host& host, int64_t now_us);
void q3_host_flush(Q3Host& host, int64_t now_us);
// Whether slot `slot`'s client came through the link.
bool q3_host_carried(const Q3Host& host, int slot);

struct Q3Join {
  Q3ClientEnd end;
  ge::net::Transport* socket = nullptr;
  std::unique_ptr<ge::net::Tunnel> tunnel;  // once the server offered the link
  bool native = true;                       // ask for the link
  bool failed = false;                      // the node could not be connected or was dropped
  uint64_t node_seed = 1;
  int64_t now_us = 0;
  // THROUGH FORWARDERS (engine/forward): the route is dialled first, hop by hop, and only then
  // does the game's handshake start, with the first hop as its server. The hop copies every
  // datagram both ways untouched, so the game's own port number and the link ride through it.
  ge::forward::Dial dial;
  bool dialling = false;      // the route is not up yet: nothing of the game's is sent
  bool through_hops = false;  // the session goes by a route
  std::string route_failed;   // why the route did not come up ("": it did, or none was asked)
};

// The client end started on `socket` and asking `server` for a challenge; `native` false asks
// plainly, as a stock client does. `socket` must outlive the join, which must not move after.
void q3_join_start(Q3Join& join, ge::net::Transport& socket, const Q3ClientConfig& config,
                   const ge::net::Address& server, bool native, uint64_t node_seed, int64_t now_us);
// The same through `hops` (the forwarders in order, nearest first; none: straight): the route is
// dialled, then the server asked through it. A route that does not come up sets `route_failed`
// and `failed`, and the end stays idle.
void q3_join_start_through(Q3Join& join, ge::net::Transport& socket, const Q3ClientConfig& config,
                           std::span<const ge::net::Address> hops, const ge::net::Address& server,
                           bool native, uint64_t node_seed, int64_t now_us);
// One pass: what came is read, the link is taken up when it is offered, the end's timers run.
// The game queues moves and commands on `join.end` and reads its events after it.
void q3_join_frame(Q3Join& join, int64_t now_us);
void q3_join_flush(Q3Join& join, int64_t now_us);
// Whether the session travels inside the link.
bool q3_join_carried(const Q3Join& join);

}  // namespace shooters_edge::net
