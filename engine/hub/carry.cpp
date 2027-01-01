// The hub's live streams, defined: where a path leads, the node opened, the bytes passed on.
//
// ge:summary The hub's live streams defined: the listed node found, opened, its bytes passed on
// ge:keywords hub live carry websocket upgrade pass-through cap idle back-pressure
// ge:skill net
// ge:test tests/hub_carry_test.cpp
#include "hub/carry.hpp"

#include <algorithm>
#include <charconv>

#include "hops/forward/forward.hpp"
#include "hub/http.hpp"
#include "net/websocket.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

constexpr std::string_view kTo = "?to=";
// Any 16 bytes do: the key only proves that the answer comes from a WebSocket (RFC 6455 § 1.3).
constexpr std::string_view kKeyBytes = "a hub's own page";

std::string node_key() {
  return gn::base64({reinterpret_cast<const uint8_t*>(kKeyBytes.data()), 16});
}

std::string_view key_of(const gn::Status& s, std::string_view key) {
  for (const auto& [k, v] : s.keys)
    if (k == key) return v;
  return {};
}

bool port_of(std::string_view text, uint16_t& port) {
  const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), port);
  return err == std::errc() && end == text.data() + text.size() && port != 0;
}

size_t held(const gn::TcpStream& s) { return s.out.size() - s.out_head; }

bool send_text(gn::TcpStream& s, std::string_view text) {
  return gn::tcp_send_bytes(s, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

// What `from` has, as much as `to` has room for.
void pass(gn::TcpStream& from, gn::TcpStream& to) {
  from.read_budget = kCarryHeld - std::min(kCarryHeld, held(to));
  gn::tcp_pump(from);
  std::vector<uint8_t> bytes;
  if (gn::tcp_take_bytes(from, bytes) > 0) gn::tcp_send_bytes(to, bytes.data(), bytes.size());
}

// The node's answer read: 1 when it is the WebSocket it should be, 0 not whole yet, -1 it is not.
int node_answered(Carried& s) {
  // No more than the answer may be: what the stream has after it waits for the page's room.
  s.node.read_budget = gn::kWsMostHandshake - s.head.size();
  gn::tcp_pump(s.node);
  gn::tcp_take_bytes(s.node, s.head);
  const std::string_view text(reinterpret_cast<const char*>(s.head.data()), s.head.size());
  const size_t end = text.find("\r\n\r\n");
  if (end == std::string_view::npos)
    return s.node.closed || s.head.size() >= gn::kWsMostHandshake ? -1 : 0;
  const std::string_view head = text.substr(0, end);
  if (head.rfind("HTTP/1.1 101", 0) != 0 ||
      head.find(gn::ws_accept(node_key())) == std::string_view::npos)
    return -1;
  send_text(s.page, s.reply);
  const size_t rest = end + 4;
  if (s.head.size() > rest) gn::tcp_send_bytes(s.page, s.head.data() + rest, s.head.size() - rest);
  s.head = {};
  return 1;
}

void step(Carried& s, int64_t now_us) {
  if (!s.open && !s.ending) {
    gn::tcp_pump(s.page);
    const int got = node_answered(s);
    if (got == 1) s.open = true;
    if (got < 0 || (got == 0 && now_us - s.moved_us > kCarryOpen_us)) {
      send_text(s.page, http_error(503, "the node does not answer with its stream",
                                   "open the match in the game, or try again in a moment"));
      s.ending = true;
    }
  }
  if (s.open && !s.ending) {
    pass(s.node, s.page);
    pass(s.page, s.node);
    s.ending = s.node.closed;
  }
  gn::tcp_pump(s.page);
  const uint64_t moved = s.page.sent + s.page.received + s.node.sent + s.node.received;
  if (moved != s.moved) {
    s.moved = moved;
    s.moved_us = now_us;
  }
  const bool over = s.page.closed || (s.ending && held(s.page) == 0) ||
                    now_us - s.moved_us > (s.open ? kCarryIdle_us : 2 * kCarryOpen_us);
  if (!over) return;
  gn::tcp_close(s.page);
  gn::tcp_close(s.node);
}

}  // namespace

std::string live_path(const gn::Address& node) {
  return std::string(kLivePath) + gn::to_string(node);
}

std::string live_path(const gn::Address& forwarder, const gn::Address& to) {
  return live_path(forwarder) + std::string(kTo) + gn::to_string(to);
}

bool carry_to(const Poller& p, std::string_view target, CarryTo& out) {
  if (target.rfind(kLivePath, 0) != 0) return false;
  target.remove_prefix(kLivePath.size());
  const size_t q = target.find('?');
  const std::string_view query = q == std::string_view::npos ? "" : target.substr(q);
  gn::Address at, to;
  if (!gn::parse_address(target.substr(0, q), at)) return false;
  const HubNode* n = poller_find(p, at);
  if (n == nullptr || !n->have) return false;
  CarryTo found{n->address, "/"};
  std::string_view port;
  if (n->kind == gn::NodeKind::tv && query.empty()) {
    port = key_of(n->status, "web");
  } else if (n->kind == gn::NodeKind::forward && query.rfind(kTo, 0) == 0 &&
             gn::parse_address(query.substr(kTo.size()), to) && poller_find(p, to) != nullptr &&
             ge::forward::status_reaches(n->status, to)) {
    port = key_of(n->status, ge::forward::kWebSocketKey);
    found.path = "/play" + std::string(kTo) + gn::to_string(to);
  }
  if (!port_of(port, found.node.port)) return false;
  out = std::move(found);
  return true;
}

bool carry_take(Carry& c, const Poller& p, gn::TcpStream& page, const CarryAsk& ask, int64_t now_us,
                Answer& out) {
  const auto refuse = [&](int code, const char* what, const char* next) {
    c.refused++;
    out = {};
    out.code = code;
    out.body = std::string("{\"error\":\"") + what + "\",\"next\":\"" + next + "\"}";
    return false;
  };
  CarryTo to;
  if (!carry_to(p, ask.target, to))
    return refuse(404, "the hub lists no such live stream", "open the match from the front page");
  Carried s;
  std::string error;
  size_t used = 0;
  if (gn::ws_handshake(ask.bytes, s.reply, used, error) != 1)
    return refuse(400, "a live stream is a WebSocket", "open the match's page instead");
  const auto theirs = std::count_if(c.streams.begin(), c.streams.end(), [&](const Carried& one) {
    return !ask.from.empty() && one.from == ask.from;
  });
  if (c.streams.size() >= kMostCarried || theirs >= kMostCarriedEach)
    return refuse(503, "the hub carries too many live streams",
                  "close another match's page, or try again in a moment");
  if (!gn::tcp_connect(s.node, to.node, &error))
    return refuse(503, "the node cannot be reached", "try again in a moment");
  send_text(s.node, "GET " + to.path + " HTTP/1.1\r\nHost: " + gn::to_string(to.node) +
                        "\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n"
                        "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " +
                        node_key() + "\r\n\r\n");
  // A page may speak right after its head; it waits behind the request.
  if (ask.bytes.size() > used)
    gn::tcp_send_bytes(s.node, ask.bytes.data() + used, ask.bytes.size() - used);
  s.page = std::move(page);
  page = {};
  s.from = ask.from;
  s.moved_us = now_us;
  c.opened++;
  c.streams.push_back(std::move(s));
  return true;
}

void carry_update(Carry& c, int64_t now_us) {
  for (Carried& s : c.streams) step(s, now_us);
  std::erase_if(c.streams, [](const Carried& s) { return s.page.handle == -1; });
}

void carry_close(Carry& c) {
  for (Carried& s : c.streams) {
    gn::tcp_close(s.page);
    gn::tcp_close(s.node);
  }
  c.streams.clear();
}

}  // namespace ge::hub
