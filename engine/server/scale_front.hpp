// ONE PUBLIC PORT OF A GAME (docs/servers.md § Servers that start as they are needed): its socket
// and, while there is one, the server behind it on the front link (net/front_link.hpp). A game has
// a range of them, and each is always the same server: whoever knows its address finds his friends
// there again. What comes to the port goes to the server with the sender's own address, what the
// server says leaves by the port, and no game's client knows.
//
// WITH NO SERVER RUNNING a game that can sleep is answered by its Sleeper (scale_sleep.hpp):
// strangers' questions at once, a join when a server is up, which then sees the
// player as if he had come to it. In all else the server answers for itself, also that it is full.
//
// ON SHOW OR NOT (`shown`). A game shows the ports in use and one empty one (scale_policy.hpp). The
// others take a join, since somebody was told the address, but answer no browser and tell no
// master; a master that had been told is told goodbye.
//
// UNASKED WORDS of a server are its reports to the masters: those to an address nothing has come
// from lately. They are kept, for the sleeper to say again.
//
// A DOOR is a second socket to the same server, on this machine alone, for its TV: whoever comes
// by it is told apart from the players.
//
// ge:summary One public port of a game and the server behind it, running or not
// ge:keywords server scaling front port-range one-server-a-port route shown hidden masters door
// ge:keywords front_step front_show front_drop front_door
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "net/front_link.hpp"
#include "net/transport.hpp"
#include "server/scale_sleep.hpp"

namespace ge::server {

constexpr int64_t kHeardUs = 15'000'000;  // an address heard from this long ago is a stranger again

// Who was heard from lately, as bits: one address may pass for another, never for a stranger.
struct Heard {
  std::array<uint64_t, 1024> now{}, before{};
  int64_t since_us = 0;
};

struct Front {
  net::Transport port;  // the public socket
  net::Transport back;  // the server's side
  uint64_t key = 0;     // what a server's first report carries
  uint64_t seed = 0;    // Heard's hash, so nobody can aim at a bit
  int slot = 1;         // its place in the game's range, from 1

  net::Address at;  // the server's own address on this machine (family none: none is up)
  net::FrontReport report;
  bool ending = false;  // it was asked to end, and its port stays: its goodbyes are kept

  bool shown = true;
  bool listed = false;  // a master has been told of it since it was last told goodbye
  Heard heard;
  Sleeper sleep;
  std::vector<SleepOut> said;  // what the sleeper last had to say

  std::unique_ptr<net::Transport> door;  // null until front_door
  struct Visitor {
    net::Address peer;
    int answers = 0;        // the game packets the server sent it
    int64_t played_us = 0;  // the last game packet either way
  };
  std::array<Visitor, 8> visitors{};  // who came by the door

  int64_t knock_us = 0;  // the last time a join went to the server
  bool news = false;     // a join waits or the server is up: look now (the caller clears it)
  uint64_t in = 0, out = 0, dropped = 0;
  uint8_t buffer[net::kFrontFrame];
  uint8_t frame[net::kFrontFrame];
};

// The caller has opened the two transports.
void front_begin(Front& f, int slot, uint64_t key, uint64_t seed);
// Everything waiting on its sockets carried (at most `most` datagrams); how many were.
size_t front_step(Front& f, int64_t now_us, size_t most = 4096);
bool front_up(const Front& f);
// On show from now on, or not.
void front_show(Front& f, bool shown, int64_t now_us);
// The sleeper's turn, a few times a second. `quiet`: nobody is on the server, so what it answers
// may be learned.
void front_sleep(Front& f, bool quiet, int64_t now_us);
// The masters that were told of the port are told that it goes.
void front_farewell(Front& f, int64_t now_us);
// The server is gone, and its door with it.
void front_drop(Front& f);
// The door, opened at `at` (this machine's, port 0 any) when it is not yet: its address, family
// none when it cannot be had.
net::Address front_door(Front& f, const net::Address& at);
// How many have joined through the door.
int front_door_seated(const Front& f, int64_t now_us);
// A console line to the server ("": the front is there, said once a second).
bool front_line(Front& f, std::string_view line, int64_t now_us);

// A datagram that is no game packet of a seated player: a classic game's connectionless one, the
// engine's queries, masters' words and handshakes.
bool front_handshake(const uint8_t* data, size_t size);

}  // namespace ge::server
