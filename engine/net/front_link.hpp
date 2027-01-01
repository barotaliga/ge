// THE FRONT LINK: the wire between a FRONT (server/scale_front.hpp: the process that holds a
// game's one public port) and the servers behind it, each a process of its own on this machine's
// loopback. A player's datagram crosses it whole with the player's own address in front, so the
// server behind sees who it is from and answers them by name: bans, logs, throttles and the
// masters' checks work as if the public port were its own.
//
//   frame   'g' 'e' 'F' 'L', type (8), then
//   data    the peer (family 8, bytes 16, port 16), the datagram: to the server one that came from
//           the peer, to the front one for it
//   report  key (64), slot (16), people, seats, seated, watchers, bots (16 each), flags (8), the
//   map:
//           the server to the front, once a second and when it starts (its hello)
//   line    a console line for the server to run ("": none, the front is there)
//
// WHO IS BELIEVED: the server takes frames only from the front's address, which it was given by
// whoever started it; the front takes a server's address from its first report, which carries the
// key it was started with. The key goes by the environment (kFrontEnv), never a command line that
// every user of the machine can read.
//
// The server's end is a DatagramPipe, so its socket is a Transport like any other and no game
// knows it is behind a front.
//
// ge:summary The wire between a front that holds a public port and the servers behind it
// ge:keywords net front-link front wrap datagram peer-address loopback child-server report scaling
// ge:keywords one-port-per-game pipe environment-key
// ge:skill net
// ge:test tests/server_scale_front_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"

namespace ge::net {

constexpr size_t kFrontHeader = 4 + 1 + 1 + 16 + 2;
constexpr size_t kFrontFrame = kFrontHeader + kMaxDatagram;
constexpr const char* kFrontEnv = "GE_SERVER_FRONT";
// A server whose front has been silent this long ends: nobody can reach it any more.
constexpr int64_t kFrontGoneUs = 60'000'000;

enum class FrontFrame : uint8_t { none = 0, data = 1, report = 2, line = 3 };

// What a server behind the front says of itself.
struct FrontReport {
  uint16_t slot = 0;      // which of its game's servers, from 1
  uint16_t people = 0;    // players and spectators, never a bot
  uint16_t seats = 0;     // how many players it takes
  uint16_t seated = 0;    // the seats taken, bots among them
  uint16_t watchers = 0;  // the TV's viewers
  uint16_t bots = 0;      // bots that joined over the network, in seats people could have
  bool match = false;     // a match is on that a newcomer cannot play in
  bool recording = false;
  std::string map;
};

// The frame's type; `none` for what is no frame.
FrontFrame front_frame(const uint8_t* data, size_t size);
// `data` for or from `peer` into `out` (kFrontFrame bytes); its size, 0 when it is too large.
size_t front_wrap(uint8_t* out, const Address& peer, const uint8_t* data, size_t size);
// The peer of a data frame; its datagram is what follows kFrontHeader. False when cut short.
bool front_peer(const uint8_t* frame, size_t size, Address& peer);
size_t front_write_report(uint8_t* out, size_t capacity, uint64_t key, const FrontReport& r);
bool front_read_report(const uint8_t* frame, size_t size, uint64_t& key, FrontReport& r);
size_t front_write_line(uint8_t* out, size_t capacity, std::string_view line);

// Where a server's front is and what to say there, as the environment carries it: "address key
// slot", the key in hex.
struct FrontPlace {
  Address front;
  uint64_t key = 0;
  uint16_t slot = 0;
};
std::string front_place_text(const FrontPlace& p);
bool front_place_read(std::string_view text, FrontPlace& p);

// The secret the front and its servers make challenges with, so one answers the other's.
uint64_t front_secret(uint64_t key);

// THE SERVER'S END. `link` is its own socket to the front (any transport); `front_link_pipe` is
// what the game's transport is opened over (open_pipe_transport), its `local` set to the public
// address by the caller.
struct FrontLink {
  FrontPlace place;
  Transport link;
  int64_t now_us = 0;              // the caller's clock, set by front_link_update
  int64_t heard_us = 0;            // when the front was last heard
  int64_t said_us = -1;            // when the last report went
  FrontReport said;                // that report
  uint64_t players = 0;            // the datagrams that came from peers
  std::vector<std::string> lines;  // console lines the front sent, for the caller to run
  uint8_t frame[kFrontFrame];
};

DatagramPipe front_link_pipe(FrontLink& l);
// Each frame: the report sent when a second has passed or `r` says something new. False when the
// front has been gone for kFrontGoneUs.
bool front_link_update(FrontLink& l, const FrontReport& r, int64_t now_us);

}  // namespace ge::net
