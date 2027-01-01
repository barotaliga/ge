// A GAME'S ONE PORT (docs/servers.md § Servers that start as they are needed): the public socket
// of one game and the servers behind it, each on the front link (net/front_link.hpp). Every
// datagram that comes to the port goes to one of them, every one of theirs leaves by the port, so
// players, server browsers and masters see one server at one address however many there are, and
// no game's client knows.
//
// WHO GETS A DATAGRAM. A peer the front knows keeps its server (a FLOW); a stranger goes to the
// OPEN server, the one the policy (scale_policy.hpp) wants filled next. A flow is SEATED once the
// server has answered it with a game's own packets, not only handshakes and queries: it is then
// never moved while packets come. An unseated one (a browser asking who is there, a player turned
// away) moves to the open server when it asks again after kFlowMoveUs, but never between a server's
// challenge and the answer to it. A game packet from an
// address nobody has is a player whose router gave it a new port: it goes to the server that seats
// the same host, else to the open one.
//
// WHO MAY SPEAK UNASKED. Only the open server sends to a peer it has no flow with (its reports to
// the masters), so a list holds one entry for the port and it is the server with room.
//
// A flood of forged addresses fills nothing but its own places: the flows are a fixed table, a
// full row gives up its oldest unseated flow, and no datagram alone starts a server.
//
// The clock is the caller's; both sockets may be the simulated network's.
//
// ge:summary One public port in front of a game's servers: who gets each datagram
// ge:keywords server scaling front one-port-per-game flow seated open-server route nat-rebinding
// ge:keywords front_step front_open front_drop forged-address flood
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/front_link.hpp"
#include "net/transport.hpp"

namespace ge::server {

constexpr int64_t kFlowMoveUs = 3'000'000;    // an unseated flow asked again after this may move
constexpr int64_t kFlowQuietUs = 15'000'000;  // a seated one this long without packets is not

struct Flow {
  net::Address peer;      // family none: free
  int16_t slot = 0;       // its server, from 1
  uint8_t answers = 0;    // the game packets the server sent it, to kSeatedAnswers
  int64_t since_us = 0;   // when it was given the server
  int64_t heard_us = 0;   // the peer's last datagram
  int64_t played_us = 0;  // the last game packet either way
};

// One server behind the port, by its slot.
struct FrontServer {
  net::Address at;  // its own address on this machine (family none: it has not said yet)
  net::FrontReport report;
  int64_t heard_us = 0;
};

struct Front {
  net::Transport port;  // the game's public socket
  net::Transport back;  // the servers' side
  uint64_t key = 0;     // what a server's first report carries
  uint64_t seed = 0;    // the table's hash, so nobody can aim at a row
  std::vector<Flow> flows;
  std::vector<FrontServer> servers;  // by slot - 1
  int open = 0;                      // the open server's slot (0: none)
  int64_t look_us = 0;               // the next time a stranger's host may be looked for
  uint64_t in = 0, out = 0, dropped = 0;
  uint8_t buffer[net::kFrontFrame];
  uint8_t frame[net::kFrontFrame];
};

// The table made and the seeds set; the caller has opened the two transports.
void front_begin(Front& f, uint64_t key, uint64_t seed);
// Everything waiting on both sockets carried (at most `most` datagrams); how many were.
size_t front_step(Front& f, int64_t now_us, size_t most = 4096);
// Strangers go to `slot` from now on.
void front_open(Front& f, int slot);
// The server is gone: its flows are strangers again.
void front_drop(Front& f, int slot);
// A console line to `slot` ("": the front is there, said once a second).
bool front_line(Front& f, int slot, std::string_view line, int64_t now_us);

// A datagram that is no game packet of a seated player: a classic game's connectionless one, the
// engine's queries, masters' words and handshakes.
bool front_handshake(const uint8_t* data, size_t size);
// One that answers a challenge only its own server knows (`connect`): never moved, or the next
// server would refuse the answer for good.
bool front_answers_challenge(const uint8_t* data, size_t size);

}  // namespace ge::server
