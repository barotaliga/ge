// THE HUB'S HTTP: HTTP/1.1 over the OS's TCP (net/tcp_socket.hpp, raw bytes), enough for a hub
// and no more (docs/hub.md § Hosting it). GET and HEAD, one request a connection then close,
// answers from the pages and the JSON API (pages.hpp, api.hpp) with CORS open and their cache
// time, and server-sent events for a node's record (`/v1/servers/{address}/events`: one
// connection kept open, an event each time the record changes, a comment line every 15 s so
// proxies keep it). POST to the Account page (/account/...), a form of at most 2 KB
// (account_page.hpp), and to the demo master's `/v1/upload` (upload.hpp: the head judged before
// the body is read, the body read while it keeps coming). No TLS: an operator's reverse proxy does
// that. The request parser and the response writer are pure functions over bytes, tested without a
// socket; `HttpServer` is the thin loop that carries them.
//
// ge:summary The hub's HTTP/1.1: request parsing, responses, server-sent events, the server loop
// ge:keywords hub http http-1-1 get head request response cors cache-control sse event-stream
// ge:keywords server-sent-events keepalive tcp listen post form content-length x-forwarded-proto
// ge:skill net
// ge:test tests/hub_http_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "account/service.hpp"
#include "hub/api.hpp"
#include "hub/archive.hpp"
#include "hub/carry.hpp"
#include "hub/movies.hpp"
#include "hub/results.hpp"
#include "hub/upload.hpp"
#include "net/tcp_socket.hpp"

namespace ge::hub {

class Stills;       // stills.hpp
struct RelayDemos;  // relay_demos.hpp
class Games;        // games.hpp
class Finer;        // finer.hpp
class Lock;         // lock.hpp

constexpr size_t kMaxRequest = 8192;             // a request's head: more is refused (431)
constexpr int64_t kRequestTimeoutUs = 10000000;  // a request not whole by then: closed
constexpr int64_t kEventPingUs = 15000000;       // an open event stream's comment line
constexpr int kMaxConnections = 256;
constexpr int kMaxEventStreams = 192;  // of those, the ones open for good: pages keep the rest
constexpr int kMaxFilms = 128;         // films being sent at once: pages keep the rest
constexpr int64_t kUploadStallUs =
    30000000;                               // an upload's body with no byte for this long: dropped
constexpr int64_t kReadStallUs = 60000000;  // a client that takes none of its answer: closed

struct HttpRequest {
  std::string method, target, version;
  std::string host;              // the Host header ("" when none): the address the reader used
  size_t content_length = 0;     // a POST's body (Content-Length)
  bool forwarded_https = false;  // X-Forwarded-Proto: https (the operator's proxy added TLS)
  std::string forwarded_for;     // who the proxy says asked, X-Forwarded-For ("" none)
  bool gzip = false;             // Accept-Encoding names gzip: a viewer file may go packed
  // A demo master's upload (upload.hpp): X-Ge-Server, X-Ge-Claim and X-Ge-Signature.
  std::string upload_server, upload_claim, upload_signature;
  bool expect_continue = false;  // Expect: 100-continue: the body waits for the hub's word
  std::string visitor;           // X-Ge-Visit: a page opening a visit (lock.hpp)
  std::string have;              // If-None-Match: the copy the browser keeps (Answer::etag)
  std::string ticket;            // X-Ge-Ticket: a page's ticket for its files' keys (lock.hpp)
  bool same_origin = false;      // Sec-Fetch-Site: same-origin, one of the hub's own pages asks
  std::string range, if_range;   // Range and If-Range: the part of a film asked for (movies.hpp)
  std::string cookies;           // Cookie: the game the reader picked (games.hpp)
  size_t head_size = 0;          // the bytes the head took, the blank line with it
};

enum class HttpParse : uint8_t { more, ok, bad, too_big };

// The head of a request at the start of `data`: `more` until the blank line has come.
HttpParse http_parse(std::string_view data, HttpRequest& out);

// A whole response: the status line, the headers (type, length, cache, CORS, close), the body
// unless `head_only`.
std::string http_response(const Answer& a, bool head_only);
// An error response: `code` with a one-line JSON body saying what was wrong and what to do.
std::string http_error(int code, std::string_view what, std::string_view next);
// A redirect (307) to `location`, the same method and body asked there.
std::string http_redirect(std::string_view location);
// The Host a page should be read at instead of `host`, or "" when `host` will do. A hub bound to
// every address prints and is reached as `0.0.0.0` (or `[::]`), which a browser does not count as
// a secure page, so it gives the page no WebGPU and the viewer cannot draw; `localhost` is the
// same machine and does count. So a request for `0.0.0.0[:port]` is sent to `localhost[:port]`.
std::string local_host(std::string_view host);

// A page's ways into a server the hub asked on its own machine (127.0.0.1: a port held by
// `--scale`, a server beside the hub) lead there for a visitor elsewhere too: join and spectate
// links, the address written out and the forwarder a browser plays through name the machine as he
// reached it
// (`host`, the Host header). A visitor on the same machine, and a host that is no plain name or
// IPv4 address, change nothing.
void name_own_machine(Answer& page, std::string_view host);
// An event stream's head, and one event (`data` on one line; an id the browser resumes from).
std::string sse_head();
std::string sse_event(std::string_view name, std::string_view data, uint64_t id);

struct HttpConn {
  net::TcpStream stream;
  std::string in;
  int64_t opened_us = 0;
  bool answered = false;  // the answer is queued: close once it has gone
  bool events = false;    // an open event stream
  net::Address node;
  uint64_t sent_changes = 0;
  int64_t sent_us = 0;
  uint64_t event_id = 0;
  bool uploading = false;  // an upload's body is being read (`upload` its judged head)
  UploadVerdict upload;
  std::string from;  // the sender's address, no port (an upload's caps and strikes)
  int64_t last_byte_us = 0;
  std::string out;     // the answer's bytes the stream's backlog has not taken yet
  size_t out_at = 0;   // ... from here
  std::ifstream file;  // ... and then a film's, from the disk (Answer::file), this much left
  int64_t file_left = 0;
  uint64_t gone = 0;  // `stream.sent` when the client last took any of it, and when that was
  int64_t gone_us = 0;
};

struct HttpStats {
  uint64_t accepted = 0, answered = 0, errors = 0, events = 0, streams = 0, refused = 0;
};

struct HttpServer {
  net::TcpListener listener;
  std::vector<HttpConn> conns;
  HttpStats stats;
  Carry carry;                           // live streams passed on to the nodes (carry.hpp)
  const Archive* archive = nullptr;      // the demo archive the pages read (null: none)
  Archive* store = nullptr;              // ... the one uploads are kept in (null: none taken)
  Uploads* uploads = nullptr;            // the demo master (upload.hpp; null: off)
  std::string viewer_dir;                // the web viewer's files (watch.hpp; "" none)
  account::Service* accounts = nullptr;  // the account service the Account page works (null: none)
  const Results* results = nullptr;      // the classic servers' results (null: none read)
  const Stills* stills = nullptr;        // the maps' stills (stills.hpp; null: none drawn)
  std::string content;                   // the --content word (Site::content)
  const Stills* picks = nullptr;         // the settings' choices (pick_window.hpp)
  int64_t unix_s = 0;                    // the wall clock's time, set by the process each turn
  // Paths the process answers itself before the pages, with what the pages cannot change (the
  // hub's own relays: relays.hpp's `/relay/...`); false passes the path on. Unset: none.
  std::function<bool(std::string_view target, int64_t now_us, Answer& out)> own;
  bool relays = false;  // every card opens a Watch page: `own` answers /relay/ (pages.hpp's Site)
  const Movies* movies = nullptr;           // the films in the movies' folder (movies.hpp)
  const Games* games = nullptr;             // the hub's several games (games.hpp; null: one)
  Finer* finer = nullptr;                   // the packs' finer files (finer.hpp; null: none)
  const RelayDemos* relay_demos = nullptr;  // the relays' recordings (relay_demos.hpp; null none)
  Lock* lock = nullptr;  // the game's files go out locked (lock.hpp; null: plain)
  std::string free_dir;  // only free content is sent, out of here ("": all is)
};

// Listen on `bind`; false with `error` (the address, the OS's reason, the next action).
bool http_open(HttpServer& s, const net::Address& bind, std::string& error);
void http_close(HttpServer& s);
// Accept, read, answer, push events, close what is done. One call a frame.
void http_update(HttpServer& s, const Poller& p, const HubSpec& spec, int64_t now_us);

}  // namespace ge::hub
