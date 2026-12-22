// THE TRANSPORT: one way to send and receive datagrams, whatever carries them: a real UDP
// socket, TCP streams carrying them as frames (tcp_socket.hpp), a socket on the simulated
// network (whose links may be streams too: conditions.hpp), or a PIPE whose datagrams the caller
// carries itself (a browser page's WebTransport session, engine/web/browser.hpp; a forwarder's
// sockets and sessions behind one transport). A
// node (node.hpp) talks only to this, so the same node code runs a real game and a headless lab. A
// transport may have a capture attached: every datagram it sends and receives is written to it with
// the time the caller passed, so a real session and a simulated one are captured the same way.
//
// Over TCP a host listens and holds a stream a client (up to kMaxStreams), and a client holds one
// stream to its host; a datagram goes to the stream whose peer is its address, and one to an
// address with no stream fails. A stream that closes is dropped, and the node times the peer out.
//
// ge:summary The transport: datagrams over a UDP socket or the simulated network, captured
// ge:keywords net transport link send receive udp tcp stream sim datagram capture backend pipe
// ge:keywords datagram-pipe webtransport
// ge:skill net
// ge:test tests/net_node_test.cpp tests/net_udp_socket_test.cpp tests/net_tcp_socket_test.cpp
// ge:test tests/net_pipe_transport_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "net/address.hpp"
#include "net/capture.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/udp_socket.hpp"

namespace ge::net {

enum class TransportKind : uint8_t { none, udp, sim, tcp, pipe };

// A pipe the caller carries: `send` takes one datagram for `to` (false when it cannot go now);
// `receive` gives the oldest one that came into `buffer`, `from` set to its sender, and answers its
// size, or -1 when none has. A page's session has one peer and reports it for every datagram; a
// pipe may also carry several (a forwarder's sockets and sessions behind one transport).
struct DatagramPipe {
  bool (*send)(void* ctx, const Address& to, const uint8_t* data, size_t size) = nullptr;
  int (*receive)(void* ctx, uint8_t* buffer, size_t capacity, Address& from) = nullptr;
  void* ctx = nullptr;
};

// The most streams a TCP host holds: every peer's, and room for the ones it will deny.
constexpr size_t kMaxStreams = 64;

struct Tap;        // tap.hpp
struct PacketLog;  // packet_log.hpp

// FAKE CONDITIONS on a live transport, for a developer's experiments on a real game: every
// datagram it sends is put through `conditions` (conditions.hpp's fates: delay, jitter, loss,
// a drop pattern) before it leaves, so a LAN game plays as a bad link would. Datagrams held for
// their delay wait in a fixed pool and leave on the transport's next send or receive.
struct FakeLink {
  LinkConditions conditions;
  LinkState state;
  core::Rng rng{0};
  struct Held {
    int64_t at_us = 0;
    Address to;
    uint32_t size = 0;
    uint8_t data[kMaxDatagram];
  };
  std::vector<Held> held;    // the pool, sized once
  std::vector<int> waiting;  // indices into `held`, in the order they were held
  std::vector<int> free;
  uint64_t lost = 0, delayed = 0, overflow = 0;
};

struct Transport {
  TransportKind kind = TransportKind::none;
  Address local;
  UdpSocket udp;
  UdpSocket udp6;        // a UDP transport's IPv6 socket beside its IPv4 one (`open_udp6_beside`)
  TcpListener listener;  // a TCP host's
  std::vector<TcpStream> streams;  // a TCP host's accepted streams, or a client's one
  size_t next_stream = 0;          // where the next receive starts looking, round the streams
  SimNetwork* sim = nullptr;
  DatagramPipe pipe;           // a pipe transport's
  Capture* capture = nullptr;  // when set, every datagram in and out is written to it
  Tap* tap = nullptr;          // when set, every datagram in and out is mirrored to it (tap.hpp)
  PacketLog* log = nullptr;    // when set, every datagram in and out is written to it as text
  FakeLink* fake = nullptr;    // when set, every send goes through its conditions first
  uint64_t send_failures = 0;
  // Every datagram that left and came, and their bytes (a rate meter reads them: net/rates.hpp).
  uint64_t sent_packets = 0, sent_bytes = 0, received_packets = 0, received_bytes = 0;
  // A PUBLIC HOOK for a socket a game's own protocol owns: when set, every datagram received is
  // offered to it first, and one it takes (returns true: a master's ack, a hub's status ask) is
  // never handed to the game. The server core sets it for `ServerGame::serve` games, so they beat
  // to the masters and answer the hub without knowing either (engine/server/server.hpp).
  bool (*on_public)(void* ctx, const uint8_t* data, size_t size, const Address& from,
                    int64_t now_us) = nullptr;
  void* public_ctx = nullptr;
};

// A socket on the simulated network at `local` (family sim); false when it is taken.
bool open_sim_transport(Transport& t, SimNetwork& net, const Address& local);
// A real UDP socket bound at `bind`; false and `error` when the OS refuses it.
bool open_udp_transport(Transport& t, const Address& bind, std::string* error);
// An IPv6 socket at `bind` beside an open IPv4 UDP transport's (IPv6 only, no mapped addresses):
// a datagram to an IPv6 peer leaves by it and both are read. False and `error` when the OS
// refuses it or `t` is no IPv4 UDP transport; the transport is left as it was.
bool open_udp6_beside(Transport& t, const Address& bind, std::string* error);
// A TCP host listening at `bind`; a TCP client connecting to `host` (it sends once connected).
bool open_tcp_host_transport(Transport& t, const Address& bind, std::string* error);
bool open_tcp_client_transport(Transport& t, const Address& host, std::string* error);
// A pipe the caller carries (DatagramPipe); false when `pipe` has no send or receive.
bool open_pipe_transport(Transport& t, const DatagramPipe& pipe);
void close_transport(Transport& t);
// What the secrets of a node on `t` start from: the OS's random source on a real socket, whatever
// `seed` says (a run's seed is public: a server prints it, a recording names it); on the simulated
// network `seed` itself, so a lab repeats.
uint64_t secret_seed(const Transport& t, uint64_t seed);
// Fake conditions on `t`'s sends (null `fake` or default conditions: none); `pool` datagrams can
// be held at once, the rest dropped (counted in `overflow`).
void transport_fake(Transport& t, FakeLink* fake, const LinkConditions& c, uint64_t seed,
                    size_t pool = 256);
// Send what fake conditions held and is now due (a send and a receive do it too).
void transport_pump(Transport& t, int64_t now_us);

bool transport_send(Transport& t, const Address& to, const uint8_t* data, size_t size,
                    int64_t now_us);
// The next datagram waiting: its size, or -1 when none is. A simulated socket delivers what the
// network has delivered by its own clock; advance it first (sim_advance).
int transport_receive(Transport& t, uint8_t* buffer, size_t capacity, Address& from,
                      int64_t now_us);

}  // namespace ge::net
