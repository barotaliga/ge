// A NODE'S LIVE STREAM ON THE HUB'S OWN PORT (docs/hub.md § Live over the hub's own port): a page
// opens its WebSocket here, never at the node, so a page on https may (a browser refuses `ws://`
// from a secure page) and the operator opens one port with one certificate.
//
//   GET /live/<node>                  a TV node's stream (the record's `web` port)
//   GET /live/<forwarder>?to=<server> a game played through a forwarder's WebSocket face
//
// Only a node the hub has a record of is opened, at its own address and the port its record names,
// and a forwarder only for a server it reaches: a visitor names no address of their own, so the hub
// is never an open relay. Nothing of the visitor goes to the node: no cookie, no header. The node
// must answer as a WebSocket (101 with the right accept) before the page is answered, so what some
// other service says never shows under the hub's name. Then bytes pass both ways as they are; a
// side that reads slowly holds the other one back. Most `kMostCarried` at once, `kMostCarriedEach`
// a visitor; one where nothing passes for `kCarryIdle_us` is closed.
//
//   carry_take(carry, stream, ask, now, out)   every update: carry_update   the end: carry_close
//
// ge:summary The hub's live streams: a listed node's WebSocket carried on the hub's own port
// ge:keywords hub live carry websocket wss https secure-page mixed-content relay pass-through
// ge:keywords same-origin one-port tv forwarder upgrade
// ge:skill net
// ge:test tests/hub_carry_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hub/api.hpp"
#include "hub/poller.hpp"
#include "net/address.hpp"
#include "net/tcp_socket.hpp"

namespace ge::hub {

inline constexpr std::string_view kLivePath = "/live/";
inline constexpr size_t kMostCarried = 192;
inline constexpr int kMostCarriedEach = 8;
inline constexpr int64_t kCarryOpen_us = 10000000;   // the node has not answered by then: given up
inline constexpr int64_t kCarryIdle_us = 120000000;  // nothing either way for this long: closed
inline constexpr size_t kCarryHeld = size_t{64} * 1024;  // the most held for a side that lags

// Where a `/live/...` leads: the node's own address with its record's port, and what it is asked.
struct CarryTo {
  net::Address node;
  std::string path;
};
// False when the target is no listed node's stream (`out` untouched).
bool carry_to(const Poller& p, std::string_view target, CarryTo& out);

// The address of a page's own hub for a TV node's stream, or a forwarder's (`to` a server): what
// the viewer's `--tv=` and `--join=` say, made whole by the page (watch.cpp).
std::string live_path(const net::Address& node);
std::string live_path(const net::Address& forwarder, const net::Address& to);

struct Carried {
  net::TcpStream page, node;
  std::string from;           // the visitor, as caps count them ("" not counted)
  std::string reply;          // the page's 101, sent once the node has answered with its own
  std::vector<uint8_t> head;  // the node's answer, until it is whole
  bool open = false;
  bool ending = false;  // one side is done: what is left goes to the page, then both close
  int64_t moved_us = 0;
  uint64_t moved = 0;  // bytes either way at `moved_us`
};

struct Carry {
  std::vector<Carried> streams;
  uint64_t opened = 0, refused = 0;
};

// What a page asked: its target, its whole request (and what came after the head).
struct CarryAsk {
  std::string_view target;
  std::span<const uint8_t> bytes;
  std::string from;
};
// Takes the page's stream over and starts opening the node's: true, and `page` is empty. False
// with the answer to send: no such stream (404), no upgrade (400), too many (503).
bool carry_take(Carry& c, const Poller& p, net::TcpStream& page, const CarryAsk& ask,
                int64_t now_us, Answer& out);
void carry_update(Carry& c, int64_t now_us);
void carry_close(Carry& c);

}  // namespace ge::hub
