// engine/hub/http.hpp and main.hpp: a request's head parsed (whole, partial, bad, too big), the
// response's headers (length, CORS, cache, HEAD without a body), events written line by line, the
// flags read, and a hub's HTTP server answering a GET, an event stream and a file larger than the
// stream's backlog on loopback (a sandbox with no loopback socket skips those).
//
// ge:summary Test: the hub's HTTP: parsing, responses, events, flags, a loopback GET and stream
// ge:keywords test hub http parse response sse event flags loopback
// ge:skill net testing
#include "hub/http.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "hub/main.hpp"
#include "temp_dir.hpp"

using namespace ge::net;
using namespace ge::hub;

TEST(http_parses_a_request_head) {
  HttpRequest r;
  CHECK(http_parse("GET /v1 HTTP/1.1\r\nHost: x\r\n", r) == HttpParse::more);
  CHECK(http_parse("GET /v1/servers?mode=ffa HTTP/1.1\r\nHost: x\r\n\r\nrest", r) == HttpParse::ok);
  CHECK(r.method == "GET" && r.target == "/v1/servers?mode=ffa" && r.version == "HTTP/1.1");
  CHECK(r.head_size == std::string("GET /v1/servers?mode=ffa HTTP/1.1\r\nHost: x\r\n\r\n").size());
  CHECK(!r.gzip);
  CHECK(http_parse("GET /a HTTP/1.1\r\naccept-encoding: br, GZIP\r\n\r\n", r) == HttpParse::ok);
  CHECK(r.gzip);  // the viewer's files may go packed
  CHECK(http_parse("GARBAGE\r\n\r\n", r) == HttpParse::bad);
  CHECK(http_parse("GET v1 HTTP/1.1\r\n\r\n", r) == HttpParse::bad);
  CHECK(http_parse(std::string(kMaxRequest + 10, 'a'), r) == HttpParse::too_big);
}

TEST(a_server_beside_the_hub_is_joined_by_the_name_the_visitor_used) {
  const std::string page =
      "<a href=\"se://join/127.0.0.1:27500\">Join</a><a href=\"/join/127.0.0.1:27500\">Play</a>"
      "<code>127.0.0.1:27500</code><a href=\"se://join/192.0.2.7:27500\">Join</a>";
  const auto read_at = [&page](std::string_view host) {
    Answer a;
    a.type = "text/html";
    a.body = page;
    name_own_machine(a, host);
    return a.body;
  };
  CHECK(read_at("hub.example:28080") ==
        "<a href=\"se://join/hub.example:27500\">Join</a><a href=\"/join/127.0.0.1:27500\">Play</a>"
        "<code>hub.example:27500</code><a href=\"se://join/192.0.2.7:27500\">Join</a>");
  CHECK(read_at("192.168.1.20").find("se://join/192.168.1.20:27500") != std::string::npos);
  for (const char* same : {"", "localhost:28080", "127.0.0.1:28080", "[::1]:28080", "a\"b"})
    CHECK(read_at(same) == page);
  Answer json;
  json.type = "application/json";
  json.body = page;
  name_own_machine(json, "hub.example");
  CHECK(json.body == page);  // the API's addresses are its own names for the servers
}

TEST(http_writes_responses_and_events) {
  Answer a;
  a.body = "{\"a\":1}";
  a.max_age_s = 4;
  const std::string r = http_response(a, false);
  CHECK(r.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
  CHECK(r.find("Content-Length: 7\r\n") != std::string::npos);
  CHECK(r.find("Access-Control-Allow-Origin: *\r\n") != std::string::npos);
  CHECK(r.find("Cache-Control: public, max-age=4\r\n") != std::string::npos);
  CHECK(r.size() >= 7 && r.substr(r.size() - 7) == a.body);
  const std::string h = http_response(a, true);
  CHECK(h.find("Content-Length: 7\r\n") != std::string::npos &&
        h.substr(h.size() - 4) == "\r\n\r\n");
  CHECK(r.find("Content-Encoding") == std::string::npos);
  a.encoding = "gzip";
  const std::string gz = http_response(a, false);
  CHECK(gz.find("Content-Encoding: gzip\r\nVary: Accept-Encoding\r\n") != std::string::npos);
  CHECK(http_error(404, "x", "y").rfind("HTTP/1.1 404 Not Found", 0) == 0);
  const std::string moved = http_redirect("http://localhost:28080/demos");
  CHECK(moved.rfind("HTTP/1.1 307 Temporary Redirect\r\n", 0) == 0);
  CHECK(moved.find("Location: http://localhost:28080/demos\r\n") != std::string::npos);
  CHECK(sse_event("status", "{}", 3) == "id: 3\nevent: status\ndata: {}\n\n");
  CHECK(sse_event("m", "a\nb", 1) == "id: 1\nevent: m\ndata: a\ndata: b\n\n");
}

// A hub bound to every address is opened at 0.0.0.0, which a browser does not count as a secure
// page (no WebGPU, so no picture): such a request is sent to localhost, the same machine.
TEST(http_sends_the_any_address_to_localhost) {
  CHECK(local_host("0.0.0.0:28080") == "localhost:28080");
  CHECK(local_host("0.0.0.0") == "localhost");
  CHECK(local_host("[::]:28080") == "localhost:28080");
  CHECK(local_host("localhost:28080").empty() && local_host("127.0.0.1:28080").empty());
  CHECK(local_host("192.168.1.20:28080").empty() && local_host("hub.example").empty());
  CHECK(local_host("0.0.0.0.example").empty() && local_host("").empty());
}

TEST(hub_reads_its_flags) {
  HubOptions o;
  std::string err;
  CHECK(hub_options({"--master=1.2.3.4:27900,sim:1:2", "--http=8080", "--list-every=5"}, o, err));
  CHECK(o.masters == "1.2.3.4:27900,sim:1:2" && o.http == 8080 && o.list_s == 5);
  HubOptions none;
  CHECK(hub_options({"--server=", "--demos="}, none, err) && none.masters == "shared");
  hub_shared_masters(HubSpec{}, none);  // no servers folder and none shipped: nothing to read
  CHECK(none.masters.empty() && !hub_has_work(none, err) &&
        err.find("--master") != std::string::npos);
  HubOptions bad;
  CHECK(!hub_options({"--master=x", "--http=99999"}, bad, err) &&
        err.find("--http") != std::string::npos);
  HubOptions acc;  // a hub that only keeps the accounts
  CHECK(hub_options({"--accounts=/srv/accounts", "--accounts-port=27911"}, acc, err));
  CHECK(acc.accounts == "/srv/accounts" && acc.accounts_port == 27911);
  HubOptions rv;  // a hub that only runs the rendezvous, on STUN's port or another
  CHECK(hub_options({"--rendezvous"}, rv, err) && rv.rendezvous == 3478);
  HubOptions rv2;
  CHECK(hub_options({"--rendezvous=3479", "--accounts=/srv/a"}, rv2, err) &&
        rv2.rendezvous == 3479);
  HubOptions rv3;
  CHECK(!hub_options({"--rendezvous=0"}, rv3, err) &&
        err.find("--rendezvous") != std::string::npos);
  std::vector<Address> masters;
  CHECK(master_list("sim:1:27900, sim:2:27900", masters, err) && masters.size() == 2);
}

namespace {

// What has come on `c`, added to `got`; a real wait when nothing has: loopback bytes land when the
// system gets to them, which on a busy machine is later than any number of tries in a row.
void take(TcpStream& c, std::string& got) {
  tcp_pump(c);
  std::vector<uint8_t> bytes;
  tcp_take_bytes(c, bytes);
  if (bytes.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  got.append(bytes.begin(), bytes.end());
}

std::string fetch_until(TcpStream& c, HttpServer& s, const Poller& p, const HubSpec& spec,
                        const std::string& want, int64_t& now) {
  std::string got;
  for (int i = 0; i < 900 && got.find(want) == std::string::npos; i++) {
    now += 10000;
    http_update(s, p, spec, now);
    take(c, got);
  }
  return got;
}

}  // namespace

TEST(http_serves_a_get_and_an_event_stream_on_loopback) {
  HttpServer s;
  std::string err;
  if (!http_open(s, loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  HubSpec spec;
  spec.game = "Test";
  Poller p;
  HubNode n;
  n.address = sim_address(5, 27500);
  n.have = n.listed = true;
  n.status.name = "first";
  n.changes = 1;
  p.nodes.push_back(n);
  int64_t now = 0;

  TcpStream c;
  CHECK(tcp_connect(c, s.listener.local, &err));
  const std::string req = "GET /v1/servers HTTP/1.1\r\nHost: hub\r\n\r\n";
  tcp_send_bytes(c, reinterpret_cast<const uint8_t*>(req.data()), req.size());
  std::string got = fetch_until(c, s, p, spec, "\"first\"", now);
  CHECK(got.rfind("HTTP/1.1 200 OK", 0) == 0 && got.find("\"count\":1") != std::string::npos);
  tcp_close(c);

  TcpStream e;
  CHECK(tcp_connect(e, s.listener.local, &err));
  const std::string ev = "GET /v1/servers/sim:5:27500/events HTTP/1.1\r\n\r\n";
  tcp_send_bytes(e, reinterpret_cast<const uint8_t*>(ev.data()), ev.size());
  got = fetch_until(e, s, p, spec, "\"first\"", now);
  CHECK(got.find("text/event-stream") != std::string::npos);
  CHECK(got.find("event: status") != std::string::npos);
  p.nodes[0].status.name = "second";
  p.nodes[0].changes = 2;
  got = fetch_until(e, s, p, spec, "\"second\"", now);
  CHECK(got.find("id: 2") != std::string::npos);
  p.nodes.clear();
  got = fetch_until(e, s, p, spec, "event: gone", now);
  CHECK(got.find("event: gone") != std::string::npos);
  CHECK(s.stats.answered == 1 && s.stats.streams == 1 && s.stats.events == 2);
  tcp_close(e);
  http_close(s);
}

TEST(http_keeps_places_for_pages_when_event_streams_are_many) {
  HttpServer s;
  std::string err;
  if (!http_open(s, loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  HubSpec spec;
  Poller p;
  HubNode n;
  n.address = sim_address(5, 27500);
  n.have = n.listed = true;
  n.status.name = "first";
  p.nodes.push_back(n);
  int64_t now = 0;
  s.conns.resize(kMaxEventStreams);
  for (HttpConn& c : s.conns) {  // as many readers as may stay, none of them asking for more
    c.events = true;
    c.node = n.address;
  }
  const auto ask = [&](const char* target) {
    TcpStream c;
    CHECK(tcp_connect(c, s.listener.local, &err));
    const std::string req = std::string("GET ") + target + " HTTP/1.1\r\nHost: hub\r\n\r\n";
    tcp_send_bytes(c, reinterpret_cast<const uint8_t*>(req.data()), req.size());
    const std::string got = fetch_until(c, s, p, spec, "}", now);
    tcp_close(c);
    return got;
  };
  CHECK(ask("/v1/servers/sim:5:27500/events").rfind("HTTP/1.1 503", 0) == 0);
  CHECK(ask("/v1/servers").rfind("HTTP/1.1 200", 0) == 0);
  s.conns.front().events = false;
  CHECK(ask("/v1/servers/sim:5:27500/events").rfind("HTTP/1.1 200", 0) == 0);
  http_close(s);
}

TEST(http_serves_an_answer_larger_than_the_streams_backlog_whole) {
  HttpServer s;
  std::string err;
  if (!http_open(s, loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  // A viewer's file four times the stream's backlog (a wasm is megabytes).
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-hub-http-big";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  std::string big(kStreamBacklog * 4, '\0');
  for (size_t i = 0; i < big.size(); i++) big[i] = static_cast<char>('a' + i % 26);
  std::ofstream(dir / "big.wasm", std::ios::binary) << big;
  s.viewer_dir = dir.string();
  HubSpec spec;
  spec.game = "Test";
  const Poller p;
  TcpStream c;
  CHECK(tcp_connect(c, s.listener.local, &err));
  const std::string req = "GET /viewer/big.wasm HTTP/1.1\r\nHost: hub\r\n\r\n";
  tcp_send_bytes(c, reinterpret_cast<const uint8_t*>(req.data()), req.size());
  std::string got;
  int64_t now = 0;
  for (int i = 0; i < 5000 && (got.find("\r\n\r\n") == std::string::npos ||
                               got.size() - got.find("\r\n\r\n") - 4 < big.size());
       i++) {
    now += 1000;
    http_update(s, p, spec, now);
    take(c, got);
  }
  const size_t head = got.find("\r\n\r\n");
  CHECK(got.rfind("HTTP/1.1 200 OK", 0) == 0 && head != std::string::npos);
  CHECK(got.substr(head + 4) == big);
  tcp_close(c);
  http_close(s);
  ge::test::clear_dir(dir);
}

TEST(http_lets_go_of_a_client_that_stopped_reading) {
  HttpServer s;
  std::string err;
  if (!http_open(s, loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-hub-http-stall";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "big.wasm", std::ios::binary) << std::string(24 << 20, 'x');
  s.viewer_dir = dir.string();
  HubSpec spec;
  spec.game = "Test";
  const Poller p;
  TcpStream c;
  CHECK(tcp_connect(c, s.listener.local, &err));
  const std::string req = "GET /viewer/big.wasm HTTP/1.1\r\nHost: hub\r\n\r\n";
  tcp_send_bytes(c, reinterpret_cast<const uint8_t*>(req.data()), req.size());
  int64_t now = 0;
  for (int i = 0; i < 2000 && (s.conns.empty() || !s.conns[0].answered); ++i) {
    tcp_pump(c);
    http_update(s, p, spec, now += 1000);
  }
  CHECK(s.conns.size() == 1);
  // Its buffers fill, then nothing more goes: still kept half the time allowed, gone after it.
  for (int i = 0; i < 400; ++i) http_update(s, p, spec, now += 1000);
  http_update(s, p, spec, now += kReadStallUs / 2);
  CHECK(s.conns.size() == 1);
  http_update(s, p, spec, now + kReadStallUs);
  CHECK(s.conns.empty());
  tcp_close(c);
  http_close(s);
  ge::test::clear_dir(dir);
}

TEST(a_kept_file_is_asked_about_and_not_sent_again) {
  HttpRequest r;
  const std::string req =
      "GET /viewer/v.js HTTP/1.1\r\nHost: hub\r\nIf-None-Match: W/\"5-1\"\r\n\r\n";
  CHECK(http_parse(req, r) == HttpParse::ok && r.have == "W/\"5-1\"");
  Answer a;
  a.code = 304;
  a.etag = r.have;
  a.max_age_s = 60;
  const std::string text = http_response(a, false);
  CHECK(text.find("304 Not Modified") != std::string::npos);
  CHECK(text.find("ETag: W/\"5-1\"\r\n") != std::string::npos);
  CHECK(text.find("Cache-Control: no-cache\r\n") != std::string::npos);
}
