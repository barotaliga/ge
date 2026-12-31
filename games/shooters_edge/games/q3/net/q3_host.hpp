// QUAKE III ARENA'S ENDS ON A SOCKET, WITH THE NATIVE LINK BESIDE THE CLASSIC PROTOCOL (M18x,
// docs/goals/M18x.md § The native link). The server end and the client end
// (q3_net_server.hpp, q3_net_client.hpp) read and write datagrams and know no socket; these two
// put each on a transport and, where both sides are ours, inside the node every game's native
// protocol runs (net/native.hpp): one port serves a stock client and ours at once.
//
// The ends on the transport, the offer and the refusal are the kit games' (net/gen3_host.hpp):
// Quake III Arena's host and join are those templates over its end game.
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
#include <span>
#include <string>

#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"
#include "shooters_edge/net/gen3_host.hpp"

namespace shooters_edge::net {

using Q3HostConfig = Gen3HostConfig;
using Q3Host = Gen3Host<Q3EndGame>;
using Q3Join = Gen3Join<Q3EndGame>;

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
