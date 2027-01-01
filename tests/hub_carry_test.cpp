// engine/hub/carry.hpp: a live stream's path leads only to a node the hub lists, at the port its
// record names, and to a forwarder only for a server it reaches; a page's WebSocket is carried to
// the node and back over loopback; a page is refused what is not listed, not a WebSocket, or one
// too many; a node that answers with a page of its own is never shown.
//
// ge:summary Test: the hub's live streams: what is carried, what is refused, the bytes passed on
// ge:keywords test hub live carry websocket relay refused cap loopback
// ge:skill net testing
#include "hub/carry.hpp"

#include <chrono>
#include <string>
#include <thread>

#include "check.hpp"
#include "hops/forward/forward.hpp"
#include "hub/http.hpp"
#include "net/websocket.hpp"

using namespace ge::net;
using namespace ge::hub;

namespace {

HubNode node_at(const Address& a, NodeKind kind, const char* key, const std::string& value) {
  HubNode n;
  n.address = a;
  n.kind = n.status.kind = kind;
  n.listed = n.have = true;
  n.status.keys = {{key, value}};
  return n;
}

std::span<const uint8_t> bytes_of(const std::string& s) {
  return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

std::string upgrade(const std::string& target) {
  return "GET " + target +
         " HTTP/1.1\r\nHost: hub\r\nCookie: game=q1\r\nUpgrade: websocket\r\nConnection: "
         "Upgrade\r\n"
         "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
}

// A hub, a node's listener and a page, turned together until `done`.
struct Trial {
  HttpServer hub;
  TcpListener listener;
  TcpStream page, node;
  Poller p;
  HubSpec spec;
  std::string at_page, at_node;
  int64_t now = 0;
  bool up = false;

  Trial() {
    std::string err;
    up = http_open(hub, loopback_v4(0), err) && tcp_listen(listener, loopback_v4(0), &err);
    if (!up) ge::test::skip("no loopback TCP socket here: " + err);
    p.nodes.push_back(
        node_at(loopback_v4(28000), NodeKind::tv, "web", std::to_string(listener.local.port)));
  }
  ~Trial() {
    tcp_close(page);
    tcp_close(node);
    tcp_close_listener(listener);
    http_close(hub);
  }
  void ask(const std::string& request) {
    at_page.clear();
    tcp_close(page);
    std::string err;
    CHECK(tcp_connect(page, hub.listener.local, &err));
    tcp_send_bytes(page, bytes_of(request).data(), request.size());
  }
  template <class Done>
  bool until(Done done) {
    for (int i = 0; i < 2000 && !done(); i++) {
      now += 1000;
      http_update(hub, p, spec, now);
      if (node.handle == -1) tcp_accept(listener, node);
      read(page, at_page);
      read(node, at_node);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return done();
  }
  static void read(TcpStream& s, std::string& into) {
    if (s.handle == -1) return;
    tcp_pump(s);
    std::vector<uint8_t> b;
    tcp_take_bytes(s, b);
    into.append(reinterpret_cast<const char*>(b.data()), b.size());
  }
  // The node answers the hub's upgrade as a WebSocket does.
  void answer() {
    std::string reply, err;
    size_t used = 0;
    CHECK(ws_handshake(bytes_of(at_node), reply, used, err) == 1);
    at_node.erase(0, used);
    tcp_send_bytes(node, bytes_of(reply).data(), reply.size());
  }
};

bool has(const std::string& s, std::string_view what) { return s.find(what) != s.npos; }

}  // namespace

TEST(a_live_path_leads_only_to_what_the_hub_lists) {
  Poller p;
  const Address tv = ipv4(10, 0, 0, 5, 28000), fwd = ipv4(10, 0, 0, 9, 30000);
  const Address server = ipv4(10, 0, 0, 1, 27500), other = ipv4(10, 0, 0, 2, 27500);
  p.nodes = {node_at(tv, NodeKind::tv, "web", "28080"),
             node_at(fwd, NodeKind::forward, "websocket", "4434"),
             node_at(server, NodeKind::game, "web", "80"),
             node_at(other, NodeKind::game, "web", "80")};
  p.nodes[1].status.keys.emplace_back(std::string(ge::forward::kReachKey), to_string(server));
  CarryTo to;
  CHECK(live_path(tv) == "/live/10.0.0.5:28000" && carry_to(p, live_path(tv), to));
  CHECK(to_string(to.node) == "10.0.0.5:28080" && to.path == "/");
  CHECK(live_path(fwd, server) == "/live/10.0.0.9:30000?to=10.0.0.1:27500");
  CHECK(carry_to(p, live_path(fwd, server), to));
  CHECK(to_string(to.node) == "10.0.0.9:4434" && to.path == "/play?to=10.0.0.1:27500");
  CHECK(!carry_to(p, live_path(fwd, other), to));  // not in the forwarder's reach
  CHECK(!carry_to(p, live_path(fwd), to) && !carry_to(p, live_path(tv, server), to));
  CHECK(!carry_to(p, live_path(server), to));    // a game server is no broadcast
  CHECK(!carry_to(p, "/live/10.0.0.5:22", to));  // a listed host's other port
  CHECK(!carry_to(p, "/live/192.168.0.1:80", to) && !carry_to(p, "/live/", to));
  for (const char* port : {"", "0", "70000", "80x"}) {
    p.nodes[0].status.keys = {{"web", port}};
    CHECK(!carry_to(p, live_path(tv), to));
  }
  p.nodes[0] = node_at(tv, NodeKind::tv, "web", "28080");
  p.nodes[0].have = false;
  CHECK(!carry_to(p, live_path(tv), to));
}

TEST(a_pages_stream_is_carried_to_the_node_and_back) {
  Trial t;
  if (!t.up) return;
  const auto hello = ws_frame(WsOp::text, bytes_of("hello"));
  t.ask(upgrade("/live/127.0.0.1:28000") + std::string(hello.begin(), hello.end()));
  CHECK(t.until([&] { return has(t.at_node, "hello"); }));
  CHECK(t.at_node.rfind("GET / HTTP/1.1\r\n", 0) == 0);
  CHECK(!has(t.at_node, "Cookie") && !has(t.at_node, "dGhlIHNhbXBsZSBub25jZQ=="));
  CHECK(t.at_page.empty());  // nothing said before the node has
  t.answer();
  // More than either side holds at once: none of it lost, and in order.
  std::string sent;
  CHECK(t.until([&] {
    while (sent.size() < 1000000) {
      const std::string piece(4096, static_cast<char>('a' + sent.size() / 4096 % 26));
      if (!tcp_send_bytes(t.node, bytes_of(piece).data(), piece.size())) break;
      sent += piece;
    }
    return sent.size() >= 1000000 && t.at_page.size() > sent.size();
  }));
  CHECK(has(t.at_page, "HTTP/1.1 101") && has(t.at_page, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
  CHECK(t.at_page.substr(t.at_page.find("\r\n\r\n") + 4) == sent);
  const std::string more = "and back";
  tcp_send_bytes(t.page, bytes_of(more).data(), more.size());
  CHECK(t.until([&] { return has(t.at_node, more); }));
  CHECK(t.hub.conns.empty() && t.hub.carry.streams.size() == 1);
  // The node gone, the page is closed; the page gone, the node is.
  tcp_close(t.node);
  CHECK(t.until([&] { return t.page.closed; }) && t.hub.carry.streams.empty());
}

TEST(a_stream_where_nothing_passes_is_closed) {
  Trial t;
  if (!t.up) return;
  t.ask(upgrade("/live/127.0.0.1:28000"));
  CHECK(t.until([&] { return has(t.at_node, "\r\n\r\n"); }));
  t.answer();
  CHECK(t.until([&] { return has(t.at_page, "101"); }));
  t.now += kCarryIdle_us - 1000000;
  http_update(t.hub, t.p, t.spec, t.now);
  CHECK(t.hub.carry.streams.size() == 1);
  t.now += 2000000;
  http_update(t.hub, t.p, t.spec, t.now);
  CHECK(t.hub.carry.streams.empty());
}

TEST(what_is_not_a_listed_websocket_is_refused) {
  Trial t;
  if (!t.up) return;
  const auto whole = [&] { return has(t.at_page, "}"); };
  t.ask(upgrade("/live/127.0.0.1:" + std::to_string(t.listener.local.port)));
  CHECK(t.until(whole) && t.at_page.rfind("HTTP/1.1 404", 0) == 0);
  t.ask("GET /live/127.0.0.1:28000 HTTP/1.1\r\nHost: hub\r\n\r\n");
  CHECK(t.until(whole) && t.at_page.rfind("HTTP/1.1 400", 0) == 0);
  CHECK(t.node.handle == -1);  // neither reached the node
  // A node's port that is some other service: its page is not shown as the hub's.
  t.ask(upgrade("/live/127.0.0.1:28000"));
  CHECK(t.until([&] { return has(t.at_node, "\r\n\r\n"); }));
  const std::string page = "HTTP/1.1 200 OK\r\n\r\n<script>{}</script>";
  tcp_send_bytes(t.node, bytes_of(page).data(), page.size());
  CHECK(t.until(whole) && t.at_page.rfind("HTTP/1.1 503", 0) == 0 && !has(t.at_page, "script"));
}

TEST(a_visitor_and_the_hub_have_a_most_of_streams) {
  Trial t;
  if (!t.up) return;
  const std::string from_one = upgrade("/live/127.0.0.1:28000");
  Carry c;
  const auto take = [&](const std::string& from) {
    TcpStream page;
    Answer out;
    const CarryAsk ask{"/live/127.0.0.1:28000", bytes_of(from_one), from};
    return carry_take(c, t.p, page, ask, 0, out) ? 200 : out.code;
  };
  for (int i = 0; i < kMostCarriedEach; i++) CHECK(take("one") == 200);
  CHECK(take("one") == 503 && take("two") == 200 && take("") == 200);
  c.streams.resize(kMostCarried);
  CHECK(take("three") == 503);
  carry_close(c);
}
